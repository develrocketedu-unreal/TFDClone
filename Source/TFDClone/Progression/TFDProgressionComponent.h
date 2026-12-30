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
#include "TFDUpgradeData.h"
#include "TFDUpgradeOptions.h"
#include "TFDProgressionComponent.generated.h"

class UDataTable;

/*
강화 선택 상태 변경 이벤트
- 강화 선택 시작
- 남은 강화 선택 횟수 변경
- 강화 선택 완료
*/
DECLARE_MULTICAST_DELEGATE_OneParam(FTFDUpgradeOfferChangedDelegate, const FTFDUpgradeOffer&);
DECLARE_MULTICAST_DELEGATE_OneParam(FTFDUpgradeRejectedDelegate, int32);

UCLASS(BlueprintType, ClassGroup = (TFD))
class TFDCLONE_API UTFDProgressionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTFDProgressionComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	const UDataTable* GetCommonRewardTable() const { return CommonRewardTable.Get(); }

	UFUNCTION(BlueprintPure, Category="TFD|Progression")
	int32 GetRunCoins() const { return RunCoins; }
	
	/*
	경험치 지급
	- 서버에서만 실행
	- 경험치 효과 적용 성공 여부 반환
	*/
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="TFD|Progression")
	bool GrantExp(float Amount);
	
	// 현재 강화 선택 정보 반환
	const FTFDUpgradeOffer& GetCurrentUpgradeOffer() const {return CurrentUpgradeOffer;}

	// 남은 강화 선택 횟수 반환
	UFUNCTION(BlueprintPure, Category="TFD|Progression")
	int32 GetPendingUpgradeCount() const {return CurrentUpgradeOffer.PendingUpgradeCount;}
	
	// 현재 강화 선택 진행 여부
	UFUNCTION(BlueprintPure, Category="TFD|Progression")
	bool IsSelectingUpgrade() const
	{
		return CurrentUpgradeOffer.OfferId > 0
			&& CurrentUpgradeOffer.PendingUpgradeCount > 0
			&& CurrentUpgradeOffer.OptionIds.Num() == TFDUpgradeOptions::CardCount;
	}
	/*
	강화 선택 완료 요청
	- 서버에서만 처리
	- 현재 선택지 번호 및 선택 인덱스 검증
	- 정상 처리 여부 반환
	*/
	bool TryCompleteUpgradeSelection(
		int32 InOfferId,
		int32 InOptionIndex
	);
	
	// 강화 선택 상태 변경 알림
	FTFDUpgradeOfferChangedDelegate OnUpgradeOfferChanged;
	FTFDUpgradeRejectedDelegate OnUpgradeRejected;

	// 같은 보상도 카드 인덱스로 구분한다. 보상 ID와 수량은 서버가 정한다.
	UFUNCTION(Server, Reliable)
	void ServerSelectUpgrade(int32 OfferId, int32 OptionIndex);

protected:
	virtual void BeginPlay() override;
	
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
private:
	// 공통 보상 데이터 테이블
	UPROPERTY(EditDefaultsOnly, Category="TFD|Progression")
	TObjectPtr<UDataTable> CommonRewardTable;
	
	/*
	레벨업 이벤트 수신
	*/
	void HandleLevelUp(int32 NewLevel);
	
	/*
	레벨업 이벤트 등록 및 해제 관리
	*/
	FDelegateHandle LevelUpHandle;

	// 현재 플레이어의 강화 선택 정보
	UPROPERTY(Transient, ReplicatedUsing=OnRep_CurrentUpgradeOffer)
	FTFDUpgradeOffer CurrentUpgradeOffer;

	UPROPERTY(Transient, Replicated)
	int32 RunCoins = 0;

	UFUNCTION()
	void OnRep_CurrentUpgradeOffer();

	void NotifyUpgradeOfferChanged();
	void SetSelectingTagActive(bool bActive);
	bool bHasSelectingTag = false;

	UFUNCTION(Client, Reliable)
	void ClientRejectUpgrade(int32 OfferId);

	// GAS 콜백 안에서 같은 선택을 다시 처리하는 것을 방지한다.
	bool bApplyingUpgrade = false;
	
	// 마지막으로 발급한 강화 선택지 번호
	int32 LastIssuedOfferId = 0;
	
	/*
	다음 강화 선택 시작 시도
	- 남은 선택 횟수 확인
	- 기존 선택 진행 여부 확인
	- 강화 후보 준비
	- 선택지 고유 번호 발급
	*/
	bool TryStartNextUpgradeOffer();
	
};
