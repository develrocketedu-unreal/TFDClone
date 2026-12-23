#include "AbilitySystem/Effects/TFDDamageEffect.h"

#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "AbilitySystem/TFDGameplayTags.h"

UTFDDamageEffect::UTFDDamageEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	
	FSetByCallerFloat Damage;
	Damage.DataTag = TFDGameplayTags::SetByCaller_Damage;
	
	FGameplayModifierInfo Modifier;
	Modifier.Attribute = UTFDCombatSet::GetIncomingDamageAttribute();
	Modifier.ModifierOp = EGameplayModOp::AddBase;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Damage);
	Modifiers.Add(Modifier);
}