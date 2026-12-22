// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

// For the two stats of a share of damage taken later. Ruled 2026-10-12.
#include "AbilitySystem/CataclysmDelayedDamage.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Interface/CataclysmItemTooltip.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Math/RandomStream.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

/**
 * Tests for where an enchantment's number lands inside its stated range.
 * Issue #45.
 *
 * THE RULING. The project owner ruled on 2026-09-11: "When an enchantment is
 * put on an item, it rolls a value evenly inside its range and keeps it, and
 * the hover text shows it. Upgrading the item from +0 to +10 does not change
 * it." Before this, 385 of the 575 enchantment rows stated a range, and no item
 * had a number for any of them.
 *
 * WHAT IS CHECKED: the number a roll gives, the sentence the hover text shows,
 * that the stat receives the number the hover text shows, that the upgrade
 * level moves neither, that a drop gives each half a roll of its own, that a
 * benefit on two pieces uses the higher roll, and that the game reads as many
 * ranges in the two tables as the generator does.
 */
namespace CataclysmEnchantmentRollTest
{
	using FValues = UCataclysmItemValues;
	using FTotals = TMap<FName, TArray<FCataclysmStatModifier>>;

	/** A real benefit stating one range: "Your block chance is increased by 10%-20%". */
	const TCHAR* BlockBenefit =
		TEXT("Positive_Your_block_chance_is_increased_by_10_20");

	/** A real drawback stating one range: "Your attack speed is reduced by 20%-35%". */
	const TCHAR* SlowerDrawback =
		TEXT("Negative_Your_attack_speed_is_reduced_by_20_35");

	/** A real drawback with no effect written, to fill the other half of a pair. */
	const TCHAR* DrawbackWithNoEffect = TEXT("Negative_Can_t_use_a_basic_attack");

	/**
	 * How many ranges the two enchantment tables state, measured on 2026-09-11
	 * with a separate search of the two CSV files. The generator is held to the
	 * same number by STATED_RANGES in
	 * tools/tests/test_enchantment_effects_match_the_row_text.py, so the game
	 * and the generator cannot read the sentences differently and both pass.
	 */
	// 391 SINCE 2026-10-07: the owner's reword of "DoTs last 2x-4x as long on
	// you" to "DoTs on you have 100%-300% more duration" states one more.
	// 394 SINCE 2026-11-27: the auras' mana reservation added three
	// enchantments stating one range each ("Your auras reserve 15%-30% reduced
	// mana", "Each aura you hold reserves 5-15 less mana", "2.5%-7.5% less of
	// your maximum mana" since 2026-12-21, "Your gadgets reserve 15%-30%
	// reduced Fervour").
	// 395 SINCE 2026-12-04: the first skill-specific enchantments (issue
	// #2882); Skull Splitter's "25%-50% chance to reset its cooldown" states one
	// range and the other four none.
	// 399 SINCE 2026-12-05: Death's nine skill-specific enchantments; Coffin
	// Nail's "20%-30%", Carrion Crows' "60%-100%", and Gravebell's and Last
	// Toll's "3-5 seconds" state one range each, and the other five none.
	// 400 SINCE 2026-12-06: Conflagration's burn count, "its burn passes to
	// 2-3 enemies instead of 1", states one range (DEM-ALL-A-1). Siege Bolt's
	// end burst of the same day states none.
	// 401 SINCE 2026-12-09: None Spared's kill throws, "adds 1 bolt to the
	// volley, up to 6-10 more", states one range (DTH-XB-U-1).
	// 408 SINCE 2026-12-09: War's batch 1 of skill enchantments; seven of its
	// sixteen sentences state one range each (War Shout's two, Executioner's
	// Arc's, Leaping Cleave's, Shield Charge's, Combat Stance's and Whirlwind
	// of Steel's), and the other nine none.
	// 411 SINCE 2026-12-09: batch 2 of skill enchantments; three of its sixteen
	// sentences state one range each (Pyroclasm's, Impale's and Coffin Nail's),
	// and the other thirteen none.
	// 412 SINCE 2026-12-09: Skirmish's split, "splits on its first hit into 2-3
	// swords", states one range (WAR-SW-S-7); its "40 degree spread" is none.
	// 421 SINCE 2026-12-09: batch 3 of skill enchantments; nine of its fourteen
	// sentences state one range each (Carom's, Skewer's, Held Fast's,
	// Upthrust's, Shield Bash's, Fortress's, Shockwave Leap's, Grim Swath's
	// and Parting Shot's), and the other five none.
	// 422 SINCE THE SHIELD BASH THROW OF 2026-12-09 (WAR-SHD-H-1): "ricochets
	// to 2-3 more enemies" states one range; its "up to 8 meters" and "within
	// 8 meters" are single figures.
	// 423 SINCE BALLISTA'S FAN OF 2026-12-10 (WAR-SPR-S-1): "fires 2-4
	// additional bolts" states one range; its "40% less" is a single figure.
	// 424 SINCE FLAYING LASH'S SECOND CRACK OF 2026-12-10 (WAR-WHP-H-4): "for
	// 50%-70% of its damage" states one range; its "0.4 seconds later" is a
	// single figure.
	// 425 SINCE VEILSTEP'S CHAIN OF 2026-12-13 (DTH-DAG-M-6): "strikes 3-4
	// enemies" states one range; its "within 6 meters" is a single figure, and
	// Cleaving Blow's and Cinder Rush's sentences of the same batch state none.
	// 431 SINCE WAR'S DATA-ONLY BATCH OF 2026-12-14: Shield Bash's "50%-70%", Shield
	// Wall's "150%-200%", Rending Strike's "60%-100%", Lunge's and Whip Swing's "4-6
	// meters" and Catapult Stone's "3-4 seconds"; the other four of the ten state
	// single figures.
	// 432 SINCE THE CODE-BUILT ROWS OF 2026-12-14
	// (`tools/apply_code_built_rows_batch2_2026_12_14.py`): Skewer's "15%-25% more"; the
	// other nine of the ten state single figures or none.
	// 433 SINCE DEATH'S BATCH 3 AND WAR'S BATCH 2 OF 2026-12-14
	// (`tools/apply_code_built_rows_batch4_2026_12_14.py`): Nightshade's "2-3 times"; the
	// other nine of the ten state single figures or none.
	// 440 SINCE THE DATA-ONLY DRAWBACKS OF 2026-12-18
	// (`tools/apply_data_only_drawbacks_2026_12_18.py`): "2-3 seconds", "4%-6%",
	// "10%-20%", "30%-50% less area", the ranged drawback's "3%-5%" and "30%-50%", and
	// "20%-35%"; the other three of the eight state single figures or none.
	// 442 SINCE THE CODE-BUILT ROWS OF 2026-12-19
	// (`tools/apply_code_built_rows_batch10_2026_12_19.py`): Pall of Ending's "30%-50%
	// wider" and Effigy's "40%-60%"; the other thirty-one of the thirty-three state single
	// figures or none.
	// 446 SINCE A SECOND ENCHANTMENT FOR SEVEN SKILLS THAT HAD ONE, 2026-12-21
	// (`tools/apply_code_built_rows_batch13_2026_12_21.py`): Flashpoint's "2-3 more times",
	// Impale's "150%-250%", Tether's "3-4 enemies" and Quietus's "30%-50%"; the other three
	// state single figures.
	// 448 SINCE A SECOND ENCHANTMENT FOR TEN HEAVY SKILLS THAT HAD ONE, 2026-12-22
	// (`tools/apply_code_built_rows_batch14_2026_12_22.py`): Emberpierce's "60%-80%" and
	// Compel's "2-3 more enemies"; the other eight state single figures.
	constexpr int32 StatedRanges = 448;

