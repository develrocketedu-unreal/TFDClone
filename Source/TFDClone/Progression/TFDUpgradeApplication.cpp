#include "Progression/TFDUpgradeApplication.h"

#include "AbilitySystem/Abilities/TFDGameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"
#include "GameplayAbilitySpec.h"
#include "Progression/TFDUpgradeOptions.h"
#include "TFDClone.h"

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
