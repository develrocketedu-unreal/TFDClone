#include "Progression/ExperienceOrb/TFDExperienceOrbManager.h"

#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Progression/ExperienceOrb/TFDExperienceOrbRegion.h"
#include "Progression/ExperienceOrb/TFDExperienceOrbSettings.h"
#include "TFDClone.h"
#include "TimerManager.h"

namespace
{
	constexpr float EmptyRegionGraceSeconds = 1.f;
}

bool UTFDExperienceOrbManager::DoesSupportWorldType(EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTFDExperienceOrbManager::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// PIE 도중 프로젝트 설정이 바뀌어도 이미 발급한 영역 키의 기준은 유지한다.
	const UTFDExperienceOrbSettings* Settings = GetDefault<UTFDExperienceOrbSettings>();
	if (!FMath::IsFinite(Settings->RegionSize) || Settings->RegionSize < 1.f
		|| !FMath::IsFinite(Settings->ReplicationDistance) || Settings->ReplicationDistance < 1.f)
	{
		UE_LOG(LogTFDClone, Error, TEXT("[ExperienceOrb] Invalid RegionSize or ReplicationDistance in project settings."));
		return;
	}

	RegionSize = Settings->RegionSize;
	ReplicationDistance = Settings->ReplicationDistance;
}

void UTFDExperienceOrbManager::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (RegionSize <= 0.f)
	{
		return;
	}

	// 클라이언트도 공통 메시를 준비한다. 전용 서버는 복제 데이터만 관리한다.
	if (!InWorld.IsNetMode(NM_DedicatedServer))
	{
		InitializeVisualAssets();
	}
	bRegionActorsEnabled = CanModifyOrbs() && (OrbMesh || !InWorld.IsNetMode(NM_Standalone));
	if (bRegionActorsEnabled)
	{
		// 월드 시작 전 등록된 드롭도 첫 복제에 포함한다.
		for (const auto& Pair : Regions)
		{
			RebuildRegionActors(Pair.Key, &Pair.Value);
		}
	}
}

void UTFDExperienceOrbManager::InitializeVisualAssets()
{
	const UTFDExperienceOrbSettings* Settings = GetDefault<UTFDExperienceOrbSettings>();
	if (!FMath::IsFinite(Settings->OrbScale) || Settings->OrbScale < 0.01f)
	{
		UE_LOG(LogTFDClone, Warning, TEXT("[ExperienceOrb] Invalid OrbScale. Drop data will be kept without visuals."));
		return;
	}

	// 드롭이 몰리는 시점에 동기 로드가 발생하지 않도록 플레이 시작 시 한 번만 준비한다.
	OrbMesh = Settings->OrbMesh.LoadSynchronous();
	if (!OrbMesh)
	{
		UE_LOG(LogTFDClone, Warning, TEXT("[ExperienceOrb] OrbMesh unavailable. Drop data will be kept without visuals."));
		return;
	}

	OrbScale = Settings->OrbScale;
	if (!Settings->OrbMaterial.IsNull())
	{
		OrbMaterial = Settings->OrbMaterial.LoadSynchronous();
		if (!OrbMaterial)
		{
			UE_LOG(LogTFDClone, Warning, TEXT("[ExperienceOrb] Using the mesh's default material."));
		}
	}
}

void UTFDExperienceOrbManager::Deinitialize()
{
	if (RegionCleanupTimer.IsValid())
	{
		GetWorldRef().GetTimerManager().ClearTimer(RegionCleanupTimer);
	}
	bRegionActorsEnabled = false;
	PendingCleanupRegions.Empty();
	RegionActors.Empty();
	OrbMesh = nullptr;
	OrbMaterial = nullptr;
#if WITH_EDITOR
	PreviewHandles.Empty();
#endif
	Regions.Empty();
	RegionSize = 0.f;
	ReplicationDistance = 0.f;
	Super::Deinitialize();
}

bool UTFDExperienceOrbManager::CanModifyOrbs() const
{
	const UWorld* World = GetWorld();
	return IsValid(World) && !World->bIsTearingDown && !World->IsNetMode(NM_Client);
}

bool UTFDExperienceOrbManager::TryGetRegionKey(const FVector& Location, FIntPoint& OutRegionKey) const
{
	if (RegionSize <= 0.f || Location.ContainsNaN())
	{
		return false;
	}

	// 음수 좌표도 내림으로 구분하고, FIntPoint로 변환하기 전에 범위를 확인한다.
	const double X = FMath::FloorToDouble(Location.X / RegionSize);
	const double Y = FMath::FloorToDouble(Location.Y / RegionSize);
	if (X < MIN_int32 || X > MAX_int32 || Y < MIN_int32 || Y > MAX_int32)
	{
		return false;
	}

	OutRegionKey = FIntPoint(static_cast<int32>(X), static_cast<int32>(Y));
	return true;
}

