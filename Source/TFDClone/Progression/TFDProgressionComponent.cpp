// Fill out your copyright notice in the Description page of Project Settings.


#include "TFDProgressionComponent.h"

#include "Engine/DataTable.h"
#include "Net/UnrealNetwork.h"
#include "Progression/TFDUpgradeApplication.h"
#include "Player/TFDPlayerState.h"
#include "AbilitySystem/TFDAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/TFDProgressionSet.h"
#include "AbilitySystem/Effects/TFDExpEffect.h"
#include "AbilitySystem/TFDGameplayTags.h"
#include "TFDClone.h"

UTFDProgressionComponent::UTFDProgressionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UTFDProgressionComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UTFDProgressionComponent, RunCoins, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTFDProgressionComponent, CurrentUpgradeOffer, COND_OwnerOnly);
}

void UTFDProgressionComponent::OnRep_CurrentUpgradeOffer()
{
	NotifyUpgradeOfferChanged();
}

void UTFDProgressionComponent::NotifyUpgradeOfferChanged()
{
	// 서버와 소유 클라이언트에서만 기존 GAS 스킬 차단 조건을 활성화한다.
	SetSelectingTagActive(IsSelectingUpgrade());
	OnUpgradeOfferChanged.Broadcast(CurrentUpgradeOffer);
}

void UTFDProgressionComponent::SetSelectingTagActive(bool bActive)
{
	if (bHasSelectingTag == bActive)
	{
		return;
	}
	const ATFDPlayerState* PS = Cast<ATFDPlayerState>(GetOwner());
	UTFDAbilitySystemComponent* ASC = IsValid(PS) ? PS->GetTFDAbilitySystemComponent() : nullptr;
	if (!IsValid(ASC))
	{
		return;
	}
	bHasSelectingTag = bActive;
	if (bActive)
	{
		ASC->AddLooseGameplayTag(TFDGameplayTags::State_SelectingUpgrade);
	}
	else
	{
		ASC->RemoveLooseGameplayTag(TFDGameplayTags::State_SelectingUpgrade);
	}
}

void UTFDProgressionComponent::ServerSelectUpgrade_Implementation(int32 OfferId, int32 OptionIndex)
{
	if (!TryCompleteUpgradeSelection(OfferId, OptionIndex))
	{
		// 실패하면 복제할 변경이 없으므로 요청한 플레이어의 버튼 잠금을 직접 해제한다.
		ClientRejectUpgrade(OfferId);
	}
}

void UTFDProgressionComponent::ClientRejectUpgrade_Implementation(int32 OfferId)
{
	OnUpgradeRejected.Broadcast(OfferId);
}

bool UTFDProgressionComponent::GrantExp(float Amount)
{
	// 경험치 입력값 검사
	if (!FMath::IsFinite(Amount) || Amount <= 0.f)
	{
		return false;
	}
	
	// PlayerState 및 서버 권한 확인
	ATFDPlayerState* PS = Cast<ATFDPlayerState>(GetOwner());
	if (!IsValid(PS) || !PS->HasAuthority())
	{
		return false;
	}
	
	// 레벨업 이벤트 등록 여부 확인
	if (!LevelUpHandle.IsValid())
	{
		return false;
	}
	
	// ASC 및 Avatar 확인
	UTFDAbilitySystemComponent* ASC = PS->GetTFDAbilitySystemComponent();
	if (!IsValid(ASC) || !IsValid(ASC->GetAvatarActor()))
	{
		return false;
	}
	
	// 경험치 GameplayEffect Spec 생성
	FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec( UTFDExpEffect::StaticClass(), 1.f, ASC->MakeEffectContext());
	if (!Spec.IsValid())
	{
		return false;
	}
	
	// 지급할 경험치 전달
	Spec.Data->SetSetByCallerMagnitude(TFDGameplayTags::SetByCaller_Exp,Amount);

	// 경험치 적용
	const FActiveGameplayEffectHandle Result = ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	
	return Result.WasSuccessfullyApplied();
}


// Called when the game starts
void UTFDProgressionComponent::BeginPlay()
{
	Super::BeginPlay();
	
	// 소유자인 PlayerState 가져오기
	ATFDPlayerState* PS = Cast<ATFDPlayerState>(GetOwner());
	// 유효성 및 서버 권한 검사
	if (!IsValid(PS) || !PS->HasAuthority())
	{
		return;
	}
	
	// 기존 성장 AttributeSet 가져오기
	const UTFDProgressionSet* ProgressionSet = PS->GetProgressionSet();
	// 유효성 및 중복 등록 검사
	if (!IsValid(ProgressionSet) || LevelUpHandle.IsValid())
	{
		return;
	}
	
	// 레벨업 이벤트 등록
	LevelUpHandle = ProgressionSet->OnLevelUp.AddUObject(this, &UTFDProgressionComponent::HandleLevelUp);
}

void UTFDProgressionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetSelectingTagActive(false);

	if (LevelUpHandle.IsValid())
	{
		ATFDPlayerState* PS = Cast<ATFDPlayerState>(GetOwner());
		
		if (IsValid(PS))
		{
			const UTFDProgressionSet* ProgressionSet = PS->GetProgressionSet();

			if (IsValid(ProgressionSet))
			{
				ProgressionSet->OnLevelUp.Remove(LevelUpHandle);
			}
		}
		
		LevelUpHandle.Reset();
	}
	
	Super::EndPlay(EndPlayReason);
}

