// Copyright Epic Games, Inc. All Rights Reserved.

#include "TFDCloneCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Enemy/TFDEnemyBase.h"
#include "InputActionValue.h"
#include "InputAction.h"
#include "TFDClone.h"
#include "TimerManager.h"
#include "AbilitySystem/TFDAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "Player/TFDPlayerState.h"
#include "Progression/TFDProgressionComponent.h"

#include "DrawDebugHelpers.h"

#include "AbilitySystem/Attributes/TFDProgressionSet.h"
#include "AbilitySystem/Effects/TFDExpEffect.h"
#include "AbilitySystem/TFDGameplayTags.h"
#include "AbilitySystem/Abilities/TFDGameplayAbility.h"



ATFDCloneCharacter::ATFDCloneCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a quarter-view camera boom (fixed angle, does not follow controller or character rotation)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetUsingAbsoluteRotation(true);
	CameraBoom->SetRelativeRotation(FRotator(-40.0f, 0.0f, 0.0f));// Pitch -45 ~ -60
	CameraBoom->TargetArmLength = 1000.0f;// 1000 ~ 1500
	CameraBoom->bUsePawnControlRotation = false;
	CameraBoom->bInheritPitch = false;
	CameraBoom->bInheritYaw = false;
	CameraBoom->bInheritRoll = false;
	CameraBoom->bDoCollisionTest = false;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void ATFDCloneCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ATFDCloneCharacter::Move);

		// Looking: 쿼터뷰에서는 카메라 회전을 쓰지 않으므로 Look / MouseLook 바인딩 제거
		
		// 기본 공격
		if (PrimaryAttackAction)
		{
			EnhancedInputComponent->BindAction(PrimaryAttackAction, ETriggerEvent::Started,this, &ATFDCloneCharacter::StartPrimaryAttack);
			EnhancedInputComponent->BindAction(PrimaryAttackAction, ETriggerEvent::Triggered,this, &ATFDCloneCharacter::UpdatePrimaryAim);
			EnhancedInputComponent->BindAction(PrimaryAttackAction, ETriggerEvent::Completed, this, &ATFDCloneCharacter::StopPrimaryAttack);
			EnhancedInputComponent->BindAction(PrimaryAttackAction, ETriggerEvent::Canceled,this, &ATFDCloneCharacter::StopPrimaryAttack);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("PrimaryAttackAction이 할당되지 않았습니다."));
		}
		
		/*
		스킬 입력 바인딩
		*/
		const auto BindSkill = [this, EnhancedInputComponent]( const UInputAction* Action, FGameplayTag SlotTag)
		{
			if (!Action)
			{
				UE_LOG(LogTFDClone, Warning,TEXT("[SkillInput] Missing action for %s"), *SlotTag.ToString());

				return;
			}

			EnhancedInputComponent->BindAction(Action, ETriggerEvent::Started, this, &ATFDCloneCharacter::HandleSkillPressed, SlotTag);
		};

		BindSkill(Skill1Action, TFDGameplayTags::Input_Ability_Skill1);
		BindSkill(Skill2Action, TFDGameplayTags::Input_Ability_Skill2);
		BindSkill(Skill3Action, TFDGameplayTags::Input_Ability_Skill3);
		
		/*
		자동조준 바인딩
		*/
		if (AutoAimAction)
		{
			EnhancedInputComponent->BindAction(AutoAimAction,ETriggerEvent::Started,this,&ATFDCloneCharacter::ToggleAutoAim);
		}
		else
		{
			UE_LOG(LogTFDClone, Warning, TEXT("[AutoAim] Missing AutoAimAction"));
		}
		
	}
	else
	{
		UE_LOG(LogTFDClone, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void ATFDCloneCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void ATFDCloneCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void ATFDCloneCharacter::DoMove(float Right, float Forward)
{
	if (IsPlayerDead())
	{
		return;
	}
	
	if (GetController() != nullptr)
	{
		// quarter view: move relative to the fixed camera yaw, not the control rotation
		const FRotator YawRotation(0, CameraBoom->GetComponentRotation().Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void ATFDCloneCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void ATFDCloneCharacter::DoJumpStart()
{
	// signal the character to jump
	Jump();
}

void ATFDCloneCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}

void ATFDCloneCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// 서버: 컨트롤러가 빙의한 시점에 PlayerState가 확정된다
	InitAbilitySystem();
	GiveStartupAbilities();
}

void ATFDCloneCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	// 클라이언트: PlayerState가 리플리케이션으로 도착한 시점
	InitAbilitySystem();
}

void ATFDCloneCharacter::InitAbilitySystem()
{
    ATFDPlayerState* TFDPlayerState = GetPlayerState<ATFDPlayerState>();

    if (!TFDPlayerState)
    {
        return;
    }

    UTFDAbilitySystemComponent* ASC = TFDPlayerState->GetTFDAbilitySystemComponent();

    if (!ASC)
    {
        return;
    }

	// 기존 이벤트 바인딩 해제
	UnbindAbilitySystemEvents();

    /*
    GAS 초기화
    */
    ASC->InitAbilityActorInfo(TFDPlayerState, this);
    AbilitySystemComponent = ASC;

    /*
    이동속도 변경 이벤트 등록
    */
    MoveSpeedChangedHandle =ASC->GetGameplayAttributeValueChangeDelegate(UTFDCombatSet::GetMoveSpeedAttribute())
        .AddUObject(this, &ATFDCloneCharacter::OnMoveSpeedChanged);

    GetCharacterMovement()->MaxWalkSpeed = ASC->GetNumericAttribute(UTFDCombatSet::GetMoveSpeedAttribute());

    /*
    서버에서 체력 소진 이벤트 등록
    */
    if (HasAuthority())
    {
        const UTFDCombatSet* CombatSet = TFDPlayerState->GetCombatSet();

        if (CombatSet)
        {
            OutOfHealthHandle =CombatSet->OnOutOfHealth.AddUObject(this, &ATFDCloneCharacter::HandleOutOfHealth);
        }
    }

    /*
    서버 및 클라이언트에서 사망 태그 변경 감지
    */
    DeadTagChangedHandle =ASC->RegisterAndCallGameplayTagEvent(
    	 TFDGameplayTags::State_Dead,
    		FOnGameplayEffectTagCountChanged::FDelegate::CreateUObject(this,&ATFDCloneCharacter::OnDeadTagChanged),
            EGameplayTagEventType::NewOrRemoved);

    /*
    초기화 시 이미 체력이 0인 경우 처리
    */
    if (HasAuthority() &&
        ASC->GetNumericAttribute(UTFDCombatSet::GetHealthAttribute()) <= 0.f &&
        !IsPlayerDead())
    {
        HandleOutOfHealth(nullptr, 0.f);
    }
}

void ATFDCloneCharacter::GiveStartupAbilities()
{
	if (!HasAuthority() || !AbilitySystemComponent)
	{
		return;
	}
	for (const TSubclassOf<UTFDGameplayAbility>& AbilityClass : StartupAbilities)
	{
		if (!AbilityClass || AbilitySystemComponent->FindAbilitySpecFromClass(AbilityClass))
		{
			continue;
		}
		AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1));
	}
	
}

