#include "AbilitySystem/Effects/TFDCooldownEffect.h"
#include "AbilitySystem/TFDGameplayTags.h"

UTFDCooldownEffect::UTFDCooldownEffect()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;

	FSetByCallerFloat SetByCaller;
	SetByCaller.DataTag = TFDGameplayTags::SetByCaller_Cooldown;
	DurationMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
}