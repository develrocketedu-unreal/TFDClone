#include "Enemy/TFDEnemyAIController.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/TFDGameplayTags.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"
#include "Enemy/TFDEnemyBase.h"

void ATFDEnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	
	const FVector2D Rand = FMath::RandPointInCircle(SpreadRadius);
	ChaseOffset = FVector(Rand.X, Rand.Y, 0.f);
	
	GetWorldTimerManager().SetTimer(
		ChaseTimer, this, &ATFDEnemyAIController::UpdateChase, ChaseInterval, true, 0.1f);
}

void ATFDEnemyAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(ChaseTimer);
	
	Super::OnUnPossess();
}

void ATFDEnemyAIController::UpdateChase()
{
	APawn* Target = FindNearestPlayer();
	if (!Target)
	{
		StopMovement(); // AIController 내장 함수
		return;
	}
	
	const float Dist = FVector::Dist2D(GetPawn()->GetActorLocation(), Target->GetActorLocation());
	
	ATFDEnemyBase* Enemy = Cast<ATFDEnemyBase>(GetPawn());
	if (Enemy && Enemy->IsAttacking())
	{
		return;
	}
	if (Enemy && Dist <= En                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          emy->GetAttackRange())
	{
		StopMovement();
		Enemy->TryAttack(Target);
		return;
	}
	
	if (Dist > SpreadStartDistance)
	{
		/*
		언리얼 엔진의 AI 이동 시스템에서 지정한 위치까지 AI 캐릭터를 이동시키는 명령
		*/
		const EPathFollowingRequestResult::Type Result = MoveToLocation(
			Target->GetActorLocation() + ChaseOffset, StopDistance, true, true, true);
	
		if (Result != EPathFollowingRequestResult::Failed) // RequestSuccessful, AlreadyAtGoal
		{
			return;
		}
	}
	
	MoveToActor(Target, StopDistance);
}

APawn* ATFDEnemyAIController::FindNearestPlayer() const
{
	const APawn* MyPawn = GetPawn();
	if (!MyPawn)
	{
		return nullptr;
	}
	APawn* Nearest = nullptr;
	float NearestDistSq = TNumericLimits<float>::Max();
	
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
		if (!PlayerPawn)
		{
			continue;
		}
		
		const UAbilitySystemComponent* ASC =
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PlayerPawn);
		if (ASC && ASC->HasMatchingGameplayTag(TFDGameplayTags::State_Dead))
		{
			continue;
		}

		/*
		거리 비교만 하면 되니 제곱 상태로 비교 (루트 계산 생략)
		*/
		const float DistSq = FVector::DistSquared(
			MyPawn->GetActorLocation(), PlayerPawn->GetActorLocation());
		if (DistSq < NearestDistSq)
		{
			NearestDistSq = DistSq;
			Nearest = PlayerPawn;
		}
	}
	return Nearest;
}
