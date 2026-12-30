#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TFDUpgradeCardWidget.generated.h"

class UAbilitySystemComponent;
class UBorder;
class UButton;
class UDataTable;
class UImage;
class UTextBlock;
class UTexture2D;

DECLARE_DELEGATE_OneParam(FTFDCardSelected, int32);

UCLASS(Abstract)
class TFDCLONE_API UTFDUpgradeCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetOption(int32 Index, FName OptionId, const UAbilitySystemComponent* ASC, const UDataTable* Table);
	FTFDCardSelected OnSelected;

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UButton> CardButton;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UBorder> Frame;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> CategoryText;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> NameText;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> DetailText;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> ValueText;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UImage> Artwork;

	UPROPERTY(EditDefaultsOnly, Category="TFD|Upgrade")
	TObjectPtr<UTexture2D> SkillArt;
	UPROPERTY(EditDefaultsOnly, Category="TFD|Upgrade")
	TObjectPtr<UTexture2D> RecoveryArt;
	UPROPERTY(EditDefaultsOnly, Category="TFD|Upgrade")
	TObjectPtr<UTexture2D> CoinArt;

	int32 CardIndex = INDEX_NONE;
	FLinearColor Accent;

	UFUNCTION()
	void HandleClick();
	UFUNCTION()
	void HandleHover();
	UFUNCTION()
	void HandleUnhover();
};
