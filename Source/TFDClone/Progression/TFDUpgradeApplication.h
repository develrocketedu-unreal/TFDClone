#pragma once

#include "CoreMinimal.h"

class UAbilitySystemComponent;
class UDataTable;

namespace TFDUpgradeApplication
{
	inline constexpr int32 CoinRewardAmount = 10;

	/**
	 * 선택한 카드의 종류에 따라 스킬 강화 또는 공통 보상을 적용한다.
	 * 적용 성공 여부를 반환한다.
	 */
	[[nodiscard]] bool TryApplyUpgrade(
		UAbilitySystemComponent& ASC,
		FName OptionId,
		const UDataTable* CommonRewardTable,
		int32& InOutRunCoins
	);

	/**
	 * 서버에서 검증한 카드 ID로 해당 플레이어의 일반 스킬 레벨을 1 올린다.
	 * 실제로 레벨이 오른 경우에만 true를 반환한다. 선택 횟수는 성장 컴포넌트가 관리한다.
	 */
	[[nodiscard]] bool TryUpgradeSkill(UAbilitySystemComponent& ASC, FName OptionId);
}
