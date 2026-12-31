// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TFDCloneGameMode.generated.h"

class ATFDEnemySpawnDirector;

// 생존 전투 상태. SurvivalCompleted는 보스 처치/최종 클리어와 별개입니다.
UENUM(BlueprintType)
enum class ETFDBattleState : uint8
{
	Waiting,
	InProgress,
	Stopped,
	SurvivalCompleted
};

DECLARE_MULTICAST_DELEGATE_OneParam(FTFDBattleStateChanged, ETFDBattleState);

/** 서버의 전투 시작/중단 창구. 테스트 자동 시작은 명시적으로 활성화해야 합니다. */
UCLASS(abstract)
class TFDCLONE_API ATFDCloneGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATFDCloneGameMode();

	// 서버에서 준비 완료 후 호출합니다. 성공했을 때만 InProgress로 전환합니다.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="TFD|Battle")
	bool StartBattle();

	// 신규 스폰만 중단합니다. 중단 후 같은 월드에서 재시작/이어하기는 지원하지 않습니다.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="TFD|Battle")
	bool StopBattle();

	UFUNCTION(BlueprintPure, Category="TFD|Battle")
	ETFDBattleState GetBattleState() const { return BattleState; }

	FString GetBattleStatus() const;

	// 서버 전용 알림. 클라이언트 UI용 상태 복제는 이후 GameState에서 연결합니다.
	FTFDBattleStateChanged OnBattleStateChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 테스트 맵 전용. 한 명의 생존 플레이어 Pawn만 확인하며 전원 준비 판정은 하지 않습니다.
	// Shipping 빌드에서는 무시합니다. 정식 준비 시스템 연결 시 이 옵션을 끕니다.
	UPROPERTY(EditDefaultsOnly, Category="TFD|Battle|Testing", meta=(DisplayName="Auto Start Battle For Testing"))
	bool bAutoStartBattleForTesting = false;

	// 게임 시간 기준 대기 제한. 플레이어/Director가 준비되지 않으면 로그를 남기고 종료합니다.
	UPROPERTY(EditDefaultsOnly, Category="TFD|Battle|Testing", meta=(ClampMin="1.0", Units="s", EditCondition="bAutoStartBattleForTesting"))
	float AutoStartWaitTimeout = 30.f;

private:
	void TryAutoStartBattleForTesting();
	void FinishBattle(ETFDBattleState FinalState, bool bStopDirector);
	void UnbindSpawnDirector();
	void HandleSurvivalFinished();
	void HandleSpawningStopped();

	UFUNCTION()
	void HandleSpawnDirectorEndPlay(AActor* Actor, EEndPlayReason::Type Reason);

	UPROPERTY(VisibleInstanceOnly, Category="TFD|Battle")
	ETFDBattleState BattleState = ETFDBattleState::Waiting;

	TWeakObjectPtr<ATFDEnemySpawnDirector> BattleSpawnDirector;
	FDelegateHandle SurvivalFinishedHandle;
	FDelegateHandle SpawningStoppedHandle;
	FTimerHandle AutoStartBattleTimer;
	double AutoStartDeadline = 0.0;
	bool bStartingBattle = false;
	bool bEndingPlay = false;
};



