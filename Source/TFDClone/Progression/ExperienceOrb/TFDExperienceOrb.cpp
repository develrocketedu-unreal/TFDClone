#include "Progression/ExperienceOrb/TFDExperienceOrb.h"

#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "Player/TFDPlayerState.h"
#include "Progression/TFDProgressionComponent.h"
#include "TFDClone.h"
#include "TimerManager.h"

ATFDExperienceOrb::ATFDExperienceOrb()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(false);

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot")));

	PickupSphere = CreateDefaultSubobject<USphereComponent>(TEXT("PickupSphere"));
	PickupSphere->SetupAttachment(GetRootComponent());
	PickupSphere->InitSphereRadius(200.f);
	PickupSphere->SetCollisionObjectType(ECC_GameTraceChannel2); // ExperienceOrb
	PickupSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	PickupSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	PickupSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PickupSphere->SetGenerateOverlapEvents(true);
	PickupSphere->SetCanEverAffectNavigation(false);

	OrbMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OrbMesh"));
	OrbMesh->SetupAttachment(GetRootComponent());
	OrbMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OrbMesh->SetGenerateOverlapEvents(false);
	OrbMesh->SetCanEverAffectNavigation(false);
	OrbMesh->SetCastShadow(false);
}

void ATFDExperienceOrb::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATFDExperienceOrb, OrbData);
}

void ATFDExperienceOrb::BeginPlay()
{
	Super::BeginPlay();

	// 런타임에 생성한 구슬은 풀이 직접 활성화할 때까지 대기한다.
	if (IsNetStartupActor() && PlacedExpAmount > 0.f && ActivateOrb(GetActorLocation(), PlacedExpAmount))
	{
		return;
	}
	ApplyOrbState();
}

bool ATFDExperienceOrb::ActivateOrb(const FVector& DropLocation, float ExpAmount)
{
	if (!HasAuthority() || GetNetMode() == NM_Client || OrbData.State != ETFDExperienceOrbState::Inactive
		|| !FMath::IsFinite(ExpAmount) || ExpAmount <= 0.f || DropLocation.ContainsNaN())
	{
		return false;
	}

	// 새 위치와 보상 정보를 확정한 뒤에만 오버랩을 허용한다.
	if (!SetActorLocation(DropLocation, false, nullptr, ETeleportType::TeleportPhysics))
	{
		return false;
	}

	OrbData.ActivationId = OrbData.ActivationId == MAX_int32 ? 1 : OrbData.ActivationId + 1;
	OrbData.DropLocation = DropLocation;
	OrbData.ExpAmount = ExpAmount;
	OrbData.State = ETFDExperienceOrbState::Waiting;
	ApplyOrbState();
	ForceNetUpdate();
	return true;
}

bool ATFDExperienceOrb::DeactivateOrb(int32 ExpectedActivationId)
{
	if (!HasAuthority() || GetNetMode() == NM_Client || OrbData.State == ETFDExperienceOrbState::Inactive
		|| OrbData.ActivationId != ExpectedActivationId)
	{
		return false;
	}

	// 다음 활성화와 구분하기 위해 마지막 활성화 번호는 유지한다.
	OrbData.State = ETFDExperienceOrbState::Inactive;
	OrbData.ExpAmount = 0.f;
	OrbData.Attraction = {};
	FailedRecipients.Reset();
	ApplyOrbState();
	ForceNetUpdate();
	return true;
}

void ATFDExperienceOrb::OnRep_OrbData()
{
	if (OrbData.State == ETFDExperienceOrbState::Waiting
		|| OrbData.State == ETFDExperienceOrbState::Attracting)
	{
		SetActorLocation(OrbData.DropLocation, false, nullptr, ETeleportType::TeleportPhysics);
	}
	ApplyOrbState();
}

void ATFDExperienceOrb::ApplyOrbState()
{
	// 액터 자체를 숨기면 비활성화 상태가 전송되기 전에 네트워크 관련성을 잃을 수 있다.
	const bool bAttracting = OrbData.State == ETFDExperienceOrbState::Attracting;
	OrbMesh->SetVisibility(OrbData.State == ETFDExperienceOrbState::Waiting || bAttracting, true);
	if (bAttracting)
	{
		OrbData.Attraction.BeginMovement(*this);
		FTimerManagerTimerParameters Params;
		Params.bLoop = true;
		Params.bMaxOncePerFrame = true;
		const FTimerDelegate Delegate = FTimerDelegate::CreateUObject(
			this, &ATFDExperienceOrb::UpdateAttraction, OrbData.ActivationId);
		GetWorldTimerManager().SetTimer(AttractionTimer, Delegate, 1.f / 60.f, Params);
	}
	else if (AttractionTimer.IsValid())
	{
		GetWorldTimerManager().ClearTimer(AttractionTimer);
	}

	const bool bDetectPlayers = HasAuthority() && GetNetMode() != NM_Client
		&& OrbData.State == ETFDExperienceOrbState::Waiting;
	PickupSphere->SetCollisionEnabled(bDetectPlayers ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

void ATFDExperienceOrb::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);

	if (!HasAuthority() || GetNetMode() == NM_Client
		|| OrbData.State != ETFDExperienceOrbState::Waiting
		|| FailedRecipients.Contains(OtherActor)
		|| !OrbData.Attraction.TryStart(OtherActor))
	{
		return;
	}

	OrbData.State = ETFDExperienceOrbState::Attracting;
	ApplyOrbState();
	ForceNetUpdate();
}

