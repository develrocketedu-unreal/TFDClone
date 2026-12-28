#include "Player/TFDPlayerState.h"

#include "AbilitySystem/TFDAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "AbilitySystem/Attributes/TFDProgressionSet.h"
#include "Progression/TFDProgressionComponent.h"

ATFDPlayerState::ATFDPlayerState()
{
	AbilitySystemComponent = CreateDefaultSubobject<UTFDAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	CombatSet = CreateDefaultSubobject<UTFDCombatSet>(TEXT("CombatSet"));
	ProgressionSet = CreateDefaultSubobject<UTFDProgressionSet>(TEXT("ProgressionSet"));
	
	ProgressionComponent = CreateDefaultSubobject<UTFDProgressionComponent>(TEXT("ProgressionComponent")); // 성장 컴포넌트

	SetNetUpdateFrequency(100.f);
}

UAbilitySystemComponent* ATFDPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}