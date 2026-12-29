#include "AbilitySystem/Abilities/TFDGameplayAbility.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/TFDGameplayTags.h"
#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "AbilitySystem/Effects/TFDCooldownEffect.h"
#include "TFDCloneCharacter.h"

UTFDGameplayAbility::UTFDGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	
	ActivationBlockedTags.AddTag(TFDGameplayTags::State_Dead);
	ActivationBlockedTags.AddTag(TFDGameplayTags::State_Stunned);
	ActivationBlockedTags.AddTag(TFDGameplayTags::State_SelectingUpgrade);
	
	CooldownGameplayEffectClass = UTFDCooldownEffect::StaticClass();
}

const FGameplayTagContainer* UTFDGameplayAbility::GetCooldownTags() const
{
	TempCooldownTags.Reset();

	if (const FGameplayTagContainer* ParentTags = Super::GetCooldownTags())
	{
		TempCooldownTags.AppendTags(*ParentTags);
	}
	TempCooldownTags.AppendTags(CooldownTags);

	return &TempCooldownTags;
}

void UTFDGameplayAbility::ApplyCooldown(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	const float Duration = CooldownDuration.GetValueAtLevel(GetAbilityLevel());
	UGameplayEffect* CooldownGE = GetCooldownGameplayEffect();

	if (!CooldownGE || Duration <= 0.f || CooldownTags.IsEmpty())
	{
		return;
	}

	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(
		Handle, ActorInfo, ActivationInfo, CooldownGE->GetClass(), GetAbilityLevel());

	if (SpecHandle.IsValid())
	{
		SpecHandle.Data->DynamicGrantedTags.AppendTags(CooldownTags);
		SpecHandle.Data->SetSetByCallerMagnitude(TFDGameplayTags::SetByCaller_Cooldown, Duration);
		ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
	}
}

void UTFDGameplayAbility::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(ActorInfo, Spec);
	
	if (ActivationPolicy == ETFDAbilityActivationPolicy::OnGranted && ActorInfo && ActorInfo->IsNetAuthority())
	{
		if (UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get())
		{
			ASC->TryActivateAbility(Spec.Handle);
		}
	}
}

ATFDCloneCharacter* UTFDGameplayAbility::GetTFDCharacter() const
{
	return Cast<ATFDCloneCharacter>(GetAvatarActorFromActorInfo());
}

float UTFDGameplayAbility::GetAttackPower() const
{
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	return ASC ? ASC->GetNumericAttribute(UTFDCombatSet::GetAttackPowerAttribute()) : 0.f;
}