// 레벨업 공통 보상으로 사용하는 즉시 체력 회복 효과

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "TFDHealthRecoveryEffect.generated.h"

class UAbilitySystemComponent;

UCLASS()
class TFDCLONE_API UTFDHealthRecoveryEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UTFDHealthRecoveryEffect();
	static constexpr int32 RecoveryAmount = 30;

	/** 서버에서 살아 있는 대상에게 적용한다. 체력이 가득 차도 카드 선택은 성공한다. */
	[[nodiscard]] bool TryApplyToSelf(UAbilitySystemComponent& ASC) const;
};