FTFDExperienceOrbHandle UTFDExperienceOrbManager::SpawnOrb(const FVector& DropLocation, float ExpAmount)
{
	FIntPoint RegionKey;
	if (!CanModifyOrbs() || !FMath::IsFinite(ExpAmount) || ExpAmount <= 0.f
		|| NextOrbId == 0 || !TryGetRegionKey(DropLocation, RegionKey))
	{
		return {};
	}

	// 빈 영역을 지웠다가 같은 위치에 다시 생성해도 이전 번호는 재사용하지 않는다.
	const uint64 OrbId = NextOrbId++;
	FTFDExperienceOrbRegionData& Region = Regions.FindOrAdd(RegionKey);
	Region.Orbs.Add(OrbId, FTFDExperienceOrbDrop{OrbId, DropLocation, ExpAmount});
	UpdateRegionActor(RegionKey, OrbId);
	return {RegionKey, OrbId, FObjectKey(this)};
}

bool UTFDExperienceOrbManager::FindOrb(const FTFDExperienceOrbHandle& Handle, FTFDExperienceOrbDrop& OutDrop) const
{
	OutDrop = {};
	if (!Handle.IsSet() || Handle.ManagerKey != FObjectKey(this))
	{
		return false;
	}

	const FTFDExperienceOrbRegionData* Region = Regions.Find(Handle.RegionKey);
	const FTFDExperienceOrbDrop* Drop = Region ? Region->Orbs.Find(Handle.OrbId) : nullptr;
	if (!Drop)
	{
		return false;
	}

	OutDrop = *Drop;
	return true;
}

bool UTFDExperienceOrbManager::RemoveOrb(const FTFDExperienceOrbHandle& Handle)
{
	if (!CanModifyOrbs() || !Handle.IsSet() || Handle.ManagerKey != FObjectKey(this))
	{
		return false;
	}

	FTFDExperienceOrbRegionData* Region = Regions.Find(Handle.RegionKey);
	if (!Region || Region->Orbs.Remove(Handle.OrbId) == 0)
	{
		return false;
	}

	if (Region->Orbs.IsEmpty())
	{
		Regions.Remove(Handle.RegionKey);
	}
	UpdateRegionActor(Handle.RegionKey, Handle.OrbId);
	return true;
}

FVector UTFDExperienceOrbManager::GetRegionCenter(const FIntPoint& RegionKey, double DropZ) const
{
	return FVector((RegionKey.X + 0.5) * RegionSize, (RegionKey.Y + 0.5) * RegionSize, DropZ);
}

void UTFDExperienceOrbManager::InitializeRegionVisuals(ATFDExperienceOrbRegion& Actor) const
{
	if (OrbMesh && !Actor.InitializeRegion(OrbMesh, OrbMaterial, OrbScale))
	{
		UE_LOG(LogTFDClone, Warning, TEXT("[ExperienceOrb] Failed to initialize visuals for %s."), *Actor.GetName());
	}
}

ATFDExperienceOrbRegion* UTFDExperienceOrbManager::CreateRegionActor(const FVector& Center)
{
	FActorSpawnParameters Params;
	Params.OverrideLevel = GetWorldRef().PersistentLevel;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Actor = GetWorldRef().SpawnActor<ATFDExperienceOrbRegion>(Center, FRotator::ZeroRotator, Params);
	if (!IsValid(Actor))
	{
		return nullptr;
	}
	Actor->SetNetCullDistanceSquared(FMath::Square(ReplicationDistance));
	InitializeRegionVisuals(*Actor);
	return Actor;
}

bool UTFDExperienceOrbManager::AddToRegion(const FIntPoint& RegionKey, FRegionPages& Pages, const FTFDExperienceOrbDrop& Drop)
{
	// 같은 영역의 모든 페이지가 같은 위치에서 거리 판정을 받도록 한다.
	FVector Center = GetRegionCenter(RegionKey, Drop.DropLocation.Z);
	FRegionPage* Available = nullptr;
	for (FRegionPage& Page : Pages)
	{
		ATFDExperienceOrbRegion* Actor = Page.Actor.Get();
		if (!Actor)
		{
			return false;
		}
		const int32 Count = Actor->GetServerOrbCount();
		if (Count == 0)
		{
			Available = &Page;
			continue;
		}
		Center = Actor->GetActorLocation();
		if (Count < FTFDExperienceOrbFastArray::MaxOrbs || GetWorldRef().IsNetMode(NM_Standalone))
		{
			// 구슬이 남아 있는 페이지를 먼저 채워 빈 페이지를 정리할 수 있게 한다.
			return Actor->AddServerOrb(Drop.OrbId, Drop.DropLocation);
		}
	}

	if (Available)
	{
		Available->ReleaseAt = 0.0;
		Available->Actor->SetActorLocation(Center);
		return Available->Actor->AddServerOrb(Drop.OrbId, Drop.DropLocation);
	}

	ATFDExperienceOrbRegion* Actor = CreateRegionActor(Center);
	if (!Actor)
	{
		return false;
	}
	Pages.AddDefaulted_GetRef().Actor = Actor;
	return Actor->AddServerOrb(Drop.OrbId, Drop.DropLocation);
}

