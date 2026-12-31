// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsykerBodyCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmHoard.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameMode.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE HOARD: what the last arena's boss of a Cataclysm dungeon drops in place of the floors. Issue #3037, slice S6, the
 * coordinating session's rulings of 2026-12-04 (`FCataclysmHoard`'s comment lists them).
 *
 * EVERY FIXTURE'S STARTING STATE, AND WHERE IT COMES FROM:
 * - a worn piece is rolled by `UCataclysmDropRoll::RollItem` at exactly the rarity asked, in the slot's base slot, and
 *   then given the upgrade level asked, so its rarity is read the way the Power Score reads it (`RarityOfItem`);
 * - the drop tests spawn into a world that has begun play, with no player, at difficulty tier 1 unless they say;
 * - the death test builds the boss dungeon as `Cataclysm.BossFloor.` does: a run begun at tier 1, one dungeon rewritten
 *   as a Cataclysm dungeon with two arenas, War's then Demonic's, so the last arena's boss is the Psyker, as in the
 *   owner's save; `EnemyScale` 0, so each floor holds its boss and nothing else; a possessed player with no gear.
 * - the Psyker test builds the same with one arena, Demonic's, so its only floor is the last, and brings the Psyker
 *   to its split as `Cataclysm.Psyker.` does.
 */
namespace CataclysmHoardTest
{
	using FHoard = FCataclysmHoard;
	constexpr int32 SlotCount = static_cast<int32>(ECataclysmGearSlot::Count);

	/** The tables a roll reads, loaded once per test. */
	struct FTables
	{
		FTables()
		{
			Bases = UCataclysmItemModifiers::LoadBaseTable();
			Affixes = UCataclysmDropRoll::LoadAffixTable();
			Rarities = UCataclysmDropRoll::LoadGearRarityTable();
			Sockets = UCataclysmDropRoll::LoadItemSocketTable();
			Tiers = UCataclysmDropRoll::LoadAffixTierTable();
			WeaponSkills = UCataclysmWeaponSkills::LoadGeneratedTable();
			Positive = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
			Negative = UCataclysmDropRoll::LoadNegativeEnchantmentTable();
		}

		bool IsUsable(FAutomationTestBase& Test) const
		{
			return Test.TestTrue(TEXT("set-up: every table a roll reads loaded"),
								 Bases && Affixes && Rarities && Sockets && Tiers && WeaponSkills && Positive && Negative);
		}

		const UDataTable* Bases = nullptr;
		const UDataTable* Affixes = nullptr;
		const UDataTable* Rarities = nullptr;
		const UDataTable* Sockets = nullptr;
		const UDataTable* Tiers = nullptr;
		const UDataTable* WeaponSkills = nullptr;
		const UDataTable* Positive = nullptr;
		const UDataTable* Negative = nullptr;
	};

	/** A piece for `Slot` of exactly `Rarity` at upgrade `Level`, of `WeaponType` when one is given; empty on failure. */
	FCataclysmItem PieceFor(const FTables& Tables, ECataclysmGearSlot Slot, ECataclysmRarity Rarity, int32 Level,
							int32 Seed, const FString& WeaponType = FString())
	{
		FRandomStream Stream(Seed);
		FCataclysmItem Item;
		if (!UCataclysmDropRoll::RollItem(Tables.Bases, Tables.Affixes, Tables.Rarities, Tables.Sockets, Tables.Tiers,
										  Tables.WeaponSkills, Tables.Positive, Tables.Negative,
										  UCataclysmGearSlots::BaseSlotFor(Slot), /*DifficultyTier=*/8,
										  /*MagicFind=*/0.0f, Stream, Item, /*bChaoticTiers=*/false,
										  /*EnchantmentEffectTable=*/nullptr, Rarity, Rarity, /*RarityTier=*/0,
										  /*HeldWeapons=*/nullptr, WeaponType))
		{
			return FCataclysmItem();
		}
		Item.GearLevel = Level;
		return Item;
	}

	/** Every slot filled with a piece of `Rarity` at `Level`, one-handed Swords in both hands. */
	TArray<FCataclysmItem> WornThroughout(const FTables& Tables, ECataclysmRarity Rarity, int32 Level)
	{
		TArray<FCataclysmItem> Worn;
		Worn.SetNum(SlotCount);
		for (int32 Index = 0; Index < SlotCount; ++Index)
		{
			const ECataclysmGearSlot Slot = static_cast<ECataclysmGearSlot>(Index);
			Worn[Index] = PieceFor(Tables, Slot, Rarity, Level, 3037 + Index,
								   UCataclysmGearSlots::IsWeaponSlot(Slot) ? TEXT("Sword") : TEXT(""));
		}
		return Worn;
	}

	/** Whether every slot of `Worn` holds a piece, so a fixture that failed to roll one is caught as set-up. */
	bool EveryPieceRolled(FAutomationTestBase& Test, const TArray<FCataclysmItem>& Worn)
	{
		int32 Missing = 0;
		for (const FCataclysmItem& Item : Worn)
		{
			Missing += Item.Base.IsNone() ? 1 : 0;
		}
		return Test.TestEqual(TEXT("set-up: every worn piece was rolled"), Missing, 0);
	}

	/** The plan's slots, as text, for a message. */
	FString SlotsOf(const TArray<FCataclysmHoardUpgrade>& Plan)
	{
		FString Out;
		for (const FCataclysmHoardUpgrade& Upgrade : Plan)
		{
			Out += FString::Printf(TEXT("%s%s +%d%s%s"), Out.IsEmpty() ? TEXT("") : TEXT(", "),
								   *UCataclysmGearSlots::DisplayName(Upgrade.Slot), Upgrade.GearLevel,
								   Upgrade.WeaponType.IsEmpty() ? TEXT("") : TEXT(" "), *Upgrade.WeaponType);
		}
		return Out.IsEmpty() ? TEXT("(none)") : Out;
	}

	/** Contributions of one sub-type, as an arena would hold them. */
	FCataclysmArenaContributions Held(ECataclysmDungeonSubType SubType, float Count)
	{
		FCataclysmArenaContributions Out;
		Out.BySubType.Add(SubType, Count);
		return Out;
	}

	/** The hoard's drops standing in `World`: its items, the upgrades among them by gear level above the gate, and its
	 *  material stacks. */
	struct FHoardOnTheFloor
	{
		TArray<const ACataclysmDroppedItem*> Items;
		TArray<const ACataclysmDroppedItem*> Stacks;
		int32 Materials = 0;
	};

	FHoardOnTheFloor HoardIn(UWorld* World)
	{
		FHoardOnTheFloor Out;
		for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
		{
			if (!It->bAHoardItem)
			{
				continue;
			}
			if (It->Material.IsNone())
			{
				Out.Items.Add(*It);
			}
			else
			{
				Out.Stacks.Add(*It);
				Out.Materials += It->MaterialQuantity;
			}
		}
		return Out;
	}

	/** An item's rarity as the Power Score reads it, or -1. */
	int32 RarityNumberOf(const FCataclysmItem& Item)
	{
		ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
		return UCataclysmItemModifiers::RarityOfItem(Item, Rarity) ? static_cast<int32>(Rarity) + 1 : -1;
	}

