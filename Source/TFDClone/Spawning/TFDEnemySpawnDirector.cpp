#include "Spawning/TFDEnemySpawnDirector.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystem/TFDGameplayTags.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "DrawDebugHelpers.h"
#include "Enemy/TFDEnemyBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/SpectatorPawn.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "HAL/PlatformTime.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Spawning/TFDEnemySpawnProfile.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogTFDSpawning, Log, All);

ATFDEnemySpawnDirector::ATFDEnemySpawnDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ATFDEnemySpawnDirector::BeginPlay()
{
	Super::BeginPlay();
	if (bAutoStart)
	{
		StartSpawning();
	}
}

void ATFDEnemySpawnDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(UpdateTimer);
	bIsSpawning = false;
	++RunGeneration;
	CancelPendingSpawns();
	for (const TWeakObjectPtr<ATFDEnemyBase>& Entry : AliveEnemies)
	{
		if (ATFDEnemyBase* Enemy = Entry.Get())
		{
			Enemy->OnEnemyDied.RemoveDynamic(this, &ThisClass::HandleEnemyDied);
			Enemy->OnEndPlay.RemoveDynamic(this, &ThisClass::HandleEnemyEndPlay);
		}
	}
	AliveEnemies.Reset();
	Super::EndPlay(EndPlayReason);
}

void ATFDEnemySpawnDirector::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATFDEnemySpawnDirector, bIsSpawning);
	DOREPLIFETIME(ATFDEnemySpawnDirector, AliveEnemyCount);
	DOREPLIFETIME(ATFDEnemySpawnDirector, CurrentPhaseIndex);
	DOREPLIFETIME(ATFDEnemySpawnDirector, StartServerTime);
	DOREPLIFETIME(ATFDEnemySpawnDirector, StoppedElapsedSeconds);
	DOREPLIFETIME(ATFDEnemySpawnDirector, SurvivalDuration);
}

bool ATFDEnemySpawnDirector::StartSpawning()
{
	if (!HasAuthority() || GetNetMode() == NM_Client || !HasActorBegunPlay() || bIsSpawning)
	{
		return false;
	}
	// 한 월드에 실수로 관리자를 여러 개 배치해도 중복 스폰하지 않습니다.
	for (TActorIterator<ATFDEnemySpawnDirector> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->IsSpawning())
		{
			UE_LOG(LogTFDSpawning, Warning, TEXT("Another spawn director is already running."));
			return false;
		}
	}
	UTFDEnemySpawnProfile* NewProfile = SpawnProfile
		? DuplicateObject<UTFDEnemySpawnProfile>(SpawnProfile, this)
		: NewObject<UTFDEnemySpawnProfile>(this);
	FString Error;
	if (!NewProfile->ValidateProfile(Error))
	{
		UE_LOG(LogTFDSpawning, Error, TEXT("Cannot start spawning: %s"), *Error);
		return false;
	}
	ActiveProfile = NewProfile;
	CancelPendingSpawns();
	ExpiredSpawnRequests = 0;
	FailedSpawnRequests = 0;
	PruneInvalidEnemies();
	RandomStream.GenerateNewSeed();
	StartServerTime = GetServerTime();
	SurvivalDuration = ActiveProfile->SurvivalDuration;
	StoppedElapsedSeconds = 0.f;
	NextSpawnTime = 0.f;
	NextAnchorIndex = 0;
	CurrentPhaseIndex = INDEX_NONE;
	bIsSpawning = true;
	++RunGeneration;
	GetWorldTimerManager().SetTimer(UpdateTimer, this, &ThisClass::UpdateSpawning, UpdateInterval, true);
	UpdateSpawning();
	ForceNetUpdate();
	return true;
}

void ATFDEnemySpawnDirector::StopSpawning()
{
	StopSpawningInternal(false);
}

void ATFDEnemySpawnDirector::StopSpawningInternal(bool bSurvivalCompleted)
{
	if (!HasAuthority() || GetNetMode() == NM_Client || !bIsSpawning)
	{
		return;
	}
	StoppedElapsedSeconds = GetElapsedSeconds();
	bIsSpawning = false;
	++RunGeneration;
	GetWorldTimerManager().ClearTimer(UpdateTimer);
	CancelPendingSpawns();
	ForceNetUpdate();
	if (bSurvivalCompleted)
	{
		OnSurvivalFinished.Broadcast();
	}
	else
	{
		OnSpawningStopped.Broadcast();
	}
}

