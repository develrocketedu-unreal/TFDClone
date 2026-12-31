#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TFDEnemySpawnDirector.generated.h"

class ATFDEnemyBase;
class UTFDEnemySpawnProfile;
struct FTFDSpawnPhase;

DECLARE_MULTICAST_DELEGATE_OneParam(FTFDEnemySpawned, ATFDEnemyBase*);
DECLARE_MULTICAST_DELEGATE(FTFDSurvivalFinished);
DECLARE_MULTICAST_DELEGATE(FTFDSpawningStopped);

/** 서버에서만 적을 생성합니다. 추적/공격/사망 판정은 적 클래스의 책임입니다. */
UCLASS()
class TFDCLONE_API ATFDEnemySpawnDirector : public AActor
{
	GENERATED_BODY()

public:
	ATFDEnemySpawnDirector();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Null이면 UTFDEnemySpawnProfile 생성자의 C++ 기본 설정을 사용합니다.
	UPROPERTY(EditAnywhere, Category="Spawning")
	TObjectPtr<UTFDEnemySpawnProfile> SpawnProfile;

	// 테스트 맵에서만 사용. 실제 전투는 GameMode가 StartSpawning()을 호출합니다.
	UPROPERTY(EditAnywhere, Category="Spawning")
	bool bAutoStart = false;

	// 서버 화면에 생존 적의 캡슐을 표시합니다. 메시 없는 기본 적도 확인할 수 있습니다.
	UPROPERTY(EditAnywhere, Category="Spawning|Debug")
	bool bDrawDebug = false;

	// 중복 실행은 거부합니다. Stop 후 재시작해도 기존 생존 적은 상한에 포함됩니다.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Spawning")
	bool StartSpawning();

	// 신규 생성만 중단합니다. 기존 적 파괴/보상 지급/보스 생성은 하지 않습니다.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Spawning")
	void StopSpawning();

	UFUNCTION(BlueprintPure, Category="Spawning")
	float GetElapsedSeconds() const;

	UFUNCTION(BlueprintPure, Category="Spawning")
	bool IsSpawning() const { return bIsSpawning; }

	UFUNCTION(BlueprintPure, Category="Spawning")
	int32 GetAliveEnemyCount() const { return AliveEnemyCount; }

	UFUNCTION(BlueprintPure, Category="Spawning")
	int32 GetCurrentPhaseIndex() const { return CurrentPhaseIndex; }

	// 시작 조건 검사에 사용합니다. 준비 완료/전멸 판정은 GameMode 측에서 결정합니다.
	bool HasEligiblePlayers() const;

	// C++ 이벤트. 서버에서만 발생하며 클라이언트에 멀티캐스트하지 않습니다.
	FTFDEnemySpawned OnEnemySpawned;
	FTFDSurvivalFinished OnSurvivalFinished;
	// 수동/비정상 중단 알림. 생존 시간 완료 시에는 OnSurvivalFinished만 발생합니다.
	FTFDSpawningStopped OnSpawningStopped;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 사망/관전 상태 규약이 달라지면 이 함수만 파생 클래스에서 변경합니다.
	virtual bool IsEligibleSpawnAnchor(const APawn* Pawn) const;

private:
	void StopSpawningInternal(bool bSurvivalCompleted);
	void UpdateSpawning();
	void SpawnBatch(const FTFDSpawnPhase& Phase);
	TSubclassOf<ATFDEnemyBase> ChooseEnemyClass(const FTFDSpawnPhase& Phase);
	bool FindSpawnTransform(const ATFDEnemyBase* EnemyDefault, const APawn* Anchor,
		const TArray<APawn*>& ProtectedPlayers, FTransform& OutTransform);
	void UnregisterEnemy(ATFDEnemyBase* Enemy);
	void PruneInvalidEnemies();
	void DrawAliveEnemies() const;
	float GetServerTime() const;

	UFUNCTION()
	void HandleEnemyDied(ATFDEnemyBase* Enemy, AActor* Killer);

	UFUNCTION()
	void HandleEnemyEndPlay(AActor* Actor, EEndPlayReason::Type Reason);

	// 시작 시 복사하여 원본 설정 변경이 진행 중인 전투에 영향을 주지 않게 합니다.
	UPROPERTY(Transient)
	TObjectPtr<UTFDEnemySpawnProfile> ActiveProfile;

	UPROPERTY(Replicated)
	bool bIsSpawning = false;

	UPROPERTY(Replicated)
	int32 AliveEnemyCount = 0;

	UPROPERTY(Replicated)
	int32 CurrentPhaseIndex = INDEX_NONE;

	UPROPERTY(Replicated)
	float StartServerTime = 0.f;

	UPROPERTY(Replicated)
	float StoppedElapsedSeconds = 0.f;

	UPROPERTY(Replicated)
	float SurvivalDuration = 0.f;

	TSet<TWeakObjectPtr<ATFDEnemyBase>> AliveEnemies;
	FTimerHandle UpdateTimer;
	FRandomStream RandomStream;
	float NextSpawnTime = 0.f;
	uint32 RunGeneration = 0;
	int32 NextAnchorIndex = 0;
	static constexpr float UpdateInterval = 0.25f;
};
