#include "AbilitySystem/Effects/TFDHealthRecoveryEffect.h"

#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "AbilitySystem/TFDGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"

UTFDHealthRecoveryEffect::UTFDHealthRecoveryEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	// 최대 체력 제한은 TFDCombatSet의 기존 체력 처리에 맡긴다.
	FGameplayModifierInfo& Recovery = Modifiers.AddDefaulted_GetRef();
	Recovery.Attribute = UTFDCombatSet::GetHealthAttribute();
	Recovery.ModifierOp = EGameplayModOp::AddBase;
	Recovery.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(RecoveryAmount));
}

bool UTFDHealthRecoveryEffect::TryApplyToSelf(UAbilitySystemComponent& ASC) const
{
	const AActor* Owner = ASC.GetOwnerActor();
	if (!IsValid(Owner) || !Owner->HasAuthority() || !IsValid(ASC.GetAvatarActor()))
	{
		return false;
	}

	// 회복 카드로 사망한 캐릭터가 부활하지 않도록 한다.
	const UTFDCombatSet* CombatSet = ASC.GetSet<UTFDCombatSet>();
	if (!IsValid(CombatSet) || CombatSet->GetHealth() <= 0.f
		|| ASC.HasMatchingGameplayTag(TFDGameplayTags::State_Dead))
	{
		return false;
	}

	// 체력이 가득 찬 경우 불필요한 효과 실행 없이 선택만 완료한다.
	if (CombatSet->GetHealth() >= CombatSet->GetMaxHealth())
	{
		return true;
	}

	const FActiveGameplayEffectHandle Result =
		ASC.ApplyGameplayEffectToSelf(this, 1.f, ASC.MakeEffectContext());
	return Result.WasSuccessfullyApplied();
}
