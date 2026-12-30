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
#include "AbilitySystemGlobals.h"
#include "Animation/AnimMontage.h"
#include "Engine/World.h"
#include "TimerManager.h"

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
	
	AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UTFDCombatSet::GetHealthAttribute()).AddUObject(this, &ATFDEnemyBase::OnHealthChanged);
	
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
	
	GetWorldTimerManager().ClearTimer(AttackHitTimer);
	
	/*
	추적 중지
	*/
	DetachFromControllerPendingDestroy();
	MulticastPlayDeath();
	
	const float Duration = DeathMontage ? DeathMontage->GetPlayLength() : 0.f;
	SetLifeSpan(Duration + CorpseTime);
}

void ATFDEnemyBase::TestHit30()
{
	if (!HasActorBegunPlay())
	{
		return;
	}
	
	GetWorldTimerManager().SetTimerForNextTick(this, &ATFDEnemyBase::ApplyTestHit30);
}

void ATFDEnemyBase::ApplyTestHit30()
{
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

bool ATFDEnemyBase::IsAttacking() const
{
	return GetWorld()->GetTimeSeconds() < AttackEndTime;
}

void ATFDEnemyBase::TryAttack(APawn* Target)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!HasAuthority() || !Target || Now < NextAttackTime)
	{
		return;
	}
	
	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
	
	const float Duration = AttackMontage ? AttackMontage->GetPlayLength() : 0.f;
	MulticastPlayAttack();
	AttackEndTime = Now + FMath::Max(Duration, AttackHitDelay);
	NextAttackTime = Now + FMath::Max(Duration, AttackCooldown);
	
	AttackTarget = Target;
	GetWorldTimerManager().SetTimer(
	AttackHitTimer,
	this,
	&ATFDEnemyBase::ApplyAttackDamage,
	AttackHitDelay,
	false
	);
}

void ATFDEnemyBase::ApplyAttackDamage()
{
	APawn* Target = AttackTarget.Get();
	if (!Target)
	{
		return;
	}
	
	/*
	공격중 빗나감
	*/
	const float Dist = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
	if (Dist > AttackRange + 50.f)
	{
		return;
	}
	
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	if (!TargetASC)
	{
		return;
	}
	FGameplayEffectSpecHandle Spec = AbilitySystemComponent->MakeOutgoingSpec(
		UTFDDamageEffect::StaticClass(), 1.f, AbilitySystemComponent->MakeEffectContext());
	
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(
			TFDGameplayTags::SetByCaller_Damage, CombatSet->GetAttackPower());
		AbilitySystemComponent->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
	}
	
	UE_LOG(LogTemp, Warning, TEXT("플레이어 체력: %.0f"),
		TargetASC->GetNumericAttribute(UTFDCombatSet::GetHealthAttribute()));
}

void ATFDEnemyBase::MulticastPlayAttack_Implementation()
{
	if (AttackMontage)
	{
		PlayAnimMontage(AttackMontage);
	}
}

void ATFDEnemyBase::MulticastPlayDeath_Implementation()
{
	StopAnimMontage();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
	
	if (DeathMontage)
	{
		PlayAnimMontage(DeathMontage);
	}
}

void ATFDEnemyBase::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	if (Data.NewValue >= Data.OldValue || !HitFlashMaterial || HitFlashTime <= 0.f)
	{
		return;
	}
	GetMesh()->SetOverlayMaterial(HitFlashMaterial);
	GetWorldTimerManager().SetTimer(
		HitFlashTimer,
		this,
		&ATFDEnemyBase::ClearHitFlash,
		HitFlashTime,
		false
		);
}

void ATFDEnemyBase::ClearHitFlash()
{
	GetMesh()->SetOverlayMaterial(nullptr);
}