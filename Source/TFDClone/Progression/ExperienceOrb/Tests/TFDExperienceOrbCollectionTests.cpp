#if WITH_DEV_AUTOMATION_TESTS

#include "Progression/ExperienceOrb/TFDExperienceOrb.h"

#include "AbilitySystem/Attributes/TFDCombatSet.h"
#include "AbilitySystem/Attributes/TFDProgressionSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/ScopeExit.h"
#include "Player/TFDPlayerState.h"
#include "Progression/TFDProgressionComponent.h"
#include "TFDCloneCharacter.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTFDExperienceOrbCollectionTest, "TFD.Progression.ExperienceOrb.Collection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTFDExperienceOrbCollectionTest::RunTest(const FString& Parameters)
{
	// 프로젝트 게임 모드의 실제 플레이어 클래스를 사용한다.
	FString GameModePath;
	GConfig->GetString(TEXT("/Script/EngineSettings.GameMapsSettings"), TEXT("GlobalDefaultGameMode"),
		GameModePath, GEngineIni);
	UClass* ModeClass = FSoftClassPath(GameModePath).TryLoadClass<AGameModeBase>();
	if (!TestNotNull(TEXT("Project game mode"), ModeClass))
	{
		return false;
	}
	UClass* PawnClass = ModeClass->GetDefaultObject<AGameModeBase>()->DefaultPawnClass;
	if (!TestTrue(TEXT("Playable TFD character"), PawnClass && PawnClass->IsChildOf(ATFDCloneCharacter::StaticClass())))
	{
		return false;
	}

	const UWorld::InitializationValues Settings = UWorld::InitializationValues()
		.AllowAudioPlayback(false).CreateNavigation(false).CreateAISystem(false)
		.ShouldSimulatePhysics(false).SetTransactional(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
		ERHIFeatureLevel::Num, &Settings);
	if (!TestNotNull(TEXT("Isolated collection world"), World))
	{
		return false;
	}
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	};
	World->InitializeActorsForPlay(FURL());

	const auto SpawnPlayer = [World, PawnClass](const FVector& Location) -> ATFDPlayerState*
	{
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ATFDPlayerState* PS = World->SpawnActor<ATFDPlayerState>();
		ATFDCloneCharacter* Pawn = World->SpawnActor<ATFDCloneCharacter>(PawnClass, Location, FRotator::ZeroRotator);
		if (!Controller || !PS || !Pawn)
		{
			return nullptr;
		}
		PS->SetOwner(Controller);
		Controller->SetPlayerState(PS);
		Controller->Possess(Pawn);
		Pawn->DispatchBeginPlay();
		return PS->GetPawn() == Pawn ? PS : nullptr;
	};

	const FVector Drop(0, 0, 100);
	const FVector OutsideA(-600, 0, 100);
	const FVector OutsideB(600, 0, 100);
	const FVector NearA(-150, 0, 100);
	const FVector NearB(150, 0, 100);
	ATFDPlayerState* A = SpawnPlayer(OutsideA);
	ATFDPlayerState* B = SpawnPlayer(OutsideB);
	ATFDExperienceOrb* Orb = World->SpawnActor<ATFDExperienceOrb>();
	if (!TestNotNull(TEXT("First player"), A) || !TestNotNull(TEXT("Second player"), B)
		|| !TestNotNull(TEXT("Runtime orb"), Orb))
	{
		return false;
	}
	B->DispatchBeginPlay();
	Orb->DispatchBeginPlay();
	World->SetBegunPlay(true);
	const UTFDProgressionSet* Stats = A->GetProgressionSet();
	using EState = ETFDExperienceOrbState;

	// A의 성장 컴포넌트 초기화를 늦춰 실제 GrantExp 실패를 재현한다.
	TestTrue(TEXT("Activate"), Orb->ActivateOrb(Drop, 5.f));
	const int32 FirstId = Orb->GetActivationId();
	A->GetPawn()->SetActorLocation(NearA);
	TestTrue(TEXT("First overlap claimed"), Orb->GetOrbState() == EState::Attracting);
	AddExpectedMessage(TEXT("[ExperienceOrb] GrantExp failed"), ELogVerbosity::Warning,
		EAutomationExpectedMessageFlags::Contains, 1, false);
	Orb->TryCollectOrb(FirstId);
	TestTrue(TEXT("Failure restores waiting"), Orb->GetOrbState() == EState::Waiting);
	TestEqual(TEXT("Failed award preserved"), Orb->GetExpAmount(), 5.f);
	TestEqual(TEXT("No experience on failure"), Stats->GetExp(), 0.f);
	TestFalse(TEXT("No automatic retry"), World->GetTimerManager().IsTimerActive(Orb->AttractionTimer));
	A->DispatchBeginPlay();
	Orb->NotifyActorBeginOverlap(A->GetPawn());
	TestTrue(TEXT("Still inside cannot retry"), Orb->GetOrbState() == EState::Waiting);
	A->GetPawn()->SetActorLocation(OutsideA);
	A->GetPawn()->SetActorLocation(NearA);
	B->GetPawn()->SetActorLocation(NearB);
	TestTrue(TEXT("First player keeps claim"), Orb->OrbData.Attraction.GetEligibleRecipient() == A);
	Orb->TryCollectOrb(FirstId);
	Orb->TryCollectOrb(FirstId);
	TestEqual(TEXT("One award per drop"), Stats->GetExp(), 5.f);
	TestEqual(TEXT("No shared award"), B->GetProgressionSet()->GetExp(), 0.f);
	TestTrue(TEXT("Success deactivates"), Orb->GetOrbState() == EState::Inactive);
	TestEqual(TEXT("Amount cleared"), Orb->GetExpAmount(), 0.f);

	// 이전 활성화의 타이머와 레벨업 이벤트에서 재진입하는 요청을 모두 거절한다.
	B->GetPawn()->SetActorLocation(OutsideB);
	TestTrue(TEXT("Reuse while player nearby"), Orb->ActivateOrb(Drop, 7.f));
	const int32 SecondId = Orb->GetActivationId();
	Orb->UpdateAttraction(FirstId);
	Orb->TryCollectOrb(FirstId);
	TestEqual(TEXT("Old id cannot award new drop"), Stats->GetExp(), 5.f);
	TestTrue(TEXT("New timer preserved"), World->GetTimerManager().IsTimerActive(Orb->AttractionTimer));
	int32 LevelUps = 0;
	const FDelegateHandle Handle = Stats->OnLevelUp.AddLambda([&](int32)
	{
		if (++LevelUps == 1)
		{
			TestTrue(TEXT("Claim locked before GAS callback"), Orb->GetOrbState() == EState::Collecting);
			Orb->TryCollectOrb(SecondId);
		}
	});
	Orb->TryCollectOrb(SecondId);
	Stats->OnLevelUp.Remove(Handle);
	TestEqual(TEXT("One level-up event"), LevelUps, 1);
	TestEqual(TEXT("Level"), Stats->GetLevel(), 2.f);
	TestEqual(TEXT("Overflow experience"), Stats->GetExp(), 2.f);
	TestEqual(TEXT("One pending selection"), A->GetProgressionComponent()->GetPendingUpgradeCount(), 1);

	TestTrue(TEXT("Activate before death"), Orb->ActivateOrb(Drop, 4.f));
	const int32 ThirdId = Orb->GetActivationId();
	A->GetAbilitySystemComponent()->SetNumericAttributeBase(UTFDCombatSet::GetHealthAttribute(), 0.f);
	Orb->UpdateAttraction(ThirdId);
	TestTrue(TEXT("Lost player releases claim"), Orb->GetOrbState() == EState::Waiting);
	TestEqual(TEXT("Dead player gets nothing"), Stats->GetExp(), 2.f);
	B->GetPawn()->SetActorLocation(NearB);
	Orb->TryCollectOrb(ThirdId);
	TestEqual(TEXT("Living player receives preserved drop"), B->GetProgressionSet()->GetExp(), 4.f);
	return true;
}

#endif