void ATFDCloneCharacter::OnMoveSpeedChanged(const FOnAttributeChangeData& Data)
{
	GetCharacterMovement()->MaxWalkSpeed = Data.NewValue;
}

UAbilitySystemComponent* ATFDCloneCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ATFDCloneCharacter::TestExp25()
{
	if (!AbilitySystemComponent)
	{
		return;
	}
	
	// 성장 컴포넌트를 통한 경험치 지급
	if (ATFDPlayerState* PS = GetPlayerState<ATFDPlayerState>())
	{
		if (UTFDProgressionComponent* Progression = PS->GetProgressionComponent())
		{
			Progression->GrantExp(25.f);
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("레벨 %.0f, 경험치 %.0f / %.0f"),
		AbilitySystemComponent->GetNumericAttribute(UTFDProgressionSet::GetLevelAttribute()),
		AbilitySystemComponent->GetNumericAttribute(UTFDProgressionSet::GetExpAttribute()),
		AbilitySystemComponent->GetNumericAttribute(UTFDProgressionSet::GetExpToNextLevelAttribute()));
}

// 공격 시작
void ATFDCloneCharacter::StartPrimaryAttack()
{
	if (IsPlayerDead())
	{
		return;
	}
	
	bPrimaryHeld = true;

	UpdateAimRotationMode();

	UE_LOG(LogTemp, Warning, TEXT("기본 공격 시작"));
}

//마우스 조준 방향 계산
void ATFDCloneCharacter::UpdatePrimaryAim()
{
	if (!bPrimaryHeld || AutoAimTarget.IsValid())
	{
		return;
	}
	
	APlayerController* PC = Cast<APlayerController>(GetController());

	if (!PC || !PC->IsLocalController())
	{
		return;
	}

	/*
	1. 마우스 화면 좌표를 월드 광선으로 변환
	*/
	FVector WorldOrigin;
	FVector WorldDirection;

	if (!PC->DeprojectMousePositionToWorld(
		WorldOrigin, WorldDirection))
	{
		return;
	}

	/*
	2. 플레이어 위치 가져오기
	*/
	const FVector PlayerLocation = GetActorLocation();

	/*
	3. 평면과 평행한 경우 예외 처리
	*/
	if (FMath::IsNearlyZero(WorldDirection.Z))
	{
		return;
	}

	/*
	4. 캐릭터 높이의 평면까지 거리 계산
	*/
	const double Distance = (PlayerLocation.Z - WorldOrigin.Z) / WorldDirection.Z;

	if (Distance <= 0.0)
	{
		return;
	}

	/*
	5. 실제 조준 위치 계산
	*/
	const FVector AimPoint = WorldOrigin + WorldDirection * Distance;

	/*
	6. 플레이어에서 조준 위치로 향하는 방향
	*/
	const FVector AimDirection = (AimPoint - PlayerLocation).GetSafeNormal2D();

	if (AimDirection.IsNearlyZero())
	{
		return;
	}

	/*
	7. 캐릭터 회전
	*/
	PC->SetControlRotation(AimDirection.Rotation());

	/*
	8. 기본 공격 히트스캔
	*/
	RequestPrimaryShot(AimDirection);

	/*
	9. 조준 위치 표시
	*/
	DrawDebugSphere(GetWorld(), AimPoint,15.f,12,FColor::Yellow,false,-1.f);
}

// 공격 종료
void ATFDCloneCharacter::StopPrimaryAttack()
{
	bPrimaryHeld = false;

	UpdateAimRotationMode();

	UE_LOG(LogTemp, Warning, TEXT("기본 공격 종료"));
}

// 스킬 입력 확인
void ATFDCloneCharacter::HandleSkillPressed(FGameplayTag SlotTag)
{
	if (!AbilitySystemComponent || IsPlayerDead())
	{
		return;
	}

	for (const FGameplayAbilitySpec& Spec : AbilitySystemComponent->GetActivatableAbilities())
	{
		const UTFDGameplayAbility* Ability = Cast<UTFDGameplayAbility>(Spec.Ability);
		if (!Ability || Ability->GetInputTag() != SlotTag)
		{
			continue;
		}

		const bool bActivated = AbilitySystemComponent->TryActivateAbility(Spec.Handle);
		UE_LOG(LogTFDClone, Log, TEXT("[SkillInput] %s | %s"), *SlotTag.ToString(), bActivated ? TEXT("발동") : TEXT("실패"));
		return;
	}

	UE_LOG(LogTFDClone, Log, TEXT("[SkillInput] %s | 등록된 스킬 없음"), *SlotTag.ToString());
}

/*
기본공격 요청
*/
void ATFDCloneCharacter::RequestPrimaryShot(const FVector& AimDirection)
{
	/*
	1. 수동 공격 및 자동공격 여부 확인
	*/
	if ((!bPrimaryHeld && !AutoAimTarget.IsValid()) ||
		!IsLocallyControlled() ||
		!AbilitySystemComponent ||
		!GetWorld() ||
		IsPlayerDead())
    {
        return;
    }

    /*
    2. 다음 공격 가능 시간 확인
    */
    const double Now = GetWorld()->GetTimeSeconds();

    if (Now < NextPrimaryFireTime ||
        AimDirection.ContainsNaN())
    {
        return;
    }

    /*
    3. 조준 방향 계산
    */
    const FVector Direction =AimDirection.GetSafeNormal2D();

    /*
    4. 공격속도 가져오기
    */
    const float Rate =AbilitySystemComponent->GetNumericAttribute(UTFDCombatSet::GetAttackSpeedAttribute());

    if (Direction.IsNearlyZero() ||
        !FMath::IsFinite(Rate) ||
        Rate <= 0.f)
    {
        return;
    }

    /*
    5. 다음 공격 가능 시간 계산
    */
    NextPrimaryFireTime = Now + 1.0 / Rate;

    /*
    6. 서버에 조준 방향 전달
    */
    ServerTryPrimary(FVector_NetQuantizeNormal(Direction));
}

/*
서버 기본공격 처리
*/
void ATFDCloneCharacter::ServerTryPrimary_Implementation(FVector_NetQuantizeNormal AimDirection)
{
    UAbilitySystemComponent* ASC = AbilitySystemComponent.Get();

    /*
    1. 공격자 유효성 검사
    */
    if (!IsValid(ASC) ||
        ASC->GetAvatarActor() != this ||
        !IsPlayerControlled() ||
        !GetWorld() ||
        AimDirection.ContainsNaN())
    {
        return;
    }

    /*
    2. 조준 방향 및 생존 여부 확인
    */
    const FVector Direction =AimDirection.GetSafeNormal2D();

    if (Direction.IsNearlyZero() ||
        ASC->GetNumericAttribute(UTFDCombatSet::GetHealthAttribute()) <= 0.f)
    {
        return;
    }

    /*
    3. 강화 선택 중 공격 방지
    */
    const ATFDPlayerState* PS =GetPlayerState<ATFDPlayerState>();

    if (!PS ||
        (PS->GetProgressionComponent() &&
         PS->GetProgressionComponent()->IsSelectingUpgrade()))
    {
        return;
    }

    /*
    4. 서버 기준 공격속도 확인
    */
    const double Now = GetWorld()->GetTimeSeconds();

    const float Rate =ASC->GetNumericAttribute(UTFDCombatSet::GetAttackSpeedAttribute());

    if (!FMath::IsFinite(Rate) || Rate <= 0.f)
    {
        return;
    }

    const double Interval = 1.0 / Rate;

    /*
    네트워크 도착 시간 오차 허용
    */
    if (Now + FMath::Min(0.03, Interval * 0.2)< NextServerShotTime)
    {
        return;
    }

    NextServerShotTime =FMath::Max(Now, NextServerShotTime) + Interval;

    /*
    5. GA에서 사용할 조준 방향 임시 저장
    */
    TGuardValue<FVector> ShotDirection(PrimaryShotDirection,Direction);

    /*
    6. 기본공격 GameplayTag 전달
    */
    HandleSkillPressed(TFDGameplayTags::Input_Ability_Primary);
}

/*
기본공격 디버그 라인 출력
*/
void ATFDCloneCharacter::ClientDrawPrimary_Implementation(FVector_NetQuantize Start,FVector_NetQuantize Stop,bool bHit,bool bEnemy)
{
    const FColor Color = bEnemy ? FColor::Green: (bHit ? FColor::Orange : FColor::Red);

    DrawDebugLine(GetWorld(),Start,Stop,Color,false,0.1f,0,3.f);
}

void ATFDCloneCharacter::UpdateAimRotationMode()
{
	/*
	사망 상태에서는 회전 차단
	*/
	if (IsPlayerDead())
	{
		bUseControllerRotationYaw = false;
		GetCharacterMovement()->bOrientRotationToMovement = false;
		return;
	}

	
	const bool bAiming = bPrimaryHeld || AutoAimTarget.IsValid();

	bUseControllerRotationYaw = bAiming;

	GetCharacterMovement()->bOrientRotationToMovement = !bAiming;
}

bool ATFDCloneCharacter::TracePrimary(FHitResult& Hit, const FVector& Start, const FVector& End) const
{
	/*
	충돌 검사 대상 설정
	*/
	FCollisionObjectQueryParams Types(ECC_Enemy);

	Types.AddObjectTypesToQuery(ECC_WorldStatic);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
	Types.AddObjectTypesToQuery(ECC_PhysicsBody);

	/*
	자기 자신 제외
	*/
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);

	/*
	첫 번째 충돌 검사
	*/
	return GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, Types, Params);
}


