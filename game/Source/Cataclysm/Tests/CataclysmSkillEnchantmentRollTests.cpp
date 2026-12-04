// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

/**
 * Tests for which skill-specific enchantments an item may roll. Issue #2882.
 *
 * THE RULE, the owner's: a weapon rolls skill-specific enchantments only for the skills of its own weapon type and the
 * damage types it carries, and favours them; a ring favours the skills of the weapons held when it drops, and can roll
 * any other skill's at a lower chance; generic enchantments still roll on both; nothing else rolls a skill-specific one.
 * `docs/Skill_Enchantments.md`, "Read this first", item 1, has the owner's words.
 *
 * EVERY DRAW IS SEEDED. A sampling test states its tolerance and the gap it tells apart in multiples of it.
 */

namespace CataclysmSkillEnchantmentRollTest
{
	using FDrop = UCataclysmDropRoll;

	/** Loads a generated table from `game/Data`, so tests read the real data, not a fixture. */
	template <typename RowType>
	UDataTable* LoadTable(const TCHAR* FileName)
	{
		FString Contents;
		const FString Path = FPaths::ProjectDir() / TEXT("Data") / FileName;
		if (!FFileHelper::LoadFileToString(Contents, *Path))
		{
			return nullptr;
		}
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = RowType::StaticStruct();
		if (Table->CreateTableFromCSVString(Contents).Num() > 0)
		{
			return nullptr;
		}
		return Table;
	}

	/**
	 * THE DRAWS DEVELOPMENT MADE, before the skill-specific roll existed. Taken from a run of this test on the commit
	 * that added it, whose code is `origin/development` `b89283e31` with nothing changed but this file; the run printed
	 * each line below as a "GOLDEN" line. One line per pair: slot, seed, pair index, positive row, negative row.
	 *
	 * EMPTY UNTIL THAT RUN. Empty, the test prints the lines and fails, so it cannot pass without them.
	 */
	const TArray<FString>& GoldenPairs()
	{
		static const TArray<FString> Lines = {
		};
		return Lines;
	}

	/** The same for whole chest items: seed, base, gear level, counts, then each pair's positive and negative. */
	const TArray<FString>& GoldenChests()
	{
		static const TArray<FString> Lines = {
		};
		return Lines;
	}

