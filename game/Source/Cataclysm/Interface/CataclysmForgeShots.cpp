// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Cataclysm.h"
// Real-time steps, which run while the forge's screen pauses the game.
#include "Components/EditableTextBox.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBox.h"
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
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "TimerManager.h"
#include "UnrealClient.h"

/**
 * `Cataclysm.ForgeShots <seconds>`: DEVELOPMENT ONLY, never in a shipped build. Crafting slice 1, issue #2919, widened
 * by the forge's mock comparison of 2026-12-18: so the crafting screen can be photographed at 1920 by 1080 with nobody at
 * the keyboard. That many seconds after the command it puts in the player's bag a CARRIED helm that fills every row of
 * the Dismantle tab -- three affixes (flat evasion at tier 2, flat armour at tier 4, flat retaliation at tier 3), one
 * enchantment, a Defense socket holding a gem and an empty Utility socket, for the Jeweler's socket view -- four +1
 * upgrade stones and one Of Maiming gem (Superb), a Utility gem for that socket; and a CARRIED sword with War and Death,
 * for the Enchanter's damage-type list, which a helm does not offer. It teaches the character flat evasion at tier 1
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
 *   THE PROGRESSIVE VIEWS (the owner, 2026-12-18; `7_forge_item.png`, `8_forge_affix.png`, `9_jeweler_socket.png`):
 *   7. the Forge tab's opening view, the list closed by the tab's press, its upgrade pressed once as the mock draws it;
 *   8. the Forge tab with the helm's first affix selected on the card, its raise tier pressed once;
 *   9. the Jeweler with the helm's empty socket, the second, selected, its first gem pressed once;
 *   10. the Enchanter with the sword chosen and its "Add a damage type you choose..." list open;
 *   11. the merchant's screen, after the forge's is closed (`ACataclysmPlayerController::ToggleMerchant`, which opens
 *      wherever the empire map opens, so no town or placed merchant is needed), on Sell with its first piece chosen.
 *      Only Sell: `Cataclysm.MerchantShots` captures all three of the merchant's tabs;
 *   12. DISMANTLING BY RARITY (2026-12-18): the merchant's screen closed and the forge's opened again on the Dismantle
 *      tab, the Legendary box ticked -- the helm, with its one enchantment, is Legendary -- or, where no carried piece
 *      the dismantle takes is Legendary, the highest rarity one is, and "Dismantle checked rarities" pressed once, so
 *      the foot shows its confirm. The first press destroys nothing, and the shot's line says so by the bag's count.
 *   13. THE ENCHANTER'S LIST (2026-12-30): a third piece, a Masterful War sword, chosen and its "Imprint an enchantment you
 *      have learned..." list open, after one in ten of all enchantments and every set's has been taught;
 *   14. the same with "damage" typed in the search and the filter "One skill" on;
 *   15. the list's first enchantment pressed once: it is named on the row, and the foot shows the craft and its confirm;
 *   16. CHANGE BASE (2026-12-30): a fourth piece, a cuirass with four affixes, chosen on the Forge tab, its actions
 *      scrolled to the group CHANGE BASE, with enough gold;
 *   17. the same with 120 gold held, too little: the rest is taken before the shot and given back after it;
 *   18. the top of the same tab, as it is before a player scrolls, with the gold given back.
 * Captures 1 to 10 each write a "FORGE SHOT n" line saying the tab, its rows, how many are greyed and the confirm's and
 * the message's words; 4 adds a "FORGE SHOT 4 DISMANTLE" line with the view's lines, 5 a "FORGE SHOT 5 LEARNED" line
 * with the slot chosen, 6 a "FORGE SHOT 6 ADD LIST" line counting its rows, 7 to 9 a "FORGE SHOT n VIEW" line with the
 * actions column's head and the part selected, and 10 a "FORGE SHOT 10 TYPE LIST" line; 11 writes a "MERCHANT SHOT 11"
 * line in `Cataclysm.MerchantShots`' words; 12 a "FORGE SHOT 12 CONFIRM" line with the ticked rarities, the button's
 * words, the confirm's words with each ticked rarity's count, the confirm button's words and the carried pieces before
 * and after, which must be equal; 13 to 15 a "FORGE SHOT n ENCHANTMENTS" line with the rows listed and the one chosen; 16 to
 * 18 a "FORGE SHOT n BASES" line with the gold held, how far the actions are scrolled and the group's lines. THE
 * STEPS AFTER THE OPENING RUN ON THE ENGINE'S REAL-TIME TICKER, not on world
 * timers: the forge's screen pauses the game (`ACataclysmPlayerController::IsAFullScreenOpen`), and a world timer does
 * not run while it is paused, which is why the first window's captures never came. It has no automated test: it is a
 * camera, and its captures are its check. A NAMED NAMESPACE: the module is a unity build.
 */
