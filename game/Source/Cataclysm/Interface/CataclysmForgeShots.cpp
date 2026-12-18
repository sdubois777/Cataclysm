// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Cataclysm.h"
// Real-time steps, which run while the forge's screen pauses the game.
#include "Containers/Ticker.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Interface/CataclysmForgeWidget.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Misc/OutputDevice.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "TimerManager.h"
#include "UnrealClient.h"

/**
 * `Cataclysm.ForgeShots <seconds>`: DEVELOPMENT ONLY, never in a shipped build. Crafting slice 1, issue #2919: so the
 * crafting screen's five tabs can be photographed at 1920 by 1080 with nobody at the keyboard. That many seconds after
 * the command, it puts a helm with two affixes and four +1 upgrade stones in the player's bag, opens the forge's screen
 * and chooses the helm; then, two seconds apart, shows the Forge tab with its upgrade pressed once, so the preview and
 * the confirm's words show, then the Enchanter, the Jeweler, the Dismantle and the Learned tabs, capturing each a second after it
 * is shown. Each capture writes a "FORGE SHOT n" line saying the tab, its rows, how many are greyed, and the confirm's
 * words, so an image can be checked against what the screen says it shows. THE STEPS AFTER THE OPENING RUN ON THE
 * ENGINE'S REAL-TIME TICKER, not on world timers: the forge's screen pauses the game
 * (`ACataclysmPlayerController::IsAFullScreenOpen`), and a world timer does not run while it is paused, which is why the
 * first window's captures never came. It has no automated test: it is a camera,
 * and its captures are its check. A NAMED NAMESPACE: the module is a unity build.
 */
namespace CataclysmForgeShots
{
	void Show(TWeakObjectPtr<UWorld> WeakWorld, int32 TabIndex);
	void Capture(TWeakObjectPtr<UWorld> WeakWorld, int32 Number);

	UCataclysmForgeWidget* ScreenIn(UWorld* World)
	{
		ACataclysmPlayerController* Controller =
			World ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
		return Controller ? Controller->GetForgeScreen() : nullptr;
	}

	void Open(TWeakObjectPtr<UWorld> WeakWorld)
	{
		UWorld* World = WeakWorld.Get();
		ACataclysmPlayerController* Controller =
			World ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
		ACataclysmPlayerCharacter* Character = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
		UCataclysmInventoryComponent* Bag = Character ? Character->GetInventory() : nullptr;
		if (!Bag)
		{
			UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOTS: no player character with a bag, so nothing was opened"));
			return;
		}
		// THE AFFIX TESTS' HELM: flat evasion at tier 2 and flat armour at tier 4, residue 40. AT +0, so the four +1
		// stones below raise it: at +3 its upgrade asked for +4 stones and was refused, so the first window's Forge
		// shot showed a refusal rather than the confirm's words.
		FCataclysmItem Helm;
		Helm.Base = FName(TEXT("Head_Helm"));
		Helm.GearLevel = 0;
		Helm.Residue = 40.0f;
		const TCHAR* Rows[] = {TEXT("Stat_Flat_evasion"), TEXT("Stat_Flat_armor")};
		const int32 Tiers[] = {2, 4};
		for (int32 Index = 0; Index < 2; ++Index)
		{
			FCataclysmRolledAffix Affix;
			Affix.Affix = FName(Rows[Index]);
			Affix.Tier = Tiers[Index];
			Affix.Roll = 0.5f;
			Helm.Affixes.Add(Affix);
		}
		const int32 Cell = Bag->AddItem(Helm);
		Bag->AddMaterial(UCataclysmForge::StoneFor(1), 4);
		// THE MOCKS' GOLD, so the gold at the top right reads like theirs and the upgrade can be paid for.
		bool bIntoTheCharacter = false;
		UCataclysmGameInstance::AddGoldFor(World, 48250, bIntoTheCharacter);

		if (ScreenIn(World) == nullptr || !ScreenIn(World)->IsInViewport())
		{
			Controller->ToggleForge();
		}
		UCataclysmForgeWidget* Screen = ScreenIn(World);
		if (!Screen)
		{
			UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOTS: the forge's screen did not open"));
			return;
		}
		Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
		UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOTS: the helm is in cell %d and chosen: %s"), Cell,
			   Screen->HasChosen() ? TEXT("yes") : TEXT("no"));