float ATFDEnemySpawnDirector::GetServerTime() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

float ATFDEnemySpawnDirector::GetElapsedSeconds() const
{
	return bIsSpawning
		? FMath::Clamp(GetServerTime() - StartServerTime, 0.f, SurvivalDuration)
		: StoppedElapsedSeconds;
}

void ATFDEnemySpawnDirector::UpdateSpawning()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(TFD_SpawnSchedule);
	if (!HasAuthority() || !bIsSpawning)
	{
		return;
	}
	PruneInvalidEnemies();
	const float Elapsed = GetElapsedSeconds();
	if (Elapsed >= SurvivalDuration)
	{
		StopSpawningInternal(true);
		return;
	}
	const int32 PhaseIndex = ActiveProfile->FindPhaseIndex(Elapsed);
	if (PhaseIndex == INDEX_NONE)
	{
		StopSpawning();
		return;
	}
	if (CurrentPhaseIndex != PhaseIndex)
	{
		// 이전 구간의 지연 요청이 새 구간의 클래스/상한 설정에 섞이지 않게 합니다.
		CancelPendingSpawns();
		CurrentPhaseIndex = PhaseIndex;
		NextSpawnTime = Elapsed;
		UE_LOG(LogTFDSpawning, Log, TEXT("Spawn phase %d at %.2f seconds."), PhaseIndex, Elapsed);
		ForceNetUpdate();
	}
	if (Elapsed >= NextSpawnTime)
	{
		// 이벤트 수신자가 Stop/Start를 호출해도 이번 구간의 참조가 바뀌지 않게 복사합니다.
		const FTFDSpawnPhase Phase = ActiveProfile->Phases[PhaseIndex];
		NextSpawnTime = Elapsed + Phase.SpawnInterval;
		SpawnBatch(Phase); // 지연/상한/위치 실패로 놓친 수량은 누적하지 않습니다.
	}
	if (bDrawDebug)
	{
		DrawAliveEnemies();
	}
}

bool ATFDEnemySpawnDirector::IsEligibleSpawnAnchor(const APawn* Pawn) const
{
	if (!IsValid(Pawn) || Pawn->IsActorBeingDestroyed() || !Pawn->IsPlayerControlled() || Pawn->IsA<ASpectatorPawn>())
	{
		return false;
	}
	const APlayerController* Controller = Cast<APlayerController>(Pawn->GetController());
	if (!IsValid(Controller) || Controller->IsInState(NAME_Spectating))
	{
		return false;
	}
	const APlayerState* State = Pawn->GetPlayerState();
	if (State && (State->IsSpectator() || State->IsOnlyASpectator()))
	{
		return false;
	}
	const IAbilitySystemInterface* AbilityOwner = Cast<IAbilitySystemInterface>(Pawn);
	const UAbilitySystemComponent* ASC = AbilityOwner ? AbilityOwner->GetAbilitySystemComponent() : nullptr;
	return !ASC || !ASC->HasMatchingGameplayTag(TFDGameplayTags::State_Dead);
}

bool ATFDEnemySpawnDirector::HasEligiblePlayers() const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Controller = It->Get();
		if (IsValid(Controller) && !Controller->IsInState(NAME_Spectating)
			&& IsEligibleSpawnAnchor(Controller->GetPawn()))
		{
			return true;
		}
	}
	return false;
}

void ATFDEnemySpawnDirector::GatherPlayers(TArray<APawn*>& Anchors, TArray<APawn*>& ProtectedPlayers) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Controller = It->Get();
		APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		if (IsValid(Pawn))
		{
			ProtectedPlayers.Add(Pawn);
			if (IsEligibleSpawnAnchor(Pawn))
			{
				Anchors.Add(Pawn);
			}
		}
	}
}

