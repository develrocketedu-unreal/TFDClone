#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "TFDExperienceOrbReplication.generated.h"

class ATFDExperienceOrbRegion;

/** 경험치와 획득 권한은 서버에 남기고, 화면에 필요한 정보만 전달한다. */
USTRUCT()
struct FTFDReplicatedExperienceOrb : public FFastArraySerializerItem
{
	GENERATED_BODY()

	UPROPERTY()
	uint64 OrbId = 0;

	UPROPERTY()
	FVector_NetQuantize10 DropLocation = FVector::ZeroVector;
};

/** 영역 액터 한 개가 복제하는 구슬 목록. 한 영역에 액터가 여러 개 존재할 수 있다. */
USTRUCT()
struct TFDCLONE_API FTFDExperienceOrbFastArray : public FFastArraySerializer
{
	GENERATED_BODY()

	// 한 번에 전부 수신하는 신규 접속과 대량 삭제도 고려한다.
	static constexpr int32 MaxOrbs = 1024;

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParams);
	bool AddOrb(uint64 OrbId, const FVector& Location);
	bool RemoveOrb(uint64 OrbId);
	int32 Num() const { return Items.Num(); }
	const TArray<FTFDReplicatedExperienceOrb>& GetItems() const { return Items; }

	void BindVisuals(ATFDExperienceOrbRegion& Region);
	void PreReplicatedRemove(const TArrayView<int32>& RemovedIndices, int32 FinalSize);
	void PostReplicatedAdd(const TArrayView<int32>& AddedIndices, int32 FinalSize);
	void PostReplicatedChange(const TArrayView<int32>& ChangedIndices, int32 FinalSize);

private:
	UPROPERTY()
	TArray<FTFDReplicatedExperienceOrb> Items;

	// 서버 전용 조회표. FastArray의 내부 ReplicationID와 게임의 OrbId는 별개다.
	TMap<uint64, int32> OrbIndices;
	TWeakObjectPtr<ATFDExperienceOrbRegion> VisualRegion;
};

template<>
struct TStructOpsTypeTraits<FTFDExperienceOrbFastArray> : TStructOpsTypeTraitsBase2<FTFDExperienceOrbFastArray>
{
	enum { WithNetDeltaSerializer = true };
};
