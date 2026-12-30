// 플레이어의 현재 레벨 및 경험치를 표시하는 위젯

/*
규칙
- 경험치 및 레벨 계산은 기존 ProgressionSet이 담당한다.
- PlayerState의 ASC를 통해 Attribute 변경을 감지한다.
- UI 갱신은 이벤트 기반으로 처리한다.
- 위젯 제거 시 등록한 델리게이트를 해제한다.
*/

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TFDExperienceWidget.generated.h"

class UTextBlock;
class UProgressBar;
class UTFDAbilitySystemComponent;

struct FOnAttributeChangeData;

UCLASS(Abstract)
class TFDCLONE_API UTFDExperienceWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/*
	소유 플레이어의 PlayerState 및 ASC 연결
	- Attribute 변경 이벤트 등록
	- 초기 UI 갱신
	*/
	void BindToPlayerState();

protected:
	virtual void NativeConstruct() override;

	virtual void NativeDestruct() override;

private:
	// 현재 레벨 표시
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LevelText;

	// 현재 경험치 및 다음 레벨 필요 경험치 표시
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ExpText;

	// 경험치 진행률 표시
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> ExpBar;

	// 현재 Attribute 이벤트가 연결된 ASC
	TWeakObjectPtr<UTFDAbilitySystemComponent> BoundASC;

	// Attribute 변경 이벤트 등록 및 해제 관리
	FDelegateHandle LevelChangedHandle;
	FDelegateHandle ExpChangedHandle;
	FDelegateHandle ExpToNextLevelChangedHandle;

	/*
	성장 Attribute 변경 이벤트 수신
	*/
	void HandleProgressionChanged(const FOnAttributeChangeData& Data);

	/*
	현재 성장 데이터를 조회하여 UI 갱신
	*/
	void RefreshDisplay();

	/*
	기존 ASC에 등록된 Attribute 이벤트 해제
	*/
	void UnbindAttributes();
};