	/** The item base row of a dropped item, or null. */
	const FCataclysmItemBaseRow* BaseRowOf(const FTables& Tables, const FCataclysmItem& Item)
	{
		return Tables.Bases->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("CataclysmHoardTest"), false);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// H1. The counts, and one hoard at tier 1.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHoardCountTest,
	"Cataclysm.Hoard.TheHoardHoldsEachTiersCountOfItsBestRarity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * H1. With no contributions the hoard holds 8, 8, 8, 3, 1, 2, 2, 2 items at tiers 1 to 8, of which 3, 3, 2, 1, 1, 1, 1, 1
 * are guaranteed upgrades (`sim/analyse_boss_room_loot.py`; the Python test compares the two). One hoard of 8 at tier 1
 * with no upgrades planned puts 8 items on the floor, every one Masterful, the tier's best, at its gate, +0, and marked.
 */
bool FCataclysmHoardCountTest::RunTest(const FString&)
{
	using namespace CataclysmHoardTest;
	const int32 Items[8] = {8, 8, 8, 3, 1, 2, 2, 2};
	const int32 Upgrades[8] = {3, 3, 2, 1, 1, 1, 1, 1};
	const FCataclysmArenaContributions None;
	for (int32 Tier = 1; Tier <= 8; ++Tier)
	{
		TestEqual(*FString::Printf(TEXT("tier %d: the hoard's items with no contributions"), Tier),
				  FHoard::ItemsAt(Tier, None), Items[Tier - 1]);
		TestEqual(*FString::Printf(TEXT("tier %d: its guaranteed upgrades"), Tier), FHoard::UpgradesAt(Tier),
				  Upgrades[Tier - 1]);
	}

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const UDataTable* Rarities = UCataclysmDropRoll::LoadGearRarityTable();
	if (!TestNotNull(TEXT("set-up: the gear rarity table"), Rarities))
	{
		return false;
	}
	FRandomStream Stream(3037);
	const FCataclysmHoardDropped Dropped = UCataclysmDropSpawner::SpawnTheHoardFor(
		World, /*DifficultyTier=*/1, FHoard::ItemsAt(1, None), TArray<FCataclysmHoardUpgrade>(), FVector::ZeroVector,
		Stream);
	const FHoardOnTheFloor Floor = HoardIn(World);
	const int32 Masterful = static_cast<int32>(ECataclysmRarity::Masterful) + 1;
	const int32 Gate = UCataclysmDropRoll::GearLevelGateFor(Rarities, ECataclysmRarity::Masterful);
	int32 AtTheBest = 0;
	int32 AtTheGate = 0;
	for (const ACataclysmDroppedItem* Drop : Floor.Items)
	{
		AtTheBest += RarityNumberOf(Drop->Item) == Masterful ? 1 : 0;
		AtTheGate += Drop->Item.GearLevel == Gate ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("HOARD AT TIER 1: %d items said, %d on the floor, %d Masterful, %d at +%d"),
							Dropped.Items, Floor.Items.Num(), AtTheBest, AtTheGate, Gate));
	TestEqual(TEXT("**tier 1: 8 items on the floor, marked as the hoard's**"), Floor.Items.Num(), 8);
	TestEqual(TEXT("as the spawner says"), Dropped.Items, 8);
	TestEqual(TEXT("**every one of the tier's best rarity, Masterful**"), AtTheBest, 8);
	TestEqual(TEXT("every one at its rarity's gate"), AtTheGate, 8);
	TestEqual(TEXT("none an upgrade, with none planned"), Dropped.Upgrades, 0);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// H2. The weakest slots, each once.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHoardWeakestTest,
	"Cataclysm.Hoard.ItsGuaranteedUpgradesGoToTheWeakestSlotsEachOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * H2. Ruling R2: weakest gear term first, an empty slot weakest of all, each slot once. Every slot holds Masterful +3
 * (gear term 16) but the belt, empty (0), the fifth ring, Superb +1 (6), and the head, Masterful +1 (8). A tier 1 hoard's
 * three upgrades, Masterful from +0, go to the belt at +0 (4 beats 0), the ring at +1 (8 beats 6) and the head at +2 (12
 * beats 8), in that order. With 40 upgrades asked for, every one of the 19 slots is planned once and no slot twice.
 * Ruling R3: a weapon slot's upgrade is the worn weapon's own type, a Sword here, and an empty one's is any weapon.
 */
bool FCataclysmHoardWeakestTest::RunTest(const FString&)
{
	using namespace CataclysmHoardTest;
	const FTables Tables;
	if (!Tables.IsUsable(*this))
	{
		return false;
	}
	TArray<FCataclysmItem> Worn = WornThroughout(Tables, ECataclysmRarity::Masterful, 3);
	Worn[static_cast<int32>(ECataclysmGearSlot::Ring5)] =
		PieceFor(Tables, ECataclysmGearSlot::Ring5, ECataclysmRarity::Superb, 1, 11);
	Worn[static_cast<int32>(ECataclysmGearSlot::Head)] =
		PieceFor(Tables, ECataclysmGearSlot::Head, ECataclysmRarity::Masterful, 1, 12);
	if (!EveryPieceRolled(*this, Worn))
	{
		return false;
	}
	Worn[static_cast<int32>(ECataclysmGearSlot::Belt)] = FCataclysmItem();

	const int32 Gate = UCataclysmDropRoll::GearLevelGateFor(Tables.Rarities, ECataclysmRarity::Masterful);
	const TArray<FCataclysmHoardUpgrade> Plan =
		FHoard::UpgradePlanFor(Worn, ECataclysmRarity::Masterful, Gate, FHoard::UpgradesAt(1), Tables.Bases);
	AddInfo(FString::Printf(TEXT("WEAKEST FIRST: %s"), *SlotsOf(Plan)));
	if (!TestEqual(TEXT("**three upgrades planned at tier 1**"), Plan.Num(), 3))
	{
		return false;
	}
	TestTrue(TEXT("**the first to the empty belt**"), Plan[0].Slot == ECataclysmGearSlot::Belt);
	TestEqual(TEXT("at +0, which beats nothing worn"), Plan[0].GearLevel, 0);
	TestTrue(TEXT("**the second to the Superb +1 ring**"), Plan[1].Slot == ECataclysmGearSlot::Ring5);
	TestEqual(TEXT("at +1, the lowest that beats it"), Plan[1].GearLevel, 1);
	TestEqual(TEXT("in the ring slot's base slot"), Plan[1].BaseSlot, FString(TEXT("Ring")));
	TestTrue(TEXT("**the third to the Masterful +1 head**"), Plan[2].Slot == ECataclysmGearSlot::Head);
	TestEqual(TEXT("at +2, the lowest that beats it"), Plan[2].GearLevel, 2);

	const TArray<FCataclysmHoardUpgrade> Every =
		FHoard::UpgradePlanFor(Worn, ECataclysmRarity::Masterful, Gate, 40, Tables.Bases);
	TSet<ECataclysmGearSlot> Seen;
	for (const FCataclysmHoardUpgrade& Upgrade : Every)
	{
		Seen.Add(Upgrade.Slot);
	}
	TestEqual(TEXT("**40 asked for: every slot planned**"), Every.Num(), SlotCount);
	TestEqual(TEXT("**and no slot twice**"), Seen.Num(), Every.Num());
	const FCataclysmHoardUpgrade* Hand = Every.FindByPredicate([](const FCataclysmHoardUpgrade& Upgrade)
	{
		return Upgrade.Slot == ECataclysmGearSlot::Weapon1;
	});
	TestTrue(TEXT("**a weapon slot's upgrade is the worn weapon's type, a Sword**"),
			 Hand != nullptr && Hand->WeaponType == TEXT("Sword") && Hand->BaseSlot == TEXT("Weapon"));

	Worn[static_cast<int32>(ECataclysmGearSlot::Weapon2)] = FCataclysmItem();
	const TArray<FCataclysmHoardUpgrade> EmptyHand =
		FHoard::UpgradePlanFor(Worn, ECataclysmRarity::Masterful, Gate, 1, Tables.Bases);
	TestTrue(TEXT("with the belt and the second hand both empty, the belt, earlier in slot order, is planned first"),
			 EmptyHand.Num() == 1 && EmptyHand[0].Slot == ECataclysmGearSlot::Belt);
	const TArray<FCataclysmHoardUpgrade> BothEmpty =
		FHoard::UpgradePlanFor(Worn, ECataclysmRarity::Masterful, Gate, 2, Tables.Bases);
	TestTrue(TEXT("an empty weapon slot beside a one-handed weapon is a candidate, with no weapon type"),
			 BothEmpty.Num() == 2 && BothEmpty[1].Slot == ECataclysmGearSlot::Weapon2 && BothEmpty[1].WeaponType.IsEmpty());
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// H3. An upgraded piece of a lower rarity is beaten by level, not by rarity alone.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHoardBeatsTest,
	"Cataclysm.Hoard.AnUpgradeBeatsTheWornPieceEvenAnUpgradedOneOfALowerRarity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * H3. Ruling R2, the case the design's "a slot whose worn piece is of a lower rarity" got wrong: a worn Superb +10 has a
 * gear term of 3 x 11 = 33, and a Masterful +0 only 4. Every slot holds Masterful +10 (44) but the chest, Superb +10.
 * The tier 1 hoard's one upgrade asked for goes to the chest at +8, the lowest level whose term, 36, is strictly above
 * 33 (+7 is 32). Dropped, the piece is a chest of the hoard's rarity, Masterful, at +8, and +8 is where it arrived.
 */
bool FCataclysmHoardBeatsTest::RunTest(const FString&)
{
	using namespace CataclysmHoardTest;
	const FTables Tables;
	if (!Tables.IsUsable(*this))
	{
		return false;
	}
	TArray<FCataclysmItem> Worn = WornThroughout(Tables, ECataclysmRarity::Masterful, 10);
	Worn[static_cast<int32>(ECataclysmGearSlot::Chest)] =
		PieceFor(Tables, ECataclysmGearSlot::Chest, ECataclysmRarity::Superb, 10, 21);
	if (!EveryPieceRolled(*this, Worn))
	{
		return false;
	}
	const int32 Masterful = static_cast<int32>(ECataclysmRarity::Masterful) + 1;
	TestEqual(TEXT("set-up: the worn Superb +10's gear term is 33"),
			  FHoard::GearTermOf(Worn[static_cast<int32>(ECataclysmGearSlot::Chest)]), 33.0f);
	TestEqual(TEXT("set-up: a Masterful +0's is 4"), FHoard::GearTermAt(Masterful, 0), 4.0f);

	const int32 Gate = UCataclysmDropRoll::GearLevelGateFor(Tables.Rarities, ECataclysmRarity::Masterful);
	const TArray<FCataclysmHoardUpgrade> Plan =
		FHoard::UpgradePlanFor(Worn, ECataclysmRarity::Masterful, Gate, 1, Tables.Bases);
	AddInfo(FString::Printf(TEXT("BEATS THE SUPERB +10: %s"), *SlotsOf(Plan)));
	if (!TestEqual(TEXT("one upgrade planned"), Plan.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("**for the chest**"), Plan[0].Slot == ECataclysmGearSlot::Chest);
	TestEqual(TEXT("**at +8, whose term 36 is the first above 33**"), Plan[0].GearLevel, 8);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRandomStream Stream(3038);
	const FCataclysmHoardDropped Dropped =
		UCataclysmDropSpawner::SpawnTheHoardFor(World, 1, 1, Plan, FVector::ZeroVector, Stream);
	const FHoardOnTheFloor Floor = HoardIn(World);
	if (!TestEqual(TEXT("one item dropped"), Floor.Items.Num(), 1))
	{
		return false;
	}
	const FCataclysmItem& Piece = Floor.Items[0]->Item;
	const FCataclysmItemBaseRow* Row = BaseRowOf(Tables, Piece);
	AddInfo(FString::Printf(TEXT("DROPPED: %s, rarity %d, +%d, arrived at +%d"), *Piece.Base.ToString(),
							RarityNumberOf(Piece), Piece.GearLevel, Piece.GearLevelAtDrop));
	TestEqual(TEXT("the spawner counts it as an upgrade"), Dropped.Upgrades, 1);
	TestTrue(TEXT("a chest"), Row != nullptr && Row->Slot == TEXT("Chest"));
	TestEqual(TEXT("of the hoard's rarity, Masterful"), RarityNumberOf(Piece), Masterful);
	TestEqual(TEXT("**at +8, the planned level, not its rarity's gate**"), Piece.GearLevel, 8);
	TestEqual(TEXT("and +8 is where it arrived, so a dismantle refunds nothing it was given"), Piece.GearLevelAtDrop, 8);
	TestTrue(TEXT("**its gear term beats the worn piece's**"),
			 FHoard::GearTermOf(Piece) > FHoard::GearTermOf(Worn[static_cast<int32>(ECataclysmGearSlot::Chest)]));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// H4. Where nothing can be beaten.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHoardNoneBeatenTest,
	"Cataclysm.Hoard.WhereNoSlotCanBeBeatenAnUpgradeIsAnOrdinaryHoardItem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * H4. Ruling R2: every slot holds Masterful +10, which no Masterful can beat, so the tier 1 hoard plans no upgrade, and
 * its 8 items all drop as ordinary hoard items at the gate. The writing session's judgement: a weapon slot left empty
 * beside a worn two-handed weapon is not a candidate, so the same gear with a Greatsword in the first hand and the second
 * empty plans none either. CONTROL: the second hand emptied beside a one-handed Sword is planned.
 */
bool FCataclysmHoardNoneBeatenTest::RunTest(const FString&)
{
	using namespace CataclysmHoardTest;
	const FTables Tables;
	if (!Tables.IsUsable(*this))
	{
		return false;
	}
	TArray<FCataclysmItem> Worn = WornThroughout(Tables, ECataclysmRarity::Masterful, 10);
	if (!EveryPieceRolled(*this, Worn))
	{
		return false;
	}
	const int32 Gate = UCataclysmDropRoll::GearLevelGateFor(Tables.Rarities, ECataclysmRarity::Masterful);
	TestEqual(TEXT("**every slot at Masterful +10: no upgrade can be planned**"),
			  FHoard::UpgradePlanFor(Worn, ECataclysmRarity::Masterful, Gate, 3, Tables.Bases).Num(), 0);
	TestEqual(TEXT("as nothing of Masterful beats a Masterful +10"),
			  FHoard::LevelThatBeats(static_cast<int32>(ECataclysmRarity::Masterful) + 1, Gate, 44.0f), -1);

	Worn[static_cast<int32>(ECataclysmGearSlot::Weapon1)] =
		PieceFor(Tables, ECataclysmGearSlot::Weapon1, ECataclysmRarity::Masterful, 10, 31, TEXT("Greatsword"));
	Worn[static_cast<int32>(ECataclysmGearSlot::Weapon2)] = FCataclysmItem();
	const FCataclysmItemBaseRow* Held = BaseRowOf(Tables, Worn[static_cast<int32>(ECataclysmGearSlot::Weapon1)]);
	if (!TestTrue(TEXT("set-up: the first hand holds a two-handed Greatsword"), Held != nullptr && Held->Hands == 2))
	{
		return false;
	}
	TestEqual(TEXT("**the second hand, empty beside a two-handed weapon, is no candidate**"),
			  FHoard::UpgradePlanFor(Worn, ECataclysmRarity::Masterful, Gate, 3, Tables.Bases).Num(), 0);
	Worn[static_cast<int32>(ECataclysmGearSlot::Weapon1)] =
		PieceFor(Tables, ECataclysmGearSlot::Weapon1, ECataclysmRarity::Masterful, 10, 32, TEXT("Sword"));
	const TArray<FCataclysmHoardUpgrade> OneHanded =
		FHoard::UpgradePlanFor(Worn, ECataclysmRarity::Masterful, Gate, 3, Tables.Bases);
	TestTrue(TEXT("CONTROL: beside a one-handed Sword it is planned"),
			 OneHanded.Num() == 1 && OneHanded[0].Slot == ECataclysmGearSlot::Weapon2);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRandomStream Stream(3039);
	const FCataclysmHoardDropped Dropped = UCataclysmDropSpawner::SpawnTheHoardFor(
		World, 1, FHoard::ItemsAt(1, FCataclysmArenaContributions()), TArray<FCataclysmHoardUpgrade>(),
		FVector::ZeroVector, Stream);
	int32 AtTheGate = 0;
	for (const ACataclysmDroppedItem* Drop : HoardIn(World).Items)
	{
		AtTheGate += Drop->Item.GearLevel == Gate ? 1 : 0;
	}
	TestEqual(TEXT("**the hoard still holds its 8 items**"), Dropped.Items, 8);
	TestEqual(TEXT("none of them an upgrade"), Dropped.Upgrades, 0);
	TestEqual(TEXT("every one at the gate, an ordinary hoard item"), AtTheGate, 8);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// H5. Ruling R1: Cow Level and every contribution.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHoardQuantityTest,
	"Cataclysm.Hoard.CowLevelContributionsAddTenPercentMoreAndEveryContributionTwo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * H5. Ruling R1: each contribution adds 2% to the item count and each Cow Level one a further 10%, added, not
 * compounded, and rounded down once. At tier 1 (8 items): 10 Elite give floor(8 x 1.2) = 9; 10 Cow Level give
 * floor(8 x 2.2) = 17; 50 Elite give 8 x 2 = 16, where compounding would give 21; 12.5, a fractional share, gives exactly
 * 10. At tier 4 (3 items) 10 Cow Level give floor(3 x 2.2) = 6. The cap of 8 holds the base only. The upgrades do not
 * move.
 */
bool FCataclysmHoardQuantityTest::RunTest(const FString&)
{
	using namespace CataclysmHoardTest;
	using ESub = ECataclysmDungeonSubType;
	TestEqual(TEXT("**10 Elite at tier 1: 9**"), FHoard::ItemsAt(1, Held(ESub::Elite, 10.0f)), 9);
	TestEqual(TEXT("**10 Cow Level at tier 1: 17**"), FHoard::ItemsAt(1, Held(ESub::CowLevel, 10.0f)), 17);
	TestEqual(TEXT("**50 Elite at tier 1: 16, added and not compounded**"), FHoard::ItemsAt(1, Held(ESub::Elite, 50.0f)),
			  16);
	TestEqual(TEXT("12.5 Elite, a fractional share, at tier 1: exactly 10"), FHoard::ItemsAt(1, Held(ESub::Elite, 12.5f)),
			  10);
	TestEqual(TEXT("10 Cow Level at tier 4: 6"), FHoard::ItemsAt(4, Held(ESub::CowLevel, 10.0f)), 6);
	TestEqual(TEXT("the upgrades at tier 1 stay 3"), FHoard::UpgradesAt(1), 3);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// H6. The owner's nine.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHoardOwnersNineTest,
	"Cataclysm.Hoard.NineContributionsWithNoSubTypeAddOneItemToAnEightItemHoard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * H6. The owner's save: difficulty tier 1, 9 contributions with no sub-type, all in the one arena. Ruling R1: 8 x 1.18 =
 * 9.44, so 9 items, 3 of them upgrades. At tiers 4 to 8 the same 9 move nothing: 3.54, 1.18, 2.36 round down to the base.
 * And the edge: 6 give 8.96, still 8; 7 give 9.12, 9.
 */
bool FCataclysmHoardOwnersNineTest::RunTest(const FString&)
{
	using namespace CataclysmHoardTest;
	using ESub = ECataclysmDungeonSubType;
	const FCataclysmArenaContributions Nine = Held(ESub::None, 9.0f);
	TestEqual(TEXT("**the owner's 9 at tier 1: 9 items**"), FHoard::ItemsAt(1, Nine), 9);
	TestEqual(TEXT("3 of them upgrades"), FMath::Min(FHoard::UpgradesAt(1), FHoard::ItemsAt(1, Nine)), 3);
	const int32 Base[8] = {8, 8, 8, 3, 1, 2, 2, 2};
	for (int32 Tier = 4; Tier <= 8; ++Tier)
	{
		TestEqual(*FString::Printf(TEXT("tier %d: the 9 move nothing"), Tier), FHoard::ItemsAt(Tier, Nine),
				  Base[Tier - 1]);
	}
	TestEqual(TEXT("6 at tier 1: 8"), FHoard::ItemsAt(1, Held(ESub::None, 6.0f)), 8);
	TestEqual(TEXT("7 at tier 1: 9"), FHoard::ItemsAt(1, Held(ESub::None, 7.0f)), 9);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// H7. The death.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHoardDeathTest,
	"Cataclysm.Hoard.ItDropsOnceWhenTheLastArenasBossDiesAndNotForAnEarlierArena",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * H7. A Cataclysm dungeon of two arenas, War's then Demonic's, at difficulty tier 1, the run holding the owner's 9
 * contributions with no sub-type, sent by Demonic. Rulings R5 and R6.
 *
 * CONTROL: floor 1's boss, War's, on an earlier arena, killed by the player, drops no hoard. Floor 2's, the Psyker on the
 * last arena, killed by the player, drops the hoard: 9 items (8 raised by its 9 contributions), every one Masterful and
 * 3 of them upgrades, which for a player wearing nothing are the first three slots at +0; and 1,685 crafting materials
 * in stacks of different kinds. A second notice of the same death drops nothing more.
 */
bool FCataclysmHoardDeathTest::RunTest(const FString&)
{
	using namespace CataclysmHoardTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	const CataclysmTestWorld::FScopedDifficultyTier Scoped(1);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	if (!TestTrue(TEXT("set-up: a player, a controller, a game mode and a run"),
				  State && Controller && Player && Mode && Run))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Player);
	// AFTER POSSESSION, because the player's ability system is its player state's, which possession attaches.
	if (!TestNotNull(TEXT("set-up: the possessed player has an ability system"), Player->GetAbilitySystemComponent()))
	{
		return false;
	}
	{
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten;
		Run->Begin(1);
		Run->AdvanceDay();
	}
	Mode->SetEmpireRunForTests(Run);
	Mode->EnemyScale = 0.0f;
	// PLAY BEGUN ON THE GAME MODE: it hears a death only through the listener `StartPlay` binds, as
	// `Cataclysm.PlacedBoss.` found (issue #3047).
	Mode->StartPlay();
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestTrue(TEXT("set-up: the game mode hears deaths"), Events != nullptr && Events->OnDeath.IsBoundToObject(Mode)))
	{
		return false;
	}

	int32 Chosen = INDEX_NONE;
	for (int32 Index = 0; Index < Run->Dungeons.Num() && Chosen == INDEX_NONE; ++Index)
	{
		if (Run->Dungeons[Index].SubType != ECataclysmDungeonSubType::CowLevel)
		{
			Chosen = Index;
		}
	}
	if (!TestTrue(TEXT("set-up: the run has a dungeon to walk"), Chosen != INDEX_NONE))
	{
		return false;
	}
	FCataclysmDungeon& Dungeon = Run->Dungeons[Chosen];
	Dungeon.Arenas = {ECataclysmType::War, ECataclysmType::Demonic};
	Dungeon.Floors = 40;
	Dungeon.Type = ECataclysmDungeonType::Cataclysm;
	Dungeon.SubType = ECataclysmDungeonSubType::None;
	Dungeon.Modifiers.Reset();
	Dungeon.ModifierScore = 0.0f;
	Run->CataclysmContributions.Reset();
	for (int32 Index = 0; Index < 9; ++Index)
	{
		FCataclysmContribution One;
		One.Sender = ECataclysmType::Demonic;
		One.SubType = ECataclysmDungeonSubType::None;
		Run->CataclysmContributions.Add(One);
	}
	if (!TestTrue(TEXT("set-up: the dungeon was entered"), Mode->EnterEmpireDungeon(Dungeon.DungeonId))
		|| !TestEqual(TEXT("set-up: it is walked as its 2 arenas"), Mode->ChooseTotalFloors(), 2)
		|| !TestFalse(TEXT("set-up: floor 1 is not the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}

	// FLOOR 1, WAR'S ARENA, NOT THE LAST: THE CONTROL.
	ACataclysmEnemyCharacter* First = Mode->CataclysmBossNow();
	if (!TestNotNull(TEXT("set-up: floor 1's Cataclysm Boss stands"), First))
	{
		return false;
	}
	First->ModifierRows.Reset();
	First->ApplyStartingAttributes();
	if (UAbilitySystemComponent* Abilities = First->GetAbilitySystemComponent())
	{
		Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetRetaliationAttribute(), 0.0f);
		Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
		Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
	}
	UCataclysmSkillEffects::ApplyHit(Player, First, 100000.0f);
	if (!TestTrue(TEXT("set-up: the player's blow killed floor 1's boss"), UCataclysmSkillEffects::IsDead(First)))
	{
		return false;
	}
	const FHoardOnTheFloor AfterFirst = HoardIn(World);
	TestEqual(TEXT("**CONTROL: an earlier arena's boss drops no hoard items**"), AfterFirst.Items.Num(), 0);
	TestEqual(TEXT("CONTROL: nor hoard materials"), AfterFirst.Stacks.Num(), 0);

	// FLOOR 2, DEMONIC'S, THE LAST.
	Mode->HandleStairsTaken();
	if (!TestEqual(TEXT("set-up: its stairs went down to floor 2"), Mode->FloorNumber, 2)
		|| !TestTrue(TEXT("set-up: which is the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Last = Mode->CataclysmBossNow();
	if (!TestNotNull(TEXT("set-up: floor 2's Cataclysm Boss stands"), Last)
		|| !TestTrue(TEXT("set-up: and it is the Psyker, as in the owner's save"), Last->IsA<ACataclysmPsykerCharacter>()))
	{
		return false;
	}
	Last->ModifierRows.Reset();
	Last->ApplyStartingAttributes();
	if (UAbilitySystemComponent* Abilities = Last->GetAbilitySystemComponent())
	{
		Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetRetaliationAttribute(), 0.0f);
		Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
		Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
	}
	UCataclysmSkillEffects::ApplyHit(Player, Last, 100000.0f);
	if (!TestTrue(TEXT("set-up: the player's blow killed the last arena's boss"), UCataclysmSkillEffects::IsDead(Last)))
	{
		return false;
	}
	const FHoardOnTheFloor Hoard = HoardIn(World);
	const int32 Masterful = static_cast<int32>(ECataclysmRarity::Masterful) + 1;
	int32 AtTheBest = 0;
	int32 Upgraded = 0;
	TSet<FName> Kinds;
	for (const ACataclysmDroppedItem* Drop : Hoard.Items)
	{
		AtTheBest += RarityNumberOf(Drop->Item) == Masterful ? 1 : 0;
	}
	for (const ACataclysmDroppedItem* Drop : Hoard.Stacks)
	{
		Kinds.Add(Drop->Material);
	}
	// THE UPGRADES OF A PLAYER WEARING NOTHING: the first three slots, Head, Chest and Shoulders, at +0, their base
	// slots named as the slot is.
	const FTables Tables;
	TArray<FString> UpgradeSlots;
	for (const ACataclysmDroppedItem* Drop : Hoard.Items)
	{
		const FCataclysmItemBaseRow* Row = Tables.Bases ? BaseRowOf(Tables, Drop->Item) : nullptr;
		if (Row && (Row->Slot == TEXT("Head") || Row->Slot == TEXT("Chest") || Row->Slot == TEXT("Shoulders")))
		{
			UpgradeSlots.Add(Row->Slot);
		}
	}
	Upgraded = UpgradeSlots.Num();
	AddInfo(FString::Printf(TEXT("HOARD ON THE LAST ARENA: %d items, %d Masterful, %d in Head, Chest or Shoulders; %d "
								 "materials in %d stacks of %d kinds"),
							Hoard.Items.Num(), AtTheBest, Upgraded, Hoard.Materials, Hoard.Stacks.Num(), Kinds.Num()));
	TestEqual(TEXT("**the last arena's boss drops 9 hoard items: 8 raised by the owner's 9 contributions**"),
			  Hoard.Items.Num(), 9);
	TestEqual(TEXT("every one Masterful, tier 1's best"), AtTheBest, 9);
	TestTrue(TEXT("its three upgrades are in the first three slots, at least one each"),
			 UpgradeSlots.Contains(TEXT("Head")) && UpgradeSlots.Contains(TEXT("Chest"))
			 && UpgradeSlots.Contains(TEXT("Shoulders")));
	TestEqual(TEXT("**1,685 crafting materials**"), Hoard.Materials, 1685);
	TestEqual(TEXT("one stack per kind"), Kinds.Num(), Hoard.Stacks.Num());

	// ONCE: A SECOND NOTICE OF THE SAME DEATH DROPS NOTHING MORE.
	FCataclysmDeathNotice Again;
	Again.Victim = Last;
	Events->OnDeath.Broadcast(Again);
	const FHoardOnTheFloor AfterAgain = HoardIn(World);
	TestEqual(TEXT("**a second notice of the same death drops no more items**"), AfterAgain.Items.Num(), 9);
	TestEqual(TEXT("nor materials"), AfterAgain.Materials, 1685);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// H8. The materials.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHoardMaterialsTest,
	"Cataclysm.Hoard.ItsMaterialsAreTheFloorsInOneStackPerKind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * H8. Ruling R4: the hoard's crafting materials are the floors' at the owner's kill share, 1,685, by the creature rarity
 * that would have dropped them, rolled at each rarity's own magic find and the tier's cap. One stack per kind: no two
 * stacks of one material, every stack marked. More than one material tier appears, and no upgrade stone above the tier's
 * cap (`UCataclysmDropRoll::MaxUpgradeStoneOnADrop`), at tiers 1 and 8.
 */
bool FCataclysmHoardMaterialsTest::RunTest(const FString&)
{
	using namespace CataclysmHoardTest;
	TestEqual(TEXT("set-up: the four rarities' materials add to 1,685"),
			  FHoard::CommonMaterials + FHoard::EliteMaterials + FHoard::LegendaryMaterials + FHoard::HeraldMaterials,
			  1685);
	const UDataTable* Materials = UCataclysmDropRoll::LoadCraftingMaterialTable();
	if (!TestNotNull(TEXT("set-up: the crafting material table"), Materials))
	{
		return false;
	}
	for (const int32 Tier : {1, 8})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FRandomStream Stream(3040 + Tier);
		const FCataclysmHoardDropped Dropped = UCataclysmDropSpawner::SpawnTheHoardFor(
			World, Tier, /*Items=*/0, TArray<FCataclysmHoardUpgrade>(), FVector::ZeroVector, Stream);
		const FHoardOnTheFloor Floor = HoardIn(World);
		TSet<FName> Kinds;
		TSet<int32> MaterialTiers;
		int32 StonesAboveTheCap = 0;
		for (const ACataclysmDroppedItem* Drop : Floor.Stacks)
		{
			Kinds.Add(Drop->Material);
			MaterialTiers.Add(Drop->MaterialTier);
			const FCataclysmCraftingMaterialRow* Row =
				Materials->FindRow<FCataclysmCraftingMaterialRow>(Drop->Material, TEXT("CataclysmHoardTest"), false);
			StonesAboveTheCap += Row && Row->UpgradeLevel > UCataclysmDropRoll::MaxUpgradeStoneOnADrop(Tier) ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("MATERIALS AT TIER %d: %d in %d stacks of %d kinds, %d material tiers"), Tier,
								Floor.Materials, Floor.Stacks.Num(), Kinds.Num(), MaterialTiers.Num()));
		TestEqual(*FString::Printf(TEXT("**tier %d: 1,685 materials on the floor**"), Tier), Floor.Materials, 1685);
		TestEqual(*FString::Printf(TEXT("tier %d: as the spawner says"), Tier), Dropped.Materials, 1685);
		TestEqual(*FString::Printf(TEXT("**tier %d: one stack per kind**"), Tier), Kinds.Num(), Floor.Stacks.Num());
		TestTrue(*FString::Printf(TEXT("tier %d: fewer stacks than materials, so they are stacked"), Tier),
				 Floor.Stacks.Num() > 0 && Floor.Stacks.Num() < Floor.Materials);
		TestTrue(*FString::Printf(TEXT("tier %d: more than one material tier, the floors' mix"), Tier),
				 MaterialTiers.Num() > 1);
		TestEqual(*FString::Printf(TEXT("tier %d: no upgrade stone above the tier's cap"), Tier), StonesAboveTheCap, 0);
		TestEqual(*FString::Printf(TEXT("tier %d: no gear, with none asked for"), Tier), Floor.Items.Num(), 0);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// H9. Ruling R3's weapon-type filter.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHoardWeaponTypeTest,
	"Cataclysm.Hoard.AWeaponTypeFilterRollsTheWornTypeAndNoFilterRollsTheTypeFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * H9. Ruling R3: `RollBase` given a weapon type rolls only that type's bases, and the hoard's weapon-slot upgrade planned
 * for a Greatsword drops as one. AND WITH NO TYPE THE WEAPON TYPE IS DRAWN FIRST, since the 126 bases of 2026-12-30 (the
 * owner's page, decision 4): over 200 seeds `RollBase` gives exactly the weapon types sorted by name, one drawn with
 * `RandRange`, then that type's bases sorted by name, one drawn with `RandRange` -- and the stream is left where those
 * two draws leave it. Until that day it drew once among every weapon base, which was the same thing while each type had
 * one base. `Cataclysm.ItemBases.ADropPicksTheSlotThenTheWeaponTypeThenTheBase` counts how even the picks are.
 */
bool FCataclysmHoardWeaponTypeTest::RunTest(const FString&)
{
	using namespace CataclysmHoardTest;
	const FTables Tables;
	if (!Tables.IsUsable(*this))
	{
		return false;
	}
	TArray<FString> WeaponTypes;
	TMap<FString, TArray<FName>> BasesOfType;
	Tables.Bases->ForeachRow<FCataclysmItemBaseRow>(TEXT("CataclysmHoardTest"),
		[&WeaponTypes, &BasesOfType](const FName& Key, const FCataclysmItemBaseRow& Row)
		{
			if (Row.Slot.Equals(TEXT("Weapon"), ESearchCase::IgnoreCase))
			{
				WeaponTypes.AddUnique(Row.WeaponType);
				BasesOfType.FindOrAdd(Row.WeaponType).Add(Key);
			}
		});
	WeaponTypes.Sort();
	for (TPair<FString, TArray<FName>>& OfType : BasesOfType)
	{
		OfType.Value.Sort(FNameLexicalLess());
	}
	if (!TestTrue(TEXT("set-up: more than one weapon type"), WeaponTypes.Num() > 1))
	{
		return false;
	}
	int32 Unchanged = 0;
	int32 StreamsWhereTheyWere = 0;
	int32 Greatswords = 0;
	TSet<FName> Seen;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		FRandomStream Before(Seed);
		const TArray<FName>& OfTheType = BasesOfType[WeaponTypes[Before.RandRange(0, WeaponTypes.Num() - 1)]];
		const FName Expected = OfTheType[Before.RandRange(0, OfTheType.Num() - 1)];
		FRandomStream Now(Seed);
		const FName Rolled = UCataclysmDropRoll::RollBase(Tables.Bases, TEXT("Weapon"), Now);
		Unchanged += Rolled == Expected ? 1 : 0;
		StreamsWhereTheyWere += Now.GetCurrentSeed() == Before.GetCurrentSeed() ? 1 : 0;
		Seen.Add(Rolled);

		FRandomStream Filtered(Seed);
		const FName Typed = UCataclysmDropRoll::RollBase(Tables.Bases, TEXT("Weapon"), Filtered, TEXT("Greatsword"));
		const FCataclysmItemBaseRow* Row =
			Tables.Bases->FindRow<FCataclysmItemBaseRow>(Typed, TEXT("CataclysmHoardTest"), false);
		Greatswords += Row && Row->WeaponType == TEXT("Greatsword") ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("WEAPON FILTER: %d of 200 unfiltered rolls the type then the base, %d bases seen; %d of "
								 "200 filtered rolls Greatswords"), Unchanged, Seen.Num(), Greatswords));
	TestEqual(TEXT("**no filter: every roll is the weapon type drawn first, then one of its bases**"), Unchanged, 200);
	TestEqual(TEXT("and leaves the stream where those two draws leave it"), StreamsWhereTheyWere, 200);
	TestTrue(TEXT("CONTROL: with no filter, more than one weapon base is rolled"), Seen.Num() > 1);
	TestEqual(TEXT("**a Greatsword filter rolls a Greatsword every time**"), Greatswords, 200);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmHoardUpgrade Hand;
	Hand.Slot = ECataclysmGearSlot::Weapon1;
	Hand.BaseSlot = TEXT("Weapon");
	Hand.WeaponType = TEXT("Greatsword");
	Hand.GearLevel = 0;
	FRandomStream Stream(3041);
	UCataclysmDropSpawner::SpawnTheHoardFor(World, 1, 1, {Hand}, FVector::ZeroVector, Stream);
	const FHoardOnTheFloor Floor = HoardIn(World);
	const FCataclysmItemBaseRow* Dropped = Floor.Items.Num() == 1 ? BaseRowOf(Tables, Floor.Items[0]->Item) : nullptr;
	TestTrue(TEXT("**the hoard's upgrade planned for a Greatsword drops as a Greatsword**"),
			 Dropped != nullptr && Dropped->WeaponType == TEXT("Greatsword"));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// H10. The Psyker's death with its last body.
// ---------------------------------------------------------------------------------------------------------------------
namespace CataclysmHoardTest
{
	using FPsyker = ACataclysmPsykerCharacter;
	using FPsykerBody = ACataclysmPsykerBodyCharacter;

	void WoundPsykerTo(FPsyker* Psyker, float Health)
	{
		if (UAbilitySystemComponent* Abilities = Psyker->GetAbilitySystemComponent())
		{
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
		}
	}

	/** Kills `Victim` with one blow of `By`'s that nothing lowers. */
	void KillOutright(AActor* By, AActor* Victim)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotBeMitigated = true;
		UCataclysmSkillEffects::ApplyDirectDamage(By, Victim, 1.0e9f, Delivery);
	}

	/** Its split bodies that still exist, dead or alive. */
	TArray<FPsykerBody*> SplitBodiesOf(const FPsyker* Psyker)
	{
		TArray<FPsykerBody*> Bodies;
		for (const TWeakObjectPtr<FPsykerBody>& Body : Psyker->SplitBodies)
		{
			if (Body.IsValid())
			{
				Bodies.Add(Body.Get());
			}
		}
		return Bodies;
	}

	/** Steps every living body's jump and the split itself to `Now`, as `Cataclysm.Psyker.` does. */
	void StepTheSplitTo(FPsyker* Psyker, float Now)
	{
		for (FPsykerBody* Body : SplitBodiesOf(Psyker))
		{
			if (!UCataclysmSkillEffects::IsDead(Body))
			{
				Body->StepTheJump(Now);
			}
		}
		Psyker->StepMirrorSplit(Now);
	}

	/** Where the hoard's drops are centred: the middle of the ring they lie in. Zero when none lies. */
	FVector CentreOf(const FHoardOnTheFloor& Hoard)
	{
		FVector Sum = FVector::ZeroVector;
		int32 Count = 0;
		for (const TArray<const ACataclysmDroppedItem*>* Drops : {&Hoard.Items, &Hoard.Stacks})
		{
			for (const ACataclysmDroppedItem* Drop : *Drops)
			{
				Sum += Drop->GetActorLocation();
				++Count;
			}
		}
		return Count > 0 ? Sum / static_cast<double>(Count) : FVector::ZeroVector;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHoardPsykerLastBodyTest,
	"Cataclysm.Hoard.ThePsykerDropsOneHoardWhenItsLastBodyFalls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * H10. The Psyker's Mirror Split (issue #3037, P3): at 20% it splits into three bodies, and "all three killed: the
 * Psyker dies and the finale is skipped", by `ACataclysmPsykerCharacter::DieWithItsLastBody`, which takes its own health
 * away rather than through a blow on it. A Cataclysm dungeon of one arena, Demonic's, so its only floor is the last, at
 * difficulty tier 1, the run holding the owner's 9 contributions with no sub-type.
 *
 * A BODY'S DEATH DROPS NO HOARD, because a body is never the boss the game mode noted: the first and second bodies
 * killed leave the floor with no hoard item and the Psyker standing. The third body's death kills the Psyker, which drops
 * the hoard once: 9 items and 1,685 materials, centred where the last body fell and not where the Psyker split. Further
 * steps of the split, past when its bodies would have joined, drop nothing more.
 */
bool FCataclysmHoardPsykerLastBodyTest::RunTest(const FString&)
{
	using namespace CataclysmHoardTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	const CataclysmTestWorld::FScopedDifficultyTier Scoped(1);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	if (!TestTrue(TEXT("set-up: a player, a controller, a game mode and a run"),
				  State && Controller && Player && Mode && Run))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Player);
	// AFTER POSSESSION, because the player's ability system is its player state's, which possession attaches.
	if (!TestNotNull(TEXT("set-up: the possessed player has an ability system"), Player->GetAbilitySystemComponent()))
	{
		return false;
	}
	{
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten;
		Run->Begin(1);
		Run->AdvanceDay();
	}
	// THE RUN FACES DEMONIC, THE ONE ARENA SET BELOW, so this boss's death wins the run and drops the hoard. Since
	// per-Cataclysm bosses (2026-12-09) only the run-winning boss drops it; a tier 1 run otherwise faces the Cataclysm
	// its seed draws, which this boss would not stop. A real run's boss always holds Cataclysms the run faces.
	Run->ActiveCataclysms = {ECataclysmType::Demonic};
	Run->StoppedCataclysms.Reset();
	Mode->SetEmpireRunForTests(Run);
	Mode->EnemyScale = 0.0f;
	Mode->StartPlay();
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestTrue(TEXT("set-up: the game mode hears deaths"), Events != nullptr && Events->OnDeath.IsBoundToObject(Mode)))
	{
		return false;
	}

	int32 Chosen = INDEX_NONE;
	for (int32 Index = 0; Index < Run->Dungeons.Num() && Chosen == INDEX_NONE; ++Index)
	{
		if (Run->Dungeons[Index].SubType != ECataclysmDungeonSubType::CowLevel)
		{
			Chosen = Index;
		}
	}
	if (!TestTrue(TEXT("set-up: the run has a dungeon to walk"), Chosen != INDEX_NONE))
	{
		return false;
	}
	FCataclysmDungeon& Dungeon = Run->Dungeons[Chosen];
	Dungeon.Arenas = {ECataclysmType::Demonic};
	Dungeon.Floors = 40;
	Dungeon.Type = ECataclysmDungeonType::Cataclysm;
	Dungeon.SubType = ECataclysmDungeonSubType::None;
	Dungeon.Modifiers.Reset();
	Dungeon.ModifierScore = 0.0f;
	Run->CataclysmContributions.Reset();
	for (int32 Index = 0; Index < 9; ++Index)
	{
		FCataclysmContribution One;
		One.Sender = ECataclysmType::Demonic;
		One.SubType = ECataclysmDungeonSubType::None;
		Run->CataclysmContributions.Add(One);
	}
	if (!TestTrue(TEXT("set-up: the dungeon was entered"), Mode->EnterEmpireDungeon(Dungeon.DungeonId))
		|| !TestEqual(TEXT("set-up: it is walked as its 1 arena"), Mode->ChooseTotalFloors(), 1)
		|| !TestTrue(TEXT("set-up: so its floor is the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	FPsyker* Psyker = Cast<FPsyker>(Mode->CataclysmBossNow());
	if (!TestNotNull(TEXT("set-up: the arena's Cataclysm Boss is the Psyker"), Psyker))
	{
		return false;
	}
	// AND IT STOPS WAITING FOR THE PLAYER'S FIRST ACTION, which would hold the ticks below (2026-12-11).
	Mode->WakeTheCataclysmBoss(TEXT("the test's set-up"));

	// TO THE SPLIT, AS `Cataclysm.Psyker.` BRINGS IT THERE: its first frame, wounded into phase 2 so it rises, every
	// conduit broken by the player so it falls into phase 3, then wounded to the split's 20% and given the frame on
	// which it splits.
	const float SplitAt = static_cast<float>(World->GetTimeSeconds());
	Psyker->Tick(0.0f);
	const UAbilitySystemComponent* Abilities = Psyker->GetAbilitySystemComponent();
	const float Max = Abilities ? Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
								: 0.0f;
	if (!TestTrue(TEXT("set-up: it has a maximum health"), Max > 0.0f))
	{
		return false;
	}
	WoundPsykerTo(Psyker, Max * (FPsyker::PsykerSecondPhaseHealthFraction - 0.01f));
	Psyker->PhaseChangeEndsAtSeconds = -1.0f;
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Conduit : Psyker->PsychicConduits)
	{
		if (Conduit.IsValid())
		{
			KillOutright(Player, Conduit.Get());
		}
	}
	Psyker->Tick(0.0f);
	const FVector WhereItSplit = Psyker->GetActorLocation();
	WoundPsykerTo(Psyker, Max * FPsyker::MirrorSplitHealthFraction);
	Psyker->Tick(0.0f);
	const TArray<FPsykerBody*> Bodies = SplitBodiesOf(Psyker);
	if (!TestEqual(TEXT("set-up: it split into three bodies"), Bodies.Num(), 3)
		|| !TestEqual(TEXT("set-up: and nothing of the hoard lies before any is killed"), HoardIn(World).Items.Num(), 0))
	{
		return false;
	}
	const float LandsAt = SplitAt + FPsyker::MirrorSplitDodgeSeconds + FPsyker::MirrorSplitJumpSeconds;
	StepTheSplitTo(Psyker, LandsAt);

	// THE FIRST TWO BODIES: NO HOARD.
	for (int32 Index = 0; Index < 2; ++Index)
	{
		KillOutright(Player, Bodies[Index]);
		StepTheSplitTo(Psyker, LandsAt + 0.1f * static_cast<float>(Index + 1));
		const FHoardOnTheFloor Hoard = HoardIn(World);
		TestTrue(FString::Printf(TEXT("set-up: body %d is dead"), Index + 1), UCataclysmSkillEffects::IsDead(Bodies[Index]));
		TestEqual(FString::Printf(TEXT("**body %d's death drops no hoard item**"), Index + 1), Hoard.Items.Num(), 0);
		TestEqual(FString::Printf(TEXT("body %d's death drops no hoard materials"), Index + 1), Hoard.Stacks.Num(), 0);
		TestFalse(FString::Printf(TEXT("and the Psyker still stands after body %d"), Index + 1),
				  UCataclysmSkillEffects::IsDead(Psyker));
	}

	// THE LAST BODY: THE PSYKER DIES WITH IT, AND DROPS THE HOARD WHERE IT FELL.
	const FVector LastAt = Bodies[2]->GetActorLocation();
	if (!TestTrue(TEXT("set-up: the last body landed away from where the Psyker split, so the two places are told apart"),
				  FVector::Dist2D(LastAt, WhereItSplit) > 500.0))
	{
		return false;
	}
	KillOutright(Player, Bodies[2]);
	StepTheSplitTo(Psyker, LandsAt + 0.5f);
	if (!TestTrue(TEXT("set-up: every body killed, the Psyker is dead"), UCataclysmSkillEffects::IsDead(Psyker))
		|| !TestTrue(TEXT("set-up: by its last body, with no finale"),
					 Psyker->MirrorSplit == FPsyker::EMirrorSplit::AllKilled))
	{
		return false;
	}
	const FHoardOnTheFloor Hoard = HoardIn(World);
	const FVector Centre = CentreOf(Hoard);
	AddInfo(FString::Printf(TEXT("HOARD OF THE PSYKER KILLED WITH ITS LAST BODY: %d items, %d materials in %d stacks, "
								 "centred %.1f cm from where the last body fell and %.1f cm from where it split"),
							Hoard.Items.Num(), Hoard.Materials, Hoard.Stacks.Num(), FVector::Dist2D(Centre, LastAt),
							FVector::Dist2D(Centre, WhereItSplit)));
	TestEqual(TEXT("**the Psyker killed with its last body drops the hoard: 9 items**"), Hoard.Items.Num(), 9);
	TestEqual(TEXT("**and 1,685 materials**"), Hoard.Materials, 1685);
	TestEqual(TEXT("**centred where its last body fell**"), FVector::Dist2D(Centre, LastAt), 0.0, 1.0);

	// ONCE: THE SPLIT STEPPED ON, PAST WHEN ITS BODIES WOULD HAVE JOINED, DROPS NOTHING MORE.
	StepTheSplitTo(Psyker, LandsAt + 1.0f);
	StepTheSplitTo(Psyker, LandsAt + FPsyker::MirrorSplitHoldSeconds + 1.0f);
	const FHoardOnTheFloor After = HoardIn(World);
	TestEqual(TEXT("**the split stepped on drops no more items**"), After.Items.Num(), 9);
	TestEqual(TEXT("nor materials"), After.Materials, 1685);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
