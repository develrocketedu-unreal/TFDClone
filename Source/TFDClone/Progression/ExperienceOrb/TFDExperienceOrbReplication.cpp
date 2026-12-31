#include "Progression/ExperienceOrb/TFDExperienceOrbReplication.h"

#include "Progression/ExperienceOrb/TFDExperienceOrbRegion.h"

bool FTFDExperienceOrbFastArray::NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParams)
{
	return FastArrayDeltaSerialize<FTFDReplicatedExperienceOrb, FTFDExperienceOrbFastArray>(Items, DeltaParams, *this);
}

bool FTFDExperienceOrbFastArray::AddOrb(uint64 OrbId, const FVector& Location)
{
	if (!OrbId || Location.ContainsNaN() || Items.Num() >= MaxOrbs || OrbIndices.Contains(OrbId))
	{
		return false;
	}

	const int32 Index = Items.AddDefaulted();
	FTFDReplicatedExperienceOrb& Item = Items[Index];
	Item.OrbId = OrbId;
	Item.DropLocation = Location;
	OrbIndices.Add(OrbId, Index);
	MarkItemDirty(Item);
	return true;
}

bool FTFDExperienceOrbFastArray::RemoveOrb(uint64 OrbId)
{
	int32 Index;
	if (!OrbIndices.RemoveAndCopyValue(OrbId, Index))
	{
		return false;
	}

	Items.RemoveAtSwap(Index, 1, EAllowShrinking::No);
	if (Items.IsValidIndex(Index))
	{
		OrbIndices.FindChecked(Items[Index].OrbId) = Index;
	}
	MarkArrayDirty();
	return true;
}

void FTFDExperienceOrbFastArray::BindVisuals(ATFDExperienceOrbRegion& Region)
{
	VisualRegion = &Region;
	// 늦게 접속하면 최초 복제 묶음이 영역 액터의 BeginPlay보다 먼저 도착할 수 있다.
	for (const FTFDReplicatedExperienceOrb& Item : Items)
	{
		Region.AddOrbInstance(Item.OrbId, Item.DropLocation);
	}
}

void FTFDExperienceOrbFastArray::PreReplicatedRemove(const TArrayView<int32>& RemovedIndices, int32 FinalSize)
{
	if (ATFDExperienceOrbRegion* Region = VisualRegion.Get())
	{
		for (int32 Index : RemovedIndices)
		{
			Region->RemoveOrbInstance(Items[Index].OrbId);
		}
	}
}

void FTFDExperienceOrbFastArray::PostReplicatedAdd(const TArrayView<int32>& AddedIndices, int32 FinalSize)
{
	if (ATFDExperienceOrbRegion* Region = VisualRegion.Get())
	{
		for (int32 Index : AddedIndices)
		{
			const FTFDReplicatedExperienceOrb& Item = Items[Index];
			Region->AddOrbInstance(Item.OrbId, Item.DropLocation);
		}
	}
}

void FTFDExperienceOrbFastArray::PostReplicatedChange(const TArrayView<int32>& ChangedIndices, int32 FinalSize)
{
	if (ATFDExperienceOrbRegion* Region = VisualRegion.Get())
	{
		for (int32 Index : ChangedIndices)
		{
			const FTFDReplicatedExperienceOrb& Item = Items[Index];
			Region->UpdateOrbInstance(Item.OrbId, Item.DropLocation);
		}
	}
}
