// 플레이어의 판 내 성장 흐름을 관리하는 컴포넌트

/*
규칙
- PlayerState가 이 컴포넌트를 소유한다.
- 경험치 지급은 서버에서 처리한다.
- 경험치 및 레벨 계산은 기존 ProgressionSet이 담당한다.
- 성장 관련 처리는 이벤트 기반으로 실행한다.
*/

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TFDProgressionComponent.generated.h"


UCLASS(BlueprintType, ClassGroup = (TFD))
class TFDCLONE_API UTFDProgressionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTFDProgressionComponent();
	
	/*
	경험치 지급
	- 서버에서만 실행
	- 경험치 효과 적용 성공 여부 반환
	*/
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="TFD|Progression")
	bool GrantExp(float Amount);

protected:
	virtual void BeginPlay() override;
	
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
private:
	/*
	레벨업 이벤트 수신
	*/
	void HandleLevelUp(int32 NewLevel);
	
	/*
	레벨업 이벤트 등록 및 해제 관리
	*/
	FDelegateHandle LevelUpHandle;

};
