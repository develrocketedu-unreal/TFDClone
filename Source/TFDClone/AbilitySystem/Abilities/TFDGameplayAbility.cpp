#include "AbilitySystem/Abilities/TFDGameplayAbility.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/TFDGameplayTags.h"
#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "AbilitySystem/Effects/TFDCooldownEffect.h"
#include "AbilitySystem/Effects/TFDDamageEffect.h"
#include "Enemy/TFDEnemyBase.h"
#include "TFDClone.h"
#include "TFDCloneCharacter.h"

UTFDGameplayAbility::UTFDGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	
	ActivationBlockedTags.AddTag(TFDGameplayTags::State_Dead);
	ActivationBlockedTags.AddTag(TFDGameplayTags::State_Stunned);
	ActivationBlockedTags.AddTag(TFDGameplayTags::State_SelectingUpgrade);
	
	CooldownGameplayEffectClass = UTFDCooldownEffect::StaticClass();
}

const FGameplayTagContainer* UTFDGameplayAbility::GetCooldownTags() const
{
	TempCooldownTags.Reset();

	if (const FGameplayTagContainer* ParentTags = Super::GetCooldownTags())
	{
		TempCooldownTags.AppendTags(*ParentTags);
	}
	TempCooldownTags.AppendTags(CooldownTags);

	return &TempCooldownTags;
}

void UTFDGameplayAbility::ApplyCooldown(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	const float Duration = CooldownDuration.GetValueAtLevel(GetAbilityLevel());
	UGameplayEffect* CooldownGE = GetCooldownGameplayEffect();

	if (!CooldownGE || Duration <= 0.f || CooldownTags.IsEmpty())
	{
		return;
	}

	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(
		Handle, ActorInfo, ActivationInfo, CooldownGE->GetClass(), GetAbilityLevel());

	if (SpecHandle.IsValid())
	{
		SpecHandle.Data->DynamicGrantedTags.AppendTags(CooldownTags);
		SpecHandle.Data->SetSetByCallerMagnitude(TFDGameplayTags::SetByCaller_Cooldown, Duration);
		ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
	}
}

void UTFDGameplayAbility::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(ActorInfo, Spec);
	
	if (ActivationPolicy == ETFDAbilityActivationPolicy::OnGranted && ActorInfo && ActorInfo->IsNetAuthority())
	{
		if (UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get())
		{
			ASC->TryActivateAbility(Spec.Handle);
		}
	}
}

ATFDCloneCharacter* UTFDGameplayAbility::GetTFDCharacter() const
{
	return Cast<ATFDCloneCharacter>(GetAvatarActorFromActorInfo());
}

float UTFDGameplayAbility::GetAttackPower() const
{
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	return ASC ? ASC->GetNumericAttribute(UTFDCombatSet::GetAttackPowerAttribute()) : 0.f;
}

/*
충돌 정보를 포함하여 데미지 적용
*/
bool UTFDGameplayAbility::ApplyHitDamage(const FHitResult& Hit, float Multiplier)
{
    return ApplyDamageInternal(Hit.GetActor(), Multiplier, &Hit);
}

/*
공통 데미지 처리
*/
bool UTFDGameplayAbility::ApplyDamageInternal(AActor* Target, float Multiplier, const FHitResult* Hit)
{
    /*
    공격자와 피격 대상 가져오기
    */
    ATFDCloneCharacter* Source = GetTFDCharacter();

    ATFDEnemyBase* Enemy = Cast<ATFDEnemyBase>(Target);

    UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();

    /*
    서버 권한 및 유효성 검사
    */
    if (!IsValid(Source) ||
        !Source->HasAuthority() ||
        !IsValid(SourceASC) ||
        !IsValid(Enemy) ||
        !FMath::IsFinite(Multiplier) ||
        Multiplier <= 0.f)
    {
        return false;
    }

    /*
    피격 대상의 ASC 가져오기
    */
    UAbilitySystemComponent* TargetASC = Enemy->GetAbilitySystemComponent();

    /*
    사망 및 무적 상태 검사
    */
    if (!IsValid(TargetASC) ||
        TargetASC->HasMatchingGameplayTag(TFDGameplayTags::State_Dead) ||
        TargetASC->HasMatchingGameplayTag(TFDGameplayTags::State_Invincible))
    {
        return false;
    }

    /*
    공격력과 배율을 이용한 데미지 계산
    */
    const float RawDamage = GetAttackPower() * Multiplier;

    if (!FMath::IsFinite(RawDamage) || RawDamage <= 0.f)
    {
        return false;
    }

    /*
    데미지 GameplayEffect 생성
    */
    FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(UTFDDamageEffect::StaticClass(),GetAbilityLevel());

    if (!Spec.IsValid())
    {
        return false;
    }

    /*
    충돌 정보가 존재하면 저장
    */
    if (Hit)
    {
        FGameplayEffectContextHandle Context = Spec.Data->GetContext();
        Context.AddHitResult(*Hit, true);
    }

    /*
    GameplayTag를 이용하여 데미지 전달
    */
    Spec.Data->SetSetByCallerMagnitude(TFDGameplayTags::SetByCaller_Damage,RawDamage);

    /*
    디버그용 기존 체력 및 실드 저장
    */
    const float OldHP =TargetASC->GetNumericAttribute(UTFDCombatSet::GetHealthAttribute());

    const float OldShield =TargetASC->GetNumericAttribute(UTFDCombatSet::GetShieldAttribute());

    /*
    피격 대상에게 데미지 적용
    */
    const FActiveGameplayEffectHandle Result =SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);

    if (!Result.WasSuccessfullyApplied())
    {
        return false;
    }

    /*
    디버그 로그 출력
    */
    if (IsValid(TargetASC))
    {
        UE_LOG(LogTFDClone, Log, TEXT("[Damage][Server] %s -> %s | Raw %.1f | Shield %.1f -> %.1f | HP %.1f -> %.1f"),
            *GetNameSafe(GetClass()),
            *GetNameSafe(Enemy),
            RawDamage,
            OldShield,
            TargetASC->GetNumericAttribute(UTFDCombatSet::GetShieldAttribute()),
            OldHP,
            TargetASC->GetNumericAttribute(UTFDCombatSet::GetHealthAttribute()));
    }

    return true;
}