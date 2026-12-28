// 모든 적의 부모 클래스

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "TFDEnemyBase.generated.h"

class UTFDAbilitySystemComponent;
class UTFDCombatSet;
class ATFDEnemyBase;
struct FOnAttributeChangeData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTFDEnemyDied, ATFDEnemyBase*, Enemy, AActor*, Killer);

UCLASS()
class TFDCLONE_API ATFDEnemyBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ATFDEnemyBase();
	
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	
	UPROPERTY(BlueprintAssignable, Category="TFD")
	FTFDEnemyDied OnEnemyDied;
	
protected:
	virtual void BeginPlay() override;
	void HandleOutOfHealth(AActor* Killer, float DamageAmount);
	
	void OnMoveSpeedChanged(const FOnAttributeChangeData& Data);
	
	/*
	BP에서 적 종류별로 변경가능
	*/
	UPROPERTY(EditDefaultsOnly, Category="TFD")
	float BaseMoveSpeed = 350.f;
	
	/*
	Test
	*/
	UFUNCTION(CallInEditor, Category="TFD")
	void TestHit30();

	UPROPERTY(VisibleAnywhere, Category="TFD")
	TObjectPtr<UTFDAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UTFDCombatSet> CombatSet;
	
	// TArray<FActiveGameplayEffectHandle> RemoveEffectHandles;
};