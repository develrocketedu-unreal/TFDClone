#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Spawning/TFDEnemySpawnDirector.h"
#include "Spawning/TFDEnemySpawnProfile.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDSpawnDirectorLifecycleTest, "TFD.Spawning.Director.Lifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDSpawnDirectorLifecycleTest::RunTest(const FString& Parameters)
{
	const UWorld::InitializationValues Settings = UWorld::InitializationValues()
		.AllowAudioPlayback(false).CreatePhysicsScene(false).CreateNavigation(false)
		.CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
		ERHIFeatureLevel::Num, &Settings);
	if (!TestNotNull(TEXT("Create isolated test world"), World))
	{
		return false;
	}
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ATFDEnemySpawnDirector* Director = World->SpawnActor<ATFDEnemySpawnDirector>();
	ATFDEnemySpawnDirector* OtherDirector = World->SpawnActor<ATFDEnemySpawnDirector>();
	if (!TestNotNull(TEXT("Create director"), Director) || !TestNotNull(TEXT("Create second director"), OtherDirector))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}
	TestFalse(TEXT("Cannot start before BeginPlay"), Director->StartSpawning());
	Director->DispatchBeginPlay();
	OtherDirector->DispatchBeginPlay();
	int32 FinishedCount = 0;
	int32 StoppedCount = 0;
	Director->OnSurvivalFinished.AddLambda([&FinishedCount]() { ++FinishedCount; });
	Director->OnSpawningStopped.AddLambda([&StoppedCount]() { ++StoppedCount; });
	TestFalse(TEXT("Empty world has no eligible player"), Director->HasEligiblePlayers());
	Director->StopSpawning();
	TestEqual(TEXT("Stopping before start emits no notification"), StoppedCount, 0);
	TestTrue(TEXT("Native profile starts without assets or AI"), Director->StartSpawning());
	TestTrue(TEXT("Director is running"), Director->IsSpawning());
	TestEqual(TEXT("Initial phase selected"), Director->GetCurrentPhaseIndex(), 0);
	TestEqual(TEXT("No players means no spawning"), Director->GetAliveEnemyCount(), 0);
	TestFalse(TEXT("Duplicate start is rejected"), Director->StartSpawning());
	AddExpectedMessage(TEXT("Another spawn director is already running."), ELogVerbosity::Warning);
	TestFalse(TEXT("Second active director is rejected"), OtherDirector->StartSpawning());
	Director->StopSpawning();
	Director->StopSpawning();
	TestFalse(TEXT("Stop is idempotent"), Director->IsSpawning());
	TestEqual(TEXT("Repeated stop emits one notification"), StoppedCount, 1);
	TestEqual(TEXT("Manual stop is not survival completion"), FinishedCount, 0);
	TestTrue(TEXT("Another director can start after stop"), OtherDirector->StartSpawning());
	OtherDirector->StopSpawning();
	TestTrue(TEXT("A stopped run can restart"), Director->StartSpawning());
	Director->StopSpawning();
	TestEqual(TEXT("Each stopped run emits one notification"), StoppedCount, 2);
	UTFDEnemySpawnProfile* InvalidProfile = NewObject<UTFDEnemySpawnProfile>(Director);
	InvalidProfile->Phases.Reset();
	Director->SpawnProfile = InvalidProfile;
	AddExpectedError(TEXT("Cannot start spawning:"), EAutomationExpectedErrorFlags::Contains, 1);
	TestFalse(TEXT("Invalid profile cannot start a run"), Director->StartSpawning());
	TestFalse(TEXT("Invalid start leaves director stopped"), Director->IsSpawning());
	TestEqual(TEXT("Failed start emits no stop notification"), StoppedCount, 2);
	Director->OnSurvivalFinished.Clear();
	Director->OnSpawningStopped.Clear();
	Director->Destroy();
	OtherDirector->Destroy();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

#endif
