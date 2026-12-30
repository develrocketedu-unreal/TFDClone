#pragma once

#include "CoreMinimal.h"

class UAbilitySystemComponent;

namespace TFDUpgradeApplication
{
	/**
	 * 서버에서 검증한 카드 ID로 해당 플레이어의 일반 스킬 레벨을 1 올린다.
	 * 실제로 레벨이 오른 경우에만 true를 반환한다. 선택 횟수는 성장 컴포넌트가 관리한다.
	 */
	[[nodiscard]] bool TryUpgradeSkill(UAbilitySystemComponent& ASC, FName OptionId);
}
