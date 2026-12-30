#include "Progression/ExperienceOrb/TFDExperienceOrbAttraction.h"

#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "Player/TFDPlayerState.h"
#include "TFDCloneCharacter.h"

namespace
{
	ATFDPlayerState* FindLivingOwner(const ATFDCloneCharacter* Character)
	{
		if (!IsValid(Character) || !Character->HasAuthority() || Character->GetNetMode() == NM_Client
			|| !Character->IsPlayerControlled() || Character->IsPlayerDead())
		{
			return nullptr;
		}

		ATFDPlayerState* PS = Character->GetPlayerState<ATFDPlayerState>();
		if (!IsValid(PS))
		{
			return nullptr;
		}

		const UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent();
		const UTFDCombatSet* Combat = PS->GetCombatSet();
		return IsValid(ASC) && ASC->GetAvatarActor() == Character && IsValid(Combat) && Combat->GetHealth() > 0.f
			? PS : nullptr;
	}
}

bool FTFDExperienceOrbAttraction::TryStart(AActor* Candidate)
{
	if (Target)
	{
		return false;
	}

	ATFDCloneCharacter* Character = Cast<ATFDCloneCharacter>(Candidate);
	ATFDPlayerState* PS = FindLivingOwner(Character);
	if (!PS)
	{
		return false;
	}

	Target = Character;
	InitialPlayerState = PS;
	return true;
}

void FTFDExperienceOrbAttraction::BeginMovement(const AActor& Orb)
{
	// 짧은 흡수 연출이 서버 시각 보정으로 한 프레임에 끝나는 것을 방지한다.
	LocalStartTime = Orb.GetWorld()->GetTimeSeconds();
}

ATFDPlayerState* FTFDExperienceOrbAttraction::GetEligibleRecipient() const
{
	ATFDPlayerState* PS = InitialPlayerState.Get();
	return PS && FindLivingOwner(Target.Get()) == PS ? PS : nullptr;
}

ETFDOrbAttractionResult FTFDExperienceOrbAttraction::Advance(
	AActor& Orb, const FVector& DropLocation, float Duration) const
{
	// 다른 플레이어의 사망 태그와 소유 정보는 모든 클라이언트에 복제되지 않는다.
	if (!IsValid(Target.Get()) || (Orb.HasAuthority() && !GetEligibleRecipient()))
	{
		return ETFDOrbAttractionResult::LostTarget;
	}

	const double Elapsed = Orb.GetWorld()->GetTimeSeconds() - LocalStartTime;
	const double Alpha = FMath::Clamp(Elapsed / FMath::Max(Duration, 0.01f), 0.0, 1.0);

	// 도착 시각을 고정하고 매번 목적지를 갱신해 이동 중인 플레이어도 따라간다.
	const FVector Position = FMath::Lerp(DropLocation, Target->GetActorLocation(), Alpha * Alpha);
	Orb.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
	return Alpha >= 1.0 ? ETFDOrbAttractionResult::Arrived : ETFDOrbAttractionResult::Moving;
}
