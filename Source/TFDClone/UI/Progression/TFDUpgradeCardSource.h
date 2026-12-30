#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "TFDUpgradeCardSource.generated.h"

class UTexture2D;

// 개별 스킬 BP에서만 선택적으로 구현한다. 미구현 스킬도 레벨 정보로 카드를 표시한다.
UINTERFACE(BlueprintType)
class UTFDUpgradeCardSource : public UInterface
{
	GENERATED_BODY()
};

class TFDCLONE_API ITFDUpgradeCardSource
{
	GENERATED_BODY()

public:
	// 스킬 정의(CDO)에서 읽는 표시 정보. 플레이어나 월드 상태에 의존하지 않는다.
	UFUNCTION(BlueprintImplementableEvent, Category="TFD|Upgrade")
	void GetUpgradeCardInfo(int32 NextLevel, FText& Name, FText& Description,
		TSoftObjectPtr<UTexture2D>& Icon) const;
};