void ATFDEnemySpawnDirector::SpawnBatch(const FTFDSpawnPhase& Phase)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(TFD_EnqueueSpawns);
	TArray<APawn*> Anchors;
	TArray<APawn*> ProtectedPlayers;
	GatherPlayers(Anchors, ProtectedPlayers);
	if (Anchors.IsEmpty())
	{
		return; // 플레이어가 없어도 시간은 진행합니다. 전멸 판정은 GameMode의 책임입니다.
	}
	const int32 AvailableSlots = FMath::Max(0, Phase.MaxAliveEnemies - AliveEnemyCount - PendingSpawns.Num());
	const int32 QueueSpace = FMath::Max(0, FMath::Clamp(MaxPendingSpawnRequests, 1, 256) - PendingSpawns.Num());
	const int32 Budget = FMath::Min3(Phase.EnemiesPerBatch, AvailableSlots, QueueSpace);
	const float Timeout = FMath::IsFinite(SpawnRequestTimeout) ? FMath::Max(0.25f, SpawnRequestTimeout) : 3.f;
	for (int32 Index = 0; Index < Budget; ++Index)
	{
		NextAnchorIndex %= Anchors.Num();
		FPendingSpawn& Request = PendingSpawns.AddDefaulted_GetRef();
		Request.Id = ++NextRequestId;
		Request.Anchor = Anchors[NextAnchorIndex++];
		Request.EnemyClass = ChooseEnemyClass(Phase);
		Request.ExpiresAt = GetElapsedSeconds() + Timeout;
	}
	SetActorTickEnabled(!PendingSpawns.IsEmpty());
}

TSubclassOf<ATFDEnemyBase> ATFDEnemySpawnDirector::ChooseEnemyClass(const FTFDSpawnPhase& Phase)
{
	double TotalWeight = 0.0;
	for (const FTFDSpawnEnemyEntry& Entry : Phase.Enemies)
	{
		TotalWeight += Entry.Weight;
	}
	double Roll = RandomStream.FRand() * TotalWeight;
	for (const FTFDSpawnEnemyEntry& Entry : Phase.Enemies)
	{
		Roll -= Entry.Weight;
		if (Roll < 0.0)
		{
			return Entry.EnemyClass;
		}
	}
	return Phase.Enemies.Last().EnemyClass;
}

void ATFDEnemySpawnDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ProcessSpawnQueue();
}

int32 ATFDEnemySpawnDirector::GetPendingPathCount() const
{
	int32 Count = 0;
	for (const FPendingSpawn& Request : PendingSpawns)
	{
		Count += Request.Stage == ESpawnRequestStage::PathPending ? 1 : 0;
	}
	return Count;
}

void ATFDEnemySpawnDirector::CancelPendingSpawns()
{
	// 이미 실행 중인 경로 요청은 취소되지 않을 수 있으므로 결과의 ID/세대도 검사합니다.
	for (const FPendingSpawn& Request : PendingSpawns)
	{
		if (Request.Stage == ESpawnRequestStage::PathPending)
		{
			if (UNavigationSystemV1* Navigation = Request.Navigation.Get())
			{
				Navigation->AbortAsyncFindPathRequest(Request.PathQueryId);
			}
		}
	}
	PendingSpawns.Reset();
	QueueCursor = 0;
	SetActorTickEnabled(false);
}

void ATFDEnemySpawnDirector::RemovePendingSpawn(uint64 RequestId)
{
	const int32 Index = PendingSpawns.IndexOfByPredicate([RequestId](const FPendingSpawn& Item) { return Item.Id == RequestId; });
	if (Index == INDEX_NONE)
	{
		return;
	}
	const FPendingSpawn& Request = PendingSpawns[Index];
	if (Request.Stage == ESpawnRequestStage::PathPending)
	{
		if (UNavigationSystemV1* Navigation = Request.Navigation.Get())
		{
			Navigation->AbortAsyncFindPathRequest(Request.PathQueryId);
		}
	}
	PendingSpawns.RemoveAt(Index);
	if (PendingSpawns.IsEmpty())
	{
		QueueCursor = 0;
		SetActorTickEnabled(false);
	}
}