/*
 자동조준
*/

void ATFDCloneCharacter::ToggleAutoAim()
{
	if (IsPlayerDead())
	{
		return;
	}
	
	FTimerManager& Timers = GetWorldTimerManager();

	/*
	이미 실행 중이면 자동조준 종료
	*/
	if (Timers.IsTimerActive(AutoAimTimer))
	{
		StopAutoAim();
		return;
	}

	UE_LOG(LogTFDClone, Log, TEXT("[AutoAim] ON"));

	/*
	첫 번째 적 탐색은 즉시 실행
	*/
	RefreshAutoAim();
}

void ATFDCloneCharacter::StopAutoAim()
{
	/*
	반복 타이머 제거
	*/
	GetWorldTimerManager().ClearTimer(AutoAimTimer);

	/*
	타겟 초기화
	*/
	AutoAimTarget.Reset();

	/*
	회전 방식 복구
	*/
	UpdateAimRotationMode();

	UE_LOG(LogTFDClone, Log, TEXT("[AutoAim] OFF"));
}

void ATFDCloneCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(AutoAimTimer);

	UnbindAbilitySystemEvents();

	Super::EndPlay(EndPlayReason);
}

ATFDEnemyBase* ATFDCloneCharacter::FindNearestEnemy() const
{
    if (!AbilitySystemComponent)
    {
        return nullptr;
    }

    /*
    1. 현재 캐릭터의 기본 공격 사거리 가져오기
    */
    const float Range = AbilitySystemComponent->GetNumericAttribute(UTFDCombatSet::GetAttackRangeAttribute());

    if (Range <= 0.f)
    {
        return nullptr;
    }

    /*
    2. 캐릭터 위치 가져오기
    */
    const FVector Start = GetActorLocation();

    /*
    3. 사거리 안의 적 검색
    */
    TArray<FOverlapResult> Candidates;

    GetWorld()->OverlapMultiByObjectType(Candidates, Start, FQuat::Identity, FCollisionObjectQueryParams(ECC_Enemy), FCollisionShape::MakeSphere(Range));

    /*
    4. 가장 가까운 적을 저장할 변수
    */
    ATFDEnemyBase* Best = nullptr;

    double BestDistSq = static_cast<double>(Range) * Range;

    /*
    5. 검색된 적들을 순회
    */
    for (const FOverlapResult& Result : Candidates)
    {
        ATFDEnemyBase* Enemy = Cast<ATFDEnemyBase>(Result.GetActor());

        if (!IsValid(Enemy))
        {
            continue;
        }

        /*
        6. 수평 거리 계산
        */
        FVector Offset = Enemy->GetActorLocation() - Start;

        Offset.Z = 0.0;

        const double DistSq = Offset.SizeSquared();

        if (Offset.IsNearlyZero() || DistSq > BestDistSq)
        {
            continue;
        }

        /*
        7. 죽은 적 제외
        */
        const UAbilitySystemComponent* EnemyASC = Enemy->GetAbilitySystemComponent();

        if (!EnemyASC ||EnemyASC-> HasMatchingGameplayTag(TFDGameplayTags::State_Dead))
        {
            continue;
        }

        /*
        8. 벽이나 장애물에 가려진 적 제외
        */
        FHitResult Hit;

        if (!TracePrimary(Hit, Start, Start + Offset) || Hit.GetActor() != Enemy)
        {
            continue;
        }

        /*
        9. 가장 가까운 적 갱신
        */
        Best = Enemy;
        BestDistSq = DistSq;
    }

    return Best;
}

