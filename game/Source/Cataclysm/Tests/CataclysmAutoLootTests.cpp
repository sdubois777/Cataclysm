// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmCorruptedStalkerCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Interface/CataclysmEmpireTreeWidget.h"
#include "Interface/CataclysmPassiveTreeLayout.h"
#include "Items/CataclysmAutoLoot.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmHoard.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmLootFilterPreferences.h"
#include "Items/CataclysmMerchant.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveWriter.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * AUTO-LOOT, the empire tree's keystone (issue #2846). The owner, 2026-12-27: "Auto loot doesn't let you pick between
 * dismantle or gold? Does it work?" It did neither: its point could be bought, no option was offered and nothing read it.
 *
 * - Buying it asks for one of its two options at once, and a click on it later changes the choice.
 * - Auto-Seller: a piece the loot filter hides is sold as it drops for 25% of what the merchant pays.
 * - Auto-Shatter: it is dismantled as it drops, and teaches what a dismantle at the forge teaches.
 *
 * THE PLAYER IS SOLO SELF-FOUND in every scene, so its tree, gold and learning are its own and no account slot is touched.
 * EACH SCENE PUTS ITS OWN LOOT FILTER in its game instance, whatever the file of this machine holds.
 *
 * `Cataclysm.AutoLoot.` IS A NEW GROUP and selects these and nothing else.
 */
namespace CataclysmAutoLootTest
{
	const FName AutoLoot(TEXT("keystone_0000002u"));
	const FName DungeonExpertise(TEXT("basic_expl_t3d")); // Full at 10 points, it opens Auto-Loot.
	constexpr int32 Sells = 1;
	constexpr int32 Shatters = 2;

	struct FAutoLootScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;

		bool IsUsable() const { return World && Instance && State && Character && Character->GetInventory(); }
		UCataclysmInventoryComponent* Bag() const { return Character->GetInventory(); }

		/** Auto-Loot's point bought and this option chosen; none for 0. */
		void Choose(int32 Option) const
		{
			FCataclysmPassiveAllocation Tree;
			Tree.Add(DungeonExpertise, 10);
			Tree.Add(AutoLoot, 1);
			Tree.SetChosenOption(AutoLoot, Option);
			State->SetOwnEmpireTree(0.0, Tree);
		}

