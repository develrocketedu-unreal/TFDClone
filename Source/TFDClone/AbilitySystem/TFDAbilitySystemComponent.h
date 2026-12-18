// 프로젝트 공통 AbilitySystemComponent

/*
규칙
- 플레이어는 PlayerState가, 적은 적 캐릭터가 이 컴포넌트를 소유
*/

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "TFDAbilitySystemComponent.generated.h"

UCLASS()
class TFDCLONE_API UTFDAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UTFDAbilitySystemComponent();
};
