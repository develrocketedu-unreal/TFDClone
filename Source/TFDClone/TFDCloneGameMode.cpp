#include "TFDCloneGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/OutputDevice.h"
#include "Player/TFDPlayerState.h"
#include "Spawning/TFDEnemySpawnDirector.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogTFDBattle, Log, All);

ATFDCloneGameMode::ATFDCloneGameMode()
{
	PlayerStateClass = ATFDPlayerState::StaticClass();
}

void ATFDCloneGameMode::BeginPlay()
{
	Super::BeginPlay();
#if !UE_BUILD_SHIPPING
	if (bAutoStartBattleForTesting && HasAuthority() && GetNetMode() != NM_Client
		&& GetWorld()->IsGameWorld() && !bEndingPlay && BattleState == ETFDBattleState::Waiting)
	{
		const float WaitSeconds = FMath::IsFinite(AutoStartWaitTimeout)
			? FMath::Max(1.f, AutoStartWaitTimeout) : 30.f;
		AutoStartDeadline = GetWorld()->GetTimeSeconds() + WaitSeconds;
		// 다른 액터의 BeginPlay와 플레이어 생성을 기다린 뒤 확인합니다.
		GetWorldTimerManager().SetTimer(AutoStartBattleTimer, this,
			&ThisClass::TryAutoStartBattleForTesting, 0.25f, true);
		UE_LOG(LogTFDBattle, Log, TEXT("Test auto-start enabled: waiting up to %.1fs for one eligible player and one director."), WaitSeconds);
	}
#endif
}

void ATFDCloneGameMode::TryAutoStartBattleForTesting()
{
	if (!bAutoStartBattleForTesting || bEndingPlay || !HasAuthority() || GetNetMode() == NM_Client
		|| BattleState != ETFDBattleState::Waiting)
	{
		GetWorldTimerManager().ClearTimer(AutoStartBattleTimer);
		return;
	}
	if (GetWorld()->GetTimeSeconds() >= AutoStartDeadline)
	{
		GetWorldTimerManager().ClearTimer(AutoStartBattleTimer);
		UE_LOG(LogTFDBattle, Warning, TEXT("Test auto-start timed out waiting for a director and an eligible player. Battle remains Waiting; use tfd.Battle.Start after fixing setup."));
		return;
	}

	ATFDEnemySpawnDirector* Director = nullptr;
	int32 DirectorCount = 0;
	for (TActorIterator<ATFDEnemySpawnDirector> It(GetWorld()); It; ++It)
	{
		if (IsValid(*It) && !It->IsActorBeingDestroyed())
		{
			Director = *It;
			++DirectorCount;
		}
	}
	if (DirectorCount == 0)
	{
		return;
	}
	if (DirectorCount != 1 || Director->bAutoStart || Director->IsSpawning())
	{
		GetWorldTimerManager().ClearTimer(AutoStartBattleTimer);
		UE_LOG(LogTFDBattle, Warning, TEXT("Test auto-start cancelled: keep exactly one director with Auto Start OFF and let GameMode start spawning."));
		return;
	}
	if (!Director->HasActorBegunPlay() || !Director->HasEligiblePlayers())
	{
		return;
	}

	// 설정 오류 시 반복 시도하지 않도록 기존 검증 API를 한 번만 호출합니다.
	GetWorldTimerManager().ClearTimer(AutoStartBattleTimer);
	if (!StartBattle())
	{
		UE_LOG(LogTFDBattle, Warning, TEXT("Test auto-start failed; automatic retries stopped. Inspect LogTFDBattle and LogTFDSpawning."));
	}
}

