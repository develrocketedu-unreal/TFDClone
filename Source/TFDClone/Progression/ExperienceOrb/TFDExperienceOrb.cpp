#include "Progression/ExperienceOrb/TFDExperienceOrb.h"

#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"

ATFDExperienceOrb::ATFDExperienceOrb()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(false);

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot")));

	PickupSphere = CreateDefaultSubobject<USphereComponent>(TEXT("PickupSphere"));
	PickupSphere->SetupAttachment(GetRootComponent());
	PickupSphere->InitSphereRadius(200.f);
	PickupSphere->SetCollisionObjectType(ECC_WorldDynamic);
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
	ApplyOrbState();
	ForceNetUpdate();
	return true;
}

void ATFDExperienceOrb::OnRep_OrbData()
{
	if (OrbData.State == ETFDExperienceOrbState::Waiting)
	{
		SetActorLocation(OrbData.DropLocation, false, nullptr, ETeleportType::TeleportPhysics);
	}
	ApplyOrbState();
}

void ATFDExperienceOrb::ApplyOrbState()
{
	// 액터 자체를 숨기면 비활성화 상태가 전송되기 전에 네트워크 관련성을 잃을 수 있다.
	OrbMesh->SetVisibility(OrbData.State != ETFDExperienceOrbState::Inactive, true);
	const bool bDetectPlayers = HasAuthority() && GetNetMode() != NM_Client
		&& OrbData.State == ETFDExperienceOrbState::Waiting;
	PickupSphere->SetCollisionEnabled(bDetectPlayers ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}
