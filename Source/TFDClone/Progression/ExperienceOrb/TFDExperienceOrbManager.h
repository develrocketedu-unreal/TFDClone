#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Progression/ExperienceOrb/TFDExperienceOrbRegionData.h"
#include "Subsystems/WorldSubsystem.h"
#include "TFDExperienceOrbManager.generated.h"

class ATFDExperienceOrbRegion;
class UMaterialInterface;
class UStaticMesh;

/** 서버에서 드롭된 구슬만 영역별로 보관한다. 맵에 관리자를 배치할 필요가 없다. */
UCLASS()
class TFDCLONE_API UTFDExperienceOrbManager : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** 구슬 데이터를 등록한다. 실패하면 번호가 0인 빈 핸들을 반환한다. */
	FTFDExperienceOrbHandle SpawnOrb(const FVector& DropLocation, float ExpAmount);
	bool RemoveOrb(const FTFDExperienceOrbHandle& Handle);

	/** 컨테이너가 변경되어도 유효하도록 조회 시점의 복사본을 반환한다. */
	bool FindOrb(const FTFDExperienceOrbHandle& Handle, FTFDExperienceOrbDrop& OutDrop) const;
	bool TryGetRegionKey(const FVector& Location, FIntPoint& OutRegionKey) const;

	int32 GetNumRegions() const { return Regions.Num(); }
	float GetRegionSize() const { return RegionSize; }
	float GetReplicationDistance() const { return ReplicationDistance; }
	void InitializeRegionVisuals(ATFDExperienceOrbRegion& Actor) const;

protected:
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
	struct FRegionPage
	{
		TWeakObjectPtr<ATFDExperienceOrbRegion> Actor;
		double ReleaseAt = 0.0;
	};
	using FRegionPages = TArray<FRegionPage, TInlineAllocator<1>>;

	bool CanModifyOrbs() const;
	void InitializeVisualAssets();
	FVector GetRegionCenter(const FIntPoint& RegionKey, double DropZ) const;
	ATFDExperienceOrbRegion* CreateRegionActor(const FVector& Center);
	bool AddToRegion(const FIntPoint& RegionKey, FRegionPages& Pages, const FTFDExperienceOrbDrop& Drop);
	void RebuildRegionActors(const FIntPoint& RegionKey, const FTFDExperienceOrbRegionData* Data);
	void UpdateRegionActor(const FIntPoint& RegionKey, uint64 ChangedOrbId);
	void ReleaseEmptyRegionActors();

	TMap<FIntPoint, FTFDExperienceOrbRegionData> Regions;
	uint64 NextOrbId = 1;
	float RegionSize = 0.f;
	float ReplicationDistance = 0.f;

	/** 월드가 살아 있는 동안 각 영역이 같은 에셋을 공유한다. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> OrbMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> OrbMaterial;

	float OrbScale = 1.f;
	bool bRegionActorsEnabled = false;
	TMap<FIntPoint, FRegionPages> RegionActors;
	TSet<FIntPoint> PendingCleanupRegions;
	FTimerHandle RegionCleanupTimer;

#if WITH_EDITOR
	friend struct FTFDExperienceOrbPreview;
	TArray<FTFDExperienceOrbHandle> PreviewHandles;
#endif
};