	/** Loads a generated table so tests read the real data, not a fixture. */
	template <typename RowType>
	UDataTable* LoadCsv(const TCHAR* FileName)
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
	 * An effect table with one ranged row for each of the two real rows above.
	 *
	 * A FIXTURE, BECAUSE THE REAL SHEET HOLDS NO RANGED ROW YET. The rows are
	 * written the way the generator requires: the sentence's two numbers in
	 * its order, with the row's sign.
	 */
	UDataTable* RangedEffects(FAutomationTestBase& Test)
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FCataclysmEnchantmentEffectRow::StaticStruct();
		const FString Csv =
			FString(TEXT("Name,Enchantment,Stat,ValueKind,ValueLow,ValueHigh,"
						 "RequiredTags,Condition,ConditionValue,Scale,ScaleStep,"
						 "Action,ActionEvent,FractionOf,ScaleMaxSteps,StackSeconds,ScaleOffset,EverySeconds,EveryNth,ScaleStepHigh,StackSecondsHigh,Condition2,ConditionValue2,ConditionValueHigh,TriggerCooldown,EventValue,Ailment,DamageShare\n"))
			+ FString::Printf(TEXT("%s#1,%s,block_chance,increased,10,20,,,0,,0,,,,0,0,0,0,0,0,0,,0,0,0,0,,0\n"),
							  BlockBenefit, BlockBenefit)
			+ FString::Printf(TEXT("%s#1,%s,attack_speed,increased,-20,-35,,,0,,0,,,,0,0,0,0,0,0,0,,0,0,0,0,,0\n"),
							  SlowerDrawback, SlowerDrawback);
		const TArray<FString> Problems = Table->CreateTableFromCSVString(Csv);
		for (const FString& Problem : Problems)
		{
			Test.AddError(Problem);
		}
		return Problems.Num() == 0 ? Table : nullptr;
	}

	/** An item of a real base carrying one enchantment pair at these rolls. */
	FCataclysmItem Carrying(const TCHAR* Base, const TCHAR* Positive,
							float PositiveRoll, const TCHAR* Negative,
							float NegativeRoll)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);

		FCataclysmRolledEnchantment Rolled;
		Rolled.Positive = FName(Positive);
		Rolled.Negative = FName(Negative);
		Rolled.PositiveRoll = PositiveRoll;
		Rolled.NegativeRoll = NegativeRoll;
		Item.Enchantments.Add(Rolled);
		Item.EnchantmentCount = 1;
		return Item;
	}

	/** The one modifier the totals hold for a stat, or null with an error. */
	const FCataclysmStatModifier* OnlyModifier(FAutomationTestBase& Test,
											   const FTotals& Totals,
											   const TCHAR* Stat)
	{
		const TArray<FCataclysmStatModifier>* Modifiers =
			Totals.Find(FName(Stat));
		if (!Modifiers || Modifiers->Num() != 1)
		{
			Test.AddError(FString::Printf(
				TEXT("expected one modifier on %s, found %d"), Stat,
				Modifiers ? Modifiers->Num() : 0));
			return nullptr;
		}
		return &(*Modifiers)[0];
	}

	/**
	 * Whether a sentence still holds a number, a hyphen and a number.
	 *
	 * WRITTEN SEPARATELY FROM THE GAME'S READER ON PURPOSE. It knows nothing of
	 * commas or decimal points and only skips a percent sign, so a range the
	 * reader failed to replace is still visible to it.
	 */
	bool StillHoldsARange(const FString& Text)
	{
		for (int32 At = 0; At < Text.Len(); ++At)
		{
			if (!FChar::IsDigit(Text[At]))
			{
				continue;
			}
			int32 Cursor = At + 1;
			while (Cursor < Text.Len()
				   && (Text[Cursor] == TEXT('%') || Text[Cursor] == TEXT(' ')))
			{
				++Cursor;
			}
			if (Cursor < Text.Len() && Text[Cursor] == TEXT('-'))
			{
				++Cursor;
				while (Cursor < Text.Len() && Text[Cursor] == TEXT(' '))
				{
					++Cursor;
				}
				if (Cursor < Text.Len() && FChar::IsDigit(Text[Cursor]))
				{
					return true;
				}
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentRollEvenTest,
	"Cataclysm.Enchantments.EveryWrittenValueOfARangeIsEquallyLikely",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentRollEvenTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEnchantmentRollTest;

	// "1-4" IS FOUR VALUES, SO EACH QUARTER OF THE ROLL GIVES ONE OF THEM.
	// Rounding a continuous draw instead would give 1 and 4 a sixth of the
	// rolls each, and 2 and 3 a third each.
	struct FCase
	{
		float Roll;
		float Expected;
	};
	const FCase Cases[] = {
		{0.0f, 1.0f}, {0.24f, 1.0f}, {0.25f, 2.0f}, {0.49f, 2.0f},
		{0.5f, 3.0f}, {0.74f, 3.0f}, {0.75f, 4.0f}, {0.99f, 4.0f},
		{1.0f, 4.0f}};
	for (const FCase& Case : Cases)
	{
		TestEqual(FString::Printf(TEXT("1-4 at a roll of %.2f"), Case.Roll),
				  FValues::EnchantmentValue(1.0f, 4.0f, Case.Roll), Case.Expected);
	}

	// "10%-30%" IS THE 21 WHOLE NUMBERS FROM 10 TO 30.
	TestEqual(TEXT("10-30 at 0"), FValues::EnchantmentValue(10.0f, 30.0f, 0.0f),
			  10.0f);
	TestEqual(TEXT("10-30 at 0.5 is the eleventh value"),
			  FValues::EnchantmentValue(10.0f, 30.0f, 0.5f), 20.0f);
	TestEqual(TEXT("10-30 at 1"), FValues::EnchantmentValue(10.0f, 30.0f, 1.0f),
			  30.0f);

	// A SENTENCE STATING ONE NUMBER GIVES IT WHATEVER THE ROLL.
	TestEqual(TEXT("100 at 0.3"),
			  FValues::EnchantmentValue(100.0f, 100.0f, 0.3f), 100.0f);

	// AND AN ENCHANTMENT NOBODY ROLLED STATES THE TOP OF ITS RANGE, which is the
	// default an affix's roll has too.
	const FCataclysmRolledEnchantment Unrolled;
	TestEqual(TEXT("an unrolled benefit sits at the top"), Unrolled.PositiveRoll,
			  1.0f);
	TestEqual(TEXT("an unrolled drawback sits at the top"),
			  Unrolled.NegativeRoll, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentRollPrecisionTest,
	"Cataclysm.Enchantments.ARangeRollsAtThePrecisionItIsWrittenIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentRollPrecisionTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEnchantmentRollTest;

	// "0.5-1" IS SIX TENTHS, AND HALF WAY IS THE FOURTH OF THEM.
	TestEqual(TEXT("0.5-1 at 0.5"), FValues::EnchantmentValue(0.5f, 1.0f, 0.5f),
			  0.8f, 1.0e-4f);
	TestEqual(TEXT("2.5-5 at 1"), FValues::EnchantmentValue(2.5f, 5.0f, 1.0f),
			  5.0f, 1.0e-4f);
	TestEqual(TEXT("100,000-500,000 at 0"),
			  FValues::EnchantmentValue(100000.0f, 500000.0f, 0.0f), 100000.0f);

	// A DRAWBACK'S RANGE ROLLS TOWARD ITS SECOND NUMBER. "Reduced by 30%-50%"
	// is -30 to -50, and the top roll is the larger reduction.
	TestEqual(TEXT("-30 to -50 at 0"),
			  FValues::EnchantmentValue(-30.0f, -50.0f, 0.0f), -30.0f);
	TestEqual(TEXT("-30 to -50 at 1"),
			  FValues::EnchantmentValue(-30.0f, -50.0f, 1.0f), -50.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentRollTextTest,
	"Cataclysm.Enchantments.TheHoverTextShowsTheNumberTheItemRolled",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentRollTextTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEnchantmentRollTest;

	struct FCase
	{
		const TCHAR* What;
		const TCHAR* Sentence;
		float Roll;
		const TCHAR* Expected;
	};
	const FCase Cases[] = {
		{TEXT("the top of a range"),
		 TEXT("Your block chance is increased by 10%-20%"), 1.0f,
		 TEXT("Your block chance is increased by 20%")},
		{TEXT("the bottom of a range"),
		 TEXT("Your block chance is increased by 10%-20%"), 0.0f,
		 TEXT("Your block chance is increased by 10%")},
		{TEXT("a percent sign on one end only"),
		 TEXT("You lose 1-4% max resistances"), 1.0f,
		 TEXT("You lose 4% max resistances")},
		{TEXT("thousands commas and a spaced hyphen"),
		 TEXT("for every 100,000 - 500,000 kills"), 0.0f,
		 TEXT("for every 100,000 kills")},
		{TEXT("a range of tenths"), TEXT("for 0.5-1 seconds"), 0.5f,
		 TEXT("for 0.8 seconds")},
		{TEXT("two ranges read one roll"),
		 TEXT("a 20%-35% slow for 2-4 seconds"), 1.0f,
		 TEXT("a 35% slow for 4 seconds")},
		{TEXT("a hyphen between a number and a word is left alone"),
		 TEXT("Archon's Aegis (2-Piece Bonus): Your block chance is increased "
			  "by 25%"), 0.0f,
		 TEXT("Archon's Aegis (2-Piece Bonus): Your block chance is increased "
			  "by 25%")},
		{TEXT("a full stop after a number is left alone"),
		 TEXT("You have 20% less hp."), 0.3f, TEXT("You have 20% less hp.")},
	};
	for (const FCase& Case : Cases)
	{
		TestEqual(Case.What,
				  FValues::EnchantmentTextAtRoll(Case.Sentence, Case.Roll),
				  FString(Case.Expected));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentRollTablesTest,
	"Cataclysm.Enchantments.EveryRangeTheTablesStateIsFoundAndReplaced",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentRollTablesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEnchantmentRollTest;

	int32 Ranges = 0;
	TArray<FString> StillShowing;
	for (const TCHAR* File :
		 {TEXT("EnchantmentsPositive.csv"), TEXT("EnchantmentsNegative.csv")})
	{
		UDataTable* Table = LoadCsv<FCataclysmEnchantmentRow>(File);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), File), Table))
		{
			return false;
		}
		Table->ForeachRow<FCataclysmEnchantmentRow>(TEXT("EveryRange"),
			[&](const FName& Key, const FCataclysmEnchantmentRow& Row)
			{
				Ranges += FValues::EnchantmentRanges(Row.Effect).Num();
				const FString Shown =
					FValues::EnchantmentTextAtRoll(Row.Effect, 0.5f);
				if (StillHoldsARange(Shown))
				{
					StillShowing.Add(FString::Printf(TEXT("%s reads '%s'"),
						*Key.ToString(), *Shown));
				}
			});
	}

	TestEqual(TEXT("ranges the two tables state"), Ranges, StatedRanges);
	TestEqual(TEXT("sentences still showing a range once an item has rolled"),
			  StillShowing.Num(), 0);
	for (const FString& Each : StillShowing)
	{
		AddError(Each);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentRollWornTest,
	"Cataclysm.Enchantments.AWornRangeGrantsTheNumberItsHoverTextShows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentRollWornTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEnchantmentRollTest;

	UDataTable* Positive =
		LoadCsv<FCataclysmEnchantmentRow>(TEXT("EnchantmentsPositive.csv"));
	UDataTable* Negative =
		LoadCsv<FCataclysmEnchantmentRow>(TEXT("EnchantmentsNegative.csv"));
	UDataTable* Bases = LoadCsv<FCataclysmItemBaseRow>(TEXT("ItemBases.csv"));
	UDataTable* Affixes = LoadCsv<FCataclysmAffixRow>(TEXT("Affixes.csv"));
	UDataTable* Effects = RangedEffects(*this);
	if (!Positive || !Negative || !Bases || !Affixes || !Effects)
	{
		AddError(TEXT("A table could not be read from game/Data. Run python "
					  "tools/generate_datatables.py."));
		return false;
	}

	// A HELM WHOSE BENEFIT ROLLED HALF WAY AND WHOSE DRAWBACK A QUARTER. Block
	// chance 10 to 20 is eleven values, and half way is the sixth, 15. Attack
	// speed -20 to -35 is sixteen values, and a quarter is the fifth, -24.
	const FCataclysmItem Helm = Carrying(TEXT("Head_Helm"), BlockBenefit, 0.5f,
										 SlowerDrawback, 0.25f);
	FTotals Totals;
	UCataclysmItemModifiers::AccumulateEnchantmentsInto(
		Totals, {Helm}, Effects, Positive, Negative);

	const FCataclysmStatModifier* Block =
		OnlyModifier(*this, Totals, TEXT("block_chance"));
	const FCataclysmStatModifier* Speed =
		OnlyModifier(*this, Totals, TEXT("attack_speed"));
	if (!Block || !Speed)
	{
		return false;
	}
	TestEqual(TEXT("block chance got the rolled number"), Block->Value, 15.0f);
	TestEqual(TEXT("attack speed got the rolled number"), Speed->Value, -24.0f);

	// THE HOVER TEXT STATES THE SAME TWO NUMBERS.
	const TArray<FString> Lines = UCataclysmItemTooltip::EnchantmentLines(
		Helm.Enchantments[0], Positive, Negative);
	if (TestEqual(TEXT("two lines"), Lines.Num(), 2))
	{
		TestEqual(TEXT("the benefit line"), Lines[0],
				  FString(TEXT("Your block chance is increased by 15%")));
		TestEqual(TEXT("the drawback line"), Lines[1],
				  FString(UCataclysmItemTooltip::DrawbackPrefix)
					  + TEXT("Your attack speed is reduced by 24%"));
	}

	// AND UPGRADING THE HELM MOVES NEITHER, which is the second half of the
	// ruling.
	FCataclysmCarriedSlot AtZero;
	AtZero.Item = Helm;
	AtZero.Item.GearLevel = 0;
	FCataclysmCarriedSlot AtTen;
	AtTen.Item = Helm;
	AtTen.Item.GearLevel = 10;
	const FString Stated = TEXT("Your block chance is increased by 15%");
	TestTrue(TEXT("the +0 tool tip states 15%"),
			 UCataclysmItemTooltip::LinesFor(AtZero, Bases, Affixes, nullptr,
											 Positive, Negative)
				 .Contains(Stated));
	TestTrue(TEXT("the +10 tool tip states the same 15%"),
			 UCataclysmItemTooltip::LinesFor(AtTen, Bases, Affixes, nullptr,
											 Positive, Negative)
				 .Contains(Stated));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentRollDuplicateTest,
	"Cataclysm.Enchantments.ABenefitOnTwoPiecesIsGrantedOnceAtTheHigherRoll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentRollDuplicateTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEnchantmentRollTest;

	UDataTable* Positive =
		LoadCsv<FCataclysmEnchantmentRow>(TEXT("EnchantmentsPositive.csv"));
	UDataTable* Negative =
		LoadCsv<FCataclysmEnchantmentRow>(TEXT("EnchantmentsNegative.csv"));
	UDataTable* Effects = RangedEffects(*this);
	if (!Positive || !Negative || !Effects)
	{
		AddError(TEXT("A table could not be read from game/Data."));
		return false;
	}

	// BLOCK CHANCE 10 TO 20 ON TWO PIECES, ROLLED LOW AND HIGH. A roll of 0.1 is
	// 11 and a roll of 0.9 is 19. The benefit applies once, at 19, whichever
	// piece is listed first.
	const FCataclysmItem Low = Carrying(TEXT("Head_Helm"), BlockBenefit, 0.1f,
										DrawbackWithNoEffect, 1.0f);
	const FCataclysmItem High = Carrying(TEXT("Boots_Sabatons"), BlockBenefit,
										 0.9f, DrawbackWithNoEffect, 1.0f);
	const TArray<TArray<FCataclysmItem>> Orders = {{Low, High}, {High, Low}};
	for (const TArray<FCataclysmItem>& Worn : Orders)
	{
		FTotals Totals;
		UCataclysmItemModifiers::AccumulateEnchantmentsInto(
			Totals, Worn, Effects, Positive, Negative);
		if (const FCataclysmStatModifier* Block =
				OnlyModifier(*this, Totals, TEXT("block_chance")))
		{
			TestEqual(TEXT("once, at the higher roll"), Block->Value, 19.0f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentRollDropTest,
	"Cataclysm.Enchantments.ADroppedItemGivesEachHalfARollOfItsOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentRollDropTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEnchantmentRollTest;

	UDataTable* Positive =
		LoadCsv<FCataclysmEnchantmentRow>(TEXT("EnchantmentsPositive.csv"));
	UDataTable* Negative =
		LoadCsv<FCataclysmEnchantmentRow>(TEXT("EnchantmentsNegative.csv"));
	if (!Positive || !Negative)
	{
		AddError(TEXT("An enchantment table could not be read from game/Data."));
		return false;
	}

	FRandomStream Stream(20260911);
	TSet<float> Seen;
	int32 Halves = 0;
	int32 OutOfRange = 0;
	for (int32 Drop = 0; Drop < 25; ++Drop)
	{
		TArray<FCataclysmRolledEnchantment> Rolled;
		if (!TestTrue(TEXT("four enchantments were drawn"),
					  UCataclysmDropRoll::RollEnchantments(
						  Positive, Negative, TEXT("Head"), 4, Stream, Rolled)))
		{
			return false;
		}
		for (const FCataclysmRolledEnchantment& Each : Rolled)
		{
			for (const float Roll : {Each.PositiveRoll, Each.NegativeRoll})
			{
				++Halves;
				Seen.Add(Roll);
				if (Roll < 0.0f || Roll >= 1.0f)
				{
					++OutOfRange;
				}
			}
		}
	}

	TestEqual(TEXT("two hundred halves were rolled"), Halves, 200);

	// BELOW 1, SO NOT ONE OF THEM WAS LEFT AT THE DEFAULT.
	TestEqual(TEXT("every roll is at least 0 and below 1"), OutOfRange, 0);

	// AND EACH HALF HAS ITS OWN, rather than one number shared by the item.
	TestTrue(FString::Printf(TEXT("%d different rolls among %d halves"),
							 Seen.Num(), Halves),
			 Seen.Num() >= 190);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentRollDownAgreesTest,
	"Cataclysm.Enchantments.ARangeThatRollsDownReadsTheSameInTheHoverTextAndTheEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A better roll gives the better outcome, ruled 2026-10-05: a roll of 1 gives a
 * benefit its best figure and a drawback its harshest, so a few ranges roll from
 * their second number to their first. THE HOVER TEXT AND THE EFFECT ARE
 * DIFFERENT CODE and neither reads the other; both read the sentence row's
 * `RollsDown`. This reads the shipped tables and checks, at a roll of 0, of 0.5
 * and of 1, that the sentence the player would read states exactly the figure
 * the effect row gives, for one row of each kind that rolls down -- a Value, a
 * Condition Value and a Scale Step -- and for a lockout, whose threshold did not
 * roll at all until the same change while its text did.
 *
 * THE FIGURES AT A ROLL OF 1 ARE STATED OUTRIGHT AS WELL, so that both readers
 * agreeing on the wrong direction would still fail.
 */
bool FCataclysmEnchantmentRollDownAgreesTest::RunTest(const FString&)
{
	const UDataTable* Positive = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	const UDataTable* Negative = UCataclysmDropRoll::LoadNegativeEnchantmentTable();
	const UDataTable* Effects = UCataclysmItemModifiers::LoadEnchantmentEffectTable();
	if (!TestNotNull(TEXT("the benefit sentences"), Positive) || !TestNotNull(TEXT("the drawback sentences"), Negative)
		|| !TestNotNull(TEXT("the effect rows"), Effects))
	{
		return false;
	}
	const TCHAR* Stale = TEXT(" If not, the enchantment tables may be older than the sheet: run "
							  "tools/generate_datatable_assets.py");

	using FEffect = FCataclysmEnchantmentEffectRow;
	const auto Whole = [](float Figure) { return FMath::RoundToInt(Figure); };

	struct FCase
	{
		const TCHAR* Key;
		const UDataTable* Sentences;
		const TCHAR* Marked;
		TFunction<FString(const FEffect&, float)> AsTheEffectGivesIt;
		const TCHAR* AtTheTopRoll;
	};
	const TArray<FCase> Cases = {
		// A VALUE. The shortest wait is the best.
		{TEXT("Positive_When_a_minion_dies_it_automatically_re_summons_a"), Positive, TEXT("1"),
		 [&](const FEffect& E, float Roll)
		 {
			 return FString::Printf(TEXT("When a minion dies it automatically re-summons after %d seconds"),
				 Whole(UCataclysmItemValues::EnchantmentValue(E.ValueLow, E.ValueHigh, Roll)));
		 },
		 TEXT("When a minion dies it automatically re-summons after 3 seconds")},
		// A CONDITION VALUE. The lowest threshold is the best.
		{TEXT("Positive_Your_abilities_are_free_when_above_80_95_hp"), Positive, TEXT("1"),
		 [&](const FEffect& E, float Roll)
		 {
			 return FString::Printf(TEXT("Your abilities are free when above %d%% hp"),
				 Whole(UCataclysmItemModifiers::RolledConditionValue(E, Roll)));
		 },
		 TEXT("Your abilities are free when above 80% hp")},
		// A SCALE STEP, BESIDE A VALUE THAT ROLLS UP. One roll drives both, and
		// only the second range is marked.
		{TEXT("Positive_This_weapon_has_5_20_more_damage_for_every_100"), Positive, TEXT("2"),
		 [&](const FEffect& E, float Roll)
		 {
			 return FString::Printf(TEXT("This weapon has %d%% more damage for every %d,000 kills"),
				 Whole(UCataclysmItemValues::EnchantmentValue(E.ValueLow, E.ValueHigh, Roll)),
				 Whole(UCataclysmItemModifiers::RolledScaleStep(E, Roll) / 1000.0f));
		 },
		 TEXT("This weapon has 20% more damage for every 100,000 kills")},
		// A LOCKOUT, WHICH ROLLS UP: the longest is the harshest. Its row stated
		// a fixed 2 seconds while its text showed 1 or 2.
		{TEXT("Negative_After_blocking_you_cannot_block_again_for_1_2_se"), Negative, TEXT(""),
		 [&](const FEffect& E, float Roll)
		 {
			 return FString::Printf(TEXT("After blocking you cannot block again for %d seconds"),
				 Whole(UCataclysmItemModifiers::RolledConditionValue(E, Roll)));
		 },
		 TEXT("After blocking you cannot block again for 2 seconds")},
	};

	for (const FCase& Case : Cases)
	{
		const FCataclysmEnchantmentRow* Sentence =
			Case.Sentences->FindRow<FCataclysmEnchantmentRow>(FName(Case.Key), TEXT("test"), false);
		const FEffect* Effect = Effects->FindRow<FEffect>(
			FName(*FString::Printf(TEXT("%s#1"), Case.Key)), TEXT("test"), false);
		if (!TestNotNull(*FString::Printf(TEXT("%s: its sentence row"), Case.Key), Sentence)
			|| !TestNotNull(*FString::Printf(TEXT("%s: its first effect row"), Case.Key), Effect))
		{
			continue;
		}
		TestEqual(*FString::Printf(TEXT("%s: the ranges its sentence marks as rolling down.%s"), Case.Key, Stale),
			Sentence->RollsDown, FString(Case.Marked));
		for (const float Roll : {0.0f, 0.5f, 1.0f})
		{
			TestEqual(*FString::Printf(TEXT("%s at a roll of %.1f: the text states the effect's figure"),
					Case.Key, Roll),
				UCataclysmItemValues::EnchantmentTextFor(Sentence->Effect, Sentence->RollsDown, Roll),
				Case.AsTheEffectGivesIt(*Effect, Roll));
		}
		TestEqual(*FString::Printf(TEXT("%s at a roll of 1: the best for a benefit, the harshest for a drawback.%s"),
				Case.Key, Stale),
			UCataclysmItemValues::EnchantmentTextFor(Sentence->Effect, Sentence->RollsDown, 1.0f),
			FString(Case.AtTheTopRoll));
	}

	// AND A PAIR WITH NO SECOND END DOES NOT ROLL. The three helpers roll when
	// the second end is stated and differs, and NOUGHT IS "NOT STATED": a plain
	// "differs" would roll every unranged row from its figure toward nought.
	// "Blocking an attack grants 10%-20% increased damage for 3 seconds" states
	// one window, 3, in a row with no Condition Value High.
	const FEffect* Unranged = Effects->FindRow<FEffect>(
		FName(TEXT("Positive_Blocking_an_attack_grants_10_20_increased_dama#1")), TEXT("test"), false);
	if (TestNotNull(TEXT("a row with a threshold and no second end"), Unranged)
		&& TestTrue(TEXT("set-up: it states a threshold of 3 and no second end"),
				Unranged->ConditionValue == 3.0f && Unranged->ConditionValueHigh == 0.0f))
	{
		for (const float Roll : {0.0f, 0.5f, 1.0f})
		{
			TestEqual(*FString::Printf(TEXT("an unranged threshold is 3 at a roll of %.1f"), Roll),
				UCataclysmItemModifiers::RolledConditionValue(*Unranged, Roll), 3.0f, 0.0001f);
		}
	}
	return true;
}

// THE SIZE OF A USE'S ROLLED INCREASE COMES FROM THE ROW'S STEP PAIR. Ruled 2026-10-06: "Your cooldown abilities have
// a 5%-20% chance to deal 50%-200% increased damage". The chance is the row's value; the 50 to 200 is its Scale Step
// and Scale Step High, which on this action hold a size and not a step. Both roll from the item's one roll.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentRollUseIncreaseTest,
	"Cataclysm.Enchantments.AUsesRolledIncreaseTakesItsSizeFromTheRowsStepPair",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentRollUseIncreaseTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEnchantmentRollTest;

	/** The real benefit: "Your cooldown abilities have a 5%-20% chance to deal 50%-200% increased damage". */
	const TCHAR* Benefit = TEXT("Positive_Your_cooldown_abilities_have_a_5_20_chance_to");

	UDataTable* Positive = LoadCsv<FCataclysmEnchantmentRow>(TEXT("EnchantmentsPositive.csv"));
	UDataTable* Negative = LoadCsv<FCataclysmEnchantmentRow>(TEXT("EnchantmentsNegative.csv"));
	UDataTable* Effects = NewObject<UDataTable>();
	Effects->RowStruct = FCataclysmEnchantmentEffectRow::StaticStruct();
	const FString Csv =
		FString(TEXT("Name,Enchantment,Stat,ValueKind,ValueLow,ValueHigh,"
					 "RequiredTags,Condition,ConditionValue,Scale,ScaleStep,"
					 "Action,ActionEvent,FractionOf,ScaleMaxSteps,StackSeconds,ScaleOffset,EverySeconds,EveryNth,ScaleStepHigh,StackSecondsHigh,Condition2,ConditionValue2,ConditionValueHigh,TriggerCooldown,EventValue,Ailment,DamageShare\n"))
		+ FString::Printf(TEXT("%s#1,%s,,,5,20,,,0,,50,cooldown_use_increased_damage,skill_use,,0,0,0,0,0,200,0,,0,0,0,0,,0\n"),
						  Benefit, Benefit);
	for (const FString& Problem : Effects->CreateTableFromCSVString(Csv))
	{
		AddError(Problem);
	}
	if (!Positive || !Negative || Effects->GetRowMap().Num() != 1)
	{
		AddError(TEXT("A table could not be read."));
		return false;
	}
	if (!TestNotNull(TEXT("set-up: the benefit is a real row of the positive table"),
					 Positive->FindRow<FCataclysmEnchantmentRow>(FName(Benefit), TEXT("test"), /*bWarnIfRowMissing=*/false)))
	{
		return false;
	}

	const auto ActionAt = [&](float Roll, FCataclysmPoolAction& Out) -> bool
	{
		const FCataclysmItem Helm = Carrying(TEXT("Head_Helm"), Benefit, Roll, DrawbackWithNoEffect, 1.0f);
		FTotals Totals;
		TArray<FCataclysmPoolAction> Actions;
		UCataclysmItemModifiers::AccumulateEnchantmentsInto(Totals, {Helm}, Effects, Positive, Negative, &Actions);
		for (const FCataclysmPoolAction& Action : Actions)
		{
			if (Action.bUseDealsIncreasedDamage)
			{
				Out = Action;
				return true;
			}
		}
		return false;
	};

	FCataclysmPoolAction Best;
	FCataclysmPoolAction Least;
	if (!TestTrue(TEXT("the row loads as an action that rolls a use's increase, at the top roll"), ActionAt(1.0f, Best))
		|| !TestTrue(TEXT("and at the bottom roll"), ActionAt(0.0f, Least)))
	{
		return false;
	}
	TestTrue(TEXT("it is the action for skills with a cooldown only"), Best.bOnlyASkillWithACooldown);
	TestEqual(TEXT("at the top roll the chance is 20"), Best.Percent, 20.0f, 0.001f);
	TestEqual(TEXT("and the increase is 200, from the row's Scale Step High"), Best.UseIncreasePercent, 200.0f, 0.001f);
	TestEqual(TEXT("at the bottom roll the chance is 5"), Least.Percent, 5.0f, 0.001f);
	TestEqual(TEXT("and the increase is 50, from the row's Scale Step"), Least.UseIncreasePercent, 50.0f, 0.001f);
	return true;
}

// BOTH FIGURES OF A SHARE OF DAMAGE TAKEN LATER COME FROM THE ITEM'S ONE ROLL. Ruled 2026-10-12: "25%-50% of damage
// taken is dealt over 4-8 seconds" is two rows on one enchantment, the share on one stat and the seconds on another,
// so a low roll is 25% over 4 seconds and a high roll 50% over 8. No row is authored: the effect table here is made
// up, in the shape `docs/DECISIONS.md` gives the session that writes the row. The sentence is the real one.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentRollDelayedDamageTest,
	"Cataclysm.Enchantments.TheShareOfDamageTakenLaterAndItsSecondsRiseTogetherOnTheItemsOneRoll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentRollDelayedDamageTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEnchantmentRollTest;

	/** The real benefit: "25%-50% of damage taken is dealt over 4-8 seconds". */
	const TCHAR* Benefit = TEXT("Positive_25_50_of_damage_taken_is_dealt_over_4_8_second");
	const FName Share(UCataclysmDelayedDamage::SharePercentStat);
	const FName Seconds(UCataclysmDelayedDamage::SecondsStat);

	UDataTable* Positive = LoadCsv<FCataclysmEnchantmentRow>(TEXT("EnchantmentsPositive.csv"));
	UDataTable* Negative = LoadCsv<FCataclysmEnchantmentRow>(TEXT("EnchantmentsNegative.csv"));
	UDataTable* Effects = NewObject<UDataTable>();
	Effects->RowStruct = FCataclysmEnchantmentEffectRow::StaticStruct();
	const FString Csv =
		FString(TEXT("Name,Enchantment,Stat,ValueKind,ValueLow,ValueHigh,"
					 "RequiredTags,Condition,ConditionValue,Scale,ScaleStep,"
					 "Action,ActionEvent,FractionOf,ScaleMaxSteps,StackSeconds,ScaleOffset,EverySeconds,EveryNth,ScaleStepHigh,StackSecondsHigh,Condition2,ConditionValue2,ConditionValueHigh,TriggerCooldown,EventValue,Ailment,DamageShare\n"))
		+ FString::Printf(TEXT("%s#1,%s,%s,flat,25,50,,,0,,0,,,,0,0,0,0,0,0,0,,0,0,0,0,,0\n"),
						  Benefit, Benefit, UCataclysmDelayedDamage::SharePercentStat)
		+ FString::Printf(TEXT("%s#2,%s,%s,flat,4,8,,,0,,0,,,,0,0,0,0,0,0,0,,0,0,0,0,,0\n"),
						  Benefit, Benefit, UCataclysmDelayedDamage::SecondsStat);
	for (const FString& Problem : Effects->CreateTableFromCSVString(Csv))
	{
		AddError(Problem);
	}
	if (!Positive || !Negative || Effects->GetRowMap().Num() != 2)
	{
		AddError(TEXT("A table could not be read."));
		return false;
	}
	const FCataclysmEnchantmentRow* Sentence =
		Positive->FindRow<FCataclysmEnchantmentRow>(FName(Benefit), TEXT("test"), /*bWarnIfRowMissing=*/false);
	if (!TestNotNull(TEXT("set-up: the benefit is a real row of the positive table"), Sentence))
	{
		return false;
	}

	/** The one flat figure an item at this roll puts on a stat, or -1 when it puts none or more than one. */
	const auto FigureAt = [&](float Roll, FName Stat) -> float
	{
		const FCataclysmItem Helm = Carrying(TEXT("Head_Helm"), Benefit, Roll, DrawbackWithNoEffect, 1.0f);
		FTotals Totals;
		UCataclysmItemModifiers::AccumulateEnchantmentsInto(Totals, {Helm}, Effects, Positive, Negative, nullptr);
		const TArray<FCataclysmStatModifier>* Found = Totals.Find(Stat);
		return Found && Found->Num() == 1 && (*Found)[0].Bucket == ECataclysmStatBucket::Flat ? (*Found)[0].Value : -1.0f;
	};

	// THE CONTROL: an item carrying another benefit puts nothing on either stat.
	{
		const FCataclysmItem Other = Carrying(TEXT("Head_Helm"), BlockBenefit, 1.0f, DrawbackWithNoEffect, 1.0f);
		FTotals Totals;
		UCataclysmItemModifiers::AccumulateEnchantmentsInto(Totals, {Other}, Effects, Positive, Negative, nullptr);
		TestNull(TEXT("control: an item carrying another benefit puts nothing on the share"), Totals.Find(Share));
		TestNull(TEXT("control: nor on the seconds"), Totals.Find(Seconds));
	}

	TestEqual(TEXT("at the lowest roll the share is 25"), FigureAt(0.0f, Share), 25.0f, 0.001f);
	TestEqual(TEXT("and the seconds are 4"), FigureAt(0.0f, Seconds), 4.0f, 0.001f);
	TestEqual(TEXT("at the highest roll the share is 50"), FigureAt(1.0f, Share), 50.0f, 0.001f);
	TestEqual(TEXT("and the seconds are 8"), FigureAt(1.0f, Seconds), 8.0f, 0.001f);

	// ONE ROLL SETS BOTH, AND EACH LANDS ON A WRITTEN VALUE OF ITS OWN RANGE: 26 whole percents and 5 whole seconds.
	TestEqual(TEXT("at a roll of a half the share is 38"), FigureAt(0.5f, Share), 38.0f, 0.001f);
	TestEqual(TEXT("and the seconds are 6"), FigureAt(0.5f, Seconds), 6.0f, 0.001f);
	TestEqual(TEXT("at a roll of a quarter the share is 31"), FigureAt(0.25f, Share), 31.0f, 0.001f);
	TestEqual(TEXT("and the seconds are 5"), FigureAt(0.25f, Seconds), 5.0f, 0.001f);

	// AND THE HOVER TEXT SHOWS THE SAME TWO FIGURES, each range of the sentence at the same roll.
	TestEqual(TEXT("the sentence at the lowest roll reads 25% over 4 seconds"),
			  FValues::EnchantmentTextAtRoll(Sentence->Effect, 0.0f),
			  FString(TEXT("25% of damage taken is dealt over 4 seconds")));
	TestEqual(TEXT("at the highest roll it reads 50% over 8 seconds"),
			  FValues::EnchantmentTextAtRoll(Sentence->Effect, 1.0f),
			  FString(TEXT("50% of damage taken is dealt over 8 seconds")));
	TestEqual(TEXT("and at a roll of a half 38% over 6 seconds"),
			  FValues::EnchantmentTextAtRoll(Sentence->Effect, 0.5f),
			  FString(TEXT("38% of damage taken is dealt over 6 seconds")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
