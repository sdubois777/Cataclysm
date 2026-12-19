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
#include "Interface/CataclysmMerchantLayout.h"
#include "Interface/CataclysmMerchantWidget.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Misc/OutputDevice.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "TimerManager.h"
#include "UnrealClient.h"

/**
 * `Cataclysm.ForgeShots <seconds>`: DEVELOPMENT ONLY, never in a shipped build. Crafting slice 1, issue #2919, widened
 * by the forge's mock comparison of 2026-12-18: so the crafting screen can be photographed at 1920 by 1080 with nobody at
 * the keyboard. That many seconds after the command it puts in the player's bag a CARRIED helm that fills every row of
 * the Dismantle tab -- three affixes (flat evasion at tier 2, flat armour at tier 4, flat retaliation at tier 3), one
 * enchantment and a socket holding a gem -- and four +1 upgrade stones; it teaches the character flat evasion at tier 1
 * and flat armour at tier 5, so IT TEACHES reads a rise, a known tier and, for retaliation, a new one, and flat energy
 * shield regeneration and increased agility, two the helm can take, for the add-an-affix list. THE LEARNING IS REAL, as
 * the gold below is: `UCataclysmGameInstance::LearnAffixTierFor` raises the playing character's record (its own if Solo
 * Self-Found, else its account's), and only raises, so a character that already knows more shows other words; the
 * shots log what they show. Then it opens the forge's screen, chooses the helm and, two seconds apart, shows and a second
 * later captures, in this order:
 *   1. the Forge tab with its upgrade pressed once, so the preview and the confirm's words show;
 *   2. the Enchanter, 3. the Jeweler, 4. the Dismantle tab, 5. the Learned tab with the Weapon slot chosen (the longest
 *      affix names), or Ring where Weapon is not listed;
 *   6. the Forge tab with the "Add a learned affix..." list open;
 *   7. the merchant's screen, after the forge's is closed (`ACataclysmPlayerController::ToggleMerchant`, which opens
 *      wherever the empire map opens, so no town or placed merchant is needed), on Sell with its first piece chosen.
 *      Only Sell: `Cataclysm.MerchantShots` captures all three of the merchant's tabs.
 * Captures 1 to 6 each write a "FORGE SHOT n" line saying the tab, its rows, how many are greyed and the confirm's and
 * the message's words; 4 adds a "FORGE SHOT 4 DISMANTLE" line with the view's lines, 5 a "FORGE SHOT 5 LEARNED" line
 * with the slot chosen, and 6 a "FORGE SHOT 6 ADD LIST" line counting its rows; 7 writes a "MERCHANT SHOT 7" line in
 * `Cataclysm.MerchantShots`' words. THE STEPS AFTER THE OPENING RUN ON THE ENGINE'S REAL-TIME TICKER, not on world
 * timers: the forge's screen pauses the game (`ACataclysmPlayerController::IsAFullScreenOpen`), and a world timer does
 * not run while it is paused, which is why the first window's captures never came. It has no automated test: it is a
 * camera, and its captures are its check. A NAMED NAMESPACE: the module is a unity build.
 */
namespace CataclysmForgeShots
{
	/** The shots after the five tabs': the add-an-affix list, then the merchant. */
	constexpr int32 AddListShot = 6;
	constexpr int32 MerchantShot = 7;

	void Show(TWeakObjectPtr<UWorld> WeakWorld, int32 TabIndex);
	void Capture(TWeakObjectPtr<UWorld> WeakWorld, int32 Number);
	void ShowAddList(TWeakObjectPtr<UWorld> WeakWorld);
	void OpenMerchant(TWeakObjectPtr<UWorld> WeakWorld);
	void CaptureMerchant(TWeakObjectPtr<UWorld> WeakWorld);

	ACataclysmPlayerController* ControllerIn(UWorld* World)
	{
		return World ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	}

	UCataclysmForgeWidget* ScreenIn(UWorld* World)
	{
		ACataclysmPlayerController* Controller = ControllerIn(World);
		return Controller ? Controller->GetForgeScreen() : nullptr;
	}

