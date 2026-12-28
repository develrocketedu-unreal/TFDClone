// Copyright Epic Games, Inc. All Rights Reserved.

#include "TFDCloneCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "CollisionQueryParams.h"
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
#include "AbilitySystem/TFDAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "Player/TFDPlayerState.h"

#include "DrawDebugHelpers.h"

#include "AbilitySystem/Attributes/TFDProgressionSet.h"
#include "AbilitySystem/Effects/TFDExpEffect.h"
#include "AbilitySystem/TFDGameplayTags.h"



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

	// Owner = PlayerState(데이터 보관), Avatar = 이 캐릭터(실제 몸)
	ASC->InitAbilityActorInfo(TFDPlayerState, this);

	// 이전 몸에 걸려 있던 바인딩 정리 (리스폰·재초기화 대비)
	if (AbilitySystemComponent && MoveSpeedChangedHandle.IsValid())
	{
		AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UTFDCombatSet::GetMoveSpeedAttribute()).Remove(MoveSpeedChangedHandle);
	}
	AbilitySystemComponent = ASC;

	// MoveSpeed 속성 → CharacterMovement 최대 속도
	MoveSpeedChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UTFDCombatSet::GetMoveSpeedAttribute())
		.AddUObject(this, &ATFDCloneCharacter::OnMoveSpeedChanged);
	GetCharacterMovement()->MaxWalkSpeed = ASC->GetNumericAttribute(UTFDCombatSet::GetMoveSpeedAttribute());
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

	/*
	POP
	*/
	FGameplayEffectSpecHandle Spec = AbilitySystemComponent->MakeOutgoingSpec(
		UTFDExpEffect::StaticClass(), 1.f, AbilitySystemComponent->MakeEffectContext());
	if (Spec.IsValid())
	{
		/*
		UPDATE
		*/
		Spec.Data->SetSetByCallerMagnitude(TFDGameplayTags::SetByCaller_Exp, 25.f);
		/*
		SEND
		*/
		AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	}

	UE_LOG(LogTemp, Warning, TEXT("레벨 %.0f, 경험치 %.0f / %.0f"),
		AbilitySystemComponent->GetNumericAttribute(UTFDProgressionSet::GetLevelAttribute()),
		AbilitySystemComponent->GetNumericAttribute(UTFDProgressionSet::GetExpAttribute()),
		AbilitySystemComponent->GetNumericAttribute(UTFDProgressionSet::GetExpToNextLevelAttribute()));
}

//공격 시작
void ATFDCloneCharacter::StartPrimaryAttack()
{
	// 이동 방향으로 자동 회전하는 기능 해제
	GetCharacterMovement()->bOrientRotationToMovement = false;

	// 컨트롤러의 Yaw 회전 사용
	bUseControllerRotationYaw = true;

	UE_LOG(LogTemp, Warning, TEXT("기본 공격 시작"));
}

//마우스 조준 방향 계산
void ATFDCloneCharacter::UpdatePrimaryAim()
{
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
	TryFirePrimaryHitscan(AimDirection);

	/*
	9. 조준 위치 표시
	*/
	DrawDebugSphere(GetWorld(), AimPoint,15.f,12,FColor::Yellow,false,-1.f);
}

//공격 종료
void ATFDCloneCharacter::StopPrimaryAttack()
{
	// 컨트롤러 회전 사용 해제
	bUseControllerRotationYaw = false;

	// 이동 방향으로 자동 회전 복구
	GetCharacterMovement()->bOrientRotationToMovement = true;

	UE_LOG(LogTemp, Warning, TEXT("기본 공격 종료"));
}

// 스킬 입력 확인
void ATFDCloneCharacter::HandleSkillPressed(FGameplayTag SlotTag)
{
	UE_LOG(LogTFDClone, Log,TEXT("[SkillInput] %s | %s"), *GetClass()->GetName(), *SlotTag.ToString());
}

void ATFDCloneCharacter::TryFirePrimaryHitscan(const FVector& AimDirection)
{
	UWorld* World = GetWorld();

	if (!World || !AbilitySystemComponent)
	{
		return;
	}

	/*
	공격 가능 시간 확인
	*/
	const double Now = World->GetTimeSeconds();

	if (Now < NextPrimaryFireTime)
	{
		return;
	}

	/*
	GAS에서 현재 사거리와 공격 속도 가져오기
	*/
	const float Range = AbilitySystemComponent->GetNumericAttribute(UTFDCombatSet::GetAttackRangeAttribute());

	const float Rate = AbilitySystemComponent->GetNumericAttribute(UTFDCombatSet::GetAttackSpeedAttribute());

	if (Range <= 0.f || Rate <= 0.f)
	{
		return;
	}

	/*
	다음 공격 가능 시간 계산
	*/
	NextPrimaryFireTime = Now + 1.0 / Rate;

	/*
	발사 시작점과 끝점 계산
	*/
	const FVector Start = GetActorLocation();
	const FVector End = Start + AimDirection * Range;

	/*
	자기 자신 충돌 제외
	*/
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);

	/*
	히트스캔 충돌 검사
	*/
	FHitResult Hit;

	const bool bHit = World->LineTraceSingleByChannel(Hit,Start,End,ECC_Pawn,Params);

	/*
	적 명중 여부 확인
	*/
	ATFDEnemyBase* Enemy = Cast<ATFDEnemyBase>(Hit.GetActor());

	const FVector Stop = bHit ? Hit.ImpactPoint : End;
	
	
	//빨간색: 최대거리까지 충돌 없음, 주황색: 벽 등 다른 물체 충돌, 초록색: 적 명중
	const FColor Color = Enemy ? FColor::Green : (bHit ? FColor::Orange : FColor::Red);

	/*
	디버그 라인 출력
	*/
	DrawDebugLine(World, Start, Stop, Color, false, 0.1f, 0, 3.f);

	/*
	피격 대상과 거리 로그 출력
	*/
	UE_LOG(LogTFDClone, Log,TEXT("[Primary] %s | %.0f cm"), *GetNameSafe(Hit.GetActor()), FVector::Dist(Start, Stop));
}