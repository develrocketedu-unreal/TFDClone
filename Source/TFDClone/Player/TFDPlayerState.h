#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "AbilitySystemInterface.h"
#include "TFDPlayerState.generated.h"

class UTFDAbilitySystemComponent;
class UTFDProgressionComponent; // 성장시스템 컴포넌트
class UTFDCombatSet;
class UTFDProgressionSet;

UCLASS()
class TFDCLONE_API ATFDPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ATFDPlayerState();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UTFDAbilitySystemComponent* GetTFDAbilitySystemComponent() const { return AbilitySystemComponent; }
	const UTFDCombatSet* GetCombatSet() const { return CombatSet; }
	const UTFDProgressionSet* GetProgressionSet() const { return ProgressionSet; }
	
	// 성장 컴포넌트 외부 접근용 Getter
	UTFDProgressionComponent* GetProgressionComponent() const { return ProgressionComponent; }

private:
	UPROPERTY(VisibleAnywhere, Category="AbilitySystem")
	TObjectPtr<UTFDAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UTFDCombatSet> CombatSet;

	UPROPERTY()
	TObjectPtr<UTFDProgressionSet> ProgressionSet;
	
	UPROPERTY(VisibleAnywhere, Category="Progression") // 성장 컴포넌트 변수
	TObjectPtr<UTFDProgressionComponent> ProgressionComponent;
};