#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TFDBattleStartTrigger.generated.h"

class UBoxComponent;
class UPrimitiveComponent;
class APawn;

/** 생존 플레이어가 진입하면 서버 GameMode의 StartBattle을 한 번 호출합니다. */
UCLASS()
class TFDCLONE_API ATFDBattleStartTrigger : public AActor
{
	GENERATED_BODY()

public:
	ATFDBattleStartTrigger();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 맵에서 컴포넌트의 Box Extent 또는 액터 Scale로 영역 크기를 조정합니다.
	UPROPERTY(VisibleAnywhere, Category="TFD|Battle")
	TObjectPtr<UBoxComponent> TriggerBox;

private:
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void CheckOverlappingPlayers();
	void TryStartForPlayer(APawn* Pawn);
	void DisableTrigger();

	FTimerHandle ReadinessTimer;
	bool bFinished = false;
};
