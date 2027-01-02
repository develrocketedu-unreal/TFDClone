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
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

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
	
	/*
	공격 예고 장판: 바닥을 향해 쏘는 데칼
	*/
	TelegraphDecal = CreateDefaultSubobject<UDecalComponent>(TEXT("TelegraphDecal"));
	TelegraphDecal->SetupAttachment(GetCapsuleComponent());
	TelegraphDecal->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	TelegraphDecal->SetUsingAbsoluteScale(true);
	TelegraphDecal->SetVisibility(false);
	GetMesh()->bReceivesDecals = false;
	
	TelegraphRing = CreateDefaultSubobject<UNiagaraComponent>(TEXT("TelegraphRing"));
	TelegraphRing->SetupAttachment(GetCapsuleComponent());
	TelegraphRing->SetUsingAbsoluteScale(true);
	TelegraphRing->bAutoActivate = false;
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
	공격 예고 장판 크기를 타격 판정에 맞추고, 적마다 따로 쓸 머티리얼 생성
	*/
	if (TelegraphDecalMaterial)
	{
		const float Radius = GetAttackHitRadius();
		TelegraphDecal->DecalSize = FVector(30.f, Radius, Radius);
		TelegraphDecal->SetRelativeLocation(
			FVector(0.f, 0.f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
		TelegraphDecal->SetDecalMaterial(TelegraphDecalMaterial);
		TelegraphMID = TelegraphDecal->CreateDynamicMaterialInstance();
	}
	
	/*
	테두리도 같은 반지름에 맞춤
	*/
	if (TelegraphRingSystem)
	{
		TelegraphRing->SetRelativeLocation(
			FVector(0.f, 0.f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
		TelegraphRing->SetAsset(TelegraphRingSystem);
		TelegraphRing->SetVariableFloat(TEXT("User._Size"), GetAttackHitRadius() * TelegraphRingSizePerCm);
	}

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
	if (Dist > GetAttackHitRadius())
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
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	if (AttackMontage)
	{
		PlayAnimMontage(AttackMontage);
	}
	StartTelegraph();
}

void ATFDEnemyBase::MulticastPlayDeath_Implementation()
{
	StopTelegraph();
	StopAnimMontage();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
	
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (DeathMontage)
		{
			PlayAnimMontage(DeathMontage);
		}

		/*
		사망 애니메이션이 끝나면 디졸브 시작
		*/
		const float Delay = DeathMontage ? DeathMontage->GetPlayLength() : 0.f;
		if (Delay > 0.f)
		{
			GetWorldTimerManager().SetTimer(
				DissolveTimer,
				this,
				&ATFDEnemyBase::StartDissolve,
				Delay,
				false
				);
		}
		else
		{
			StartDissolve();
		}
	}
}

void ATFDEnemyBase::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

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

void ATFDEnemyBase::StartTelegraph()
{
	if (!TelegraphMID)
	{
		return;
	}
	TelegraphElapsed = 0.f;
	bTelegraphActive = true;
	TelegraphMID->SetScalarParameterValue(TEXT("Progress"), 0.f);
	TelegraphDecal->SetVisibility(true);
	
	if (TelegraphRingSystem)
	{
		TelegraphRing->Activate(true);
	}
}

void ATFDEnemyBase::StopTelegraph()
{
	bTelegraphActive = false;
	TelegraphDecal->SetVisibility(false);
	TelegraphRing->DeactivateImmediate();
}

void ATFDEnemyBase::StartDissolve()
{
	if (!DissolveMaterial)
	{
		return;
	}
	
	ClearHitFlash();
	
	DissolveMID = UMaterialInstanceDynamic::Create(DissolveMaterial, this);
	for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i)
	{
		GetMesh()->SetMaterial(i, DissolveMID);
	}
	DissolveElapsed = 0.f;
	bDissolving = true;
}

void ATFDEnemyBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bDissolving)
	{
		DissolveElapsed += DeltaSeconds;
		const float Amount = FMath::Clamp(DissolveElapsed / FMath::Max(DissolveTime, 0.01f), 0.f, 1.f);
		DissolveMID->SetScalarParameterValue(TEXT("DissolveAmount"), Amount);
		if (Amount >= 1.f)
		{
			bDissolving = false;
		}
	}

	if (!bTelegraphActive)
	{
		return;
	}

	TelegraphElapsed += DeltaSeconds;
	if (TelegraphElapsed >= AttackHitDelay)
	{
		StopTelegraph();
		return;
	}
	TelegraphMID->SetScalarParameterValue(TEXT("Progress"), TelegraphElapsed / AttackHitDelay);
}
