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
#include "Spawning/TFDEnemySpawnProfile.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogTFDSpawning, Log, All);

ATFDEnemySpawnDirector::ATFDEnemySpawnDirector()
{
	PrimaryActorTick.bCanEverTick = false;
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
	if (!IsValid(Pawn) || !Pawn->IsPlayerControlled() || Pawn->IsA<ASpectatorPawn>())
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

void ATFDEnemySpawnDirector::SpawnBatch(const FTFDSpawnPhase& Phase)
{
	TArray<APawn*> Anchors;
	TArray<APawn*> ProtectedPlayers;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Controller = It->Get();
		APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		if (IsValid(Pawn))
		{
			ProtectedPlayers.Add(Pawn);
			if (!Controller->IsInState(NAME_Spectating) && IsEligibleSpawnAnchor(Pawn))
			{
				Anchors.Add(Pawn);
			}
		}
	}
	if (Anchors.IsEmpty())
	{
		return; // 플레이어가 없어도 시간은 진행합니다. 전멸 판정은 GameMode의 책임입니다.
	}
	const int32 Budget = FMath::Min(Phase.EnemiesPerBatch, FMath::Max(0, Phase.MaxAliveEnemies - AliveEnemyCount));
	const uint32 BatchGeneration = RunGeneration;
	for (int32 Index = 0; Index < Budget; ++Index)
	{
		if (!bIsSpawning || RunGeneration != BatchGeneration || AliveEnemyCount >= Phase.MaxAliveEnemies)
		{
			break;
		}
		NextAnchorIndex %= Anchors.Num();
		APawn* Anchor = Anchors[NextAnchorIndex++];
		if (!IsEligibleSpawnAnchor(Anchor))
		{
			continue;
		}
		const TSubclassOf<ATFDEnemyBase> EnemyClass = ChooseEnemyClass(Phase);
		const ATFDEnemyBase* EnemyDefault = EnemyClass.GetDefaultObject();
		FTransform SpawnTransform;
		if (!FindSpawnTransform(EnemyDefault, Anchor, ProtectedPlayers, SpawnTransform))
		{
			continue;
		}
		// BeginPlay에서 즉시 죽거나 제거되어도 놓치지 않도록 먼저 등록합니다.
		ATFDEnemyBase* Enemy = GetWorld()->SpawnActorDeferred<ATFDEnemyBase>(EnemyClass, SpawnTransform,
			nullptr, nullptr, ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding);
		if (!Enemy)
		{
			continue;
		}
		Enemy->SetReplicates(true);
		Enemy->SetReplicateMovement(true);
		AliveEnemies.Add(Enemy);
		AliveEnemyCount = AliveEnemies.Num();
		Enemy->OnEnemyDied.AddDynamic(this, &ThisClass::HandleEnemyDied);
		Enemy->OnEndPlay.AddDynamic(this, &ThisClass::HandleEnemyEndPlay);
		Enemy->FinishSpawning(SpawnTransform);
		if (!IsValid(Enemy) || Enemy->IsActorBeingDestroyed())
		{
			UnregisterEnemy(Enemy);
			continue;
		}
		if (AliveEnemies.Contains(Enemy))
		{
			OnEnemySpawned.Broadcast(Enemy);
		}
	}
	ForceNetUpdate();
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

bool ATFDEnemySpawnDirector::FindSpawnTransform(const ATFDEnemyBase* EnemyDefault, const APawn* Anchor,
	const TArray<APawn*>& ProtectedPlayers, FTransform& OutTransform)
{
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Navigation || !EnemyDefault)
	{
		return false;
	}
	const FVector Origin = Anchor->GetNavAgentLocation();
	const ANavigationData* NavData = Navigation->GetNavDataForProps(EnemyDefault->GetNavAgentPropertiesRef(), Origin);
	FNavLocation AnchorLocation;
	if (!NavData || !Navigation->ProjectPointToNavigation(Origin, AnchorLocation,
		ActiveProfile->NavigationProjectionExtent, NavData))
	{
		return false;
	}
	const UCapsuleComponent* Capsule = EnemyDefault->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const double MinDistanceSquared = FMath::Square(static_cast<double>(ActiveProfile->MinSpawnDistance));
	const double MaxDistanceSquared = FMath::Square(static_cast<double>(ActiveProfile->MaxSpawnDistance));
	for (int32 Attempt = 0; Attempt < ActiveProfile->PositionAttempts; ++Attempt)
	{
		const float Angle = RandomStream.FRandRange(0.f, 2.f * PI);
		// 면적 기준 균등 분포로 원환 내부의 후보를 선택합니다.
		const double Distance = FMath::Sqrt(FMath::Lerp(MinDistanceSquared, MaxDistanceSquared, RandomStream.FRand()));
		const FVector Candidate = Origin + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.f);
		FNavLocation Projected;
		if (!Navigation->ProjectPointToNavigation(Candidate, Projected, ActiveProfile->NavigationProjectionExtent, NavData))
		{
			continue;
		}
		if (FVector::DistSquared2D(Projected.Location, Origin) > MaxDistanceSquared)
		{
			continue;
		}
		const bool bTooClose = ProtectedPlayers.ContainsByPredicate([&](const APawn* Player)
		{
			return IsValid(Player) && FVector::DistSquared2D(Projected.Location, Player->GetActorLocation()) < MinDistanceSquared;
		});
		if (bTooClose)
		{
			continue;
		}
		const FVector SpawnLocation = Projected.Location + FVector(0.f, 0.f, HalfHeight + 2.f);
		const FCollisionQueryParams CollisionParams(SCENE_QUERY_STAT(TFDEnemySpawn), false);
		if (GetWorld()->OverlapBlockingTestByChannel(SpawnLocation, FQuat::Identity, Capsule->GetCollisionObjectType(),
			FCollisionShape::MakeCapsule(Radius, HalfHeight), CollisionParams,
			FCollisionResponseParams(Capsule->GetCollisionResponseToChannels())))
		{
			continue;
		}
		FPathFindingQuery Query(this, *NavData, Projected.Location, AnchorLocation.Location, NavData->GetDefaultQueryFilter());
		Query.SetAllowPartialPaths(false);
		if (!Navigation->TestPathSync(Query))
		{
			continue;
		}
		const FRotator Facing = (Origin - Projected.Location).Rotation();
		OutTransform = FTransform(FRotator(0.f, Facing.Yaw, 0.f), SpawnLocation);
		return true;
	}
	return false;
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