void UTFDProgressionComponent::HandleLevelUp(int32 NewLevel)
{
	// 서버 권한 확인
	const ATFDPlayerState* PS =
		Cast<ATFDPlayerState>(GetOwner());

	if (!IsValid(PS) || !PS->HasAuthority())
	{
		return;
	}

	// 강화 선택 횟수 증가
	++CurrentUpgradeOffer.PendingUpgradeCount;

	// 다음 강화 선택 시작 시도
	TryStartNextUpgradeOffer();

	// 강화 선택 상태 변경 알림
	NotifyUpgradeOfferChanged();

	UE_LOG(LogTFDClone, Display,
		TEXT("[Progression] %s 레벨업! Level: %d | Pending: %d | OfferId: %d"),
		*GetNameSafe(PS),
		NewLevel,
		CurrentUpgradeOffer.PendingUpgradeCount,
		CurrentUpgradeOffer.OfferId);
}

bool UTFDProgressionComponent::TryStartNextUpgradeOffer()
{
	// 남은 강화 선택 횟수 확인
	if (GetPendingUpgradeCount() <= 0)
	{
		return false;
	}

	// 이미 강화 선택이 진행 중이면 기존 선택지 유지
	if (IsSelectingUpgrade())
	{
		return false;
	}

	// 선택지 번호 오버플로 방지
	if (LastIssuedOfferId == MAX_int32)
	{
		return false;
	}

	// 서버에서 플레이어의 스킬 상태 확인
	const ATFDPlayerState* PS = Cast<ATFDPlayerState>(GetOwner());
	if (!IsValid(PS) || !PS->HasAuthority())
	{
		return false;
	}

	const UTFDAbilitySystemComponent* ASC = PS->GetTFDAbilitySystemComponent();
	if (!IsValid(ASC))
	{
		return false;
	}

	// 새 선택지에 표시할 카드 3장 생성
	TFDUpgradeOptions::Generate(*ASC, CurrentUpgradeOffer.OptionIds);

	if (CurrentUpgradeOffer.OptionIds.Num() != TFDUpgradeOptions::CardCount)
	{
		return false;
	}

	// 새로운 선택지 고유 번호 발급
	CurrentUpgradeOffer.OfferId = ++LastIssuedOfferId;

#if WITH_EDITOR
	for (int32 Index = 0; Index < CurrentUpgradeOffer.OptionIds.Num(); ++Index)
	{
		UE_LOG(LogTFDClone, Display,
			TEXT("[Progression] OfferId=%d Card[%d]=%s"),
			CurrentUpgradeOffer.OfferId, Index,
			*CurrentUpgradeOffer.OptionIds[Index].ToString());
	}
#endif

	UE_LOG(LogTFDClone, Display,
		TEXT("[Progression] 강화 선택 시작 | OfferId: %d | Options: %d"),
		CurrentUpgradeOffer.OfferId,
		CurrentUpgradeOffer.OptionIds.Num());

	return true;
}

bool UTFDProgressionComponent::TryCompleteUpgradeSelection(
	int32 InOfferId,
	int32 InOptionIndex)
{
	// 서버 권한 확인
	const ATFDPlayerState* PS =
		Cast<ATFDPlayerState>(GetOwner());

	if (!IsValid(PS) || !PS->HasAuthority())
	{
		return false;
	}

	// 현재 강화 선택 진행 여부 확인
	if (bApplyingUpgrade || !IsSelectingUpgrade())
	{
		return false;
	}

	// 선택지 고유 번호 확인
	if (CurrentUpgradeOffer.OfferId != InOfferId)
	{
		return false;
	}

	// 선택한 배열 인덱스 확인
	if (!CurrentUpgradeOffer.OptionIds.IsValidIndex(InOptionIndex))
	{
		return false;
	}

	// 선택한 강화 ID 가져오기
	const FName SelectedUpgradeId =
		CurrentUpgradeOffer.OptionIds[InOptionIndex];

	if (SelectedUpgradeId.IsNone())
	{
		return false;
	}

	// 플레이어의 AbilitySystemComponent 가져오기
	UTFDAbilitySystemComponent* ASC =
		PS->GetTFDAbilitySystemComponent();

	// 선택한 강화 또는 공통 보상 적용
	TGuardValue<bool> ApplyingGuard(bApplyingUpgrade, true);
	if (!IsValid(ASC) ||
		!TFDUpgradeApplication::TryApplyUpgrade(
			*ASC,
			SelectedUpgradeId,
			CommonRewardTable.Get(),
			RunCoins))
	{
		return false;
	}

	UE_LOG(LogTFDClone, Display,
		TEXT("[Progression] 강화 선택 완료 | OfferId: %d | Upgrade: %s"),
		InOfferId,
		*SelectedUpgradeId.ToString());

	// 남은 강화 선택 횟수 차감
	--CurrentUpgradeOffer.PendingUpgradeCount;

	// 현재 선택지 초기화
	CurrentUpgradeOffer.OfferId = 0;
	CurrentUpgradeOffer.OptionIds.Reset();

	// 남은 선택 기회가 있다면 다음 선택 시작
	TryStartNextUpgradeOffer();

	// 최종 변경 상태 전달
	NotifyUpgradeOfferChanged();

	return true;
}
