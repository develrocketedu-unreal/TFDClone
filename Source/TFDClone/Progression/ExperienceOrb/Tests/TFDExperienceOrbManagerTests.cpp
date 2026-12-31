#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Progression/ExperienceOrb/TFDExperienceOrbManager.h"
#include "Progression/ExperienceOrb/TFDExperienceOrbRegion.h"
#include "Progression/ExperienceOrb/TFDExperienceOrbSettings.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Templates/UnrealTemplate.h"
#include "Tests/AutomationCommon.h"

#include <limits>

namespace
{
	/** 실제 맵을 열지 않고 월드별 서브시스템을 생성하고 정리한다. */
	struct FScopedOrbTestWorld
	{
		explicit FScopedOrbTestWorld(EWorldType::Type Type)
		{
			const UWorld::InitializationValues Settings = UWorld::InitializationValues()
				.AllowAudioPlayback(false).CreateNavigation(false).CreateAISystem(false)
				.ShouldSimulatePhysics(false).SetTransactional(false);
			World = UWorld::CreateWorld(Type, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
			if (World)
			{
				GEngine->CreateNewWorldContext(Type).SetCurrentWorld(World);
				Manager = World->GetSubsystem<UTFDExperienceOrbManager>();
			}
		}

		~FScopedOrbTestWorld()
		{
			if (World)
			{
				World->DestroyWorld(false);
				GEngine->DestroyWorldContext(World);
			}
		}

		UWorld* World = nullptr;
		UTFDExperienceOrbManager* Manager = nullptr;
	};

	ATFDExperienceOrbRegion* FindOrbRegion(UWorld* World, uint64 OrbId)
	{
		for (TActorIterator<ATFDExperienceOrbRegion> It(World); It; ++It)
		{
			if (It->HasOrbInstance(OrbId))
			{
				return *It;
			}
		}
		return nullptr;
	}

