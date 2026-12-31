#include "Spawning/TFDBattleStartTrigger.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystem/TFDGameplayTags.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/SpectatorPawn.h"
#include "TFDCloneGameMode.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogTFDBattleTrigger, Log, All);

ATFDBattleStartTrigger::ATFDBattleStartTrigger()
{
	PrimaryActorTick.bCanEverTick = false;
	TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
	SetRootComponent(TriggerBox);
	TriggerBox->InitBoxExtent(FVector(200.f, 200.f, 150.f));
	TriggerBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerBox->SetCollisionObjectType(ECC_WorldDynamic);
	TriggerBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TriggerBox->SetGenerateOverlapEvents(true);
	TriggerBox->SetCanEverAffectNavigation(false);
	TriggerBox->SetHiddenInGame(true);
}

void ATFDBattleStartTrigger::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority() || GetNetMode() == NM_Client)
	{
		DisableTrigger();
		return;
	}
	TriggerBox->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::HandleBeginOverlap);
	// 영역 안에서 시작하거나, 진입 후 늦게 Possess되는 플레이어도 확인합니다.
	GetWorldTimerManager().SetTimer(ReadinessTimer, this, &ThisClass::CheckOverlappingPlayers, 0.25f, true);
}

void ATFDBattleStartTrigger::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bFinished = true;
	GetWorldTimerManager().ClearTimer(ReadinessTimer);
	TriggerBox->OnComponentBeginOverlap.RemoveDynamic(this, &ThisClass::HandleBeginOverlap);
	Super::EndPlay(EndPlayReason);
}

void ATFDBattleStartTrigger::DisableTrigger()
{
	bFinished = true;
	GetWorldTimerManager().ClearTimer(ReadinessTimer);
	TriggerBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ATFDBattleStartTrigger::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	TryStartForPlayer(Cast<APawn>(OtherActor));
}

void ATFDBattleStartTrigger::CheckOverlappingPlayers()
{
	if (bFinished)
	{
		return;
	}
	// 다른 트리거/콘솔에서 이미 시작한 전투는 다시 시작하지 않습니다.
	const ATFDCloneGameMode* GameMode = GetWorld()->GetAuthGameMode<ATFDCloneGameMode>();
	if (GameMode && GameMode->GetBattleState() != ETFDBattleState::Waiting)
	{
		DisableTrigger();
		return;
	}
	TArray<AActor*> OverlappingPlayers;
	TriggerBox->GetOverlappingActors(OverlappingPlayers, APawn::StaticClass());
	for (AActor* Actor : OverlappingPlayers)
	{
		TryStartForPlayer(Cast<APawn>(Actor));
		if (bFinished)
		{
			break;
		}
	}
}

void ATFDBattleStartTrigger::TryStartForPlayer(APawn* Pawn)
{
	if (bFinished || !HasActorBegunPlay() || !GetWorld()->HasBegunPlay()
		|| !HasAuthority() || GetNetMode() == NM_Client
		|| !IsValid(Pawn) || Pawn->IsActorBeingDestroyed() || !Pawn->IsPlayerControlled()
		|| Pawn->IsA<ASpectatorPawn>())
	{
		return;
	}
	const APlayerController* Controller = Cast<APlayerController>(Pawn->GetController());
	const APlayerState* PlayerState = Pawn->GetPlayerState();
	if (!IsValid(Controller) || Controller->IsInState(NAME_Spectating)
		|| (PlayerState && (PlayerState->IsSpectator() || PlayerState->IsOnlyASpectator())))
	{
		return;
	}
	const IAbilitySystemInterface* AbilityOwner = Cast<IAbilitySystemInterface>(Pawn);
	const UAbilitySystemComponent* ASC = AbilityOwner ? AbilityOwner->GetAbilitySystemComponent() : nullptr;
	if (ASC && ASC->HasMatchingGameplayTag(TFDGameplayTags::State_Dead))
	{
		return;
	}
	ATFDCloneGameMode* GameMode = GetWorld()->GetAuthGameMode<ATFDCloneGameMode>();
	if (!GameMode)
	{
		DisableTrigger();
		UE_LOG(LogTFDBattleTrigger, Warning, TEXT("%s disabled: the map GameMode must derive from TFDCloneGameMode (e.g. BP_ThirdPersonGameMode)."), *GetName());
		return;
	}
	if (!GameMode->HasActorBegunPlay())
	{
		return; // 다음 확인 주기까지 기다립니다.
	}
	// 시작 중 이벤트 재진입이나 여러 플레이어의 동시 진입에 의한 중복을 막습니다.
	DisableTrigger();
	if (GameMode->GetBattleState() != ETFDBattleState::Waiting)
	{
		return;
	}
	if (GameMode->StartBattle())
	{
		UE_LOG(LogTFDBattleTrigger, Log, TEXT("%s started the battle for %s."), *GetName(), *GetNameSafe(Pawn));
	}
	else
	{
		UE_LOG(LogTFDBattleTrigger, Warning, TEXT("%s failed to start; trigger disabled to avoid repeated attempts. Check LogTFDBattle / LogTFDSpawning, fix setup and restart PIE."), *GetName());
	}
}
