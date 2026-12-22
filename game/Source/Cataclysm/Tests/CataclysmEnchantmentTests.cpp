// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Interface/CataclysmItemTooltip.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

/**
 * Tests for which enchantments an item carries and what it says about them.
 *
 * WHAT AN ENCHANTMENT IS HERE. A positive and a negative together, filling one
 * of an item's four enchantment slots (slots of their own since 2026-12-09). The project owner ruled on 2026-09-07 that the two
 * halves come as a pair, which the design document's weight table already
 * described -- "Rare -- very powerful effect, severe consequence".
 *
 * AND THE DRAWBACK IS NEVER MILDER THAN THE BENEFIT. The same owner ruled later
 * on 2026-09-07 that the weight column exists "to determine what benefits go
 * with what negatives ... to ensure you can't get the most powerful benefits
 * with negatives that barely do anything", and then chose a FLOOR rather than an
 * exact match: the drawback is drawn from weight 1 up to the benefit's weight.
 * The two halves used to be drawn independently and the design document used to
 * say so; that sentence was removed, because independent draws defeated the goal
 * stated beside them. ADrawbackIsNeverMilderThanItsBenefit below is what holds
 * the rule, and it is the one test here that could not pass before the rule
 * existed. It also fails an exact match, which was offered and rejected.
 *
 * WHAT IS NOT TESTED HERE. What an enchantment DOES, which is tested in
 * CataclysmEnchantmentEffectTests.cpp since issue #45. Uniqueness across all
 * WORN gear is not enforced at equip time -- the rule enforced below is the
 * narrower one that neither half repeats on a single piece.
 *
 * EVERY DRAW IS SEEDED. An unseeded sampling test fails once a month and is then
 * ignored.
 *
 * A TEST THAT DRAWS THOUSANDS OF TIMES MAKES ONE POOL AND DRAWS FROM IT
 * (`RollEnchantmentsFrom`), since 2026-12-21: with a pool made for each draw, as
 * `RollEnchantments` makes one for each item, two of the tests below took 98
 * seconds between them in one whole run. CataclysmEnchantmentPoolTests.cpp checks
 * that the two draw the same pairs from the same seed.
 */

namespace CataclysmEnchantmentTest
{
	using FDrop = UCataclysmDropRoll;

	/** Loads a generated table so tests read the real data, not a fixture. */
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

	UDataTable* Positives()
	{
		return LoadTable<FCataclysmEnchantmentRow>(
			TEXT("EnchantmentsPositive.csv"));
	}

	UDataTable* Negatives()
	{
		return LoadTable<FCataclysmEnchantmentRow>(
			TEXT("EnchantmentsNegative.csv"));
	}

	/** Every table a whole-item roll needs. */
	struct FTables
	{
		UDataTable* Bases = nullptr;
		UDataTable* Affixes = nullptr;
		UDataTable* Rarities = nullptr;
		UDataTable* Sockets = nullptr;
		UDataTable* AffixTiers = nullptr;
		UDataTable* WeaponSkills = nullptr;
		UDataTable* Positive = nullptr;
		UDataTable* Negative = nullptr;

		bool AllPresent() const
		{
			return Bases && Affixes && Rarities && Sockets && AffixTiers
				&& WeaponSkills && Positive && Negative;
		}
	};

	FTables LoadEverything()
	{
		FTables Out;
		Out.Bases = LoadTable<FCataclysmItemBaseRow>(TEXT("ItemBases.csv"));
		Out.Affixes = LoadTable<FCataclysmAffixRow>(TEXT("Affixes.csv"));
		Out.Rarities = LoadTable<FCataclysmGearRarityRow>(TEXT("GearRarity.csv"));
		Out.Sockets = LoadTable<FCataclysmItemSocketRow>(TEXT("ItemSockets.csv"));
		Out.AffixTiers =
			LoadTable<FCataclysmAffixTierRow>(TEXT("AffixTiers.csv"));
		Out.WeaponSkills =
			LoadTable<FCataclysmWeaponSkillRow>(TEXT("WeaponSkills.csv"));
		Out.Positive = Positives();
		Out.Negative = Negatives();
		return Out;
	}

	bool Roll(const FTables& Tables, const FString& Slot, int32 Tier,
			  float MagicFind, FRandomStream& Stream, FCataclysmItem& OutItem)
	{
		return FDrop::RollItem(Tables.Bases, Tables.Affixes, Tables.Rarities,
							   Tables.Sockets, Tables.AffixTiers,
							   Tables.WeaponSkills, Tables.Positive,
							   Tables.Negative, Slot, Tier, MagicFind, Stream,
							   OutItem);
	}

	/** A carried slot holding one item, which is what the tool tip reads. */
	FCataclysmCarriedSlot Carrying(const FCataclysmItem& Item)
	{
		FCataclysmCarriedSlot Slot;
		Slot.Item = Item;
		return Slot;
	}

	/**
	 * Which weight BAND a drawn row belongs to, 1 to 4.
	 *
	 * NOT `FMath::RoundToInt(Row.Weight)`, WHICH IS WRONG FOR A SET ROW. A set
	 * row carries its set identifier of 5 to 18 in the Weight column -- issue
	 * #1443 -- so reading the column directly files a set under a band that does
	 * not exist, and it vanishes from whichever band it should have counted in.
	 *
	 * A SET COUNTS AS WEIGHT 1 BECAUSE THAT IS THE BAND IT SITS IN. The project
	 * owner ruled on 2026-09-08 that sets are drawn "in the same bucket as t1
	 * enchantments", and RollEnchantments weighs each set as one weight 1 row
	 * (since 2026-12-17; before, it sat inside band 1 as one option). A set
	 * drawback counts there too: it is the drawback that arrived with a band 1
	 * benefit, even though it was guaranteed rather than drawn.
	 */
	int32 DrawnBand(const FCataclysmEnchantmentRow& Row)
	{
		return UCataclysmDropRoll::EnchantmentSetId(Row) > 0
			? 1
			: FMath::RoundToInt(Row.Weight);
	}

	/** The row an item records for each set, as a set for fast lookup. */
	TSet<FName> RepresentativesOf(const TArray<FCataclysmEnchantmentSet>& Sets)
	{
		TSet<FName> Out;
		for (const FCataclysmEnchantmentSet& Each : Sets)
		{
			Out.Add(Each.Representative);
		}
		return Out;
	}

	/**
	 * Every set identifier written in one table.
	 *
	 * READ THROUGH EnchantmentSetId RATHER THAN OFF THE Weight COLUMN, so the
	 * tests keep working when issue #1443 moves the identifier into a column of
	 * its own. Reading the column here would make these tests the thing that
	 * blocks that move.
	 */
	TSet<int32> SetIdsIn(const UDataTable* Table)
	{
		TSet<int32> Out;
		if (!Table)
		{
			return Out;
		}
		Table->ForeachRow<FCataclysmEnchantmentRow>(TEXT("SetIdsIn"),
			[&](const FName&, const FCataclysmEnchantmentRow& Row)
			{
				const int32 SetId = UCataclysmDropRoll::EnchantmentSetId(Row);
				if (SetId > 0)
				{
					Out.Add(SetId);
				}
			});
		return Out;
	}
}

// ---------------------------------------------------------------------------
// The weight ladder
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentWeightLadder,
	"Cataclysm.Enchantments.WeightOneIsSixtyFourTimesRarerThanWeightFour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentWeightLadder::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	// THE OWNER'S RULING OF 2026-09-07, as four numbers rather than a shape.
	// Writing them out is the point: a step of 4 applied in the wrong direction
	// gives 64, 16, 4, 1, which is also "a ladder" and is exactly backwards.
	TestEqual(TEXT("weight 1 is the rarest"),
			  FDrop::EnchantmentDrawWeight(1.0f), 1.0f);
	TestEqual(TEXT("weight 2 is four times as common"),
			  FDrop::EnchantmentDrawWeight(2.0f), 4.0f);
	TestEqual(TEXT("weight 3 is sixteen times as common"),
			  FDrop::EnchantmentDrawWeight(3.0f), 16.0f);
	TestEqual(TEXT("weight 4 is sixty-four times as common"),
			  FDrop::EnchantmentDrawWeight(4.0f), 64.0f);

	// A ROW THIS CANNOT PRICE IS TAKEN OUT OF THE DRAW RATHER THAN GUESSED AT.
	// 5 and 18 are the range the 56 set rows carried their set number in until
	// issue #1443 moved it into `SetId`; a weight above 4 is still refused.
	TestEqual(TEXT("weight 0 cannot be drawn"),
			  FDrop::EnchantmentDrawWeight(0.0f), 0.0f);
	TestEqual(TEXT("a set identifier of 5 cannot be drawn"),
			  FDrop::EnchantmentDrawWeight(5.0f), 0.0f);
	TestEqual(TEXT("a set identifier of 18 cannot be drawn"),
			  FDrop::EnchantmentDrawWeight(18.0f), 0.0f);
	TestEqual(TEXT("a fractional weight cannot be drawn"),
			  FDrop::EnchantmentDrawWeight(2.5f), 0.0f);
	TestEqual(TEXT("a negative weight cannot be drawn"),
			  FDrop::EnchantmentDrawWeight(-1.0f), 0.0f);

	return true;
}

