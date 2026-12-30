#include "Progression/TFDUpgradeOptions.h"

#include "AbilitySystem/Abilities/TFDGameplayAbility.h"
#include "AbilitySystem/TFDGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Containers/ArrayView.h"
#include "GameplayAbilitySpec.h"
#include "Progression/TFDCommonRewardData.h"

namespace TFDUpgradeOptions
{
	const FName HealthRecoveryId(TEXT("HealthRecovery"));
	const FName CoinId(TEXT("Coin"));
}

namespace
{
	// 카드 생성과 조회에서 동일한 스킬 ID와 표시 순서를 사용한다.
	TConstArrayView<FName> GetSkillCardIds()
	{
		static const FName Ids[] =
		{
			TFDGameplayTags::Input_Ability_Skill1.GetTag().GetTagName(),
			TFDGameplayTags::Input_Ability_Skill2.GetTag().GetTagName(),
			TFDGameplayTags::Input_Ability_Skill3.GetTag().GetTagName()
		};
		static_assert(UE_ARRAY_COUNT(Ids) == TFDUpgradeOptions::CardCount);
		return MakeConstArrayView(Ids);
	}

	const UTFDGameplayAbility* GetCardSkill(const FGameplayAbilitySpec& Spec)
	{
		const auto* Ability = Cast<UTFDGameplayAbility>(Spec.Ability);
		if (!Ability || Spec.PendingRemove || Spec.RemoveAfterActivation
			|| Ability->GetAbilityType() != ETFDAbilityType::Skill)
		{
			return nullptr;
		}
		return Ability;
	}
}

const FTFDCommonRewardRow* TFDUpgradeOptions::FindCommonRewardRow(const UDataTable* Table, FName OptionId)
{
	if ((OptionId != HealthRecoveryId && OptionId != CoinId)
		|| !IsValid(Table) || Table->GetRowStruct() != FTFDCommonRewardRow::StaticStruct())
	{
		return nullptr;
	}
	return Table->FindRow<FTFDCommonRewardRow>(OptionId, TEXT("TFDUpgradeOptions"), false);
}

const UTFDGameplayAbility* TFDUpgradeOptions::FindSkill(
	const UAbilitySystemComponent& ASC, FName OptionId, int32& OutLevel)
{
	OutLevel = 0;
	if (!GetSkillCardIds().Contains(OptionId))
	{
		return nullptr;
	}

	for (const FGameplayAbilitySpec& Spec : ASC.GetActivatableAbilities())
	{
		const UTFDGameplayAbility* Ability = GetCardSkill(Spec);
		if (Ability && Ability->GetInputTag().GetTagName() == OptionId)
		{
			// 표시 정보는 스킬 정의에 있고 레벨은 이 플레이어의 Spec에 있다.
			OutLevel = Spec.Level;
			return Ability;
		}
	}
	return nullptr;
}

void TFDUpgradeOptions::Generate(const UAbilitySystemComponent& ASC, TArray<FName>& OutOptionIds)
{
	const auto SkillIds = GetSkillCardIds();

	// 플레이어가 보유한 일반 스킬의 현재 레벨만 한 번 읽는다.
	TOptional<int32> Levels[CardCount];
	for (const FGameplayAbilitySpec& Spec : ASC.GetActivatableAbilities())
	{
		const UTFDGameplayAbility* Ability = GetCardSkill(Spec);
		if (!Ability)
		{
			continue;
		}

		// 같은 태그가 중복 등록된 경우 기존 입력 처리처럼 첫 스킬을 사용한다.
		const int32 Index = SkillIds.IndexOfByKey(Ability->GetInputTag().GetTagName());
		if (Index != INDEX_NONE && !Levels[Index].IsSet())
		{
			Levels[Index] = Spec.Level;
		}
	}

	OutOptionIds.SetNum(CardCount, EAllowShrinking::No);
	for (int32 Index = 0; Index < CardCount; ++Index)
	{
		if (Levels[Index].IsSet() && Levels[Index].GetValue() < UTFDGameplayAbility::MaxAbilityLevel)
		{
			OutOptionIds[Index] = SkillIds[Index];
			continue;
		}

		// 현재 체력과 관계없이 각 카드를 독립 추첨한다. 확률은 기획 확정 전까지 각각 50%다.
		OutOptionIds[Index] = FMath::RandBool() ? HealthRecoveryId : CoinId;
	}
}
