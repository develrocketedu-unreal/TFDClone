#include "Progression/TFDUpgradeApplication.h"

#include "AbilitySystem/Abilities/TFDGameplayAbility.h"
#include "AbilitySystem/Effects/TFDHealthRecoveryEffect.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"
#include "GameplayAbilitySpec.h"
#include "Progression/TFDCommonRewardData.h"
#include "Progression/TFDUpgradeOptions.h"
#include "TFDClone.h"

bool TFDUpgradeApplication::TryApplyUpgrade(UAbilitySystemComponent& ASC, FName OptionId,
	const UDataTable* CommonRewardTable, int32& InOutRunCoins)
{
	const AActor* Owner = ASC.GetOwnerActor();
	if (!IsValid(Owner) || !Owner->HasAuthority())
	{
		return false;
	}

	// 체력 회복 카드
	if (OptionId == TFDUpgradeOptions::HealthRecoveryId)
	{
		// 공통 보상 데이터 조회
		const FTFDCommonRewardRow* Row =
			TFDUpgradeOptions::FindCommonRewardRow(
				CommonRewardTable,
				OptionId
			);

		// 데이터 유효성 확인
		if (!Row || !Row->RewardEffect)
		{
			UE_LOG(LogTFDClone, Warning,
				TEXT("[Progression] 체력 회복 보상 데이터 또는 GE가 없습니다."));

			return false;
		}

		// 체력 회복 GameplayEffect 가져오기
		const UTFDHealthRecoveryEffect* Effect =
			Cast<UTFDHealthRecoveryEffect>(
				Row->RewardEffect.GetDefaultObject()
			);

		// GameplayEffect 유효성 확인
		if (!IsValid(Effect))
		{
			UE_LOG(LogTFDClone, Warning,
				TEXT("[Progression] 체력 회복 GE 설정이 올바르지 않습니다."));

			return false;
		}

		// 체력 회복 적용
		return Effect->TryApplyToSelf(ASC);
	}

	// 코인 획득 카드
	if (OptionId == TFDUpgradeOptions::CoinId)
	{
		if (!TFDUpgradeOptions::FindCommonRewardRow(CommonRewardTable, OptionId)
			|| InOutRunCoins > MAX_int32 - CoinRewardAmount)
		{
			return false;
		}

		InOutRunCoins += CoinRewardAmount;
		return true;
	}

	// 스킬 강화 카드
	return TryUpgradeSkill(ASC, OptionId);
}

bool TFDUpgradeApplication::TryUpgradeSkill(UAbilitySystemComponent& ASC, FName OptionId)
{
	const AActor* Owner = ASC.GetOwnerActor();
	if (!IsValid(Owner) || !Owner->HasAuthority())
	{
		return false;
	}

	// 카드 생성 이후에 스킬이 제거되거나 최대 레벨에 도달했을 수 있다.
	FScopedAbilityListLock AbilityListLock(ASC);
	int32 CurrentLevel = 0;
	const UTFDGameplayAbility* Skill = TFDUpgradeOptions::FindSkill(ASC, OptionId, CurrentLevel);
	if (!IsValid(Skill) || CurrentLevel >= UTFDGameplayAbility::MaxAbilityLevel)
	{
		return false;
	}

	// FindSkill이 반환한 공용 스킬 정의에 대응하는 첫 번째 유효한 Spec만 수정한다.
	FGameplayAbilitySpec* Spec = ASC.GetActivatableAbilities().FindByPredicate(
		[Skill](const FGameplayAbilitySpec& Candidate)
		{
			return Candidate.Ability == Skill && !Candidate.PendingRemove && !Candidate.RemoveAfterActivation;
		});
	if (!Spec)
	{
		return false;
	}

	++Spec->Level;
	ASC.MarkAbilitySpecDirty(*Spec);

#if WITH_EDITOR
	UE_LOG(LogTFDClone, Display, TEXT("[Progression] %s 스킬 강화 | %s | Lv.%d -> Lv.%d"),
		*GetNameSafe(Owner), *OptionId.ToString(), CurrentLevel, CurrentLevel + 1);
#endif

	return true;
}
