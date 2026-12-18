// 판(런) 안 성장 AttributeSet (플레이어 전용)

/*
규칙
- 판이 끝나면 초기화
- 캐릭터 레벨 상한 없음. 스킬 상한(서브레벨 5)은 레벨업 선택 시스템에서 처리
*/

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "TFDProgressionSet.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FTFDLevelUpDelegate, int32 /*NewLevel*/);

UCLASS()
class TFDCLONE_API UTFDProgressionSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UTFDProgressionSet();

	ATTRIBUTE_ACCESSORS_BASIC(UTFDProgressionSet, Level);
	ATTRIBUTE_ACCESSORS_BASIC(UTFDProgressionSet, Exp);
	ATTRIBUTE_ACCESSORS_BASIC(UTFDProgressionSet, ExpToNextLevel);
	ATTRIBUTE_ACCESSORS_BASIC(UTFDProgressionSet, IncomingExp);

	mutable FTFDLevelUpDelegate OnLevelUp;

	static constexpr float ExpGrowthRate = 1.2f;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

protected:
	UPROPERTY(BlueprintReadOnly, Category="Progression", ReplicatedUsing=OnRep_Level)
	FGameplayAttributeData Level;

	UPROPERTY(BlueprintReadOnly, Category="Progression", ReplicatedUsing=OnRep_Exp)
	FGameplayAttributeData Exp;

	UPROPERTY(BlueprintReadOnly, Category="Progression", ReplicatedUsing=OnRep_ExpToNextLevel)
	FGameplayAttributeData ExpToNextLevel;

	UPROPERTY(BlueprintReadOnly, Category="Progression|Meta")
	FGameplayAttributeData IncomingExp;

	UFUNCTION() void OnRep_Level(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Exp(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_ExpToNextLevel(const FGameplayAttributeData& OldValue);
};
