#include "Progression/ExperienceOrb/TFDExperienceOrbRegion.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Progression/ExperienceOrb/TFDExperienceOrbManager.h"

ATFDExperienceOrbRegion::ATFDExperienceOrbRegion()
{
	PrimaryActorTick.bCanEverTick = false;
	SetCanBeDamaged(false);
	bReplicates = true;
	bAlwaysRelevant = false;
	SetReplicateMovement(false);
	SetNetUpdateFrequency(10.f);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot")));
}

void ATFDExperienceOrbRegion::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATFDExperienceOrbRegion, ReplicatedOrbs);
}

void ATFDExperienceOrbRegion::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
	{
		if (const auto* Manager = GetWorld()->GetSubsystem<UTFDExperienceOrbManager>())
		{
			Manager->InitializeRegionVisuals(*this);
		}
	}
}

bool ATFDExperienceOrbRegion::AddServerOrb(uint64 OrbId, const FVector& Location)
{
	if (!HasAuthority())
	{
		return false;
	}
	if (GetWorld()->IsNetMode(NM_Standalone))
	{
		return AddOrbInstance(OrbId, Location);
	}
	if (!ReplicatedOrbs.AddOrb(OrbId, Location))
	{
		return false;
	}
	// 리슨 서버는 자신에게 복제 콜백이 오지 않으므로 로컬 표시도 직접 갱신한다.
	if (OrbISM)
	{
		AddOrbInstance(OrbId, Location);
	}
	return true;
}

bool ATFDExperienceOrbRegion::RemoveServerOrb(uint64 OrbId)
{
	if (!HasAuthority())
	{
		return false;
	}
	if (GetWorld()->IsNetMode(NM_Standalone))
	{
		return RemoveOrbInstance(OrbId);
	}
	if (!ReplicatedOrbs.RemoveOrb(OrbId))
	{
		return false;
	}
	if (OrbISM)
	{
		RemoveOrbInstance(OrbId);
	}
	return true;
}

int32 ATFDExperienceOrbRegion::GetServerOrbCount() const
{
	return GetWorld()->IsNetMode(NM_Standalone) ? GetOrbInstanceCount() : ReplicatedOrbs.Num();
}

bool ATFDExperienceOrbRegion::InitializeRegion(UStaticMesh* Mesh, UMaterialInterface* Material, float MeshScale)
{
	if (OrbISM || !IsValid(Mesh) || GetWorld()->IsNetMode(NM_DedicatedServer)
		|| !FMath::IsFinite(MeshScale) || MeshScale < 0.01f)
	{
		return false;
	}

	OrbISM = NewObject<UInstancedStaticMeshComponent>(this, TEXT("OrbISM"));
	OrbISM->SetupAttachment(GetRootComponent());
	OrbISM->SetMobility(EComponentMobility::Movable);
	OrbISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OrbISM->SetGenerateOverlapEvents(false);
	OrbISM->SetCanEverAffectNavigation(false);
	OrbISM->SetCastShadow(false);
	OrbISM->SetRemoveSwap();
	if (!OrbISM->SetStaticMesh(Mesh))
	{
		OrbISM->DestroyComponent();
		OrbISM = nullptr;
		return false;
	}
	if (IsValid(Material))
	{
		OrbISM->SetMaterial(0, Material);
	}
	OrbScale = MeshScale;
	OrbISM->RegisterComponent();
	if (!HasAuthority())
	{
		ReplicatedOrbs.BindVisuals(*this);
	}
	return true;
}

bool ATFDExperienceOrbRegion::AddOrbInstance(uint64 OrbId, const FVector& Location)
{
	if (!OrbISM || OrbId == 0 || Location.ContainsNaN() || InstanceIds.Contains(OrbId))
	{
		return false;
	}

	const FTransform Transform(FQuat::Identity, Location, FVector(OrbScale));
	const FPrimitiveInstanceId InstanceId = OrbISM->AddInstanceById(Transform, /*bWorldSpace=*/true);
	if (!InstanceId.IsValid())
	{
		return false;
	}

	InstanceIds.Add(OrbId, InstanceId);
	return true;
}

bool ATFDExperienceOrbRegion::RemoveOrbInstance(uint64 OrbId)
{
	const FPrimitiveInstanceId* InstanceId = InstanceIds.Find(OrbId);
	if (!OrbISM || !InstanceId || !OrbISM->IsValidId(*InstanceId))
	{
		return false;
	}

	OrbISM->RemoveInstanceById(*InstanceId);
	InstanceIds.Remove(OrbId);
	return true;
}

void ATFDExperienceOrbRegion::UpdateOrbInstance(uint64 OrbId, const FVector& Location)
{
	const FPrimitiveInstanceId* InstanceId = InstanceIds.Find(OrbId);
	if (OrbISM && InstanceId && OrbISM->IsValidId(*InstanceId))
	{
		const FTransform Transform(FQuat::Identity, Location, FVector(OrbScale));
		OrbISM->UpdateInstanceTransformById(*InstanceId, Transform, /*bWorldSpace=*/true);
	}
	else
	{
		InstanceIds.Remove(OrbId);
		AddOrbInstance(OrbId, Location);
	}
}

bool ATFDExperienceOrbRegion::HasOrbInstance(uint64 OrbId) const
{
	const FPrimitiveInstanceId* InstanceId = InstanceIds.Find(OrbId);
	return OrbISM && InstanceId && OrbISM->IsValidId(*InstanceId);
}

int32 ATFDExperienceOrbRegion::GetOrbInstanceCount() const
{
	return OrbISM ? OrbISM->GetInstanceCount() : 0;
}
