#include "AbilitySystem/Attributes/TFDProgressionSet.h"

#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

UTFDProgressionSet::UTFDProgressionSet()
{
	InitLevel(1.f);
	InitMaxLevel(20.f);
	InitExp(0.f);
	InitExpToNextLevel(10.f);
	InitIncomingExp(0.f);
}

void UTFDProgressionSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UTFDProgressionSet, Level, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTFDProgressionSet, MaxLevel, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTFDProgressionSet, Exp, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTFDProgressionSet, ExpToNextLevel, COND_None, REPNOTIFY_Always);
}

// 호출 자체는 GAS 엔진이 자동으로
void UTFDProgressionSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute != GetIncomingExpAttribute())
	{
		return;
	}

	const float Gained = GetIncomingExp();
	SetIncomingExp(0.f);

	if (Gained <= 0.f || GetLevel() >= GetMaxLevel())
	{
		return;
	}

	float NewExp = GetExp() + Gained;
	float NewLevel = GetLevel();
	float NeedExp = GetExpToNextLevel();

	while (NewExp >= NeedExp && NewLevel < GetMaxLevel())
	{
		NewExp -= NeedExp;
		NewLevel += 1.f;
		NeedExp = FMath::CeilToFloat(NeedExp * ExpGrowthRate);

		SetLevel(NewLevel);
		SetExpToNextLevel(NeedExp);
		OnLevelUp.Broadcast(static_cast<int32>(NewLevel));
	}

	SetExp(NewLevel >= GetMaxLevel() ? 0.f : NewExp);
}

void UTFDProgressionSet::OnRep_Level(const FGameplayAttributeData& OldValue)			{ GAMEPLAYATTRIBUTE_REPNOTIFY(UTFDProgressionSet, Level, OldValue); }
void UTFDProgressionSet::OnRep_MaxLevel(const FGameplayAttributeData& OldValue)			{ GAMEPLAYATTRIBUTE_REPNOTIFY(UTFDProgressionSet, MaxLevel, OldValue); }
void UTFDProgressionSet::OnRep_Exp(const FGameplayAttributeData& OldValue)				{ GAMEPLAYATTRIBUTE_REPNOTIFY(UTFDProgressionSet, Exp, OldValue); }
void UTFDProgressionSet::OnRep_ExpToNextLevel(const FGameplayAttributeData& OldValue)	{ GAMEPLAYATTRIBUTE_REPNOTIFY(UTFDProgressionSet, ExpToNextLevel, OldValue); }