void UTFDExperienceOrbManager::RebuildRegionActors(const FIntPoint& RegionKey, const FTFDExperienceOrbRegionData* Data)
{
	// 최초 생성 또는 예외 복구 시에만 원본 목록을 순회한다.
	FRegionPages& Pages = RegionActors.FindOrAdd(RegionKey);
	auto ClearPages = [&Pages]()
	{
		for (const FRegionPage& Page : Pages)
		{
			if (ATFDExperienceOrbRegion* Actor = Page.Actor.Get())
			{
				Actor->Destroy();
			}
		}
		Pages.Reset();
	};
	ClearPages();
	if (!Data)
	{
		RegionActors.Remove(RegionKey);
		return;
	}
	for (const auto& Pair : Data->Orbs)
	{
		if (!AddToRegion(RegionKey, Pages, Pair.Value))
		{
			UE_LOG(LogTFDClone, Warning, TEXT("[ExperienceOrb] Failed to rebuild region %s."), *RegionKey.ToString());
			ClearPages();
			RegionActors.Remove(RegionKey);
			return;
		}
	}
}

void UTFDExperienceOrbManager::UpdateRegionActor(const FIntPoint& RegionKey, uint64 ChangedOrbId)
{
	if (!bRegionActorsEnabled)
	{
		return;
	}

	const FTFDExperienceOrbRegionData* Data = Regions.Find(RegionKey);
	FRegionPages* Pages = RegionActors.Find(RegionKey);
	// 변경 대상과 다른 페이지가 사라졌어도 이번 갱신에서 함께 복구한다.
	if (!Pages || Pages->ContainsByPredicate([](const FRegionPage& Page) { return !Page.Actor.IsValid(); }))
	{
		RebuildRegionActors(RegionKey, Data);
		return;
	}

	const FTFDExperienceOrbDrop* Drop = Data ? Data->Orbs.Find(ChangedOrbId) : nullptr;
	if (Drop)
	{
		if (!AddToRegion(RegionKey, *Pages, *Drop))
		{
			RebuildRegionActors(RegionKey, Data);
		}
		return;
	}

	// 페이지마다 OrbId 조회표를 사용한다. 삭제 시 다른 페이지의 구슬은 이동하지 않는다.
	for (FRegionPage& Page : *Pages)
	{
		ATFDExperienceOrbRegion* Actor = Page.Actor.Get();
		if (Actor->RemoveServerOrb(ChangedOrbId))
		{
			if (Actor->GetServerOrbCount() == 0)
			{
				Page.ReleaseAt = GetWorldRef().GetTimeSeconds() + EmptyRegionGraceSeconds;
				PendingCleanupRegions.Add(RegionKey);
				if (!RegionCleanupTimer.IsValid())
				{
					GetWorldRef().GetTimerManager().SetTimer(RegionCleanupTimer, this,
						&UTFDExperienceOrbManager::ReleaseEmptyRegionActors, EmptyRegionGraceSeconds, true);
				}
			}
			return;
		}
	}
	RebuildRegionActors(RegionKey, Data);
}

void UTFDExperienceOrbManager::ReleaseEmptyRegionActors()
{
	const double Now = GetWorldRef().GetTimeSeconds();
	for (auto It = PendingCleanupRegions.CreateIterator(); It; ++It)
	{
		bool bStillPending = false;
		if (FRegionPages* Pages = RegionActors.Find(*It))
		{
			for (int32 Index = Pages->Num() - 1; Index >= 0; --Index)
			{
				const FRegionPage& Page = (*Pages)[Index];
				if (Page.ReleaseAt <= 0.0)
				{
					continue;
				}
				if (Page.ReleaseAt > Now)
				{
					bStillPending = true;
					continue;
				}
				if (ATFDExperienceOrbRegion* Actor = Page.Actor.Get())
				{
					Actor->Destroy();
				}
				Pages->RemoveAtSwap(Index);
			}
			if (Pages->IsEmpty())
			{
				RegionActors.Remove(*It);
			}
		}
		if (!bStillPending)
		{
			It.RemoveCurrent();
		}
	}
	if (PendingCleanupRegions.IsEmpty())
	{
		GetWorldRef().GetTimerManager().ClearTimer(RegionCleanupTimer);
	}
}
