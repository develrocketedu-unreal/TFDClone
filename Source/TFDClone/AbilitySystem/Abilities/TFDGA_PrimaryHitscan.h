#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/TFDGA_PrimaryBase.h"
#include "TFDGA_PrimaryHitscan.generated.h"

/*
히트스캔 기본공격
*/
UCLASS()
class TFDCLONE_API UTFDGA_PrimaryHitscan : public UTFDGA_PrimaryBase
{
	GENERATED_BODY()

protected:

	virtual void FireShot(ATFDCloneCharacter* Shooter, const FVector& Direction, float Range) override;
};