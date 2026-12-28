#include "Enemy/TFDEnemyBase.h"

#include "AbilitySystem/TFDAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "AbilitySystem/Effects/TFDDamageEffect.h"
#include "AbilitySystem/TFDGameplayTags.h"
#include "Components/CapsuleComponent.h"
#include "Enemy/TFDEnemyAIController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TFDClone.h"
#include "Components/SkeletalMeshComponent.h"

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
	
	GetCapsuleComponent()->SetCollisionObjectType(ECC_Enemy);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	
	/*
	Soft rotation
	*/
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	
	/*
	천 시뮬레이션 제거 및 애니메이션 갱신 최적화
	*/
	GetMesh()->bDisableClothSimulation = true;
	GetMesh()->bEnableUpdateRateOptimizations = true;
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered;
}

void ATFDEnemyBase::BeginPlay()
{
	Super::BeginPlay();
	
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	CombatSet->OnOutOfHealth.AddUObject(this, &ATFDEnemyBase::HandleOutOfHealth); // 등록
	
	AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UTFDCombatSet::GetMoveSpeedAttribute())
		.AddUObject(this, &ATFDEnemyBase::OnMoveSpeedChanged);
	
	/*
	속성값은 서버가 정함
	*/
	if (HasAuthority())
	{
		AbilitySystemComponent->SetNumericAttributeBase(UTFDCombatSet::GetMoveSpeedAttribute(),
			BaseMoveSpeed);
	}
	GetCharacterMovement()->MaxWalkSpeed = CombatSet->GetMoveSpeed();
	
	/*
	DEBUG
	*/
	UE_LOG(LogTemp, Warning, TEXT("적 체력: %f"), CombatSet->GetHealth());
}

void ATFDEnemyBase::HandleOutOfHealth(AActor* Killer, float DamageAmount)
{
	AbilitySystemComponent->AddLooseGameplayTag(TFDGameplayTags::State_Dead);
	
	UE_LOG(LogTemp, Warning, TEXT("적 사망"));
	OnEnemyDied.Broadcast(this, Killer);
	
	/*
	추적 중지
	*/
	DetachFromControllerPendingDestroy();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
	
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

void ATFDEnemyBase::OnMoveSpeedChanged(const FOnAttributeChangeData& Data)
{
	GetCharacterMovement()->MaxWalkSpeed = Data.NewValue;
}