bool ATFDCloneGameMode::StartBattle()
{
	if (!GetWorld() || !HasAuthority() || GetNetMode() == NM_Client || !GetWorld()->IsGameWorld()
		|| !HasActorBegunPlay() || bEndingPlay)
	{
		UE_LOG(LogTFDBattle, Warning, TEXT("StartBattle rejected: requires a running server game world."));
		return false;
	}
	if (bStartingBattle || BattleState != ETFDBattleState::Waiting)
	{
		UE_LOG(LogTFDBattle, Warning, TEXT("StartBattle rejected: state must be Waiting; restart PIE for a new battle."));
		return false;
	}

	ATFDEnemySpawnDirector* Director = nullptr;
	int32 DirectorCount = 0;
	for (TActorIterator<ATFDEnemySpawnDirector> It(GetWorld()); It; ++It)
	{
		if (IsValid(*It) && !It->IsActorBeingDestroyed())
		{
			Director = *It;
			++DirectorCount;
		}
	}
	if (DirectorCount != 1)
	{
		UE_LOG(LogTFDBattle, Warning, TEXT("StartBattle rejected: expected exactly one spawn director, found %d."), DirectorCount);
		return false;
	}
	if (Director->bAutoStart || Director->IsSpawning())
	{
		UE_LOG(LogTFDBattle, Warning, TEXT("StartBattle rejected: turn off the director's Auto Start and restart PIE."));
		return false;
	}
	if (!Director->HasEligiblePlayers())
	{
		UE_LOG(LogTFDBattle, Warning, TEXT("StartBattle rejected: no possessed, living, non-spectator player Pawn is ready."));
		return false;
	}

	// 최초 배치 생성 중 이벤트에서 StopBattle을 호출하는 경우도 처리합니다.
	GetWorldTimerManager().ClearTimer(AutoStartBattleTimer);
	TGuardValue<bool> StartingGuard(bStartingBattle, true);
	BattleSpawnDirector = Director;
	SurvivalFinishedHandle = Director->OnSurvivalFinished.AddUObject(this, &ThisClass::HandleSurvivalFinished);
	SpawningStoppedHandle = Director->OnSpawningStopped.AddUObject(this, &ThisClass::HandleSpawningStopped);
	Director->OnEndPlay.AddDynamic(this, &ThisClass::HandleSpawnDirectorEndPlay);
	if (!Director->StartSpawning())
	{
		UnbindSpawnDirector();
		UE_LOG(LogTFDBattle, Warning, TEXT("StartBattle failed: inspect LogTFDSpawning for the profile or initialization error."));
		return false;
	}
	if (BattleState != ETFDBattleState::Waiting || bEndingPlay)
	{
		return false;
	}
	if (!IsValid(Director) || Director->IsActorBeingDestroyed() || !Director->IsSpawning())
	{
		FinishBattle(ETFDBattleState::Stopped, false);
		return false;
	}
	BattleState = ETFDBattleState::InProgress;
	UE_LOG(LogTFDBattle, Log, TEXT("Battle state: InProgress. %s"), *GetBattleStatus());
	OnBattleStateChanged.Broadcast(BattleState);
	return BattleState == ETFDBattleState::InProgress;
}

bool ATFDCloneGameMode::StopBattle()
{
	if (!HasAuthority() || GetNetMode() == NM_Client || bEndingPlay
		|| (BattleState != ETFDBattleState::InProgress
			&& !(bStartingBattle && BattleState == ETFDBattleState::Waiting)))
	{
		return false;
	}
	FinishBattle(ETFDBattleState::Stopped, true);
	return true;
}

void ATFDCloneGameMode::FinishBattle(ETFDBattleState FinalState, bool bStopDirector)
{
	if (bEndingPlay || (BattleState != ETFDBattleState::InProgress
		&& !(bStartingBattle && BattleState == ETFDBattleState::Waiting)))
	{
		return;
	}
	UnbindSpawnDirector();
	// 외부 이벤트보다 먼저 최종 상태를 확정하여 중복 중단과 재시작을 막습니다.
	GetWorldTimerManager().ClearTimer(AutoStartBattleTimer);
	BattleState = FinalState;
	if (bStopDirector)
	{
		if (ATFDEnemySpawnDirector* Director = BattleSpawnDirector.Get())
		{
			Director->StopSpawning();
		}
	}
	UE_LOG(LogTFDBattle, Log, TEXT("Battle state changed. %s"), *GetBattleStatus());
	OnBattleStateChanged.Broadcast(BattleState);
}

void ATFDCloneGameMode::HandleSurvivalFinished()
{
	FinishBattle(ETFDBattleState::SurvivalCompleted, false);
}

void ATFDCloneGameMode::HandleSpawningStopped()
{
	FinishBattle(ETFDBattleState::Stopped, false);
}

