#include "AbilitySystem/Effects/TFDExpEffect.h"

#include "AbilitySystem/Attributes/TFDProgressionSet.h"
#include "AbilitySystem/TFDGameplayTags.h"

UTFDExpEffect::UTFDExpEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FSetByCallerFloat Exp;
	Exp.DataTag = TFDGameplayTags::SetByCaller_Exp;

	FGameplayModifierInfo Modifier;
	Modifier.Attribute = UTFDProgressionSet::GetIncomingExpAttribute();
	Modifier.ModifierOp = EGameplayModOp::AddBase;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Exp);
	Modifiers.Add(Modifier);
}