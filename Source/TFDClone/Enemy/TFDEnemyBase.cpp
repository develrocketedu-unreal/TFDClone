#include "Enemy/TFDEnemyBase.h"

#include "AbilitySystem/TFDAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "AbilitySystem/Effects/TFDDamageEffect.h"
#include "AbilitySystem/TFDGameplayTags.h"
#include "Enemy/TFDEnemyAIController.h"

ATFDEnemyBase::ATFDEnemyBase()
{
	AbilitySystemComponent = CreateDefaultSubobject<UTFDAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	CombatSet = CreateDefaultSubobject<UTFDCombatSet>(TEXT("CombatSet"));
	
	/*
	맵에 배치한 적과 스폰된 적 모두 AI가 조종
	*/
	AIControllerClass = ATFDEnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void ATFDEnemyBase::BeginPlay()
{
	Super::BeginPlay();
	
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	CombatSet->OnOutOfHealth.AddUObject(this, &ATFDEnemyBase::HandleOutOfHealth); // 등록
	
	UE_LOG(LogTemp, Warning, TEXT("적 체력: %f"), CombatSet->GetHealth());
}

void ATFDEnemyBase::HandleOutOfHealth(AActor* Killer, float DamageAmount)
{
	AbilitySystemComponent->AddLooseGameplayTag(TFDGameplayTags::State_Dead);
	
	UE_LOG(LogTemp, Warning, TEXT("적 사망"));
	OnEnemyDied.Broadcast(this, Killer);
	
	SetLifeSpan(1.f);
}

void ATFDEnemyBase::TestHit30()
{
	if (!HasActorBegunPlay())
	{
		return;
	}
	
	/*
	POP
	*/
	FGameplayEffectSpecHandle Spec = AbilitySystemComponent->MakeOutgoingSpec(
		UTFDDamageEffect::StaticClass(), 1.f, AbilitySystemComponent->MakeEffectContext());
	if (Spec.IsValid())
	{
		/*
		UPDATE
		*/
		Spec.Data->SetSetByCallerMagnitude(TFDGameplayTags::SetByCaller_Damage, 30.f);
		/*
		SEND
        */
		FActiveGameplayEffectHandle ActiveGEHandle = AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	}
	UE_LOG(LogTemp, Warning, TEXT("맞은 뒤 체력: %.0f"), CombatSet->GetHealth());
}

UAbilitySystemComponent* ATFDEnemyBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}
