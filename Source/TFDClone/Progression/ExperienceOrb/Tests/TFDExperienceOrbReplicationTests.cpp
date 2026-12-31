#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Progression/ExperienceOrb/TFDExperienceOrbReplication.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Progression/ExperienceOrb/TFDExperienceOrbManager.h"
#include "Progression/ExperienceOrb/TFDExperienceOrbRegion.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDExperienceOrbArrayTest, "TFD.Progression.ExperienceOrb.Replication.FastArray",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDExperienceOrbArrayTest::RunTest(const FString& Parameters)
{
	FTFDExperienceOrbFastArray Array;
	constexpr int32 Limit = FTFDExperienceOrbFastArray::MaxOrbs;
	TestFalse(TEXT("Reject empty ID"), Array.AddOrb(0, FVector::ZeroVector));
	constexpr uint64 FirstId = uint64(MAX_uint32) + 1;
	for (int32 Index = 0; Index < Limit; ++Index)
	{
		if (!Array.AddOrb(FirstId + Index, FVector(Index, -Index, 25.5)))
		{
			AddError(TEXT("Page filled too early"));
			return false;
		}
	}
	TestFalse(TEXT("Limit enforced"), Array.AddOrb(1, FVector::ZeroVector));
	const int32 OldKey = Array.ArrayReplicationKey;
	const int32 LastId = Array.GetItems().Last().ReplicationID;
	TestTrue(TEXT("Delete middle item"), Array.RemoveOrb(FirstId + 1));
	TestNotEqual(TEXT("Array marked dirty"), Array.ArrayReplicationKey, OldKey);
	TestEqual(TEXT("Swap keeps replication ID"), Array.GetItems()[1].ReplicationID, LastId);
	TestFalse(TEXT("No duplicate after swap"), Array.AddOrb(FirstId, FVector::ZeroVector));
	TestTrue(TEXT("Swapped index usable"), Array.RemoveOrb(FirstId + Limit - 1));
	TestFalse(TEXT("Stale removal ignored"), Array.RemoveOrb(FirstId + 1));
	TestTrue(TEXT("Freed space reusable"), Array.AddOrb(1, FVector::ZeroVector));
	TestEqual(TEXT("Final count"), Array.Num(), Limit - 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDExperienceOrbCallbacksTest, "TFD.Progression.ExperienceOrb.Replication.VisualCallbacks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDExperienceOrbCallbacksTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper Game;
	if (!Game.CreateTestWorld(EWorldType::Game) || !Game.BeginPlayInTestWorld())
	{
		Game.ForwardErrorMessages(this);
		return false;
	}
	UWorld* World = Game.GetTestWorld();
	ATFDExperienceOrbRegion* Region = World->SpawnActor<ATFDExperienceOrbRegion>();
	World->GetSubsystem<UTFDExperienceOrbManager>()->InitializeRegionVisuals(*Region);
	auto* ISM = Region->FindComponentByClass<UInstancedStaticMeshComponent>();
	if (!TestNotNull(TEXT("Local visual component"), ISM))
	{
		return false;
	}

	// 네트워크 드라이버 없이 최초 수신과 이후 델타 콜백의 호출 순서를 재현한다.
	FTFDExperienceOrbFastArray Array;
	const FVector FirstLocation(-10.5, 25.5, 7);
	Array.AddOrb(11, FirstLocation);
	Array.BindVisuals(*Region);
	TestTrue(TEXT("Late visual binding uses initial snapshot"), Region->HasOrbInstance(11));
	int32 First[] = {0};
	int32 Second[] = {1};
	Array.AddOrb(22, FVector::ZeroVector);
	Array.PostReplicatedAdd(Second, 2);
	TestTrue(TEXT("New ID displayed"), Region->HasOrbInstance(22));
	Region->UpdateOrbInstance(11, FVector::ZeroVector);
	Array.PostReplicatedChange(First, 2);
	FTransform Updated;
	TestTrue(TEXT("Change updates the existing instance"), ISM->GetInstanceTransform(0, Updated, true)
		&& Updated.GetLocation().Equals(FirstLocation, 0.01) && ISM->GetInstanceCount() == 2);
	Array.PreReplicatedRemove(First, 1);
	Array.RemoveOrb(11);
	TestFalse(TEXT("Removed ID no longer visible"), Region->HasOrbInstance(11));
	TestTrue(TEXT("Other ID still visible"), Region->HasOrbInstance(22));
	Array.PreReplicatedRemove(First, 0);
	Array.RemoveOrb(22);
	TestEqual(TEXT("No stale instances"), Region->GetOrbInstanceCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDExperienceOrbPagesTest, "TFD.Progression.ExperienceOrb.Replication.DenseRegion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDExperienceOrbPagesTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::PIE, false);
	if (!TestNotNull(TEXT("Isolated PIE world"), World))
	{
		return false;
	}
	GEngine->CreateNewWorldContext(EWorldType::PIE).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	};
	World->SetPlayInEditorInitialNetMode(NM_ListenServer);
	auto* Manager = World->GetSubsystem<UTFDExperienceOrbManager>();
	Manager->OnWorldBeginPlay(*World);

	constexpr int32 Count = 3000;
	constexpr int32 Limit = FTFDExperienceOrbFastArray::MaxOrbs;
	const double Step = Manager->GetRegionSize() / 60.0;
	TArray<FTFDExperienceOrbHandle> Handles;
	Handles.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector Location(Step * (Index % 60), Step * (Index / 60), 50);
		Handles.Add(Manager->SpawnOrb(Location, 5.f));
	}

	TestEqual(TEXT("One logical region"), Manager->GetNumRegions(), 1);
	TSet<uint64> Ids;
	TArray<ATFDExperienceOrbRegion*> Pages;
	for (TActorIterator<ATFDExperienceOrbRegion> It(World); It; ++It)
	{
		Pages.Add(*It);
		const auto& Array = It->GetReplicatedOrbs();
		TestTrue(TEXT("Page within limit"), Array.Num() > 0 && Array.Num() <= Limit);
		TestEqual(TEXT("Host draws its page once"), It->GetOrbInstanceCount(), Array.Num());
		TestTrue(TEXT("Replicate drops without movement"), It->GetIsReplicated() && !It->IsReplicatingMovement());
		TestEqual(TEXT("Shared distance"), It->GetNetCullDistanceSquared(), FMath::Square(Manager->GetReplicationDistance()));
		const AActor* Viewer = World->GetWorldSettings();
		const FVector Center = It->GetActorLocation();
		TestTrue(TEXT("Relevant nearby"), It->IsNetRelevantFor(Viewer, Viewer, Center));
		TestFalse(TEXT("Irrelevant outside radius"), It->IsNetRelevantFor(Viewer, Viewer,
			Center + FVector(Manager->GetReplicationDistance() + 1.0, 0, 0)));
		for (const auto& Item : Array.GetItems())
		{
			Ids.Add(Item.OrbId);
		}
	}
	TestEqual(TEXT("Unique IDs across pages"), Ids.Num(), Count);
	if (!TestEqual(TEXT("3000 drops split over three actors"), Pages.Num(), 3))
	{
		return false;
	}
	// 한 페이지만 비운 뒤 같은 프레임에 다시 채워도 다른 페이지는 그대로 유지된다.
	for (int32 Index = Limit; Index < 2 * Limit; ++Index)
	{
		if (!Manager->RemoveOrb(Handles[Index]))
		{
			AddError(TEXT("Failed to remove second page"));
			return false;
		}
	}
	TestTrue(TEXT("Only one empty page"), Pages.FilterByPredicate([](const auto* Page)
	{
		return Page->GetReplicatedOrbs().Num() == 0;
	}).Num() == 1);
	for (int32 Index = 0; Index < Limit; ++Index)
	{
		Manager->SpawnOrb(FVector(1, 1, 50), 2.f);
	}
	int32 Total = 0;
	for (const ATFDExperienceOrbRegion* Page : Pages)
	{
		Total += Page->GetReplicatedOrbs().Num();
	}
	TestEqual(TEXT("Reused original actors"), Total, Count);
	TestFalse(TEXT("Old handle cannot remove new drop"), Manager->RemoveOrb(Handles[Limit]));

	// 첫 페이지를 변경할 때 다른 페이지의 유실도 원본에서 복구한다.
	for (ATFDExperienceOrbRegion* Page : Pages)
	{
		if (!Page->HasOrbInstance(Handles[0].OrbId))
		{
			Page->Destroy();
			break;
		}
	}
	TestTrue(TEXT("Remove during recovery"), Manager->RemoveOrb(Handles[0]));
	Ids.Reset();
	for (TActorIterator<ATFDExperienceOrbRegion> It(World); It; ++It)
	{
		for (const auto& Item : It->GetReplicatedOrbs().GetItems())
		{
			Ids.Add(Item.OrbId);
		}
	}
	TestEqual(TEXT("All surviving drops restored"), Ids.Num(), Count - 1);
	TestFalse(TEXT("Removed item stays removed"), Ids.Contains(Handles[0].OrbId));
	return true;
}

#endif