namespace CataclysmForgeShots
{
	/** The shots after the five tabs': the add-an-affix list, the progressive views, then the merchant. */
	constexpr int32 AddListShot = 6;
	constexpr int32 OpeningViewShot = 7;
	constexpr int32 AffixViewShot = 8;
	constexpr int32 SocketViewShot = 9;
	constexpr int32 TypeListShot = 10;
	constexpr int32 MerchantShot = 11;
	constexpr int32 DismantleCheckedShot = 12;
	constexpr int32 EnchantmentListShot = 13;
	constexpr int32 EnchantmentSearchShot = 14;
	constexpr int32 EnchantmentChosenShot = 15;
	constexpr int32 BasesShot = 16;
	constexpr int32 BasesTooLittleGoldShot = 17;
	constexpr int32 BasesTopShot = 18;

	/** What shot 17 leaves the player: less than any base change costs. */
	constexpr int64 TooLittleGold = 120;

	/** The helm's and the sword's cells in the bag, set when they are put there. */
	int32 HelmCell = INDEX_NONE;
	int32 SwordCell = INDEX_NONE;
	/** And the Masterful sword's, for the Enchanter's list of learned enchantments. */
	int32 MasterfulCell = INDEX_NONE;
	/** And the cuirass's, for CHANGE BASE. */
	int32 CuirassCell = INDEX_NONE;
	/** The gold taken for shot 17, given back at shot 18. */
	int64 GoldTaken = 0;
	/** The carried pieces when shot 12's button is pressed, for its line's before and after. */
	int32 CarriedBeforeDismantleChecked = INDEX_NONE;