	/** One line describing a draw, in the form the golden lists hold. */
	FString PairLine(const FString& Slot, int32 Seed, int32 Pair, const FCataclysmRolledEnchantment& Rolled)
	{
		return FString::Printf(TEXT("%s|%d|%d|%s|%s"), *Slot, Seed, Pair, *Rolled.Positive.ToString(),
							   *Rolled.Negative.ToString());
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// WHILE NO SKILL ROW IS A CANDIDATE, A SEED DRAWS WHAT IT DREW BEFORE.
//
// A chest and a belt may never roll a skill-specific enchantment, and a weapon whose type the draw is not told has no
// skills of its own, so none of the three has a skill row among its candidates. For them the skill-specific roll must
// change nothing: the same seed must draw the same pairs it drew on development. The whole chest item is checked too,
// so nothing else in `RollItem` moved.
//
// A RING IS NOT HERE ON PURPOSE. Every skill row is a candidate on a ring, at the lower chance, so a ring's draws are
// meant to change.
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillEnchantmentGoldenDrawsTest,
	"Cataclysm.SkillEnchantmentRoll.WhileNoSkillRowIsACandidateASeedDrawsWhatItDrewBefore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillEnchantmentGoldenDrawsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillEnchantmentRollTest;

	UDataTable* Positive = LoadTable<FCataclysmEnchantmentRow>(TEXT("EnchantmentsPositive.csv"));
	UDataTable* Negative = LoadTable<FCataclysmEnchantmentRow>(TEXT("EnchantmentsNegative.csv"));
	UDataTable* Bases = LoadTable<FCataclysmItemBaseRow>(TEXT("ItemBases.csv"));
	UDataTable* Affixes = LoadTable<FCataclysmAffixRow>(TEXT("Affixes.csv"));
	UDataTable* Rarities = LoadTable<FCataclysmGearRarityRow>(TEXT("GearRarity.csv"));
	UDataTable* Sockets = LoadTable<FCataclysmItemSocketRow>(TEXT("ItemSockets.csv"));
	UDataTable* AffixTiers = LoadTable<FCataclysmAffixTierRow>(TEXT("AffixTiers.csv"));
	UDataTable* WeaponSkills = LoadTable<FCataclysmWeaponSkillRow>(TEXT("WeaponSkills.csv"));
	if (!TestTrue(TEXT("set-up: every table loaded"),
				  Positive && Negative && Bases && Affixes && Rarities && Sockets && AffixTiers && WeaponSkills))
	{
		return false;
	}

	const TArray<FString> Slots = {TEXT("Chest"), TEXT("Weapon"), TEXT("Belt")};
	const TArray<int32> Seeds = {2882, 20261204, 7331};
	constexpr int32 PairsPerItem = 4;

	TArray<FString> Pairs;
	for (const FString& Slot : Slots)
	{
		for (const int32 Seed : Seeds)
		{
			FRandomStream Stream(Seed);
			TArray<FCataclysmRolledEnchantment> Rolled;
			if (!TestTrue(FString::Printf(TEXT("a %s drew %d pairs from seed %d"), *Slot, PairsPerItem, Seed),
						  FDrop::RollEnchantments(Positive, Negative, Slot, PairsPerItem, Stream, Rolled)))
			{
				return false;
			}
			for (int32 Pair = 0; Pair < Rolled.Num(); ++Pair)
			{
				Pairs.Add(PairLine(Slot, Seed, Pair, Rolled[Pair]));
			}
		}
	}

	TArray<FString> Chests;
	for (const int32 Seed : Seeds)
	{
		FRandomStream Stream(Seed);
		FCataclysmItem Item;
		if (!TestTrue(FString::Printf(TEXT("a chest rolled from seed %d"), Seed),
					  FDrop::RollItem(Bases, Affixes, Rarities, Sockets, AffixTiers, WeaponSkills, Positive, Negative,
									  TEXT("Chest"), /*DifficultyTier=*/3, /*MagicFind=*/0.0f, Stream, Item)))
		{
			return false;
		}
		FString Line = FString::Printf(TEXT("%d|%s|level %d|%d affixes|%d enchantments"), Seed, *Item.Base.ToString(),
									   Item.GearLevel, Item.Affixes.Num(), Item.EnchantmentCount);
		for (const FCataclysmRolledEnchantment& Each : Item.Enchantments)
		{
			Line += FString::Printf(TEXT("|%s|%s"), *Each.Positive.ToString(), *Each.Negative.ToString());
		}
		Chests.Add(Line);
	}

	// NO GOLDEN LINES YET: print what this build draws, in the form the lists hold, and fail.
	if (GoldenPairs().IsEmpty() || GoldenChests().IsEmpty())
	{
		for (const FString& Line : Pairs)
		{
			AddInfo(FString::Printf(TEXT("GOLDEN PAIR %s"), *Line));
		}
		for (const FString& Line : Chests)
		{
			AddInfo(FString::Printf(TEXT("GOLDEN CHEST %s"), *Line));
		}
		AddError(TEXT("No golden draws are recorded. Take them from this run's GOLDEN lines on the commit that added "
					  "this test, which is development's code."));
		return false;
	}

	TestEqual(TEXT("as many pairs as development drew"), Pairs.Num(), GoldenPairs().Num());
	for (int32 Index = 0; Index < FMath::Min(Pairs.Num(), GoldenPairs().Num()); ++Index)
	{
		TestEqual(FString::Printf(TEXT("pair %d"), Index), Pairs[Index], GoldenPairs()[Index]);
	}
	TestEqual(TEXT("as many chests as development rolled"), Chests.Num(), GoldenChests().Num());
	for (int32 Index = 0; Index < FMath::Min(Chests.Num(), GoldenChests().Num()); ++Index)
	{
		TestEqual(FString::Printf(TEXT("chest %d"), Index), Chests[Index], GoldenChests()[Index]);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