	/** `Step` once, `Seconds` real seconds from now. */
	void After(float Seconds, TFunction<void()> Step)
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Step](float)
		{
			Step();
			return false;
		}), Seconds);
	}

	void Open(TWeakObjectPtr<UWorld> WeakWorld)
	{
		UWorld* World = WeakWorld.Get();
		ACataclysmPlayerController* Controller = ControllerIn(World);
		ACataclysmPlayerCharacter* Character = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
		UCataclysmInventoryComponent* Bag = Character ? Character->GetInventory() : nullptr;
		if (!Bag)
		{
			UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOTS: no player character with a bag, so nothing was opened"));
			return;
		}
		// THE AFFIX TESTS' HELM AND A SUFFIX: flat evasion at tier 2, flat armour at tier 4 and flat retaliation at tier 3,
		// residue 40. AT +0, so the four +1 stones below raise it: at +3 its upgrade asked for +4 stones and was refused,
		// so the first window's Forge shot showed a refusal rather than the confirm's words.
		FCataclysmItem Helm;
		Helm.Base = FName(TEXT("Head_Helm"));
		Helm.GearLevel = 0;
		Helm.Residue = 40.0f;
		const TCHAR* Rows[] = {TEXT("Stat_Flat_evasion"), TEXT("Stat_Flat_armor"), TEXT("Stat_Flat_retaliation")};
		const int32 Tiers[] = {2, 4, 3};
		for (int32 Index = 0; Index < 3; ++Index)
		{
			FCataclysmRolledAffix Affix;
			Affix.Affix = FName(Rows[Index]);
			Affix.Tier = Tiers[Index];
			Affix.Roll = 0.5f;
			Helm.Affixes.Add(Affix);
		}
		// ONE ENCHANTMENT A HELM CAN TAKE, the dismantle tests' pair, and A SOCKET HOLDING A GEM, so the Dismantle tab's
		// "Gems returned", "Dismantling Dust" and enchantment lines all show.
		FCataclysmRolledEnchantment Pair;
		Pair.Positive = FName(TEXT("Positive_Gain_10_30_increased_health"));
		Pair.Negative = FName(TEXT("Negative_You_have_no_armor"));
		Helm.Enchantments = {Pair};
		Helm.EnchantmentCount = 1;
		FCataclysmSocket& Socket = Helm.Sockets.AddDefaulted_GetRef();
		Socket.Type = ECataclysmSocketType::Defense;
		Socket.Gem = FName(TEXT("Gem_Of_Life"));
		Socket.GemRarity = ECataclysmRarity::Superb;
		const int32 Cell = Bag->AddItem(Helm);
		Bag->AddMaterial(UCataclysmForge::StoneFor(1), 4);
		// THE MOCKS' GOLD, so the gold at the top right reads like theirs and the upgrade can be paid for.
		bool bIntoTheCharacter = false;
		UCataclysmGameInstance::AddGoldFor(World, 48250, bIntoTheCharacter);

		// WHAT THE CHARACTER HAS LEARNED: a rise (evasion 1 to 2), a known tier (armour 5), retaliation left unlearned for
		// "new", and two suffixes the helm can take for the add-an-affix list. Raises only; nothing is written here.
		const TPair<const TCHAR*, int32> Lessons[] = {
			{TEXT("Stat_Flat_evasion"), 1}, {TEXT("Stat_Flat_armor"), 5},
			{TEXT("Stat_Flat_energy_shield_regeneration"), 3}, {TEXT("Stat_Increased_agility"), 2}};
		for (const TPair<const TCHAR*, int32>& Lesson : Lessons)
		{
			bool bIntoTheAccount = false;
			const bool bLearned = UCataclysmGameInstance::LearnAffixTierFor(World, FName(Lesson.Key), Lesson.Value,
																			bIntoTheAccount);
			UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOTS: learned %s to tier %d: %s%s"), Lesson.Key, Lesson.Value,
				   bLearned ? TEXT("yes") : TEXT("no"), bIntoTheAccount ? TEXT(", into the account") : TEXT(""));
		}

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

		// EACH TAB SHOWN, THEN CAPTURED A SECOND LATER, two seconds apart, in real seconds; then the add-an-affix list;
		// then the merchant's screen.
		const int32 Count = UCataclysmForgeLayout::CraftTabs().Num();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			After(1.0f + 2.0f * Index, [WeakWorld, Index]() { Show(WeakWorld, Index); });
			After(2.0f + 2.0f * Index, [WeakWorld, Index]() { Capture(WeakWorld, Index + 1); });
		}
		After(1.0f + 2.0f * Count, [WeakWorld]() { ShowAddList(WeakWorld); });
		After(2.0f + 2.0f * Count, [WeakWorld]() { Capture(WeakWorld, AddListShot); });
		After(3.0f + 2.0f * Count, [WeakWorld]() { OpenMerchant(WeakWorld); });
		After(4.0f + 2.0f * Count, [WeakWorld]() { CaptureMerchant(WeakWorld); });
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
		// THE LEARNED TAB ON THE SLOT WITH THE LONGEST AFFIX NAMES, Weapon, or Ring where Weapon is not listed.
		if (Tabs[TabIndex] == ECataclysmCraftTab::Learned)
		{
			Screen->ClickPieceForTests(UCataclysmForgeLayout::LearnedSlotButtonNameFor(TEXT("Weapon")));
			if (Screen->LearnedSlot() != TEXT("Weapon"))
			{
				Screen->ClickPieceForTests(UCataclysmForgeLayout::LearnedSlotButtonNameFor(TEXT("Ring")));
			}
		}
	}

	void ShowAddList(TWeakObjectPtr<UWorld> WeakWorld)
	{
		UCataclysmForgeWidget* Screen = ScreenIn(WeakWorld.Get());
		if (!Screen)
		{
			return;
		}
		Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
		Screen->ClickAddAffixRowForTests();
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

		// WHAT THE NEW CHECKS NEED TO READ OFF THE IMAGE, on the shots that show it.
		if (Screen->Tab() == ECataclysmCraftTab::Dismantle)
		{
			TArray<FString> Lines;
			for (const FCataclysmCraftLine& Line : Screen->DismantleLinesShown())
			{
				Lines.Add(Line.Right.IsEmpty() ? Line.Left : Line.Left + TEXT(" = ") + Line.Right);
			}
			UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOT %d DISMANTLE: %d lines: %s"), Number, Lines.Num(),
				   *FString::Join(Lines, TEXT(" | ")));
		}
		else if (Screen->Tab() == ECataclysmCraftTab::Learned)
		{
			UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOT %d LEARNED: slot '%s', %d lines"), Number, *Screen->LearnedSlot(),
				   Screen->Card().Lines.Num());
		}
		else if (Number == AddListShot)
		{
			int32 Choosable = 0;
			int32 Unlearned = 0;
			for (const FCataclysmAddAffixChoice& Choice : Screen->AddAffixChoicesShown())
			{
				Choosable += Choice.bChoosable ? 1 : 0;
				Unlearned += Choice.Note == UCataclysmForgeLayout::LearnedNote() ? 1 : 0;
			}
			UE_LOG(LogCataclysm, Log,
				   TEXT("FORGE SHOT %d ADD LIST: open %s, %d affixes, %d choosable, %d unlearned, %d refused"), Number,
				   Screen->IsAddAffixListOpen() ? TEXT("yes") : TEXT("no"), Screen->AddAffixChoicesShown().Num(),
				   Choosable, Unlearned, Screen->AddAffixChoicesShown().Num() - Choosable - Unlearned);
		}
	}

	void OpenMerchant(TWeakObjectPtr<UWorld> WeakWorld)
	{
		ACataclysmPlayerController* Controller = ControllerIn(WeakWorld.Get());
		if (!Controller)
		{
			return;
		}
		// THE FORGE'S SCREEN CLOSED FIRST, then the merchant's opened the way the empire map's button opens it.
		if (Controller->IsForgeOpen())
		{
			Controller->ToggleForge();
		}
		if (!Controller->IsMerchantOpen())
		{
			Controller->ToggleMerchant();
		}
		// THE FIRST PIECE CHOSEN, so the capture shows a chosen piece's ground for the comparison to measure (2026-12-18):
		// run 4's shot had none, and `tools/compare_crafting_mocks.py` read the grey note under the list as one.
		UCataclysmMerchantWidget* Screen = Controller->IsMerchantOpen() ? Controller->GetMerchantScreen() : nullptr;
		if (Screen != nullptr)
		{
			Screen->Press(TEXT("Piece:0"));
		}
		UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOTS: the merchant's screen is open: %s"),
			   Controller->IsMerchantOpen() ? TEXT("yes") : TEXT("no"));
	}

	void CaptureMerchant(TWeakObjectPtr<UWorld> WeakWorld)
	{
		ACataclysmPlayerController* Controller = ControllerIn(WeakWorld.Get());
		UCataclysmMerchantWidget* Screen =
			Controller && Controller->IsMerchantOpen() ? Controller->GetMerchantScreen() : nullptr;
		if (!Screen)
		{
			UE_LOG(LogCataclysm, Log, TEXT("MERCHANT SHOT %d: the merchant's screen is not open, so nothing was captured"),
				   MerchantShot);
			return;
		}
		FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);
		// `Cataclysm.MerchantShots`' line, so one reader reads both.
		UE_LOG(LogCataclysm, Log,
			   TEXT("MERCHANT SHOT %d: tab %s, heading '%s', %d pieces, chosen %d; confirm '%s'; %d preview rows; "
					"message '%s'"),
			   MerchantShot, *UCataclysmMerchantLayout::TabName(Screen->Tab()), *Screen->ListHeadingText(),
			   Screen->Entries().Num(), Screen->ChosenIndex(), *Screen->ConfirmText(), Screen->Preview().Num(),
			   *Screen->MessageText());
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmForgeShotsCommand(
	TEXT("Cataclysm.ForgeShots"),
	TEXT("DEVELOPMENT ONLY. That many seconds later, put a helm and upgrade stones in the bag, teach four affixes, open the "
		 "forge's screen, then show and capture each of its tabs two seconds apart, the add-an-affix list, and the "
		 "merchant's screen: Cataclysm.ForgeShots 8. Each capture logs a FORGE SHOT or MERCHANT SHOT line."),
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
					CataclysmForgeShots::MerchantShot);
		}));

#endif // !UE_BUILD_SHIPPING
