// 전투 공통 AttributeSet (플레이어·적 공용)

/*
규칙
- 값은 직접 Set 하지 말고 GameplayEffect로 바꿈
- 자동처리 : 방어력 → 실드 → 체력 순으로 차감
*/

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "TFDCombatSet.generated.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FTFDOutOfHealthDelegate, AActor* /*Instigator*/, float /*DamageAmount*/);

UCLASS()
class TFDCLONE_API UTFDCombatSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UTFDCombatSet();

	/*
	체력
	*/
	ATTRIBUTE_ACCESSORS_BASIC(UTFDCombatSet, Health);
	ATTRIBUTE_ACCESSORS_BASIC(UTFDCombatSet, MaxHealth);
	/*
	실드
	*/
	ATTRIBUTE_ACCESSORS_BASIC(UTFDCombatSet, Shield);
	ATTRIBUTE_ACCESSORS_BASIC(UTFDCombatSet, MaxShield);
	/*
	공격력
	*/
	ATTRIBUTE_ACCESSORS_BASIC(UTFDCombatSet, AttackPower);
	/*
	기본 공격 사거리
	*/
	ATTRIBUTE_ACCESSORS_BASIC(UTFDCombatSet, AttackRange);
	/*
	기본 공격 속도
	*/
	ATTRIBUTE_ACCESSORS_BASIC(UTFDCombatSet, AttackSpeed);
	/*
	방어력
	*/
	ATTRIBUTE_ACCESSORS_BASIC(UTFDCombatSet, Defense);
	/*
	속도
	*/
	ATTRIBUTE_ACCESSORS_BASIC(UTFDCombatSet, MoveSpeed);
	/*
	메타 속성
	*/
	ATTRIBUTE_ACCESSORS_BASIC(UTFDCombatSet, IncomingDamage);
	
	mutable FTFDOutOfHealthDelegate OnOutOfHealth;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

protected:
	UPROPERTY(BlueprintReadOnly, Category="Combat", ReplicatedUsing=OnRep_Health)
	FGameplayAttributeData Health;
	
	UPROPERTY(BlueprintReadOnly, Category="Combat", ReplicatedUsing=OnRep_MaxHealth)
	FGameplayAttributeData MaxHealth;
	
	UPROPERTY(BlueprintReadOnly, Category="Combat", ReplicatedUsing=OnRep_Shield)
	FGameplayAttributeData Shield;
	
	UPROPERTY(BlueprintReadOnly, Category="Combat", ReplicatedUsing=OnRep_MaxShield)
	FGameplayAttributeData MaxShield;
	
	UPROPERTY(BlueprintReadOnly, Category="Combat", ReplicatedUsing=OnRep_AttackPower)
	FGameplayAttributeData AttackPower;
	
	UPROPERTY(BlueprintReadOnly, Category="Combat", ReplicatedUsing=OnRep_AttackRange)
	FGameplayAttributeData AttackRange;
	
	UPROPERTY(BlueprintReadOnly, Category="Combat", ReplicatedUsing=OnRep_AttackSpeed)
	FGameplayAttributeData AttackSpeed;
	
	UPROPERTY(BlueprintReadOnly, Category="Combat", ReplicatedUsing=OnRep_Defense)
	FGameplayAttributeData Defense;
	
	UPROPERTY(BlueprintReadOnly, Category="Combat", ReplicatedUsing=OnRep_MoveSpeed)
	FGameplayAttributeData MoveSpeed;
	
	UPROPERTY(BlueprintReadOnly, Category="Combat|Meta")
	FGameplayAttributeData IncomingDamage;

	UFUNCTION() void OnRep_Health(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Shield(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MaxShield(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_AttackPower(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_AttackRange(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_AttackSpeed(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Defense(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MoveSpeed(const FGameplayAttributeData& OldValue);

private:
	bool bOutOfHealth = false;
};