		/** The filter that hides every piece of gear, or the built-in that hides nothing. */
		void HideAllGear(bool bHide) const
		{
			FCataclysmLootFilterPreferences& Preferences = Instance->LootFilterPreferences();
			Preferences = UCataclysmLootFilterStore::NewPlayer();
			FCataclysmLootFilter Filter;
			Filter.Name = TEXT("No gear");
			FCataclysmLootFilterRule& Rule = Filter.Rules.AddDefaulted_GetRef();
			Rule.Action = ECataclysmLootFilterAction::Hide;
			Rule.Kind = ECataclysmLootKind::Gear;
			Preferences.Filters.Add(Filter);
			Preferences.Active = bHide ? Filter.Name : FString(TEXT("Everything"));
		}
	};

	FAutoLootScene MakeAutoLootScene()
	{
		FAutoLootScene Out;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		Out.Instance = NewObject<UCataclysmGameInstance>();
		Out.World->SetGameInstance(Out.Instance);
		Out.State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		Out.Character = Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Out.State && Controller && Out.Character)
		{
			Controller->SetPlayerState(Out.State);
			Controller->Possess(Out.Character);
			FCataclysmCharacterPartition Partition;
			Partition.Lethality = ECataclysmLethality::Standard;
			Partition.Population = ECataclysmPopulation::Offline;
			Partition.bSoloSelfFound = true;
			Out.State->SetIdentity(TEXT("Looter"), Partition);
			Out.State->SetOwnGold(0);
			Out.HideAllGear(true);
		}
		// A RUN THAT HAS EVERY CIRCLE OF THE TREE OPEN, since 2026-12-30: Auto-Loot stands in the outermost circle and
		// works from tier 4, and without a run the tree is read as in tier 1, where it sleeps. A run begun bare, as a run
		// saved before that day loads, does not open with its tier.
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(/* InSeed */ 2741, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);
		Out.Instance->EmpireRun = Run;
		return Out;
	}

	/** Takes everything off the floor and says what gear lay there. */
	TArray<FCataclysmItem> AutoLootSweep(UWorld* World)
	{
		TArray<ACataclysmDroppedItem*> Lying;
		for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
		{
			Lying.Add(*It);
		}
		TArray<FCataclysmItem> Gear;
		for (ACataclysmDroppedItem* Drop : Lying)
		{
			if (!Drop->IsGold() && !Drop->IsGem() && !Drop->IsMaterial())
			{
				Gear.Add(Drop->Item);
			}
			Drop->Destroy();
		}
		return Gear;
	}

	/** `Count` pieces of this rarity drop, the same ones every time. What `SpawnDropsFor` answers: how many it gave. */
	int32 AutoLootDrop(UWorld* World, ECataclysmRarity Rarity, int32 Count, bool bInfested = false)
	{
		FRandomStream Stream(2846);
		return UCataclysmDropSpawner::SpawnDropsFor(World, 0, 0.0f, 0.0f, FVector::ZeroVector, Stream, false, bInfested, Count, 0, 0.0f,
													Rarity, 1.0f, false, 1.0f, Rarity, false, 1, /*RarityTierGiven=*/8);
	}

	/** A quarter of what the merchant pays for each of these, piece by piece. */
	int64 AutoLootQuarterOf(const TArray<FCataclysmItem>& Gear)
	{
		int64 Gold = 0;
		for (const FCataclysmItem& Piece : Gear)
		{
			Gold += FCataclysmAutoLoot::GoldFor(UCataclysmMerchant::SellValueOf(Piece), 0.25f);
		}
		return Gold;
	}

	int32 AutoLootStacked(const TArray<FCataclysmCarriedSlot>& Stacks)
	{
		int32 Total = 0;
		for (const FCataclysmCarriedSlot& Stack : Stacks)
		{
			Total += Stack.Quantity;
		}
		return Total;
	}
}

#define CATACLYSM_AUTO_LOOT_SCENE() \
	using namespace CataclysmAutoLootTest; \
	const FAutoLootScene Scene = MakeAutoLootScene(); \
	ON_SCOPE_EXIT \
	{ \
		if (Scene.World) \
		{ \
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); \
		} \
	}; \
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())) \
	{ \
		return false; \
	}

