// 레벨업 화면에 표시할 카드 세 장의 ID를 결정한다.

#pragma once

#include "CoreMinimal.h"

class UAbilitySystemComponent;
class UDataTable;
class UTFDGameplayAbility;
struct FTFDCommonRewardRow;

namespace TFDUpgradeOptions
{
	inline constexpr int32 CardCount = 3;

	// DT_CommonReward의 행 이름. 스킬 카드는 보유 스킬의 입력 태그 이름을 사용한다.
	extern const FName HealthRecoveryId;
	extern const FName CoinId;

	/** 공통 보상만 테이블에서 찾는다. 스킬 ID 또는 잘못된 테이블에는 nullptr을 반환한다. */
	const FTFDCommonRewardRow* FindCommonRewardRow(const UDataTable* Table, FName OptionId);

	/** 카드의 스킬 정의와 해당 플레이어의 현재 레벨을 조회한다. 조회 실패 시 레벨은 0이다. */
	const UTFDGameplayAbility* FindSkill(const UAbilitySystemComponent& ASC, FName OptionId, int32& OutLevel);

	/**
	 * 서버에서 새 선택지를 만들 때만 호출한다. 기존 배열을 카드 세 장으로 덮어쓴다.
	 * 만렙이거나 등록되지 않은 스킬의 자리는 일반 보상으로 채운다.
	 * 보상 ID가 중복될 수 있으므로 선택 요청은 OfferId와 카드 인덱스로 구분한다.
	 */
	void Generate(const UAbilitySystemComponent& ASC, TArray<FName>& OutOptionIds);
}
