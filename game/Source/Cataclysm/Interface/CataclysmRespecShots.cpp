// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Cataclysm.h"
// Real-time steps, which run while a full screen pauses the game.
#include "Containers/Ticker.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmCharacterSheetWidget.h"
#include "Interface/CataclysmEmpireTreeWidget.h"
#include "Interface/CataclysmPassiveTreeWidget.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmItem.h"
#include "Misc/OutputDevice.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

/**
 * `Cataclysm.RespecShots <seconds>`: DEVELOPMENT ONLY, never in a shipped build. 2026-12-21: so the Respec buttons of the
 * passive tree screen and the character sheet can be photographed with nobody at the keyboard, as `Cataclysm.MerchantShots`
 * does for the merchant. That many seconds after the command it makes the character level 30, spends ten class passive
 * points and ten attribute points, begins a run if none is being played and makes one of its dungeons due in three days.
 * Then, for each screen, it opens it and captures the button at rest, after the first press, and after the second, and last
 * the empire tree's screen once, and the Shadow's and the Necromancer's trees with an option of each capstone taken, whose
 * names stand at the panel's left edge. Then Auto-Loot (2026-12-30): its two options in the empire tree's list, the one chosen
 * marked there, and the line on screen after forty hidden pieces were dismantled. Each
 * capture writes a "RESPEC SHOT n" line with the button's words and the screen's. It has no automated test: it is a
 * camera, and its captures are its check. IT SPENDS AND RESPECS FOR REAL, so use it in `L_Sandbox`, which saves nothing.
 */
namespace CataclysmRespecShots
{
	ACataclysmPlayerController* ControllerIn(const TWeakObjectPtr<UWorld>& World)
	{
		return World.IsValid() ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	}

