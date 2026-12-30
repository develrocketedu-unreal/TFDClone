// 모든 스킬의 부모 클래스

/*
규칙
- 팀원은 이 클래스를 상속해서 ActivateAbility에 스킬 내용만 구현하기로
*/

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "ScalableFloat.h"
#include "TFDGameplayAbility.generated.h"

class ATFDCloneCharacter;
/*
발동 방식
*/
UENUM(BlueprintType)
enum class ETFDAbilityActivationPolicy : uint8
{
	OnInputPressed,
	WhileInputHeld,
	OnGranted
};

/*
스킬 종류
*/
UENUM(BlueprintType)
enum class ETFDAbilityType : uint8
{
	Primary,
	Skill, // 최대5강 -> 이후 페이지 사라짐
	Special
};

UCLASS(Abstract)
class TFDCLONE_API UTFDGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()
	
public:
	UTFDGameplayAbility();
	
	static constexpr int32 MaxAbilityLevel = 5;
	
	const FGameplayTag& GetInputTag() const
	{
		return InputTag;
	}
	ETFDAbilityActivationPolicy GetActivationPolicy() const
	{
		return ActivationPolicy;
	}
	ETFDAbilityType GetAbilityType() const
	{
		return AbilityType;
	}
	
	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, // 컨테이너 복사 비용절감
	const FGameplayAbilityActivationInfo ActivationInfo) const override;
	
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	
protected:
	UFUNCTION(BlueprintPure, Category="TFD|Ability")
	ATFDCloneCharacter* GetTFDCharacter() const;

	UFUNCTION(BlueprintPure, Category="TFD|Ability")
	float GetAttackPower() const;
	
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="TFD|Damage")
	bool ApplyHitDamage(const FHitResult& Hit, float Multiplier);
	
	UPROPERTY(EditDefaultsOnly, Category="TFD|Input", meta=(Categories="Input.Ability"))
	FGameplayTag InputTag;

	UPROPERTY(EditDefaultsOnly, Category="TFD|Activation")
	ETFDAbilityActivationPolicy ActivationPolicy = ETFDAbilityActivationPolicy::OnInputPressed;

	UPROPERTY(EditDefaultsOnly, Category="TFD|Activation")
	ETFDAbilityType AbilityType = ETFDAbilityType::Skill;

	UPROPERTY(EditDefaultsOnly, Category="TFD|Cooldown")
	FScalableFloat CooldownDuration;

	UPROPERTY(EditDefaultsOnly, Category="TFD|Cooldown", meta=(Categories="Cooldown"))
	FGameplayTagContainer CooldownTags;

private:
	UPROPERTY(Transient)
	mutable FGameplayTagContainer TempCooldownTags;
	
	//공통 데미지 처리 
	bool ApplyDamageInternal(AActor* Target, float Multiplier, const FHitResult* Hit);
};