void ATFDExperienceOrb::NotifyActorEndOverlap(AActor* OtherActor)
{
	Super::NotifyActorEndOverlap(OtherActor);

	// 흡수를 시작하면서 감지 구체를 끈 경우는 실제로 범위를 벗어난 것이 아니다.
	if (OrbData.State == ETFDExperienceOrbState::Waiting && !FailedRecipients.IsEmpty())
	{
		FailedRecipients.RemoveSwap(OtherActor, EAllowShrinking::No);
	}
}

void ATFDExperienceOrb::UpdateAttraction(int32 ExpectedActivationId)
{
	if (OrbData.ActivationId != ExpectedActivationId || OrbData.State != ETFDExperienceOrbState::Attracting)
	{
		return;
	}

	const auto Result = OrbData.Attraction.Advance(*this, OrbData.DropLocation, AttractionDuration);
	if (Result == ETFDOrbAttractionResult::Moving)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(AttractionTimer);
	if (!HasAuthority() || GetNetMode() == NM_Client)
	{
		return;
	}

	if (Result == ETFDOrbAttractionResult::LostTarget)
	{
		ReturnToWaiting();
		return;
	}

	TryCollectOrb(ExpectedActivationId);
}

void ATFDExperienceOrb::TryCollectOrb(int32 ExpectedActivationId)
{
	if (!HasAuthority() || GetNetMode() == NM_Client || OrbData.ActivationId != ExpectedActivationId
		|| OrbData.State != ETFDExperienceOrbState::Attracting)
	{
		return;
	}

	ATFDPlayerState* Recipient = OrbData.Attraction.GetEligibleRecipient();
	if (!IsValid(Recipient))
	{
		ReturnToWaiting();
		return;
	}

	// GrantExp에서 레벨업 이벤트가 즉시 발생해도 같은 구슬을 두 번 지급하지 않는다.
	const TWeakObjectPtr<AActor> RecipientPawn = Recipient->GetPawn();
	UTFDProgressionComponent* Progression = Recipient->GetProgressionComponent();
	OrbData.State = ETFDExperienceOrbState::Collecting;
	const bool bGranted = IsValid(Progression) && Progression->GrantExp(OrbData.ExpAmount);

	// 지급 중 콜백에서 반환되거나 재사용된 구슬은 건드리지 않는다.
	if (OrbData.ActivationId != ExpectedActivationId || OrbData.State != ETFDExperienceOrbState::Collecting)
	{
		return;
	}

	if (bGranted)
	{
		DeactivateOrb(ExpectedActivationId);
		return;
	}

	UE_LOG(LogTFDClone, Warning, TEXT("[ExperienceOrb] GrantExp failed | Orb=%s Id=%d Player=%s Exp=%.2f"),
		*GetName(), ExpectedActivationId, *GetNameSafe(Recipient), OrbData.ExpAmount);
	FailedRecipients.AddUnique(RecipientPawn);
	ReturnToWaiting();
}

void ATFDExperienceOrb::ReturnToWaiting()
{
	OrbData.Attraction = {};
	SetActorLocation(OrbData.DropLocation, false, nullptr, ETeleportType::TeleportPhysics);
	OrbData.State = ETFDExperienceOrbState::Waiting;
	ApplyOrbState();

	// 감지가 꺼진 동안 떠난 캐릭터는 다음 접근 시 다시 시도할 수 있다.
	// 감지를 켜자마자 다른 캐릭터가 흡수를 시작했다면 다음 대기 시점에 정리한다.
	if (OrbData.State == ETFDExperienceOrbState::Waiting && !FailedRecipients.IsEmpty())
	{
		FailedRecipients.RemoveAllSwap([this](const TWeakObjectPtr<AActor>& Actor)
		{
			return !Actor.IsValid() || !PickupSphere->IsOverlappingActor(Actor.Get());
		}, EAllowShrinking::No);
	}
	ForceNetUpdate();
}