	void Show(TWeakObjectPtr<UWorld> WeakWorld, int32 TabIndex);
	void Capture(TWeakObjectPtr<UWorld> WeakWorld, int32 Number);
	void ShowAddList(TWeakObjectPtr<UWorld> WeakWorld);
	void ShowView(TWeakObjectPtr<UWorld> WeakWorld, int32 Number);
	void OpenMerchant(TWeakObjectPtr<UWorld> WeakWorld);
	void CaptureMerchant(TWeakObjectPtr<UWorld> WeakWorld);
	void ShowDismantleChecked(TWeakObjectPtr<UWorld> WeakWorld);
	void CaptureDismantleChecked(TWeakObjectPtr<UWorld> WeakWorld);
	void ShowEnchantments(TWeakObjectPtr<UWorld> WeakWorld, int32 Number);
	void ShowBases(TWeakObjectPtr<UWorld> WeakWorld, int32 Number);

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
		// AND AN EMPTY UTILITY SOCKET, the helm's second and last, with a Utility gem carried to put in it: the Jeweler's
		// socket view (`9_jeweler_socket.png`). The mock's "Of Haste" is no gem of the game; Of Urgency is a Utility gem.
		Helm.Sockets.AddDefaulted_GetRef().Type = ECataclysmSocketType::Utility;
		Bag->AddGems(FName(TEXT("Gem_Of_Urgency")), ECataclysmRarity::Superb, 1);
		const int32 Cell = Bag->AddItem(Helm);
		HelmCell = Cell;
		Bag->AddMaterial(UCataclysmForge::StoneFor(1), 4);
		// A SWORD WITH WAR AND DEATH, the damage-type tests' weapon, for the Enchanter's damage-type list: a helm is
		// offered no damage-type craft.
		FCataclysmItem Sword;
		Sword.Base = FName(TEXT("Weapon_Sword"));
		Sword.GearLevel = 3;
		Sword.Residue = 40.0f;
		Sword.DamageTypes = {FName(TEXT("War")), FName(TEXT("Death"))};
		SwordCell = Bag->AddItem(Sword);
		// A SECOND SWORD WITH FOUR AFFIXES AND A SHARD, which the Enchanter imprints: shots 13 to 15.
		FCataclysmItem Masterful = Sword;
		Masterful.GearLevel = 4;
		Masterful.DamageTypes = {FName(TEXT("War"))};
		for (const TCHAR* Row : {TEXT("Stat_Flat_damage"), TEXT("Stat_Increased_damage"),
								 TEXT("Stat_Flat_critical_strike_chance"), TEXT("Stat_Increased_attack_speed")})
		{
			FCataclysmRolledAffix& Affix = Masterful.Affixes.AddDefaulted_GetRef();
			Affix.Affix = FName(Row);
			Affix.Tier = 3;
			Affix.Roll = 0.5f;
		}
		MasterfulCell = Bag->AddItem(Masterful);
		Bag->AddMaterial(UCataclysmForge::AetherialShardRow, 1);
		// A CUIRASS WITH FOUR AFFIXES, two prefixes and two suffixes a chest piece can take: shots 16 to 18.
		FCataclysmItem Cuirass;
		Cuirass.Base = FName(TEXT("Chest_Cuirass"));
		Cuirass.GearLevel = 4;
		for (const TCHAR* Row : {TEXT("Stat_Flat_maximum_health"), TEXT("Stat_Flat_armor"),
								 TEXT("Stat_Flat_health_regeneration"), TEXT("Stat_Increased_vitality")})
		{
			FCataclysmRolledAffix& Affix = Cuirass.Affixes.AddDefaulted_GetRef();
			Affix.Affix = FName(Row);
			Affix.Tier = 3;
			Affix.Roll = 0.5f;
		}
		CuirassCell = Bag->AddItem(Cuirass);
		const TArray<FCataclysmLearnedEnchantment> Learnable = UCataclysmForgeCraft::LearnedEnchantmentListFor(World);
		for (int32 Index = 0; Index < Learnable.Num(); ++Index)
		{
			bool bIntoTheAccount = false;
			if (Index % 10 == 0 || Learnable[Index].Text.Contains(TEXT("-Piece Bonus)")))
			{
				UCataclysmGameInstance::LearnEnchantmentFor(World, Learnable[Index].Positive, bIntoTheAccount);
			}
		}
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
		// THE PROGRESSIVE VIEWS, shots 7 to 10, each shown and captured as the tabs are.
		for (int32 Number = OpeningViewShot; Number <= TypeListShot; ++Number)
		{
			const float At = 2.0f * (Count + 1 + Number - OpeningViewShot);
			After(1.0f + At, [WeakWorld, Number]() { ShowView(WeakWorld, Number); });
			After(2.0f + At, [WeakWorld, Number]() { Capture(WeakWorld, Number); });
		}
		const float MerchantAt = 2.0f * (Count + 1 + TypeListShot - OpeningViewShot + 1);
		After(1.0f + MerchantAt, [WeakWorld]() { OpenMerchant(WeakWorld); });
		After(2.0f + MerchantAt, [WeakWorld]() { CaptureMerchant(WeakWorld); });
		// THEN DISMANTLING BY RARITY, shot 12, back on the forge's screen.
		After(3.0f + MerchantAt, [WeakWorld]() { ShowDismantleChecked(WeakWorld); });
		After(4.0f + MerchantAt, [WeakWorld]() { CaptureDismantleChecked(WeakWorld); });
		// THEN THE ENCHANTER'S LIST, shots 13 to 15.
		for (int32 Number = EnchantmentListShot; Number <= EnchantmentChosenShot; ++Number)
		{
			const float At = MerchantAt + 4.0f + 2.0f * (Number - EnchantmentListShot);
			After(1.0f + At, [WeakWorld, Number]() { ShowEnchantments(WeakWorld, Number); });
			After(2.0f + At, [WeakWorld, Number]() { Capture(WeakWorld, Number); });
		}
		// THEN CHANGE BASE, shots 16 to 18.
		for (int32 Number = BasesShot; Number <= BasesTopShot; ++Number)
		{
			const float At = MerchantAt + 4.0f + 2.0f * (Number - EnchantmentListShot);
			After(1.0f + At, [WeakWorld, Number]() { ShowBases(WeakWorld, Number); });
			After(2.0f + At, [WeakWorld, Number]() { Capture(WeakWorld, Number); });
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

	void ShowView(TWeakObjectPtr<UWorld> WeakWorld, int32 Number)
	{
		UCataclysmForgeWidget* Screen = ScreenIn(WeakWorld.Get());
		if (!Screen)
		{
			return;
		}
		// THE PIECE FOR THE SHOT, chosen afresh, which opens it on its opening view: the sword for the Enchanter's list,
		// the helm for the rest.
		const int32 Cell = Number == TypeListShot ? SwordCell : HelmCell;
		Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
		if (Number == OpeningViewShot)
		{
			Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
			Screen->ClickUpgradeForTests();
		}
		else if (Number == AffixViewShot)
		{
			Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
			Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardAffixButtonNameFor(0));
			// ITS RAISE TIER PRESSED ONCE, as `8_forge_affix.png` draws it; a refusal is shown instead where it is refused.
			for (const FCataclysmForgeAffixAction& Action : Screen->AffixActionsShown())
			{
				if (Action.Affix == 0 && Action.Craft == ECataclysmForgeAffixCraft::UpgradeTier)
				{
					Screen->ClickActionForTests(Action.ButtonName);
					break;
				}
			}
		}
		else if (Number == SocketViewShot)
		{
			Screen->SelectTabForTests(ECataclysmCraftTab::Jeweler);
			Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardSocketButtonNameFor(1));
			// ITS FIRST GEM PRESSED ONCE, as `9_jeweler_socket.png` draws it.
			for (const FCataclysmForgeSocketAction& Action : Screen->SocketActionsShown())
			{
				if (Action.Socket == 1 && !Action.bUnsocket)
				{
					Screen->ClickActionForTests(Action.ButtonName);
					break;
				}
			}
		}
		else if (Number == TypeListShot)
		{
			Screen->SelectTabForTests(ECataclysmCraftTab::Enchanter);
			Screen->ClickActionForTests(UCataclysmForgeLayout::InfuseChosenTypeButtonName());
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
		else if (Number >= OpeningViewShot && Number <= SocketViewShot)
		{
			UE_LOG(LogCataclysm, Log,
				   TEXT("FORGE SHOT %d VIEW: title '%s', back %s, note '%s', affix %d, socket %d; card note '%s'"), Number,
				   *Screen->ViewTitleText(), Screen->IsViewBackOffered() ? TEXT("yes") : TEXT("no"), *Screen->ViewNoteText(),
				   Screen->SelectedAffixForTests(), Screen->SelectedSocketForTests(), *Screen->CardNoteText());
		}
		else if (Number == TypeListShot)
		{
			TArray<FString> Types;
			for (const FName& Type : Screen->DamageTypeChoicesShown())
			{
				Types.Add(Type.ToString());
			}
			UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOT %d TYPE LIST: open %s, %d types: %s"), Number,
				   Screen->IsDamageTypeListOpen() ? TEXT("yes") : TEXT("no"), Types.Num(), *FString::Join(Types, TEXT(", ")));
		}
		else if (Number >= BasesShot)
		{
			TArray<FString> Lines;
			for (const FCataclysmCraftRow& Row : Screen->RowsShown())
			{
				if (Row.Family == ECataclysmCraftFamily::Base)
				{
					Lines.Add(Row.Cost.bCosted ? FString::Printf(TEXT("%s, %lld gold, %d day(s), %s"), *Row.Label, Row.Cost.Gold,
																  Row.Cost.Days, Row.Cost.bPossible ? TEXT("possible") : TEXT("greyed"))
											   : Row.Label);
				}
			}
			int64 Held = 0;
			UCataclysmGameInstance::GoldHeldBy(WeakWorld.Get(), Held);
			const UScrollBox* Scroll = Cast<UScrollBox>(Screen->GetWidgetFromName(FName(TEXT("ActionScroll"))));
			UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOT %d BASES: %lld gold held, scrolled %.0f of %.0f; %s"), Number, Held,
				   Scroll ? Scroll->GetScrollOffset() : -1.0f, Scroll ? Scroll->GetScrollOffsetOfEnd() : -1.0f,
				   *FString::Join(Lines, TEXT(" | ")));
		}
		else if (Number >= EnchantmentListShot)
		{
			UE_LOG(LogCataclysm, Log,
				   TEXT("FORGE SHOT %d ENCHANTMENTS: open %s, finder shown %s, %d of %d listed, chosen %s; title '%s', note '%s'"),
				   Number, Screen->IsEnchantmentListOpen() ? TEXT("yes") : TEXT("no"),
				   Screen->IsEnchantmentFinderShownForTests() ? TEXT("yes") : TEXT("no"),
				   Screen->EnchantmentChoicesShown().Num(), Screen->EnchantmentChoicesListed().Num(),
				   *Screen->EnchantmentPickedForTests().ToString(), *Screen->ViewTitleText(), *Screen->ViewNoteText());
		}
	}

	void ShowEnchantments(TWeakObjectPtr<UWorld> WeakWorld, int32 Number)
	{
		UCataclysmForgeWidget* Screen = ScreenIn(WeakWorld.Get());
		if (!Screen)
		{
			return;
		}
		if (Number == EnchantmentListShot)
		{
			Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(MasterfulCell)));
			Screen->SelectTabForTests(ECataclysmCraftTab::Enchanter);
			Screen->ClickActionForTests(UCataclysmForgeLayout::ChosenEnchantmentButtonName());
		}
		else if (Number == EnchantmentSearchShot)
		{
			// TYPED INTO THE BOX ITSELF, so the capture shows the words in it.
			if (UEditableTextBox* Box = Screen->EnchantmentSearchBoxForTests())
			{
				Box->SetText(FText::FromString(TEXT("damage")));
			}
			Screen->TypeEnchantmentSearchForTests(TEXT("damage"));
			Screen->ClickActionForTests(
				UCataclysmForgeLayout::EnchantmentFilterButtonNameFor(ECataclysmEnchantmentFilter::Skill));
		}
		else if (!Screen->EnchantmentChoicesShown().IsEmpty())
		{
			Screen->ClickActionForTests(UCataclysmForgeLayout::EnchantmentChoiceButtonNameFor(
				Screen->EnchantmentChoicesShown()[0].Positive));
		}
	}

	void ShowBases(TWeakObjectPtr<UWorld> WeakWorld, int32 Number)
	{
		UWorld* World = WeakWorld.Get();
		// THE GOLD FIRST, before anything can stop the shot: what shot 17 takes, shot 18 gives back.
		bool bTheCharacters = false;
		int64 Held = 0;
		if (Number == BasesTooLittleGoldShot && UCataclysmGameInstance::GoldHeldBy(World, Held) && Held > TooLittleGold
			&& UCataclysmGameInstance::SpendGoldFor(World, Held - TooLittleGold, bTheCharacters))
		{
			GoldTaken = Held - TooLittleGold;
		}
		else if (Number == BasesTopShot && GoldTaken > 0
				 && UCataclysmGameInstance::AddGoldFor(World, GoldTaken, bTheCharacters))
		{
			GoldTaken = 0;
		}
		UCataclysmForgeWidget* Screen = ScreenIn(World);
		if (!Screen)
		{
			return;
		}
		Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(CuirassCell)));
		Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
		UScrollBox* Scroll = Cast<UScrollBox>(Screen->GetWidgetFromName(FName(TEXT("ActionScroll"))));
		const UPanelWidget* Drawn = Cast<UPanelWidget>(Screen->GetWidgetFromName(FName(TEXT("ActionBox"))));
		if (!Scroll || !Drawn)
		{
			UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOTS: the actions' list was not found, so shot %d is not scrolled"), Number);
			return;
		}
		if (Number == BasesTopShot)
		{
			Scroll->ScrollToStart();
			return;
		}
		// THE GROUP'S HEADING AT THE TOP OF THE LIST. One widget is drawn for each row shown, in the same order.
		const int32 Heading = Screen->RowsShown().IndexOfByPredicate(
			[](const FCataclysmCraftRow& Row) { return Row.bHeading && Row.Family == ECataclysmCraftFamily::Base; });
		if (UWidget* Group = Drawn->GetChildAt(Heading))
		{
			Scroll->ScrollWidgetIntoView(Group, /*AnimateScroll=*/false, EDescendantScrollDestination::TopOrLeft);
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

	UCataclysmInventoryComponent* BagIn(UWorld* World)
	{
		ACataclysmPlayerController* Controller = ControllerIn(World);
		ACataclysmPlayerCharacter* Character = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
		return Character ? Character->GetInventory() : nullptr;
	}

	/** LEGENDARY, the helm's rarity, where a carried piece the dismantle takes is Legendary; else the highest rarity one
	 *  is; Everyday where none is, which the line then shows as nothing to dismantle. */
	ECataclysmRarity RarityToTick(const UObject* WorldContext)
	{
		if (UCataclysmForgeCraft::DismantleBatchFor(
				WorldContext, FCataclysmForgeDismantleBatch::BitOf(ECataclysmRarity::Legendary)).Num() > 0)
		{
			return ECataclysmRarity::Legendary;
		}
		for (int32 Index = FCataclysmForgeDismantleBatch::Rarities - 1; Index > 0; --Index)
		{
			const ECataclysmRarity Each = static_cast<ECataclysmRarity>(Index);
			if (UCataclysmForgeCraft::DismantleBatchFor(WorldContext, FCataclysmForgeDismantleBatch::BitOf(Each)).Num() > 0)
			{
				return Each;
			}
		}
		return ECataclysmRarity::Everyday;
	}

	void ShowDismantleChecked(TWeakObjectPtr<UWorld> WeakWorld)
	{
		UWorld* World = WeakWorld.Get();
		ACataclysmPlayerController* Controller = ControllerIn(World);
		if (!Controller)
		{
			return;
		}
		// THE MERCHANT'S SCREEN CLOSED, THEN THE FORGE'S OPENED, as shot 11 did the other way round.
		if (Controller->IsMerchantOpen())
		{
			Controller->ToggleMerchant();
		}
		if (!Controller->IsForgeOpen())
		{
			Controller->ToggleForge();
		}
		UCataclysmForgeWidget* Screen = ScreenIn(World);
		const UCataclysmInventoryComponent* Bag = BagIn(World);
		if (!Screen || !Bag)
		{
			UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOTS: the forge's screen did not open again for shot %d"),
				   DismantleCheckedShot);
			return;
		}
		Screen->SelectTabForTests(ECataclysmCraftTab::Dismantle);
		// NOTHING TICKED BUT THE ONE RARITY: box 0 is "All rarities", box 1 + N rarity N.
		Screen->ChangeRarityBoxForTests(0, false);
		const ECataclysmRarity Ticked = RarityToTick(World);
		Screen->ChangeRarityBoxForTests(1 + static_cast<int32>(Ticked), true);
		CarriedBeforeDismantleChecked = Bag->NumItems();
		// THE FIRST PRESS ONLY: it asks, and destroys nothing.
		Screen->ClickDismantleCheckedForTests();
	}

	void CaptureDismantleChecked(TWeakObjectPtr<UWorld> WeakWorld)
	{
		UWorld* World = WeakWorld.Get();
		UCataclysmForgeWidget* Screen = ScreenIn(World);
		const UCataclysmInventoryComponent* Bag = BagIn(World);
		if (!Screen || !Bag)
		{
			UE_LOG(LogCataclysm, Log, TEXT("FORGE SHOT %d CONFIRM: the forge's screen is not open, so nothing was captured"),
				   DismantleCheckedShot);
			return;
		}
		FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);
		TArray<FString> TickedNames;
		for (int32 Index = 0; Index < FCataclysmForgeDismantleBatch::Rarities; ++Index)
		{
			const ECataclysmRarity Each = static_cast<ECataclysmRarity>(Index);
			if (Screen->TickedRarities() & FCataclysmForgeDismantleBatch::BitOf(Each))
			{
				TickedNames.Add(UCataclysmForgeLayout::RarityLabel(Each));
			}
		}
		const int32 CarriedAfter = Bag->NumItems();
		UE_LOG(LogCataclysm, Log,
			   TEXT("FORGE SHOT %d CONFIRM: ticked %s; button '%s'; confirm '%s' (%s); confirm button '%s'; "
					"carried %d before, %d after, %s"),
			   DismantleCheckedShot, TickedNames.IsEmpty() ? TEXT("none") : *FString::Join(TickedNames, TEXT(", ")),
			   *Screen->DismantleCheckedText(), *Screen->ConfirmText(),
			   *UCataclysmForgeLayout::DismantleCheckedRarityWords(Screen->DismantleBatchShown()),
			   *Screen->ConfirmLabelTextForTests().ToString(), CarriedBeforeDismantleChecked, CarriedAfter,
			   CarriedAfter == CarriedBeforeDismantleChecked ? TEXT("nothing destroyed") : TEXT("PIECES WERE DESTROYED"));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmForgeShotsCommand(
	TEXT("Cataclysm.ForgeShots"),
	TEXT("DEVELOPMENT ONLY. That many seconds later, put a helm, a sword, a gem and upgrade stones in the bag, teach four "
		 "affixes, open the forge's screen, then show and capture each of its tabs two seconds apart, the add-an-affix "
		 "list, the Forge's opening and affix views, the Jeweler's socket view, the Enchanter's damage-type list, and "
		 "the merchant's screen, then the Dismantle tab's confirm for the ticked rarities, then the Enchanter's list of learned "
		 "enchantments: whole, searched, and one chosen, then a cuirass's CHANGE BASE group with enough gold and with too "
		 "little, and the top of that tab: Cataclysm.ForgeShots 8. Each "
		 "capture logs a FORGE SHOT or MERCHANT SHOT line."),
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
					CataclysmForgeShots::BasesTopShot);
		}));

#endif // !UE_BUILD_SHIPPING