/**
 * THE RULES. Without its point no option can be chosen; with it either can, and the other afterwards; there is no third. And
 * each option gives its own bonus and not the other's, while the bought keystone with nothing chosen gives neither.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAutoLootRulesTest,
	"Cataclysm.AutoLoot.EitherOptionCanBeChosenOnceItsPointIsBoughtAndTheChoiceCanChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAutoLootRulesTest::RunTest(const FString&)
{
	using namespace CataclysmAutoLootTest;
	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Effects = UCataclysmEmpireTree::LoadEffectTable();
	const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(Nodes, AutoLoot);
	if (!TestNotNull(TEXT("set-up: Auto-Loot's row"), Row) || !TestNotNull(TEXT("set-up: the effects"), Effects))
	{
		return false;
	}
	const TArray<FString> Names = UCataclysmEmpireTree::OptionNamesOf(*Row);
	TestTrue(TEXT("**it is built**"), Row->WaitsOn.IsEmpty());
	TestTrue(TEXT("**it offers Auto-Seller and Auto-Shatter, and no third**"),
			 Names.Num() >= 2 && Names[0] == TEXT("Auto-Seller") && Names[1] == TEXT("Auto-Shatter")
				 && (Names.Num() == 2 || Names[2].IsEmpty()));

	FCataclysmPassiveAllocation Tree;
	Tree.Add(DungeonExpertise, 10);
	FString Why;
	TestFalse(TEXT("without its point nothing is chosen"), UCataclysmEmpireTree::ChooseOption(Nodes, Tree, AutoLoot, Sells, Why));
	TestEqual(TEXT("and it says what to do"), Why, FString(TEXT("Buy Auto-Loot first.")));

	Tree.Add(AutoLoot, 1);
	const auto Bonuses = [&] { return UCataclysmEmpireTree::PlayerBonusesFor(Nodes, Effects, Tree); };
	TestEqual(TEXT("bought with nothing chosen it sells nothing"), Bonuses().HiddenDropsSoldShare, 0.0f);
	TestFalse(TEXT("and dismantles nothing"), Bonuses().bHiddenDropsDismantled);

	TestTrue(TEXT("**Auto-Seller is chosen**"), UCataclysmEmpireTree::ChooseOption(Nodes, Tree, AutoLoot, Sells, Why));
	TestEqual(TEXT("**for 25% of the price**"), Bonuses().HiddenDropsSoldShare, 0.25f, 0.0001f);
	TestFalse(TEXT("and it dismantles nothing"), Bonuses().bHiddenDropsDismantled);

	TestTrue(TEXT("**and Auto-Shatter after it**"), UCataclysmEmpireTree::ChooseOption(Nodes, Tree, AutoLoot, Shatters, Why));
	TestTrue(TEXT("**which dismantles**"), Bonuses().bHiddenDropsDismantled);
	TestEqual(TEXT("and no longer sells"), Bonuses().HiddenDropsSoldShare, 0.0f);

	TestFalse(TEXT("there is no third"), UCataclysmEmpireTree::ChooseOption(Nodes, Tree, AutoLoot, 3, Why));
	TestEqual(TEXT("and it says so"), Why, FString(TEXT("Choose 1 or 2, not 3.")));
	TestEqual(TEXT("with the choice as it was"), Tree.ChosenOptionIn(AutoLoot), Shatters);
	return true;
}

/**
 * THE SCREEN. The click that buys Auto-Loot puts its two options in the list; one press chooses; and a click on it later puts
 * them there again, the other one press away. No point is spent on any of it but the first. CONTROL: Back changes nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAutoLootScreenTest,
	"Cataclysm.AutoLoot.BuyingItAsksForTheChoiceAtOnceAndALaterClickChangesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAutoLootScreenTest::RunTest(const FString&)
{
	CATACLYSM_AUTO_LOOT_SCENE();
	FCataclysmPassiveAllocation Opened;
	Opened.Add(DungeonExpertise, 10);
	Scene.State->SetOwnEmpireTree(2.0, Opened);
	UCataclysmEmpireTreeWidget* Screen = NewObject<UCataclysmEmpireTreeWidget>();
	Screen->SetWorldContextForTests(Scene.World);
	Screen->SetPanelSizeForTests(FVector2D(1600.0, 900.0));
	const auto Tree = [&]() -> const FCataclysmPassiveAllocation& { return Scene.State->GetOwnEmpireTree(); };
	const auto Tip = [&]
	{
		UCataclysmChoiceButton* Mark = NewObject<UCataclysmChoiceButton>();
		Screen->DescribeNodeButtonForTests(*Mark, AutoLoot);
		return Mark->GetToolTipText().ToString();
	};

	TestTrue(TEXT("the click buys it"), Screen->TouchNode(AutoLoot));
	TestEqual(TEXT("with one point"), Tree().PointsIn(AutoLoot), 1);
	TestEqual(TEXT("**and its options are in the list at once**"), Screen->GetCapstoneAwaitingAChoice(), AutoLoot);
	const TArray<FName> Offered = Screen->ListValues();
	AddInfo(FString::Printf(TEXT("AUTO-LOOT OFFERED: %d entries; \"%s\"; tip \"%s\""), Offered.Num(),
							*Screen->RefusalText().ToString(), *Tip()));
	if (!TestEqual(TEXT("**two options and Back**"), Offered.Num(), 3))
	{
		return false;
	}
	TestTrue(TEXT("its mark says that nothing is chosen"), Tip().Contains(TEXT("Nothing is chosen yet")));

	TestTrue(TEXT("Auto-Seller is pressed"), Screen->PressListEntry(Offered[0]));
	TestEqual(TEXT("**and is chosen**"), Tree().ChosenOptionIn(AutoLoot), Sells);
	TestTrue(TEXT("the mark names it"), Tip().Contains(TEXT("Auto-Seller is chosen")));
	Screen->PressListEntry(UCataclysmPassiveTreeLayout::BackEntry());
	TestEqual(TEXT("CONTROL: Back leaves the choice"), Tree().ChosenOptionIn(AutoLoot), Sells);

	TestTrue(TEXT("**a later click offers them again**"), Screen->TouchNode(AutoLoot));
	TestEqual(TEXT("the same list"), Screen->ListValues(), Offered);
	TestTrue(TEXT("Auto-Shatter is pressed"), Screen->PressListEntry(Offered[1]));
	TestEqual(TEXT("**and is chosen instead**"), Tree().ChosenOptionIn(AutoLoot), Shatters);
	TestEqual(TEXT("still one point in it"), Tree().PointsIn(AutoLoot), 1);
	TestTrue(TEXT("and one left in the bank"), Scene.State->GetOwnEmpireUpgradePoints() == 1.0);
	return true;
}

/**
 * AUTO-SELLER. Twelve Quality pieces lie on the floor while nothing is chosen; with it chosen the same twelve are gone, the
 * player has a quarter of what the merchant pays for each, the drop still says that it gave twelve, and the screen says so.
 * CONTROL: with a filter that hides nothing they lie there again and no gold comes.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAutoLootSellsTest,
	"Cataclysm.AutoLoot.AutoSellerPaysAQuarterOfThePriceForWhatTheFilterHides",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAutoLootSellsTest::RunTest(const FString&)
{
	CATACLYSM_AUTO_LOOT_SCENE();
	Scene.Choose(0);
	TestEqual(TEXT("set-up: twelve pieces drop"), AutoLootDrop(Scene.World, ECataclysmRarity::Quality, 12), 12);
	const TArray<FCataclysmItem> Gear = AutoLootSweep(Scene.World);
	TestEqual(TEXT("CONTROL: bought with nothing chosen, all twelve lie there, hidden"), Gear.Num(), 12);
	TestTrue(TEXT("CONTROL: and no gold comes"), Scene.State->GetOwnGold() == 0);

	Scene.Choose(Sells);
	TestEqual(TEXT("**they count as given**"), AutoLootDrop(Scene.World, ECataclysmRarity::Quality, 12), 12);
	TestEqual(TEXT("**and none reaches the floor**"), AutoLootSweep(Scene.World).Num(), 0);
	const int64 Expected = AutoLootQuarterOf(Gear);
	const FString Line = FCataclysmAutoLoot::DisplayLine(Scene.State->GetAbilitySystemComponent());
	AddInfo(FString::Printf(TEXT("AUTO-SELLER: %lld gold of %lld; \"%s\""), Scene.State->GetOwnGold(), Expected, *Line));
	TestTrue(TEXT("set-up: they are worth something"), Expected > 0);
	TestTrue(TEXT("**a quarter of the merchant's price, piece by piece**"), Scene.State->GetOwnGold() == Expected);
	TestEqual(TEXT("**the screen says what was sold**"), Line,
			  FString::Printf(TEXT("Auto-Loot sold 12 hidden items for %s"), *ACataclysmDroppedItem::GoldName(Expected)));

	Scene.HideAllGear(false);
	AutoLootDrop(Scene.World, ECataclysmRarity::Quality, 12);
	TestEqual(TEXT("CONTROL: what the filter shows stays on the floor"), AutoLootSweep(Scene.World).Num(), 12);
	TestTrue(TEXT("CONTROL: and is not paid for"), Scene.State->GetOwnGold() == Expected);

	TestTrue(TEXT("a price is a whole coin and never less than one"),
			 FCataclysmAutoLoot::GoldFor(1, 0.25f) == 1 && FCataclysmAutoLoot::GoldFor(700, 0.25f) == 175
				 && FCataclysmAutoLoot::GoldFor(0, 0.25f) == 0 && FCataclysmAutoLoot::GoldFor(700, 0.0f) == 0);
	return true;
}

/**
 * AUTO-SHATTER. A hundred and twenty Legendary pieces are dismantled as they drop: none reaches the floor, materials are in the bag, no gold
 * comes, and every enchantment that was on them is learned, as a dismantle at the forge teaches it. SO MANY, because what each
 * gives is drawn: one gives nothing in about 85 cases of 100, and all of them nothing in fewer than one of a hundred million.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAutoLootShattersTest,
	"Cataclysm.AutoLoot.AutoShatterGivesTheMaterialsAndTeachesWhatThePiecesHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAutoLootShattersTest::RunTest(const FString&)
{
	CATACLYSM_AUTO_LOOT_SCENE();
	Scene.Choose(0);
	AutoLootDrop(Scene.World, ECataclysmRarity::Legendary, 120);
	const TArray<FCataclysmItem> Gear = AutoLootSweep(Scene.World);
	TArray<FName> Held;
	for (const FCataclysmItem& Piece : Gear)
	{
		Held.Append(UCataclysmForge::EnchantmentsTaughtByDismantling(Piece, Held,
																	 UCataclysmDropRoll::LoadPositiveEnchantmentTable()));
	}
	if (!TestEqual(TEXT("set-up: as many pieces"), Gear.Num(), 120)
		|| !TestTrue(TEXT("set-up: with enchantments to learn"), Held.Num() > 0))
	{
		return false;
	}
	Scene.Bag()->RemoveEverything();
	Scene.State->SetOwnLearnedEnchantments({});

	Scene.Choose(Shatters);
	// THE WRITER HAS BEGUN NO RUN, so it writes nothing and counts each save it is asked for.
	const UCataclysmSaveWriter* Writer = UCataclysmSaveWriter::In(Scene.World);
	const int32 AskedBefore = Writer ? Writer->TriggersWithNowhereToWrite() : 0;
	AutoLootDrop(Scene.World, ECataclysmRarity::Legendary, 120);
	TestEqual(TEXT("**one save is asked for, whatever the pieces gave**"),
			  Writer ? Writer->TriggersWithNowhereToWrite() - AskedBefore : INDEX_NONE, 1);
	const TArray<FName>& Learned = Scene.State->GetOwnLearnedEnchantments();
	const int32 Materials = AutoLootStacked(Scene.Bag()->GetMaterialStacks());
	const FString Line = FCataclysmAutoLoot::DisplayLine(Scene.State->GetAbilitySystemComponent());
	AddInfo(FString::Printf(TEXT("AUTO-SHATTER: %d materials, %d of %d enchantments learned; \"%s\""), Materials, Learned.Num(),
							Held.Num(), *Line));
	TestEqual(TEXT("**none reaches the floor**"), AutoLootSweep(Scene.World).Num(), 0);
	TestTrue(TEXT("**materials are in the bag**"), Materials > 0);
	TestEqual(TEXT("and no piece is"), Scene.Bag()->NumItems(), 0);
	TestTrue(TEXT("and no gold comes"), Scene.State->GetOwnGold() == 0);
	TestEqual(TEXT("**every enchantment on them is learned**"), Learned.Num(), Held.Num());
	for (const FName& Each : Held)
	{
		TestTrue(FString::Printf(TEXT("%s is learned"), *Each.ToString()), Learned.Contains(Each));
	}
	TestTrue(TEXT("**the screen says what was dismantled and learned**"),
			 Line.StartsWith(TEXT("Auto-Loot dismantled 120 hidden items: "))
				 && Line.EndsWith(FString::Printf(TEXT(", %d enchantment%s learned"), Held.Num(),
												  Held.Num() == 1 ? TEXT("") : TEXT("s"))));
	return true;
}

/**
 * WHERE IT ACTS. The final boss's hoard is taken as any drop; what is put on the floor, from the bag or by a saved floor, is
 * no drop and stays there.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAutoLootPlacesTest,
	"Cataclysm.AutoLoot.TheHoardIsTakenAndWhatIsPutDownIsNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAutoLootPlacesTest::RunTest(const FString&)
{
	CATACLYSM_AUTO_LOOT_SCENE();
	const auto Hoard = [&]
	{
		FRandomStream Stream(3037);
		return UCataclysmDropSpawner::SpawnTheHoardFor(Scene.World, /*DifficultyTier=*/8, /*Items=*/3,
													   TArray<FCataclysmHoardUpgrade>(), FVector::ZeroVector, Stream).Items;
	};
	Scene.Choose(0);
	TestEqual(TEXT("CONTROL: with nothing chosen the hoard's three pieces lie there"), Hoard(), 3);
	const TArray<FCataclysmItem> Gear = AutoLootSweep(Scene.World);
	Scene.Choose(Sells);
	TestEqual(TEXT("**with Auto-Seller none does**"), Hoard(), 0);
	AutoLootSweep(Scene.World);
	const int64 Gold = Scene.State->GetOwnGold();
	TestTrue(TEXT("**and they are paid for**"), Gold == AutoLootQuarterOf(Gear) && Gold > 0);

	for (const FCataclysmItem& Piece : Gear)
	{
		TestNotNull(TEXT("**a piece put down is there**"),
					UCataclysmDropSpawner::PutOnTheFloor(Scene.World, FVector::ZeroVector, Piece, NAME_None, 0));
	}
	TestEqual(TEXT("all three"), AutoLootSweep(Scene.World).Num(), 3);
	TestTrue(TEXT("and nothing more is paid"), Scene.State->GetOwnGold() == Gold);
	return true;
}