void ATFDEnemySpawnDirector::ProcessSpawnQueue()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(TFD_ProcessSpawnQueue);
	LastFramePositionChecks = 0;
	LastFrameSpawnAttempts = 0;
	if (!HasAuthority() || GetNetMode() == NM_Client || !bIsSpawning || !ActiveProfile)
	{
		CancelPendingSpawns();
		return;
	}
	const float Elapsed = GetElapsedSeconds();
	if (Elapsed >= SurvivalDuration)
	{
		StopSpawningInternal(true);
		return;
	}
	if (ActiveProfile->FindPhaseIndex(Elapsed) != CurrentPhaseIndex)
	{
		UpdateSpawning();
		return;
	}
	const uint32 Generation = RunGeneration;
	const int32 AliveLimit = ActiveProfile->Phases[CurrentPhaseIndex].MaxAliveEnemies;
	const int32 CheckLimit = FMath::Clamp(MaxPositionChecksPerFrame, 1, 64);
	const int32 SpawnLimit = FMath::Clamp(MaxSpawnAttemptsPerFrame, 1, 32);
	const float WorkMs = FMath::IsFinite(SpawnWorkBudgetMs) ? FMath::Max(0.1f, SpawnWorkBudgetMs) : 1.f;
	const double Deadline = FPlatformTime::Seconds() + WorkMs / 1000.0;
	const float AllowedMovement = FMath::IsFinite(MaxAnchorMovementDuringQuery)
		? FMath::Max(1.f, MaxAnchorMovementDuringQuery) : 150.f;
	TArray<APawn*> Anchors;
	TArray<APawn*> ProtectedPlayers;
	GatherPlayers(Anchors, ProtectedPlayers);

	// 생성 이벤트에서 Stop/Start를 호출할 수 있으므로 반복 중 요청 참조를 보관하지 않습니다.
	TArray<uint64, TInlineAllocator<64>> RequestIds;
	const int32 Count = PendingSpawns.Num();
	for (int32 Offset = 0; Offset < Count; ++Offset)
	{
		RequestIds.Add(PendingSpawns[(QueueCursor + Offset) % Count].Id);
	}
	QueueCursor = Count ? (QueueCursor + CheckLimit) % Count : 0;
	for (uint64 Id : RequestIds)
	{
		if (FPlatformTime::Seconds() >= Deadline)
		{
			break;
		}
		FPendingSpawn* Request = PendingSpawns.FindByPredicate([Id](const FPendingSpawn& Item) { return Item.Id == Id; });
		if (!Request)
		{
			continue;
		}
		if (Elapsed >= Request->ExpiresAt)
		{
			++ExpiredSpawnRequests;
			RemovePendingSpawn(Id);
			continue;
		}
		if (!IsEligibleSpawnAnchor(Request->Anchor.Get()) || AliveEnemyCount >= AliveLimit)
		{
			RemovePendingSpawn(Id);
			continue;
		}
		if (Request->Stage == ESpawnRequestStage::Candidate)
		{
			if (Request->Attempts >= ActiveProfile->PositionAttempts)
			{
				++FailedSpawnRequests;
				RemovePendingSpawn(Id);
				continue;
			}
			if (LastFramePositionChecks >= CheckLimit
				|| (bUseAsyncPathfinding && GetPendingPathCount() >= FMath::Clamp(MaxConcurrentPathRequests, 1, 32)))
			{
				continue;
			}
			++LastFramePositionChecks;
			++Request->Attempts;
			PrepareCandidate(*Request, ProtectedPlayers);
			continue;
		}
		if (Request->Stage != ESpawnRequestStage::Ready || LastFrameSpawnAttempts >= SpawnLimit
			|| LastFramePositionChecks >= CheckLimit)
		{
			continue;
		}
		++LastFramePositionChecks;
		++LastFrameSpawnAttempts;
		const ATFDEnemyBase* EnemyDefault = Request->EnemyClass.GetDefaultObject();
		const bool bPathStillValid = Request->NavData.IsValid() && Request->Path.IsValid()
			&& Request->Path->IsValid() && !Request->Path->IsPartial();
		const bool bAnchorStayedNear = FVector::DistSquared(Request->Anchor->GetNavAgentLocation(), Request->AnchorLocation)
			<= FMath::Square(static_cast<double>(AllowedMovement));
		if (!bPathStillValid || !bAnchorStayedNear
			|| !IsSpawnLocationClear(EnemyDefault, Request->Anchor.Get(), ProtectedPlayers, Request->Transform.GetLocation()))
		{
			Request->Path.Reset();
			Request->Stage = ESpawnRequestStage::Candidate;
			continue;
		}
		const FPendingSpawn Prepared = *Request;
		RemovePendingSpawn(Id);
		SpawnPreparedEnemy(Prepared);
		if (!bIsSpawning || RunGeneration != Generation || IsActorBeingDestroyed())
		{
			return;
		}
	}
	SetActorTickEnabled(!PendingSpawns.IsEmpty());
}

