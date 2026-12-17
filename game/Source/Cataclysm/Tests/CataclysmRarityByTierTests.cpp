// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "CataclysmTestWorld.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmItem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

/**
 * Every rarity drops at every difficulty tier, and the upgrade level a drop arrives at follows the tier.
 *
 * THE OWNER'S RULING OF 2026-12-16, chosen option verbatim "Rarity drops, strength by tier (Recommended)": any rarity
 * can drop at any tier, and the upgrade level it arrives at follows the tier, not the rarity. The owner on why the hard
 * cap had to go: it "kinda ruins the loot chase and dopamine hits and makes grinding the dungeons boring since you're
 * just trying to run through them to fight the boss". It reverses the cap of 2026-11-24 (issue #2853), which these
 * tests checked until then, under the group `Cataclysm.RarityCap.`.
 *
 * THE ARRIVAL LEVEL (`ArrivalGearLevel`, rule C of the coordinating session, 2026-12-16): the smaller of the rarity's
 * own gate and the gate of the tier's best rarity (`TierBestRarity`, rarity number tier + 3, the old cap), read at the
 * tier the rarity was rolled at. A rarity given exactly, as the Cataclysm Boss's piece is, arrives at its own gate.
 *
 * THE FIGURES ARE QUOTED FROM `sim/cataclysm_sim/loot.py`, printed by `loot.rarity_distribution` and
 * `loot.arrival_gear_level`, so a test compares the port with the model rather than with itself. Every draw is seeded.
 */

namespace CataclysmRarityByTierTest
{
	using FDrop = UCataclysmDropRoll;

	/** A table read from game/Data, so the tests read the shipped data rather than a fixture. */
	template <typename RowType>
	UDataTable* RarityByTierTable(const TCHAR* FileName)
	{
		FString Contents;
		if (!FFileHelper::LoadFileToString(Contents, *(FPaths::ProjectDir() / TEXT("Data") / FileName)))
		{
			return nullptr;
		}
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = RowType::StaticStruct();
		return Table->CreateTableFromCSVString(Contents).Num() > 0 ? nullptr : Table;
	}

	FString RarityByTierName(ECataclysmRarity Rarity)
	{
		return FDrop::RowNameFor(Rarity).ToString();
	}

	ECataclysmRarity RarityByTierRung(int32 Index)
	{
		return static_cast<ECataclysmRarity>(Index);
	}

	/** Every table `RollItem` reads, loaded from game/Data. */
	struct FRarityByTierTables
	{
		UDataTable* Bases = RarityByTierTable<FCataclysmItemBaseRow>(TEXT("ItemBases.csv"));
		UDataTable* Affixes = RarityByTierTable<FCataclysmAffixRow>(TEXT("Affixes.csv"));
		UDataTable* Rarities = RarityByTierTable<FCataclysmGearRarityRow>(TEXT("GearRarity.csv"));
		UDataTable* Sockets = RarityByTierTable<FCataclysmItemSocketRow>(TEXT("ItemSockets.csv"));
		UDataTable* AffixTiers = RarityByTierTable<FCataclysmAffixTierRow>(TEXT("AffixTiers.csv"));
		UDataTable* WeaponSkills = RarityByTierTable<FCataclysmWeaponSkillRow>(TEXT("WeaponSkills.csv"));
		UDataTable* Positive = RarityByTierTable<FCataclysmEnchantmentRow>(TEXT("EnchantmentsPositive.csv"));
		UDataTable* Negative = RarityByTierTable<FCataclysmEnchantmentRow>(TEXT("EnchantmentsNegative.csv"));

		bool AllLoaded() const
		{
			return Bases && Affixes && Rarities && Sockets && AffixTiers && WeaponSkills && Positive && Negative;
		}

