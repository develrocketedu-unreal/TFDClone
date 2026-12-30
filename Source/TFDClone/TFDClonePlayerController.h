// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TFDClonePlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;
class UTFDExperienceWidget;
class UTFDUpgradeSelectionWidget;

/**
 *  Basic PlayerController class for a third person game
 *  Manages input mappings
 */
UCLASS(abstract)
class ATFDClonePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** 클라이언트에 PlayerState가 복제되면 경험치 위젯을 다시 연결한다. */
	virtual void OnRep_PlayerState() override;

	/** 컨트롤러 종료 시 경험치 위젯을 화면에서 제거하고 참조를 정리한다. */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category ="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** 블루프린트 기본값에서 지정할 경험치 위젯 클래스 */
	UPROPERTY(EditDefaultsOnly, Category = "TFD|UI|Progression")
	TSubclassOf<UTFDExperienceWidget> ExperienceWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "TFD|UI|Progression")
	TSubclassOf<UTFDUpgradeSelectionWidget> UpgradeSelectionClass;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

private:
	/** 현재 로컬 플레이어의 경험치 위젯 인스턴스 */
	UPROPERTY(Transient)
	TObjectPtr<UTFDExperienceWidget> ExperienceWidget;

	UPROPERTY(Transient)
	TObjectPtr<UTFDUpgradeSelectionWidget> UpgradeSelection;

	/** 로컬 플레이어의 경험치 위젯이 없을 때만 생성해 화면에 추가한다. */
	void CreateExperienceWidgetIfNeeded();
};
