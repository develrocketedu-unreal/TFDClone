#include "UI/Progression/TFDUpgradeSelectionWidget.h"

#include "AbilitySystem/TFDAbilitySystemComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "Player/TFDPlayerState.h"
#include "Progression/TFDProgressionComponent.h"
#include "UI/Progression/TFDUpgradeCardWidget.h"

#define LOCTEXT_NAMESPACE "TFDUpgradeSelection"

void UTFDUpgradeSelectionWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	SetVisibility(ESlateVisibility::Collapsed);
	CardOne->OnSelected.BindUObject(this, &ThisClass::SelectCard);
	CardTwo->OnSelected.BindUObject(this, &ThisClass::SelectCard);
	CardThree->OnSelected.BindUObject(this, &ThisClass::SelectCard);
}

void UTFDUpgradeSelectionWidget::BindToPlayerState()
{
	const ATFDPlayerState* PS = GetOwningPlayerState<ATFDPlayerState>();
	UTFDProgressionComponent* Progression = IsValid(PS) ? PS->GetProgressionComponent() : nullptr;
	if (!IsValid(Progression) || Progression != BoundProgression.Get())
	{
		Unbind();
		if (!IsValid(Progression))
		{
			return;
		}
		BoundProgression = Progression;
		Progression->OnUpgradeOfferChanged.AddUObject(this, &ThisClass::DisplayOffer);
		Progression->OnUpgradeRejected.AddUObject(this, &ThisClass::HandleRejected);
	}
	// PlayerState보다 먼저 복제된 선택지도 놓치지 않는다.
	DisplayOffer(Progression->GetCurrentUpgradeOffer());
}

void UTFDUpgradeSelectionWidget::DisplayOffer(const FTFDUpgradeOffer& Offer)
{
	UTFDProgressionComponent* Progression = BoundProgression.Get();
	APlayerController* PC = GetOwningPlayer();
	if (!Progression || !PC || !Progression->IsSelectingUpgrade())
	{
		CloseSelection();
		return;
	}

	PendingText->SetText(FText::Format(LOCTEXT("Remaining", "남은 선택  {0}회"), Offer.PendingUpgradeCount));
	CoinText->SetText(FText::Format(LOCTEXT("Balance", "보유 코인  {0}"), Progression->GetRunCoins()));
	// 추가 레벨업은 현재 카드 및 진행 중인 요청을 유지한다.
	if (DisplayedOfferId == Offer.OfferId)
	{
		return;
	}

	const bool bOpening = DisplayedOfferId == 0;
	DisplayedOfferId = Offer.OfferId;
	bAwaitingResult = false;
	const ATFDPlayerState* PS = CastChecked<ATFDPlayerState>(Progression->GetOwner());
	UTFDUpgradeCardWidget* Cards[] = { CardOne.Get(), CardTwo.Get(), CardThree.Get() };
	static_assert(UE_ARRAY_COUNT(Cards) == TFDUpgradeOptions::CardCount);
	for (int32 Index = 0; Index < TFDUpgradeOptions::CardCount; ++Index)
	{
		Cards[Index]->SetOption(Index, Offer.OptionIds[Index], PS->GetTFDAbilitySystemComponent(),
			Progression->GetCommonRewardTable());
	}

	StatusText->SetText(LOCTEXT("Hint", "원하는 카드를 클릭하세요"));
	if (bOpening)
	{
		bRestoreCursor = PC->bShowMouseCursor;
		SetVisibility(ESlateVisibility::Visible);
		PC->SetShowMouseCursor(true);
		UWidgetBlueprintLibrary::SetInputMode_UIOnlyEx(PC, this, EMouseLockMode::DoNotLock, true);
	}
}

void UTFDUpgradeSelectionWidget::SelectCard(int32 Index)
{
	UTFDProgressionComponent* Progression = BoundProgression.Get();
	if (!Progression || bAwaitingResult || DisplayedOfferId == 0 ||
		DisplayedOfferId != Progression->GetCurrentUpgradeOffer().OfferId ||
		!Progression->GetCurrentUpgradeOffer().OptionIds.IsValidIndex(Index))
	{
		return;
	}
	// 리슨 서버에서는 RPC 안에서 곧바로 다음 카드가 표시될 수 있다.
	bAwaitingResult = true;
	StatusText->SetText(LOCTEXT("Waiting", "선택을 적용하고 있습니다"));
	Progression->ServerSelectUpgrade(DisplayedOfferId, Index);
}

void UTFDUpgradeSelectionWidget::HandleRejected(int32 OfferId)
{
	if (DisplayedOfferId == OfferId && bAwaitingResult)
	{
		bAwaitingResult = false;
		StatusText->SetText(LOCTEXT("Failed", "보상을 적용할 수 없습니다. 다시 선택하세요."));
	}
}

FReply UTFDUpgradeSelectionWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent)
{
	return FReply::Handled().SetUserFocus(TakeWidget());
}

void UTFDUpgradeSelectionWidget::CloseSelection()
{
	if (DisplayedOfferId == 0)
	{
		return;
	}
	DisplayedOfferId = 0;
	bAwaitingResult = false;
	SetVisibility(ESlateVisibility::Collapsed);
	if (APlayerController* PC = GetOwningPlayer())
	{
		// 프로젝트에서 사용 중인 마우스 조준 모드로 복귀한다.
		UWidgetBlueprintLibrary::SetInputMode_GameAndUIEx(PC, nullptr, EMouseLockMode::DoNotLock, false, true);
		PC->SetShowMouseCursor(bRestoreCursor);
	}
}

void UTFDUpgradeSelectionWidget::Unbind()
{
	if (UTFDProgressionComponent* Progression = BoundProgression.Get())
	{
		Progression->OnUpgradeOfferChanged.RemoveAll(this);
		Progression->OnUpgradeRejected.RemoveAll(this);
	}
	BoundProgression.Reset();
	CloseSelection();
}

void UTFDUpgradeSelectionWidget::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