void ATFDCloneCharacter::RefreshAutoAim()
{

	//로컬 플레이어 확인
	APlayerController* PC = Cast<APlayerController>(GetController());

	if (!PC || !PC->IsLocalController() || IsPlayerDead())
	{
		bPrimaryHeld = false;
		StopAutoAim();
		return;
	}
	
	// 가장 가까운 적 검색
	ATFDEnemyBase* Target = FindNearestEnemy();
	
	// 타겟이 변경된 경우 로그 출력
	if (AutoAimTarget.Get() != Target)
	{
		UE_LOG(LogTFDClone, Log, TEXT("[AutoAim] Target = %s"), *GetNameSafe(Target));
	}
	
	//타겟 저장 및 회전 방식 갱신
	AutoAimTarget = Target;

	UpdateAimRotationMode();
	
	float NextDelay = 0.1f;
	
	//유효한 대상이 있으면 자동공격
	if (IsValid(Target) && Target->GetActorEnableCollision())
	{
		const FVector Start = GetActorLocation();
		const FVector Direction = (Target->GetActorLocation() - Start).GetSafeNormal2D();

		if (!Direction.IsNearlyZero())
		{
			//적 방향으로 캐릭터 회전
			
			PC->SetControlRotation(Direction.Rotation());

			
			//기본공격 요청
			RequestPrimaryShot(Direction);

			
			//자동조준 디버그 라인
			DrawDebugLine(GetWorld(), Start, Target->GetActorLocation(), FColor::Cyan, false, 0.1f, 0,1.f);

			
			//다음 공격 가능 시간 계산
			const double RemainingTime = NextPrimaryFireTime = GetWorld()->GetTimeSeconds();

			if (RemainingTime > 0.0)
			{
				NextDelay = static_cast<float>(FMath::Min(0.1, RemainingTime));
			}
		}
	}

	
	//다음 자동조준 및 공격 예약
	if (IsPlayerDead())
	{
		return;
	}

	GetWorldTimerManager().SetTimer(AutoAimTimer, this, &ATFDCloneCharacter::RefreshAutoAim, NextDelay, false);
}