	/** The one screen of its class standing in the world's viewport, or null. */
	template <typename TScreen>
	TScreen* ScreenIn(const TWeakObjectPtr<UWorld>& World)
	{
		for (TObjectIterator<TScreen> It; It; ++It)
		{
			if (World.IsValid() && It->GetWorld() == World.Get() && It->IsInViewport())
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** Runs a step that many real seconds from now, once. */
	void After(float Seconds, TFunction<void()> Step)
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Step](float)
		{
			Step();
			return false;
		}), Seconds);
	}

	FString Words(const FText& Text) { return Text.ToString(); }
	FString Words(const FString& Text) { return Text; }

	/** Three captures of one screen's button, two seconds apart, from `At` on: at rest, pressed once, pressed twice. */
	template <typename TScreen>
	void Photograph(TWeakObjectPtr<UWorld> World, float At, int32 FirstNumber)
	{
		for (int32 Press = 0; Press < 3; ++Press)
		{
			After(At + 2.0f * Press, [World, Press]()
			{
				TScreen* Screen = ScreenIn<TScreen>(World);
				if (Screen && Press > 0)
				{
					Screen->PressRespec();
				}
			});
			After(At + 2.0f * Press + 1.0f, [World, Number = FirstNumber + Press]()
			{
				const TScreen* Screen = ScreenIn<TScreen>(World);
				if (!Screen)
				{
					UE_LOG(LogCataclysm, Log, TEXT("RESPEC SHOT %d: the screen is not open, so nothing was captured"), Number);
					return;
				}
				FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);
				UE_LOG(LogCataclysm, Log, TEXT("RESPEC SHOT %d: the button says '%s'; the screen says '%s'"), Number,
					   *Words(Screen->RespecText()), *Words(Screen->RefusalText()));
			});
		}
	}

	void Begin(TWeakObjectPtr<UWorld> World)
	{
		ACataclysmPlayerController* Controller = ControllerIn(World);
		ACataclysmPlayerState* State = Controller ? Controller->GetPlayerState<ACataclysmPlayerState>() : nullptr;
		UCataclysmEmpireRun* Run =
			State ? UCataclysmGameInstance::EmpireRunFor(World.Get(), /*bStartIfNone*/ true) : nullptr;
		if (!Run || !Run->Clock)
		{
			UE_LOG(LogCataclysm, Log, TEXT("RESPEC SHOTS: no player state or no run, so nothing was opened"));
			return;
		}

		State->SetLevelAndExperience(30, 0);
		FString Reason;
		for (const TCHAR* Node : { TEXT("Masochist_basic_spine_000"), TEXT("Masochist_basic_spine_001"),
								   TEXT("Masochist_basic_spine_002"), TEXT("Masochist_basic_spine_003") })
		{
			while (State->GetPassiveAllocation().Total() < 10 && State->SpendPassivePoint(FName(Node), Reason))
			{
			}
		}
		State->SpendAttributePoints(TEXT("vitality"), 6, Reason);
		State->SpendAttributePoints(TEXT("ferocity"), 4, Reason);

		// ONE DUNGEON DUE INSIDE EACH RESPEC'S DAYS, so the first press has one to name.
		for (int32 Index = 0; Index < Run->Clock->Timers.Num(); ++Index)
		{
			Run->Clock->Timers[Index].DaysUntilResolve = Index == 0 ? 3.0f : Index == 1 ? 8.0f : 60.0f;
		}
		UE_LOG(LogCataclysm, Log, TEXT("RESPEC SHOTS: %d passive and %d attribute points spent, day %d, %d dungeon timers"),
			   State->GetPassiveAllocation().Total(), State->GetSpentAttributePoints().Total(), Run->Day(),
			   Run->Clock->Timers.Num());

		Controller->TogglePassiveTree();
		Photograph<UCataclysmPassiveTreeWidget>(World, /*At*/ 1.0f, /*FirstNumber*/ 1);
		After(7.5f, [World]()
		{
			if (ACataclysmPlayerController* Still = ControllerIn(World))
			{
				Still->TogglePassiveTree(); // Closes it.
				Still->ToggleCharacterSheet();
			}
		});
		Photograph<UCataclysmCharacterSheetWidget>(World, /*At*/ 8.5f, /*FirstNumber*/ 4);
		// AND THE EMPIRE TREE ONCE, whose Respec is not pressed here, for the words beside it (issue #1080).
		After(15.0f, [World]()
		{
			if (ACataclysmPlayerController* Still = ControllerIn(World))
			{
				Still->ToggleCharacterSheet(); // Closes it.
				Still->ToggleEmpireTree();
			}
		});
		After(17.0f, []()
		{
			FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);
			UE_LOG(LogCataclysm, Log, TEXT("RESPEC SHOT 7: the empire tree"));
		});
		// AND THE TWO CLASS TREES WHOSE CAPSTONES STAND IN THE LEFTMOST COLUMN, each with an option taken: is a name cut off?
		After(19.0f, [World]()
		{
			ACataclysmPlayerController* Still = ControllerIn(World);
			ACataclysmPlayerState* Theirs = Still ? Still->GetPlayerState<ACataclysmPlayerState>() : nullptr;
			if (!Theirs)
			{
				return;
			}
			FCataclysmPassiveAllocation Taken;
			for (const TCHAR* Tree : { TEXT("Shadow"), TEXT("Necromancer") })
			{
				for (const int32 At : { 25, 50, 100, 200 })
				{
					const FName Capstone(*FString::Printf(TEXT("%s_capstone_%d"), Tree, At));
					Taken.Add(Capstone, 1);
					Taken.SetChosenOption(Capstone, FCString::Strcmp(Tree, TEXT("Shadow")) == 0 ? 2 : 3);
				}
			}
			Theirs->SetPassiveAllocation(Taken, TArray<FName>());
			Still->ToggleEmpireTree(); // Closes it.
			Still->TogglePassiveTree();
		});
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const TCHAR* const Tree = Index == 0 ? TEXT("Shadow") : TEXT("Necromancer");
			After(20.0f + 3.0f * Index, [World, Tree]()
			{
				if (UCataclysmPassiveTreeWidget* Screen = ScreenIn<UCataclysmPassiveTreeWidget>(World))
				{
					Screen->ShowTree(Tree);
				}
			});
			After(22.0f + 3.0f * Index, [World, Tree, Index]()
			{
				const UCataclysmPassiveTreeWidget* Screen = ScreenIn<UCataclysmPassiveTreeWidget>(World);
				FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);
				UE_LOG(LogCataclysm, Log, TEXT("RESPEC SHOT %d: %s"), 8 + Index,
					   Screen ? *Words(Screen->TreeText()) : TEXT("the screen is not open"));
			});
		}
		// AND AUTO-LOOT: bought by a click, which asks what it does; then Auto-Shatter chosen; then at work on forty drops.
		After(26.0f, [World]()
		{
			ACataclysmPlayerController* Still = ControllerIn(World);
			FCataclysmHeldEmpireTree Held;
			if (!Still || !UCataclysmGameInstance::EmpireTreeHeldBy(World.Get(), Held))
			{
				return;
			}
			*Held.Bank += 1.0;
			Held.Allocation->Add(TEXT("basic_expl_t3d"), 10);
			Still->TogglePassiveTree(); // Closes it.
			Still->ToggleEmpireTree();
			if (UCataclysmEmpireTreeWidget* Screen = ScreenIn<UCataclysmEmpireTreeWidget>(World))
			{
				Screen->ShowBranch(TEXT("Explorer"));
				Screen->TouchNode(TEXT("keystone_0000002u"));
			}
		});
		for (int32 Index = 0; Index < 2; ++Index)
		{
			After(28.0f + 3.0f * Index, [World, Index]()
			{
				const UCataclysmEmpireTreeWidget* Screen = ScreenIn<UCataclysmEmpireTreeWidget>(World);
				FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);
				UE_LOG(LogCataclysm, Log, TEXT("RESPEC SHOT %d: Auto-Loot, %s"), 10 + Index,
					   Screen ? *Words(Screen->RefusalText()) : TEXT("the screen is not open"));
			});
		}
		After(30.0f, [World]()
		{
			UCataclysmEmpireTreeWidget* Screen = ScreenIn<UCataclysmEmpireTreeWidget>(World);
			const TArray<FName> Listed = Screen ? Screen->ListValues() : TArray<FName>();
			if (Listed.IsValidIndex(1))
			{
				Screen->PressListEntry(Listed[1]);
			}
		});
		After(33.0f, [World]()
		{
			ACataclysmPlayerController* Still = ControllerIn(World);
			UCataclysmGameInstance* Instance = UCataclysmGameInstance::In(World.Get());
			if (!Still || !Instance)
			{
				return;
			}
			Still->ToggleEmpireTree(); // Closes it.
			// A FILTER THAT HIDES ALL OF THESE, for this session: the player's own file is not written.
			Instance->LootFilterPreferences().Active = TEXT("Strict");
			FRandomStream Stream(2846);
			UCataclysmDropSpawner::SpawnDropsFor(World.Get(), 0, 0.0f, 0.0f, FVector::ZeroVector, Stream, false, false,
												 /*GearCountGiven=*/40, 0, 0.0f, ECataclysmRarity::Quality, 1.0f, false, 1.0f,
												 ECataclysmRarity::Quality);
		});
		After(34.0f, []()
		{
			FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);
			UE_LOG(LogCataclysm, Log, TEXT("RESPEC SHOT 12: the line of forty hidden pieces dismantled"));
		});
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmRespecShotsCommand(
	TEXT("Cataclysm.RespecShots"),
	TEXT("DEVELOPMENT ONLY. That many seconds later, spend class passive and attribute points and capture the Respec "
		 "button of the passive tree screen and then of the character sheet, at rest, asked and done; then the empire "
		 "tree, two class trees, and Auto-Loot's choice and its line: "
		 "Cataclysm.RespecShots 8. Each capture logs a RESPEC SHOT line."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			const float Start = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.0f;
			if (!World || Start <= 0.0f)
			{
				Ar.Logf(TEXT("Cataclysm.RespecShots takes seconds above nought. Nothing was set."));
				return;
			}
			FTimerHandle Opening;
			World->GetTimerManager().SetTimer(
				Opening, FTimerDelegate::CreateStatic(&CataclysmRespecShots::Begin, TWeakObjectPtr<UWorld>(World)), Start,
				false);
			Ar.Logf(TEXT("Respec shots: the first screen opens at %.1f s; 12 captures follow it in 35 real seconds."), Start);
		}));

#endif // !UE_BUILD_SHIPPING
