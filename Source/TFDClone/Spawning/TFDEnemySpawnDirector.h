#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TFDEnemySpawnDirector.generated.h"

class ATFDEnemyBase;
class UTFDEnemySpawnProfile;
class UNavigationSystemV1;
class ANavigationData;
struct FNavigationPath;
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
	virtual void Tick(float DeltaSeconds) override;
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

	// 위치/충돌 확인과 액터 생성은 게임 스레드에서, 경로 탐색만 엔진 비동기 API에서 처리합니다.
	UPROPERTY(EditAnywhere, Category="Spawning|Performance")
	bool bUseAsyncPathfinding = true;

	// 후보 검사와 생성 직전 재검사를 합친 프레임당 상한입니다.
	UPROPERTY(EditAnywhere, Category="Spawning|Performance", meta=(ClampMin="1", ClampMax="64"))
	int32 MaxPositionChecksPerFrame = 4;

	UPROPERTY(EditAnywhere, Category="Spawning|Performance", meta=(ClampMin="1", ClampMax="32"))
	int32 MaxSpawnAttemptsPerFrame = 2;

	UPROPERTY(EditAnywhere, Category="Spawning|Performance", meta=(ClampMin="1", ClampMax="32"))
	int32 MaxConcurrentPathRequests = 4;

	// 후보 대기/경로 확인/생성 대기를 합친 요청 수이며, 각 요청이 생존 상한 한 자리를 예약합니다.
	UPROPERTY(EditAnywhere, Category="Spawning|Performance", meta=(ClampMin="1", ClampMax="256"))
	int32 MaxPendingSpawnRequests = 32;

	UPROPERTY(EditAnywhere, Category="Spawning|Performance", meta=(ClampMin="0.25", Units="s"))
	float SpawnRequestTimeout = 3.f;

	// 개별 엔진 호출을 중간에 중단하지 않는 소프트 시간 예산입니다.
	UPROPERTY(EditAnywhere, Category="Spawning|Performance", meta=(ClampMin="0.1"))
	float SpawnWorkBudgetMs = 1.f;

	UPROPERTY(EditAnywhere, Category="Spawning|Performance", meta=(ClampMin="1", Units="cm"))
	float MaxAnchorMovementDuringQuery = 150.f;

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

	// 서버 로컬 진단 값이며 클라이언트로 복제하지 않습니다.
	UFUNCTION(BlueprintPure, Category="Spawning|Performance")
	int32 GetPendingSpawnCount() const { return PendingSpawns.Num(); }

	UFUNCTION(BlueprintPure, Category="Spawning|Performance")
	int32 GetPendingPathCount() const;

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
	friend class FTFDSpawnQueueTest;

	enum class ESpawnRequestStage : uint8 { Candidate, PathPending, Ready };
	struct FPendingSpawn
	{
		uint64 Id = 0;
		uint32 PathQueryId = 0;
		int32 Attempts = 0;
		float ExpiresAt = 0.f;
		ESpawnRequestStage Stage = ESpawnRequestStage::Candidate;
		TWeakObjectPtr<APawn> Anchor;
		TSubclassOf<ATFDEnemyBase> EnemyClass;
		TWeakObjectPtr<UNavigationSystemV1> Navigation;
		TWeakObjectPtr<const ANavigationData> NavData;
		FVector AnchorLocation = FVector::ZeroVector;
		FTransform Transform;
		TSharedPtr<FNavigationPath, ESPMode::ThreadSafe> Path;
	};

	void StopSpawningInternal(bool bSurvivalCompleted);
	void UpdateSpawning();
	void SpawnBatch(const FTFDSpawnPhase& Phase);
	TSubclassOf<ATFDEnemyBase> ChooseEnemyClass(const FTFDSpawnPhase& Phase);
	void ProcessSpawnQueue();
	void PrepareCandidate(FPendingSpawn& Request, const TArray<APawn*>& ProtectedPlayers);
	bool IsSpawnLocationClear(const ATFDEnemyBase* EnemyDefault, const APawn* Anchor,
		const TArray<APawn*>& ProtectedPlayers, const FVector& Location) const;
	void HandlePathResult(uint64 RequestId, uint32 Generation, uint32 QueryId, bool bSucceeded,
		const TSharedPtr<FNavigationPath, ESPMode::ThreadSafe>& Path);
	void SpawnPreparedEnemy(const FPendingSpawn& Request);
	void CancelPendingSpawns();
	void RemovePendingSpawn(uint64 RequestId);
	void GatherPlayers(TArray<APawn*>& Anchors, TArray<APawn*>& ProtectedPlayers) const;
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
	TArray<FPendingSpawn> PendingSpawns;
	uint64 NextRequestId = 0;
	int32 QueueCursor = 0;

	UPROPERTY(VisibleInstanceOnly, Category="Spawning|Performance")
	int32 LastFramePositionChecks = 0;

	UPROPERTY(VisibleInstanceOnly, Category="Spawning|Performance")
	int32 LastFrameSpawnAttempts = 0;

	UPROPERTY(VisibleInstanceOnly, Category="Spawning|Performance")
	int32 ExpiredSpawnRequests = 0;

	UPROPERTY(VisibleInstanceOnly, Category="Spawning|Performance")
	int32 FailedSpawnRequests = 0;
	FTimerHandle UpdateTimer;
	FRandomStream RandomStream;
	float NextSpawnTime = 0.f;
	uint32 RunGeneration = 0;
	int32 NextAnchorIndex = 0;
	static constexpr float UpdateInterval = 0.25f;
};
