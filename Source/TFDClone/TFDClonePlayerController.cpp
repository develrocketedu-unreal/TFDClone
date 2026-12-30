// Copyright Epic Games, Inc. All Rights Reserved.


#include "TFDClonePlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "TFDClone.h"
#include "UI/Progression/TFDExperienceWidget.h"
#include "UI/Progression/TFDUpgradeSelectionWidget.h"
#include "Widgets/Input/SVirtualJoystick.h"

void ATFDClonePlayerController::BeginPlay()
{
	Super::BeginPlay();
	
	if (IsLocalPlayerController() && !ShouldUseTouchControls())
	{
		SetShowMouseCursor(true);

		FInputModeGameAndUI InputMode;

		InputMode.SetHideCursorDuringCapture(false);

		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);

		SetInputMode(InputMode);
	}

	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogTFDClone, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}

	CreateExperienceWidgetIfNeeded();

	if (IsLocalPlayerController() && UpgradeSelectionClass && !IsValid(UpgradeSelection))
	{
		UpgradeSelection = CreateWidget<UTFDUpgradeSelectionWidget>(this, UpgradeSelectionClass);
		if (IsValid(UpgradeSelection) && UpgradeSelection->AddToPlayerScreen(20))
		{
			UpgradeSelection->BindToPlayerState();
		}
		else
		{
			UE_LOG(LogTFDClone, Warning, TEXT("Could not display upgrade selection for %s."), *GetName());
			UpgradeSelection = nullptr;
		}
	}
}

void ATFDClonePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
}

bool ATFDClonePlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void ATFDClonePlayerController::CreateExperienceWidgetIfNeeded()
{
	if (!IsLocalPlayerController() || !ExperienceWidgetClass || IsValid(ExperienceWidget))
	{
		return;
	}

	// 화면에 추가될 때 위젯의 NativeConstruct()에서 PlayerState에 연결한다.
	ExperienceWidget = CreateWidget<UTFDExperienceWidget>(this, ExperienceWidgetClass);
	if (!IsValid(ExperienceWidget) || !ExperienceWidget->AddToPlayerScreen())
	{
		UE_LOG(LogTFDClone, Warning, TEXT("Could not display the experience widget for %s."), *GetName());
		ExperienceWidget = nullptr;
	}
}

void ATFDClonePlayerController::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	// 위젯보다 PlayerState가 늦게 도착하거나 교체되면 다시 연결한다.
	if (IsLocalPlayerController() && IsValid(ExperienceWidget))
	{
		ExperienceWidget->BindToPlayerState();
	}
	if (IsLocalPlayerController() && IsValid(UpgradeSelection))
	{
		UpgradeSelection->BindToPlayerState();
	}
}

void ATFDClonePlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(UpgradeSelection))
	{
		UpgradeSelection->RemoveFromParent();
		UpgradeSelection = nullptr;
	}

	if (IsValid(ExperienceWidget))
	{
		ExperienceWidget->RemoveFromParent();
	}
	ExperienceWidget = nullptr;

	Super::EndPlay(EndPlayReason);
}