// ---------------------------------------------------------------------------
// What may be drawn
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentSetRowsAreNeverDrawn,
	"Cataclysm.Enchantments.ASetRowIsNeverDrawnFromTheOrdinaryPool",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentSetRowsAreNeverDrawn::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	UDataTable* Positive = Positives();
	UDataTable* Negative = Negatives();
	if (!Positive || !Negative)
	{
		AddError(TEXT("Could not load the enchantment tables from game/Data/."));
		return false;
	}

	for (UDataTable* Table : { Positive, Negative })
	{
		// THE POSITIVE CONTROL FIRST. A search that finds nothing proves nothing
		// until the same search has found something: if the tables held no set
		// rows at all, "no set row is a candidate" would pass while testing
		// nothing.
		int32 SetRows = 0;
		int32 SetRowsAtWeightOne = 0;
		Table->ForeachRow<FCataclysmEnchantmentRow>(TEXT("Test"),
			[&](const FName&, const FCataclysmEnchantmentRow& Row)
			{
				if (Row.EnchantmentType.Equals(TEXT("Set"),
											   ESearchCase::IgnoreCase))
				{
					++SetRows;
					SetRowsAtWeightOne += FMath::IsNearlyEqual(Row.Weight, 1.0f) ? 1 : 0;
				}
			});
		if (!TestTrue(TEXT("the table really does hold set rows to exclude"),
					  SetRows > 0))
		{
			return false;
		}
		// AND EVERY ONE OF THEM CARRIES A WEIGHT THE DRAW COULD PRICE, so what
		// keeps them out below is their type and not their weight. Until issue
		// #1443 a set row's weight was its set number, 5 to 18, which the draw
		// prices at nought; since then it is 1, and only the type check in
		// EnchantmentCandidatesFor stands between a set row and the ordinary pool.
		TestEqual(TEXT("every set row carries the ordinary weight 1"),
				  SetRowsAtWeightOne, SetRows);

		TArray<FName> Candidates;
		FDrop::EnchantmentCandidatesFor(Table, TEXT("Chest"), Candidates);
		TestTrue(TEXT("excluding them did not empty the pool"),
				 Candidates.Num() > 0);

		for (const FName& Candidate : Candidates)
		{
			const FCataclysmEnchantmentRow* Row =
				Table->FindRow<FCataclysmEnchantmentRow>(
					Candidate, TEXT("Test"), /*bWarnIfMissing=*/false);
			if (!Row)
			{
				continue;
			}
			if (Row->EnchantmentType.Equals(TEXT("Set"),
											ESearchCase::IgnoreCase))
			{
				AddError(FString::Printf(
					TEXT("'%s' is a set row and is in the ordinary draw. Set "
						 "positives and negatives are paired and guaranteed, so "
						 "a set enters the draw through EnchantmentSetsFor as "
						 "one option, not as loose rows. EnchantmentCandidatesFor "
						 "must leave out every row typed 'Set'."),
					*Candidate.ToString()));
				return false;
			}
		}
	}

	return true;
}