/*
플레이어 사망 여부 확인
*/
bool ATFDCloneCharacter::IsPlayerDead() const
{
	return AbilitySystemComponent && AbilitySystemComponent->HasMatchingGameplayTag(TFDGameplayTags::State_Dead);
}

/*
플레이어 체력 소진 처리
서버에서만 실행
*/
void ATFDCloneCharacter::HandleOutOfHealth(AActor* Killer, float DamageAmount)
{
	
	//서버 권한 및 중복 사망 검사
	if (!HasAuthority() ||
		!AbilitySystemComponent ||
		AbilitySystemComponent->GetAvatarActor() != this ||
		IsPlayerDead())
	{
		return;
	}
	
	UE_LOG(LogTFDClone, Warning, TEXT("[PlayerDeath] Player = %s | Killer = %s | Damage = %.1f"), *GetNameSafe(this), *GetNameSafe(Killer), DamageAmount);

	AbilitySystemComponent->AddLooseGameplayTag(TFDGameplayTags::State_Dead,1, EGameplayTagReplicationState::CountToOwner);
	AbilitySystemComponent->CancelAllAbilities();
}

/*
사망 태그 변경 감지
서버 및 클라이언트에서 실행
*/
void ATFDCloneCharacter::OnDeadTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount > 0)
	{
		EnterDeadState();
	}
}

