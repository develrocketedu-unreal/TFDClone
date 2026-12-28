// Fill out your copyright notice in the Description page of Project Settings.

#include "TFDExperienceWidget.h"

#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"

#include "Player/TFDPlayerState.h"
#include "AbilitySystem/TFDAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/TFDProgressionSet.h"

void UTFDExperienceWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// PlayerState 및 ASC 연결
	BindToPlayerState();
}

void UTFDExperienceWidget::BindToPlayerState()
{
	// 위젯을 소유한 플레이어의 PlayerState 가져오기
	ATFDPlayerState* PS = GetOwningPlayerState<ATFDPlayerState>();

	// PlayerState가 유효하면 ASC 가져오기
	UTFDAbilitySystemComponent* ASC = IsValid(PS) ? PS->GetTFDAbilitySystemComponent() : nullptr;

	// ASC가 준비되지 않았다면 기존 연결 정리
	if (!IsValid(ASC))
	{
		UnbindAttributes();
		RefreshDisplay();
		return;
	}

	// 동일한 ASC에 이미 이벤트가 등록되어 있다면 UI만 갱신
	if (BoundASC.Get() == ASC &&
		LevelChangedHandle.IsValid() &&
		ExpChangedHandle.IsValid() &&
		ExpToNextLevelChangedHandle.IsValid())
	{
		RefreshDisplay();
		return;
	}

	// 기존 ASC에 등록된 이벤트 정리
	UnbindAttributes();

	// 새로운 ASC 저장
	BoundASC = ASC;

	// 레벨 변경 이벤트 등록
	LevelChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(
		UTFDProgressionSet::GetLevelAttribute())
		.AddUObject(this, &UTFDExperienceWidget::HandleProgressionChanged);

	// 현재 경험치 변경 이벤트 등록
	ExpChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(
		UTFDProgressionSet::GetExpAttribute())
		.AddUObject(this, &UTFDExperienceWidget::HandleProgressionChanged);

	// 다음 레벨 필요 경험치 변경 이벤트 등록
	ExpToNextLevelChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(
		UTFDProgressionSet::GetExpToNextLevelAttribute())
		.AddUObject(this, &UTFDExperienceWidget::HandleProgressionChanged);

	// 초기 UI 갱신
	RefreshDisplay();
}

void UTFDExperienceWidget::HandleProgressionChanged(const FOnAttributeChangeData& /*Data*/)
{
	// 성장 Attribute 변경 시 UI 갱신
	RefreshDisplay();
}

void UTFDExperienceWidget::RefreshDisplay()
{
	// UI 구성요소 유효성 검사
	if (!IsValid(LevelText) || !IsValid(ExpText) || !IsValid(ExpBar))
	{
		return;
	}

	// 저장된 ASC 가져오기
	const UTFDAbilitySystemComponent* ASC = BoundASC.Get();

	// ASC에 등록된 성장 AttributeSet 조회
	const UTFDProgressionSet* ProgressionSet = ASC ? ASC->GetSet<UTFDProgressionSet>() : nullptr;

	// 성장 데이터가 준비되지 않은 경우 UI 초기화
	if (!IsValid(ProgressionSet))
	{
		LevelText->SetText(FText::GetEmpty());
		ExpText->SetText(FText::GetEmpty());
		ExpBar->SetPercent(0.f);
		return;
	}

	// 현재 성장 데이터 조회
	const int32 CurrentLevel = FMath::RoundToInt(ProgressionSet->GetLevel());
	const float CurrentExp = ProgressionSet->GetExp();
	const float RequiredExp = ProgressionSet->GetExpToNextLevel();

	// 경험치 진행률 계산
	const float ExpPercent = RequiredExp > 0.f
		? FMath::Clamp(CurrentExp / RequiredExp, 0.f, 1.f)
		: 0.f;

	// 레벨 표시 형식
	static const FTextFormat LevelFormat =
		NSLOCTEXT("TFDExperienceWidget", "LevelFormat", "Lv. {0}");

	// 레벨 텍스트 갱신
	LevelText->SetText(FText::Format(LevelFormat, CurrentLevel));

	// 경험치 표시 형식
	static const FTextFormat ExpFormat =
		NSLOCTEXT("TFDExperienceWidget", "ExpFormat", "{0} / {1}");

	// 경험치 텍스트 갱신
	ExpText->SetText(FText::Format(ExpFormat, CurrentExp, RequiredExp));

	// 경험치 바 갱신
	ExpBar->SetPercent(ExpPercent);
}

void UTFDExperienceWidget::UnbindAttributes()
{
	// 기존 ASC가 유효한 경우 이벤트 등록 해제
	if (UTFDAbilitySystemComponent* ASC = BoundASC.Get())
	{
		// 레벨 변경 이벤트 해제
		if (LevelChangedHandle.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(
				UTFDProgressionSet::GetLevelAttribute())
			.Remove(LevelChangedHandle);
		}

		// 경험치 변경 이벤트 해제
		if (ExpChangedHandle.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(
				UTFDProgressionSet::GetExpAttribute())
			.Remove(ExpChangedHandle);
		}

		// 필요 경험치 변경 이벤트 해제
		if (ExpToNextLevelChangedHandle.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(
				UTFDProgressionSet::GetExpToNextLevelAttribute())
			.Remove(ExpToNextLevelChangedHandle);
		}
	}

	// 델리게이트 핸들 초기화
	LevelChangedHandle.Reset();
	ExpChangedHandle.Reset();
	ExpToNextLevelChangedHandle.Reset();

	// ASC 참조 초기화
	BoundASC.Reset();
}

void UTFDExperienceWidget::NativeDestruct()
{
	// 위젯 제거 시 성장 Attribute 이벤트 등록 해제
	UnbindAttributes();

	Super::NativeDestruct();
}
