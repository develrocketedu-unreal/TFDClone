// 모든 적의 부모 클래스

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "TFDEnemyBase.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UNiagaraSystem;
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
	
	/*
	Attack
	*/
	void TryAttack(APawn* Target);
	bool IsAttacking() const;
	float GetAttackRange() const
	{
		return AttackRange;
	}
	
	UPROPERTY(BlueprintAssignable, Category="TFD")
	FTFDEnemyDied OnEnemyDied;
	
protected:
	virtual void BeginPlay() override;
	void HandleOutOfHealth(AActor* Killer, float DamageAmount);
	
	void OnMoveSpeedChanged(const FOnAttributeChangeData& Data);

	UPROPERTY(EditDefaultsOnly, Category="TFD")
	float BaseMoveSpeed = 350.f;
	
	/*
	Test
	*/
	UFUNCTION(CallInEditor, Category="TFD")
	void TestHit30();
	void ApplyTestHit30();

	UPROPERTY(VisibleAnywhere, Category="TFD")
	TObjectPtr<UTFDAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UTFDCombatSet> CombatSet;
	
	// TArray<FActiveGameplayEffectHandle> RemoveEffectHandles;
	
	/*
	Attack
	*/
	void ApplyAttackDamage();

	UPROPERTY(EditDefaultsOnly, Category="TFD|Attack")
	TObjectPtr<UAnimMontage> AttackMontage;

	UPROPERTY(EditDefaultsOnly, Category="TFD|Attack")
	float AttackRange = 180.f;

	UPROPERTY(EditDefaultsOnly, Category="TFD|Attack")
	float AttackHitDelay = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category="TFD|Attack")
	float AttackCooldown = 2.f;

	TWeakObjectPtr<APawn> AttackTarget;
	FTimerHandle AttackHitTimer;
	double AttackEndTime = 0.0;
	double NextAttackTime = 0.0;
	
	/*
	Death
	*/
	UPROPERTY(EditDefaultsOnly, Category="TFD|Death")
	TObjectPtr<UAnimMontage> DeathMontage;

	UPROPERTY(EditDefaultsOnly, Category="TFD|Death")
	float CorpseTime = 1.f;
	
	/*
	NetMulticast
	*/
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayAttack();
	
	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlayDeath();
	
	/*
	Hit Flash
	*/
	void OnHealthChanged(const FOnAttributeChangeData& Data);
	void ClearHitFlash();

	UPROPERTY(EditDefaultsOnly, Category="TFD|Hitflash")
	TObjectPtr<UMaterialInterface> HitFlashMaterial;

	UPROPERTY(EditDefaultsOnly, Category="TFD|Hitflash")
	float HitFlashTime = 0.3f;
	
	FTimerHandle HitFlashTimer;
	
	/*
	Telegraph
	*/
	virtual void Tick(float DeltaSeconds) override;
	void StartTelegraph();
	void StopTelegraph();
	
	float GetAttackHitRadius() const
	{
		return AttackRange + 50.f;
	}
	
	UPROPERTY(VisibleAnywhere, Category = "TFD|Telegraph")
	TObjectPtr<UDecalComponent> TelegraphDecal;
	
	UPROPERTY(EditDefaultsOnly, Category = "TFD|Telegraph")
	TObjectPtr<UMaterialInterface> TelegraphDecalMaterial;
	
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TelegraphMID;
	
	/*
	장판 테두리 이펙트
	*/
	UPROPERTY(VisibleAnywhere, Category = "TFD|Telegraph")
	TObjectPtr<UNiagaraComponent> TelegraphRing;
	
	UPROPERTY(EditDefaultsOnly, Category = "TFD|Telegraph")
	TObjectPtr<UNiagaraSystem> TelegraphRingSystem;
	
	// 반지름 1cm당 이펙트의 _Size 값 (_Size 2.9 = 반지름 230)
	UPROPERTY(EditDefaultsOnly, Category = "TFD|Telegraph")
	float TelegraphRingSizePerCm = 2.9f / 230.f;
	
	bool bTelegraphActive = false;
	float TelegraphElapsed = 0.f;
	
	/*
	Dissolve
	*/
	void StartDissolve();
	
	UPROPERTY(EditDefaultsOnly, Category="TFD|Death")
	TObjectPtr<UMaterialInterface> DissolveMaterial;

	UPROPERTY(EditDefaultsOnly, Category="TFD|Death")
	float DissolveTime = 0.8f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DissolveMID;

	FTimerHandle DissolveTimer;
	bool bDissolving = false;
	float DissolveElapsed = 0.f;
	
};