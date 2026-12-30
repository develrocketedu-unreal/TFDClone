#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TFDUpgradeSelectionWidget.generated.h"

class UTextBlock;
class UTFDProgressionComponent;
class UTFDUpgradeCardWidget;
struct FTFDUpgradeOffer;

UCLASS(Abstract)
class TFDCLONE_API UTFDUpgradeSelectionWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void BindToPlayerState();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent) override;

private:
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTFDUpgradeCardWidget> CardOne;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTFDUpgradeCardWidget> CardTwo;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTFDUpgradeCardWidget> CardThree;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> PendingText;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> CoinText;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> StatusText;

	TWeakObjectPtr<UTFDProgressionComponent> BoundProgression;
	int32 DisplayedOfferId = 0;
	bool bAwaitingResult = false;
	bool bRestoreCursor = false;

	void Unbind();
	void DisplayOffer(const FTFDUpgradeOffer& Offer);
	void SelectCard(int32 Index);
	void HandleRejected(int32 OfferId);
	void CloseSelection();
};
