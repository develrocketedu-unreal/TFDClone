// Copyright Epic Games, Inc. All Rights Reserved.

#include "TFDCloneCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "TFDClone.h"
#include "AbilitySystem/TFDAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "Player/TFDPlayerState.h"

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