void ATFDCloneGameMode::HandleSpawnDirectorEndPlay(AActor* Actor, EEndPlayReason::Type Reason)
{
	FinishBattle(ETFDBattleState::Stopped, false);
}

void ATFDCloneGameMode::UnbindSpawnDirector()
{
	if (ATFDEnemySpawnDirector* Director = BattleSpawnDirector.Get())
	{
		Director->OnSurvivalFinished.Remove(SurvivalFinishedHandle);
		Director->OnSpawningStopped.Remove(SpawningStoppedHandle);
		Director->OnEndPlay.RemoveDynamic(this, &ThisClass::HandleSpawnDirectorEndPlay);
	}
	SurvivalFinishedHandle.Reset();
	SpawningStoppedHandle.Reset();
}

void ATFDCloneGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bEndingPlay = true;
	GetWorldTimerManager().ClearTimer(AutoStartBattleTimer);
	UnbindSpawnDirector();
	if (HasAuthority())
	{
		if (ATFDEnemySpawnDirector* Director = BattleSpawnDirector.Get())
		{
			Director->StopSpawning();
		}
	}
	BattleSpawnDirector.Reset();
	Super::EndPlay(EndPlayReason);
}

FString ATFDCloneGameMode::GetBattleStatus() const
{
	const ATFDEnemySpawnDirector* Director = BattleSpawnDirector.Get();
	return FString::Printf(TEXT("State=%s, Director=%s, Spawning=%s, Elapsed=%.2fs, Alive=%d"),
		*UEnum::GetValueAsString(BattleState), *GetNameSafe(Director),
		Director && Director->IsSpawning() ? TEXT("true") : TEXT("false"),
		Director ? Director->GetElapsedSeconds() : 0.f,
		Director ? Director->GetAliveEnemyCount() : 0);
}

#if !UE_BUILD_SHIPPING
namespace
{
	ATFDCloneGameMode* GetBattleGameMode(UWorld* World, FOutputDevice& Output)
	{
		// 선택한 월드에서만 실행합니다. 클라이언트/에디터에서 다른 서버 월드를 찾아 실행하지 않습니다.
		if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_Client)
		{
			Output.Logf(TEXT("Run this command in the standalone/listen-server PIE viewport console (~), not a client/editor world."));
			return nullptr;
		}
		ATFDCloneGameMode* GameMode = Cast<ATFDCloneGameMode>(World->GetAuthGameMode());
		if (!GameMode)
		{
			Output.Logf(TEXT("This world's GameMode must derive from TFDCloneGameMode (for example BP_ThirdPersonGameMode)."));
		}
		return GameMode;
	}

	FAutoConsoleCommand StartBattleCommand(TEXT("tfd.Battle.Start"),
		TEXT("Start the survival battle in the current server game world. Requires one director with Auto Start OFF."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda(
			[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Output)
			{
				if (ATFDCloneGameMode* GameMode = GetBattleGameMode(World, Output))
				{
					const bool bStarted = GameMode->StartBattle();
					Output.Logf(TEXT("StartBattle: %s. %s"), bStarted ? TEXT("started") : TEXT("rejected; see LogTFDBattle"),
						*GameMode->GetBattleStatus());
				}
			}), ECVF_Cheat);

	FAutoConsoleCommand StopBattleCommand(TEXT("tfd.Battle.Stop"),
		TEXT("Stop new enemy spawning. Existing enemies remain. Restart PIE to begin a new battle."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda(
			[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Output)
			{
				if (ATFDCloneGameMode* GameMode = GetBattleGameMode(World, Output))
				{
					const bool bStopped = GameMode->StopBattle();
					Output.Logf(TEXT("StopBattle: %s. %s"), bStopped ? TEXT("stopped") : TEXT("no active battle"),
						*GameMode->GetBattleStatus());
				}
			}), ECVF_Cheat);

	FAutoConsoleCommand BattleStatusCommand(TEXT("tfd.Battle.Status"),
		TEXT("Print the server battle state, spawn state, elapsed seconds and managed living enemy count."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda(
			[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Output)
			{
				if (ATFDCloneGameMode* GameMode = GetBattleGameMode(World, Output))
				{
					Output.Logf(TEXT("%s"), *GameMode->GetBattleStatus());
				}
			}), ECVF_Cheat);
}
#endif
