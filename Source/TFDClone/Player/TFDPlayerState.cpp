#include "Player/TFDPlayerState.h"

#include "AbilitySystem/TFDAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "AbilitySystem/Attributes/TFDProgressionSet.h"

ATFDPlayerState::ATFDPlayerState()
{
	AbilitySystemComponent = CreateDefaultSubobject<UTFDAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	CombatSet = CreateDefaultSubobject<UTFDCombatSet>(TEXT("CombatSet"));
	ProgressionSet = CreateDefaultSubobject<UTFDProgressionSet>(TEXT("ProgressionSet"));

	SetNetUpdateFrequency(100.f);
}

UAbilitySystemComponent* ATFDPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}