#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Spawning/TFDEnemySpawnProfile.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDSpawnPhaseBoundaryTest, "TFD.Spawning.Profile.PhaseBoundaries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDSpawnPhaseBoundaryTest::RunTest(const FString& Parameters)
{
	const UTFDEnemySpawnProfile* Profile = NewObject<UTFDEnemySpawnProfile>();
	FString Error;
	TestTrue(TEXT("Native defaults are usable without an asset"), Profile->ValidateProfile(Error));
	TestEqual(TEXT("Before start"), Profile->FindPhaseIndex(-1.f), INDEX_NONE);
	TestEqual(TEXT("Initial phase"), Profile->FindPhaseIndex(0.f), 0);
	TestEqual(TEXT("Before transition"), Profile->FindPhaseIndex(179.99f), 0);
	TestEqual(TEXT("Exact transition uses new phase"), Profile->FindPhaseIndex(180.f), 1);
	TestEqual(TEXT("Later phase"), Profile->FindPhaseIndex(420.f), 2);
	TestEqual(TEXT("Last phase"), Profile->FindPhaseIndex(660.f), 3);
	TestEqual(TEXT("Before survival ends"), Profile->FindPhaseIndex(839.99f), 3);
	TestEqual(TEXT("No phase at 14 minutes"), Profile->FindPhaseIndex(840.f), INDEX_NONE);
	TestEqual(TEXT("No phase after end"), Profile->FindPhaseIndex(900.f), INDEX_NONE);
	TestEqual(TEXT("Reject non-finite elapsed time"),
		Profile->FindPhaseIndex(std::numeric_limits<float>::quiet_NaN()), INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDSpawnScheduleValidationTest, "TFD.Spawning.Profile.InvalidSchedule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDSpawnScheduleValidationTest::RunTest(const FString& Parameters)
{
	UTFDEnemySpawnProfile* Profile = NewObject<UTFDEnemySpawnProfile>();
	FString Error;
	Profile->Phases[1].StartTime = 0.f;
	TestFalse(TEXT("Reject duplicate start times"), Profile->ValidateProfile(Error));
	TestFalse(TEXT("Explain validation failure"), Error.IsEmpty());
	Profile->Phases[1].StartTime = 180.f;
	Profile->Phases[2].StartTime = 100.f;
	TestFalse(TEXT("Reject out-of-order phases"), Profile->ValidateProfile(Error));
	Profile->Phases[2].StartTime = 420.f;
	Profile->Phases.Last().StartTime = Profile->SurvivalDuration;
	TestFalse(TEXT("Reject unreachable phase at end"), Profile->ValidateProfile(Error));
	Profile->Phases.Last().StartTime = 660.f;
	Profile->Phases[0].StartTime = 1.f;
	TestFalse(TEXT("Require a phase at zero"), Profile->ValidateProfile(Error));
	Profile->Phases.Reset();
	TestFalse(TEXT("Reject missing schedule"), Profile->ValidateProfile(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDSpawnSettingsValidationTest, "TFD.Spawning.Profile.InvalidSettings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDSpawnSettingsValidationTest::RunTest(const FString& Parameters)
{
	UTFDEnemySpawnProfile* Profile = NewObject<UTFDEnemySpawnProfile>();
	FString Error;
	Profile->MinSpawnDistance = Profile->MaxSpawnDistance + 1.f;
	TestFalse(TEXT("Reject reversed spawn ring"), Profile->ValidateProfile(Error));
	Profile->MinSpawnDistance = 1200.f;
	Profile->PositionAttempts = 0;
	TestFalse(TEXT("Require bounded positive attempts"), Profile->ValidateProfile(Error));
	Profile->PositionAttempts = 8;
	Profile->NavigationProjectionExtent.Z = 0.f;
	TestFalse(TEXT("Reject invalid navigation extent"), Profile->ValidateProfile(Error));
	Profile->NavigationProjectionExtent.Z = 250.f;
	Profile->Phases[0].SpawnInterval = 0.f;
	TestFalse(TEXT("Reject zero timer interval"), Profile->ValidateProfile(Error));
	Profile->Phases[0].SpawnInterval = 4.f;
	Profile->Phases[0].EnemiesPerBatch = 65;
	TestFalse(TEXT("Reject unbounded batch work"), Profile->ValidateProfile(Error));
	Profile->Phases[0].EnemiesPerBatch = 3;
	Profile->Phases[0].MaxAliveEnemies = 0;
	TestFalse(TEXT("Require a positive population cap"), Profile->ValidateProfile(Error));
	Profile->Phases[0].MaxAliveEnemies = 30;
	Profile->Phases[0].Enemies[0].Weight = std::numeric_limits<float>::infinity();
	TestFalse(TEXT("Reject infinite weights"), Profile->ValidateProfile(Error));
	Profile->Phases[0].Enemies[0].Weight = 0.f;
	TestFalse(TEXT("Reject zero weights"), Profile->ValidateProfile(Error));
	Profile->Phases[0].Enemies[0].Weight = 1.f;
	TestTrue(TEXT("Restored settings pass"), Profile->ValidateProfile(Error));
	TestTrue(TEXT("Success clears old error"), Error.IsEmpty());
	Profile->Phases[0].Enemies[0].EnemyClass = nullptr;
	TestFalse(TEXT("Require an enemy class"), Profile->ValidateProfile(Error));
	return true;
}

#endif
