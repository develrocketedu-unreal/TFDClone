#include "AbilitySystem/Attributes/TFDCombatSet.h"

#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

UTFDCombatSet::UTFDCombatSet()
{
	InitHealth(100.f);
	InitMaxHealth(100.f);
	InitShield(0.f);
	InitMaxShield(0.f);
	InitAttackPower(10.f);
	InitAttackRange(2000.f);
	InitAttackSpeed(5.f);
	InitDefense(0.f);
	InitMoveSpeed(500.f);
	InitIncomingDamage(0.f);
}

void UTFDCombatSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UTFDCombatSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTFDCombatSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTFDCombatSet, Shield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTFDCombatSet, MaxShield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTFDCombatSet, AttackPower, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTFDCombatSet, AttackRange, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTFDCombatSet, AttackSpeed, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTFDCombatSet, Defense, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTFDCombatSet, MoveSpeed, COND_None, REPNOTIFY_Always);
}

void UTFDCombatSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetShieldAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxShield());
	}
	else if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.f);
	}
	else if (Attribute == GetMaxShieldAttribute()
		|| Attribute == GetDefenseAttribute()
		|| Attribute == GetAttackPowerAttribute()
		|| Attribute == GetAttackRangeAttribute()
		|| Attribute == GetAttackSpeedAttribute()
		|| Attribute == GetMoveSpeedAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	}
}

void UTFDCombatSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
	{
		const float RawDamage = GetIncomingDamage();
		SetIncomingDamage(0.f);

		if (RawDamage <= 0.f || bOutOfHealth)
		{
			return;
		}
		
		const float Damage = RawDamage * 100.f / (100.f + GetDefense());
		
		const float ShieldAbsorb = FMath::Min(GetShield(), Damage);
		SetShield(GetShield() - ShieldAbsorb);

		const float Remaining = Damage - ShieldAbsorb;
		SetHealth(FMath::Clamp(GetHealth() - Remaining, 0.f, GetMaxHealth()));
		
		if (GetHealth() <= 0.f)
		{
			bOutOfHealth = true;
			AActor* Instigator = Data.EffectSpec.GetContext().GetOriginalInstigator();
			OnOutOfHealth.Broadcast(Instigator, Damage);
		}
	}
	else if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.f, GetMaxHealth()));
		if (GetHealth() > 0.f)
		{
			bOutOfHealth = false;
		}
	}
	else if (Data.EvaluatedData.Attribute == GetShieldAttribute())
	{
		SetShield(FMath::Clamp(GetShield(), 0.f, GetMaxShield()));
	}
}

void UTFDCombatSet::OnRep_Health(const FGameplayAttributeData& OldValue)		{ GAMEPLAYATTRIBUTE_REPNOTIFY(UTFDCombatSet, Health, OldValue); }
void UTFDCombatSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)		{ GAMEPLAYATTRIBUTE_REPNOTIFY(UTFDCombatSet, MaxHealth, OldValue); }
void UTFDCombatSet::OnRep_Shield(const FGameplayAttributeData& OldValue)		{ GAMEPLAYATTRIBUTE_REPNOTIFY(UTFDCombatSet, Shield, OldValue); }
void UTFDCombatSet::OnRep_MaxShield(const FGameplayAttributeData& OldValue)		{ GAMEPLAYATTRIBUTE_REPNOTIFY(UTFDCombatSet, MaxShield, OldValue); }
void UTFDCombatSet::OnRep_AttackPower(const FGameplayAttributeData& OldValue)	{ GAMEPLAYATTRIBUTE_REPNOTIFY(UTFDCombatSet, AttackPower, OldValue); }
void UTFDCombatSet::OnRep_AttackRange(const FGameplayAttributeData& OldValue)	{ GAMEPLAYATTRIBUTE_REPNOTIFY(UTFDCombatSet, AttackRange, OldValue); }
void UTFDCombatSet::OnRep_AttackSpeed(const FGameplayAttributeData& OldValue)	{ GAMEPLAYATTRIBUTE_REPNOTIFY(UTFDCombatSet, AttackSpeed, OldValue); }
void UTFDCombatSet::OnRep_Defense(const FGameplayAttributeData& OldValue)		{ GAMEPLAYATTRIBUTE_REPNOTIFY(UTFDCombatSet, Defense, OldValue); }
void UTFDCombatSet::OnRep_MoveSpeed(const FGameplayAttributeData& OldValue)		{ GAMEPLAYATTRIBUTE_REPNOTIFY(UTFDCombatSet, MoveSpeed, OldValue); }
