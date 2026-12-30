#if WITH_DEV_AUTOMATION_TESTS

#include "Progression/ExperienceOrb/TFDExperienceOrb.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDExperienceOrbLifecycleTest, "TFD.Progression.ExperienceOrb.Lifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDExperienceOrbLifecycleTest::RunTest(const FString& Parameters)
{
	const UWorld::InitializationValues Settings = UWorld::InitializationValues()
		.AllowAudioPlayback(false).CreateNavigation(false).CreateAISystem(false)
		.ShouldSimulatePhysics(false).SetTransactional(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
		ERHIFeatureLevel::Num, &Settings);
	if (!TestNotNull(TEXT("Create isolated world"), World))
	{
		return false;
	}
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	};

	// 레벨 초기화 전 배치된 구슬과 런타임 생성 구슬을 구분한다.
	ATFDExperienceOrb* Placed = World->SpawnActor<ATFDExperienceOrb>();
	World->InitializeActorsForPlay(FURL());
	ATFDExperienceOrb* Orb = World->SpawnActor<ATFDExperienceOrb>();
	if (!TestNotNull(TEXT("Placed orb"), Placed) || !TestNotNull(TEXT("Runtime orb"), Orb))
	{
		return false;
	}
	Placed->DispatchBeginPlay();
	Orb->DispatchBeginPlay();
	TestTrue(TEXT("Placed orb is waiting"), Placed->GetOrbState() == ETFDExperienceOrbState::Waiting);
	TestEqual(TEXT("Placed orb test amount"), Placed->GetExpAmount(), 5.f);

	const USphereComponent* Sphere = Orb->FindComponentByClass<USphereComponent>();
	const UStaticMeshComponent* Mesh = Orb->FindComponentByClass<UStaticMeshComponent>();
	if (!TestNotNull(TEXT("Pickup sphere"), Sphere) || !TestNotNull(TEXT("Orb mesh"), Mesh))
	{
		return false;
	}

	TestTrue(TEXT("Runtime orb starts inactive"), Orb->GetOrbState() == ETFDExperienceOrbState::Inactive);
	TestFalse(TEXT("Inactive mesh is hidden"), Mesh->GetVisibleFlag());
	TestFalse(TEXT("Inactive orb cannot overlap"), Sphere->IsCollisionEnabled());
	TestFalse(TEXT("No actor tick"), Orb->PrimaryActorTick.bCanEverTick);
	TestTrue(TEXT("Replicate orb state"), Orb->GetIsReplicated());
	TestFalse(TEXT("No continuous movement replication"), Orb->IsReplicatingMovement());

	const FVector FirstLocation(100.f, 200.f, 30.f);
	const FVector SecondLocation(-300.f, 400.f, 50.f);
	TestFalse(TEXT("Reject zero experience"), Orb->ActivateOrb(FirstLocation, 0.f));
	TestFalse(TEXT("Reject negative experience"), Orb->ActivateOrb(FirstLocation, -1.f));
	TestFalse(TEXT("Reject non-finite experience"), Orb->ActivateOrb(FirstLocation, std::numeric_limits<float>::infinity()));
	TestTrue(TEXT("Activate first drop"), Orb->ActivateOrb(FirstLocation, 5.f));
	const int32 FirstId = Orb->GetActivationId();
	TestTrue(TEXT("Visible while waiting"), Mesh->GetVisibleFlag());
	TestTrue(TEXT("Only query overlaps"), Sphere->GetCollisionEnabled() == ECollisionEnabled::QueryOnly);
	TestTrue(TEXT("Detect pawns"), Sphere->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Overlap);
	TestFalse(TEXT("Visual mesh never blocks"), Mesh->IsCollisionEnabled());
	TestFalse(TEXT("Cannot overwrite active drop"), Orb->ActivateOrb(SecondLocation, 10.f));
	TestEqual(TEXT("Original location preserved"), Orb->GetActorLocation(), FirstLocation);
	TestTrue(TEXT("Return first drop"), Orb->DeactivateOrb(FirstId));
	TestEqual(TEXT("Clear experience"), Orb->GetExpAmount(), 0.f);
	TestFalse(TEXT("No collision after return"), Sphere->IsCollisionEnabled());
	TestFalse(TEXT("Duplicate return rejected"), Orb->DeactivateOrb(FirstId));

	TestTrue(TEXT("Reuse same actor"), Orb->ActivateOrb(SecondLocation, 10.f));
	TestTrue(TEXT("New activation id"), Orb->GetActivationId() != FirstId);
	TestFalse(TEXT("Stale return rejected"), Orb->DeactivateOrb(FirstId));
	TestEqual(TEXT("New location preserved"), Orb->GetActorLocation(), SecondLocation);
	TestEqual(TEXT("New experience preserved"), Orb->GetExpAmount(), 10.f);
	TestTrue(TEXT("Reused orb still waiting"), Orb->GetOrbState() == ETFDExperienceOrbState::Waiting);
	return true;
}

#endif
