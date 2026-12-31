#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InstanceDataTypes.h"
#include "Progression/ExperienceOrb/TFDExperienceOrbReplication.h"
#include "TFDExperienceOrbRegion.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/** 서버는 영역 단위로 드롭을 복제하고, 화면이 있는 월드에서만 ISM을 만든다. */
UCLASS(NotPlaceable, Transient)
class TFDCLONE_API ATFDExperienceOrbRegion : public AActor
{
	GENERATED_BODY()

public:
	ATFDExperienceOrbRegion();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool AddServerOrb(uint64 OrbId, const FVector& Location);
	bool RemoveServerOrb(uint64 OrbId);
	int32 GetServerOrbCount() const;
	const FTFDExperienceOrbFastArray& GetReplicatedOrbs() const { return ReplicatedOrbs; }

	bool InitializeRegion(UStaticMesh* Mesh, UMaterialInterface* Material, float MeshScale);
	bool AddOrbInstance(uint64 OrbId, const FVector& Location);
	bool RemoveOrbInstance(uint64 OrbId);
	void UpdateOrbInstance(uint64 OrbId, const FVector& Location);
	bool HasOrbInstance(uint64 OrbId) const;
	int32 GetOrbInstanceCount() const;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Replicated)
	FTFDExperienceOrbFastArray ReplicatedOrbs;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> OrbISM;

	// 중간 인스턴스 삭제로 배열 순서가 바뀌어도 같은 구슬을 찾을 수 있다.
	TMap<uint64, FPrimitiveInstanceId> InstanceIds;
	float OrbScale = 1.f;
};
