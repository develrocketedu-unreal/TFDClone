// 플레이어에게 제시한 레벨업 카드와 남은 선택 횟수

#pragma once

#include "CoreMinimal.h"
#include "TFDUpgradeData.generated.h"

/** 선택 상태만 보관한다. 스킬 정보는 GameplayAbility, 공통 보상 정보는 DT_CommonReward에서 조회한다. */
USTRUCT(BlueprintType)
struct TFDCLONE_API FTFDUpgradeOffer
{
	GENERATED_BODY()

	/** 선택지 묶음을 구분하는 번호. 0은 제시된 선택지가 없는 상태다. */
	UPROPERTY(BlueprintReadOnly, Category = "TFD|Upgrade")
	int32 OfferId = 0;

	/** 현재 선택을 포함해 남은 강화 선택 횟수 */
	UPROPERTY(BlueprintReadOnly, Category = "TFD|Upgrade")
	int32 PendingUpgradeCount = 0;

	/** 표시 순서대로 저장한 스킬 입력 태그 이름 또는 공통 보상 행 이름. 같은 보상이 중복될 수 있다. */
	UPROPERTY(BlueprintReadOnly, Category = "TFD|Upgrade")
	TArray<FName> OptionIds;
};
