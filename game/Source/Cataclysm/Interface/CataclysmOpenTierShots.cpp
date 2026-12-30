// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Cataclysm.h"
// Real-time steps, which run while a full screen pauses the game.
#include "Containers/Ticker.h"
#include "Data/CataclysmDataRows.h"
#include "Data/CataclysmHeldTable.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmEmpireTreeLayout.h"
#include "Interface/CataclysmEmpireTreeWidget.h"
#include "Misc/OutputDevice.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

/**
 * `Cataclysm.OpenTierShots <seconds>`: DEVELOPMENT ONLY, never in a shipped build. 2026-12-30: so what opens with a run's tier can be
 * looked at with nobody at the keyboard, as `Cataclysm.RespecShots` does for the respecs. That many seconds after the command it gives
 * the character 900,000 gold and one point in two of every three nodes of the empire tree, and then, for a fresh run in each of the
 * tiers 1 to 4: the whole tree, its Explorer branch, and the screen of city 0 with one upgrade built. Each capture writes an
 * "OPEN TIER SHOT n" line. It has no automated test: it is a camera, and its captures are its check. IT THROWS AWAY THE RUN IN PROGRESS
 * AND SPENDS GOLD, so use it in `L_Sandbox`, which saves nothing.
 */
namespace CataclysmOpenTierShots
{
	constexpr float SecondsATier = 11.0f;

	/** Runs a step that many real seconds from now, once. */
	void After(float Seconds, TFunction<void()> Step)
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Step](float)
		{
			Step();
			return false;
		}), Seconds);
	}

	ACataclysmPlayerController* ControllerIn(const TWeakObjectPtr<UWorld>& World)
	{
		return World.IsValid() ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	}

	void Capture(float At, int32 Number, const FString& What)
	{
		After(At, [Number, What]()
		{
			FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);
			UE_LOG(LogCataclysm, Log, TEXT("OPEN TIER SHOT %d: %s"), Number, *What);
		});
	}

	/** The open empire tree screen shows this view. */
	void ShowTheView(TWeakObjectPtr<UWorld> World, const FString& View)
	{
		for (TObjectIterator<UCataclysmEmpireTreeWidget> It; It; ++It)
		{
			if (World.IsValid() && It->GetWorld() == World.Get() && It->IsInViewport())
			{
				It->ShowBranch(View);
			}
		}
	}

	void Begin(TWeakObjectPtr<UWorld> World)
	{
		FCataclysmHeldEmpireTree Held;
		bool bIntoTheCharacter = false;
		const UDataTable* Nodes = CataclysmHeldTable::Load(TEXT("/Game/Data/DT_EmpireTreeNodes.DT_EmpireTreeNodes"));
		if (!ControllerIn(World) || !Nodes || !UCataclysmGameInstance::EmpireTreeHeldBy(World.Get(), Held) ||
			!UCataclysmGameInstance::AddGoldFor(World.Get(), 900000, bIntoTheCharacter))
		{
			UE_LOG(LogCataclysm, Log, TEXT("OPEN TIER SHOTS: no player, no tree or no gold, so nothing was opened"));
			return;
		}
		int32 At = 0;
		for (const FName Node : Nodes->GetRowNames())
		{
			if (++At % 3 != 0)
			{
				Held.Allocation->Add(Node, 1);
			}
		}
		for (int32 Tier = 1; Tier <= 4; ++Tier)
		{
			const float From = SecondsATier * (Tier - 1);
			const int32 First = 3 * (Tier - 1) + 1;
			After(0.1f + From, [World, Tier]()
			{
				UCataclysmGameInstance* Instance = UCataclysmGameInstance::In(World.Get());
				ACataclysmPlayerController* Still = ControllerIn(World);
				if (Instance && Still)
				{
					Instance->BeginEmpireRun(/*Seed=*/5, ECataclysmSurgeMode::Static, 0, Tier);
					GEngine->Exec(World.Get(), TEXT("Cataclysm.BuyCityUpgrade 0 Architect_Increase_max_defense_by_20"));
					GEngine->Exec(World.Get(), TEXT("Cataclysm.EmpireAdvance 7"));
					Still->ToggleEmpireTree();
				}
			});
			// THE SCREEN KEEPS THE VIEW IT WAS CLOSED WITH, which is the Explorer branch from the second tier on.
			After(1.0f + From, [World]() { ShowTheView(World, UCataclysmEmpireTreeLayout::WholeTreeView); });
			Capture(2.5f + From, First, FString::Printf(TEXT("the whole tree in a run of tier %d"), Tier));
			After(3.5f + From, [World]() { ShowTheView(World, TEXT("Explorer")); });
			Capture(5.5f + From, First + 1, FString::Printf(TEXT("the Explorer branch in a run of tier %d"), Tier));
			After(6.5f + From, [World]()
			{
				if (ACataclysmPlayerController* Still = ControllerIn(World))
				{
					Still->ToggleEmpireTree(); // Closes it.
					Still->ToggleCityScreen(0);
				}
			});
			Capture(8.5f + From, First + 2, FString::Printf(TEXT("city 0 in a run of tier %d"), Tier));
			After(9.5f + From, [World]()
			{
				if (ACataclysmPlayerController* Still = ControllerIn(World))
				{
					Still->ToggleCityScreen(0); // Closes it.
				}
			});
		}
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmOpenTierShotsCommand(
	TEXT("Cataclysm.OpenTierShots"),
	TEXT("DEVELOPMENT ONLY. That many seconds later, give gold and empire tree points and capture the empire tree and a city's "
		 "screen in a fresh run of each of the tiers 1 to 4: Cataclysm.OpenTierShots 8. It throws away the run in progress. Each "
		 "capture logs an OPEN TIER SHOT line."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			const float Start = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.0f;
			if (!World || Start <= 0.0f)
			{
				Ar.Logf(TEXT("Cataclysm.OpenTierShots takes seconds above nought. Nothing was set."));
				return;
			}
			FTimerHandle Opening;
			World->GetTimerManager().SetTimer(
				Opening, FTimerDelegate::CreateStatic(&CataclysmOpenTierShots::Begin, TWeakObjectPtr<UWorld>(World)), Start, false);
			Ar.Logf(TEXT("Open tier shots: the first screen opens at %.1f s; 12 captures follow it in 44 real seconds."), Start);
		}));

#endif // !UE_BUILD_SHIPPING