bool ATFDEnemySpawnDirector::IsSpawnLocationClear(const ATFDEnemyBase* EnemyDefault, const APawn* Anchor,
	const TArray<APawn*>& ProtectedPlayers, const FVector& Location) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(TFD_CheckSpawnLocation);
	if (!EnemyDefault || !IsEligibleSpawnAnchor(Anchor))
	{
		return false;
	}
	const double MinSquared = FMath::Square(static_cast<double>(ActiveProfile->MinSpawnDistance));
	const double MaxSquared = FMath::Square(static_cast<double>(ActiveProfile->MaxSpawnDistance));
	if (FVector::DistSquared2D(Location, Anchor->GetNavAgentLocation()) > MaxSquared)
	{
		return false;
	}
	for (const APawn* Player : ProtectedPlayers)
	{
		if (IsValid(Player) && FVector::DistSquared2D(Location, Player->GetActorLocation()) < MinSquared)
		{
			return false;
		}
	}
	const UCapsuleComponent* Capsule = EnemyDefault->GetCapsuleComponent();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(TFDEnemySpawn), false);
	return !GetWorld()->OverlapBlockingTestByChannel(Location, FQuat::Identity, Capsule->GetCollisionObjectType(),
		FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight()),
		Params, FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
}

void ATFDEnemySpawnDirector::PrepareCandidate(FPendingSpawn& Request, const TArray<APawn*>& ProtectedPlayers)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(TFD_PrepareSpawnCandidate);
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ATFDEnemyBase* EnemyDefault = Request.EnemyClass.GetDefaultObject();
	if (!Navigation || !EnemyDefault)
	{
		Request.Attempts = ActiveProfile->PositionAttempts;
		return;
	}
	const FVector Origin = Request.Anchor->GetNavAgentLocation();
	const ANavigationData* NavData = Navigation->GetNavDataForProps(EnemyDefault->GetNavAgentPropertiesRef(), Origin);
	FNavLocation AnchorLocation;
	if (!NavData || !Navigation->ProjectPointToNavigation(Origin, AnchorLocation,
		ActiveProfile->NavigationProjectionExtent, NavData))
	{
		return;
	}
	const double MinSquared = FMath::Square(static_cast<double>(ActiveProfile->MinSpawnDistance));
	const double MaxSquared = FMath::Square(static_cast<double>(ActiveProfile->MaxSpawnDistance));
	const float Angle = RandomStream.FRandRange(0.f, 2.f * PI);
	const double Distance = FMath::Sqrt(FMath::Lerp(MinSquared, MaxSquared, RandomStream.FRand()));
	const FVector Candidate = Origin + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.f);
	FNavLocation Projected;
	if (!Navigation->ProjectPointToNavigation(Candidate, Projected, ActiveProfile->NavigationProjectionExtent, NavData))
	{
		return;
	}
	const FVector Location = Projected.Location + FVector(0.f, 0.f, EnemyDefault->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f);
	if (!IsSpawnLocationClear(EnemyDefault, Request.Anchor.Get(), ProtectedPlayers, Location))
	{
		return;
	}
	Request.Transform = FTransform(FRotator(0.f, (Origin - Projected.Location).Rotation().Yaw, 0.f), Location);
	Request.AnchorLocation = Origin;
	Request.Navigation = Navigation;
	Request.NavData = NavData;
	Request.Path.Reset();
	FPathFindingQuery Query(this, *NavData, Projected.Location, AnchorLocation.Location, NavData->GetDefaultQueryFilter());
	Query.SetAllowPartialPaths(false);
	if (!bUseAsyncPathfinding)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(TFD_SyncSpawnPath);
		const FPathFindingResult Result = Navigation->FindPathSync(EnemyDefault->GetNavAgentPropertiesRef(), Query);
		if (Result.IsSuccessful() && Result.Path.IsValid() && Result.Path->IsValid() && !Result.Path->IsPartial())
		{
			Request.Path = Result.Path;
			Request.Path->EnableRecalculationOnInvalidation(false);
			Request.Stage = ESpawnRequestStage::Ready;
		}
		return;
	}
	const uint64 Id = Request.Id;
	const uint32 Generation = RunGeneration;
	Request.Stage = ESpawnRequestStage::PathPending;
	Request.PathQueryId = Navigation->FindPathAsync(EnemyDefault->GetNavAgentPropertiesRef(), Query,
		FNavPathQueryDelegate::CreateWeakLambda(this,
			[this, Id, Generation](uint32 QueryId, ENavigationQueryResult::Type Result, FNavPathSharedPtr Path)
			{
				// 엔진 NavigationSystem은 완료 결과를 게임 스레드에서 전달합니다. 여기서는 생성하지 않습니다.
				HandlePathResult(Id, Generation, QueryId, Result == ENavigationQueryResult::Success, Path);
			}));
	if (Request.PathQueryId == INVALID_NAVQUERYID)
	{
		Request.Stage = ESpawnRequestStage::Candidate;
	}
}

