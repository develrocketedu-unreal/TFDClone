#include "UI/Progression/TFDUpgradeCardWidget.h"

#include "AbilitySystem/Abilities/TFDGameplayAbility.h"
#include "AbilitySystem/Effects/TFDHealthRecoveryEffect.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Progression/TFDCommonRewardData.h"
#include "Progression/TFDUpgradeApplication.h"
#include "Progression/TFDUpgradeOptions.h"
#include "UI/Progression/TFDUpgradeCardSource.h"

#define LOCTEXT_NAMESPACE "TFDUpgradeCard"

void UTFDUpgradeCardWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	CardButton->OnClicked.AddDynamic(this, &ThisClass::HandleClick);
	CardButton->OnHovered.AddDynamic(this, &ThisClass::HandleHover);
	CardButton->OnUnhovered.AddDynamic(this, &ThisClass::HandleUnhover);
}

void UTFDUpgradeCardWidget::SetOption(int32 Index, FName OptionId, const UAbilitySystemComponent* ASC,
	const UDataTable* Table)
{
	CardIndex = Index;
	FText Title, Detail, Value;
	TSoftObjectPtr<UTexture2D> Icon;
	UTexture2D* Fallback = SkillArt;
	const bool bCoin = OptionId == TFDUpgradeOptions::CoinId;
	if (bCoin || OptionId == TFDUpgradeOptions::HealthRecoveryId)
	{
		CategoryText->SetText(LOCTEXT("Common", "공통 보상"));
		Accent = FLinearColor::FromSRGBColor(bCoin ? FColor(255, 203, 102) : FColor(93, 244, 198));
		Fallback = bCoin ? CoinArt.Get() : RecoveryArt.Get();
		if (const FTFDCommonRewardRow* Row = TFDUpgradeOptions::FindCommonRewardRow(Table, OptionId))
		{
			Title = Row->RewardName;
			Detail = Row->Description;
			Icon = Row->Icon;
		}
		if (Title.IsEmpty())
		{
			Title = bCoin ? LOCTEXT("Coin", "코인 획득") : LOCTEXT("Heal", "체력 회복");
		}
		Value = bCoin
			? FText::Format(LOCTEXT("Gain", "+{0} 코인"), TFDUpgradeApplication::CoinRewardAmount)
			: FText::Format(LOCTEXT("HP", "+{0} HP"), UTFDHealthRecoveryEffect::RecoveryAmount);
	}
	else
	{
		CategoryText->SetText(LOCTEXT("Skill", "스킬 강화"));
		Accent = FLinearColor::FromSRGBColor(FColor(119, 197, 255));
		int32 Level = 0;
		const UTFDGameplayAbility* Ability = ASC ? TFDUpgradeOptions::FindSkill(*ASC, OptionId, Level) : nullptr;
		if (Ability && Ability->GetClass()->ImplementsInterface(UTFDUpgradeCardSource::StaticClass()))
		{
			ITFDUpgradeCardSource::Execute_GetUpgradeCardInfo(Ability, Level + 1, Title, Detail, Icon);
		}
		if (Title.IsEmpty())
		{
			Title = FText::Format(LOCTEXT("DefaultSkill", "스킬 {0}"), Index + 1);
		}
		if (Detail.IsEmpty())
		{
			Detail = LOCTEXT("DefaultDetail", "스킬 레벨이 1 오릅니다.");
		}
		Value = Ability ? FText::Format(LOCTEXT("Level", "Lv. {0}  →  Lv. {1}"), Level, Level + 1)
			: LOCTEXT("WaitingForSpec", "레벨 +1");
	}

	NameText->SetText(Title);
	DetailText->SetText(Detail);
	ValueText->SetText(Value);
	ValueText->SetColorAndOpacity(Accent);
	CategoryText->SetColorAndOpacity(Accent);
	// 행에 등록된 아이콘은 UImage의 비동기 스트리밍을 사용한다.
	Artwork->SetBrushFromTexture(Fallback);
	if (!Icon.IsNull())
	{
		Artwork->SetBrushFromSoftTexture(Icon);
	}
	if (CardButton->IsHovered()) HandleHover();
	else HandleUnhover();
}

void UTFDUpgradeCardWidget::HandleClick()
{
	OnSelected.ExecuteIfBound(CardIndex);
}

void UTFDUpgradeCardWidget::HandleHover()
{
	Frame->SetBrushColor(Accent);
	SetRenderTranslation(FVector2D(0.f, -8.f));
}

void UTFDUpgradeCardWidget::HandleUnhover()
{
	Frame->SetBrushColor(Accent.CopyWithNewOpacity(0.42f));
	SetRenderTranslation(FVector2D::ZeroVector);
}

#undef LOCTEXT_NAMESPACE
