#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectKey.h"

/** 서버가 보관하는 드롭 원본. ISM 인스턴스 번호와 흡수 연출은 별도로 관리한다. */
struct FTFDExperienceOrbDrop
{
	uint64 OrbId = 0;
	FVector DropLocation = FVector::ZeroVector;
	float ExpAmount = 0.f;
};

/** 한 월드 안에서 구슬을 찾는 키. 다른 월드에서 같은 번호가 발급돼도 구분한다. */
struct FTFDExperienceOrbHandle
{
	FIntPoint RegionKey = FIntPoint::ZeroValue;
	uint64 OrbId = 0;
	FObjectKey ManagerKey;

	/** 발급 여부만 확인한다. 구슬이 아직 남아 있는지는 FindOrb로 확인한다. */
	bool IsSet() const { return OrbId != 0; }
};

struct FTFDExperienceOrbRegionData
{
	TMap<uint64, FTFDExperienceOrbDrop> Orbs;
};
