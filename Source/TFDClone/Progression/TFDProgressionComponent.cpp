// Fill out your copyright notice in the Description page of Project Settings.


#include "TFDProgressionComponent.h"

#include "Player/TFDPlayerState.h"
#include "AbilitySystem/TFDAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/TFDProgressionSet.h"
#include "AbilitySystem/Effects/TFDDamageEffect.h"
#include "AbilitySystem/Effects/TFDExpEffect.h"
#include "AbilitySystem/TFDGameplayTags.h"
#include "TFDClone.h"

// Sets default values for this component's properties
UTFDProgressionComponent::UTFDProgressionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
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
	UE_LOG(LogTFDClone,Display, TEXT("[Progression] %s 레벨업! 현재 레벨: %d"), *GetNameSafe(GetOwner()), NewLevel);
}


