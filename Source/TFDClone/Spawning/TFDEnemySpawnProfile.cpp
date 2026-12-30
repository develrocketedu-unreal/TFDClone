#include "Spawning/TFDEnemySpawnProfile.h"

#include "Enemy/TFDEnemyBase.h"

UTFDEnemySpawnProfile::UTFDEnemySpawnProfile()
{
	// 임시 밸런스 값. 적 종류는 팀원의 ATFDEnemyBase 파생 클래스로 교체합니다.
	const auto AddPhase = [this](float Start, float Interval, int32 Count, int32 Limit)
	{
		FTFDSpawnPhase& Phase = Phases.AddDefaulted_GetRef();
		Phase.StartTime = Start;
		Phase.SpawnInterval = Interval;
		Phase.EnemiesPerBatch = Count;
		Phase.MaxAliveEnemies = Limit;
		FTFDSpawnEnemyEntry& Entry = Phase.Enemies.AddDefaulted_GetRef();
		Entry.EnemyClass = ATFDEnemyBase::StaticClass();
	};
	AddPhase(0.f,   4.f, 3, 30);
	AddPhase(180.f, 3.f, 4, 50);
	AddPhase(420.f, 2.f, 5, 70);
	AddPhase(660.f, 1.5f, 6, 90);
}

bool UTFDEnemySpawnProfile::ValidateProfile(FString& OutError) const
{
	OutError.Reset();
	if (!FMath::IsFinite(SurvivalDuration) || SurvivalDuration < 0.25f
		|| !FMath::IsFinite(MinSpawnDistance) || MinSpawnDistance <= 0.f
		|| !FMath::IsFinite(MaxSpawnDistance) || MaxSpawnDistance < MinSpawnDistance
		|| PositionAttempts < 1 || PositionAttempts > 32
		|| NavigationProjectionExtent.ContainsNaN() || NavigationProjectionExtent.GetMin() <= 0.f)
	{
		OutError = TEXT("Invalid duration, spawn distances, navigation extent or attempt limit.");
		return false;
	}
	if (Phases.IsEmpty() || Phases[0].StartTime != 0.f)
	{
		OutError = TEXT("At least one phase is required; the first must start at zero.");
		return false;
	}
	float PreviousStart = -1.f;
	for (int32 Index = 0; Index < Phases.Num(); ++Index)
	{
		const FTFDSpawnPhase& Phase = Phases[Index];
		if (!FMath::IsFinite(Phase.StartTime) || Phase.StartTime <= PreviousStart
			|| Phase.StartTime >= SurvivalDuration
			|| !FMath::IsFinite(Phase.SpawnInterval) || Phase.SpawnInterval < 0.25f
			|| Phase.EnemiesPerBatch < 1 || Phase.EnemiesPerBatch > 64
			|| Phase.MaxAliveEnemies < 1 || Phase.MaxAliveEnemies > 1000 || Phase.Enemies.IsEmpty())
		{
			OutError = FString::Printf(TEXT("Invalid schedule, limits or empty enemy list in phase %d."), Index);
			return false;
		}
		double TotalWeight = 0.0;
		for (const FTFDSpawnEnemyEntry& Entry : Phase.Enemies)
		{
			if (!Entry.EnemyClass || Entry.EnemyClass->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated)
				|| !FMath::IsFinite(Entry.Weight) || Entry.Weight <= 0.f)
			{
				OutError = FString::Printf(TEXT("Invalid enemy class or weight in phase %d."), Index);
				return false;
			}
			TotalWeight += Entry.Weight;
		}
		if (TotalWeight > MAX_flt)
		{
			OutError = FString::Printf(TEXT("Enemy weights overflow in phase %d."), Index);
			return false;
		}
		PreviousStart = Phase.StartTime;
	}
	return true;
}

int32 UTFDEnemySpawnProfile::FindPhaseIndex(float ElapsedSeconds) const
{
	if (!FMath::IsFinite(ElapsedSeconds) || ElapsedSeconds < 0.f || ElapsedSeconds >= SurvivalDuration)
	{
		return INDEX_NONE;
	}
	for (int32 Index = Phases.Num() - 1; Index >= 0; --Index)
	{
		if (ElapsedSeconds >= Phases[Index].StartTime)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}
