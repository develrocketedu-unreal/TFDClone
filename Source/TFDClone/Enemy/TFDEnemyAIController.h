#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "TFDEnemyAIController.generated.h"

UCLASS()
class TFDCLONE_API ATFDEnemyAIController : public AAIController
{
	GENERATED_BODY()
	
protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	
	void UpdateChase();
	
	APawn* FindNearestPlayer() const;
	
	UPROPERTY(EditDefaultsOnly, Category = "TFD")
	float ChaseInterval = 0.5f;
	
	UPROPERTY(EditDefaultsOnly, Category = "TFD")
	float StopDistance = 50.f;
	
	FTimerHandle ChaseTimer;
};