void ATFDEnemySpawnDirector::HandlePathResult(uint64 RequestId, uint32 Generation, uint32 QueryId,
	bool bSucceeded, const TSharedPtr<FNavigationPath, ESPMode::ThreadSafe>& Path)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(TFD_SpawnPathResult);
	check(IsInGameThread());
	if (!bIsSpawning || RunGeneration != Generation || IsActorBeingDestroyed())
	{
		return;
	}
	FPendingSpawn* Request = PendingSpawns.FindByPredicate([RequestId](const FPendingSpawn& Item) { return Item.Id == RequestId; });
	if (!Request || Request->Stage != ESpawnRequestStage::PathPending || Request->PathQueryId != QueryId)
	{
		return;
	}
	Request->PathQueryId = INVALID_NAVQUERYID;
	Request->Stage = ESpawnRequestStage::Candidate;
	if (bSucceeded && Path.IsValid() && Path->IsValid() && !Path->IsPartial())
	{
		Request->Path = Path;
		Request->Path->EnableRecalculationOnInvalidation(false);
		Request->Stage = ESpawnRequestStage::Ready;
	}
}

void ATFDEnemySpawnDirector::SpawnPreparedEnemy(const FPendingSpawn& Request)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(TFD_SpawnEnemyActor);
	const uint32 Generation = RunGeneration;
	ATFDEnemyBase* Enemy = GetWorld()->SpawnActorDeferred<ATFDEnemyBase>(Request.EnemyClass, Request.Transform,
		nullptr, nullptr, ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding);
	if (!Enemy)
	{
		++FailedSpawnRequests;
		return;
	}
	Enemy->SetReplicates(true);
	Enemy->SetReplicateMovement(true);
	AliveEnemies.Add(Enemy);
	AliveEnemyCount = AliveEnemies.Num();
	Enemy->OnEnemyDied.AddDynamic(this, &ThisClass::HandleEnemyDied);
	Enemy->OnEndPlay.AddDynamic(this, &ThisClass::HandleEnemyEndPlay);
	Enemy->FinishSpawning(Request.Transform);
	if (!IsValid(Enemy) || Enemy->IsActorBeingDestroyed())
	{
		UnregisterEnemy(Enemy);
	}
	else if (bIsSpawning && RunGeneration == Generation && AliveEnemies.Contains(Enemy))
	{
		OnEnemySpawned.Broadcast(Enemy);
	}
	ForceNetUpdate();
}

void ATFDEnemySpawnDirector::HandleEnemyDied(ATFDEnemyBase* Enemy, AActor* Killer)
{
	UnregisterEnemy(Enemy);
}

void ATFDEnemySpawnDirector::HandleEnemyEndPlay(AActor* Actor, EEndPlayReason::Type Reason)
{
	UnregisterEnemy(Cast<ATFDEnemyBase>(Actor));
}

void ATFDEnemySpawnDirector::UnregisterEnemy(ATFDEnemyBase* Enemy)
{
	// 사망 알림과 EndPlay가 중복되어도 같은 적은 한 번만 차감합니다.
	if (!Enemy || AliveEnemies.Remove(Enemy) == 0)
	{
		return;
	}
	Enemy->OnEnemyDied.RemoveDynamic(this, &ThisClass::HandleEnemyDied);
	Enemy->OnEndPlay.RemoveDynamic(this, &ThisClass::HandleEnemyEndPlay);
	AliveEnemyCount = AliveEnemies.Num();
	ForceNetUpdate();
}

void ATFDEnemySpawnDirector::PruneInvalidEnemies()
{
	for (auto It = AliveEnemies.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}
	AliveEnemyCount = AliveEnemies.Num();
}

void ATFDEnemySpawnDirector::DrawAliveEnemies() const
{
#if ENABLE_DRAW_DEBUG
	for (const TWeakObjectPtr<ATFDEnemyBase>& Entry : AliveEnemies)
	{
		if (const ATFDEnemyBase* Enemy = Entry.Get())
		{
			const UCapsuleComponent* Capsule = Enemy->GetCapsuleComponent();
			DrawDebugCapsule(GetWorld(), Capsule->GetComponentLocation(), Capsule->GetScaledCapsuleHalfHeight(),
				Capsule->GetScaledCapsuleRadius(), Capsule->GetComponentQuat(), FColor::Green, false, UpdateInterval * 1.5f);
		}
	}
#endif
}