/**
 * AN INFESTED PIECE IS LEFT (ruled 2026-12-30): infested drops are never collected automatically, and taking one is the
 * player's own choice of risk. The same three pieces without the mark are sold.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAutoLootInfestedTest,
	"Cataclysm.AutoLoot.AnInfestedPieceIsLeftOnTheFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAutoLootInfestedTest::RunTest(const FString&)
{
	CATACLYSM_AUTO_LOOT_SCENE();
	for (const int32 Option : {Sells, Shatters})
	{
		Scene.Choose(Option);
		AutoLootDrop(Scene.World, ECataclysmRarity::Quality, 3, /*bInfested=*/true);
		TestEqual(TEXT("**the three infested pieces lie there**"), AutoLootSweep(Scene.World).Num(), 3);
	}
	TestTrue(TEXT("**nothing is paid for them, and nothing said**"),
			 Scene.State->GetOwnGold() == 0
				 && FCataclysmAutoLoot::DisplayLine(Scene.State->GetAbilitySystemComponent()).IsEmpty());
	Scene.Choose(Sells);
	AutoLootDrop(Scene.World, ECataclysmRarity::Quality, 3);
	TestTrue(TEXT("CONTROL: without the mark they are sold"),
			 AutoLootSweep(Scene.World).IsEmpty() && Scene.State->GetOwnGold() > 0);
	return true;
}