	bool HasInstanceAt(const UInstancedStaticMeshComponent& ISM, const FVector& Location, float Scale)
	{
		for (int32 Index = 0; Index < ISM.GetInstanceCount(); ++Index)
		{
			FTransform Transform;
			if (ISM.GetInstanceTransform(Index, Transform, true)
				&& Transform.GetLocation().Equals(Location, 0.01)
				&& Transform.GetScale3D().Equals(FVector(Scale), 0.001))
			{
				return true;
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDExperienceOrbRegionsTest, "TFD.Progression.ExperienceOrb.Manager.Regions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDExperienceOrbRegionsTest::RunTest(const FString& Parameters)
{
	const FScopedOrbTestWorld Game(EWorldType::Game);
	UTFDExperienceOrbManager* Manager = Game.Manager;
	if (!TestNotNull(TEXT("Game world has an orb manager"), Manager))
	{
		return false;
	}

	const double Size = Manager->GetRegionSize();
	TestTrue(TEXT("Positive region size"), Size > 0.0);
	TestEqual(TEXT("No preallocated regions"), Manager->GetNumRegions(), 0);

	FVector InvalidLocation = FVector::ZeroVector;
	InvalidLocation.Z = std::numeric_limits<double>::infinity();
	TestFalse(TEXT("Reject invalid height"), Manager->SpawnOrb(InvalidLocation, 5.f).IsSet());
	TestFalse(TEXT("Reject region index overflow"), Manager->SpawnOrb(FVector(1.e60, 0, 0), 5.f).IsSet());
	TestFalse(TEXT("Reject zero XP"), Manager->SpawnOrb(FVector::ZeroVector, 0.f).IsSet());
	TestFalse(TEXT("Reject negative XP"), Manager->SpawnOrb(FVector::ZeroVector, -1.f).IsSet());
	TestFalse(TEXT("Reject non-finite XP"), Manager->SpawnOrb(FVector::ZeroVector, std::numeric_limits<float>::quiet_NaN()).IsSet());
	TestEqual(TEXT("Invalid requests create no regions"), Manager->GetNumRegions(), 0);

	const FVector FirstLocation(Size * 0.5, 0, 25);
	const auto First = Manager->SpawnOrb(FirstLocation, 5.f);
	const auto Second = Manager->SpawnOrb(FVector(0, 0, 900), 10.f);
	TestTrue(TEXT("Valid handles"), First.IsSet() && Second.IsSet());
	TestEqual(TEXT("First cell"), First.RegionKey, FIntPoint::ZeroValue);
	TestEqual(TEXT("Same XY cell despite different heights"), Manager->GetNumRegions(), 1);
	const auto Boundary = Manager->SpawnOrb(FVector(Size, -Size, 0), 20.f);
	const auto Negative = Manager->SpawnOrb(FVector(-0.5, -Size - 0.5, 0), 15.f);
	TestEqual(TEXT("Exact boundaries"), Boundary.RegionKey, FIntPoint(1, -1));
	TestEqual(TEXT("Floor negative coordinates"), Negative.RegionKey, FIntPoint(-1, -2));
	TestEqual(TEXT("Only occupied cells"), Manager->GetNumRegions(), 3);
	TestTrue(TEXT("IDs unique across cells"), First.OrbId != Second.OrbId && First.OrbId != Boundary.OrbId);

	FTFDExperienceOrbDrop Drop;
	TestTrue(TEXT("Find by handle"), Manager->FindOrb(First, Drop));
	TestEqual(TEXT("Original location including Z"), Drop.DropLocation, FirstLocation);
	TestEqual(TEXT("Original XP"), Drop.ExpAmount, 5.f);
	TestEqual(TEXT("Matching ID"), Drop.OrbId, First.OrbId);
	auto WrongCell = First;
	WrongCell.RegionKey = Boundary.RegionKey;
	TestFalse(TEXT("Wrong cell cannot remove"), Manager->RemoveOrb(WrongCell));
	TestTrue(TEXT("Remove first"), Manager->RemoveOrb(First));
	TestFalse(TEXT("Duplicate removal fails"), Manager->RemoveOrb(First));
	TestFalse(TEXT("Removed drop cannot be found"), Manager->FindOrb(First, Drop));
	TestEqual(TEXT("No stale output"), Drop.ExpAmount, 0.f);
	TestTrue(TEXT("Other drop remains"), Manager->FindOrb(Second, Drop));
	TestEqual(TEXT("Other XP preserved"), Drop.ExpAmount, 10.f);
	TestTrue(TEXT("Remove last in cell"), Manager->RemoveOrb(Second));
	TestEqual(TEXT("Empty cell released"), Manager->GetNumRegions(), 2);

	const auto Replacement = Manager->SpawnOrb(FirstLocation, 30.f);
	TestFalse(TEXT("Previous handle cannot remove replacement"), Manager->RemoveOrb(First));
	TestTrue(TEXT("New drop still exists"), Manager->FindOrb(Replacement, Drop));
	TestTrue(TEXT("Remove remaining drops"), Manager->RemoveOrb(Replacement)
		&& Manager->RemoveOrb(Boundary) && Manager->RemoveOrb(Negative));
	TestEqual(TEXT("All regions released"), Manager->GetNumRegions(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDExperienceOrbWorldsTest, "TFD.Progression.ExperienceOrb.Manager.Worlds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDExperienceOrbWorldsTest::RunTest(const FString& Parameters)
{
	// 테스트 중에만 공통 설정을 바꾼다. 설정 파일을 저장하지 않고 종료 시 원복한다.
	UTFDExperienceOrbSettings* Settings = GetMutableDefault<UTFDExperienceOrbSettings>();
	TGuardValue<float> SizeGuard(Settings->RegionSize, 1250.f);
	TGuardValue<float> DistanceGuard(Settings->ReplicationDistance, 6400.f);
	const FScopedOrbTestWorld Game(EWorldType::Game);
	const FScopedOrbTestWorld PIE(EWorldType::PIE);
	if (!TestNotNull(TEXT("Game manager"), Game.Manager) || !TestNotNull(TEXT("PIE manager"), PIE.Manager))
	{
		return false;
	}

	PIE.World->SetPlayInEditorInitialNetMode(NM_ListenServer);
	Settings->RegionSize = 3000.f;
	Settings->ReplicationDistance = 9000.f;
	TestEqual(TEXT("Size captured at initialization"), Game.Manager->GetRegionSize(), 1250.f);
	TestEqual(TEXT("Distance captured at initialization"), Game.Manager->GetReplicationDistance(), 6400.f);
	TestEqual(TEXT("Same size across maps"), PIE.Manager->GetRegionSize(), Game.Manager->GetRegionSize());
	TestEqual(TEXT("Same distance across maps"), PIE.Manager->GetReplicationDistance(), Game.Manager->GetReplicationDistance());

	const FVector Location(1250, 0, 50);
	const auto A = Game.Manager->SpawnOrb(Location, 5.f);
	const auto B = PIE.Manager->SpawnOrb(Location, 10.f);
	TestTrue(TEXT("Standalone and listen server can register"), A.IsSet() && B.IsSet());
	TestEqual(TEXT("Original grid still used"), B.RegionKey, FIntPoint(1, 0));
	TestEqual(TEXT("Same local ID in separate worlds"), A.OrbId, B.OrbId);
	FTFDExperienceOrbDrop Drop;
	TestFalse(TEXT("Other world cannot read by foreign handle"), PIE.Manager->FindOrb(A, Drop));
	TestFalse(TEXT("Other world cannot remove by foreign handle"), PIE.Manager->RemoveOrb(A));

	// 드라이버가 없는 격리된 PIE 월드에서 클라이언트 권한을 재현한다.
	PIE.World->SetPlayInEditorInitialNetMode(NM_Client);
	TestTrue(TEXT("Client mode active"), PIE.World->IsNetMode(NM_Client));
	TestFalse(TEXT("Client cannot register"), PIE.Manager->SpawnOrb(Location, 1.f).IsSet());
	TestFalse(TEXT("Client cannot remove"), PIE.Manager->RemoveOrb(B));
	PIE.World->SetPlayInEditorInitialNetMode(NM_ListenServer);
	TestTrue(TEXT("Server drop preserved"), PIE.Manager->FindOrb(B, Drop));
	TestEqual(TEXT("World-specific reward preserved"), Drop.ExpAmount, 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDExperienceOrbISMTest, "TFD.Progression.ExperienceOrb.Manager.Instances",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDExperienceOrbISMTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper Game;
	if (!TestTrue(TEXT("Create game world"), Game.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	UWorld* World = Game.GetTestWorld();
	UTFDExperienceOrbManager* Manager = World->GetSubsystem<UTFDExperienceOrbManager>();
	if (!TestNotNull(TEXT("Orb manager"), Manager))
	{
		return false;
	}

	const double Size = Manager->GetRegionSize();
	const FVector FirstLocation(-0.75 * Size, 0.25 * Size, 25);
	const FVector MiddleLocation(-0.5 * Size, 0.5 * Size, 50);
	const FVector LastLocation(-0.25 * Size, 0.75 * Size, 75);
	const auto First = Manager->SpawnOrb(FirstLocation, 5.f);
	if (!TestTrue(TEXT("Start world with existing drop"), Game.BeginPlayInTestWorld()))
	{
		Game.ForwardErrorMessages(this);
		return false;
	}
	ATFDExperienceOrbRegion* Region = FindOrbRegion(World, First.OrbId);
	if (!TestNotNull(TEXT("Pre-play drop restored"), Region))
	{
		return false;
	}
	const auto* ISM = Region->FindComponentByClass<UInstancedStaticMeshComponent>();
	if (!TestNotNull(TEXT("Region ISM"), ISM))
	{
		return false;
	}
	const UTFDExperienceOrbSettings* Settings = GetDefault<UTFDExperienceOrbSettings>();
	TestTrue(TEXT("Region center and initial drop height"), Region->GetActorLocation().Equals(FVector(-Size * 0.5, Size * 0.5, 25)));
	TestFalse(TEXT("No region tick"), Region->PrimaryActorTick.bCanEverTick);
	TestTrue(TEXT("No collision"), ISM->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	TestFalse(TEXT("No overlap events"), ISM->GetGenerateOverlapEvents());
	TestFalse(TEXT("No navigation updates"), ISM->CanEverAffectNavigation());
	TestFalse(TEXT("No shadows"), ISM->CastShadow);
	TestTrue(TEXT("Configured mesh"), ISM->GetStaticMesh() == Settings->OrbMesh.Get());
	TestTrue(TEXT("First world transform"), HasInstanceAt(*ISM, FirstLocation, Settings->OrbScale));
	TestFalse(TEXT("Duplicate ID refused"), Region->AddOrbInstance(First.OrbId, LastLocation));

	const auto Middle = Manager->SpawnOrb(MiddleLocation, 10.f);
	const auto Last = Manager->SpawnOrb(LastLocation, 20.f);
	const auto Other = Manager->SpawnOrb(FVector::ZeroVector, 5.f);
	TestEqual(TEXT("One ISM for three drops"), Region->GetOrbInstanceCount(), 3);
	ATFDExperienceOrbRegion* Neighbor = FindOrbRegion(World, Other.OrbId);
	TestTrue(TEXT("Separate region actor"), Neighbor && Neighbor != Region);
	TestTrue(TEXT("Remove middle"), Manager->RemoveOrb(Middle));
	TestEqual(TEXT("Two instances remain"), Region->GetOrbInstanceCount(), 2);
	TestFalse(TEXT("Middle ID gone"), Region->HasOrbInstance(Middle.OrbId));
	TestTrue(TEXT("Last transform after swap"), HasInstanceAt(*ISM, LastLocation, Settings->OrbScale));
	TestTrue(TEXT("Remove swapped ID"), Manager->RemoveOrb(Last));
	TestTrue(TEXT("First instance remains"), HasInstanceAt(*ISM, FirstLocation, Settings->OrbScale));
	TestFalse(TEXT("No stale swapped instance"), HasInstanceAt(*ISM, LastLocation, Settings->OrbScale));
	TestTrue(TEXT("Empty first region"), Manager->RemoveOrb(First));
	TestEqual(TEXT("Empty actor retained briefly"), Region->GetOrbInstanceCount(), 0);
	const auto Replacement = Manager->SpawnOrb(LastLocation, 7.f);
	TestTrue(TEXT("Reuse actor within grace period"), FindOrbRegion(World, Replacement.OrbId) == Region);
	TestFalse(TEXT("Original ID stays invalid"), Manager->RemoveOrb(First));
	TestTrue(TEXT("Remove neighboring drop"), Manager->RemoveOrb(Other));

	for (int32 Frame = 0; Frame < 25; ++Frame)
	{
		Game.TickTestWorld(0.1f);
	}
	TestFalse(TEXT("Empty neighbor released"), IsValid(Neighbor));
	if (!TestTrue(TEXT("Reactivated region survives cleanup"), IsValid(Region) && Region->HasOrbInstance(Replacement.OrbId)))
	{
		return false;
	}

	// 표시 액터가 사라져도 다음 변경 시 서버의 드롭 원본으로 복원해야 한다.
	Region->Destroy();
	const auto Added = Manager->SpawnOrb(MiddleLocation, 9.f);
	const ATFDExperienceOrbRegion* Restored = FindOrbRegion(World, Replacement.OrbId);
	TestTrue(TEXT("Restore old and new instances"), Restored && Restored->HasOrbInstance(Added.OrbId)
		&& Restored->GetOrbInstanceCount() == 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDExperienceOrbBatchTest, "TFD.Progression.ExperienceOrb.Manager.BulkInstances",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDExperienceOrbBatchTest::RunTest(const FString& Parameters)
{
	const FScopedOrbTestWorld PIE(EWorldType::PIE);
	if (!TestNotNull(TEXT("PIE manager"), PIE.Manager))
	{
		return false;
	}
	PIE.World->SetPlayInEditorInitialNetMode(NM_ListenServer);
	PIE.Manager->OnWorldBeginPlay(*PIE.World);
	TArray<FTFDExperienceOrbHandle> Handles;
	constexpr int32 Count = 1000;
	Handles.Reserve(Count);
	const double Step = PIE.Manager->GetRegionSize() / 40.0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Handles.Add(PIE.Manager->SpawnOrb(FVector((Index % 40) * Step, (Index / 40) * Step, 50), 5.f));
	}
	ATFDExperienceOrbRegion* Region = FindOrbRegion(PIE.World, Handles[0].OrbId);
	if (!TestNotNull(TEXT("Listen server region"), Region))
	{
		return false;
	}
	TestEqual(TEXT("All drops in one actor"), Region->GetOrbInstanceCount(), Count);
	// 먼저 짝수 번째를 지운 뒤 인덱스가 이동한 나머지 ID를 검사한다.
	for (int32 Parity = 0; Parity < 2; ++Parity)
	{
		for (int32 Index = Parity; Index < Count; Index += 2)
		{
			const auto& Handle = Handles[Index];
			if (!Region->HasOrbInstance(Handle.OrbId) || !PIE.Manager->RemoveOrb(Handle)
				|| Region->HasOrbInstance(Handle.OrbId))
			{
				AddError(FString::Printf(TEXT("Instance mismatch at index %d"), Index));
				return false;
			}
		}
		TestEqual(TEXT("Instance count after removals"), Region->GetOrbInstanceCount(), Parity == 0 ? Count / 2 : 0);
	}
	TestEqual(TEXT("No remaining data"), PIE.Manager->GetNumRegions(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDExperienceOrbDataOnlyTest, "TFD.Progression.ExperienceOrb.Manager.DataOnly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDExperienceOrbDataOnlyTest::RunTest(const FString& Parameters)
{
	UTFDExperienceOrbSettings* Settings = GetMutableDefault<UTFDExperienceOrbSettings>();
	for (ENetMode Mode : {NM_DedicatedServer, NM_Standalone, NM_ListenServer})
	{
		// 전용 서버는 정상 메시가 있어도 렌더링하지 않아야 한다. 메시 누락은 별도로 재현한다.
		const TSoftObjectPtr<UStaticMesh> TestMesh = Mode == NM_DedicatedServer ? Settings->OrbMesh : TSoftObjectPtr<UStaticMesh>();
		TGuardValue<TSoftObjectPtr<UStaticMesh>> MeshGuard(Settings->OrbMesh, TestMesh);
		const FScopedOrbTestWorld PIE(EWorldType::PIE);
		if (!TestNotNull(TEXT("Data-only manager"), PIE.Manager))
		{
			return false;
		}
		PIE.World->SetPlayInEditorInitialNetMode(Mode);
		if (Mode != NM_DedicatedServer)
		{
			AddExpectedMessage(TEXT("[ExperienceOrb] OrbMesh unavailable"), ELogVerbosity::Warning,
				EAutomationExpectedMessageFlags::Contains, 1, false);
		}
		PIE.Manager->OnWorldBeginPlay(*PIE.World);
		const auto Handle = PIE.Manager->SpawnOrb(FVector::ZeroVector, 15.f);
		FTFDExperienceOrbDrop Drop;
		TestTrue(TEXT("Data available without rendering"), PIE.Manager->FindOrb(Handle, Drop));
		TestEqual(TEXT("XP preserved"), Drop.ExpAmount, 15.f);
		TActorIterator<ATFDExperienceOrbRegion> It(PIE.World);
		if (Mode == NM_Standalone)
		{
			TestFalse(TEXT("No display or network required"), static_cast<bool>(It));
		}
		else if (TestTrue(TEXT("Network still requires a region actor"), static_cast<bool>(It)))
		{
			TestEqual(TEXT("Drop ready for replication"), It->GetReplicatedOrbs().Num(), 1);
			TestNull(TEXT("No ISM allocated"), It->FindComponentByClass<UInstancedStaticMeshComponent>());
			TestEqual(TEXT("No visual instances"), It->GetOrbInstanceCount(), 0);
		}
		TestTrue(TEXT("Data removable without rendering"), PIE.Manager->RemoveOrb(Handle));
	}
	return true;
}

#endif
