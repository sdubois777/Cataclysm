// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#include "Algo/Reverse.h"

#if WITH_AUTOMATION_TESTS

#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"

/**
 * Which Cataclysms a campaign faces, and the rule that opens the Cataclysm
 * dungeon. Issue #1357.
 *
 * WHAT THESE PIN AND WHAT `tools/tests/test_quest_counts_and_dungeon_senders.py`
 * PINS. These check the behaviour: that a character's draw is a permutation of
 * all eight, that the same seed meets the same Cataclysms, that clearing a Quest
 * dungeon advances the Cataclysm that sent it and no other, and, since
 * 2026-12-09, that each finished Cataclysm opens its own boss. The Python test
 * checks the numbers still match `sim/cataclysm_sim/config.py` and
 * `docs/Cataclysm_GDD_v2.md`. Neither can notice what the other does, which is
 * the arrangement every other port in this module is in.
 *
 * UNTIL 2026-12-09 THE BOSS OPENED AT HALF THE ACTIVE CATACLYSMS, ROUNDED UP, and
 * two tests here told the ceiling from a floor at the odd counts. The rule and
 * those tests were retired with per-Cataclysm bosses, slice S3.
 */

namespace CataclysmRosterTest
{
	UCataclysmEmpireRun* MakeRun(int32 Seed, int32 DifficultyTier)
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		Run->Begin(Seed, ECataclysmSurgeMode::Static, /* LethalityRung */ 0,
				   DifficultyTier);
		return Run;
	}

	/**
	 * Puts a cleared Quest dungeon belonging to one Cataclysm through the live
	 * path.
	 *
	 * THROUGH `ClearDungeon` AND NOT BY SETTING THE TALLY, which is the whole
	 * point: the thing under test is that the run reads
	 * `FCataclysmDungeon::Cataclysm` off the dungeon and credits the right
	 * Cataclysm. Writing the tally by hand would test the tally.
	 *
	 * IT DOES NOT GO THROUGH THE CLOCK. `ClearDungeon` calls `RemoveDungeon`,
	 * which takes the dungeon out of both lists and does not mind that no timer
	 * was ever started for it.
	 */
	void ClearOneQuestDungeonFor(UCataclysmEmpireRun& Run,
								 ECataclysmType Cataclysm)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = Run.NextDungeonId++;
		Dungeon.Type = ECataclysmDungeonType::Quest;
		Dungeon.Cataclysm = Cataclysm;
		Dungeon.CityId = Run.Map->Cities[0].CityId;

		Run.Dungeons.Add(Dungeon);
		Run.ClearDungeon(Dungeon.DungeonId);
	}

	/**
	 * The order a seed drew before the project owner's ruling of 2026-11-26: all eight, shuffled on `OrderFor`'s own
	 * stream, with nothing moved. Written out here rather than read from `OrderFor`, so a test can compare the two.
	 */
	TArray<ECataclysmType> WholeRosterShuffle(int32 Seed)
	{
		TArray<ECataclysmType> Order = UCataclysmRoster::All();
		FRandomStream Stream(UCataclysmRoster::MixedSeed(Seed, UCataclysmRoster::OrderSalt));
		for (int32 Index = Order.Num() - 1; Index > 0; --Index)
		{
			Order.Swap(Index, Stream.RandRange(0, Index));
		}
		return Order;
	}

	/** Clears exactly as many as this Cataclysm asks for. */
	void FinishOneCataclysm(UCataclysmEmpireRun& Run, ECataclysmType Cataclysm)
	{
		const int32 Needed = Run.QuestObjectivesToFinish(Cataclysm);
		for (int32 Index = 0; Index < Needed; ++Index)
		{
			ClearOneQuestDungeonFor(Run, Cataclysm);
		}
	}
}