/**
 * WHAT A CORRUPTED STALKER WORE IS OFFERED (ruled 2026-12-30), though a rule raised him: the pieces his draw picks are sold,
 * each for its quarter, and with nothing chosen they lie on the floor.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAutoLootStalkerTest,
	"Cataclysm.AutoLoot.WhatACorruptedStalkerWoreIsTaken",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAutoLootStalkerTest::RunTest(const FString&)
{
	CATACLYSM_AUTO_LOOT_SCENE();
	const TArray<FCataclysmStalkerEntry>& Entries = ACataclysmCorruptedStalkerCharacter::Entries();
	const FCataclysmStalkerEntry* Entry = Entries.FindByPredicate(
		[](const FCataclysmStalkerEntry& Each) { return Each.DamageType == FName(TEXT("Demonic")); });
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmCorruptedStalkerCharacter* Stalker = Scene.World->SpawnActor<ACataclysmCorruptedStalkerCharacter>(
		ACataclysmCorruptedStalkerCharacter::StaticClass(), FVector(3000.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Always);
	FRandomStream Rolls(11);
	if (!TestTrue(TEXT("set-up: a Stalker wears the Demonic entry"),
				  Entry && Stalker && Stalker->WearTheBuild(*Entry, 1, Rolls)))
	{
		return false;
	}
	Stalker->bRaisedByARule = true;
	const auto Drops = [&]
	{
		FRandomStream Stream(11);
		Stalker->DropWhatItWore(Scene.World, Stalker->GetActorLocation(), Stream, /*MagicFind=*/0.0f);
		return AutoLootSweep(Scene.World);
	};
	Scene.Choose(0);
	const TArray<FCataclysmItem> Gear = Drops();
	TestTrue(TEXT("CONTROL: with nothing chosen some of his pieces lie there"), Gear.Num() > 0);
	Scene.Choose(Sells);
	TestEqual(TEXT("**with Auto-Seller none does**"), Drops().Num(), 0);
	AddInfo(FString::Printf(TEXT("STALKER SOLD: %d pieces for %lld gold"), Gear.Num(), Scene.State->GetOwnGold()));
	TestTrue(TEXT("**and each is paid for**"),
			 Scene.State->GetOwnGold() == AutoLootQuarterOf(Gear) && Scene.State->GetOwnGold() > 0);
	return true;
}

