#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/TFDGameplayAbility.h"
#include "TFDGA_PrimaryBase.generated.h"

/*
모든 기본공격의 부모 클래스
*/
UCLASS(Abstract)
class TFDCLONE_API UTFDGA_PrimaryBase : public UTFDGameplayAbility
{
	GENERATED_BODY()

public:

	UTFDGA_PrimaryBase();

protected:

	/*
	기본공격 발동
	*/
	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle, 
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	/*
	캐릭터별 기본공격 방식 구현
	*/
	virtual void FireShot(
		ATFDCloneCharacter* Shooter,
		const FVector& Direction,
		float Range)
		PURE_VIRTUAL(UTFDGA_PrimaryBase::FireShot, );

	/*
	기본공격 데미지 배율
	*/
	UPROPERTY(EditDefaultsOnly, Category="TFD|Primary", meta=(ClampMin="0"))
	float DamageMultiplier = 1.f;
};