// 캐릭터와 관계없이 사용할 수 있는 공통 보상 데이터

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Templates/SubclassOf.h"
#include "UObject/SoftObjectPtr.h"
#include "TFDCommonRewardData.generated.h"

class UGameplayEffect;
class UTexture2D;

/** DT_CommonReward의 한 행. 행 이름을 공통 보상 ID로 사용한다. */
USTRUCT(BlueprintType)
struct TFDCLONE_API FTFDCommonRewardRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 카드에 표시할 보상 이름 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TFD|CommonReward")
	FText RewardName;

	/** 보상을 선택했을 때 얻는 효과 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TFD|CommonReward", meta = (MultiLine = "true"))
	FText Description;

	/** 카드를 표시할 때 필요한 아이콘만 불러온다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TFD|CommonReward")
	TSoftObjectPtr<UTexture2D> Icon;

	/** GameplayEffect로 처리하는 보상에만 지정한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TFD|CommonReward")
	TSubclassOf<UGameplayEffect> RewardEffect;
};