/** THE LINE ON SCREEN counts on while it stands, five seconds from the last piece, and starts again from nought after it. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAutoLootLineTest,
	"Cataclysm.AutoLoot.TheLineCountsOnWhileItStandsAndStartsAgainAfterIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAutoLootLineTest::RunTest(const FString&)
{
	CATACLYSM_AUTO_LOOT_SCENE();
	Scene.Choose(Sells);
	const auto Line = [&] { return FCataclysmAutoLoot::DisplayLine(Scene.State->GetAbilitySystemComponent()); };
	TestTrue(TEXT("nothing is said at first"), Line().IsEmpty());
	AutoLootDrop(Scene.World, ECataclysmRarity::Quality, 1);
	TestTrue(TEXT("one piece"), Line().StartsWith(TEXT("Auto-Loot sold 1 hidden item for ")));
	Scene.World->TimeSeconds += FCataclysmAutoLoot::LineSeconds - 1.0f;
	AutoLootDrop(Scene.World, ECataclysmRarity::Quality, 2);
	TestTrue(TEXT("**two more four seconds later are three**"), Line().StartsWith(TEXT("Auto-Loot sold 3 hidden items for ")));
	Scene.World->TimeSeconds += FCataclysmAutoLoot::LineSeconds - 1.0f;
	TestFalse(TEXT("it stands from the last piece"), Line().IsEmpty());
	Scene.World->TimeSeconds += 1.5f;
	TestTrue(TEXT("**and then goes**"), Line().IsEmpty());
	AutoLootDrop(Scene.World, ECataclysmRarity::Quality, 1);
	TestTrue(TEXT("**the next starts from one**"), Line().StartsWith(TEXT("Auto-Loot sold 1 hidden item for ")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
