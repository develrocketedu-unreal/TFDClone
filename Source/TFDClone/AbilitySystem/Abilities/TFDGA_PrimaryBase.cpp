#include "AbilitySystem/Abilities/TFDGA_PrimaryBase.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/TFDGameplayTags.h"
#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "TFDClone.h"
#include "TFDCloneCharacter.h"

UTFDGA_PrimaryBase::UTFDGA_PrimaryBase()
{
    /*
    기본공격 입력 태그 설정
    */
    InputTag = TFDGameplayTags::Input_Ability_Primary;

    /*
    기본공격으로 분류
    */
    AbilityType = ETFDAbilityType::Primary;

    /*
    입력 유지 방식
    */
    ActivationPolicy = ETFDAbilityActivationPolicy::WhileInputHeld;

    /*
    서버에서 기본공격 실행
    */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
    NetSecurityPolicy = EGameplayAbilityNetSecurityPolicy::ServerOnly;
}

/*
기본공격 발동
*/
void UTFDGA_PrimaryBase::ActivateAbility(
    const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo,
    const FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{
    
    //공격자 및 ASC 가져오기
    ATFDCloneCharacter* Shooter = GetTFDCharacter();

    UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();

    if (!IsValid(Shooter) ||!Shooter->HasAuthority() || !IsValid(ASC))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo,false, true);

        return;
    }
    
   //조준 방향 가져오기
    const FVector Direction =Shooter->GetPrimaryShotDirection();
    
    ///현재 공격 사거리 가져오기
    const float Range = ASC->GetNumericAttribute(UTFDCombatSet::GetAttackRangeAttribute());
    
    //공격 가능 여부 확인
    if (Direction.IsNearlyZero() ||
        !FMath::IsFinite(Range) ||
        Range <= 0.f ||
        !CommitAbility(Handle, ActorInfo, ActivationInfo))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo,false, true);

        return;
    }

    
    //기본공격 발동 로그 
    UE_LOG(LogTFDClone, Log,TEXT("[PrimaryGA] %s | %s"), *GetClass()->GetName(), *GetInputTag().ToString());

    //자식 클래스의 공격 실행
    FireShot(Shooter, Direction, Range);
    
    //한 발 발사 후 어빌리티 종료
    EndAbility(Handle, ActorInfo, ActivationInfo,false, false);
}