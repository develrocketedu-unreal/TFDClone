#if WITH_EDITOR

#include "Progression/ExperienceOrb/TFDExperienceOrbManager.h"
#include "Progression/ExperienceOrb/TFDExperienceOrbRegion.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

/** 에디터 플레이용. 생성 기록은 명령을 실행한 월드의 매니저에만 남긴다. */
struct FTFDExperienceOrbPreview
{
	static UTFDExperienceOrbManager* GetServerManager(UWorld* World, FOutputDevice& Out)
	{
		UTFDExperienceOrbManager* Manager = World ? World->GetSubsystem<UTFDExperienceOrbManager>() : nullptr;
		if (!Manager || !Manager->CanModifyOrbs())
		{
			Out.Log(TEXT("[ExperienceOrb] Only the server or Standalone can change the preview."));
			return nullptr;
		}
		return Manager;
	}

	static void PrintStatus(UTFDExperienceOrbManager& Manager, FOutputDevice& Out)
	{
		UWorld* World = Manager.GetWorld();
		const ENetMode Mode = World->GetNetMode();
		TSet<FIntPoint> ReceivedRegions;
		int32 Actors = 0;
		int32 Instances = 0;
		int32 ReplicatedItems = 0;
		// 클라이언트의 매니저에는 원본과 서버 측 페이지 목록이 없다. 조회할 때만 월드에서 센다.
		for (TActorIterator<ATFDExperienceOrbRegion> It(World); It; ++It)
		{
			++Actors;
			Instances += It->GetOrbInstanceCount();
			ReplicatedItems += It->GetReplicatedOrbs().Num();
			FIntPoint Key;
			if (Mode == NM_Client && It->GetReplicatedOrbs().Num() > 0 && Manager.TryGetRegionKey(It->GetActorLocation(), Key))
			{
				ReceivedRegions.Add(Key);
			}
		}
		if (Mode == NM_Client)
		{
			Out.Logf(TEXT("[ExperienceOrb] NetMode=Client | Received Regions=%d | Region Actors=%d | Replicated Items=%d | ISM Instances=%d"),
				ReceivedRegions.Num(), Actors, ReplicatedItems, Instances);
			return;
		}

		int32 Total = 0;
		for (const auto& Pair : Manager.Regions)
		{
			Total += Pair.Value.Orbs.Num();
		}
		const TCHAR* ModeName = Mode == NM_ListenServer ? TEXT("ListenServer") :
			Mode == NM_DedicatedServer ? TEXT("DedicatedServer") : TEXT("Standalone");
		Out.Logf(TEXT("[ExperienceOrb] NetMode=%s | Total Orbs=%d | Active Regions=%d | Region Actors=%d | Replicated Items=%d | ISM Instances=%d"),
			ModeName, Total, Manager.GetNumRegions(), Actors, ReplicatedItems, Instances);
	}

	static void RemovePreview(UTFDExperienceOrbManager& Manager, int32 Count = MAX_int32)
	{
		while (Count-- > 0 && !Manager.PreviewHandles.IsEmpty())
		{
			Manager.RemoveOrb(Manager.PreviewHandles.Pop(EAllowShrinking::No));
		}
	}

	static bool ParseCount(const FString& Arg, int32& Count)
	{
		return Arg.Len() <= 5 && LexTryParseString(Count, *Arg)
			&& Count >= 1 && Count <= 10000 && FString::FromInt(Count) == Arg;
	}

	static void Preview(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		UTFDExperienceOrbManager* Manager = GetServerManager(World, Out);
		if (!Manager)
		{
			return;
		}

		int32 Count = 0;
		const bool bDense = Args.Num() == 2 && Args[1].Equals(TEXT("dense"), ESearchCase::IgnoreCase);
		if ((!bDense && Args.Num() != 1) || !ParseCount(Args[0], Count))
		{
			Out.Log(TEXT("Usage: tfd.Orb.Preview <1-10000> [dense]"));
			return;
		}

		const APlayerController* Player = World->IsNetMode(NM_DedicatedServer) ?
			World->GetFirstPlayerController() : GEngine->GetFirstLocalPlayerController(World);
		const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		if (!IsValid(Pawn))
		{
			Out.Log(TEXT("[ExperienceOrb] A player pawn is required."));
			return;
		}

		const int32 Columns = FMath::CeilToInt(FMath::Sqrt(static_cast<float>(Count)));
		FVector ViewLocation;
		FRotator ViewRotation;
		Player->GetPlayerViewPoint(ViewLocation, ViewRotation);
		const FVector Forward = FRotator(0, ViewRotation.Yaw, 0).Vector();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
		FVector Origin = Pawn->GetActorLocation() + Forward * 150.0;
		double Spacing = 75.0;
		if (bDense)
		{
			// 한 영역 안에 배치해 1,024개 경계에서의 분할을 검증한다.
			FIntPoint Key;
			if (!Manager->TryGetRegionKey(Origin, Key))
			{
				return;
			}
			Spacing = Manager->GetRegionSize() / Columns;
			Origin = Manager->GetRegionCenter(Key, Origin.Z) - FVector(Columns - 1, Columns - 1, 0) * (0.5 * Spacing);
		}

		// 새 요청은 이전 미리보기만 교체한다. 일반 드롭과 기존 맵 배치 액터는 유지한다.
		RemovePreview(*Manager);
		Manager->PreviewHandles.Reserve(Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const int32 Row = Index / Columns;
			const double Column = Index % Columns - 0.5 * (Columns - 1);
			const FVector Offset = bDense ? FVector(Row, Index % Columns, 0) : Forward * Row + Right * Column;
			const FVector Location = Origin + Offset * Spacing;
			const FTFDExperienceOrbHandle Handle = Manager->SpawnOrb(Location, 5.f);
			if (Handle.IsSet())
			{
				Manager->PreviewHandles.Add(Handle);
			}
		}
		PrintStatus(*Manager, Out);
	}

	static void Clear(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (UTFDExperienceOrbManager* Manager = GetServerManager(World, Out))
		{
			int32 Count = MAX_int32;
			if (Args.Num() > 1 || (Args.Num() == 1 && !ParseCount(Args[0], Count)))
			{
				Out.Log(TEXT("Usage: tfd.Orb.ClearPreview [1-10000]"));
				return;
			}
			RemovePreview(*Manager, Count);
			PrintStatus(*Manager, Out);
		}
	}

	static void Status(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (UTFDExperienceOrbManager* Manager = World ? World->GetSubsystem<UTFDExperienceOrbManager>() : nullptr)
		{
			PrintStatus(*Manager, Out);
		}
	}
};

namespace
{
	FAutoConsoleCommandWithWorldArgsAndOutputDevice OrbPreviewCommand(
		TEXT("tfd.Orb.Preview"), TEXT("Replace server preview. Usage: tfd.Orb.Preview <1-10000> [dense]"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&FTFDExperienceOrbPreview::Preview));
	FAutoConsoleCommandWithWorldArgsAndOutputDevice OrbClearPreviewCommand(
		TEXT("tfd.Orb.ClearPreview"), TEXT("Remove server preview orbs. Usage: tfd.Orb.ClearPreview [count]"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&FTFDExperienceOrbPreview::Clear));
	FAutoConsoleCommandWithWorldArgsAndOutputDevice OrbStatusCommand(
		TEXT("tfd.Orb.Status"), TEXT("Count manager drops, occupied regions, region actors and ISM instances."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&FTFDExperienceOrbPreview::Status));
}

#endif