/*
플레이어 사망 상태 적용
*/
void ATFDCloneCharacter::EnterDeadState()
{

	bPrimaryHeld = false;
	StopAutoAim();
	StopJumping();
	ConsumeMovementInputVector();

	UCharacterMovementComponent* Movement =GetCharacterMovement();

	if (Movement)
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	
	UE_LOG(LogTFDClone, Warning,TEXT("[DeadState] %s | Authority = %d | Local = %d"), *GetNameSafe(this), HasAuthority(), IsLocallyControlled());
}

/*
GAS 관련 이벤트 바인딩 해제
*/
void ATFDCloneCharacter::UnbindAbilitySystemEvents()
{
	if (!AbilitySystemComponent)
	{
		return;
	}

	// 이동속도 변경 이벤트 해제
	if (MoveSpeedChangedHandle.IsValid())
	{
		AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UTFDCombatSet::GetMoveSpeedAttribute()).Remove(MoveSpeedChangedHandle);
		MoveSpeedChangedHandle.Reset();
	}

	// 체력 소진 이벤트 해제
	if (OutOfHealthHandle.IsValid())
	{
		const UTFDCombatSet* CombatSet =AbilitySystemComponent->GetSet<UTFDCombatSet>();

		if (CombatSet)
		{
			CombatSet->OnOutOfHealth.Remove(OutOfHealthHandle);
		}

		OutOfHealthHandle.Reset();
	}

	// 사망 태그 변경 이벤트 해제
	if (DeadTagChangedHandle.IsValid())
	{
		AbilitySystemComponent->UnregisterGameplayTagEvent(DeadTagChangedHandle,TFDGameplayTags::State_Dead,EGameplayTagEventType::NewOrRemoved);
		DeadTagChangedHandle.Reset();
	}
}