// ---------------------------------------------------------------------------
// Sets
//
// THE DEFECT THESE WERE WRITTEN FOR. 55 authored rows -- 42 positives and 13
// negatives typed `Set` -- could not appear in the game at all. Nothing granted
// them and the draw refused them, on the reading that "paired and guaranteed"
// meant some other mechanism handed a set out whole. No such mechanism was ever
// written.
//
// WHAT A SET IS, ruled by the project owner on 2026-09-08: an enchantment, not
// an item. "It's like giving the player the ability to build a custom set piece
// instead of having it be a specific item." An item that rolls Archon's Aegis
// becomes a piece of it, and wearing two, six or ten such pieces turns on that
// set's 2-piece, 6-piece and 10-piece bonus.
//
// SO A DROP RECORDS MEMBERSHIP AND NOT THE BONUSES. Handing out all three
// positive rows would give a 10-piece bonus to a player wearing one piece.
// `UCataclysmItemModifiers::AccumulateEnchantmentsInto` counts the worn pieces
// and turns each row on at its own threshold; the tests for that are in
// CataclysmEnchantmentSetTests.cpp. The tests here are about the draw alone.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentASetCanBeRolled,
	"Cataclysm.Enchantments.ASetCanBeRolled",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentASetCanBeRolled::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	UDataTable* Positive = Positives();
	UDataTable* Negative = Negatives();
	if (!Positive || !Negative)
	{
		AddError(TEXT("Could not load the enchantment tables from game/Data/."));
		return false;
	}

	TArray<FCataclysmEnchantmentSet> Sets;
	FDrop::EnchantmentSetsFor(Positive, Negative, TEXT("Chest"), Sets);

	// THE POSITIVE CONTROL. Without it, "a set was rolled" could pass on a
	// table holding no sets by rolling nothing and finding nothing.
	if (!TestTrue(TEXT("the data really does hold complete sets to draw"),
				  Sets.Num() > 0))
	{
		return false;
	}

	const TSet<FName> SetRepresentatives = RepresentativesOf(Sets);

	// ENOUGH DRAWS THAT ZERO WOULD MEAN SOMETHING. A set is about one draw in
	// 150, so 4,000 pairs expects about 26. Seeded, because an unseeded
	// sampling test fails once a month and is then ignored.
	const FCataclysmEnchantmentPool Pool = FDrop::EnchantmentPoolFor(Positive, Negative, TEXT("Chest"));
	FRandomStream Stream(20260908);
	int32 SetsSeen = 0;
	int32 PairsDrawn = 0;
	for (int32 Item = 0; Item < 4000; ++Item)
	{
		TArray<FCataclysmRolledEnchantment> Rolled;
		if (!FDrop::RollEnchantmentsFrom(Pool, 1, Stream, Rolled))
		{
			AddError(TEXT("A one-enchantment roll on a chest failed."));
			return false;
		}
		for (const FCataclysmRolledEnchantment& Each : Rolled)
		{
			++PairsDrawn;
			if (SetRepresentatives.Contains(Each.Positive))
			{
				++SetsSeen;
			}
		}
	}

	// THE DEFECT ITSELF. Before 2026-09-08 this was zero however many were
	// drawn, because EnchantmentSuitsSlot refused every set row.
	if (!TestTrue(
			FString::Printf(
				TEXT("a set can be rolled (saw %d in %d pairs drawn from %d "
					 "complete sets)"),
				SetsSeen, PairsDrawn, Sets.Num()),
			SetsSeen > 0))
	{
		return false;
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentSetBringsItsOwnDrawback,
	"Cataclysm.Enchantments.ASetArrivesWithItsOwnDrawbackAndNotADrawnOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentSetBringsItsOwnDrawback::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	UDataTable* Positive = Positives();
	UDataTable* Negative = Negatives();
	if (!Positive || !Negative)
	{
		AddError(TEXT("Could not load the enchantment tables from game/Data/."));
		return false;
	}

	TArray<FCataclysmEnchantmentSet> Sets;
	FDrop::EnchantmentSetsFor(Positive, Negative, TEXT("Chest"), Sets);
	if (!TestTrue(TEXT("the data really does hold complete sets to draw"),
				  Sets.Num() > 0))
	{
		return false;
	}

	// WHICH DRAWBACK EACH SET OWES, so a wrong pairing is caught by name rather
	// than by the pair merely being non-empty.
	TMap<FName, FName> DrawbackFor;
	for (const FCataclysmEnchantmentSet& Each : Sets)
	{
		DrawbackFor.Add(Each.Representative, Each.Negative);
	}

	const FCataclysmEnchantmentPool Pool = FDrop::EnchantmentPoolFor(Positive, Negative, TEXT("Chest"));
	FRandomStream Stream(775533);
	int32 Checked = 0;
	for (int32 Item = 0; Item < 4000; ++Item)
	{
		TArray<FCataclysmRolledEnchantment> Rolled;
		if (!FDrop::RollEnchantmentsFrom(Pool, 4, Stream, Rolled))
		{
			AddError(TEXT("A four-enchantment roll on a chest failed."));
			return false;
		}
		for (const FCataclysmRolledEnchantment& Each : Rolled)
		{
			const FName* Owed = DrawbackFor.Find(Each.Positive);
			if (!Owed)
			{
				continue;
			}
			++Checked;
			if (Each.Negative != *Owed)
			{
				AddError(FString::Printf(
					TEXT("'%s' is a set and arrived with drawback '%s'. A set "
						 "is paired and guaranteed, so it owes '%s' and never "
						 "a drawback drawn from the ordinary pool."),
					*Each.Positive.ToString(), *Each.Negative.ToString(),
					*Owed->ToString()));
				return false;
			}
		}
	}

	// THE POSITIVE CONTROL AGAIN, in its own right: a loop that never entered
	// its body would report every pairing correct.
	if (!TestTrue(
			FString::Printf(TEXT("at least one set was drawn to check (%d)"),
							Checked),
			Checked > 0))
	{
		return false;
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentSetNeedsBothHalves,
	"Cataclysm.Enchantments.ASetWithNoDrawbackWrittenIsNotOffered",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentSetNeedsBothHalves::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	UDataTable* Positive = Positives();
	UDataTable* Negative = Negatives();
	if (!Positive || !Negative)
	{
		AddError(TEXT("Could not load the enchantment tables from game/Data/."));
		return false;
	}

	// WRITTEN AGAINST THE RULE AND NOT AGAINST TODAY'S DATA. Set 15, Shard of
	// Anarchy, has three positive rows and no negative row, in
	// game/Data/EnchantmentsNegative.csv and in the design workbook alike, and
	// issue #1494 is that drawback being written. Naming 15 here would make
	// this test fail on the day the gap is closed, which is exactly backwards.
	// So it compares the offered sets against the identifiers present in both
	// tables, and closing the gap moves both sides together.
	const TSet<int32> WithPositives = SetIdsIn(Positive);
	const TSet<int32> WithNegatives = SetIdsIn(Negative);
	const TSet<int32> Complete = WithPositives.Intersect(WithNegatives);

	if (!TestTrue(TEXT("the data really does hold set rows on both sides"),
				  WithPositives.Num() > 0 && WithNegatives.Num() > 0))
	{
		return false;
	}

	TArray<FCataclysmEnchantmentSet> Sets;
	FDrop::EnchantmentSetsFor(Positive, Negative, TEXT("Chest"), Sets);

	TSet<int32> Offered;
	for (const FCataclysmEnchantmentSet& Each : Sets)
	{
		Offered.Add(Each.SetId);

		// EVERY OFFERED SET IS WHOLE. This is the half that would still hold if
		// the intersection above were computed wrongly.
		TestTrue(FString::Printf(
					 TEXT("set %d is offered and carries a drawback"), Each.SetId),
				 !Each.Negative.IsNone());
		TestTrue(FString::Printf(
					 TEXT("set %d is offered and carries positives"), Each.SetId),
				 Each.Positives.Num() > 0);
		TestTrue(FString::Printf(
					 TEXT("set %d records one of its own rows"), Each.SetId),
				 Each.Positives.Contains(Each.Representative));
	}

	TestTrue(FString::Printf(
				 TEXT("exactly the sets written on both sides are offered "
					  "(%d offered, %d complete in the data)"),
				 Offered.Num(), Complete.Num()),
			 Offered.Difference(Complete).Num() == 0
				 && Complete.Difference(Offered).Num() == 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentEverySetIsReachable,
	"Cataclysm.Enchantments.EveryCompleteSetCanBeDrawnAndNotJustSome",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentEverySetIsReachable::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	UDataTable* Positive = Positives();
	UDataTable* Negative = Negatives();
	if (!Positive || !Negative)
	{
		AddError(TEXT("Could not load the enchantment tables from game/Data/."));
		return false;
	}

	TArray<FCataclysmEnchantmentSet> Sets;
	FDrop::EnchantmentSetsFor(Positive, Negative, TEXT("Chest"), Sets);
	if (!TestTrue(TEXT("the data really does hold complete sets to draw"),
				  Sets.Num() > 0))
	{
		return false;
	}

	// ONE SET BEING REACHABLE IS NOT ALL OF THEM BEING REACHABLE. A draw that
	// always picked the first option would pass ASetCanBeRolled and fail here.
	TMap<FName, int32> SeenByRepresentative;
	for (const FCataclysmEnchantmentSet& Each : Sets)
	{
		SeenByRepresentative.Add(Each.Representative, 0);
	}

	const FCataclysmEnchantmentPool Pool = FDrop::EnchantmentPoolFor(Positive, Negative, TEXT("Chest"));
	FRandomStream Stream(4242);
	for (int32 Item = 0; Item < 30000; ++Item)
	{
		TArray<FCataclysmRolledEnchantment> Rolled;
		if (!FDrop::RollEnchantmentsFrom(Pool, 1, Stream, Rolled))
		{
			AddError(TEXT("A one-enchantment roll on a chest failed."));
			return false;
		}
		for (const FCataclysmRolledEnchantment& Each : Rolled)
		{
			if (int32* Count = SeenByRepresentative.Find(Each.Positive))
			{
				++(*Count);
			}
		}
	}

	for (const TPair<FName, int32>& Each : SeenByRepresentative)
	{
		TestTrue(FString::Printf(TEXT("'%s' was drawn at least once (%d)"),
								 *Each.Key.ToString(), Each.Value),
				 Each.Value > 0);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentSetsShareTheWeightOneBand,
	"Cataclysm.Enchantments.SetsShareTheWeightOneBandRatherThanAddingAFifth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentSetsShareTheWeightOneBand::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	UDataTable* Positive = Positives();
	UDataTable* Negative = Negatives();
	if (!Positive || !Negative)
	{
		AddError(TEXT("Could not load the enchantment tables from game/Data/."));
		return false;
	}

	TArray<FCataclysmEnchantmentSet> Sets;
	FDrop::EnchantmentSetsFor(Positive, Negative, TEXT("Chest"), Sets);
	TArray<TArray<FName>> ByWeight;
	FDrop::EnchantmentCandidatesByWeight(Positive, TEXT("Chest"), ByWeight);
	const int32 OrdinaryWeightOne = ByWeight[0].Num();

	if (!TestTrue(TEXT("there are both sets and ordinary weight 1 rows"),
				  Sets.Num() > 0 && OrdinaryWeightOne > 0))
	{
		return false;
	}

	const TSet<FName> SetRepresentatives = RepresentativesOf(Sets);
	TSet<FName> WeightOneRows(ByWeight[0]);

	const FCataclysmEnchantmentPool Pool = FDrop::EnchantmentPoolFor(Positive, Negative, TEXT("Chest"));
	FRandomStream Stream(90807);
	int32 SetsSeen = 0;
	int32 WeightOneSeen = 0;
	const int32 Draws = 60000;
	for (int32 Item = 0; Item < Draws; ++Item)
	{
		TArray<FCataclysmRolledEnchantment> Rolled;
		if (!FDrop::RollEnchantmentsFrom(Pool, 1, Stream, Rolled))
		{
			AddError(TEXT("A one-enchantment roll on a chest failed."));
			return false;
		}
		for (const FCataclysmRolledEnchantment& Each : Rolled)
		{
			if (SetRepresentatives.Contains(Each.Positive))
			{
				++SetsSeen;
			}
			else if (WeightOneRows.Contains(Each.Positive))
			{
				++WeightOneSeen;
			}
		}
	}

	// THE WHOLE BAND TAKES WHAT ITS ROWS WEIGH ON A CHEST. Since slot-specific
	// enchantments (2026-12-17) each row is weighed on its own
	// (`EnchantmentRowDrawWeight`) and a set as one weight 1 row, so weight 1
	// comes up at 1.2% over the whole table, and on one slot at what its rows
	// there weigh against every row there. Until then this checked 1.2% on a
	// chest, which was true while a band was drawn first.
	TArray<FCataclysmEnchantmentSet> EverySet;
	FDrop::EveryEnchantmentSet(Positive, Negative, EverySet);
	TArray<int32> RowsPerBand;
	FDrop::EnchantmentRowsPerBand(Positive, EverySet.Num(), RowsPerBand);
	float BandWeight = static_cast<float>(Sets.Num())
		* FDrop::EnchantmentDrawWeight(FDrop::LowestEnchantmentWeight) / static_cast<float>(RowsPerBand[0]);
	float TotalWeight = BandWeight;
	for (int32 Band = 0; Band < ByWeight.Num(); ++Band)
	{
		for (const FName& Key : ByWeight[Band])
		{
			const FCataclysmEnchantmentRow* Row = Positive->FindRow<FCataclysmEnchantmentRow>(Key, TEXT("Test"), false);
			const float Weight = Row ? FDrop::EnchantmentRowDrawWeight(*Row, TEXT("Chest"), RowsPerBand) : 0.0f;
			TotalWeight += Weight;
			BandWeight += Band == 0 ? Weight : 0.0f;
		}
	}
	const float ExpectedBandShare = TotalWeight > 0.0f ? BandWeight / TotalWeight : 0.0f;
	const float BandShare =
		static_cast<float>(SetsSeen + WeightOneSeen) / static_cast<float>(Draws);
	TestTrue(FString::Printf(
				 TEXT("the weight 1 band takes what its rows weigh on a chest "
					  "(expected %.2f%%, saw %.2f%% over %d)"),
				 ExpectedBandShare * 100.0f, BandShare * 100.0f, Draws),
			 ExpectedBandShare > 0.0f && FMath::Abs(BandShare - ExpectedBandShare) < 0.005f);

	// AND THE BAND IS SHARED IN PROPORTION TO THE OPTIONS IN IT. A set weighs
	// what one weight 1 row does, so the split follows the counts and not a
	// separate frequency.
	const float ExpectedSetShare = static_cast<float>(Sets.Num())
		/ static_cast<float>(Sets.Num() + OrdinaryWeightOne);
	const float ActualSetShare = SetsSeen + WeightOneSeen > 0
		? static_cast<float>(SetsSeen)
			/ static_cast<float>(SetsSeen + WeightOneSeen)
		: 0.0f;
	TestTrue(FString::Printf(
				 TEXT("sets take their share of the band by count "
					  "(expected %.2f, saw %.2f from %d sets and %d rows)"),
				 ExpectedSetShare, ActualSetShare, Sets.Num(),
				 OrdinaryWeightOne),
			 FMath::Abs(ActualSetShare - ExpectedSetShare) < 0.08f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentSlotTagBinds,
	"Cataclysm.Enchantments.AWeaponOnlyEnchantmentCannotRollOnABelt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentSlotTagBinds::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	UDataTable* Positive = Positives();
	if (!Positive)
	{
		AddError(TEXT("Could not load EnchantmentsPositive.csv."));
		return false;
	}

	// THE ROWS THAT CARRY `Item.Slot.Weapon`, found rather than named, so this
	// keeps working as rows are written. The project owner ruled on 2026-09-07
	// that tags say what an enchantment AFFECTS and not where it may sit; an
	// `Item.Slot.` tag is the exception. Since 2026-12-16 one of them, "Your hits
	// cannot be evaded", also carries `Item.Slot.Gloves`; it is still kept off a
	// belt, which is all this test reads.
	// ONLY ROWS THAT COULD BE DRAWN AT ALL. A set row is excluded for its own
	// reason and would otherwise be counted here and missing from both pools,
	// which would break the arithmetic at the end of this test with a message
	// about slots that had nothing to do with slots. No set row carries a slot
	// tag today; this is so that one added later fails somewhere that explains
	// itself.
	TArray<FName> WeaponOnly;
	Positive->ForeachRow<FCataclysmEnchantmentRow>(TEXT("Test"),
		[&](const FName& Key, const FCataclysmEnchantmentRow& Row)
		{
			const bool bDrawable =
				!Row.EnchantmentType.Equals(TEXT("Set"),
											ESearchCase::IgnoreCase)
				&& FDrop::EnchantmentDrawWeight(Row.Weight) > 0.0f;
			// NAMING THE WEAPON AND NOT THE BELT. Since slot-specific enchantments (2026-12-17) every ordinary row
			// names its slots, and a row such as the any-gem socket names all eleven, the belt among them.
			if (bDrawable
				&& Row.Tags.Contains(TEXT("Item.Slot.Weapon"), ESearchCase::IgnoreCase)
				&& !Row.Tags.Contains(TEXT("Item.Slot.Belt"), ESearchCase::IgnoreCase))
			{
				WeaponOnly.Add(Key);
			}
		});

	// THE POSITIVE CONTROL. Without it this passes on an empty list.
	if (!TestTrue(TEXT("the data really does carry weapon-only enchantments"),
				  WeaponOnly.Num() > 0))
	{
		return false;
	}

	TArray<FName> OnAWeapon;
	TArray<FName> OnABelt;
	FDrop::EnchantmentCandidatesFor(Positive, TEXT("Weapon"), OnAWeapon);
	FDrop::EnchantmentCandidatesFor(Positive, TEXT("Belt"), OnABelt);

	for (const FName& Row : WeaponOnly)
	{
		TestTrue(FString::Printf(TEXT("'%s' can roll on a weapon"),
								 *Row.ToString()),
				 OnAWeapon.Contains(Row));
		TestFalse(FString::Printf(TEXT("'%s' cannot roll on a belt"),
								  *Row.ToString()),
				  OnABelt.Contains(Row));
	}

	// AND A BELT DRAWS EXACTLY WHAT NAMES IT. Since slot-specific enchantments (2026-12-17) every ordinary row names
	// the slots it rolls on, read here as text rather than through `EnchantmentSuitsSlot`, so the two readers are not
	// one. Every row a belt draws names `Item.Slot.Belt`; every drawable row naming it is drawn. Until that change this
	// said a belt draws from nearly the whole pool, which was true while almost no row named a slot.
	int32 NamingTheBelt = 0;
	Positive->ForeachRow<FCataclysmEnchantmentRow>(TEXT("Test"),
		[&](const FName& Key, const FCataclysmEnchantmentRow& Row)
		{
			const bool bDrawable = !Row.EnchantmentType.Equals(TEXT("Set"), ESearchCase::IgnoreCase)
				&& FDrop::EnchantmentDrawWeight(Row.Weight) > 0.0f;
			const bool bNamesTheBelt = Row.Tags.Contains(TEXT("Item.Slot.Belt"), ESearchCase::IgnoreCase);
			if (bDrawable && bNamesTheBelt)
			{
				++NamingTheBelt;
				TestTrue(FString::Printf(TEXT("'%s' names the belt and a belt draws it"), *Key.ToString()),
						 OnABelt.Contains(Key));
			}
			if (OnABelt.Contains(Key))
			{
				TestTrue(FString::Printf(TEXT("'%s' is drawn on a belt and names it"), *Key.ToString()), bNamesTheBelt);
			}
		});
	TestTrue(TEXT("control: rows name the belt"), NamingTheBelt > 0);
	TestTrue(TEXT("control: a belt draws fewer rows than a weapon"), OnABelt.Num() < OnAWeapon.Num());

	return true;
}

// ---------------------------------------------------------------------------
// What a drop carries
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentCountMatchesRarity,
	"Cataclysm.Enchantments.ADroppedItemCarriesAsManyEnchantmentsAsItsRaritySays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentCountMatchesRarity::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	const FTables Tables = LoadEverything();
	if (!Tables.AllPresent())
	{
		AddError(TEXT("Could not load every table a drop needs."));
		return false;
	}

	// HIGH MAGIC FIND AND THE DEEPEST TIER, so the enchanted rarities actually
	// appear. Measured at zero magic find on tier 1 this test would roll almost
	// nothing but Everyday items and prove nothing about enchantments at all.
	FRandomStream Stream(20260907);
	int32 WithEnchantments = 0;

	for (int32 Try = 0; Try < 400; ++Try)
	{
		FCataclysmItem Item;
		if (!Roll(Tables, TEXT("Chest"), 8, 500.0f, Stream, Item))
		{
			AddError(FString::Printf(TEXT("Roll %d failed outright."), Try));
			return false;
		}

		if (Item.Enchantments.Num() != Item.EnchantmentCount)
		{
			AddError(FString::Printf(
				TEXT("An item says it carries %d enchantments and names %d. "
					 "The count is what rarity is read from, so the two cannot "
					 "disagree on a dropped item."),
				Item.EnchantmentCount, Item.Enchantments.Num()));
			return false;
		}

		if (Item.EnchantmentCount > 0)
		{
			++WithEnchantments;
		}

		for (const FCataclysmRolledEnchantment& Rolled : Item.Enchantments)
		{
			TestFalse(TEXT("the positive half is named"),
					  Rolled.Positive.IsNone());
			TestFalse(TEXT("the negative half is named"),
					  Rolled.Negative.IsNone());

			if (!Tables.Positive->FindRow<FCataclysmEnchantmentRow>(
					Rolled.Positive, TEXT("Test"), /*bWarnIfMissing=*/false))
			{
				AddError(FString::Printf(
					TEXT("'%s' is not a row of EnchantmentsPositive.csv."),
					*Rolled.Positive.ToString()));
				return false;
			}
			if (!Tables.Negative->FindRow<FCataclysmEnchantmentRow>(
					Rolled.Negative, TEXT("Test"), /*bWarnIfMissing=*/false))
			{
				AddError(FString::Printf(
					TEXT("'%s' is not a row of EnchantmentsNegative.csv."),
					*Rolled.Negative.ToString()));
				return false;
			}
		}
	}

	// THE CONTROL: without this the whole loop passes on 400 Everyday items,
	// every one of which carries no enchantment and agrees with itself.
	TestTrue(TEXT("at least some of the 400 drops carried an enchantment"),
			 WithEnchantments > 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentNoHalfRepeats,
	"Cataclysm.Enchantments.NeitherHalfRepeatsOnOnePiece",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentNoHalfRepeats::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	UDataTable* Positive = Positives();
	UDataTable* Negative = Negatives();
	if (!Positive || !Negative)
	{
		AddError(TEXT("Could not load the enchantment tables."));
		return false;
	}

	// FOUR PAIRS IS WHAT A CATACLYSMIC PIECE HOLDS, which is the most any item
	// can, so it is the case where a repeat is likeliest.
	FRandomStream Stream(4041);
	for (int32 Try = 0; Try < 500; ++Try)
	{
		TArray<FCataclysmRolledEnchantment> Rolled;
		if (!FDrop::RollEnchantments(Positive, Negative, TEXT("Chest"), 4,
									 Stream, Rolled))
		{
			AddError(FString::Printf(
				TEXT("Roll %d could not fill four enchantments."), Try));
			return false;
		}

		if (Rolled.Num() != 4)
		{
			AddError(FString::Printf(TEXT("Asked for four and got %d."),
									 Rolled.Num()));
			return false;
		}

		TSet<FName> SeenPositives;
		TSet<FName> SeenNegatives;
		for (const FCataclysmRolledEnchantment& One : Rolled)
		{
			bool bAlready = false;
			SeenPositives.Add(One.Positive, &bAlready);
			if (bAlready)
			{
				AddError(FString::Printf(
					TEXT("'%s' appears twice on one piece. A player reading the "
						 "same line twice would think the item was broken."),
					*One.Positive.ToString()));
				return false;
			}
			SeenNegatives.Add(One.Negative, &bAlready);
			if (bAlready)
			{
				AddError(FString::Printf(
					TEXT("The drawback '%s' appears twice on one piece."),
					*One.Negative.ToString()));
				return false;
			}
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentWeightIsApplied,
	"Cataclysm.Enchantments.ACommonEnchantmentIsDrawnFarMoreOftenThanARareOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentWeightIsApplied::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	UDataTable* Positive = Positives();
	UDataTable* Negative = Negatives();
	if (!Positive || !Negative)
	{
		AddError(TEXT("Could not load the enchantment tables."));
		return false;
	}

	// WHAT THIS CATCHES THAT THE LADDER TEST DOES NOT. EnchantmentDrawWeight can
	// be perfectly right while RollEnchantments ignores it and picks uniformly.
	// Only a sample can tell those apart.
	const FCataclysmEnchantmentPool Pool = FDrop::EnchantmentPoolFor(Positive, Negative, TEXT("Chest"));
	FRandomStream Stream(90712);
	TMap<int32, int32> DrawsByWeight;
	constexpr int32 Draws = 4000;

	for (int32 Try = 0; Try < Draws; ++Try)
	{
		TArray<FCataclysmRolledEnchantment> Rolled;
		if (!FDrop::RollEnchantmentsFrom(Pool, 1, Stream, Rolled))
		{
			AddError(TEXT("A single enchantment could not be drawn."));
			return false;
		}

		const FCataclysmEnchantmentRow* Row =
			Positive->FindRow<FCataclysmEnchantmentRow>(
				Rolled[0].Positive, TEXT("Test"), /*bWarnIfMissing=*/false);
		if (!Row)
		{
			AddError(TEXT("A drawn row is not in the table."));
			return false;
		}
		++DrawsByWeight.FindOrAdd(DrawnBand(*Row));
	}

	const int32 Rarest = DrawsByWeight.FindRef(1);
	const int32 Commonest = DrawsByWeight.FindRef(4);

	// EACH ROW IS PRICED BY ITS BAND'S SHARE OF THE TABLE (2026-12-17), so on a
	// chest weight 4 comes up about 25 times as often as weight 1, sets
	// included. Ten is a floor well clear of sampling noise at 4,000 draws and
	// well clear of the 0.7 a uniform draw over the four bands would give.
	TestTrue(FString::Printf(
				 TEXT("weight 4 was drawn far more than weight 1: %d against %d"),
				 Commonest, Rarest),
			 Commonest > Rarest * 10);

	// AND THE RARE ONE IS STILL REACHABLE. A ladder steep enough to make weight
	// 1 unreachable would pass the line above and be wrong.
	TestTrue(TEXT("weight 1 is rare and not impossible"), Rarest > 0);

	// EVERY RUNG STEPS, WHICH THE ROW COUNTS USED TO CANCEL. This is the half of
	// the ruling the shipped code did not deliver: pricing each ROW at 1/4/16/64
	// meant 113 weight 3 rows against 28 weight 4 rows came out at 42.5% and
	// 42.1% of draws, so a "Moderate" enchantment and a "Common" one were met
	// equally often. Pricing each row by its band's frequency SHARED over the
	// table's rows at that band (since 2026-12-17; from #1457 until then, the
	// band was drawn first) makes weight 4 four times weight 3 over the whole
	// table whatever the sheet does, and about four and a half times on a
	// chest. Two is a floor with room for sampling noise.
	const int32 Moderate = DrawsByWeight.FindRef(3);
	const int32 Uncommon = DrawsByWeight.FindRef(2);
	TestTrue(FString::Printf(
				 TEXT("weight 4 outnumbers weight 3: %d against %d"),
				 Commonest, Moderate),
			 Commonest > Moderate * 2);
	TestTrue(FString::Printf(
				 TEXT("weight 3 outnumbers weight 2: %d against %d"),
				 Moderate, Uncommon),
			 Moderate > Uncommon * 2);

	// AND THE FOUR SHARES ARE WHAT THE CHEST'S ROWS WEIGH. Since slot-specific
	// enchantments (2026-12-17) each row is weighed on its own
	// (`EnchantmentRowDrawWeight`): its band's 1, 4, 16 or 64 shared over the
	// rows the whole table writes at that band, and a set as one weight 1 row.
	// So 1.2%, 4.7%, 18.8% and 75.3% are the shares over the whole table, and a
	// chest's are what its own rows weigh, worked out here from the game's
	// functions. Until then a band was drawn first and a chest drew the ladder
	// exactly; the 14 sets now make weight 1 about 3% of a chest's benefits.
	//
	// THE TOLERANCES ARE WIDE ENOUGH FOR SAMPLING NOISE AND NARROW ENOUGH TO
	// EXCLUDE THE WRONG ANSWERS: drawing the bands uniformly would give 1000
	// each, and weighing every row alike would put weight 4 under half.
	TArray<FCataclysmEnchantmentSet> ChestSets;
	FDrop::EnchantmentSetsFor(Positive, Negative, TEXT("Chest"), ChestSets);
	TArray<FCataclysmEnchantmentSet> EverySet;
	FDrop::EveryEnchantmentSet(Positive, Negative, EverySet);
	TArray<int32> PositiveRowsPerBand;
	TArray<int32> NegativeRowsPerBand;
	FDrop::EnchantmentRowsPerBand(Positive, EverySet.Num(), PositiveRowsPerBand);
	FDrop::EnchantmentRowsPerBand(Negative, 0, NegativeRowsPerBand);
	auto BandWeights = [](const UDataTable* Table, const TArray<int32>& RowsPerBand)
	{
		TArray<TArray<FName>> ByWeight;
		FDrop::EnchantmentCandidatesByWeight(Table, TEXT("Chest"), ByWeight);
		TArray<float> Out;
		for (const TArray<FName>& Band : ByWeight)
		{
			float Sum = 0.0f;
			for (const FName& Key : Band)
			{
				const FCataclysmEnchantmentRow* Row = Table->FindRow<FCataclysmEnchantmentRow>(Key, TEXT("Test"), false);
				Sum += Row ? FDrop::EnchantmentRowDrawWeight(*Row, TEXT("Chest"), RowsPerBand) : 0.0f;
			}
			Out.Add(Sum);
		}
		return Out;
	};
	const TArray<float> Benefit = BandWeights(Positive, PositiveRowsPerBand);
	const TArray<float> Drawback = BandWeights(Negative, NegativeRowsPerBand);
	const float SetMass = static_cast<float>(ChestSets.Num()) / static_cast<float>(PositiveRowsPerBand[0]);
	const float BenefitTotal = Benefit[0] + Benefit[1] + Benefit[2] + Benefit[3] + SetMass;
	TArray<float> BenefitShare;
	TArray<float> DrawbackShare = {SetMass / BenefitTotal, 0.0f, 0.0f, 0.0f};
	for (int32 Band = 0; Band < 4; ++Band)
	{
		BenefitShare.Add((Benefit[Band] + (Band == 0 ? SetMass : 0.0f)) / BenefitTotal);
		float AtOrBelow = 0.0f;
		for (int32 Lower = 0; Lower <= Band; ++Lower)
		{
			AtOrBelow += Drawback[Lower];
		}
		for (int32 Lower = 0; Lower <= Band && AtOrBelow > 0.0f; ++Lower)
		{
			DrawbackShare[Lower] += Benefit[Band] / BenefitTotal * Drawback[Lower] / AtOrBelow;
		}
	}
	AddInfo(FString::Printf(TEXT("CHEST SHARES: benefits %.2f/%.2f/%.2f/%.2f%%, drawbacks %.2f/%.2f/%.2f/%.2f%%"),
							100.0f * BenefitShare[0], 100.0f * BenefitShare[1], 100.0f * BenefitShare[2],
							100.0f * BenefitShare[3], 100.0f * DrawbackShare[0], 100.0f * DrawbackShare[1],
							100.0f * DrawbackShare[2], 100.0f * DrawbackShare[3]));
	auto CheckShare = [&](const TCHAR* Half, int32 Weight, int32 Observed,
						  float ExpectedShare, float Tolerance)
	{
		const float Expected = ExpectedShare * static_cast<float>(Draws);
		const float Low = Expected * (1.0f - Tolerance);
		const float High = Expected * (1.0f + Tolerance);
		TestTrue(FString::Printf(
					 TEXT("weight %d %s took %d of %d draws (%.2f%%), and the "
						  "row weights give %.2f%% -- expected %.0f to %.0f"),
					 Weight, Half, Observed, Draws,
					 100.0f * static_cast<float>(Observed)
						 / static_cast<float>(Draws),
					 100.0f * ExpectedShare, Low, High),
				 static_cast<float>(Observed) >= Low
					 && static_cast<float>(Observed) <= High);
	};

	CheckShare(TEXT("benefits"), 1, Rarest, BenefitShare[0], 0.40f);
	CheckShare(TEXT("benefits"), 2, Uncommon, BenefitShare[1], 0.40f);
	CheckShare(TEXT("benefits"), 3, Moderate, BenefitShare[2], 0.25f);
	CheckShare(TEXT("benefits"), 4, Commonest, BenefitShare[3], 0.25f);

	// THE DRAWBACK SIDE IS A DIFFERENT DISTRIBUTION AND IT IS DERIVED, NOT
	// CHOSEN. A drawback is drawn from weight 1 up to the benefit's weight, so
	// every benefit tier can reach a weight 1 drawback and only the top tier can
	// reach a weight 1 benefit. Summing the same ladder renormalised over each
	// allowed range gives 3.90%, 10.89%, 28.51% and 56.69% over the whole table;
	// a chest's are worked out above from its rows' weights.
	//
	// SO HARSH DRAWBACKS ARE 3.31 TIMES COMMONER THAN POWERFUL BENEFITS, which
	// is a consequence of the floor rather than a decision anyone took, and is
	// the reason this is measured here rather than asserted in a document.
	TMap<int32, int32> DrawbacksByWeight;
	FRandomStream DrawbackStream(90713);
	for (int32 Try = 0; Try < Draws; ++Try)
	{
		TArray<FCataclysmRolledEnchantment> Rolled;
		if (!FDrop::RollEnchantmentsFrom(Pool, 1, DrawbackStream, Rolled))
		{
			AddError(TEXT("A single enchantment could not be drawn."));
			return false;
		}
		const FCataclysmEnchantmentRow* Row =
			Negative->FindRow<FCataclysmEnchantmentRow>(
				Rolled[0].Negative, TEXT("Test"), /*bWarnIfMissing=*/false);
		if (!Row)
		{
			AddError(TEXT("A drawn drawback is not in the table."));
			return false;
		}
		++DrawbacksByWeight.FindOrAdd(DrawnBand(*Row));
	}

	CheckShare(TEXT("drawbacks"), 1, DrawbacksByWeight.FindRef(1), DrawbackShare[0], 0.30f);
	CheckShare(TEXT("drawbacks"), 2, DrawbacksByWeight.FindRef(2), DrawbackShare[1], 0.30f);
	CheckShare(TEXT("drawbacks"), 3, DrawbacksByWeight.FindRef(3), DrawbackShare[2], 0.25f);
	CheckShare(TEXT("drawbacks"), 4, DrawbacksByWeight.FindRef(4), DrawbackShare[3], 0.25f);

	return true;
}

// ---------------------------------------------------------------------------
// The drawback is never milder than the benefit
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentDrawbackIsNeverMilder,
	"Cataclysm.Enchantments.ADrawbackIsNeverMilderThanItsBenefit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentDrawbackIsNeverMilder::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	UDataTable* Positive = Positives();
	UDataTable* Negative = Negatives();
	if (!Positive || !Negative)
	{
		AddError(TEXT("Could not load the enchantment tables."));
		return false;
	}

	// THE RULE. A LOWER WEIGHT IS THE HARSHER ONE, so the drawback's weight must
	// be at or below the benefit's. Weight 1 benefit takes a weight 1 drawback
	// only; weight 4 takes anything.
	//
	// THIS IS THE TEST THE INDEPENDENT DRAW COULD NOT PASS. The two halves used
	// to be drawn on their own tables with nothing relating them, so a weight 1
	// benefit came with a milder drawback 99.2% of the time -- this fails on the
	// first handful of rolls rather than needing an unlucky sample.
	//
	// EVERY SLOT, because the pools are filtered per slot and a rule that held
	// only for a chest piece would be no rule.
	static const TCHAR* EverySlot[] = {
		TEXT("Belt"), TEXT("Boots"), TEXT("Chest"), TEXT("Gloves"),
		TEXT("Head"), TEXT("Necklace"), TEXT("Pants"), TEXT("Relic"),
		TEXT("Ring"), TEXT("Shoulders"), TEXT("Weapon") };

	FRandomStream Stream(14530);
	TSet<int32> BenefitWeightsSeen;
	int32 PairsChecked = 0;
	int32 StrictlyHarsher = 0;
	int32 CheapAndCursed = 0;

	for (const TCHAR* Slot : EverySlot)
	{
		// FOUR PAIRS AT A TIME, which is what a Cataclysmic piece holds and the
		// case where the pools have been drawn down furthest.
		for (int32 Try = 0; Try < 60; ++Try)
		{
			TArray<FCataclysmRolledEnchantment> Rolled;
			if (!FDrop::RollEnchantments(Positive, Negative, Slot, 4, Stream,
										 Rolled))
			{
				AddError(FString::Printf(
					TEXT("A '%s' could not fill four enchantments."), Slot));
				return false;
			}

			for (const FCataclysmRolledEnchantment& One : Rolled)
			{
				const FCataclysmEnchantmentRow* Benefit =
					Positive->FindRow<FCataclysmEnchantmentRow>(
						One.Positive, TEXT("Test"), /*bWarnIfMissing=*/false);
				const FCataclysmEnchantmentRow* Drawback =
					Negative->FindRow<FCataclysmEnchantmentRow>(
						One.Negative, TEXT("Test"), /*bWarnIfMissing=*/false);
				if (!Benefit || !Drawback)
				{
					AddError(TEXT("A drawn row is not in its table."));
					return false;
				}

				const int32 BenefitWeight = DrawnBand(*Benefit);
				const int32 DrawbackWeight = DrawnBand(*Drawback);
				++PairsChecked;
				BenefitWeightsSeen.Add(BenefitWeight);
				if (DrawbackWeight < BenefitWeight)
				{
					++StrictlyHarsher;
				}
				if (BenefitWeight == 4 && DrawbackWeight == 1)
				{
					++CheapAndCursed;
				}

				if (DrawbackWeight > BenefitWeight)
				{
					AddError(FString::Printf(
						TEXT("On a '%s', the weight %d benefit '%s' was bought "
							 "with a MILDER weight %d drawback '%s'. The owner "
							 "chose on 2026-09-07 that a drawback is never "
							 "milder than its benefit, so that you cannot get "
							 "the most powerful benefits with negatives that "
							 "barely do anything."),
						Slot, BenefitWeight, *One.Positive.ToString(),
						DrawbackWeight, *One.Negative.ToString()));
					return false;
				}
			}
		}
	}

	// A RULE NOTHING EXERCISES IS NOT PROVED. If every pair drawn happened to be
	// weight 4, the loop above would pass without ever testing the case the
	// ruling is about. 2,640 pairs at the designed frequencies reach weight 1
	// about 31 times, so all four appearing is the expected outcome.
	TestEqual(FString::Printf(
				  TEXT("all four benefit weights were drawn across %d pairs"),
				  PairsChecked),
			  BenefitWeightsSeen.Num(), 4);

	// A FLOOR AND NOT A MATCH, WHICH IS THE HALF ABOVE CANNOT SEE. An
	// implementation that drew both halves at exactly one weight would satisfy
	// every assertion so far, and the owner rejected exactly that on 2026-09-07
	// in favour of a floor. About 24.0% of pairs should take a drawback harsher
	// than their benefit -- roughly 634 of 2,640 -- so a floor of a tenth of the
	// pairs is clear of sampling noise and of zero.
	TestTrue(FString::Printf(
				 TEXT("%d of %d pairs took a drawback harsher than their "
					  "benefit, which an exact match would never produce"),
				 StrictlyHarsher, PairsChecked),
			 StrictlyHarsher > PairsChecked / 10);

	// AND THE CASE THE OWNER ASKED ROOM FOR ACTUALLY HAPPENS: a modest weight 4
	// benefit carrying the harshest weight 1 drawback, the "genuinely cursed
	// low-value item". About 0.9% of pairs, so roughly 23 of 2,640. This is also
	// what separates the floor from a within-one-step rule, which was the third
	// option offered and would make this outcome impossible.
	TestTrue(FString::Printf(
				 TEXT("%d of %d pairs were a weight 4 benefit with a weight 1 "
					  "drawback"),
				 CheapAndCursed, PairsChecked),
			 CheapAndCursed > 0);

	return true;
}

// ---------------------------------------------------------------------------
// What the item says about itself
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentTooltipStatesBothHalves,
	"Cataclysm.Enchantments.TheToolTipStatesBothHalvesAndMarksTheDrawback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentTooltipStatesBothHalves::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	UDataTable* Positive = Positives();
	UDataTable* Negative = Negatives();
	if (!Positive || !Negative)
	{
		AddError(TEXT("Could not load the enchantment tables."));
		return false;
	}

	// THE BENEFIT STATES A RANGE, "Additional 100%-300% crit multiplier", AND
	// ROLLED AT ITS BOTTOM. Since 2026-09-11 an item keeps where inside a range
	// it rolled and the tool tip shows that number, so the roll is stated here
	// rather than left at its default.
	FCataclysmRolledEnchantment Rolled;
	Rolled.Positive = TEXT("Positive_Additional_100_300_crit_multiplier");
	Rolled.Negative = TEXT("Negative_You_have_no_armor");
	Rolled.PositiveRoll = 0.0f;

	// THE ROWS EXIST, checked rather than assumed. A renamed row would otherwise
	// make this test pass by producing no lines and finding nothing wrong.
	const FCataclysmEnchantmentRow* PositiveRow =
		Positive->FindRow<FCataclysmEnchantmentRow>(
			Rolled.Positive, TEXT("Test"), /*bWarnIfMissing=*/false);
	const FCataclysmEnchantmentRow* NegativeRow =
		Negative->FindRow<FCataclysmEnchantmentRow>(
			Rolled.Negative, TEXT("Test"), /*bWarnIfMissing=*/false);
	if (!PositiveRow || !NegativeRow)
	{
		AddError(TEXT("The two rows this test names are no longer in the data. "
					  "Pick two that are; the point is the wording, not these."));
		return false;
	}

	const TArray<FString> Lines = UCataclysmItemTooltip::EnchantmentLines(
		Rolled, Positive, Negative);

	if (!TestEqual(TEXT("one enchantment reads as two lines"), Lines.Num(), 2))
	{
		return false;
	}

	// THE POSITIVE IS THE SHEET'S WORDING WITH THE ITEM'S NUMBER IN PLACE OF ITS
	// RANGE, and unmarked. The negative states no range, so it reads exactly as
	// the sheet writes it.
	TestEqual(TEXT("the positive states the item's number, unmarked"),
			  Lines[0], FString(TEXT("Additional 100% crit multiplier")));
	TestEqual(TEXT("the negative is marked as a drawback"), Lines[1],
			  FString(UCataclysmItemTooltip::DrawbackPrefix)
				  + NegativeRow->Effect);

	// THE POSITIVE MUST NOT CARRY THE MARK. Issue #45 asks for the negatives to
	// be impossible to miss, which fails if both lines are marked.
	TestFalse(TEXT("the positive carries no drawback mark"),
			  Lines[0].StartsWith(UCataclysmItemTooltip::DrawbackPrefix));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentCataclysmicIsNotBlank,
	"Cataclysm.Enchantments.ACataclysmicItemStatesItsFourEnchantments",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentCataclysmicIsNotBlank::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	const FTables Tables = LoadEverything();
	if (!Tables.AllPresent())
	{
		AddError(TEXT("Could not load every table the tool tip needs."));
		return false;
	}

	// THE REGRESSION THIS WHOLE CHANGE IS ABOUT. A Cataclysmic piece holds four
	// enchantments and, by RARITY_COMPOSITION until 2026-12-09, no regular
	// affixes at all; since then it drops with four, and one made before then
	// keeps its four enchantments and no affix, which this item is. Before
	// this the tool tip printed one line per affix and nothing for enchantments,
	// so the best item in the game hovered as a name, an upgrade level and a
	// residue line with nothing in between.
	FCataclysmItem Item;
	// THE ROW NAME, NOT THE BASE NAME. ItemBases.csv keys a row as
	// "<Slot>_<BaseName>", so the Circlet is "Head_Circlet". A base the
	// table cannot find produces no implicit lines and no name, and
	// LinesFor then returns nothing at all.
	Item.Base = TEXT("Head_Circlet");
	Item.GearLevel = 10;
	Item.EnchantmentCount = 4;

	FRandomStream Stream(451);
	if (!FDrop::RollEnchantments(Tables.Positive, Tables.Negative,
								 TEXT("Head"), 4, Stream, Item.Enchantments))
	{
		AddError(TEXT("Could not roll four enchantments for a Cataclysmic."));
		return false;
	}

	ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
	UCataclysmItemValues::RarityOf(Item.EnchantmentCount, Item.Affixes.Num(),
								   Rarity);
	if (!TestEqual(TEXT("four enchantments and no affixes is a Cataclysmic"),
				   static_cast<int32>(Rarity),
				   static_cast<int32>(ECataclysmRarity::Cataclysmic)))
	{
		return false;
	}

	const TArray<FString> Lines = UCataclysmItemTooltip::LinesFor(
		Carrying(Item), Tables.Bases, Tables.Affixes, nullptr, Tables.Positive,
		Tables.Negative);

	int32 Drawbacks = 0;
	for (const FString& Line : Lines)
	{
		if (Line.StartsWith(UCataclysmItemTooltip::DrawbackPrefix))
		{
			++Drawbacks;
		}
	}

	TestEqual(TEXT("all four drawbacks are stated"), Drawbacks, 4);

	// EIGHT LINES OF CONTENT: four positives and four drawbacks. Counting them
	// rather than checking "more than none" is what stops a change that prints
	// one enchantment and drops three.
	int32 Effects = 0;
	for (const FCataclysmRolledEnchantment& Rolled : Item.Enchantments)
	{
		Effects += UCataclysmItemTooltip::EnchantmentLines(
			Rolled, Tables.Positive, Tables.Negative).Num();
	}
	TestEqual(TEXT("all eight halves reach the tool tip"), Effects, 8);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentOldSaveIsNotACrash,
	"Cataclysm.Enchantments.AnItemSavedBeforeThisSaysNothingRatherThanBreaking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentOldSaveIsNotACrash::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;

	const FTables Tables = LoadEverything();
	if (!Tables.AllPresent())
	{
		AddError(TEXT("Could not load every table the tool tip needs."));
		return false;
	}

	// WHAT A SAVE WRITTEN BEFORE THIS FIELD EXISTED LOADS AS: a count with no
	// array behind it. The count is what rarity is read from, so the item is
	// still a Cataclysmic and still has to draw.
	FCataclysmItem Item;
	// THE ROW NAME, NOT THE BASE NAME. ItemBases.csv keys a row as
	// "<Slot>_<BaseName>", so the Circlet is "Head_Circlet". A base the
	// table cannot find produces no implicit lines and no name, and
	// LinesFor then returns nothing at all.
	Item.Base = TEXT("Head_Circlet");
	Item.EnchantmentCount = 4;

	const TArray<FString> Lines = UCataclysmItemTooltip::LinesFor(
		Carrying(Item), Tables.Bases, Tables.Affixes, nullptr, Tables.Positive,
		Tables.Negative);

	TestTrue(TEXT("it still names itself"), Lines.Num() > 0);

	for (const FString& Line : Lines)
	{
		TestFalse(TEXT("and states no drawback it does not have"),
				  Line.StartsWith(UCataclysmItemTooltip::DrawbackPrefix));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRetiredEnchantmentsNeverDrop,
	"Cataclysm.Enchantments.ARetiredEnchantmentIsNeverADropCandidate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The three enchantments the owner removed on 2026-09-25 are RETIRED with a
 * Weight of 0 rather than deleted, so they keep their row names and positions
 * and never drop. Issue #1833. Read from the real table: each is present, carries
 * a weight of 0, and is a candidate for no slot, while an ordinary row beside
 * them still is.
 */
bool FCataclysmRetiredEnchantmentsNeverDrop::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;
	UDataTable* Positive = Positives();
	if (!TestNotNull(TEXT("EnchantmentsPositive.csv loads"), Positive))
	{
		return false;
	}
	const TCHAR* Retired[] = {
		TEXT("Positive_Your_HP_regeneration_continues_at_50_effectiven"),
		TEXT("Positive_100_of_your_block_value_is_added_to_your_retali"),
		TEXT("Positive_Class_points_spent_in_your_primary_tree_are_10"),
	};
	const TCHAR* Slots[] = {TEXT("Weapon"), TEXT("Chest"), TEXT("Head"), TEXT("Ring"),
							TEXT("Belt"), TEXT("Boots"), TEXT("Gloves"), TEXT("Necklace")};
	for (const TCHAR* Name : Retired)
	{
		const FCataclysmEnchantmentRow* Row = Positive->FindRow<FCataclysmEnchantmentRow>(
			FName(Name), TEXT("Test"), /*bWarnIfMissing=*/false);
		if (!TestNotNull(FString::Printf(TEXT("'%s' is still a row"), Name), Row))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("'%s' carries a weight of 0"), Name), Row->Weight, 0.0f);
		TestEqual(FString::Printf(TEXT("'%s' is priced at nothing"), Name),
			FDrop::EnchantmentDrawWeight(Row->Weight), 0.0f);
		for (const TCHAR* Slot : Slots)
		{
			TArray<FName> Candidates;
			FDrop::EnchantmentCandidatesFor(Positive, Slot, Candidates);
			TestFalse(FString::Printf(TEXT("'%s' is no candidate on %s"), Name, Slot),
				Candidates.Contains(FName(Name)));
		}
	}

	// THE POSITIVE CONTROL: an ordinary row still is a candidate, so the loop
	// above is not passing on an empty pool.
	TArray<FName> OnAChest;
	FDrop::EnchantmentCandidatesFor(Positive, TEXT("Chest"), OnAChest);
	TestTrue(TEXT("'Double your energy shield' is still a candidate on a chest"),
		OnAChest.Contains(FName(TEXT("Positive_Double_your_energy_shield"))));
	return true;
}

// ---------------------------------------------------------------------------
// Each row by its own weight (slot-specific enchantments, 2026-12-17)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentRowsFollowTheLadderOnEverySlot,
	"Cataclysm.Enchantments.EveryRowIsDrawnByItsBandsOddsOnEverySlot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * ISSUE #1458'S INTENT, ROW BY ROW, IN THE GAME'S OWN FUNCTIONS. On each of the eleven gear slots, for both tables, every
 * generic row a drop can draw there is weighed by `EnchantmentRowDrawWeight`, and every row of a commoner band must
 * outweigh every row of a rarer one; every band must hold a row on every slot. Prints "LADDER <slot> <side>" with each
 * band's row count and per-row weight. `tools/tests/test_enchantment_weight_row_counts.py` checks the simulation's copy
 * of the rule the same way and prints each row's chance.
 */
bool FCataclysmEnchantmentRowsFollowTheLadderOnEverySlot::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;
	UDataTable* Positive = Positives();
	UDataTable* Negative = Negatives();
	if (!Positive || !Negative)
	{
		AddError(TEXT("Could not load the enchantment tables from game/Data/."));
		return false;
	}
	TArray<FCataclysmEnchantmentSet> EverySet;
	FDrop::EveryEnchantmentSet(Positive, Negative, EverySet);

	const TCHAR* Slots[] = {TEXT("Weapon"), TEXT("Head"), TEXT("Chest"), TEXT("Shoulders"), TEXT("Gloves"), TEXT("Pants"),
							TEXT("Boots"), TEXT("Belt"), TEXT("Ring"), TEXT("Necklace"), TEXT("Relic")};
	int32 Compared = 0;
	for (const TCHAR* Slot : Slots)
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			UDataTable* Table = Side == 0 ? Positive : Negative;
			const TCHAR* Name = Side == 0 ? TEXT("benefit") : TEXT("drawback");
			TArray<int32> RowsPerBand;
			FDrop::EnchantmentRowsPerBand(Table, Side == 0 ? EverySet.Num() : 0, RowsPerBand);
			TArray<TArray<FName>> ByWeight;
			FDrop::EnchantmentCandidatesByWeight(Table, Slot, ByWeight);

			// GENERIC ROWS ONLY: a skill row's weight is multiplied by what the item favours (#2882), not the ladder.
			TArray<float> Least;
			TArray<float> Most;
			TArray<int32> Counted;
			for (const TArray<FName>& Band : ByWeight)
			{
				float BandLeast = TNumericLimits<float>::Max();
				float BandMost = 0.0f;
				int32 BandCounted = 0;
				for (const FName& Key : Band)
				{
					const FCataclysmEnchantmentRow* Row = Table->FindRow<FCataclysmEnchantmentRow>(Key, TEXT("Ladder"), false);
					if (Row == nullptr || FDrop::EnchantmentRowWeightOn(*Row, Slot, nullptr) != 1.0f)
					{
						continue;
					}
					const float Weight = FDrop::EnchantmentRowDrawWeight(*Row, Slot, RowsPerBand);
					BandLeast = FMath::Min(BandLeast, Weight);
					BandMost = FMath::Max(BandMost, Weight);
					++BandCounted;
				}
				Least.Add(BandLeast);
				Most.Add(BandMost);
				Counted.Add(BandCounted);
			}
			AddInfo(FString::Printf(TEXT("LADDER %s %s: rows %d/%d/%d/%d, per-row weight %.4f/%.4f/%.4f/%.4f"), Slot, Name,
									Counted[0], Counted[1], Counted[2], Counted[3], Most[0], Most[1], Most[2], Most[3]));
			for (int32 Band = 0; Band < Counted.Num(); ++Band)
			{
				TestTrue(FString::Printf(TEXT("a %s draws a weight %d %s"), Slot, Band + 1, Name), Counted[Band] > 0);
			}
			for (int32 Band = 0; Band + 1 < Counted.Num(); ++Band)
			{
				if (Counted[Band] > 0 && Counted[Band + 1] > 0)
				{
					++Compared;
					TestTrue(FString::Printf(TEXT("on a %s every weight %d %s outweighs every weight %d one (%.4f >= %.4f)"),
											 Slot, Band + 2, Name, Band + 1, Least[Band + 1], Most[Band]),
							 Least[Band + 1] >= Most[Band]);
				}
			}
		}
	}
	// THE CONTROL: three comparisons on each side of each slot were made, so the loop did not pass on empty pools.
	TestEqual(TEXT("comparisons made"), Compared, 11 * 2 * 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentEverySlotPaysForEveryPair,
	"Cataclysm.Enchantments.EverySlotHoldsAsManyDrawbacksAtOrBelowEachWeightAsAPieceHasPairs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A DROP OFFERS A BENEFIT ONLY WHILE A DRAWBACK AT OR BELOW ITS WEIGHT IS LEFT ("A NEGATIVE IS NEVER MILDER THAN THE
 * POSITIVE IT IS PAIRED WITH", the owner, 2026-09-07). So on each of the eleven gear slots, for each weight 1 to 4, the
 * drawbacks a drop can draw there at or below that weight must number at least the pairs a Cataclysmic piece holds
 * (`UCataclysmItemValues::EnchantmentsFor`), or a fourth pair of that weight could not be offered. The coordinating
 * session ruled this on 2026-12-17 for slot-specific enchantments. Prints "DRAWBACK FLOOR <slot>" with the four counts.
 *
 * WEAPON'S FLOOR IS 3, by the same session's ruling (option 1). Only 3 of the table's 8 ordinary weight 1 drawbacks
 * hurt what a weapon does, so a weapon already holding three weight 1 pairs is offered no fourth weight 1 benefit, and
 * that pair comes from weights 2 to 4. No drawback is ever milder than its benefit.
 * `tools/tests/test_enchantment_weight_row_counts.py` checks the generated table the same way.
 */
bool FCataclysmEnchantmentEverySlotPaysForEveryPair::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentTest;
	UDataTable* Negative = Negatives();
	if (!Negative)
	{
		AddError(TEXT("Could not load the drawback table from game/Data/."));
		return false;
	}
	const int32 Pairs = UCataclysmItemValues::EnchantmentsFor(ECataclysmRarity::Cataclysmic);
	TestEqual(TEXT("a Cataclysmic piece holds four pairs"), Pairs, 4);

	const TCHAR* Slots[] = {TEXT("Weapon"), TEXT("Head"), TEXT("Chest"), TEXT("Shoulders"), TEXT("Gloves"), TEXT("Pants"),
							TEXT("Boots"), TEXT("Belt"), TEXT("Ring"), TEXT("Necklace"), TEXT("Relic")};
	int32 Checked = 0;
	for (const TCHAR* Slot : Slots)
	{
		TArray<TArray<FName>> ByWeight;
		FDrop::EnchantmentCandidatesByWeight(Negative, Slot, ByWeight);
		TArray<int32> AtOrBelow;
		int32 Running = 0;
		for (const TArray<FName>& Band : ByWeight)
		{
			Running += Band.Num();
			AtOrBelow.Add(Running);
		}
		AddInfo(FString::Printf(TEXT("DRAWBACK FLOOR %s: at or below weight 1:%d 2:%d 3:%d 4:%d"), Slot,
								AtOrBelow.IsValidIndex(0) ? AtOrBelow[0] : -1, AtOrBelow.IsValidIndex(1) ? AtOrBelow[1] : -1,
								AtOrBelow.IsValidIndex(2) ? AtOrBelow[2] : -1, AtOrBelow.IsValidIndex(3) ? AtOrBelow[3] : -1));
		TestEqual(FString::Printf(TEXT("a %s's drawbacks are read in four weights"), Slot), AtOrBelow.Num(), 4);
		const int32 Floor = FCString::Strcmp(Slot, TEXT("Weapon")) == 0 ? 3 : Pairs;
		for (int32 Band = 0; Band < AtOrBelow.Num(); ++Band)
		{
			TestTrue(FString::Printf(TEXT("a %s holds at least %d drawbacks at or below weight %d (it holds %d)"), Slot,
									 Floor, Band + 1, AtOrBelow[Band]),
					 AtOrBelow[Band] >= Floor);
			++Checked;
		}
	}
	TestEqual(TEXT("counts checked"), Checked, 11 * 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentDrawbackNeverAboveItsBenefit,
	"Cataclysm.Enchantments.ADrawbackIsNeverDrawnAboveItsBenefitEvenWhenNoneAtOrBelowIsLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE FLOOR HAS NO EXCEPTION (the owner, 2026-09-07). One drawback per weight, A to D for weights 1 to 4, each weighing
 * 1. For a weight 1 benefit, 200 seeds all draw A while A is untaken, and with A taken all draw nothing: never B, C or
 * D. A weight 3 benefit never draws D. The real tables never run a slot this low (the test above); this is the rule
 * itself, which no real-table draw reaches.
 */
bool FCataclysmEnchantmentDrawbackNeverAboveItsBenefit::RunTest(const FString&)
{
	using FDrop = UCataclysmDropRoll;
	const FName A(TEXT("A"));
	const FName B(TEXT("B"));
	const FName C(TEXT("C"));
	const FName D(TEXT("D"));
	const TArray<TArray<FName>> ByWeight = {{A}, {B}, {C}, {D}};
	const TMap<FName, float> Weights = {{A, 1.0f}, {B, 1.0f}, {C, 1.0f}, {D, 1.0f}};

	auto DrawnFor = [&](int32 BenefitWeight, const TSet<FName>& Taken, FName Expected, const TCHAR* What)
	{
		int32 Matched = 0;
		for (int32 Seed = 1; Seed <= 200; ++Seed)
		{
			FRandomStream Stream(Seed);
			Matched += FDrop::DrawDrawbackFor(BenefitWeight, ByWeight, Weights, Taken, TEXT("Weapon"), Stream) == Expected
				? 1 : 0;
		}
		TestEqual(What, Matched, 200);
	};
	DrawnFor(1, {}, A, TEXT("with weight 1 left, a weight 1 benefit always takes it"));
	DrawnFor(1, {A}, NAME_None, TEXT("with weight 1 taken, a weight 1 benefit draws nothing, never a milder drawback"));

	int32 Fourth = 0;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		FRandomStream Stream(Seed);
		Fourth += FDrop::DrawDrawbackFor(3, ByWeight, Weights, {}, TEXT("Weapon"), Stream) == D ? 1 : 0;
	}
	TestEqual(TEXT("a weight 3 benefit never takes a weight 4 drawback"), Fourth, 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