		bool Roll(int32 Tier, float MagicFind, FRandomStream& Stream, FCataclysmItem& OutItem,
				  ECataclysmRarity Lowest = ECataclysmRarity::Everyday,
				  ECataclysmRarity Highest = ECataclysmRarity::Cataclysmic, int32 RarityTier = 0) const
		{
			const FString Slot = FDrop::RollSlot(Bases, Stream);
			return FDrop::RollItem(Bases, Affixes, Rarities, Sockets, AffixTiers, WeaponSkills, Positive, Negative, Slot,
								   Tier, MagicFind, Stream, OutItem, /*bChaoticTiers=*/false,
								   /*EnchantmentEffectTable=*/nullptr, Lowest, Highest, RarityTier);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRarityByTierBestTest,
	"Cataclysm.RarityByTier.TheTiersBestRarityIsRarityNumberTierPlusThree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * RB1. The tier's best rarity at every tier, written out rather than computed, so a change to the rule cannot pass by
 * moving its own expectation: tier 1 Masterful, 2 Legendary, 3 Mythical, 4 Ascendant, 5 to 8 Cataclysmic. It is two
 * rungs above the reach (`HighestUnpenalisedRarity`), stopping at Cataclysmic. Fails if `BestRarityAboveTheReach` or
 * `TierBestRarity` moves.
 */
bool FCataclysmRarityByTierBestTest::RunTest(const FString&)
{
	using namespace CataclysmRarityByTierTest;

	TestEqual(TEXT("two rungs above the reach"), FDrop::BestRarityAboveTheReach, 2);
	const ECataclysmRarity Expected[] = {
		ECataclysmRarity::Masterful, ECataclysmRarity::Legendary, ECataclysmRarity::Mythical,
		ECataclysmRarity::Ascendant, ECataclysmRarity::Cataclysmic, ECataclysmRarity::Cataclysmic,
		ECataclysmRarity::Cataclysmic, ECataclysmRarity::Cataclysmic};
	for (int32 Tier = 1; Tier <= FDrop::DifficultyTiers; ++Tier)
	{
		TestEqual(*FString::Printf(TEXT("tier %d's best is %s"), Tier, *RarityByTierName(Expected[Tier - 1])),
				  RarityByTierName(FDrop::TierBestRarity(Tier)), RarityByTierName(Expected[Tier - 1]));
		const int32 Reach = static_cast<int32>(FDrop::HighestUnpenalisedRarity(Tier));
		TestEqual(*FString::Printf(TEXT("tier %d's best is the reach plus two, stopping at Cataclysmic"), Tier),
				  static_cast<int32>(FDrop::TierBestRarity(Tier)),
				  FMath::Min(Reach + 2, static_cast<int32>(ECataclysmRarity::Cataclysmic)));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRarityByTierEveryRarityTest,
	"Cataclysm.RarityByTier.EveryRarityDropsAtEveryTierAtAnyMagicFind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * RB2. At tiers 1, 2 and 8, with no magic find, a Boss's 300% and a magic find no character reaches, every rarity has
 * a share above 0. And at that last magic find the cascade itself rolls past the tier's best at tiers 1 and 2 in
 * 20,000 draws: 0.301% of tier 1's roll and 0.103% of tier 2's (`loot.rarity_distribution`), about 60 and 21, with
 * the owner's divisor of 2026-12-16 above the tier's best (`RarityPenaltyAboveTheTiersBest`). Fails if a cap comes
 * back, as a zero share or as a cascade that stops at the tier's best.
 */
bool FCataclysmRarityByTierEveryRarityTest::RunTest(const FString&)
{
	using namespace CataclysmRarityByTierTest;

	UDataTable* Rarities = RarityByTierTable<FCataclysmGearRarityRow>(TEXT("GearRarity.csv"));
	if (!TestNotNull(TEXT("GearRarity.csv loads"), Rarities))
	{
		return false;
	}

	for (const int32 Tier : {1, 2, 8})
	{
		const int32 Best = static_cast<int32>(FDrop::TierBestRarity(Tier));
		for (const float MagicFind : {0.0f, 300.0f, 5000000.0f})
		{
			TArray<float> Shares;
			FDrop::RarityDistribution(Rarities, Tier, MagicFind, Shares);
			for (int32 Index = 0; Index < FDrop::RarityCount; ++Index)
			{
				const float Share = Shares.IsValidIndex(Index) ? Shares[Index] : -1.0f;
				TestTrue(*FString::Printf(TEXT("%s can drop at tier %d with %.0f%% magic find (%.10f)"),
										  *RarityByTierName(RarityByTierRung(Index)), Tier, MagicFind, Share),
						 Share > 0.0f);
			}
			if (MagicFind < 1000.0f || Best >= static_cast<int32>(ECataclysmRarity::Cataclysmic))
			{
				continue;
			}
			FRandomStream Stream(20261216 + Tier);
			int32 Above = 0;
			for (int32 Draw = 0; Draw < 20000; ++Draw)
			{
				Above += static_cast<int32>(FDrop::RollRarity(Rarities, Tier, MagicFind, Stream)) > Best ? 1 : 0;
			}
			TestTrue(*FString::Printf(TEXT("**the cascade rolls past tier %d's best, %s (%d of 20,000)**"), Tier,
									  *RarityByTierName(FDrop::TierBestRarity(Tier)), Above),
					 Above > 0);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRarityByTierSharesTest,
	"Cataclysm.RarityByTier.TheSharesMatchTheModelAtTiersOneTwoAndEight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * RB3. The exact shares at tier 1 (with no magic find and with a Boss's 300%), tier 2 and tier 8, printed by
 * `loot.rarity_distribution`. Every rarity at or below the tier's best keeps its capped step chance (the owner,
 * 2026-12-16, "Keep tiers 2-4, cut above (Recommended)"), so at tier 1 Masterful is 1.069373% against 1.069519% under
 * the cap: the 0.0136% above Masterful comes from every lower rarity in proportion. Tier 8 never had anything above
 * its best.
 */
bool FCataclysmRarityByTierSharesTest::RunTest(const FString&)
{
	using namespace CataclysmRarityByTierTest;

	UDataTable* Rarities = RarityByTierTable<FCataclysmGearRarityRow>(TEXT("GearRarity.csv"));
	if (!TestNotNull(TEXT("GearRarity.csv loads"), Rarities))
	{
		return false;
	}

	struct FCase
	{
		int32 Tier;
		float MagicFind;
		float Shares[8];
	};
	const FCase Cases[] = {
		{1, 0.0f, {6.683580e-01f, 2.673432e-01f, 5.346864e-02f, 1.069373e-02f, 1.336716e-04f, 2.673432e-06f,
				   5.346864e-08f, 1.069373e-09f}},
		{1, 300.0f, {4.880882e-01f, 3.454312e-01f, 1.222347e-01f, 4.325416e-02f, 9.566235e-04f, 3.385121e-05f,
					 1.197864e-06f, 4.238777e-08f}},
		{2, 0.0f, {5.725143e-01f, 2.694878e-01f, 1.268505e-01f, 2.985485e-02f, 1.266702e-03f, 2.533405e-05f,
				   5.066809e-07f, 1.013362e-08f}},
		{8, 0.0f, {1.723820e-01f, 2.154775e-01f, 2.693468e-01f, 3.366835e-01f, 4.896009e-03f, 9.792018e-04f,
				   1.958404e-04f, 3.916807e-05f}},
	};
	for (const FCase& Case : Cases)
	{
		TArray<float> Shares;
		FDrop::RarityDistribution(Rarities, Case.Tier, Case.MagicFind, Shares);
		for (int32 Index = 0; Index < FDrop::RarityCount; ++Index)
		{
			const float Want = Case.Shares[Index];
			const float Got = Shares.IsValidIndex(Index) ? Shares[Index] : -1.0f;
			TestTrue(*FString::Printf(TEXT("%s at tier %d, %.0f%% magic find, is %.10f (%.10f)"),
									  *RarityByTierName(RarityByTierRung(Index)), Case.Tier, Case.MagicFind, Want, Got),
					 FMath::Abs(Got - Want) < Want * 1e-4f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRarityByTierHighRollerTest,
	"Cataclysm.RarityByTier.TheHighRollersItemIsLegendaryOrRarerAtEveryTier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * RB4. The High Roller's extra item, rolled from Legendary up (`RollRarityAtLeast`), at tiers 1, 2 and 3 with a Boss's
 * 300%, 5,000 draws each: nothing below Legendary, Legendary and Mythical both seen, and each rung from Legendary up
 * within 0.03 of its share of the ordinary roll from Legendary up (`RarityDistribution`, renormalized). THE OWNER'S
 * EXCEPTION OF 2026-11-24 LAPSED WITH THE CAP: "Exception: exactly Legendary (Recommended)" made the item exactly
 * Legendary where the cap was below it, at tiers 1 and 2. With no cap there is nothing to except it from.
 */
bool FCataclysmRarityByTierHighRollerTest::RunTest(const FString&)
{
	using namespace CataclysmRarityByTierTest;

	UDataTable* Rarities = RarityByTierTable<FCataclysmGearRarityRow>(TEXT("GearRarity.csv"));
	if (!TestNotNull(TEXT("GearRarity.csv loads"), Rarities))
	{
		return false;
	}

	constexpr int32 Draws = 5000;
	const int32 From = static_cast<int32>(ECataclysmRarity::Legendary);
	for (const int32 Tier : {1, 2, 3})
	{
		TArray<float> Shares;
		FDrop::RarityDistribution(Rarities, Tier, 300.0f, Shares);
		float Reachable = 0.0f;
		for (int32 Rung = From; Rung < Shares.Num(); ++Rung)
		{
			Reachable += Shares[Rung];
		}
		if (!TestTrue(*FString::Printf(TEXT("set-up: Legendary or rarer can drop at tier %d"), Tier), Reachable > 0.0f))
		{
			continue;
		}

		TArray<int32> Counts;
		Counts.Init(0, FDrop::RarityCount);
		FRandomStream Stream(28530 + Tier);
		for (int32 Draw = 0; Draw < Draws; ++Draw)
		{
			const int32 Rung = static_cast<int32>(
				FDrop::RollRarityAtLeast(Rarities, Tier, 300.0f, ECataclysmRarity::Legendary, Stream));
			if (Counts.IsValidIndex(Rung))
			{
				++Counts[Rung];
			}
		}
		int32 Below = 0;
		for (int32 Rung = 0; Rung < From; ++Rung)
		{
			Below += Counts[Rung];
		}
		AddInfo(FString::Printf(TEXT("HIGH ROLLER, tier %d: Legendary %d, Mythical %d, Ascendant %d, Cataclysmic %d"),
								Tier, Counts[4], Counts[5], Counts[6], Counts[7]));
		TestEqual(*FString::Printf(TEXT("tier %d: nothing below Legendary"), Tier), Below, 0);
		TestTrue(*FString::Printf(TEXT("**tier %d: Legendary (%d) and Mythical (%d) both drop**"), Tier,
								  Counts[From], Counts[From + 1]),
				 Counts[From] > 0 && Counts[From + 1] > 0);
		for (int32 Rung = From; Rung < Shares.Num(); ++Rung)
		{
			const float Expected = Shares[Rung] / Reachable;
			const float Observed = static_cast<float>(Counts[Rung]) / static_cast<float>(Draws);
			TestEqual(*FString::Printf(TEXT("tier %d: %s in its share (%.3f against %.3f)"), Tier,
									   *RarityByTierName(RarityByTierRung(Rung)), Observed, Expected),
					  Observed, Expected, 0.03f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRarityByTierItemCountTest,
	"Cataclysm.RarityByTier.ATierOneItemRollCountsTheModelsSharesAndArrivesAtPlusZero",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * RB5, THE SEEDED COUNT: whole items rolled through `RollItem`, as a kill rolls them, at tier 1, 50,000 with no magic
 * find and 50,000 at a Boss's 300%. Each item's rarity is read back from what it carries (`RarityOfItem`, the rarity
 * its name shows), not from the roll's answer, and counted against `RarityDistribution`. Every rung with an expected
 * count of 20 or more must land within five standard deviations: at 300% that includes Legendary (about 238) and
 * Mythical (about 42). AND EVERY ITEM ARRIVES AT +0, `GearLevel` and `GearLevelAtDrop` both, because tier 1's best is
 * Masterful, whose gate is 0. CONTROL: at 300% some item is above Masterful, so the +0 check saw one.
 */
bool FCataclysmRarityByTierItemCountTest::RunTest(const FString&)
{
	using namespace CataclysmRarityByTierTest;

	const FRarityByTierTables Tables;
	if (!TestTrue(TEXT("every table loads"), Tables.AllLoaded()))
	{
		return false;
	}

	constexpr int32 Rolls = 50000;
	for (const float MagicFind : {0.0f, 300.0f})
	{
		TArray<int32> Counts;
		Counts.Init(0, FDrop::RarityCount);
		int32 Failed = 0;
		int32 Unreadable = 0;
		int32 AboveZero = 0;
		FRandomStream Stream(MagicFind > 0.0f ? 2853300 : 2853000);
		for (int32 Roll = 0; Roll < Rolls; ++Roll)
		{
			FCataclysmItem Item;
			if (!Tables.Roll(/*Tier=*/1, MagicFind, Stream, Item))
			{
				++Failed;
				continue;
			}
			ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
			if (!UCataclysmItemModifiers::RarityOfItem(Item, Rarity))
			{
				++Unreadable;
				continue;
			}
			++Counts[static_cast<int32>(Rarity)];
			AboveZero += Item.GearLevel != 0 || Item.GearLevelAtDrop != 0 ? 1 : 0;
		}

		TArray<float> Shares;
		FDrop::RarityDistribution(Tables.Rarities, 1, MagicFind, Shares);
		const int32 Counted = Rolls - Failed - Unreadable;
		AddInfo(FString::Printf(
			TEXT("RARITY COUNT, tier 1, %.0f%% magic find, %d items: %d %d %d %d %d %d %d %d (expected %.0f %.0f %.0f "
				 "%.0f %.0f %.0f %.1f %.2f)"),
			MagicFind, Counted, Counts[0], Counts[1], Counts[2], Counts[3], Counts[4], Counts[5], Counts[6], Counts[7],
			Shares[0] * Counted, Shares[1] * Counted, Shares[2] * Counted, Shares[3] * Counted, Shares[4] * Counted,
			Shares[5] * Counted, Shares[6] * Counted, Shares[7] * Counted));
		TestEqual(TEXT("every item rolled"), Failed, 0);
		TestEqual(TEXT("every item's rarity can be read back"), Unreadable, 0);
		TestEqual(*FString::Printf(TEXT("**every tier 1 item arrives at +0, %.0f%% magic find**"), MagicFind),
				  AboveZero, 0);

		int32 AboveMasterful = 0;
		for (int32 Index = 0; Index < FDrop::RarityCount; ++Index)
		{
			AboveMasterful += Index > static_cast<int32>(ECataclysmRarity::Masterful) ? Counts[Index] : 0;
			const double Expected = static_cast<double>(Shares[Index]) * Counted;
			if (Expected < 20.0)
			{
				continue;
			}
			const double Sigma = FMath::Sqrt(Expected * (1.0 - Shares[Index]));
			TestTrue(*FString::Printf(TEXT("%s at tier 1, %.0f%% magic find: %d against %.0f, within five sigma (%.1f)"),
									  *RarityByTierName(RarityByTierRung(Index)), MagicFind, Counts[Index], Expected,
									  Sigma),
					 FMath::Abs(Counts[Index] - Expected) <= 5.0 * Sigma);
		}
		if (MagicFind > 0.0f)
		{
			TestTrue(*FString::Printf(TEXT("control: items above Masterful were rolled at tier 1 (%d)"), AboveMasterful),
					 AboveMasterful > 0);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRarityByTierLiveDropTest,
	"Cataclysm.RarityByTier.AKillAtTierOneDropsAboveMasterfulAtPlusZero",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * RB6. The live path: twenty Cataclysm Boss kills in a world at tier 1, through `SpawnDropsFor` and `SpawnGemsFor`, the
 * functions every new gear drop and gem comes from, at a magic find no character reaches, 60 times the loot quantity
 * for gear and 30,000 times for gems at tier 1: about 7,200 gear items and 6,600 gems. 0.300% of tier 1's roll is
 * above Masterful at that magic find (`loot.rarity_distribution`, with the owner's divisor of 2026-12-16 above the
 * tier's best), about 22 of the gear and 20 of the gems. The tier 8 control keeps 20 and 10,000 times.
 *
 * - Gear and gems above Masterful are on the floor at tier 1.
 * - Every gear item arrives at `ArrivalGearLevel` for tier 1, which is +0 for every rarity.
 * - CONTROL: the same kills at tier 8 leave every gear item at its rarity's own gate, and something above +0, so the
 *   check can see a level.
 *
 * AND THE CATACLYSM BOSS'S ONE PIECE, SET ASIDE BY NAME (issue #2853, the owner's ruling of 2026-11-24: "The next
 * tier's best (Recommended)"), unchanged on 2026-12-16. Each kill also drops it, as the death site does
 * (`SpawnTheCataclysmBossesPieceFor`): one a kill, each exactly the next tier's best and at that rarity's own gate,
 * Legendary at +4 at tier 1. At this magic find a roll from Legendary up would often be rarer than Legendary, so
 * twenty exact pieces say its rarity is given and not rolled.
 */
bool FCataclysmRarityByTierLiveDropTest::RunTest(const FString&)
{
	using namespace CataclysmRarityByTierTest;

	const UDataTable* Rarities = UCataclysmDropRoll::LoadGearRarityTable();
	if (!TestNotNull(TEXT("set-up: the gear rarity table"), Rarities))
	{
		return false;
	}

	struct FLiveFloor
	{
		int32 Gear = 0;
		int32 Gems = 0;
		int32 GearAboveMasterful = 0;
		int32 GemsAboveMasterful = 0;
		int32 GearAtTheWrongLevel = 0;
		int32 HighestGearLevel = -1;
		int32 Unreadable = 0;
		int32 Pieces = 0;
		int32 PiecesRight = 0;
	};

	const auto KillTwenty = [Rarities](int32 Tier, float GearTimes, float GemTimes, FLiveFloor& Out) -> bool
	{
		const CataclysmTestWorld::FScopedDifficultyTier Scoped(Tier);
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };

		FRandomStream Stream(28536);
		constexpr int32 CataclysmBossStep = 5;
		for (int32 Kill = 0; Kill < 20; ++Kill)
		{
			UCataclysmDropSpawner::SpawnDropsFor(World, CataclysmBossStep, /*MagicFind=*/100000.0f,
												 UCataclysmDropRoll::BaselineLootQuantity * GearTimes,
												 FVector(Kill * 400.0f, 0.0f, 40.0f), Stream);
			UCataclysmDropSpawner::SpawnGemsFor(World, CataclysmBossStep, /*MagicFind=*/100000.0f,
												UCataclysmDropRoll::BaselineLootQuantity * GemTimes,
												FVector(Kill * 400.0f, 800.0f, 40.0f), Stream);
			UCataclysmDropSpawner::SpawnTheCataclysmBossesPieceFor(World, CataclysmBossStep, /*MagicFind=*/100000.0f,
																   FVector(Kill * 400.0f, 1600.0f, 40.0f), Stream);
		}

		const int32 Masterful = static_cast<int32>(ECataclysmRarity::Masterful);
		for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
		{
			const ACataclysmDroppedItem* Drop = *It;
			if (!Drop)
			{
				continue;
			}
			if (Drop->bTheCataclysmBossesPiece)
			{
				// SET ASIDE BY NAME: its rarity is given, the next tier's best, and it arrives at that rarity's gate.
				ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
				++Out.Pieces;
				Out.PiecesRight += UCataclysmItemModifiers::RarityOfItem(Drop->Item, Rarity)
					&& Rarity == UCataclysmDropRoll::CataclysmBossPieceRarity(Tier)
					&& Drop->Item.GearLevel == UCataclysmDropRoll::GearLevelGateFor(Rarities, Rarity) ? 1 : 0;
				continue;
			}
			if (Drop->IsGem())
			{
				++Out.Gems;
				Out.GemsAboveMasterful += static_cast<int32>(Drop->GemRarity) > Masterful ? 1 : 0;
				continue;
			}
			if (Drop->Item.Base.IsNone())
			{
				continue;
			}
			ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
			if (!UCataclysmItemModifiers::RarityOfItem(Drop->Item, Rarity))
			{
				++Out.Unreadable;
				continue;
			}
			++Out.Gear;
			Out.GearAboveMasterful += static_cast<int32>(Rarity) > Masterful ? 1 : 0;
			Out.GearAtTheWrongLevel +=
				Drop->Item.GearLevel == UCataclysmDropRoll::ArrivalGearLevel(Rarities, Rarity, Tier) ? 0 : 1;
			Out.HighestGearLevel = FMath::Max(Out.HighestGearLevel, Drop->Item.GearLevel);
		}
		return true;
	};

	FLiveFloor One;
	FLiveFloor Eight;
	if (!TestTrue(TEXT("both worlds were made"), KillTwenty(1, 60.0f, 30000.0f, One) && KillTwenty(8, 20.0f, 10000.0f, Eight)))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("RARITY BY TIER LIVE: tier 1 gear %d (%d above Masterful, highest +%d), gems %d (%d "
								 "above Masterful); tier 8 gear %d (highest +%d); the Cataclysm Boss's pieces %d at "
								 "tier 1 (%d right), %d at tier 8 (%d)"),
							One.Gear, One.GearAboveMasterful, One.HighestGearLevel, One.Gems, One.GemsAboveMasterful,
							Eight.Gear, Eight.HighestGearLevel, One.Pieces, One.PiecesRight, Eight.Pieces,
							Eight.PiecesRight));

	TestTrue(*FString::Printf(TEXT("set-up: the tier 1 kills dropped gear (%d) and gems (%d)"), One.Gear, One.Gems),
			 One.Gear > 0 && One.Gems > 0);
	TestEqual(TEXT("every gear item's rarity can be read back"), One.Unreadable + Eight.Unreadable, 0);
	TestTrue(*FString::Printf(TEXT("**gear above Masterful drops at tier 1 (%d)**"), One.GearAboveMasterful),
			 One.GearAboveMasterful > 0);
	TestTrue(*FString::Printf(TEXT("**and gems (%d)**"), One.GemsAboveMasterful), One.GemsAboveMasterful > 0);
	TestEqual(TEXT("**every tier 1 gear item arrives at tier 1's level for its rarity**"), One.GearAtTheWrongLevel, 0);
	TestEqual(TEXT("**which is +0**"), One.HighestGearLevel, 0);
	TestEqual(TEXT("control: every tier 8 gear item arrives at its rarity's gate"), Eight.GearAtTheWrongLevel, 0);
	TestTrue(*FString::Printf(TEXT("control: something at tier 8 arrives above +0 (highest +%d)"),
							  Eight.HighestGearLevel),
			 Eight.HighestGearLevel > 0);

	TestEqual(TEXT("**one Cataclysm Boss's piece a kill at tier 1**"), One.Pieces, 20);
	TestEqual(TEXT("**each exactly the next tier's best, Legendary, at +4**"), One.PiecesRight, 20);
	TestEqual(TEXT("and at tier 8, each Cataclysmic at +10"), Eight.PiecesRight, 20);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// RB7. The Cataclysm Boss's piece is the next tier's best.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRarityByTierBossPieceRarityTest,
	"Cataclysm.RarityByTier.TheCataclysmBossesPieceIsTheNextTiersBest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * RB7. Issue #2853, the owner's ruling of 2026-11-24, "The next tier's best (Recommended)", unchanged on 2026-12-16:
 * the piece's rarity at each tier, written out, tier 1 Legendary, 2 Mythical, 3 Ascendant, 4 to 8 Cataclysmic; and one
 * rung above the tier's own best wherever that is below Cataclysmic. Fails if `CataclysmBossPieceRarity` gives the
 * tier's own best.
 */
bool FCataclysmRarityByTierBossPieceRarityTest::RunTest(const FString&)
{
	using FDrop = UCataclysmDropRoll;
	const ECataclysmRarity Expected[] = {
		ECataclysmRarity::Legendary, ECataclysmRarity::Mythical, ECataclysmRarity::Ascendant,
		ECataclysmRarity::Cataclysmic, ECataclysmRarity::Cataclysmic, ECataclysmRarity::Cataclysmic,
		ECataclysmRarity::Cataclysmic, ECataclysmRarity::Cataclysmic};
	for (int32 Tier = 1; Tier <= FDrop::DifficultyTiers; ++Tier)
	{
		const ECataclysmRarity Piece = FDrop::CataclysmBossPieceRarity(Tier);
		const ECataclysmRarity Best = FDrop::TierBestRarity(Tier);
		TestEqual(*FString::Printf(TEXT("**tier %d: %s**"), Tier, *FDrop::RowNameFor(Expected[Tier - 1]).ToString()),
				  static_cast<int32>(Piece), static_cast<int32>(Expected[Tier - 1]));
		if (Best != ECataclysmRarity::Cataclysmic)
		{
			TestEqual(*FString::Printf(TEXT("tier %d: one rung above the tier's best"), Tier),
					  static_cast<int32>(Piece), static_cast<int32>(Best) + 1);
		}
	}
	return true;
}

namespace CataclysmRarityByTierTest
{
	/** The Cataclysm Boss's piece spawned once at `Tier` for a kill at `Step`: the drops it put on the floor. */
	TArray<const ACataclysmDroppedItem*> BossPiecesFor(FAutomationTestBase& Test, int32 Tier, int32 Step, int32& OutSpawned,
													   UWorld*& OutWorld)
	{
		TArray<const ACataclysmDroppedItem*> Out;
		OutWorld = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("set-up: a world"), OutWorld))
		{
			return Out;
		}
		FRandomStream Stream(2853 + Tier);
		OutSpawned = UCataclysmDropSpawner::SpawnTheCataclysmBossesPieceFor(OutWorld, Step, /*MagicFind=*/0.0f,
																			 FVector(0.0f, 0.0f, 40.0f), Stream);
		for (TActorIterator<ACataclysmDroppedItem> It(OutWorld); It; ++It)
		{
			Out.Add(*It);
		}
		return Out;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// RB8. A Cataclysm Boss's kill drops one piece of the next tier's best, at its rarity's gate.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRarityByTierBossPieceDropTest,
	"Cataclysm.RarityByTier.ACataclysmBossDropsOnePieceOfTheNextTiersBestAtItsGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * RB8. At tiers 1, 4 and 8, `SpawnTheCataclysmBossesPieceFor` at the Cataclysm Boss's rung, with no magic find, puts
 * exactly one item on the floor: marked `bTheCataclysmBossesPiece`, of the next tier's best rarity (Legendary,
 * Cataclysmic, Cataclysmic), at its rarity's own gear level gate (Legendary +4, Cataclysmic +10). AT TIER 1 THAT IS
 * ABOVE WHAT AN ORDINARY DROP ARRIVES AT: a rolled tier 1 Legendary arrives at +0, and the piece's rarity is given, not
 * rolled, so it arrives at its gate.
 */
bool FCataclysmRarityByTierBossPieceDropTest::RunTest(const FString&)
{
	using namespace CataclysmRarityByTierTest;
	const UDataTable* Rarities = UCataclysmDropRoll::LoadGearRarityTable();
	if (!TestNotNull(TEXT("set-up: the gear rarity table"), Rarities))
	{
		return false;
	}
	for (const int32 Tier : {1, 4, 8})
	{
		const CataclysmTestWorld::FScopedDifficultyTier Scoped(Tier);
		int32 Spawned = 0;
		UWorld* World = nullptr;
		const TArray<const ACataclysmDroppedItem*> Floor =
			BossPiecesFor(*this, Tier, UCataclysmDropSpawner::CataclysmBossRarityStep, Spawned, World);
		ON_SCOPE_EXIT { if (World) { World->DestroyWorld(false); } };
		const ECataclysmRarity Wanted = UCataclysmDropRoll::CataclysmBossPieceRarity(Tier);
		ECataclysmRarity Read = ECataclysmRarity::Everyday;
		const bool bRead = Floor.Num() == 1 && UCataclysmItemModifiers::RarityOfItem(Floor[0]->Item, Read);
		AddInfo(FString::Printf(TEXT("BOSS PIECE: tier %d, %d spawned, %d on the floor, %s +%d"), Tier, Spawned,
								Floor.Num(), bRead ? *UCataclysmDropRoll::RowNameFor(Read).ToString() : TEXT("unread"),
								Floor.Num() == 1 ? Floor[0]->Item.GearLevel : -1));
		TestEqual(*FString::Printf(TEXT("tier %d: one piece"), Tier), Spawned, 1);
		if (!TestEqual(*FString::Printf(TEXT("tier %d: one item on the floor"), Tier), Floor.Num(), 1))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("tier %d: marked as the Cataclysm Boss's piece"), Tier),
				 Floor[0]->bTheCataclysmBossesPiece);
		TestTrue(*FString::Printf(TEXT("**tier %d: of the next tier's best rarity**"), Tier), bRead && Read == Wanted);
		TestEqual(*FString::Printf(TEXT("**tier %d: at its rarity's own gear level gate**"), Tier),
				  Floor[0]->Item.GearLevel, UCataclysmDropRoll::GearLevelGateFor(Rarities, Wanted));
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// RB9. Only the Cataclysm Boss's rung drops the piece.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRarityByTierBossPieceRungTest,
	"Cataclysm.RarityByTier.OnlyTheCataclysmBossesRungDropsThePiece",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * RB9. At tier 1, `SpawnTheCataclysmBossesPieceFor` for every rung below the Cataclysm Boss's, the Boss's included,
 * spawns nothing. CONTROL: at the Cataclysm Boss's rung it spawns one.
 */
bool FCataclysmRarityByTierBossPieceRungTest::RunTest(const FString&)
{
	using namespace CataclysmRarityByTierTest;
	const CataclysmTestWorld::FScopedDifficultyTier Scoped(1);
	for (int32 Step = 0; Step <= UCataclysmDropSpawner::CataclysmBossRarityStep; ++Step)
	{
		int32 Spawned = 0;
		UWorld* World = nullptr;
		const TArray<const ACataclysmDroppedItem*> Floor = BossPiecesFor(*this, 1, Step, Spawned, World);
		ON_SCOPE_EXIT { if (World) { World->DestroyWorld(false); } };
		const bool bTheBossRung = Step == UCataclysmDropSpawner::CataclysmBossRarityStep;
		TestEqual(*FString::Printf(TEXT("%srung %d: %s"), bTheBossRung ? TEXT("CONTROL: ") : TEXT("**"), Step,
								   bTheBossRung ? TEXT("one piece") : TEXT("nothing**")),
				  Floor.Num(), bTheBossRung ? 1 : 0);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// RB10. The arrival level follows the tier.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRarityByTierArrivalTableTest,
	"Cataclysm.RarityByTier.TheArrivalLevelFollowsTheTier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * RB10. `ArrivalGearLevel` for every rarity at every tier, written out from `loot.arrival_gear_level` rather than
 * computed. Everyday to Masterful arrive at +0 everywhere. Legendary, Mythical, Ascendant and Cataclysmic:
 * tier 1 0/0/0/0, tier 2 4/4/4/4, tier 3 4/6/6/6, tier 4 4/6/8/8, tiers 5 to 8 4/6/8/10. Fails if the arrival follows
 * the rarity (the old rule: 4/6/8/10 at every tier), or if it reads one tier off.
 */
bool FCataclysmRarityByTierArrivalTableTest::RunTest(const FString&)
{
	using namespace CataclysmRarityByTierTest;

	UDataTable* Rarities = RarityByTierTable<FCataclysmGearRarityRow>(TEXT("GearRarity.csv"));
	if (!TestNotNull(TEXT("GearRarity.csv loads"), Rarities))
	{
		return false;
	}

	const int32 Expected[8][8] = {
		{0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 4, 4, 4, 4},
		{0, 0, 0, 0, 4, 6, 6, 6},
		{0, 0, 0, 0, 4, 6, 8, 8},
		{0, 0, 0, 0, 4, 6, 8, 10},
		{0, 0, 0, 0, 4, 6, 8, 10},
		{0, 0, 0, 0, 4, 6, 8, 10},
		{0, 0, 0, 0, 4, 6, 8, 10},
	};
	for (int32 Tier = 1; Tier <= FDrop::DifficultyTiers; ++Tier)
	{
		for (int32 Index = 0; Index < FDrop::RarityCount; ++Index)
		{
			TestEqual(*FString::Printf(TEXT("a tier %d %s arrives at +%d"), Tier,
									   *RarityByTierName(RarityByTierRung(Index)), Expected[Tier - 1][Index]),
					  FDrop::ArrivalGearLevel(Rarities, RarityByTierRung(Index), Tier), Expected[Tier - 1][Index]);
		}
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// RB11. A rolled item arrives at its rarity tier's level, and a given rarity at its gate.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRarityByTierRollItemTest,
	"Cataclysm.RarityByTier.ARolledItemArrivesAtItsRarityTiersLevelAndAGivenOneAtItsGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * RB11. Whole items through `RollItem` at difficulty tier 1 with a Boss's 300%, 200 a case:
 * - Legendary to Cataclysmic rolled at tier 1's chances: every one arrives at +0.
 * - The same rolled at tier 2's chances (`RarityTier` 2, as a Cow Level on tier 1 rolls): every one at +4, tier 2's
 *   arrival for all four. So it is the tier the rarity was rolled at that is read, not the tier being played.
 * - A RARITY GIVEN EXACTLY (lowest and highest the same) arrives at its own gate: Legendary +4 and Cataclysmic +10 at
 *   tier 1. That is how the Cataclysm Boss's piece is rolled.
 * CONTROL: the two rolled cases roll something rarer than Legendary, so the level check saw more than one rarity.
 */
bool FCataclysmRarityByTierRollItemTest::RunTest(const FString&)
{
	using namespace CataclysmRarityByTierTest;

	const FRarityByTierTables Tables;
	if (!TestTrue(TEXT("every table loads"), Tables.AllLoaded()))
	{
		return false;
	}

	struct FCase
	{
		const TCHAR* What;
		ECataclysmRarity Lowest;
		ECataclysmRarity Highest;
		int32 RarityTier;
		int32 Level;
	};
	const FCase Cases[] = {
		{TEXT("rolled at tier 1"), ECataclysmRarity::Legendary, ECataclysmRarity::Cataclysmic, 0, 0},
		{TEXT("rolled at tier 2's chances"), ECataclysmRarity::Legendary, ECataclysmRarity::Cataclysmic, 2, 4},
		{TEXT("given exactly Legendary"), ECataclysmRarity::Legendary, ECataclysmRarity::Legendary, 0, 4},
		{TEXT("given exactly Cataclysmic"), ECataclysmRarity::Cataclysmic, ECataclysmRarity::Cataclysmic, 0, 10},
	};
	for (const FCase& Case : Cases)
	{
		FRandomStream Stream(1216);
		int32 Failed = 0;
		int32 WrongRarity = 0;
		int32 WrongLevel = 0;
		int32 AboveLegendary = 0;
		for (int32 Roll = 0; Roll < 200; ++Roll)
		{
			FCataclysmItem Item;
			ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
			if (!Tables.Roll(/*Tier=*/1, /*MagicFind=*/300.0f, Stream, Item, Case.Lowest, Case.Highest,
							 Case.RarityTier)
				|| !UCataclysmItemModifiers::RarityOfItem(Item, Rarity))
			{
				++Failed;
				continue;
			}
			WrongRarity += Rarity < Case.Lowest || Rarity > Case.Highest ? 1 : 0;
			WrongLevel += Item.GearLevel == Case.Level && Item.GearLevelAtDrop == Case.Level ? 0 : 1;
			AboveLegendary += Rarity > ECataclysmRarity::Legendary ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("ROLL ITEM, %s: %d failed, %d of another rarity, %d not at +%d, %d above "
									 "Legendary"),
								Case.What, Failed, WrongRarity, WrongLevel, Case.Level, AboveLegendary));
		TestEqual(*FString::Printf(TEXT("%s: every item rolled"), Case.What), Failed, 0);
		TestEqual(*FString::Printf(TEXT("%s: every item in its rarities"), Case.What), WrongRarity, 0);
		TestEqual(*FString::Printf(TEXT("**%s: every item arrives at +%d**"), Case.What, Case.Level), WrongLevel, 0);
		if (Case.Lowest != Case.Highest)
		{
			TestTrue(*FString::Printf(TEXT("control, %s: something rarer than Legendary was rolled (%d)"), Case.What,
									  AboveLegendary),
					 AboveLegendary > 0);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
