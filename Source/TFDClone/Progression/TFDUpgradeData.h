// 한 판 동안 적용되는 강화의 정의와 플레이어에게 제시한 선택지

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Templates/SubclassOf.h"
#include "UObject/SoftObjectPtr.h"
#include "TFDUpgradeData.generated.h"

class UGameplayEffect;
class UTexture2D;

/** DT_Upgrade의 한 행. 행 이름(RowName)을 강화의 고유 ID로 사용한다. */
USTRUCT(BlueprintType)
struct TFDCLONE_API FTFDUpgradeRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 강화 카드에 표시할 이름 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TFD|Upgrade")
	FText UpgradeName;

	/** 강화 카드에 표시할 효과 설명 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TFD|Upgrade", meta = (MultiLine = "true"))
	FText Description;

	/** 카드가 표시될 때 필요한 아이콘만 불러올 수 있도록 소프트 참조로 보관한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TFD|Upgrade")
	TSoftObjectPtr<UTexture2D> Icon;

	/** 서버가 선택 확정 시 적용할 효과. 강화 수치와 중첩 한도는 이 효과에서 관리한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TFD|Upgrade")
	TSubclassOf<UGameplayEffect> UpgradeEffect;
};

/** 한 플레이어의 현재 선택지. 표시 정보는 각 ID로 DT_Upgrade에서 조회한다. */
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

	/** 화면에 표시할 순서대로 저장한 강화 행 이름 */
	UPROPERTY(BlueprintReadOnly, Category = "TFD|Upgrade")
	TArray<FName> OptionIds;
};
