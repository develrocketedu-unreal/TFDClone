#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Misc/AutomationTest.h"
#include "NavigationData.h"
#include "Spawning/TFDEnemySpawnDirector.h"
#include "Spawning/TFDEnemySpawnProfile.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDSpawnQueueTest, "TFD.Spawning.Director.Queue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDSpawnQueueTest::RunTest(const FString& Parameters)
{
	const UWorld::InitializationValues Settings = UWorld::InitializationValues()
		.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
		.CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
		ERHIFeatureLevel::Num, &Settings);
	if (!TestNotNull(TEXT("Create isolated queue test world"), World))
	{
		return false;
	}
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ATFDEnemySpawnDirector* Director = World->SpawnActor<ATFDEnemySpawnDirector>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	APawn* Pawn = World->SpawnActor<APawn>();
	if (!TestNotNull(TEXT("Director"), Director) || !TestNotNull(TEXT("Controller"), Controller)
		|| !TestNotNull(TEXT("Pawn"), Pawn))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}
	Controller->Possess(Pawn);
	Controller->ChangeState(NAME_Playing);
	// 로그인 흐름이 없는 독립 월드에서도 실제 플레이어 판정에 필요한 PlayerState를 제공합니다.
	Pawn->SetPlayerState(World->SpawnActor<APlayerState>());
	World->AddController(Controller);
	Director->DispatchBeginPlay();
	UTFDEnemySpawnProfile* Profile = NewObject<UTFDEnemySpawnProfile>(Director);
	Profile->Phases.SetNum(1);
	Profile->Phases[0].EnemiesPerBatch = 64;
	Profile->Phases[0].MaxAliveEnemies = 5;
	Director->SpawnProfile = Profile;
	Director->MaxPendingSpawnRequests = 3;
	Director->MaxPositionChecksPerFrame = 1;
	Director->MaxSpawnAttemptsPerFrame = 1;
	Director->SpawnWorkBudgetMs = 1000.f; // 테스트 머신 속도에 무관하게 개수 제한을 검증합니다.
	if (!TestTrue(TEXT("Possessed player is eligible"), Director->HasEligiblePlayers()))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}
	TestTrue(TEXT("Start queues work"), Director->StartSpawning());
	TestEqual(TEXT("Queue capacity caps first batch"), Director->GetPendingSpawnCount(), 3);
	TestEqual(TEXT("Enqueue does not synchronously spawn actors"), Director->GetAliveEnemyCount(), 0);
	TestTrue(TEXT("Pending work enables tick"), Director->IsActorTickEnabled());
	Director->MaxPendingSpawnRequests = 8;
	Director->SpawnBatch(Profile->Phases[0]);
	Director->SpawnBatch(Profile->Phases[0]);
	TestEqual(TEXT("Queued reservations prevent repeated batches exceeding alive limit"), Director->GetPendingSpawnCount(), 5);
	Director->ProcessSpawnQueue();
	TestEqual(TEXT("Candidate work is bounded per frame even without navigation"), Director->LastFramePositionChecks, 1);
	for (int32 Frame = 0; Frame < 16; ++Frame)
	{
		Director->ProcessSpawnQueue();
	}
	TestEqual(TEXT("Missing navigation releases all reservations"), Director->GetPendingSpawnCount(), 0);
	TestFalse(TEXT("Empty queue disables tick"), Director->IsActorTickEnabled());
	TestEqual(TEXT("Missing navigation does not force spawn"), Director->GetAliveEnemyCount(), 0);

	Director->SpawnBatch(Profile->Phases[0]);
	if (!TestTrue(TEXT("Fresh batch has requests"), !Director->PendingSpawns.IsEmpty()))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}
	const uint64 OldId = Director->PendingSpawns[0].Id;
	const uint32 OldGeneration = Director->RunGeneration;
	Director->PendingSpawns[0].Stage = ATFDEnemySpawnDirector::ESpawnRequestStage::PathPending;
	Director->PendingSpawns[0].PathQueryId = 123;
	Director->StopSpawning();
	TestEqual(TEXT("Stop cancels queued and in-flight reservations"), Director->GetPendingSpawnCount(), 0);
	TestFalse(TEXT("Stop disables tick"), Director->IsActorTickEnabled());
	TestTrue(TEXT("Restart can queue new requests"), Director->StartSpawning());
	Director->HandlePathResult(OldId, OldGeneration, 123, true, nullptr);
	TestEqual(TEXT("Late result from previous run cannot change new requests"), Director->GetPendingPathCount(), 0);
	TestTrue(TEXT("Request IDs are not reused across runs"), Director->PendingSpawns[0].Id != OldId);

	// 결과가 경로 요청과 일치해야 하며, 부분 경로는 생성 준비 상태가 될 수 없습니다.
	const uint64 Id = Director->PendingSpawns[0].Id;
	Director->PendingSpawns[0].Stage = ATFDEnemySpawnDirector::ESpawnRequestStage::PathPending;
	Director->PendingSpawns[0].PathQueryId = 456;
	Director->HandlePathResult(Id, Director->RunGeneration, 999, false, nullptr);
	TestEqual(TEXT("Mismatched query ID is ignored"), Director->GetPendingPathCount(), 1);
	FNavPathSharedPtr Path = MakeShared<FNavigationPath, ESPMode::ThreadSafe>();
	Path->GetPathPoints().Add(FNavPathPoint(FVector::ZeroVector));
	Path->GetPathPoints().Add(FNavPathPoint(FVector(200.f, 0.f, 0.f)));
	Path->MarkReady();
	Path->SetIsPartial(true);
	Director->HandlePathResult(Id, Director->RunGeneration, 456, true, Path);
	TestTrue(TEXT("Partial path retries candidate search"),
		Director->PendingSpawns[0].Stage == ATFDEnemySpawnDirector::ESpawnRequestStage::Candidate);
	Path->SetIsPartial(false);
	Director->PendingSpawns[0].Stage = ATFDEnemySpawnDirector::ESpawnRequestStage::PathPending;
	Director->PendingSpawns[0].PathQueryId = 789;
	Director->HandlePathResult(Id, Director->RunGeneration, 789, true, Path);
	TestTrue(TEXT("Complete path becomes ready without spawning in callback"),
		Director->PendingSpawns[0].Stage == ATFDEnemySpawnDirector::ESpawnRequestStage::Ready);
	TestEqual(TEXT("Callback never spawns"), Director->GetAliveEnemyCount(), 0);
	for (auto& Request : Director->PendingSpawns)
	{
		Request.Stage = ATFDEnemySpawnDirector::ESpawnRequestStage::Ready;
		Request.Path = Path;
	}
	Director->ProcessSpawnQueue();
	TestEqual(TEXT("Final placement attempts also obey frame budget"), Director->LastFrameSpawnAttempts, 1);
	for (auto& Request : Director->PendingSpawns)
	{
		Request.ExpiresAt = -1.f;
	}
	Director->ProcessSpawnQueue();
	TestEqual(TEXT("Expired requests release their slots"), Director->GetPendingSpawnCount(), 0);

	// 구간이 바뀌면 이전 구간의 요청을 폐기하고 새 상한을 적용합니다.
	Director->SpawnBatch(Profile->Phases[0]);
	const uint64 PreviousPhaseId = Director->PendingSpawns[0].Id;
	const FTFDSpawnPhase NextPhase = Director->ActiveProfile->Phases[0];
	Director->ActiveProfile->Phases.Add(NextPhase);
	Director->ActiveProfile->Phases[1].StartTime = 1.f;
	Director->ActiveProfile->Phases[1].MaxAliveEnemies = 2;
	Director->StartServerTime = Director->GetServerTime() - 1.f;
	Director->ProcessSpawnQueue();
	TestEqual(TEXT("Phase transition replaces queued work using new cap"), Director->GetPendingSpawnCount(), 2);
	TestTrue(TEXT("Previous phase IDs discarded"), Director->PendingSpawns[0].Id != PreviousPhaseId);
	int32 Completed = 0;
	Director->OnSurvivalFinished.AddLambda([&Completed]() { ++Completed; });
	Director->StartServerTime = Director->GetServerTime() - Director->SurvivalDuration;
	Director->ProcessSpawnQueue();
	TestEqual(TEXT("Duration reached cancels requests before next schedule timer"), Director->GetPendingSpawnCount(), 0);
	TestEqual(TEXT("Natural completion fires once"), Completed, 1);
	Director->OnSurvivalFinished.Clear();
	Director->Destroy();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

#endif
