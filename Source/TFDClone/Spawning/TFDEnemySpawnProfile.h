#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TFDEnemySpawnProfile.generated.h"

class ATFDEnemyBase;

USTRUCT(BlueprintType)
struct TFDCLONE_API FTFDSpawnEnemyEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSubclassOf<ATFDEnemyBase> EnemyClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.001"))
	float Weight = 1.f;
};

USTRUCT(BlueprintType)
struct TFDCLONE_API FTFDSpawnPhase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", Units="s"))
	float StartTime = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.25", Units="s"))
	float SpawnInterval = 3.f;

	// Shared by the entire party, not multiplied by player count.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", ClampMax="64"))
	int32 EnemiesPerBatch = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", ClampMax="1000"))
	int32 MaxAliveEnemies = 40;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FTFDSpawnEnemyEntry> Enemies;
};

/** One asset per region/difficulty. Values are provisional playtest settings. */
UCLASS(BlueprintType)
class TFDCLONE_API UTFDEnemySpawnProfile : public UDataAsset
{
	GENERATED_BODY()

public:
	// Native defaults let the director run without a Blueprint or Data Asset.
	UTFDEnemySpawnProfile();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.25", Units="s"))
	float SurvivalDuration = 840.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", Units="cm"))
	float MinSpawnDistance = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", Units="cm"))
	float MaxSpawnDistance = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", ClampMax="32"))
	int32 PositionAttempts = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", Units="cm"))
	FVector NavigationProjectionExtent = FVector(100.f, 100.f, 250.f);

	// Strictly ascending start times; the first phase must start at zero.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FTFDSpawnPhase> Phases;

	bool ValidateProfile(FString& OutError) const;
	int32 FindPhaseIndex(float ElapsedSeconds) const;
};