		// EACH TAB SHOWN, THEN CAPTURED A SECOND LATER, two seconds apart, in real seconds.
		const int32 Count = UCataclysmForgeLayout::CraftTabs().Num();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FTSTicker::GetCoreTicker().AddTicker(
				FTickerDelegate::CreateLambda([WeakWorld, Index](float)
				{
					Show(WeakWorld, Index);
					return false;
				}),
				1.0f + 2.0f * Index);
			FTSTicker::GetCoreTicker().AddTicker(
				FTickerDelegate::CreateLambda([WeakWorld, Index](float)
				{
					Capture(WeakWorld, Index + 1);
					return false;
				}),
				2.0f + 2.0f * Index);
		}
	}

	void Show(TWeakObjectPtr<UWorld> WeakWorld, int32 TabIndex)
	{
		UCataclysmForgeWidget* Screen = ScreenIn(WeakWorld.Get());
		const TArray<ECataclysmCraftTab> Tabs = UCataclysmForgeLayout::CraftTabs();
		if (!Screen || !Tabs.IsValidIndex(TabIndex))
		{
			return;
		}
		Screen->SelectTabForTests(Tabs[TabIndex]);
		// THE FORGE TAB WITH ITS UPGRADE PRESSED ONCE, so the preview and the confirm's words show.
		if (Tabs[TabIndex] == ECataclysmCraftTab::Forge)
		{
			Screen->ClickUpgradeForTests();
		}
	}

	void Capture(TWeakObjectPtr<UWorld> WeakWorld, int32 Number)
	{
		UCataclysmForgeWidget* Screen = ScreenIn(WeakWorld.Get());
		if (!Screen)
		{
			return;
		}
		FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);
		int32 Greyed = 0;
		int32 Actions = 0;
		for (const FCataclysmCraftRow& Row : Screen->RowsShown())
		{
			Greyed += !Row.bHeading && !Row.bAvailable ? 1 : 0;
			Actions += !Row.bHeading && Row.bAvailable ? 1 : 0;
		}
		UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOT %d: tab %s, %d rows, %d actions, %d greyed; confirm '%s'; message '%s'"),
			   Number, *UCataclysmForgeLayout::TabName(Screen->Tab()), Screen->RowsShown().Num(), Actions, Greyed,
			   *Screen->ConfirmText(), *Screen->MessageText());
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmForgeShotsCommand(
	TEXT("Cataclysm.ForgeShots"),
	TEXT("DEVELOPMENT ONLY. That many seconds later, put a helm and upgrade stones in the bag, open the forge's screen, "
		 "then show and capture each of its tabs two seconds apart: Cataclysm.ForgeShots 8. Each capture logs a FORGE SHOT "
		 "line."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			const float Start = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.0f;
			if (!World || Start <= 0.0f)
			{
				Ar.Logf(TEXT("Cataclysm.ForgeShots takes seconds above nought. Nothing was set."));
				return;
			}
			const TWeakObjectPtr<UWorld> WeakWorld(World);
			FTimerHandle Opening;
			World->GetTimerManager().SetTimer(Opening, FTimerDelegate::CreateStatic(&CataclysmForgeShots::Open, WeakWorld),
											  Start, false);
			Ar.Logf(TEXT("Forge shots: the screen opens at %.1f s; %d capture(s) follow it in real seconds."), Start,
					UCataclysmForgeLayout::CraftTabs().Num());
		}));

#endif // !UE_BUILD_SHIPPING