// ---------------------------------------------------------------------------
// What each Cataclysm asks for
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterObjectiveCountsTest,
	"Cataclysm.Roster.EachCataclysmAsksForItsOwnNumberOfQuestDungeons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRosterObjectiveCountsTest::RunTest(const FString& Parameters)
{
	// `docs/Cataclysm_GDD_v2.md` SECTION XI, all eight. The owner was asked
	// whether to keep them or settle on one number and answered "Keep the
	// per-Cataclysm numbers".
	const TMap<ECataclysmType, int32> Expected = {
		{ ECataclysmType::Demonic,    10 },
		{ ECataclysmType::Death,       5 },
		{ ECataclysmType::War,        10 },
		{ ECataclysmType::Pestilence,  5 },
		{ ECataclysmType::Famine,      5 },
		{ ECataclysmType::Celestial,  10 },
		{ ECataclysmType::Chaos,       8 },
		{ ECataclysmType::Void,        5 },
	};

	for (const TPair<ECataclysmType, int32>& Row : Expected)
	{
		TestEqual(FString::Printf(TEXT("%s asks for %d"),
								  *UCataclysmRoster::NameFor(Row.Key).ToString(),
								  Row.Value),
				  UCataclysmRoster::QuestObjectivesFor(Row.Key), Row.Value);
	}

	// **THEY ARE NOT ALL THE SAME, AND THAT IS THE DESIGN.** Without this the
	// table above would pass on an implementation that returned one flat number
	// if the flat number happened to be right for some of them -- and a flat 8
	// is exactly what the model held until this issue.
	TestNotEqual(TEXT("Death asks for less than Demonic"),
				 UCataclysmRoster::QuestObjectivesFor(ECataclysmType::Death),
				 UCataclysmRoster::QuestObjectivesFor(ECataclysmType::Demonic));

	// `None` IS NOT A CATACLYSM AND ASKS FOR NOTHING.
	TestEqual(TEXT("an unassigned dungeon's Cataclysm asks for nothing"),
			  UCataclysmRoster::QuestObjectivesFor(ECataclysmType::None), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterCountsShrinkTest,
	"Cataclysm.Roster.EachCountShrinksByTheSquareRootOfTheCataclysmsFaced",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER'S RULE OF 2026-12-06, ceil(count / sqrt(faced)), at every faced count from one to eight, for each of the
 * three sizes of count, written out rather than computed so the test cannot share a mistake with the code. Then the
 * clamp at either end, and tier 8's total. Prints "COUNTS SHRINK".
 */
bool FCataclysmRosterCountsShrinkTest::RunTest(const FString& Parameters)
{
	struct FRow
	{
		ECataclysmType Cataclysm;
		int32 ByFaced[8];
	};
	const FRow Rows[] = {
		{ ECataclysmType::Demonic, { 10, 8, 6, 5, 5, 5, 4, 4 } },
		{ ECataclysmType::Chaos,   {  8, 6, 5, 4, 4, 4, 4, 3 } },
		{ ECataclysmType::Death,   {  5, 4, 3, 3, 3, 3, 2, 2 } },
	};
	for (const FRow& Row : Rows)
	{
		FString Printed;
		for (int32 Faced = 1; Faced <= 8; ++Faced)
		{
			const int32 Got = UCataclysmRoster::QuestObjectivesNeededFor(Row.Cataclysm, Faced);
			TestEqual(FString::Printf(TEXT("%s facing %d asks for %d"),
									  *UCataclysmRoster::NameFor(Row.Cataclysm).ToString(), Faced,
									  Row.ByFaced[Faced - 1]),
					  Got, Row.ByFaced[Faced - 1]);
			Printed += FString::Printf(TEXT("%s%d"), Faced > 1 ? TEXT(",") : TEXT(""), Got);
		}
		AddInfo(FString::Printf(TEXT("COUNTS SHRINK: %s %s"),
								*UCataclysmRoster::NameFor(Row.Cataclysm).ToString(), *Printed));
	}

	// CLAMPED TO ONE .. EIGHT, so a malformed count neither divides by zero nor shrinks past the roster.
	TestEqual(TEXT("facing none reads as facing one"),
			  UCataclysmRoster::QuestObjectivesNeededFor(ECataclysmType::Demonic, 0), 10);
	TestEqual(TEXT("facing nine reads as facing eight"),
			  UCataclysmRoster::QuestObjectivesNeededFor(ECataclysmType::Demonic, 9), 4);
	TestEqual(TEXT("None still asks for nothing"),
			  UCataclysmRoster::QuestObjectivesNeededFor(ECataclysmType::None, 3), 0);

	// TIER 8'S EIGHT TOGETHER: 23, against 58 at the full counts, the figure in the ruling's entry.
	int32 Total = 0;
	int32 FullTotal = 0;
	for (int32 Index = 1; Index <= 8; ++Index)
	{
		const ECataclysmType Cataclysm = static_cast<ECataclysmType>(Index);
		Total += UCataclysmRoster::QuestObjectivesNeededFor(Cataclysm, 8);
		FullTotal += UCataclysmRoster::QuestObjectivesFor(Cataclysm);
	}
	TestEqual(TEXT("tier 8's eight ask for 23 together"), Total, 23);
	TestEqual(TEXT("CONTROL: against 58 at the design counts"), FullTotal, 58);
	AddInfo(FString::Printf(TEXT("COUNTS SHRINK: tier 8 asks for %d together, %d at the design counts"),
							Total, FullTotal));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterOneFacedKeepsTheDesignCountTest,
	"Cataclysm.Roster.ARunFacingOneCataclysmAsksForTheDesignCount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** THE CONTROL: facing one, every Cataclysm asks for exactly its design count, so the shrink is the faced count's. */
bool FCataclysmRosterOneFacedKeepsTheDesignCountTest::RunTest(const FString& Parameters)
{
	for (int32 Index = 1; Index <= 8; ++Index)
	{
		const ECataclysmType Cataclysm = static_cast<ECataclysmType>(Index);
		TestEqual(FString::Printf(TEXT("%s facing one asks for its design count"),
								  *UCataclysmRoster::NameFor(Cataclysm).ToString()),
				  UCataclysmRoster::QuestObjectivesNeededFor(Cataclysm, 1),
				  UCataclysmRoster::QuestObjectivesFor(Cataclysm));
	}
	return true;
}

// ---------------------------------------------------------------------------
// Which Cataclysms a character faces
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterOrderIsAPermutationTest,
	"Cataclysm.Roster.ACharactersOrderHoldsAllEightCataclysmsExactlyOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRosterOrderIsAPermutationTest::RunTest(const FString& Parameters)
{
	for (int32 Seed = 0; Seed < 200; ++Seed)
	{
		const TArray<ECataclysmType> Order = UCataclysmRoster::OrderFor(Seed);

		TestEqual(FString::Printf(TEXT("seed %d draws eight"), Seed),
				  Order.Num(), UCataclysmRoster::Count);

		// A SHUFFLE THAT DROPPED OR DUPLICATED AN ENTRY WOULD STILL BE EIGHT
		// LONG if it duplicated one and lost another, which is exactly what a
		// Fisher-Yates written with the wrong bound does.
		TSet<ECataclysmType> Seen(Order);
		TestEqual(FString::Printf(TEXT("seed %d draws eight DIFFERENT ones"),
								  Seed),
				  Seen.Num(), UCataclysmRoster::Count);

		TestFalse(FString::Printf(
			TEXT("and seed %d does not draw the unassigned value"), Seed),
			Seen.Contains(ECataclysmType::None));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterSeedIsTheCharacterTest,
	"Cataclysm.Roster.TheSameSeedMeetsTheSameCataclysmsAndAHigherTierAddsToThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRosterSeedIsTheCharacterTest::RunTest(const FString& Parameters)
{
	// THE PROJECT OWNER'S RULING OF 2026-09-06, verbatim: "if they are on t3
	// with demonic/war/death they restart with those same cataclysms". Replaying
	// is re-running the seed, so the seed has to decide the set.
	for (int32 Seed = 0; Seed < 50; ++Seed)
	{
		const TArray<ECataclysmType> Order = UCataclysmRoster::OrderFor(Seed);

		// **THE ACTIVE SET IS A PREFIX OF THE DRAW AND NOT A SECOND DRAW.** That
		// is the whole reason a character's Cataclysms survive a restart: a
		// separate roll per tier would give a replay a different world even from
		// the same seed. Asserting that `OrderFor` returns the same thing twice
		// would prove only that a pure function is pure.
		for (int32 Tier = 1; Tier <= 8; ++Tier)
		{
			const TArray<ECataclysmType> Active =
				UCataclysmRoster::ActiveFor(Seed, Tier);

			for (int32 Index = 0; Index < Tier; ++Index)
			{
				TestEqual(FString::Printf(
					TEXT("seed %d's tier %d set is the first %d of its draw"),
					Seed, Tier, Tier), Active[Index], Order[Index]);
			}
		}

		// AND CLIMBING A TIER ADDS ONE RATHER THAN RE-ROLLING THE WORLD. That is
		// one character getting further, not two unrelated campaigns.
		for (int32 Tier = 1; Tier < 8; ++Tier)
		{
			const TArray<ECataclysmType> Lower =
				UCataclysmRoster::ActiveFor(Seed, Tier);
			const TArray<ECataclysmType> Higher =
				UCataclysmRoster::ActiveFor(Seed, Tier + 1);

			TestEqual(FString::Printf(
				TEXT("seed %d faces %d Cataclysms at tier %d"),
				Seed, Tier, Tier), Lower.Num(), Tier);

			for (const ECataclysmType Cataclysm : Lower)
			{
				TestTrue(FString::Printf(
					TEXT("seed %d keeps %s when it climbs past tier %d"),
					Seed, *UCataclysmRoster::NameFor(Cataclysm).ToString(),
					Tier),
					Higher.Contains(Cataclysm));
			}
		}
	}

	// THE CLAMP AT BOTH ENDS. A tier this table has no ninth Cataclysm for gets
	// all eight, and a tier of nothing still faces one.
	TestEqual(TEXT("tier 0 still faces one Cataclysm"),
			  UCataclysmRoster::ActiveCountFor(0), 1);
	TestEqual(TEXT("tier 9 faces the eight that exist"),
			  UCataclysmRoster::ActiveCountFor(9), 8);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterAdjacentSeedsTest,
	"Cataclysm.Roster.AdjacentSeedsDrawUnrelatedOrders",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRosterAdjacentSeedsTest::RunTest(const FString& Parameters)
{
	// WHY THIS IS WORTH A TEST. `FRandomStream` is a linear congruential
	// generator, so two streams initialised one apart produce closely related
	// first draws. `UCataclysmRoster::MixedSeed` exists to break that, and
	// without it the first Cataclysm of seed N and of seed N+1 would march in
	// step -- every character in a sweep block facing nearly the same campaign.
	//
	// **TWO FIRSTS SINCE THE PROJECT OWNER'S RULING OF 2026-11-26**: the built
	// Cataclysms come before the rest (`UCataclysmRoster::Built`), so the first
	// of the whole order is the first BUILT one, and the first unbuilt one sits
	// at `Built().Num()`. Each part is its own shuffle and each is checked here.
	// Until the ruling this asked for all eight as somebody's first and allowed
	// 120 of 400 shared firsts against the 50 chance gives.
	const int32 BuiltCount = UCataclysmRoster::Built().Num();
	const int32 UnbuiltCount = UCataclysmRoster::Count - BuiltCount;

	int32 SameFirst = 0;
	int32 SameFirstUnbuilt = 0;
	TSet<ECataclysmType> Firsts;
	TSet<ECataclysmType> FirstsUnbuilt;

	for (int32 Seed = 0; Seed < 400; ++Seed)
	{
		const TArray<ECataclysmType> Order = UCataclysmRoster::OrderFor(Seed);
		const TArray<ECataclysmType> NextOrder = UCataclysmRoster::OrderFor(Seed + 1);

		Firsts.Add(Order[0]);
		SameFirst += Order[0] == NextOrder[0] ? 1 : 0;

		if (UnbuiltCount > 0)
		{
			FirstsUnbuilt.Add(Order[BuiltCount]);
			SameFirstUnbuilt += Order[BuiltCount] == NextOrder[BuiltCount] ? 1 : 0;
		}
	}

	// EVERY BUILT CATACLYSM IS SOMEBODY'S FIRST. A draw that always began with
	// the same one would be no draw at all, which is the state the model was in
	// before issue #1338: every campaign it ever ran faced Demonic first.
	TestEqual(TEXT("every built Cataclysm is drawn first by some character"),
			  Firsts.Num(), BuiltCount);

	// AND EVERY UNBUILT ONE IS SOMEBODY'S FIRST UNBUILT ONE: the part after the
	// built ones is shuffled too, not left in declaration order.
	TestEqual(TEXT("every unbuilt Cataclysm is the first unbuilt one for some character"),
			  FirstsUnbuilt.Num(), UnbuiltCount);

	// ONE IN `BuiltCount` NEIGHBOURING PAIRS SHARE A FIRST BY CHANCE -- 100 of
	// 400 with four built -- and one in `UnbuiltCount` a first unbuilt one, 100
	// with four. A generator that had not been mixed would give 400 for both,
	// so twice the chance figure still tells the two apart. The Python copy of
	// the generator in `tools/tests/test_a_character_keeps_its_cataclysm_draw.py`
	// gives 90 and 133 with the four built (Demonic, Death, War and the Void,
	// since 2026-12-22), 130 and 105 with the three built from 2026-12-03, and
	// gave 205 and 84 with the two built from 2026-11-26.
	const int32 ChanceFirst = 400 / FMath::Max(BuiltCount, 1);
	TestTrue(FString::Printf(
		TEXT("neighbouring seeds share a first Cataclysm %d times in 400, "
			 "which is near the %d chance alone gives"), SameFirst, ChanceFirst),
		SameFirst < 2 * ChanceFirst);

	if (UnbuiltCount > 0)
	{
		const int32 ChanceUnbuilt = 400 / UnbuiltCount;
		TestTrue(FString::Printf(
			TEXT("neighbouring seeds share a first unbuilt Cataclysm %d times "
				 "in 400, which is near the %d chance alone gives"),
			SameFirstUnbuilt, ChanceUnbuilt),
			SameFirstUnbuilt < 2 * ChanceUnbuilt);
	}

	return true;
}

// ---------------------------------------------------------------------------
// Only the built Cataclysms are drawn first -- the project owner's ruling of
// 2026-11-26: "yeah only draw the ones that are built. It's kinda pointless to
// test stuff that isn't even in the game."
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterBuiltNamesTest,
	"Cataclysm.Roster.TheBuiltCataclysmsAreDemonicDeathWarAndTheVoid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WHICH CATACLYSMS ARE BUILT, BY NAME: Demonic, Death, War and the Void. War was taken off the list on 2026-11-26, the
 * project owner play-testing ("it put me in the war cataclysm, which as far as i'm aware is not built yet"), and put back
 * on 2026-12-03, when the owner chose "Count War as built now". The Void joined on 2026-12-22. Every other roster test
 * reads `Built` and its count, so none of them would notice one taken off the list again; this one does. When another
 * Cataclysm is built, it changes here with the list. THE CONTROL: a Cataclysm nobody counts as built, Pestilence, is not
 * built either.
 */
bool FCataclysmRosterBuiltNamesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("four Cataclysms are built"), UCataclysmRoster::Built().Num(), 4);
	TestTrue(TEXT("Demonic is built"), UCataclysmRoster::IsBuilt(ECataclysmType::Demonic));
	TestTrue(TEXT("Death is built"), UCataclysmRoster::IsBuilt(ECataclysmType::Death));
	TestTrue(TEXT("War is built, since the owner's choice of 2026-12-03"), UCataclysmRoster::IsBuilt(ECataclysmType::War));
	TestTrue(TEXT("the Void is built, since 2026-12-22"), UCataclysmRoster::IsBuilt(ECataclysmType::Void));
	TestFalse(TEXT("CONTROL: Pestilence is not built"), UCataclysmRoster::IsBuilt(ECataclysmType::Pestilence));

	// AND THE TESTS' OVERRIDE (`FCataclysmBuiltCataclysmsForTests`), which fixed-seed tests hold: inside its scope the
	// list is the one it names, nested scopes restore in order, and once the last is gone War is built again.
	{
		const FCataclysmBuiltCataclysmsForTests Outer({ECataclysmType::Demonic});
		TestFalse(TEXT("inside an override naming Demonic alone War is not built"),
				  UCataclysmRoster::IsBuilt(ECataclysmType::War));
		{
			const FCataclysmBuiltCataclysmsForTests Inner({ECataclysmType::Pestilence});
			TestTrue(TEXT("a nested override names its own list"), UCataclysmRoster::IsBuilt(ECataclysmType::Pestilence)
				&& !UCataclysmRoster::IsBuilt(ECataclysmType::Demonic));
		}
		TestTrue(TEXT("and leaving it restores the outer one"), UCataclysmRoster::IsBuilt(ECataclysmType::Demonic)
			&& !UCataclysmRoster::IsBuilt(ECataclysmType::Pestilence));
	}
	TestTrue(TEXT("once every override is gone War is built"), UCataclysmRoster::IsBuilt(ECataclysmType::War));
	TestEqual(TEXT("and four are built again"), UCataclysmRoster::Built().Num(), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterOnlyBuiltAtLowTiersTest,
	"Cataclysm.Roster.ATierNoHigherThanTheBuiltCountFacesOnlyBuiltCataclysms",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRosterOnlyBuiltAtLowTiersTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmRosterTest;

	const int32 BuiltCount = UCataclysmRoster::Built().Num();

	// SET-UP: THE LIST IS A LIST OF CATACLYSMS. Written against the count, so
	// building another is the one line in `Built` and not a second one here.
	// `TheBuiltCataclysmsAreDemonicDeathWarAndTheVoid` pins the names.
	TestTrue(FString::Printf(TEXT("set-up: some Cataclysms are built (%d)"), BuiltCount),
			 BuiltCount > 0 && BuiltCount <= UCataclysmRoster::Count);
	TestEqual(TEXT("set-up: no built Cataclysm is listed twice"),
			  TSet<ECataclysmType>(UCataclysmRoster::Built()).Num(), BuiltCount);
	TestFalse(TEXT("set-up: the unassigned value is not built"),
			  UCataclysmRoster::IsBuilt(ECataclysmType::None));
	for (const ECataclysmType Cataclysm : UCataclysmRoster::Built())
	{
		TestTrue(FString::Printf(TEXT("set-up: built %s is one of the eight"),
								 *UCataclysmRoster::NameFor(Cataclysm).ToString()),
				 UCataclysmRoster::All().Contains(Cataclysm));
	}

	int32 UnbuiltInFront = 0;
	int32 OldUnbuiltInFront = 0;
	for (int32 Seed = 0; Seed < 1000; ++Seed)
	{
		for (int32 Tier = 1; Tier <= BuiltCount; ++Tier)
		{
			for (const ECataclysmType Cataclysm : UCataclysmRoster::ActiveFor(Seed, Tier))
			{
				UnbuiltInFront += UCataclysmRoster::IsBuilt(Cataclysm) ? 0 : 1;
			}
		}

		// THE CONTROL: THE DRAW BEFORE THE RULING, the same stream shuffling
		// all eight with nothing moved, read by the same count. It is what
		// says the count above can be anything but nought.
		const TArray<ECataclysmType> Old = WholeRosterShuffle(Seed);
		for (int32 Index = 0; Index < BuiltCount; ++Index)
		{
			OldUnbuiltInFront += UCataclysmRoster::IsBuilt(Old[Index]) ? 0 : 1;
		}
	}

	AddInfo(FString::Printf(TEXT("ONLY BUILT: over 1000 seeds at tiers 1 to %d, %d unbuilt Cataclysms faced; the draw "
								 "before the ruling put %d unbuilt ones in the first %d"),
							BuiltCount, UnbuiltInFront, OldUnbuiltInFront, BuiltCount));

	TestEqual(FString::Printf(TEXT("over 1000 seeds, no run at tiers 1 to %d faces an unbuilt Cataclysm"), BuiltCount),
			  UnbuiltInFront, 0);
	TestTrue(TEXT("CONTROL: the whole roster's shuffle, with no built ones moved to the front, would have"),
			 OldUnbuiltInFront > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterUnbuiltAfterBuiltTest,
	"Cataclysm.Roster.ATierPastTheBuiltCountAddsAnUnbuiltCataclysmAfterThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRosterUnbuiltAfterBuiltTest::RunTest(const FString& Parameters)
{
	const int32 BuiltCount = UCataclysmRoster::Built().Num();
	if (BuiltCount >= UCataclysmRoster::Count)
	{
		// EVERY CATACLYSM BUILT: there is no tier past the built ones, and that is the day this test retires.
		AddInfo(TEXT("UNBUILT AFTER: every Cataclysm is built, so no tier takes an unbuilt one"));
		return true;
	}

	// THE FIRST TIER THAT NEEDS MORE THAN THE BUILT ONES -- tier 5 with four
	// built. Its first `BuiltCount` are the built ones, every one of them, and
	// the one it adds is not built.
	const int32 Tier = BuiltCount + 1;
	int32 BuiltLast = 0;
	int32 NotEveryBuiltOne = 0;

	for (int32 Seed = 0; Seed < 1000; ++Seed)
	{
		const TArray<ECataclysmType> Active = UCataclysmRoster::ActiveFor(Seed, Tier);
		BuiltLast += UCataclysmRoster::IsBuilt(Active[BuiltCount]) ? 1 : 0;

		bool bEveryBuiltOneInFront = true;
		for (const ECataclysmType Cataclysm : UCataclysmRoster::Built())
		{
			const int32 At = Active.Find(Cataclysm);
			if (At == INDEX_NONE || At >= BuiltCount)
			{
				bEveryBuiltOneInFront = false;
			}
		}
		NotEveryBuiltOne += bEveryBuiltOneInFront ? 0 : 1;
	}

	AddInfo(FString::Printf(TEXT("UNBUILT AFTER: over 1000 seeds at tier %d, %d added a built one; %d fronts were not "
								 "the built ones"), Tier, BuiltLast, NotEveryBuiltOne));

	TestEqual(FString::Printf(TEXT("the Cataclysm tier %d adds is never a built one"), Tier), BuiltLast, 0);
	TestEqual(FString::Printf(TEXT("and tier %d's first %d are every built one"), Tier, BuiltCount),
			  NotEveryBuiltOne, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterOrderRuleTest,
	"Cataclysm.Roster.AnOrderIsTheRostersShuffleWithTheBuiltOnesMovedToTheFront",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRosterOrderRuleTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmRosterTest;

	// THE RULE EXACTLY, AND SO DETERMINISM BY SEED: the expected order is
	// worked out from the seed alone, by the draw before the ruling and a
	// split that keeps each part's order. An order that depended on anything
	// else -- the clock, a run's own stream, how often it had been asked --
	// would not match it.
	int32 Mismatched = 0;
	int32 Moved = 0;
	for (int32 Seed = 0; Seed < 1000; ++Seed)
	{
		const TArray<ECataclysmType> Whole = WholeRosterShuffle(Seed);
		TArray<ECataclysmType> Expected;
		for (const ECataclysmType Cataclysm : Whole)
		{
			if (UCataclysmRoster::IsBuilt(Cataclysm))
			{
				Expected.Add(Cataclysm);
			}
		}
		for (const ECataclysmType Cataclysm : Whole)
		{
			if (!UCataclysmRoster::IsBuilt(Cataclysm))
			{
				Expected.Add(Cataclysm);
			}
		}

		Mismatched += UCataclysmRoster::OrderFor(Seed) == Expected ? 0 : 1;
		Moved += Whole == Expected ? 0 : 1;
	}

	// AND A CHARACTER'S TWO RUNS, each with its own run seed, face the same
	// list: what a run faces is the character's seed's and nothing of the run's.
	UCataclysmEmpireRun* First = NewObject<UCataclysmEmpireRun>();
	First->BeginForCharacter(/* InSeed */ 11, /* InCataclysmOrderSeed */ 24681357, ECataclysmSurgeMode::Static, 0, 4);
	UCataclysmEmpireRun* Second = NewObject<UCataclysmEmpireRun>();
	Second->BeginForCharacter(/* InSeed */ 12, /* InCataclysmOrderSeed */ 24681357, ECataclysmSurgeMode::Static, 0, 4);

	AddInfo(FString::Printf(TEXT("ORDER RULE: %d of 1000 seeds differ from the rule; the split moved something for %d"),
							Mismatched, Moved));

	TestEqual(TEXT("every one of 1000 seeds draws the roster's shuffle with the built ones moved to the front"),
			  Mismatched, 0);
	TestTrue(TEXT("CONTROL: the split moves something for some seeds, so the comparison is not of a shuffle with itself"),
			 Moved > 0);
	TestTrue(TEXT("two runs of one character, on different run seeds, face the same Cataclysms in the same order"),
			 First->ActiveCataclysms == Second->ActiveCataclysms
			 && First->ActiveCataclysms == UCataclysmRoster::ActiveFor(24681357, 4));
	return true;
}

// ---------------------------------------------------------------------------
// A run counting objectives per Cataclysm
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterRunKnowsItsCataclysmsTest,
	"Cataclysm.Roster.ARunFacesAsManyCataclysmsAsItsDifficultyTier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRosterRunKnowsItsCataclysmsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmRosterTest;

	for (int32 Tier = 1; Tier <= 8; ++Tier)
	{
		UCataclysmEmpireRun* Run = MakeRun(/* Seed */ 20 + Tier, Tier);

		TestEqual(FString::Printf(TEXT("a tier %d run faces %d"), Tier, Tier),
				  Run->ActiveCataclysms.Num(), Tier);

		// AND EVERY ONE OF THEM IS A KEY BEFORE ANYTHING HAS BEEN CLEARED, so a
		// Cataclysm that never sends a quest dungeon still reads as zero rather
		// than as missing.
		TestEqual(FString::Printf(
			TEXT("and holds a tally for each of the %d"), Tier),
			Run->QuestObjectivesByCataclysm.Num(), Tier);

		for (const ECataclysmType Cataclysm : Run->ActiveCataclysms)
		{
			TestEqual(TEXT("which starts at nothing"),
					  Run->QuestObjectivesFor(Cataclysm), 0);
		}

		// EVERY ONE, SINCE 2026-12-09: each Cataclysm has its own boss and the run is won when the last dies.
		TestEqual(FString::Printf(
			TEXT("a tier %d run needs all %d Cataclysms finished to be won"), Tier, Tier),
			Run->CataclysmDungeonRequirement(), Tier);

		TestFalse(TEXT("and the Cataclysm dungeon is shut to begin with"),
				  Run->IsCataclysmDungeonUnlocked());
	}

	// A RUN THAT NEVER BEGAN FACES NOTHING AND IS NOT UNLOCKED. Half of nothing
	// must not be a win.
	UCataclysmEmpireRun* Unstarted = NewObject<UCataclysmEmpireRun>();
	TestFalse(TEXT("a run that never began has not unlocked anything"),
			  Unstarted->IsCataclysmDungeonUnlocked());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterObjectiveGoesToItsSenderTest,
	"Cataclysm.Roster.AClearedQuestDungeonCountsForTheCataclysmThatSentIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRosterObjectiveGoesToItsSenderTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmRosterTest;

	// FOUR ACTIVE, so there is somewhere for a miscounted objective to go. With
	// one active Cataclysm every credit lands on it whether the code reads the
	// dungeon or not, and the test would prove nothing.
	UCataclysmEmpireRun* Run = MakeRun(/* Seed */ 77, /* DifficultyTier */ 4);

	const ECataclysmType Credited = Run->ActiveCataclysms[0];
	const ECataclysmType Other = Run->ActiveCataclysms[1];

	ClearOneQuestDungeonFor(*Run, Credited);
	ClearOneQuestDungeonFor(*Run, Credited);
	ClearOneQuestDungeonFor(*Run, Other);

	TestEqual(TEXT("the Cataclysm that sent two got two"),
			  Run->QuestObjectivesFor(Credited), 2);
	TestEqual(TEXT("the one that sent one got one"),
			  Run->QuestObjectivesFor(Other), 1);

	for (int32 Index = 2; Index < Run->ActiveCataclysms.Num(); ++Index)
	{
		TestEqual(TEXT("and the ones that sent nothing got nothing"),
				  Run->QuestObjectivesFor(Run->ActiveCataclysms[Index]), 0);
	}

	// THE RUN'S TOTAL IS STILL THE TOTAL. It is what the empire screen shows and
	// it is deliberately kept; what it cannot do is answer the unlock rule.
	TestEqual(TEXT("and the run's own total is all three"),
			  Run->QuestObjectives, 3);

	// **AN ORDINARY DUNGEON EARNS NOTHING EVEN THOUGH IT NAMES A CATACLYSM.**
	// Every dungeon a surge lands carries one, so crediting on the field alone
	// rather than on the field AND the kind would pay the player for clearing
	// anything at all.
	FCataclysmDungeon Basic;
	Basic.DungeonId = Run->NextDungeonId++;
	Basic.Type = ECataclysmDungeonType::Basic;
	Basic.Cataclysm = Credited;
	Basic.CityId = Run->Map->Cities[0].CityId;
	Run->Dungeons.Add(Basic);
	Run->ClearDungeon(Basic.DungeonId);

	TestEqual(TEXT("clearing an ordinary dungeon earns its Cataclysm nothing"),
			  Run->QuestObjectivesFor(Credited), 2);

	// AND A QUEST DUNGEON NOBODY SENT RAISES THE TOTAL AND NO CATACLYSM. That is
	// the one case where the total and the sum of the map come apart, and it is
	// reachable: a dungeon built by hand carries `None`.
	ClearOneQuestDungeonFor(*Run, ECataclysmType::None);

	TestEqual(TEXT("an unsent quest dungeon still raises the run's total"),
			  Run->QuestObjectives, 4);
	TestFalse(TEXT("but adds no key for the unassigned value"),
			  Run->QuestObjectivesByCataclysm.Contains(ECataclysmType::None));

	return true;
}

// ---------------------------------------------------------------------------
// The gate
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterUnlockAtHalfTest,
	"Cataclysm.Roster.EachFinishedCataclysmOpensItsOwnBossAtEveryTier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRosterUnlockAtHalfTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmRosterTest;

	// EVERY ACTIVE COUNT, played out through the live path. SINCE 2026-12-09 EACH CATACLYSM OPENS ITS OWN BOSS WHEN ITS
	// OWN COUNT IS MET (the owner's ruling of 2026-12-06), and the run is won when every boss has died. Until then the
	// one boss opened at half the active Cataclysms, rounded up.
	for (int32 Tier = 1; Tier <= 8; ++Tier)
	{
		UCataclysmEmpireRun* Run = MakeRun(/* Seed */ 400 + Tier, Tier);

		TestEqual(FString::Printf(TEXT("tier %d needs all %d finished to be won"), Tier, Tier),
				  Run->CataclysmDungeonRequirement(), Run->ActiveCataclysms.Num());
		TestFalse(FString::Printf(TEXT("tier %d is shut with none finished"), Tier), Run->IsCataclysmDungeonUnlocked());

		for (int32 Finished = 0; Finished < Run->ActiveCataclysms.Num(); ++Finished)
		{
			const ECataclysmType Next = Run->ActiveCataclysms[Finished];
			TestFalse(FString::Printf(TEXT("tier %d: the next Cataclysm has no boss before it is finished"), Tier),
					  Run->HasHadItsBoss(Next));

			FinishOneCataclysm(*Run, Next);

			TestTrue(FString::Printf(TEXT("tier %d opens once one is finished"), Tier), Run->IsCataclysmDungeonUnlocked());
			TestEqual(FString::Printf(TEXT("and reports %d finished"), Finished + 1), Run->CataclysmsComplete(),
					  Finished + 1);
			TestTrue(FString::Printf(TEXT("tier %d: finishing it opens its own boss"), Tier), Run->HasHadItsBoss(Next));
			int32 Bosses = 0;
			for (const FCataclysmDungeon& Standing : Run->Dungeons)
			{
				Bosses += Standing.Type == ECataclysmDungeonType::Cataclysm ? 1 : 0;
			}
			TestEqual(FString::Printf(TEXT("tier %d: one boss for each of the %d finished"), Tier, Finished + 1), Bosses,
					  Finished + 1);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterShrunkCountFinishesTest,
	"Cataclysm.Roster.ARunFacingThreeFinishesACataclysmAtItsShrunkCount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THROUGH `ClearDungeon`, a tier 3 run: its first Cataclysm is not finished one quest clear short of the shrunk count
 * and is finished on the clear that meets it, which is fewer than its design count. Then THE CONTROL, a tier 1 run,
 * where the design count is what finishes it and one short of it does not. Prints "SHRUNK COUNT".
 */
bool FCataclysmRosterShrunkCountFinishesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmRosterTest;

	for (const int32 Tier : { 3, 1 })
	{
		UCataclysmEmpireRun* Run = MakeRun(/* Seed */ 3100 + Tier, Tier);
		if (!TestEqual(FString::Printf(TEXT("set-up: a tier %d run faces %d"), Tier, Tier),
					   Run->ActiveCataclysms.Num(), Tier))
		{
			return false;
		}
		const ECataclysmType First = Run->ActiveCataclysms[0];
		const int32 Design = UCataclysmRoster::QuestObjectivesFor(First);
		const int32 Needed = Run->QuestObjectivesToFinish(First);
		AddInfo(FString::Printf(TEXT("SHRUNK COUNT: tier %d, %s, design count %d, finished at %d"), Tier,
								*UCataclysmRoster::NameFor(First).ToString(), Design, Needed));

		if (Tier == 1)
		{
			TestEqual(TEXT("CONTROL: facing one, the count that finishes it is the design count"), Needed, Design);
		}
		else
		{
			TestTrue(TEXT("facing three, the count that finishes it is below the design count"), Needed < Design);
			TestEqual(TEXT("and is the roster's count for three faced"), Needed,
					  UCataclysmRoster::QuestObjectivesNeededFor(First, 3));
		}

		for (int32 Index = 0; Index < Needed - 1; ++Index)
		{
			ClearOneQuestDungeonFor(*Run, First);
		}
		TestFalse(FString::Printf(TEXT("tier %d: one quest clear short, it is not finished"), Tier),
				  Run->IsCataclysmComplete(First));

		ClearOneQuestDungeonFor(*Run, First);
		TestTrue(FString::Printf(TEXT("tier %d: the clear that meets the count finishes it"), Tier),
				 Run->IsCataclysmComplete(First));
		TestEqual(FString::Printf(TEXT("tier %d: and the run counts one finished"), Tier),
				  Run->CataclysmsComplete(), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterCountsAreNotTotalsTest,
	"Cataclysm.Roster.ATotalOfObjectivesOpensOnlyTheBossOfTheCataclysmThatEarnedIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRosterCountsAreNotTotalsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmRosterTest;

	// **THE CASE THE OLD RULE GOT WRONG, AND THE REASON THE COUNTER HAD TO
	// BECOME PER-CATACLYSM.** A player facing four Cataclysms who clears twenty
	// quest dungeons all belonging to one of them has finished one Cataclysm.
	// The run's total says twenty; SINCE 2026-12-09 that opens that one's boss
	// and no other, and the win still needs all four.
	UCataclysmEmpireRun* Run = MakeRun(/* Seed */ 909, /* DifficultyTier */ 4);

	const ECataclysmType Only = Run->ActiveCataclysms[0];

	for (int32 Index = 0; Index < 20; ++Index)
	{
		ClearOneQuestDungeonFor(*Run, Only);
	}

	TestEqual(TEXT("the run's total is twenty"), Run->QuestObjectives, 20);
	TestEqual(TEXT("but only one Cataclysm is finished"),
			  Run->CataclysmsComplete(), 1);
	TestEqual(TEXT("against a win that needs all four"),
			  Run->CataclysmDungeonRequirement(), 4);
	TestTrue(TEXT("so its boss opens"), Run->HasHadItsBoss(Only));
	TestFalse(TEXT("and no other Cataclysm's"),
			  Run->HasHadItsBoss(Run->ActiveCataclysms[1]) || Run->HasHadItsBoss(Run->ActiveCataclysms[2])
				  || Run->HasHadItsBoss(Run->ActiveCataclysms[3]));

	// AND FINISHING A SECOND ONE OPENS ITS BOSS, however few dungeons that took.
	// Death asks for five where Demonic asks for ten, so the second Cataclysm can
	// cost half what the first did -- which is the design, not a loophole.
	FinishOneCataclysm(*Run, Run->ActiveCataclysms[1]);

	TestTrue(TEXT("finishing a second Cataclysm opens its boss"),
			  Run->HasHadItsBoss(Run->ActiveCataclysms[1]));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterWaveIsStampedTest,
	"Cataclysm.Roster.EveryDungeonASurgeLandsNamesTheCataclysmThatSentIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRosterWaveIsStampedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmRosterTest;

	// FOUR ACTIVE AND LONG ENOUGH FOR CITIES TO FALL, so the draw has room to
	// produce more than one answer AND the run builds some Fallen City dungeons,
	// which are the kind nobody sends. Nothing is cleared, so this is the
	// unattended empire `Cataclysm.EmpireRun.AnUnattendedEmpireAlwaysLosesThe
	// PathToThePillar` describes, and it uses the same 2000-day horizon.
	UCataclysmEmpireRun* Run = MakeRun(/* Seed */ 31, /* DifficultyTier */ 4);

	// **EVERY DUNGEON THAT EVER STOOD, AND NOT THE ONES LEFT STANDING AT THE
	// END.** This test asked `Run->Dungeons` once, after 2000 days, and found
	// nothing a surge had landed: `CityFell` removes every dungeon standing on a
	// city it takes and leaves one Fallen City dungeon in their place, so by the
	// time an unattended empire has lost every city, every dungeon on the board
	// is the kind nobody sends. The two controls below caught it -- they read
	// "0 dungeons were sent by somebody" -- which is what they are for.
	//
	// SO THE BOARD IS READ EVERY DAY AND WHAT IT HELD IS ACCUMULATED. A dungeon
	// is examined the first day it appears and never again, which is what the
	// test's own name asks about: what a surge LANDS, not what survives. It is
	// the same correction `analyse_siege_dose.py` makes at length in the
	// simulation -- a census of survivors under-counts whatever destroys its own
	// host.
	//
	// AN IDENTIFIER IS NEVER REUSED, so `Seen` cannot confuse two dungeons:
	// `NextDungeonId` only ever counts up, which `UCataclysmEmpireRun` states
	// and `FireSurge` relies on.
	TSet<ECataclysmType> Senders;
	TSet<int32> Seen;
	int32 Sent = 0;
	int32 FallenCities = 0;
	TArray<FCataclysmDungeon> Everything;

	for (int32 Elapsed = 0; Elapsed < 2000; ++Elapsed)
	{
		Run->AdvanceDay();

		for (const FCataclysmDungeon& Standing : Run->Dungeons)
		{
			bool bAlreadySeen = false;
			Seen.Add(Standing.DungeonId, &bAlreadySeen);
			if (!bAlreadySeen)
			{
				Everything.Add(Standing);
			}
		}
	}

	TestTrue(TEXT("some dungeons landed"), Everything.Num() > 0);

	for (const FCataclysmDungeon& Dungeon : Everything)
	{
		// A FALLEN CITY NAMES NOBODY, because it is made from what a city was
		// carrying rather than sent by anyone. It is the one kind the game
		// itself builds unassigned, which is why the unassigned value has to
		// stay reachable rather than being tidied away.
		if (Dungeon.Type == ECataclysmDungeonType::FallenCity)
		{
			++FallenCities;
			TestEqual(TEXT("a fallen city was sent by nobody"),
					  Dungeon.Cataclysm, ECataclysmType::None);
			continue;
		}

		++Sent;

		TestNotEqual(FString::Printf(
			TEXT("dungeon %d names a Cataclysm"), Dungeon.DungeonId),
			Dungeon.Cataclysm, ECataclysmType::None);

		// **AND IT IS ONE THE RUN ACTUALLY FACES.** A stamp drawn from the whole
		// roster rather than from the active set would hand the player
		// objectives towards a Cataclysm that is not in the campaign, which
		// would make the requirement unmeetable rather than merely wrong.
		TestTrue(FString::Printf(
			TEXT("and dungeon %d's Cataclysm is one of the four active"),
			Dungeon.DungeonId),
			Run->ActiveCataclysms.Contains(Dungeon.Cataclysm));

		Senders.Add(Dungeon.Cataclysm);
	}

	// THE TWO CONTROLS. Both loops above are inside an `if`, so without these a
	// run that landed nothing of one kind would report a check that never ran as
	// a check that passed.
	TestTrue(FString::Printf(TEXT("%d dungeons were sent by somebody"), Sent),
			 Sent > 0);
	TestTrue(FString::Printf(TEXT("and %d cities fell"), FallenCities),
			 FallenCities > 0);

	// MORE THAN ONE OF THEM SENT SOMETHING. Without this the checks above would
	// pass on an implementation that always answered the first active Cataclysm,
	// which is the shape a broken draw takes.
	TestTrue(FString::Printf(
		TEXT("more than one Cataclysm sent something; %d did"), Senders.Num()),
		Senders.Num() > 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRosterActiveAfterAWinTest,
	"Cataclysm.Roster.AListKeptAfterAWinIsWholeAtTierEightAndDrawnAfreshWhenEmpty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmRoster::ActiveAfterAWin`, ruled 2026-12-05, at its edges. The built list is not held: each expectation is
 * built from `OrderFor` of the same seed, asked in the same test, so it holds whatever the game counts as built.
 *
 * - ONE KEPT AT TIER 2: the kept one, then the draw's first other.
 * - ALL EIGHT AT TIER 8, in an order the draw does not give: kept as they are, nothing added.
 * - NONE AT TIER 3: the draw at tier 3, `ActiveFor`.
 * - THREE AT TIER 2, which only a malformed record holds: the first two.
 */
bool FCataclysmRosterActiveAfterAWinTest::RunTest(const FString& Parameters)
{
	const int32 Seed = 7;
	const TArray<ECataclysmType> Order = UCataclysmRoster::OrderFor(Seed);
	if (!TestEqual(TEXT("set-up: the draw holds all eight"), Order.Num(), 8))
	{
		return false;
	}

	const TArray<ECataclysmType> OneKept = UCataclysmRoster::ActiveAfterAWin({Order[2]}, Seed, 2);
	TestTrue(TEXT("one kept at tier 2: it, then the draw's first other"),
			 OneKept == TArray<ECataclysmType>({Order[2], Order[0]}));

	TArray<ECataclysmType> Reversed = Order;
	Algo::Reverse(Reversed);
	TestTrue(TEXT("all eight at tier 8: kept in their order, nothing added"),
			 UCataclysmRoster::ActiveAfterAWin(Reversed, Seed, 8) == Reversed);

	TestTrue(TEXT("none at tier 3: the draw at tier 3"),
			 UCataclysmRoster::ActiveAfterAWin(TArray<ECataclysmType>(), Seed, 3) == UCataclysmRoster::ActiveFor(Seed, 3));

	TestTrue(TEXT("three at tier 2: cut to the first two"),
			 UCataclysmRoster::ActiveAfterAWin({Order[5], Order[6], Order[7]}, Seed, 2)
				 == TArray<ECataclysmType>({Order[5], Order[6]}));
	return true;
}

#endif  // WITH_AUTOMATION_TESTS
