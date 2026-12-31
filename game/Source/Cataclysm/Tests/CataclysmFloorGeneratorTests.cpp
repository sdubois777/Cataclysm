// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "HAL/PlatformTime.h"
#include "Math/RandomStream.h"

/**
 * Tests for the procedural floor generator, issue #40.
 *
 * WHAT THESE PIN, AND WHY IT IS WORTH PINNING NOW. The generator produces a grid
 * of walkable cells and nothing else -- no meshes, no actors, no map. That is
 * deliberate: the automation tests run with `-nullrhi`, so a grid can be checked
 * and a room full of art cannot. Every property here is cheap to hold today and
 * expensive to retrofit once floors are built out of assets.
 *
 * The navigation limits come from the project owner's constraint on 2026-08-21 --
 * "I mostly just want to avoid tiny tedious rooms and hallways that make it
 * annoying for the player to navigate" -- and from what shipped games in the
 * genre had to correct. Diablo 4 patched its dungeons to remove backtracking down
 * hallways to side rooms; Path of Exile's players avoid maze layouts. The sources
 * are recorded on issue #34.
 *
 * THE LIMITS BELOW WERE MEASURED, NOT CHOSEN.
 * `Cataclysm.Dungeon.MeasureWhatEachLayoutProduces` logs what each layout
 * actually produces over a thousand seeds, and every limit here sits outside the
 * worst value that sweep found. What it printed on 2026-08-21:
 *
 *              walkable   single file   longest single   dead    walk to
 *              share      share         file run         ends    the stairs
 *     Halls    >= 0.466   <= 0.0847     <= 1 cell         0      58..133 cells
 *     Caverns  >= 0.263   <= 0.1006     <= 3 cells        0      42..105 cells
 *     Arena    >= 0.521   <= 0.0700     <= 2 cells        0      42..56 cells
 *
 * THE ARENA ROW IS FROM BEFORE ISSUE #3020. Since 2026-12-02 an arena's grid is
 * 30% shorter per side (`FCataclysmFloorGenerator::ArenaSideShare`); a Python
 * copy of the generator measured its walk at 18 to 43 cells and found 12 of
 * 1,000 seeds needing a second attempt. The measurement test below has not been
 * re-run on it; until it is, those two figures are the Python copy's.
 *
 * THE CAVERNS ROW IS FROM BEFORE 2026-12-22, when half of all Caverns floors stopped being nearly empty rectangles and
 * one more than 90% open began to be carved again. A Python copy of the generator found every one of 1,000 at least 28%
 * open inside its outer walls, and 131 that needed more than one attempt, none more than five.
 *
 * On 2026-08-21 no layout needed a second attempt. No walkable cell was ever unreachable.
 * Re-run the measurement after changing a generation constant rather than moving
 * a limit to suit.
 */

namespace CataclysmFloorTest
{
	/**
	 * Every layout a floor can be carved by, for a sweep that cannot miss one.
	 *
	 * NOT THE CATACLYSM BOSS ROOM, THE DEATH CATACLYSM'S GRAVEYARD, THE WAR CATACLYSM'S COLOSSEUM OR THE VOID
	 * CATACLYSM'S NEXUS ROOM, which are not carved: each is one room, the same on every seed, so the sweeps that ask
	 * whether seeds give different floors would fail on them by design. Issue #3037,
	 * `docs/Proposal_Death_Cataclysm_Boss.md` and `docs/Proposal_War_Cataclysm_Boss.md`. The first three's own tests are
	 * at the end of this file and the fourth's in `CataclysmVoidNexusRoomTests.cpp`, and
	 * `Cataclysm.Dungeon.TheSweepsLeaveOutOnlyTheCataclysmRooms` holds this list to those four exceptions.
	 */
	TArray<ECataclysmFloorLayout> EveryLayout()
	{
		TArray<ECataclysmFloorLayout> Out;
		for (uint8 Index = 0; Index < static_cast<uint8>(ECataclysmFloorLayout::Count); ++Index)
		{
			if (static_cast<ECataclysmFloorLayout>(Index) != ECataclysmFloorLayout::CataclysmBossRoom
				&& static_cast<ECataclysmFloorLayout>(Index) != ECataclysmFloorLayout::CataclysmGraveyard
				&& static_cast<ECataclysmFloorLayout>(Index) != ECataclysmFloorLayout::CataclysmColosseum
				&& static_cast<ECataclysmFloorLayout>(Index) != ECataclysmFloorLayout::CataclysmNexusRoom
				// NOR DEATH'S VILLAGE, WHICH IS NOT CARVED EITHER: each floor is one of the baked ones, so over 120 seeds the same
				// floor comes again by design. `Cataclysm.DeathVillage.EveryBakedFloorIsAFloorOfTheGame...` asks of every baked
				// floor what these sweeps ask of a carved one, and `tools/tests/test_village_floors.py` of the files. 2026-12-31.
				&& static_cast<ECataclysmFloorLayout>(Index) != ECataclysmFloorLayout::DeathVillage)
			{
				Out.Add(static_cast<ECataclysmFloorLayout>(Index));
			}
		}
		return Out;
	}

	/** How many seeds each assertion sweeps over. */
	constexpr int32 SweepSeeds = 120;

	/**
	 * How many seeds the measurement sweeps over.
	 *
	 * Wider than the assertions, because the limits are set from what it finds
	 * and a limit set from too few seeds is a limit that fails on the 121st.
	 * A floor costs a third of a millisecond at worst, so this is about a second.
	 */
	constexpr int32 MeasureSeeds = 1000;

	FCataclysmFloorPlan Build(int32 DungeonSeed, int32 FloorNumber,
							  ECataclysmFloorLayout Layout)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = DungeonSeed;
		Request.FloorNumber = FloorNumber;
		Request.Layout = Layout;
		return FCataclysmFloorGenerator::Generate(Request);
	}

	/** Whether two plans are the same floor, cell for cell. */
	bool SameFloor(const FCataclysmFloorPlan& A, const FCataclysmFloorPlan& B)
	{
		return A.Width == B.Width && A.Height == B.Height
			&& A.Cells == B.Cells
			&& A.Entrance == B.Entrance && A.Exit == B.Exit;
	}
}

// ---------------------------------------------------------------------------
// The measurement the limits below are set from
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorMeasureTest,
	"Cataclysm.Dungeon.MeasureWhatEachLayoutProduces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMeasureTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// NOT AN ASSERTION TEST. It reports what the generator does so the limits in
	// the tests below can be set from measured numbers instead of guessed ones.
	// It fails only if a floor cannot be built at all, which every other test
	// here would also catch.
	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		float WorstOpen = 1.0f;
		float WorstNarrow = 0.0f;
		int32 WorstNarrowRun = 0;
		int32 WorstDeadEnds = 0;
		int32 WorstUnreachable = 0;
		int32 ShortestPath = MAX_int32;
		int32 LongestPath = 0;
		int32 MostAttempts = 0;
		int32 Unbuilt = 0;

		for (int32 Seed = 1; Seed <= MeasureSeeds; ++Seed)
		{
			const FCataclysmFloorPlan Plan = Build(Seed, 1, Layout);
			if (!Plan.IsBuilt())
			{
				++Unbuilt;
				continue;
			}
			const FCataclysmFloorQuality Quality = CataclysmMeasureFloor(Plan);

			WorstOpen = FMath::Min(WorstOpen, Quality.OpenFraction);
			WorstNarrow = FMath::Max(WorstNarrow, Quality.NarrowFraction);
			WorstNarrowRun = FMath::Max(WorstNarrowRun, Quality.LongestNarrowRun);
			WorstDeadEnds = FMath::Max(WorstDeadEnds, Quality.DeadEnds);
			WorstUnreachable = FMath::Max(WorstUnreachable, Quality.UnreachableCells);
			ShortestPath = FMath::Min(ShortestPath, Quality.PathLength);
			LongestPath = FMath::Max(LongestPath, Quality.PathLength);
			MostAttempts = FMath::Max(MostAttempts, Plan.Attempts);
		}

		UE_LOG(LogTemp, Display,
			TEXT("CataclysmFloorMeasure %s: open>=%.3f narrow<=%.4f run<=%d ")
			TEXT("deadends<=%d unreachable<=%d path %d..%d attempts<=%d unbuilt=%d"),
			CataclysmFloorLayoutName(Layout), WorstOpen, WorstNarrow,
			WorstNarrowRun, WorstDeadEnds, WorstUnreachable, ShortestPath,
			LongestPath, MostAttempts, Unbuilt);

		TestEqual(FString::Printf(TEXT("%s builds a floor for every seed"),
				  CataclysmFloorLayoutName(Layout)), Unbuilt, 0);
	}

	return true;
}

// ---------------------------------------------------------------------------
// Determinism
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSameSeedTest,
	"Cataclysm.Dungeon.TheSameSeedGivesTheSameFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSameSeedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// Issue #40 requires this twice over: a dungeon must look the same when the
	// player leaves and returns, and a bug in a floor must be reproducible.
	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
		{
			const FCataclysmFloorPlan First = Build(Seed, 3, Layout);
			const FCataclysmFloorPlan Second = Build(Seed, 3, Layout);
			if (!SameFloor(First, Second))
			{
				AddError(FString::Printf(
					TEXT("%s floor 3 of dungeon %d came out differently the "
						 "second time it was generated"),
					CataclysmFloorLayoutName(Layout), Seed));
				return false;
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorDifferentSeedTest,
	"Cataclysm.Dungeon.ADifferentSeedGivesADifferentFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorDifferentSeedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// THE CONTROL FOR THE TEST ABOVE. "The same seed gives the same floor" also
	// passes on a generator that ignores its seed entirely and returns one fixed
	// floor. This is what makes that test worth anything.
	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		int32 Same = 0;
		for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
		{
			const FCataclysmFloorPlan First = Build(Seed, 1, Layout);
			const FCataclysmFloorPlan Second = Build(Seed + 1, 1, Layout);
			Same += SameFloor(First, Second) ? 1 : 0;
		}
		TestEqual(FString::Printf(
			TEXT("%s: neighbouring dungeon seeds never give the same floor"),
			CataclysmFloorLayoutName(Layout)), Same, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorIndependenceTest,
	"Cataclysm.Dungeon.AFloorDoesNotDependOnTheFloorsBeforeIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorIndependenceTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// WHAT THIS IS REALLY GUARDING. Issue #40's third acceptance criterion is
	// that a 150-floor dungeon is affordable, and the answer is to build only the
	// floor the player is standing on. That only works while a floor can be built
	// without the floors before it. This fails the moment somebody caches state
	// between calls.
	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		const FCataclysmFloorPlan Alone = Build(7777, 40, Layout);

		for (int32 Floor = 1; Floor < 40; ++Floor)
		{
			Build(7777, Floor, Layout);
		}
		const FCataclysmFloorPlan AfterTheOthers = Build(7777, 40, Layout);

		TestTrue(FString::Printf(
			TEXT("%s: floor 40 is the same whether or not floors 1 to 39 were "
				 "built first"), CataclysmFloorLayoutName(Layout)),
			SameFloor(Alone, AfterTheOthers));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorConsecutiveTest,
	"Cataclysm.Dungeon.ConsecutiveFloorsAreDifferentFloors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorConsecutiveTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// Adding the floor number to the dungeon's seed instead of mixing them would
	// make floor 2 of dungeon 100 the same floor as floor 1 of dungeon 101, and
	// would leave a dungeon's floors barely distinguishable from each other.
	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		int32 Same = 0;
		for (int32 Floor = 1; Floor < 60; ++Floor)
		{
			if (SameFloor(Build(31, Floor, Layout), Build(31, Floor + 1, Layout)))
			{
				++Same;
			}
		}
		TestEqual(FString::Printf(
			TEXT("%s: no two consecutive floors of one dungeon are the same"),
			CataclysmFloorLayoutName(Layout)), Same, 0);
	}
	return true;
}

// ---------------------------------------------------------------------------
// The floor is playable
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorReachableTest,
	"Cataclysm.Dungeon.TheStairsCanAlwaysBeWalkedTo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorReachableTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// The one property a dungeon floor cannot ship without. Checked alongside
	// unreachable cells, which is the other half of the same fault: floor the
	// player can see across a wall and never stand on.
	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
		{
			const FCataclysmFloorPlan Plan = Build(Seed, 1, Layout);
			const FCataclysmFloorQuality Quality = CataclysmMeasureFloor(Plan);

			if (!Quality.bExitReachable || Quality.UnreachableCells != 0)
			{
				AddError(FString::Printf(
					TEXT("%s dungeon %d floor 1: exit reachable %d, %d walkable "
						 "cells cannot be reached from the entrance"),
					CataclysmFloorLayoutName(Layout), Seed,
					Quality.bExitReachable ? 1 : 0, Quality.UnreachableCells));
				return false;
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorNotAMazeTest,
	"Cataclysm.Dungeon.NoFloorIsAMazeOfPassagesOneCellWide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorNotAMazeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// The project owner's constraint, as a number. A cell in a passage one cell
	// wide has at most two walkable neighbours, because it can only be left the
	// way it was entered. A cell in a passage two cells wide has three. So a run
	// of narrow cells touching each other IS a stretch of single-file passage,
	// and its length is how far the player has to walk in single file.
	//
	// THE FRACTION WAS TRIED FIRST AND WAS TOO BLUNT TO BE WORTH ASSERTING ON.
	// Breaking `ConnectionWidth` to 1, which makes every corridor in a Halls
	// floor single file, moved the fraction only from 0.0847 to 0.1549 -- rooms
	// are most of a floor's cells either way -- and a limit set with any margin
	// above the honest value did not fire. Measured on 2026-08-21. The fraction
	// is still reported by the measurement, because it is worth reading; it is
	// the run length that is held.
	//
	// SIX, AGAINST A WORST MEASURED RUN OF THREE over a thousand seeds of each
	// layout. Three comes from a cavern; a room's four corners are narrow cells
	// but do not touch each other, so each is a run of one.
	constexpr int32 LongestSingleFileRun = 6;

	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
		{
			const FCataclysmFloorPlan Plan = Build(Seed, 1, Layout);
			const FCataclysmFloorQuality Quality = CataclysmMeasureFloor(Plan);

			if (Quality.LongestNarrowRun > LongestSingleFileRun)
			{
				AddError(FString::Printf(
					TEXT("%s dungeon %d floor 1: a stretch of %d cells has to be "
						 "walked in single file, above the %d cell limit. %.1f%% "
						 "of its %d walkable cells are single file."),
					CataclysmFloorLayoutName(Layout), Seed,
					Quality.LongestNarrowRun, LongestSingleFileRun,
					Quality.NarrowFraction * 100.0f, Quality.FloorCells));
				return false;
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorOpenTest,
	"Cataclysm.Dungeon.AFloorIsMostlyOpenSpaceRatherThanRock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorOpenTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
		{
			const FCataclysmFloorPlan Plan = Build(Seed, 1, Layout);
			const FCataclysmFloorQuality Quality = CataclysmMeasureFloor(Plan);

			if (Quality.OpenFraction < FCataclysmFloorGenerator::MinOpenFraction)
			{
				AddError(FString::Printf(
					TEXT("%s dungeon %d floor 1: only %.1f%% of the grid is "
						 "walkable, below the %.1f%% the generator promises, and "
						 "it used %d of %d attempts"),
					CataclysmFloorLayoutName(Layout), Seed,
					Quality.OpenFraction * 100.0f,
					FCataclysmFloorGenerator::MinOpenFraction * 100.0f,
					Plan.Attempts, FCataclysmFloorGenerator::MaxAttempts));
				return false;
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorWalkTest,
	"Cataclysm.Dungeon.TheWalkToTheStairsIsWorthTaking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorWalkTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// The project owner set the pace on 2026-08-21: "Each floor should take the
	// player between 2-5 minutes to complete so long as they're being efficient
	// and don't get unlucky when searching for the stairs."
	//
	// THIS CHECKS THE WALK AND NOT THE MINUTES. Most of those minutes are spent
	// fighting, and no test here knows how long a fight takes. What it can hold
	// is that the shortest route from the entrance to the stairs is a real walk
	// across the floor rather than a few paces. Twenty-five cells is 100 metres
	// at the generator's four-metre cell, which is 25 seconds at the designed
	// default walking speed of 4 metres per second.
	//
	// The shortest measured was 42 cells, in the arena and in a cavern.
	constexpr int32 LeastCells = 25;

	// AND AN UPPER BOUND, because the budget runs out at the other end too. The
	// longest measured was 133 cells in the halls: 532 metres, over two minutes
	// of walking before a single fight. That is already at the top of what a
	// two-to-five minute floor can carry, so this is set 20% above it rather
	// than generously.
	constexpr int32 MostCells = 160;

	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		// AN ARENA HAS NO LEAST WALK, since issue #3020. Only a Horde dungeon is
		// carved as an arena, and "A Horde dungeon has no stairs": the way on is
		// beating the wave, so there is no walk to the stairs for the floor's pace
		// to rest on. Its grid is 30% shorter per side since 2026-12-02, and a
		// Python copy of this generator measured its entrance-to-exit walk at 18 to
		// 43 cells over 1,000 seeds, 174 of them under the 25 above.
		const int32 Least = (Layout == ECataclysmFloorLayout::Arena) ? 0 : LeastCells;

		for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
		{
			const FCataclysmFloorPlan Plan = Build(Seed, 1, Layout);
			const FCataclysmFloorQuality Quality = CataclysmMeasureFloor(Plan);

			if (Quality.PathLength < Least || Quality.PathLength > MostCells)
			{
				AddError(FString::Printf(
					TEXT("%s dungeon %d floor 1: the stairs are %d cells from the "
						 "entrance, outside the %d to %d cell range"),
					CataclysmFloorLayoutName(Layout), Seed,
					Quality.PathLength, Least, MostCells));
				return false;
			}
		}
	}
	return true;
}

// ---------------------------------------------------------------------------
// A deep dungeon is affordable
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorDeepDungeonTest,
	"Cataclysm.Dungeon.ADeepDungeonGeneratesInTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorDeepDungeonTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// Issue #40's third acceptance criterion. Floor counts run past 150 and the
	// Cataclysm dungeon grows past that in the Last Stand.
	//
	// THE BUDGET IS FOR ALL 150 AT ONCE, WHICH IS THE PESSIMISTIC CASE. Nothing
	// makes the game build a floor before the player reaches it, and the test
	// above proves it does not have to. This is here so that a change which makes
	// one floor far slower is noticed.
	//
	// TWO SECONDS AGAINST A MEASURED WORST OF 0.045, which was the caverns. Halls
	// and the arena were near 0.011. The budget is loose on purpose because this
	// only ever runs on a developer's machine -- continuous integration does not
	// build the C++, which is issue #20 -- so it has to survive a slower one
	// without becoming a false alarm.
	//
	// EIGHT SECONDS FOR A TOWN AND FOR LAVA ISLANDS, each of which is made again until one keeps every rule: a stand-alone build of the same code took
	// 10 to 11 ms a town on average and 131 ms at most over 200 (2026-12-23), and of the islands 13 on average and about 120 at most over
	// 4,000 (2026-12-25).
	constexpr int32 Floors = 150;

	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		const bool bIsMadeAgain = Layout == ECataclysmFloorLayout::VoidTown || Layout == ECataclysmFloorLayout::LavaIslands;
		const double MostSecondsForAll = bIsMadeAgain ? 8.0 : 2.0;
		const double Started = FPlatformTime::Seconds();
		int32 Built = 0;
		for (int32 Floor = 1; Floor <= Floors; ++Floor)
		{
			Built += Build(9001, Floor, Layout).IsBuilt() ? 1 : 0;
		}
		const double Took = FPlatformTime::Seconds() - Started;

		UE_LOG(LogTemp, Display,
			TEXT("CataclysmFloorMeasure %s: %d floors in %.3f s (%.1f ms each)"),
			CataclysmFloorLayoutName(Layout), Floors, Took,
			(Took * 1000.0) / Floors);

		TestEqual(FString::Printf(TEXT("%s builds all %d floors"),
				  CataclysmFloorLayoutName(Layout), Floors), Built, Floors);

		TestTrue(FString::Printf(
			TEXT("%s builds %d floors in under %.1f s, took %.3f s"),
			CataclysmFloorLayoutName(Layout), Floors, MostSecondsForAll, Took),
			Took < MostSecondsForAll);
	}
	return true;
}

// ---------------------------------------------------------------------------
// The seed mixing itself
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSeedTest,
	"Cataclysm.Dungeon.FloorSeedsDoNotCollideBetweenNeighbouringDungeons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSeedTest::RunTest(const FString& Parameters)
{
	// THE FAULT THIS RULES OUT. `DungeonSeed + FloorNumber` would give floor 2 of
	// dungeon 100 and floor 1 of dungeon 101 the same seed, so two dungeons side
	// by side would share nearly every floor. Sixty dungeons of sixty floors is
	// 3,600 seeds; if the mixing works they are 3,600 different numbers.
	TSet<int32> Seen;
	int32 Made = 0;

	for (int32 Dungeon = 1; Dungeon <= 60; ++Dungeon)
	{
		for (int32 Floor = 1; Floor <= 60; ++Floor)
		{
			Seen.Add(FCataclysmFloorGenerator::SeedForFloor(Dungeon, Floor));
			++Made;
		}
	}

	TestEqual(TEXT("3,600 dungeon-and-floor pairs give 3,600 different seeds"),
			  Seen.Num(), Made);

	// Never negative, so it can be handed to FRandomStream without a sign to
	// reason about. Checked over inputs that overflow the mixing on purpose.
	bool bAllPositive = true;
	for (int32 Dungeon = -5000; Dungeon <= 5000; Dungeon += 37)
	{
		for (int32 Floor = 1; Floor <= 200; Floor += 7)
		{
			bAllPositive &= FCataclysmFloorGenerator::SeedForFloor(Dungeon, Floor) >= 0;
		}
	}
	TestTrue(TEXT("a floor seed is never negative, including for negative "
				  "dungeon seeds"), bAllPositive);

	return true;
}

// ---------------------------------------------------------------------------
// Floors differ from one another
// ---------------------------------------------------------------------------

namespace CataclysmFloorTest
{
	/**
	 * What the generator will roll one floor to be like.
	 *
	 * MIRRORS `Generate`'s FIRST ATTEMPT EXACTLY, and
	 * `Cataclysm.Dungeon.TheRolledShapeIsTheShapeTheFloorIsBuiltTo` proves it.
	 * Without that proof this whole file could be sweeping numbers nothing uses.
	 */
	FCataclysmFloorShape ShapeFor(int32 DungeonSeed, int32 FloorNumber)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = DungeonSeed;
		Request.FloorNumber = FloorNumber;

		const int32 Seed =
			FCataclysmFloorGenerator::SeedForFloor(DungeonSeed, FloorNumber);
		FRandomStream Stream(FCataclysmFloorGenerator::SeedForFloor(Seed, 1));

		return FCataclysmFloorGenerator::RollShape(Stream, Request);
	}

	/** How many different values a run of numbers took, and the commonest share. */
	struct FSpread
	{
		int32 Distinct = 0;
		float CommonestShare = 1.0f;
		int32 Least = MAX_int32;
		int32 Most = MIN_int32;
	};

	FSpread SpreadOf(const TArray<int32>& Values)
	{
		FSpread Out;
		if (Values.Num() == 0)
		{
			return Out;
		}

		TMap<int32, int32> Counts;
		for (const int32 Value : Values)
		{
			++Counts.FindOrAdd(Value);
			Out.Least = FMath::Min(Out.Least, Value);
			Out.Most = FMath::Max(Out.Most, Value);
		}

		int32 Commonest = 0;
		for (const TPair<int32, int32>& Pair : Counts)
		{
			Commonest = FMath::Max(Commonest, Pair.Value);
		}

		Out.Distinct = Counts.Num();
		Out.CommonestShare =
			static_cast<float>(Commonest) / static_cast<float>(Values.Num());
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorShapeIsUsedTest,
	"Cataclysm.Dungeon.TheRolledShapeIsTheShapeTheFloorIsBuiltTo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorShapeIsUsedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// THE CONTROL FOR EVERY VARIETY TEST BELOW. They sweep what `RollShape`
	// returns, which would be a set of numbers nothing reads if the generator
	// ignored them. This checks the floor that comes out really is the size it
	// was rolled to be, and really has the corridor width it was rolled.
	int32 Checked = 0;
	for (int32 Seed = 1; Seed <= 60; ++Seed)
	{
		const FCataclysmFloorPlan Plan = Build(Seed, 1, ECataclysmFloorLayout::Halls);

		// Only floors that came out on the first attempt, because a re-roll rolls
		// a new shape and the helper above only mirrors the first.
		if (Plan.Attempts != 1)
		{
			continue;
		}
		++Checked;

		const FCataclysmFloorShape Rolled = ShapeFor(Seed, 1);

		TestEqual(FString::Printf(TEXT("dungeon %d: the floor is as wide as it "
									   "was rolled"), Seed),
				  Plan.Width, Rolled.Width);
		TestEqual(FString::Printf(TEXT("dungeon %d: and as deep"), Seed),
				  Plan.Height, Rolled.Height);
		TestEqual(FString::Printf(TEXT("dungeon %d: and the plan reports the "
									   "shape it was built to"), Seed),
				  Plan.Shape.MinLeafSide, Rolled.MinLeafSide);
		TestEqual(FString::Printf(TEXT("dungeon %d: including its corridor width"),
				  Seed), Plan.Shape.ConnectionWidth, Rolled.ConnectionWidth);
	}

	TestTrue(FString::Printf(TEXT("there were floors to check: %d"), Checked),
			 Checked > 40);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorVarietyTest,
	"Cataclysm.Dungeon.FloorsDifferInCharacterAndNotOnlyInArrangement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorVarietyTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// THE FAULT THIS EXISTS FOR, in the project owner's words on 2026-08-21:
	// "Nobody wants to play a 50 floor dungeon where every floor is the same
	// layout, or just some combination of 3 different layouts."
	//
	// Before this, every floor was 40 by 40 cells with corridors exactly two
	// cells wide and between ten and sixteen rectangular rooms. The arrangement
	// varied and nothing else did, and no test could tell -- every guarantee in
	// this file is about ONE floor being good, and a thousand identical good
	// floors satisfy all of them.
	//
	// SWEPT OVER ONE DUNGEON'S FLOORS, NOT OVER DUNGEONS. Floors 1 to 200 of
	// dungeon 1 is the case that matters: a player walks down through them one
	// after another. Variety across dungeons would not help them at all.
	constexpr int32 Floors = 200;

	TArray<int32> Widths, Heights, RoomSizes, CorridorWidths, Loops;
	for (int32 Floor = 1; Floor <= Floors; ++Floor)
	{
		const FCataclysmFloorShape Shape = ShapeFor(/*DungeonSeed=*/1, Floor);
		Widths.Add(Shape.Width);
		Heights.Add(Shape.Height);
		RoomSizes.Add(Shape.MinLeafSide);
		CorridorWidths.Add(Shape.ConnectionWidth);
		Loops.Add(Shape.ExtraConnections);
	}

	struct FKnob
	{
		const TCHAR* Name;
		const TArray<int32>* Values;
		int32 LeastDistinct;
		float MostCommonShare;
	};

	// EACH LIMIT IS WELL INSIDE WHAT THE RANGES ALLOW, so this fails when a knob
	// stops varying and not when a roll comes out lopsided. A knob rolled over
	// seventeen values that produced only three would be a knob barely varying.
	const FKnob Knobs[] = {
		{ TEXT("floor width"),   &Widths,         8, 0.30f },
		{ TEXT("floor depth"),   &Heights,        8, 0.30f },
		{ TEXT("room size"),     &RoomSizes,      5, 0.40f },
		{ TEXT("corridor width"), &CorridorWidths, 2, 0.85f },
		{ TEXT("loops"),         &Loops,          5, 0.40f },
	};

	for (const FKnob& Knob : Knobs)
	{
		const FSpread Spread = SpreadOf(*Knob.Values);

		UE_LOG(LogTemp, Display,
			TEXT("CataclysmFloorVariety %s: %d different values over %d floors, "
				 "%d..%d, commonest is %.0f%%"),
			Knob.Name, Spread.Distinct, Floors, Spread.Least, Spread.Most,
			Spread.CommonestShare * 100.0f);

		TestTrue(FString::Printf(
			TEXT("%s takes at least %d different values across %d floors of one "
				 "dungeon; it took %d (%d to %d)"),
			Knob.Name, Knob.LeastDistinct, Floors, Spread.Distinct,
			Spread.Least, Spread.Most),
			Spread.Distinct >= Knob.LeastDistinct);

		TestTrue(FString::Printf(
			TEXT("no single %s covers more than %.0f%% of floors; the commonest "
				 "covers %.0f%%"),
			Knob.Name, Knob.MostCommonShare * 100.0f,
			Spread.CommonestShare * 100.0f),
			Spread.CommonestShare <= Knob.MostCommonShare);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorPlayVarietyTest,
	"Cataclysm.Dungeon.WalkingDownADungeonIsNotTheSameWalkEveryTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorPlayVarietyTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// THE KNOBS VARYING IS NOT THE POINT; WHAT COMES OUT OF THEM IS. This builds
	// real floors and measures two things a player would notice: how far the
	// stairs are, and how much of the floor is open space. A generator whose
	// knobs varied but whose floors all played the same would pass the test above
	// and fail this one.
	constexpr int32 Floors = 60;

	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		// NOT WAR'S FIELD, which is one size, 160 by 104 metres, by the coordinating session's word of 2026-12-23, so its walk
		// and its openness hardly change: 55 to 62 cells and 73 to 76% over these sixty floors. What does change is held by
		// `Cataclysm.WarField.SixtyFloorsOfADungeonAreLaidOutDifferently`.
		if (Layout == ECataclysmFloorLayout::WarField)
		{
			continue;
		}
		TArray<int32> Walks;
		TArray<int32> OpenPercents;

		for (int32 Floor = 1; Floor <= Floors; ++Floor)
		{
			const FCataclysmFloorPlan Plan = Build(/*DungeonSeed=*/1, Floor, Layout);
			const FCataclysmFloorQuality Quality = CataclysmMeasureFloor(Plan);
			Walks.Add(Quality.PathLength);
			OpenPercents.Add(FMath::RoundToInt(Quality.OpenFraction * 100.0f));
		}

		const FSpread Walk = SpreadOf(Walks);
		const FSpread Open = SpreadOf(OpenPercents);

		UE_LOG(LogTemp, Display,
			TEXT("CataclysmFloorVariety %s over %d floors: walk %d..%d cells "
				 "(%d different), open %d..%d%% (%d different)"),
			CataclysmFloorLayoutName(Layout), Floors, Walk.Least, Walk.Most,
			Walk.Distinct, Open.Least, Open.Most, Open.Distinct);

		// THE WALK IS THE ONE A PLAYER FEELS, AND IT IS JUDGED AS A RATIO.
		//
		// A limit counted in cells would have to be three different limits. An
		// arena is one open space by definition, so its walk is close to the
		// floor's diameter and is bounded by how big a floor may be; halls wander
		// and can be far longer. Measured over sixty floors of one dungeon: halls
		// ran 49 to 111 cells, caverns 57 to 89, arenas 30 to 60 -- ratios of
		// 2.27, 1.56 and 2.00.
		//
		// A ratio says the thing worth saying once, for all three: the longest
		// floor of a dungeon takes meaningfully longer to cross than the shortest.
		// 1.4 sits under all three with margin and well above 1.0, which is what a
		// generator with nothing varying would produce.
		constexpr float LeastWalkRatio = 1.4f;
		const float WalkRatio = (Walk.Least > 0)
			? static_cast<float>(Walk.Most) / static_cast<float>(Walk.Least)
			: 0.0f;

		TestTrue(FString::Printf(
			TEXT("%s: the longest floor of a dungeon is at least %.1f times the "
				 "walk of the shortest; it ran %d to %d cells, a ratio of %.2f"),
			CataclysmFloorLayoutName(Layout), LeastWalkRatio, Walk.Least,
			Walk.Most, WalkRatio),
			WalkRatio >= LeastWalkRatio);

		TestTrue(FString::Printf(
			TEXT("%s: how open a floor is varies by at least 10 points; it ran "
				 "%d%% to %d%%"),
			CataclysmFloorLayoutName(Layout), Open.Least, Open.Most),
			Open.Most - Open.Least >= 10);
	}

	return true;
}

// ---------------------------------------------------------------------------
// Gated shortcuts. Issues #1820 and #41. Ruled 2026-10-04: a corridor two cells across and at most twelve long, carved
// between two walkable cells whose walk apart it shortens by ten or more, with a gate of two new cells.
// ---------------------------------------------------------------------------

namespace CataclysmGatedShortcutTest
{
	/** The Halls plan of one of the seeds the measurements of 2026-10-02 used. */
	FCataclysmFloorPlan HallsPlan(int32 Seed, int32 FloorNumber)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = 1000 + Seed * 37;
		Request.FloorNumber = FloorNumber;
		Request.Layout = ECataclysmFloorLayout::Halls;
		return FCataclysmFloorGenerator::Generate(Request);
	}

	int32 WalkBetween(const FCataclysmFloorPlan& Plan, FIntPoint From, FIntPoint To)
	{
		return CataclysmFloorDistancesFrom(Plan, From)[Plan.IndexOf(To)];
	}

	int32 CellsCutOff(const FCataclysmFloorPlan& Plan)
	{
		const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
		int32 CutOff = 0;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			CutOff += (Plan.Cells[Index] == ECataclysmFloorCell::Floor && Distance[Index] == INDEX_NONE) ? 1 : 0;
		}
		return CutOff;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGatedShortcutsAnyPairTest,
	"Cataclysm.FloorGenerator.AGatedShortcutSavesTenCellsAndItsGateClosesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGatedShortcutsAnyPairTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGatedShortcutTest;

	// EVERY HALLS PLAN MEASURED HAD AT LEAST TWO SHORTCUTS SHARING NO CELL. Ten of them here.
	for (int32 Seed = 1; Seed <= 10; ++Seed)
	{
		const FCataclysmFloorPlan Plan = HallsPlan(Seed, 1);
		FRandomStream Stream(Seed);
		const TArray<FCataclysmFloorShortcut> Found =
			FCataclysmFloorGenerator::FindShortcuts(Plan, Stream, 4, TSet<FIntPoint>());
		if (!TestTrue(FString::Printf(TEXT("seed %d: at least two shortcuts (%d)"), Seed, Found.Num()), Found.Num() >= 2))
		{
			continue;
		}
		TSet<FIntPoint> Seen;
		for (const FCataclysmFloorShortcut& One : Found)
		{
			const int32 Before = WalkBetween(Plan, One.A, One.B);
			FCataclysmFloorPlan Carved = Plan;
			FCataclysmFloorGenerator::CarveShortcut(Carved, One);
			const int32 After = WalkBetween(Carved, One.A, One.B);
			TestEqual(FString::Printf(TEXT("seed %d: carving it saves what it said"), Seed), Before - After, One.Saving);
			TestTrue(FString::Printf(TEXT("seed %d: and that is ten cells or more (%d)"), Seed, One.Saving),
					 One.Saving >= FCataclysmFloorGenerator::ShortcutLeastSaving);
			TestTrue(TEXT("its ends are at most twelve cells apart"),
					 FMath::Abs(One.A.X - One.B.X) + FMath::Abs(One.A.Y - One.B.Y)
						 <= FCataclysmFloorGenerator::ShortcutMostLength);

			// EVERY NEW CELL WAS ROCK AND IS FLOOR ONCE CARVED, AND NO TWO SHORTCUTS SHARE ONE.
			for (const FIntPoint& Cell : One.NewCells)
			{
				TestFalse(TEXT("a new cell was rock"), Plan.IsFloor(Cell));
				TestTrue(TEXT("and is floor once carved"), Carved.IsFloor(Cell));
				TestFalse(TEXT("and belongs to no other shortcut"), Seen.Contains(Cell));
				Seen.Add(Cell);
			}

			// THE GATE: two new cells side by side, whose closing gives the first walk back and strands nothing.
			if (!TestEqual(TEXT("a gate is two cells"), One.Gate.Num(), 2))
			{
				continue;
			}
			TestTrue(TEXT("both of them new"), One.NewCells.Contains(One.Gate[0]) && One.NewCells.Contains(One.Gate[1]));
			TestEqual(TEXT("side by side"),
					  FMath::Abs(One.Gate[0].X - One.Gate[1].X) + FMath::Abs(One.Gate[0].Y - One.Gate[1].Y), 1);
			FCataclysmFloorPlan Closed = Carved;
			Closed.Cells[Closed.IndexOf(One.Gate[0])] = ECataclysmFloorCell::Solid;
			Closed.Cells[Closed.IndexOf(One.Gate[1])] = ECataclysmFloorCell::Solid;
			TestEqual(TEXT("closing the gate gives the first walk back"), WalkBetween(Closed, One.A, One.B), Before);
			TestEqual(TEXT("and strands no walkable cell"), CellsCutOff(Closed), 0);
		}

		// THE SAME STREAM GIVES THE SAME SHORTCUTS.
		FRandomStream Again(Seed);
		const TArray<FCataclysmFloorShortcut> Second =
			FCataclysmFloorGenerator::FindShortcuts(Plan, Again, 4, TSet<FIntPoint>());
		if (TestEqual(TEXT("as many the second time"), Second.Num(), Found.Num()))
		{
			for (int32 Index = 0; Index < Found.Num(); ++Index)
			{
				TestTrue(TEXT("and the same ones"), Second[Index].A == Found[Index].A && Second[Index].B == Found[Index].B
						 && Second[Index].Gate == Found[Index].Gate);
			}
		}
	}

	// AN ARENA HAS NONE, which is why the gate rows do nothing there.
	FCataclysmFloorRequest Arena;
	Arena.DungeonSeed = 1037;
	Arena.FloorNumber = 1;
	Arena.Layout = ECataclysmFloorLayout::Arena;
	FRandomStream Stream(1);
	TestEqual(TEXT("an arena has no shortcut"),
			  FCataclysmFloorGenerator::FindShortcuts(FCataclysmFloorGenerator::Generate(Arena), Stream, 4,
													 TSet<FIntPoint>()).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGatedShortcutBetweenTest,
	"Cataclysm.FloorGenerator.AShortcutBetweenTwoCellsShortensThatWalkOrIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGatedShortcutBetweenTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGatedShortcutTest;

	// MEASURED 2026-10-02: this plan's entrance-to-exit walk can be shortened by 66 cells, and that one by none.
	const FCataclysmFloorPlan Winding = HallsPlan(5, 10);
	FCataclysmFloorShortcut Found;
	if (TestTrue(TEXT("the winding plan has a shortcut to the exit"),
				 FCataclysmFloorGenerator::FindShortcutBetween(Winding, Winding.Entrance, Winding.Exit, TSet<FIntPoint>(),
															   Found)))
	{
		const int32 Before = WalkBetween(Winding, Winding.Entrance, Winding.Exit);
		FCataclysmFloorPlan Carved = Winding;
		FCataclysmFloorGenerator::CarveShortcut(Carved, Found);
		TestEqual(TEXT("carving it saves what it said"), Before - WalkBetween(Carved, Carved.Entrance, Carved.Exit),
				  Found.Saving);
		TestTrue(FString::Printf(TEXT("ten cells or more (%d)"), Found.Saving),
				 Found.Saving >= FCataclysmFloorGenerator::ShortcutLeastSaving);

		// A CELL IT WOULD USE, GIVEN AS ONE TO AVOID, RULES THAT CORRIDOR OUT.
		FCataclysmFloorShortcut Other;
		const bool bAnother = FCataclysmFloorGenerator::FindShortcutBetween(
			Winding, Winding.Entrance, Winding.Exit, TSet<FIntPoint>(Found.NewCells), Other);
		if (bAnother)
		{
			for (const FIntPoint& Cell : Other.NewCells)
			{
				TestFalse(TEXT("another shortcut uses none of the avoided cells"), Found.NewCells.Contains(Cell));
			}
		}
	}

	const FCataclysmFloorPlan Straight = HallsPlan(1, 1);
	FCataclysmFloorShortcut None;
	TestFalse(TEXT("a plan whose walk is already as short as it can be has none"),
			  FCataclysmFloorGenerator::FindShortcutBetween(Straight, Straight.Entrance, Straight.Exit,
															TSet<FIntPoint>(), None));
	TestFalse(TEXT("and rock is no end for one"),
			  FCataclysmFloorGenerator::FindShortcutBetween(Straight, FIntPoint(-1, -1), Straight.Exit, TSet<FIntPoint>(),
															None));
	return true;
}

// ---------------------------------------------------------------------------
// Sections. Issues #1820 and #41. Ruled 2026-10-08: a Halls floor is divided into three sections, or failing that two,
// by closing lines of two to six cells, at most three lines and twelve cells a boundary, every area a tenth of the
// walkable cells or more. `FCataclysmFloorGenerator::FindSections` states the rules; `CheckEveryRule` below works each
// one out again from `CataclysmFloorDistancesFrom` on a copy of the plan with the boundary cells closed.
// ---------------------------------------------------------------------------

namespace CataclysmFloorSectionsTest
{
	/** One of the plans the measurements of 2026-10-02 and 2026-10-08 used, in the layout asked for. */
	FCataclysmFloorPlan PlanOf(int32 Seed, int32 FloorNumber, ECataclysmFloorLayout Layout)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = 1000 + Seed * 37;
		Request.FloorNumber = FloorNumber;
		Request.Layout = Layout;
		return FCataclysmFloorGenerator::Generate(Request);
	}

	/** A plan of this size, all rock, for a test to carve by hand. Its layout is Halls, which is the default. */
	FCataclysmFloorPlan Rock(int32 Width, int32 Height)
	{
		FCataclysmFloorPlan Plan;
		Plan.Reset(Width, Height);
		return Plan;
	}

	/** Carves every cell from (FirstX, FirstY) to (LastX, LastY), both included. */
	void CarveBlock(FCataclysmFloorPlan& Plan, int32 FirstX, int32 FirstY, int32 LastX, int32 LastY)
	{
		for (int32 Y = FirstY; Y <= LastY; ++Y)
		{
			for (int32 X = FirstX; X <= LastX; ++X)
			{
				Plan.Carve(FIntPoint(X, Y));
			}
		}
	}

	/** A copy of the plan with these cells made rock. */
	FCataclysmFloorPlan WithClosed(const FCataclysmFloorPlan& Plan, const TArray<FIntPoint>& Cells)
	{
		FCataclysmFloorPlan Closed = Plan;
		for (const FIntPoint& Cell : Cells)
		{
			Closed.Fill(Cell);
		}
		return Closed;
	}

	/** Whether every one of these cells lies from (FirstX, FirstY) to (LastX, LastY), both included. */
	bool AllWithin(const TArray<FIntPoint>& Cells, int32 FirstX, int32 FirstY, int32 LastX, int32 LastY)
	{
		for (const FIntPoint& Cell : Cells)
		{
			if (Cell.X < FirstX || Cell.X > LastX || Cell.Y < FirstY || Cell.Y > LastY)
			{
				return false;
			}
		}
		return true;
	}

	/** Numbers written as "29/25/29", for a log line and a failure message. */
	FString Joined(const TArray<int32>& Numbers)
	{
		FString Out;
		for (int32 Index = 0; Index < Numbers.Num(); ++Index)
		{
			Out += (Index > 0 ? TEXT("/") : TEXT("")) + FString::FromInt(Numbers[Index]);
		}
		return Out.IsEmpty() ? FString(TEXT("none")) : Out;
	}

	/**
	 * The connected areas of a plan, worked out with `CataclysmFloorDistancesFrom` and nothing of the search's own:
	 * which area every walkable cell is in, and how many cells each area holds.
	 */
	TArray<int32> AreasOf(const FCataclysmFloorPlan& Plan, TArray<int32>& OutArea)
	{
		OutArea.Init(INDEX_NONE, Plan.Cells.Num());
		TArray<int32> Sizes;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			if (Plan.Cells[Index] != ECataclysmFloorCell::Floor || OutArea[Index] != INDEX_NONE)
			{
				continue;
			}
			const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, Plan.CellAt(Index));
			int32 Size = 0;
			for (int32 Other = 0; Other < Distance.Num(); ++Other)
			{
				if (Distance[Other] != INDEX_NONE)
				{
					OutArea[Other] = Sizes.Num();
					++Size;
				}
			}
			Sizes.Add(Size);
		}
		return Sizes;
	}

	/**
	 * Asserts every rule of an answer that has sections, and returns how many cells each section holds.
	 *
	 * `Asked` is the plan `FindSections` was given. `CheckOn` is the plan the rules are worked out on: the same plan,
	 * or a copy with a shortcut's gate closed. A tenth is counted on `Asked`, as the rule says.
	 */
	TArray<int32> CheckEveryRule(FAutomationTestBase& Test, const FString& Label, const FCataclysmFloorPlan& Asked,
								 const FCataclysmFloorPlan& CheckOn, const FCataclysmFloorSections& Sections)
	{
		TArray<int32> SectionSizes;
		const int32 Count = Sections.SectionCount();
		if (!Test.TestTrue(Label + TEXT(": two sections or three"), Count == 2 || Count == 3))
		{
			return SectionSizes;
		}
		if (!Test.TestEqual(Label + TEXT(": a section number for every cell of the plan"), Sections.Section.Num(),
							Asked.Cells.Num()))
		{
			return SectionSizes;
		}
		const int32 LeastArea = (Asked.FloorCount() + FCataclysmFloorGenerator::SectionLeastAreaOneIn - 1)
			/ FCataclysmFloorGenerator::SectionLeastAreaOneIn;

		// THE BOUNDARIES THEMSELVES.
		FCataclysmFloorPlan AllClosed = CheckOn;
		int32 MostCells = 0;
		int32 OnAnEnd = 0;
		int32 NotWalkable = 0;
		int32 Numbered = 0;
		for (const TArray<FIntPoint>& Boundary : Sections.Boundaries)
		{
			MostCells = FMath::Max(MostCells, Boundary.Num());
			for (const FIntPoint& Cell : Boundary)
			{
				OnAnEnd += (Cell == Asked.Entrance || Cell == Asked.Exit) ? 1 : 0;
				NotWalkable += Asked.IsFloor(Cell) ? 0 : 1;
				Numbered += (Sections.SectionOf(Asked, Cell) != INDEX_NONE) ? 1 : 0;
				AllClosed.Fill(Cell);
			}
		}
		Test.TestTrue(FString::Printf(TEXT("%s: no boundary closes more than twelve cells (%d)"), *Label, MostCells),
					  MostCells <= FCataclysmFloorGenerator::SectionBoundaryMostCells);
		Test.TestEqual(Label + TEXT(": no boundary cell is the entrance or the exit"), OnAnEnd, 0);
		Test.TestEqual(Label + TEXT(": every boundary cell was walkable in the plan asked about"), NotWalkable, 0);
		Test.TestEqual(Label + TEXT(": no boundary cell carries a section number"), Numbered, 0);

		// EACH BOUNDARY'S LINES HOLD EXACTLY ITS CELLS, and there are three lines at most.
		int32 LinesAmiss = (Sections.BoundaryLines.Num() != Sections.Boundaries.Num()) ? 1 : 0;
		for (int32 Number = 0; Number < Sections.Boundaries.Num() && Number < Sections.BoundaryLines.Num(); ++Number)
		{
			TArray<FIntPoint> FromLines;
			for (const TArray<FIntPoint>& Line : Sections.BoundaryLines[Number])
			{
				for (const FIntPoint& Cell : Line)
				{
					FromLines.AddUnique(Cell);
					LinesAmiss += Sections.Boundaries[Number].Contains(Cell) ? 0 : 1;
				}
			}
			LinesAmiss += (FromLines.Num() != Sections.Boundaries[Number].Num()) ? 1 : 0;
			LinesAmiss += (Sections.BoundaryLines[Number].Num() < 1
				|| Sections.BoundaryLines[Number].Num() > FCataclysmFloorGenerator::SectionBoundaryMostLines) ? 1 : 0;
		}
		Test.TestEqual(Label + TEXT(": every boundary's lines hold exactly its cells, one to three lines each"),
					   LinesAmiss, 0);

		// THE AREAS LEFT WITH EVERY BOUNDARY CLOSED.
		TArray<int32> Area;
		const TArray<int32> Sizes = AreasOf(AllClosed, Area);
		if (!Test.TestEqual(Label + TEXT(": closing every boundary leaves as many areas as there are sections"),
							Sizes.Num(), Count))
		{
			return SectionSizes;
		}
		int32 Smallest = MAX_int32;
		for (const int32 Size : Sizes)
		{
			Smallest = FMath::Min(Smallest, Size);
		}
		Test.TestTrue(FString::Printf(TEXT("%s: every area holds a tenth of the walkable cells or more (%d against %d)"),
									  *Label, Smallest, LeastArea), Smallest >= LeastArea);
		const int32 EntranceArea = Area[AllClosed.IndexOf(Asked.Entrance)];
		const int32 ExitArea = Area[AllClosed.IndexOf(Asked.Exit)];
		if (!Test.TestTrue(Label + TEXT(": the entrance and the exit are in different areas"),
						   EntranceArea != INDEX_NONE && ExitArea != INDEX_NONE && EntranceArea != ExitArea))
		{
			return SectionSizes;
		}

		// EVERY WALKABLE CELL'S NUMBER IS THE AREA IT IS REALLY IN: 0 the entrance's, the last the exit's.
		SectionSizes.Init(0, Count);
		int32 WrongNumber = 0;
		int32 RockNumbered = 0;
		for (int32 Index = 0; Index < AllClosed.Cells.Num(); ++Index)
		{
			if (Asked.Cells[Index] != ECataclysmFloorCell::Floor && Sections.Section[Index] != INDEX_NONE)
			{
				++RockNumbered;
			}
			if (AllClosed.Cells[Index] != ECataclysmFloorCell::Floor)
			{
				continue;
			}
			const int32 Real = (Area[Index] == EntranceArea) ? 0 : (Area[Index] == ExitArea) ? Count - 1 : 1;
			WrongNumber += (Sections.Section[Index] != Real) ? 1 : 0;
			++SectionSizes[Real];
		}
		Test.TestEqual(Label + TEXT(": every walkable cell's section number is the area it is in"), WrongNumber, 0);
		Test.TestEqual(Label + TEXT(": no cell of rock carries a section number"), RockNumbered, 0);

		// EACH BOUNDARY ALONE PARTS THE ENTRANCE FROM THE EXIT, and leaves on the entrance's side exactly the sections
		// before it: boundary 0 lies between sections 0 and 1, boundary 1 between sections 1 and 2.
		for (int32 Which = 0; Which < Sections.Boundaries.Num(); ++Which)
		{
			const FCataclysmFloorPlan OneClosed = WithClosed(CheckOn, Sections.Boundaries[Which]);
			const TArray<int32> FromEntrance = CataclysmFloorDistancesFrom(OneClosed, Asked.Entrance);
			Test.TestTrue(FString::Printf(TEXT("%s: boundary %d alone parts the entrance from the exit"), *Label, Which),
						  FromEntrance[OneClosed.IndexOf(Asked.Exit)] == INDEX_NONE);
			int32 OutOfPlace = 0;
			for (int32 Index = 0; Index < OneClosed.Cells.Num(); ++Index)
			{
				if (OneClosed.Cells[Index] != ECataclysmFloorCell::Floor || Sections.Section[Index] == INDEX_NONE)
				{
					continue;
				}
				const bool bReached = FromEntrance[Index] != INDEX_NONE;
				const bool bBeforeIt = Sections.Section[Index] <= Which;
				OutOfPlace += (bReached != bBeforeIt) ? 1 : 0;
			}
			Test.TestEqual(FString::Printf(TEXT("%s: boundary %d alone leaves sections 0 to %d on the entrance's side "
												"and no other"), *Label, Which, Which), OutOfPlace, 0);
		}
		return SectionSizes;
	}

	/**
	 * Three rooms five by five in a row, joined by two corridors three cells long and two wide. 87 walkable cells.
	 * Rooms at X 1 to 5, 9 to 13 and 17 to 21, Y 1 to 5; corridors at X 6 to 8 and 14 to 16, Y 3 to 4.
	 */
	FCataclysmFloorPlan ThreeRooms()
	{
		FCataclysmFloorPlan Plan = Rock(23, 7);
		CarveBlock(Plan, 1, 1, 5, 5);
		CarveBlock(Plan, 6, 3, 8, 4);
		CarveBlock(Plan, 9, 1, 13, 5);
		CarveBlock(Plan, 14, 3, 16, 4);
		CarveBlock(Plan, 17, 1, 21, 5);
		Plan.Entrance = FIntPoint(1, 3);
		Plan.Exit = FIntPoint(21, 3);
		return Plan;
	}

	/**
	 * Two rooms seven by seven with a room three by three between them, each joined to it by a corridor one cell long
	 * and two wide. 111 walkable cells, so a tenth is 12, and the middle room holds 9.
	 */
	FCataclysmFloorPlan TinyMiddleRoom()
	{
		FCataclysmFloorPlan Plan = Rock(21, 9);
		CarveBlock(Plan, 1, 1, 7, 7);
		CarveBlock(Plan, 8, 4, 8, 5);
		CarveBlock(Plan, 9, 3, 11, 5);
		CarveBlock(Plan, 12, 4, 12, 5);
		CarveBlock(Plan, 13, 1, 19, 7);
		Plan.Entrance = FIntPoint(1, 4);
		Plan.Exit = FIntPoint(19, 4);
		return Plan;
	}

	/**
	 * A room eleven by eleven at X 1-11, Y 1-11, with the entrance in its corner at (1, 1); a corridor three cells
	 * long and two wide leaving its far corner, at X 12-14, Y 10-11; and a last room `LastSide` cells square that
	 * holds the exit, from X 15, its bottom row at Y 11. With a last room of 3 the plan has 136 walkable cells, a
	 * tenth is 14, and the room and the two corridor columns nearest it hold 13. With 4 it has 143, a tenth is 15,
	 * and they hold 20.
	 *
	 * THE CORRIDOR LEAVES THE FAR CORNER ON PURPOSE. The search parts the nearest tenth of the floor from the
	 * farthest tenth. With the corridor in the middle of a wall, the big room's own far corners are in the farthest
	 * tenth, no line parts them from the entrance, and the search finds nothing whatever the last room's size.
	 */
	FCataclysmFloorPlan BigRoomAndLastRoom(int32 LastSide)
	{
		FCataclysmFloorPlan Plan = Rock(20, 13);
		CarveBlock(Plan, 1, 1, 11, 11);
		CarveBlock(Plan, 12, 10, 14, 11);
		CarveBlock(Plan, 15, 12 - LastSide, 15 + LastSide - 1, 11);
		Plan.Entrance = FIntPoint(1, 1);
		Plan.Exit = FIntPoint(15 + LastSide - 1, 10);
		return Plan;
	}

	/**
	 * Two rooms seven by seven joined by TWO corridors, each two cells long and two wide: one at Y 2 to 3 and one at
	 * Y 5 to 6, both at X 8 to 9. 106 walkable cells.
	 */
	FCataclysmFloorPlan TwoCorridors()
	{
		FCataclysmFloorPlan Plan = Rock(18, 9);
		CarveBlock(Plan, 1, 1, 7, 7);
		CarveBlock(Plan, 8, 2, 9, 3);
		CarveBlock(Plan, 8, 5, 9, 6);
		CarveBlock(Plan, 10, 1, 16, 7);
		Plan.Entrance = FIntPoint(1, 4);
		Plan.Exit = FIntPoint(16, 4);
		return Plan;
	}

	/**
	 * Two rooms seven by seven, at X 1 to 7 and 9 to 15, joined by one corridor one cell long and two wide at X 8,
	 * Y 4 to 5. 100 walkable cells. The corridor's two cells are the only line the plan has.
	 */
	FCataclysmFloorPlan TwoRooms(FIntPoint Entrance, FIntPoint Exit)
	{
		FCataclysmFloorPlan Plan = Rock(17, 9);
		CarveBlock(Plan, 1, 1, 7, 7);
		CarveBlock(Plan, 8, 4, 8, 5);
		CarveBlock(Plan, 9, 1, 15, 7);
		Plan.Entrance = Entrance;
		Plan.Exit = Exit;
		return Plan;
	}
}

namespace CataclysmFloorSectionsTest
{
	/**
	 * For a summary log line only, asked for on 2026-10-08 after layer 2's first run: whether any cell of this answer
	 * is held by more than one boundary, and whether any boundary has no cell that it alone holds. Nothing asserts
	 * either. The search closes the cells of both boundaries together and nothing makes them apart.
	 */
	void NoteSharedBoundaryCells(const FCataclysmFloorSections& Sections, int32& WithASharedCell, int32& WithNoOwnCell)
	{
		bool bSharesACell = false;
		bool bOneHasNoOwnCell = false;
		for (int32 Barrier = 0; Barrier < Sections.Boundaries.Num(); ++Barrier)
		{
			int32 OwnCells = 0;
			for (const FIntPoint& Cell : Sections.Boundaries[Barrier])
			{
				bool bAnotherHoldsIt = false;
				for (int32 Other = 0; Other < Sections.Boundaries.Num(); ++Other)
				{
					bAnotherHoldsIt = bAnotherHoldsIt || (Other != Barrier && Sections.Boundaries[Other].Contains(Cell));
				}
				bSharesACell = bSharesACell || bAnotherHoldsIt;
				OwnCells += bAnotherHoldsIt ? 0 : 1;
			}
			bOneHasNoOwnCell = bOneHasNoOwnCell || OwnCells == 0;
		}
		WithASharedCell += bSharesACell ? 1 : 0;
		WithNoOwnCell += bOneHasNoOwnCell ? 1 : 0;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsTwentyPlansTest,
	"Cataclysm.FloorSections.OnTwentyHallsPlansTheSearchFindsSectionsThreeOrTwoOnEveryOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsTwentyPlansTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	// THE TWENTY HALLS PLANS EVERY MEASUREMENT OF 2026-10-08 USED: seeds 1 to 10, floors 1 and 10.
	//
	// THE REQUIREMENT, ruled 2026-10-08, is sections on every one of them, three or two, and every answer obeying
	// every rule. "Three sections on at least 18" was withdrawn as a requirement. The fewest-lines search was
	// measured that day at three sections on 17 of the 20 and two on the other 3, slowest floor 35.219 ms.
	//
	// THE 15 BELOW IS A PIN AND NOT A REQUIREMENT: the measured 17 less two, so that a change which makes the search
	// find three sections on fewer floors is seen. The time, the walks made and whether the search stopped at its
	// limit are logged and not asserted.
	int32 Plans = 0;
	int32 WithThree = 0;
	int32 WithTwoOrThree = 0;
	int32 AtTheLimit = 0;
	int32 SharingACell = 0;
	int32 WithNoOwnCell = 0;
	double Slowest = 0.0;
	for (const int32 FloorNumber : {1, 10})
	{
		for (int32 Seed = 1; Seed <= 10; ++Seed)
		{
			const FCataclysmFloorPlan Plan = PlanOf(Seed, FloorNumber, ECataclysmFloorLayout::Halls);
			if (!TestTrue(FString::Printf(TEXT("set-up, seed %d floor %d: the plan is built"), Seed, FloorNumber),
						  Plan.IsBuilt()))
			{
				continue;
			}
			++Plans;

			const double Began = FPlatformTime::Seconds();
			const FCataclysmFloorSections Sections = FCataclysmFloorGenerator::FindSections(Plan);
			const double Milliseconds = (FPlatformTime::Seconds() - Began) * 1000.0;
			Slowest = FMath::Max(Slowest, Milliseconds);
			AtTheLimit += Sections.bReachedTheWalkLimit ? 1 : 0;
			NoteSharedBoundaryCells(Sections, SharingACell, WithNoOwnCell);

			const int32 Count = Sections.SectionCount();
			WithThree += (Count == 3) ? 1 : 0;
			WithTwoOrThree += (Count == 2 || Count == 3) ? 1 : 0;

			TArray<int32> SectionSizes;
			if (Count > 0)
			{
				SectionSizes = CheckEveryRule(*this, FString::Printf(TEXT("seed %d floor %d"), Seed, FloorNumber), Plan,
											  Plan, Sections);
			}
			TArray<int32> ClosedCells;
			TArray<int32> LinesClosed;
			for (const TArray<FIntPoint>& Boundary : Sections.Boundaries)
			{
				ClosedCells.Add(Boundary.Num());
			}
			for (const TArray<TArray<FIntPoint>>& Lines : Sections.BoundaryLines)
			{
				LinesClosed.Add(Lines.Num());
			}
			UE_LOG(LogTemp, Display,
				TEXT("FLOORSECTIONS seed=%d floor=%d walkable=%d sections=%d cells=%s closed=%s lines=%s ms=%.3f walks=%d limit=%d"),
				1000 + Seed * 37, FloorNumber, Plan.FloorCount(), Count, *Joined(SectionSizes), *Joined(ClosedCells),
				*Joined(LinesClosed), Milliseconds, Sections.Walks, Sections.bReachedTheWalkLimit ? 1 : 0);
		}
	}
	UE_LOG(LogTemp, Display,
		TEXT("FLOORSECTIONS SUMMARY three sections on %d of %d | three or two on %d of %d | slowest floor %.3f ms | floors "
			 "where the search stopped at its limit %d | shared=%d no_own_cell=%d"),
		WithThree, Plans, WithTwoOrThree, Plans, Slowest, AtTheLimit, SharingACell, WithNoOwnCell);

	TestEqual(TEXT("set-up: twenty plans were asked about"), Plans, 20);
	TestEqual(TEXT("the requirement: sections, three or two, on all 20 plans"), WithTwoOrThree, 20);
	TestTrue(FString::Printf(TEXT("the pin, not a requirement: three sections on at least 15 of the 20, which is the "
								  "17 measured on 2026-10-08 less two (%d)"), WithThree), WithThree >= 15);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsSamePlanTest,
	"Cataclysm.FloorSections.TheSamePlanAskedTwiceGivesTheSameBoundariesAndTheSameSectionNumbers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsSamePlanTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	int32 WithSections = 0;
	int32 Differed = 0;
	TArray<TArray<TArray<FIntPoint>>> Answers;
	for (const int32 FloorNumber : {1, 10})
	{
		for (int32 Seed = 1; Seed <= 10; ++Seed)
		{
			const FCataclysmFloorPlan Plan = PlanOf(Seed, FloorNumber, ECataclysmFloorLayout::Halls);
			const FCataclysmFloorSections First = FCataclysmFloorGenerator::FindSections(Plan);
			const FCataclysmFloorSections Second = FCataclysmFloorGenerator::FindSections(Plan);
			WithSections += (First.SectionCount() > 0) ? 1 : 0;
			Differed += (First.Boundaries != Second.Boundaries || First.Section != Second.Section) ? 1 : 0;
			Answers.Add(First.Boundaries);
		}
	}
	TestTrue(FString::Printf(TEXT("set-up: some of the twenty plans have sections to compare (%d)"), WithSections),
			 WithSections > 0);
	TestEqual(TEXT("no plan gave a different answer the second time"), Differed, 0);

	// THE CONTROL. A search that gave every plan one answer would pass the line above.
	int32 UnlikeTheFirst = 0;
	for (const TArray<TArray<FIntPoint>>& Answer : Answers)
	{
		UnlikeTheFirst += (Answer != Answers[0]) ? 1 : 0;
	}
	TestTrue(FString::Printf(TEXT("and different plans give different boundaries (%d unlike the first)"), UnlikeTheFirst),
			 UnlikeTheFirst > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsHallsOnlyTest,
	"Cataclysm.FloorSections.APlanThatIsNotHallsHasNoSections",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsHallsOnlyTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	int32 Asked = 0;
	int32 WithSections = 0;
	FCataclysmFloorPlan HallsWithSections;
	bool bHaveOne = false;
	for (const int32 FloorNumber : {1, 10})
	{
		for (int32 Seed = 1; Seed <= 10; ++Seed)
		{
			for (const ECataclysmFloorLayout Layout : {ECataclysmFloorLayout::Caverns, ECataclysmFloorLayout::Arena})
			{
				const FCataclysmFloorPlan Plan = PlanOf(Seed, FloorNumber, Layout);
				if (!Plan.IsBuilt())
				{
					continue;
				}
				++Asked;
				const FCataclysmFloorSections Sections = FCataclysmFloorGenerator::FindSections(Plan);
				WithSections += (Sections.SectionCount() != 0 || !Sections.Boundaries.IsEmpty()
					|| !Sections.Section.IsEmpty()) ? 1 : 0;
			}
			if (!bHaveOne)
			{
				HallsWithSections = PlanOf(Seed, FloorNumber, ECataclysmFloorLayout::Halls);
				bHaveOne = FCataclysmFloorGenerator::FindSections(HallsWithSections).SectionCount() > 0;
			}
		}
	}
	TestEqual(TEXT("set-up: twenty Caverns plans and twenty Arena plans were built and asked about"), Asked, 40);
	TestEqual(TEXT("none of them has a section, a boundary or a section number"), WithSections, 0);

	// THE CONTROL: THE SAME CELLS, CALLED HALLS AND THEN CALLED CAVERNS. Only the layout differs between the two calls.
	if (TestTrue(TEXT("set-up: a Halls plan with sections was found"), bHaveOne))
	{
		TestTrue(TEXT("the Halls plan has sections"),
				 FCataclysmFloorGenerator::FindSections(HallsWithSections).SectionCount() >= 2);
		FCataclysmFloorPlan Relabelled = HallsWithSections;
		Relabelled.Layout = ECataclysmFloorLayout::Caverns;
		TestEqual(TEXT("the same cells called Caverns have none"),
				  FCataclysmFloorGenerator::FindSections(Relabelled).SectionCount(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsThreeRoomsTest,
	"Cataclysm.FloorSections.ThreeRoomsInARowGiveThreeSectionsWithTheBoundariesInTheCorridors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsThreeRoomsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	// ROOMS AT X 1-5, 9-13 AND 17-21; CORRIDORS AT X 6-8 AND 14-16, Y 3-4. The entrance is at (1, 3) in the first
	// room and the exit at (21, 3) in the last.
	const FCataclysmFloorPlan Plan = ThreeRooms();
	TestEqual(TEXT("set-up: the plan has 87 walkable cells"), Plan.FloorCount(), 87);
	const FCataclysmFloorSections Sections = FCataclysmFloorGenerator::FindSections(Plan);
	if (!TestEqual(TEXT("three sections"), Sections.SectionCount(), 3))
	{
		return true;
	}
	const TArray<int32> SectionSizes = CheckEveryRule(*this, TEXT("three rooms"), Plan, Plan, Sections);
	TestEqual(TEXT("boundary 0 closes two cells"), Sections.Boundaries[0].Num(), 2);
	TestTrue(TEXT("both in the first corridor"), AllWithin(Sections.Boundaries[0], 6, 3, 8, 4));

	// AT THE CORRIDOR'S FIRST COLUMN, X 6, BY THE LAST TIE-BREAK. The lines at X 6 and at X 8 are both found; with the
	// line at X 14 each leaves a smallest section of 25 cells and closes four cells, and X 6 is the lower cell.
	// Asserted when the search was the ten lines nearest a share, where it passed in the run of 2026-10-08; kept for
	// the fewest-lines search, for which it is worked out with the writing session's Python model and not from a run.
	TestTrue(TEXT("and at its first column, X 6"), AllWithin(Sections.Boundaries[0], 6, 3, 6, 4));
	TestEqual(TEXT("boundary 1 closes two cells"), Sections.Boundaries[1].Num(), 2);
	TestTrue(TEXT("both in the second corridor"), AllWithin(Sections.Boundaries[1], 14, 3, 16, 4));
	if (TestEqual(TEXT("a size for each section"), SectionSizes.Num(), 3))
	{
		// EACH SECTION HOLDS A WHOLE ROOM OF 25 CELLS, and whatever of a corridor is on its side of a boundary.
		TestTrue(FString::Printf(TEXT("every section holds a room's 25 cells or more (%s)"), *Joined(SectionSizes)),
				 SectionSizes[0] >= 25 && SectionSizes[1] >= 25 && SectionSizes[2] >= 25);
		TestEqual(TEXT("and the three hold every walkable cell but the four closed"),
				  SectionSizes[0] + SectionSizes[1] + SectionSizes[2], 87 - 4);
	}
	TestEqual(TEXT("the first room's far corner is in section 0"), Sections.SectionOf(Plan, FIntPoint(5, 5)), 0);
	TestEqual(TEXT("the middle room's middle is in section 1"), Sections.SectionOf(Plan, FIntPoint(11, 3)), 1);
	TestEqual(TEXT("the last room's near corner is in section 2"), Sections.SectionOf(Plan, FIntPoint(17, 1)), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsTenthTest,
	"Cataclysm.FloorSections.ARoomUnderATenthOfTheCellsIsNeverASectionOfItsOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsTenthTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	// A ROOM OF 9 CELLS BETWEEN TWO OF 49. A tenth of 111 cells, rounded up, is 12. The corridors either side of the
	// small room are where three sections would be divided, and the middle one would hold 9.
	const FCataclysmFloorPlan Middle = TinyMiddleRoom();
	TestEqual(TEXT("set-up: the plan has 111 walkable cells, so a tenth is 12 and the middle room's 9 is under it"),
			  Middle.FloorCount(), 111);
	const FCataclysmFloorSections MiddleSections = FCataclysmFloorGenerator::FindSections(Middle);
	TestTrue(FString::Printf(TEXT("a tiny middle room: two sections or none, never three (%d)"),
							 MiddleSections.SectionCount()),
			 MiddleSections.SectionCount() == 2 || MiddleSections.SectionCount() == 0);
	if (MiddleSections.SectionCount() > 0)
	{
		CheckEveryRule(*this, TEXT("a tiny middle room"), Middle, Middle, MiddleSections);
	}

	// A LAST ROOM OF 9 CELLS HOLDING THE EXIT, off a room of 121 by a corridor of 6. The one line that may be closed
	// is the corridor's first column, and closing it leaves 13 cells on the exit's side against a tenth of 14, so
	// there are no sections.
	const FCataclysmFloorPlan Last = BigRoomAndLastRoom(3);
	TestEqual(TEXT("set-up: this plan has 136 walkable cells, so a tenth is 14"), Last.FloorCount(), 136);
	TestEqual(TEXT("a tiny last room: no sections"), FCataclysmFloorGenerator::FindSections(Last).SectionCount(), 0);

	// THE CONTROL: THE SAME PLAN WITH A LAST ROOM OF 16 CELLS is divided in the corridor: 20 cells on the exit's
	// side against a tenth of 15.
	const FCataclysmFloorPlan Larger = BigRoomAndLastRoom(4);
	TestEqual(TEXT("set-up: this plan has 143 walkable cells, so a tenth is 15"), Larger.FloorCount(), 143);
	const FCataclysmFloorSections LargerSections = FCataclysmFloorGenerator::FindSections(Larger);
	if (TestEqual(TEXT("a last room of 16 cells: two sections"), LargerSections.SectionCount(), 2))
	{
		const TArray<int32> SectionSizes = CheckEveryRule(*this, TEXT("a last room of 16"), Larger, Larger, LargerSections);
		TestTrue(TEXT("the boundary is two cells across the corridor"),
				 LargerSections.Boundaries[0].Num() == 2 && AllWithin(LargerSections.Boundaries[0], 12, 10, 14, 11));
		if (TestEqual(TEXT("a size for each section"), SectionSizes.Num(), 2))
		{
			TestTrue(FString::Printf(TEXT("the exit's section holds the last room's 16 cells (%d)"), SectionSizes[1]),
					 SectionSizes[1] >= 16);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsTwoCorridorsTest,
	"Cataclysm.FloorSections.TwoRoomsJoinedByTwoCorridorsGiveOneBoundaryOfTwoLines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsTwoCorridorsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	// ROOMS AT X 1-7 AND 10-16. CORRIDORS AT X 8-9: ONE AT Y 2-3, ONE AT Y 5-6. No single line parts the rooms.
	const FCataclysmFloorPlan Plan = TwoCorridors();
	const FCataclysmFloorSections Sections = FCataclysmFloorGenerator::FindSections(Plan);
	if (!TestEqual(TEXT("two sections"), Sections.SectionCount(), 2))
	{
		return true;
	}
	CheckEveryRule(*this, TEXT("two corridors"), Plan, Plan, Sections);

	TArray<FIntPoint> InTheUpper;
	TArray<FIntPoint> InTheLower;
	for (const FIntPoint& Cell : Sections.Boundaries[0])
	{
		(Cell.Y <= 3 ? InTheUpper : InTheLower).Add(Cell);
	}
	TestEqual(TEXT("the boundary closes four cells"), Sections.Boundaries[0].Num(), 4);
	TestTrue(TEXT("two of them across the upper corridor"),
			 InTheUpper.Num() == 2 && AllWithin(InTheUpper, 8, 2, 9, 3) && InTheUpper[0].X == InTheUpper[1].X);
	TestTrue(TEXT("and two across the lower corridor"),
			 InTheLower.Num() == 2 && AllWithin(InTheLower, 8, 5, 9, 6) && InTheLower[0].X == InTheLower[1].X);

	// THE CONTROL: ONE OF THE TWO LINES ALONE PARTS NOTHING, so the boundary needed both.
	if (InTheUpper.Num() == 2 && InTheLower.Num() == 2)
	{
		TestTrue(TEXT("with only the upper line closed the exit is still reached"),
				 CataclysmFloorDistancesFrom(WithClosed(Plan, InTheUpper), Plan.Entrance)[Plan.IndexOf(Plan.Exit)]
					 != INDEX_NONE);
		TestTrue(TEXT("with only the lower line closed the exit is still reached"),
				 CataclysmFloorDistancesFrom(WithClosed(Plan, InTheLower), Plan.Entrance)[Plan.IndexOf(Plan.Exit)]
					 != INDEX_NONE);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsOneRoomTest,
	"Cataclysm.FloorSections.ASingleRoomHasNoSections",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsOneRoomTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	// A ROOM SIX CELLS BY FOUR, AT X 1-6 AND Y 1-4. Its top row and its bottom row are lines, six cells with rock at
	// each end, and closing either or both leaves one area. The entrance is at (1, 2) and the exit at (6, 3).
	FCataclysmFloorPlan Room = Rock(8, 6);
	CarveBlock(Room, 1, 1, 6, 4);
	Room.Entrance = FIntPoint(1, 2);
	Room.Exit = FIntPoint(6, 3);
	const FCataclysmFloorSections Sections = FCataclysmFloorGenerator::FindSections(Room);
	TestEqual(TEXT("one room: no sections"), Sections.SectionCount(), 0);
	TestTrue(TEXT("no boundary and no section number"), Sections.Boundaries.IsEmpty() && Sections.Section.IsEmpty());

	// THE CONTROL: TWO ROOMS AND A CORRIDOR ARE DIVIDED, so "none" above is the room and not a search that finds nothing.
	TestEqual(TEXT("two rooms joined by a corridor: two sections"),
			  FCataclysmFloorGenerator::FindSections(TwoRooms(FIntPoint(1, 4), FIntPoint(15, 4))).SectionCount(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsExitOnTheLineTest,
	"Cataclysm.FloorSections.ALineThatHoldsTheExitIsNeverClosed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsExitOnTheLineTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	// TWO ROOMS, AND THE ONLY LINE BETWEEN THEM IS THE CORRIDOR'S TWO CELLS AT X 8. With the exit on one of them, at
	// (8, 4), that line may not be closed and nothing else divides the plan.
	const FCataclysmFloorPlan OnTheLine = TwoRooms(FIntPoint(1, 4), FIntPoint(8, 4));
	const FCataclysmFloorSections None = FCataclysmFloorGenerator::FindSections(OnTheLine);
	TestEqual(TEXT("the exit on the only line: no sections"), None.SectionCount(), 0);

	// THE CONTROL: THE SAME CELLS WITH THE EXIT IN THE FAR ROOM, at (15, 4), are divided at that very line.
	const FCataclysmFloorPlan InTheRoom = TwoRooms(FIntPoint(1, 4), FIntPoint(15, 4));
	const FCataclysmFloorSections Two = FCataclysmFloorGenerator::FindSections(InTheRoom);
	if (TestEqual(TEXT("the exit in the far room: two sections"), Two.SectionCount(), 2))
	{
		CheckEveryRule(*this, TEXT("the exit in the far room"), InTheRoom, InTheRoom, Two);
		TestTrue(TEXT("the boundary is the corridor's two cells"),
				 Two.Boundaries[0].Num() == 2 && AllWithin(Two.Boundaries[0], 8, 4, 8, 5));
	}

	// AND THE SAME FOR THE ENTRANCE, on the corridor's other cell at (8, 5).
	TestEqual(TEXT("the entrance on the only line: no sections"),
			  FCataclysmFloorGenerator::FindSections(TwoRooms(FIntPoint(8, 5), FIntPoint(15, 4))).SectionCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsBothEndsOneSideTest,
	"Cataclysm.FloorSections.ALineThatDoesNotPartTheEntranceFromTheExitIsNoBoundary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsBothEndsOneSideTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	// TWO ROOMS OF 49 CELLS AND ONE LINE BETWEEN THEM, WITH THE ENTRANCE AT (1, 1) AND THE EXIT AT (7, 7), BOTH IN THE
	// FIRST ROOM. Closing the line leaves two areas, each far over a tenth, and does not part the two ends. THE SEARCH
	// NEVER REACHES THAT LINE: the exit is always in the far part, the walk from the entrance to it crosses no line,
	// and so no separation is found. The acceptance of a boundary asks the same thing a second time.
	const FCataclysmFloorPlan SameRoom = TwoRooms(FIntPoint(1, 1), FIntPoint(7, 7));
	TestTrue(TEXT("set-up: closing the corridor leaves the exit reached from the entrance"),
			 CataclysmFloorDistancesFrom(WithClosed(SameRoom, {FIntPoint(8, 4), FIntPoint(8, 5)}), SameRoom.Entrance)
				 [SameRoom.IndexOf(SameRoom.Exit)] != INDEX_NONE);
	TestEqual(TEXT("both ends in one room: no sections"),
			  FCataclysmFloorGenerator::FindSections(SameRoom).SectionCount(), 0);

	// THE CONTROL: THE SAME CELLS WITH THE EXIT IN THE OTHER ROOM, at (15, 7), are divided.
	TestEqual(TEXT("an end in each room: two sections"),
			  FCataclysmFloorGenerator::FindSections(TwoRooms(FIntPoint(1, 1), FIntPoint(15, 7))).SectionCount(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsShortcutTest,
	"Cataclysm.FloorSections.APlanWithACarvedShortcutIsDividedByTheRulesWithItsGateOpenAndWithItClosed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsShortcutTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	// THE FIRST OF THE TEN HALLS PLANS OF FLOOR 1 THAT HAS A SHORTCUT, found as the shortcut tests above find theirs.
	FCataclysmFloorPlan Plan;
	FCataclysmFloorShortcut Shortcut;
	int32 FoundOnSeed = 0;
	for (int32 Seed = 1; Seed <= 10 && FoundOnSeed == 0; ++Seed)
	{
		Plan = PlanOf(Seed, 1, ECataclysmFloorLayout::Halls);
		FRandomStream Stream(Seed);
		const TArray<FCataclysmFloorShortcut> Found =
			FCataclysmFloorGenerator::FindShortcuts(Plan, Stream, 1, TSet<FIntPoint>());
		if (!Found.IsEmpty())
		{
			Shortcut = Found[0];
			FoundOnSeed = Seed;
		}
	}
	if (!TestTrue(TEXT("set-up: one of the ten plans has a shortcut"), FoundOnSeed != 0 && Shortcut.IsValid()))
	{
		return true;
	}

	const int32 WalkableBefore = Plan.FloorCount();
	FCataclysmFloorGenerator::CarveShortcut(Plan, Shortcut);
	TestTrue(TEXT("set-up: carving it made new cells walkable"), Plan.FloorCount() > WalkableBefore);
	TestTrue(TEXT("set-up: its two gate cells are walkable in the plan asked about"),
			 Plan.IsFloor(Shortcut.Gate[0]) && Plan.IsFloor(Shortcut.Gate[1]));

	const FCataclysmFloorSections Sections = FCataclysmFloorGenerator::FindSections(Plan, Shortcut.Gate);
	if (!TestTrue(FString::Printf(TEXT("seed %d with its shortcut carved has sections (%d)"), FoundOnSeed,
								  Sections.SectionCount()), Sections.SectionCount() >= 2))
	{
		return true;
	}

	// THE SEARCH WAS TOLD THE GATE'S TWO CELLS MAY CLOSE, so what it answers must obey every rule on the plan as
	// given and on a copy with those two cells rock.
	CheckEveryRule(*this, TEXT("the gate open"), Plan, Plan, Sections);
	const FCataclysmFloorPlan GateClosed = WithClosed(Plan, Shortcut.Gate);
	TestEqual(TEXT("set-up: the copy with the gate closed has two walkable cells fewer"), GateClosed.FloorCount(),
			  Plan.FloorCount() - 2);
	CheckEveryRule(*this, TEXT("the gate closed"), Plan, GateClosed, Sections);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsTreatedAsOpenTest,
	"Cataclysm.FloorSections.AnObstacleIsAskedAboutWithAClosedBarriersCellsTreatedAsOpen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsTreatedAsOpenTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	// TWO ROOMS THREE BY THREE, AT X 1-3 AND X 5-7, Y 1-3, JOINED BY ONE CELL AT (4, 2), WITH A DEAD END TWO CELLS LONG
	// BELOW THE FIRST ROOM AT (2, 4) AND (2, 5). The entrance is at (1, 1), the exit at (7, 3), and the player stands
	// at (1, 2). `Open` is that plan. `Barred` is the same with the joining cell rock, which is a barrier standing.
	FCataclysmFloorPlan Open = Rock(9, 7);
	CarveBlock(Open, 1, 1, 3, 3);
	CarveBlock(Open, 4, 2, 4, 2);
	CarveBlock(Open, 5, 1, 7, 3);
	CarveBlock(Open, 2, 4, 2, 5);
	Open.Entrance = FIntPoint(1, 1);
	Open.Exit = FIntPoint(7, 3);
	const TArray<FIntPoint> Barrier = {FIntPoint(4, 2)};
	const FCataclysmFloorPlan Barred = WithClosed(Open, Barrier);
	const FIntPoint From(1, 2);
	const TSet<FIntPoint> Nothing;
	const TArray<FIntPoint> NoCells;

	TestTrue(TEXT("set-up: with the barrier standing the far room is out of reach of the player"),
			 CataclysmFloorDistancesFrom(Barred, From)[Barred.IndexOf(Barred.Exit)] == INDEX_NONE);

	// THE CONTROL FIRST: WITHOUT THE ARGUMENT EVERY OBSTACLE IS REFUSED, because the far room is already cut off.
	TestFalse(TEXT("without the argument a corner of the near room is refused"),
			  CataclysmFloorCanBlock(Barred, {FIntPoint(3, 3)}, From, Nothing));
	TestTrue(TEXT("with the barrier's cell treated as open the same corner is allowed"),
			 CataclysmFloorCanBlock(Barred, {FIntPoint(3, 3)}, From, Nothing, Barrier));
	TestTrue(TEXT("and so is the dead end's last cell, which strands nothing"),
			 CataclysmFloorCanBlock(Barred, {FIntPoint(2, 5)}, From, Nothing, Barrier));

	// WHAT WOULD STRAND A CELL EVEN WITH THE BARRIER OPEN IS STILL REFUSED.
	TestFalse(TEXT("the dead end's first cell is refused: it strands the last"),
			  CataclysmFloorCanBlock(Barred, {FIntPoint(2, 4)}, From, Nothing, Barrier));
	TestFalse(TEXT("the far room's doorway is refused: it strands the far room"),
			  CataclysmFloorCanBlock(Barred, {FIntPoint(5, 2)}, From, Nothing, Barrier));
	TestFalse(TEXT("the barrier's own cell is refused: it is rock in the plan"),
			  CataclysmFloorCanBlock(Barred, Barrier, From, Nothing, Barrier));

	// WITH NOTHING PASSED THE ANSWERS ARE WHAT THEY WERE, on the plan with no barrier.
	TestTrue(TEXT("no barrier, no argument: the corner is allowed"),
			 CataclysmFloorCanBlock(Open, {FIntPoint(3, 3)}, From, Nothing));
	TestTrue(TEXT("no barrier, an empty list: the corner is allowed"),
			 CataclysmFloorCanBlock(Open, {FIntPoint(3, 3)}, From, Nothing, NoCells));
	TestFalse(TEXT("no barrier, no argument: the joining cell is refused"),
			  CataclysmFloorCanBlock(Open, Barrier, From, Nothing));
	TestFalse(TEXT("no barrier, an empty list: the joining cell is refused"),
			  CataclysmFloorCanBlock(Open, Barrier, From, Nothing, NoCells));
	TestFalse(TEXT("no barrier, an empty list: the dead end's first cell is refused"),
			  CataclysmFloorCanBlock(Open, {FIntPoint(2, 4)}, From, Nothing, NoCells));
	TestTrue(TEXT("a cell that is already walkable, treated as open, changes nothing"),
			 CataclysmFloorCanBlock(Open, {FIntPoint(3, 3)}, From, Nothing, Barrier));
	return true;
}

// ---------------------------------------------------------------------------
// Sections, the three rulings of the second round, 2026-10-08: cells that may close during play, three areas in a row
// and never a pocket, and no line closed that parts nothing.
// ---------------------------------------------------------------------------

namespace CataclysmFloorSectionsTest
{
	/**
	 * Five blocks in a row, the middle two joined ONLY by a corridor that stands for a carved shortcut. 94 cells.
	 * Room A at X 1-5; a corridor at X 6-7; room B1 at X 8-10; the shortcut at X 11-13; room B2 at X 14-16; a corridor
	 * at X 17-18; room C at X 19-23. Rooms are Y 1-5 and all three corridors Y 3-4. The entrance is at (1, 3) and the
	 * exit at (23, 3). The shortcut's gate is its middle two cells, (12, 3) and (12, 4): see `ShortcutGate`.
	 */
	FCataclysmFloorPlan JoinedByAShortcut()
	{
		FCataclysmFloorPlan Plan = Rock(25, 7);
		CarveBlock(Plan, 1, 1, 5, 5);
		CarveBlock(Plan, 6, 3, 7, 4);
		CarveBlock(Plan, 8, 1, 10, 5);
		CarveBlock(Plan, 11, 3, 13, 4);
		CarveBlock(Plan, 14, 1, 16, 5);
		CarveBlock(Plan, 17, 3, 18, 4);
		CarveBlock(Plan, 19, 1, 23, 5);
		Plan.Entrance = FIntPoint(1, 3);
		Plan.Exit = FIntPoint(23, 3);
		return Plan;
	}

	/** The two gate cells of `JoinedByAShortcut`. */
	TArray<FIntPoint> ShortcutGate()
	{
		return {FIntPoint(12, 3), FIntPoint(12, 4)};
	}

	/**
	 * Two rooms and a room off to one side. 132 cells. The entrance's room at X 1-7, Y 1-7; the exit's room at X 9-15,
	 * Y 1-7; one corridor between them at (8, 3) and (8, 4). The side room at X 1-7, Y 9-12, below the entrance's
	 * room and joined to it, and to nothing else, by two doors two cells wide: (2, 8) and (3, 8), and (5, 8) and
	 * (6, 8). The entrance is at (1, 1) and the exit at (15, 4).
	 */
	FCataclysmFloorPlan RoomOffToOneSide()
	{
		FCataclysmFloorPlan Plan = Rock(17, 14);
		CarveBlock(Plan, 1, 1, 7, 7);
		CarveBlock(Plan, 8, 3, 8, 4);
		CarveBlock(Plan, 9, 1, 15, 7);
		CarveBlock(Plan, 2, 8, 3, 8);
		CarveBlock(Plan, 5, 8, 6, 8);
		CarveBlock(Plan, 1, 9, 7, 12);
		Plan.Entrance = FIntPoint(1, 1);
		Plan.Exit = FIntPoint(15, 4);
		return Plan;
	}

	/**
	 * Whether closing these cells is a boundary by the rules, worked out with `AreasOf`: exactly two areas, each a
	 * tenth of the plan's walkable cells or more, the entrance in one and the exit in the other.
	 */
	bool IsABoundaryByTheRules(const FCataclysmFloorPlan& Plan, const TArray<FIntPoint>& Cells)
	{
		const int32 LeastArea = (Plan.FloorCount() + FCataclysmFloorGenerator::SectionLeastAreaOneIn - 1)
			/ FCataclysmFloorGenerator::SectionLeastAreaOneIn;
		const FCataclysmFloorPlan Closed = WithClosed(Plan, Cells);
		TArray<int32> Area;
		const TArray<int32> Sizes = AreasOf(Closed, Area);
		if (Sizes.Num() != 2 || Sizes[0] < LeastArea || Sizes[1] < LeastArea)
		{
			return false;
		}
		const int32 EntranceArea = Area[Closed.IndexOf(Plan.Entrance)];
		const int32 ExitArea = Area[Closed.IndexOf(Plan.Exit)];
		return EntranceArea != INDEX_NONE && ExitArea != INDEX_NONE && EntranceArea != ExitArea;
	}

	/**
	 * How many lines of an answer's boundaries could be left open: for each boundary of more than one line, each line
	 * whose removal leaves cells that are still a boundary. `ManyLined` gains the number of such boundaries looked at.
	 */
	int32 LinesThatPartNothing(const FCataclysmFloorPlan& Plan, const FCataclysmFloorSections& Sections, int32& ManyLined)
	{
		int32 Needless = 0;
		for (const TArray<TArray<FIntPoint>>& Lines : Sections.BoundaryLines)
		{
			if (Lines.Num() < 2)
			{
				continue;
			}
			++ManyLined;
			for (int32 LeftOut = 0; LeftOut < Lines.Num(); ++LeftOut)
			{
				TArray<FIntPoint> Rest;
				for (int32 Kept = 0; Kept < Lines.Num(); ++Kept)
				{
					if (Kept != LeftOut)
					{
						for (const FIntPoint& Cell : Lines[Kept])
						{
							Rest.AddUnique(Cell);
						}
					}
				}
				Needless += IsABoundaryByTheRules(Plan, Rest) ? 1 : 0;
			}
		}
		return Needless;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsMayCloseTest,
	"Cataclysm.FloorSections.ASectionJoinedOnlyThroughAShortcutIsNotTakenWhenItsGateMayClose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsMayCloseTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	// ROOMS B1, AT X 8-10, AND B2, AT X 14-16, ARE JOINED ONLY BY THE SHORTCUT AT X 11-13, whose gate is (12, 3) and
	// (12, 4). The best division by size puts both in the middle section, and shutting the gate cuts that section.
	const FCataclysmFloorPlan Plan = JoinedByAShortcut();
	const TArray<FIntPoint> Gate = ShortcutGate();
	TestEqual(TEXT("set-up: the plan has 94 walkable cells"), Plan.FloorCount(), 94);

	// THE CONTROL: WITHOUT THE ARGUMENT THAT DIVISION IS RETURNED, and closing the gate then splits its middle.
	const FCataclysmFloorSections Without = FCataclysmFloorGenerator::FindSections(Plan);
	if (!TestEqual(TEXT("with no cells passed: three sections"), Without.SectionCount(), 3))
	{
		return true;
	}
	CheckEveryRule(*this, TEXT("no cells passed, the gate open"), Plan, Plan, Without);
	TestEqual(TEXT("with no cells passed room B1 is in the middle section"), Without.SectionOf(Plan, FIntPoint(9, 3)), 1);
	TestEqual(TEXT("and so is room B2"), Without.SectionOf(Plan, FIntPoint(15, 3)), 1);
	FCataclysmFloorPlan AllShut = WithClosed(Plan, Gate);
	for (const TArray<FIntPoint>& Boundary : Without.Boundaries)
	{
		AllShut = WithClosed(AllShut, Boundary);
	}
	TArray<int32> AreaWhenShut;
	TestEqual(TEXT("closing the gate as well leaves four areas: the middle section is in two"),
			  AreasOf(AllShut, AreaWhenShut).Num(), 4);
	TestTrue(TEXT("and B1 and B2 are the two"),
			 AreaWhenShut[Plan.IndexOf(FIntPoint(9, 3))] != AreaWhenShut[Plan.IndexOf(FIntPoint(15, 3))]);

	// WITH THE GATE'S CELLS PASSED THAT DIVISION IS REFUSED. What is returned instead obeys every rule both ways.
	const FCataclysmFloorSections With = FCataclysmFloorGenerator::FindSections(Plan, Gate);
	TestTrue(FString::Printf(TEXT("with the gate's cells passed the answer is another division or fewer sections (%d)"),
							 With.SectionCount()),
			 With.SectionCount() < 3 || With.Boundaries != Without.Boundaries);
	if (TestTrue(TEXT("and it still has sections"), With.SectionCount() >= 2))
	{
		CheckEveryRule(*this, TEXT("the gate's cells passed, the gate open"), Plan, Plan, With);
		CheckEveryRule(*this, TEXT("the gate's cells passed, the gate shut"), Plan, WithClosed(Plan, Gate), With);
		TestTrue(TEXT("B1 and B2 are no longer one section"),
				 With.SectionOf(Plan, FIntPoint(9, 3)) != With.SectionOf(Plan, FIntPoint(15, 3)));
	}

	// AND CELLS THAT ARE ROCK ALREADY, PASSED AS CELLS THAT MAY CLOSE, CHANGE NOTHING.
	const FCataclysmFloorSections WithRock =
		FCataclysmFloorGenerator::FindSections(Plan, {FIntPoint(0, 0), FIntPoint(12, 1)});
	TestTrue(TEXT("rock passed as cells that may close gives the answer with nothing passed"),
			 WithRock.Boundaries == Without.Boundaries && WithRock.Section == Without.Section);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsPocketTest,
	"Cataclysm.FloorSections.OnAPlanWithARoomOffToOneSideNoPocketPairingIsFormed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsPocketTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	// THE ENTRANCE'S ROOM AT X 1-7, Y 1-7; THE EXIT'S ROOM AT X 9-15, Y 1-7; THE CORRIDOR BETWEEN THEM AT (8, 3) AND
	// (8, 4). THE SIDE ROOM AT X 1-7, Y 9-12, joined to the entrance's room by the door at (2, 8) and (3, 8) and the
	// door at (5, 8) and (6, 8).
	const FCataclysmFloorPlan Plan = RoomOffToOneSide();
	const TArray<FIntPoint> Corridor = {FIntPoint(8, 3), FIntPoint(8, 4)};
	const TArray<FIntPoint> CorridorAndOneDoor = {FIntPoint(8, 3), FIntPoint(8, 4), FIntPoint(2, 8), FIntPoint(3, 8)};
	const TArray<FIntPoint> CorridorAndTheOther = {FIntPoint(8, 3), FIntPoint(8, 4), FIntPoint(5, 8), FIntPoint(6, 8)};
	const FIntPoint InTheSideRoom(4, 10);
	const FIntPoint InTheFirstRoom(4, 4);

	// SET-UP: THE POCKET IS THERE. Each of two sets of cells is a boundary by the rules, both together leave three
	// areas each over a tenth, and either one alone leaves the side room on the entrance's side.
	TestEqual(TEXT("set-up: the plan has 132 walkable cells"), Plan.FloorCount(), 132);
	TestTrue(TEXT("set-up: the corridor with one door is a boundary by the rules"),
			 IsABoundaryByTheRules(Plan, CorridorAndOneDoor));
	TestTrue(TEXT("set-up: the corridor with the other door is one too"),
			 IsABoundaryByTheRules(Plan, CorridorAndTheOther));
	TArray<int32> Area;
	const TArray<int32> Sizes = AreasOf(WithClosed(WithClosed(Plan, CorridorAndOneDoor), CorridorAndTheOther), Area);
	TestEqual(TEXT("set-up: both closed leave three areas"), Sizes.Num(), 3);
	TestTrue(FString::Printf(TEXT("set-up: each of them over a tenth, 14 cells (%s)"), *Joined(Sizes)),
			 Sizes.Num() == 3 && Sizes[0] >= 14 && Sizes[1] >= 14 && Sizes[2] >= 14);
	TestTrue(TEXT("set-up: with the first alone closed the side room is reached from the entrance"),
			 CataclysmFloorDistancesFrom(WithClosed(Plan, CorridorAndOneDoor), Plan.Entrance)[Plan.IndexOf(InTheSideRoom)]
				 != INDEX_NONE);
	TestTrue(TEXT("set-up: and with the second alone closed"),
			 CataclysmFloorDistancesFrom(WithClosed(Plan, CorridorAndTheOther), Plan.Entrance)[Plan.IndexOf(InTheSideRoom)]
				 != INDEX_NONE);

	// THE SIDE ROOM IS NOT A SECTION OF ITS OWN: it is in the entrance's section, and no boundary closes a door.
	//
	// WHAT THIS TEST SHOWS, AND WHAT IT DOES NOT. It shows that on this plan the two boundaries of the set-up are
	// never formed, so they are never paired. The search keeps only the fewest lines that part the near part of the
	// floor from the far part, and here that is the corridor alone: the corridor with a door holds the corridor,
	// which is a separation already, so it is never kept. It does NOT show the rule that three areas lie in a row
	// refusing a pocket. No test does. The writing session found no plan on which a pocket pairing is formed: not
	// this one, and none of about 2,700 random small plans tried in a Python model of this search. That is a search
	// that found nothing and not a proof. The rule's line stays in the search as a guard that nothing reaches.
	const FCataclysmFloorSections Sections = FCataclysmFloorGenerator::FindSections(Plan);
	if (!TestTrue(FString::Printf(TEXT("the plan has sections (%d)"), Sections.SectionCount()),
				  Sections.SectionCount() >= 2))
	{
		return true;
	}
	CheckEveryRule(*this, TEXT("a room off to one side"), Plan, Plan, Sections);
	TestEqual(TEXT("the side room is in the entrance's section"), Sections.SectionOf(Plan, InTheSideRoom), 0);
	TestEqual(TEXT("as the entrance's room is"), Sections.SectionOf(Plan, InTheFirstRoom), 0);
	for (const TArray<FIntPoint>& Boundary : Sections.Boundaries)
	{
		TestTrue(TEXT("no boundary closes a door of the side room"), AllWithin(Boundary, 8, 1, 15, 7));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsNoNeedlessLineTest,
	"Cataclysm.FloorSections.NoBoundaryClosesALineThatPartsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsNoNeedlessLineTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	// FOR EVERY BOUNDARY RETURNED THAT IS MADE OF MORE THAN ONE LINE, TAKING ANY ONE LINE AWAY LEAVES CELLS THAT ARE
	// NOT A BOUNDARY. The lines are read from `BoundaryLines`, which the search records.
	int32 ManyLined = 0;
	int32 Needless = 0;
	int32 OnTheTwenty = 0;
	for (const int32 FloorNumber : {1, 10})
	{
		for (int32 Seed = 1; Seed <= 10; ++Seed)
		{
			const FCataclysmFloorPlan Plan = PlanOf(Seed, FloorNumber, ECataclysmFloorLayout::Halls);
			Needless += LinesThatPartNothing(Plan, FCataclysmFloorGenerator::FindSections(Plan), ManyLined);
		}
	}
	OnTheTwenty = ManyLined;
	UE_LOG(LogTemp, Display, TEXT("FLOORSECTIONS boundaries of more than one line on the twenty Halls plans: %d"),
		   OnTheTwenty);

	const TArray<FCataclysmFloorPlan> HandMade = {
		ThreeRooms(), TinyMiddleRoom(), BigRoomAndLastRoom(4), TwoCorridors(),
		TwoRooms(FIntPoint(1, 4), FIntPoint(15, 4)), JoinedByAShortcut(), RoomOffToOneSide()};
	for (const FCataclysmFloorPlan& Plan : HandMade)
	{
		Needless += LinesThatPartNothing(Plan, FCataclysmFloorGenerator::FindSections(Plan), ManyLined);
	}
	Needless += LinesThatPartNothing(JoinedByAShortcut(),
									 FCataclysmFloorGenerator::FindSections(JoinedByAShortcut(), ShortcutGate()),
									 ManyLined);

	// THE TWO-CORRIDOR PLAN'S BOUNDARY IS TWO LINES, so at least one boundary was looked at whatever the twenty hold.
	TestTrue(FString::Printf(TEXT("set-up: a boundary of more than one line was looked at (%d, %d on the twenty plans)"),
							 ManyLined, OnTheTwenty), ManyLined > 0);
	TestEqual(TEXT("no line of any such boundary could be left open"), Needless, 0);

	// THE CONTROL: AN ANSWER MADE BY HAND WITH A LINE TOO MANY IS SEEN. The three-room plan's two corridor lines, at
	// X 6 and X 14, given as ONE boundary: each is a boundary by itself, so either could be left open.
	const FCataclysmFloorPlan Three = ThreeRooms();
	FCataclysmFloorSections Padded;
	TArray<TArray<FIntPoint>> TwoLines;
	TwoLines.Add(TArray<FIntPoint>{FIntPoint(6, 3), FIntPoint(6, 4)});
	TwoLines.Add(TArray<FIntPoint>{FIntPoint(14, 3), FIntPoint(14, 4)});
	Padded.BoundaryLines.Add(TwoLines);
	int32 PaddedLooked = 0;
	TestEqual(TEXT("a boundary of two lines that each part the plan alone is counted twice"),
			  LinesThatPartNothing(Three, Padded, PaddedLooked), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorSectionsWiderTest,
	"Cataclysm.FloorSections.OnTwoHundredFurtherHallsPlansEveryAnswerObeysEveryRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorSectionsWiderTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorSectionsTest;

	// TWO HUNDRED HALLS PLANS THAT ARE NOT THE TWENTY: dungeon seed 5000 + Index * 13 for Index 0 to 99, which is
	// 5000 to 6287, each on floors 1 and 10. The twenty are dungeon seeds 1037 to 1370.
	//
	// THIS TEST CANNOT FAIL ON HOW MANY FLOORS HAVE SECTIONS. It exists to measure that, and to hold the rules on
	// more plans than twenty. "Sections on every Halls floor" was measured on twenty floors only, and a floor gets
	// none when part of its farthest tenth sits where no line parts it from the entrance. How often that happens is
	// read from this test's log: one summary line, and one line for each plan with no sections so the floor can be
	// looked at. What it asserts is that 200 plans were built, and that every answer with sections obeys every rule.
	int32 Plans = 0;
	int32 WithThree = 0;
	int32 WithTwo = 0;
	int32 WithNone = 0;
	int32 AtTheLimit = 0;
	int32 SharingACell = 0;
	int32 WithNoOwnCell = 0;
	double Slowest = 0.0;
	for (int32 Index = 0; Index < 100; ++Index)
	{
		for (const int32 FloorNumber : {1, 10})
		{
			FCataclysmFloorRequest Request;
			Request.DungeonSeed = 5000 + Index * 13;
			Request.FloorNumber = FloorNumber;
			Request.Layout = ECataclysmFloorLayout::Halls;
			const FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);
			if (!Plan.IsBuilt())
			{
				continue;
			}
			++Plans;

			const double Began = FPlatformTime::Seconds();
			const FCataclysmFloorSections Sections = FCataclysmFloorGenerator::FindSections(Plan);
			Slowest = FMath::Max(Slowest, (FPlatformTime::Seconds() - Began) * 1000.0);
			AtTheLimit += Sections.bReachedTheWalkLimit ? 1 : 0;

			const int32 Count = Sections.SectionCount();
			WithThree += (Count == 3) ? 1 : 0;
			WithTwo += (Count == 2) ? 1 : 0;
			if (Count == 0)
			{
				++WithNone;
				UE_LOG(LogTemp, Display, TEXT("FLOORSECTIONS WIDER NONE seed=%d floor=%d walkable=%d walks=%d limit=%d"),
					   Request.DungeonSeed, FloorNumber, Plan.FloorCount(), Sections.Walks,
					   Sections.bReachedTheWalkLimit ? 1 : 0);
				continue;
			}
			CheckEveryRule(*this, FString::Printf(TEXT("dungeon seed %d floor %d"), Request.DungeonSeed, FloorNumber),
						   Plan, Plan, Sections);
			NoteSharedBoundaryCells(Sections, SharingACell, WithNoOwnCell);
		}
	}
	UE_LOG(LogTemp, Display,
		   TEXT("FLOORSECTIONS WIDER plans=%d three=%d two=%d none=%d slowest_ms=%.3f at_the_limit=%d shared=%d "
				"no_own_cell=%d"),
		   Plans, WithThree, WithTwo, WithNone, Slowest, AtTheLimit, SharingACell, WithNoOwnCell);

	TestEqual(TEXT("set-up: two hundred plans were built and asked about"), Plans, 200);
	return true;
}

// ---------------------------------------------------------------------------
// The stairs are partway along the floor, and a boss floor has a boss room. Issues #3036 and #3047.
// ---------------------------------------------------------------------------

namespace CataclysmFloorEndsTest
{
	FCataclysmFloorPlan Ask(int32 DungeonSeed, ECataclysmFloorLayout Layout, bool bAlongTheWalk, bool bBossRoom)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = DungeonSeed;
		Request.FloorNumber = 1;
		Request.Layout = Layout;
		Request.bExitAlongTheWalk = bAlongTheWalk;
		Request.bBossRoom = bBossRoom;
		return FCataclysmFloorGenerator::Generate(Request);
	}

	/** Which quarter of the grid a cell is in, 0 to 3. */
	int32 QuarterOf(const FCataclysmFloorPlan& Plan, FIntPoint Cell)
	{
		return (Cell.X * 2 >= Plan.Width ? 1 : 0) + (Cell.Y * 2 >= Plan.Height ? 2 : 0);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorStairsAlongTheWalkTest,
	"Cataclysm.Dungeon.TheStairsArePartwayAlongTheFloorAndInNoOneCorner",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorStairsAlongTheWalkTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;
	using namespace CataclysmFloorEndsTest;

	// ISSUE #3036. The owner, 2026-12-02: "I can basically tell where the exit is going to be when I load in." The
	// stairs go on a cell `ExitLeastShareOfLongestWalk` to `ExitMostShareOfLongestWalk` along the longest walk from
	// the entrance: 50% to 80% as ruled then, 70% to 100% since the owner's choices of 2026-12-03, whose lower bound
	// `TheStairsAreAtLeastSevenTenthsAlongTheLongestWalk` holds by its figures. THE CONTROL is the same seeds with the
	// ends at the far ends of the floor, as every floor had them before: a Python copy of this generator put the
	// stairs in one quarter of the grid on 283 of 400 such floors.
	for (const ECataclysmFloorLayout Layout : {ECataclysmFloorLayout::Halls, ECataclysmFloorLayout::Caverns})
	{
		int32 Along[4] = {0, 0, 0, 0};
		int32 FarApart[4] = {0, 0, 0, 0};
		for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
		{
			const FCataclysmFloorPlan Plan = Ask(Seed, Layout, /*bAlongTheWalk=*/true, /*bBossRoom=*/false);
			if (!Plan.IsBuilt())
			{
				AddError(FString::Printf(TEXT("%s dungeon %d: no floor was built"), CataclysmFloorLayoutName(Layout),
										 Seed));
				return false;
			}
			const TArray<int32> FromEntrance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
			int32 Longest = 0;
			for (const int32 Away : FromEntrance)
			{
				Longest = FMath::Max(Longest, Away);
			}
			const int32 Walk = FromEntrance[Plan.IndexOf(Plan.Exit)];
			const int32 Least = FMath::CeilToInt(Longest * FCataclysmFloorGenerator::ExitLeastShareOfLongestWalk);
			const int32 Most = FMath::FloorToInt(Longest * FCataclysmFloorGenerator::ExitMostShareOfLongestWalk);
			if (Walk < Least || Walk > Most)
			{
				AddError(FString::Printf(TEXT("%s dungeon %d: the stairs are %d cells along a longest walk of %d, "
											  "outside %d to %d"),
										 CataclysmFloorLayoutName(Layout), Seed, Walk, Longest, Least, Most));
				return false;
			}
			++Along[QuarterOf(Plan, Plan.Exit)];

			const FCataclysmFloorPlan Old = Ask(Seed, Layout, /*bAlongTheWalk=*/false, /*bBossRoom=*/false);
			++FarApart[QuarterOf(Old, Old.Exit)];
		}

		int32 MostInOneQuarter = 0;
		int32 OldMostInOneQuarter = 0;
		for (int32 Quarter = 0; Quarter < 4; ++Quarter)
		{
			MostInOneQuarter = FMath::Max(MostInOneQuarter, Along[Quarter]);
			OldMostInOneQuarter = FMath::Max(OldMostInOneQuarter, FarApart[Quarter]);
		}
		AddInfo(FString::Printf(TEXT("%s: stairs by quarter %d/%d/%d/%d partway along; %d/%d/%d/%d at the far ends"),
								CataclysmFloorLayoutName(Layout), Along[0], Along[1], Along[2], Along[3], FarApart[0],
								FarApart[1], FarApart[2], FarApart[3]));
		TestTrue(FString::Printf(TEXT("%s: no quarter holds the stairs on more than %d of %d floors (%d)"),
								 CataclysmFloorLayoutName(Layout), SweepSeeds * 2 / 5, SweepSeeds, MostInOneQuarter),
				 MostInOneQuarter <= SweepSeeds * 2 / 5);
		// THE CONTROL IS ASKED OF HALLS ONLY, the layout the Python copy measured; a cavern's far ends are logged.
		if (Layout == ECataclysmFloorLayout::Halls)
		{
			TestTrue(FString::Printf(TEXT("CONTROL: with the stairs at the far ends one quarter held them on more than "
										  "half of the Halls floors (%d)"), OldMostInOneQuarter),
					 OldMostInOneQuarter > SweepSeeds / 2);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorStairsSevenTenthsAlongTest,
	"Cataclysm.Dungeon.TheStairsAreAtLeastSevenTenthsAlongTheLongestWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER, 2026-12-03: "the change to the placement of the stairs was too extreme. Now they're appearing the next
 * room over sometimes", and the option chosen, "Further only": "Move the band to 70%-90% of the walk. Nothing else
 * changes. On a small floor this can still land close." Then: "for that stairwell distance fix, make the top end 100%
 * of the walk".
 *
 * On every floor of a sweep of Halls and of Caverns, with the stairs placed along the walk and no boss room, the walk
 * from the entrance to the stairs is at least 70% of the longest walk from the entrance. THE 70% IS WRITTEN HERE AND
 * NOT READ FROM `ExitLeastShareOfLongestWalk`, so the test holds the owner's figure and not whatever the constant
 * says; `TheStairsArePartwayAlongTheFloorAndInNoOneCorner` reads the constants. It is the same float literal the
 * constant holds, so the cells counted are the generator's.
 *
 * NO UPPER BOUND IS CHECKED. The owner's top end is the whole walk, and no cell is further from the entrance than the
 * longest walk from it, by what "longest" means, so a check against 100% could not fail.
 *
 * CONTROL: the same seeds with the ends at the far ends of the floor meet the 70% bound on every floor, since that
 * placement puts the stairs at the end of the longest walk from the entrance.
 *
 * Prints, for each layout, the lowest and highest share of the longest walk at which the stairs were found.
 */
bool FCataclysmFloorStairsSevenTenthsAlongTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;
	using namespace CataclysmFloorEndsTest;

	constexpr float OwnersLeastShare = 0.7f;

	for (const ECataclysmFloorLayout Layout : {ECataclysmFloorLayout::Halls, ECataclysmFloorLayout::Caverns})
	{
		float LowestShare = 1.0f;
		float HighestShare = 0.0f;
		int32 Below = 0;
		int32 ControlBelow = 0;
		for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
		{
			for (const bool bAlongTheWalk : {true, false})
			{
				const FCataclysmFloorPlan Plan = Ask(Seed, Layout, bAlongTheWalk, /*bBossRoom=*/false);
				if (!Plan.IsBuilt())
				{
					AddError(FString::Printf(TEXT("%s dungeon %d: no floor was built"), CataclysmFloorLayoutName(Layout),
											 Seed));
					return false;
				}
				const TArray<int32> FromEntrance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
				int32 Longest = 0;
				for (const int32 Away : FromEntrance)
				{
					Longest = FMath::Max(Longest, Away);
				}
				const int32 Walk = FromEntrance[Plan.IndexOf(Plan.Exit)];
				const int32 Least = FMath::CeilToInt(Longest * OwnersLeastShare);
				if (!bAlongTheWalk)
				{
					ControlBelow += Walk < Least ? 1 : 0;
					continue;
				}
				const float Share = Longest > 0 ? static_cast<float>(Walk) / Longest : 0.0f;
				LowestShare = FMath::Min(LowestShare, Share);
				HighestShare = FMath::Max(HighestShare, Share);
				if (Walk < Least)
				{
					// THE FIRST FIVE ARE NAMED; the count below says how many there were.
					if (++Below <= 5)
					{
						AddError(FString::Printf(TEXT("%s dungeon %d: the stairs are %d cells along a longest walk of %d, "
													  "below the owner's %d"),
												 CataclysmFloorLayoutName(Layout), Seed, Walk, Longest, Least));
					}
				}
			}
		}
		AddInfo(FString::Printf(TEXT("%s: the stairs were %.3f to %.3f of the longest walk on %d floors"),
								CataclysmFloorLayoutName(Layout), LowestShare, HighestShare, SweepSeeds));
		TestEqual(FString::Printf(TEXT("CONTROL: %s floors with the ends far apart whose stairs are below 70%% of the "
									   "longest walk"),
								  CataclysmFloorLayoutName(Layout)),
				  ControlBelow, 0);
		TestEqual(FString::Printf(TEXT("**%s floors whose stairs are below 70%% of the longest walk**"),
								  CataclysmFloorLayoutName(Layout)),
				  Below, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorBossRoomTest,
	"Cataclysm.Dungeon.ABossFloorHasABossRoomHoldingTheStairsAndAFloorWithoutABossHasNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorBossRoomTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;
	using namespace CataclysmFloorEndsTest;

	// ISSUE #3047. The owner, 2026-12-02: "anytime there's a boss, it should have it's own \"Boss Room\" with the
	// stairs." A walled square with one doorway, holding the stairs with the boss on them; nothing else on the floor
	// changes how a room is asked for. Both layouts, both ways of placing the stairs.
	int32 Rooms = 0;
	for (const ECataclysmFloorLayout Layout : {ECataclysmFloorLayout::Halls, ECataclysmFloorLayout::Caverns})
	{
		for (const bool bAlongTheWalk : {true, false})
		{
			for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
			{
				const FCataclysmFloorPlan Plan = Ask(Seed, Layout, bAlongTheWalk, /*bBossRoom=*/true);
				const FString Where = FString::Printf(TEXT("%s dungeon %d (%s)"), CataclysmFloorLayoutName(Layout),
													  Seed, bAlongTheWalk ? TEXT("partway") : TEXT("far end"));
				const FIntRect Room = Plan.BossRoom;
				const int32 Side = Room.Max.X - Room.Min.X;
				if (!Plan.IsBuilt() || !Plan.HasBossRoom() || Side != Room.Max.Y - Room.Min.Y
					|| Side < FCataclysmFloorGenerator::BossRoomLeastSide
					|| Side > FCataclysmFloorGenerator::BossRoomMostSide)
				{
					AddError(FString::Printf(TEXT("%s: built %d, a boss room %d, %dx%d cells"), *Where,
											 Plan.IsBuilt() ? 1 : 0, Plan.HasBossRoom() ? 1 : 0, Side,
											 Room.Max.Y - Room.Min.Y));
					return false;
				}

				// THE STAIRS ARE IN IT AND THE BOSS STANDS ON THEM, THE ENTRANCE IS NOT IN IT, EVERY CELL OF IT CAN BE
				// WALKED TO.
				const TArray<int32> FromEntrance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
				bool bAllReached = true;
				for (int32 Y = Room.Min.Y; Y < Room.Max.Y; ++Y)
				{
					for (int32 X = Room.Min.X; X < Room.Max.X; ++X)
					{
						bAllReached = bAllReached && FromEntrance[Plan.IndexOf(FIntPoint(X, Y))] != INDEX_NONE;
					}
				}
				// ITS WALL IS SOLID BUT FOR ONE DOORWAY OF `BossRoomDoorwayCells` CELLS IN A ROW.
				TArray<FIntPoint> Open;
				for (int32 Y = Room.Min.Y - 1; Y <= Room.Max.Y; ++Y)
				{
					for (int32 X = Room.Min.X - 1; X <= Room.Max.X; ++X)
					{
						const FIntPoint Cell(X, Y);
						if (!Plan.IsInBossRoom(Cell) && Plan.IsFloor(Cell))
						{
							Open.Add(Cell);
						}
					}
				}
				const bool bOneDoorway = Open.Num() == FCataclysmFloorGenerator::BossRoomDoorwayCells
					&& (Open.Last().X - Open[0].X) + (Open.Last().Y - Open[0].Y)
						== FCataclysmFloorGenerator::BossRoomDoorwayCells - 1
					&& (Open.Last().X == Open[0].X || Open.Last().Y == Open[0].Y);
				if (!Plan.IsInBossRoom(Plan.Exit) || Plan.BossSpot != Plan.Exit
					|| Plan.IsInBossRoomOrItsWall(Plan.Entrance) || !bAllReached || !bOneDoorway)
				{
					AddError(FString::Printf(TEXT("%s: stairs in the room %d, the boss's spot on them %d, entrance "
												  "outside %d, every cell reached %d, %d open wall cells"),
											 *Where, Plan.IsInBossRoom(Plan.Exit) ? 1 : 0,
											 Plan.BossSpot == Plan.Exit ? 1 : 0,
											 Plan.IsInBossRoomOrItsWall(Plan.Entrance) ? 0 : 1, bAllReached ? 1 : 0,
											 Open.Num()));
					return false;
				}

				// THE CONTROL: the same floor not asked for a room has none.
				TestFalse(Where + TEXT(": the same floor without a boss has no boss room"),
						  Ask(Seed, Layout, bAlongTheWalk, /*bBossRoom=*/false).HasBossRoom());
				++Rooms;
			}
		}
	}
	TestEqual(TEXT("set-up: every floor asked was built with its room and compared"), Rooms, 4 * SweepSeeds);

	// AN ARENA HAS NONE: only a Horde dungeon is carved as one, and it has no stairs.
	TestFalse(TEXT("an arena asked for a boss room has none"),
			  Ask(1, ECataclysmFloorLayout::Arena, /*bAlongTheWalk=*/true, /*bBossRoom=*/true).HasBossRoom());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorBossRoomKeptTest,
	"Cataclysm.Dungeon.NoShortcutOrSectionLineOpensOrClosesTheBossRoom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorBossRoomKeptTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorEndsTest;

	// ISSUE #3047. A gated shortcut carved through the room's wall would be a second way in, and a section line across
	// its doorway would close the one way to the boss. Halls floors with the stairs at the far end, which is what a
	// floor divided into sections keeps.
	int32 Shortcuts = 0;
	int32 Boundaries = 0;
	for (int32 Seed = 1; Seed <= 20; ++Seed)
	{
		const FCataclysmFloorPlan Plan = Ask(Seed, ECataclysmFloorLayout::Halls, /*bAlongTheWalk=*/false,
											 /*bBossRoom=*/true);
		if (!TestTrue(FString::Printf(TEXT("dungeon %d: a boss room was built"), Seed), Plan.HasBossRoom()))
		{
			return false;
		}
		FRandomStream Stream(Seed);
		for (const FCataclysmFloorShortcut& One : FCataclysmFloorGenerator::FindShortcuts(Plan, Stream, 4, TSet<FIntPoint>()))
		{
			++Shortcuts;
			for (const FIntPoint& Cell : One.NewCells)
			{
				if (Plan.IsInBossRoomOrItsWall(Cell))
				{
					AddError(FString::Printf(TEXT("dungeon %d: a shortcut carves (%d, %d), in the boss room or its wall"),
											 Seed, Cell.X, Cell.Y));
					return false;
				}
			}
		}
		for (const TArray<FIntPoint>& Boundary : FCataclysmFloorGenerator::FindSections(Plan).Boundaries)
		{
			++Boundaries;
			for (const FIntPoint& Cell : Boundary)
			{
				if (Plan.IsInBossRoomOrItsWall(Cell))
				{
					AddError(FString::Printf(TEXT("dungeon %d: a section line closes (%d, %d), in the boss room or its "
												  "doorway"), Seed, Cell.X, Cell.Y));
					return false;
				}
			}
		}
	}
	// SET-UP: the two searches found something to check, or the test checked nothing.
	TestTrue(FString::Printf(TEXT("set-up: shortcuts were found to check (%d)"), Shortcuts), Shortcuts > 0);
	TestTrue(FString::Printf(TEXT("set-up: section lines were found to check (%d)"), Boundaries), Boundaries > 0);
	return true;
}

// ---------------------------------------------------------------------------
// Every Caverns floor is a cave
// ---------------------------------------------------------------------------

/**
 * Of 1,000 Caverns floors none is walkable over more than 90% of its inside, all have a way to the stairs, and both kinds
 * of cave are among them. Until 2026-12-22 half of them were at least 95% walkable. Prints "CAVES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorEveryCavernIsACaveTest,
	"Cataclysm.Caves.NoCavernsFloorIsANearlyEmptyRectangle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorEveryCavernIsACaveTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	int32 TooOpen = 0;
	int32 TooSmall = 0;
	int32 NoWay = 0;
	int32 Rerolled = 0;
	int32 Wide = 0;
	int32 Tight = 0;
	float MostOpen = 0.0f;
	for (int32 Seed = 1; Seed <= MeasureSeeds; ++Seed)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = 1;
		Request.Layout = ECataclysmFloorLayout::Caverns;
		Request.bExitAlongTheWalk = true; // As in play.
		const FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);
		const FCataclysmFloorQuality Quality = CataclysmMeasureFloor(Plan);
		const float Inside = static_cast<float>(Quality.FloorCells) / ((Plan.Width - 2) * (Plan.Height - 2));
		MostOpen = FMath::Max(MostOpen, Inside);
		TooOpen += Inside > 0.90f ? 1 : 0;
		TooSmall += Quality.OpenFraction < FCataclysmFloorGenerator::MinOpenFraction ? 1 : 0;
		NoWay += Quality.PathLength < 1 || Quality.UnreachableCells > 0 ? 1 : 0;
		Rerolled += Plan.Attempts > 1 ? 1 : 0;
		Wide += Plan.Shape.CavernSolidNeighboursToFill == 6 ? 1 : 0;
		Tight += Plan.Shape.CavernSolidNeighboursToFill == 5 ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("CAVES: %d floors, the most open %.3f of its inside, %d over 0.90; %d rolled again; %d of "
								 "the kind with six neighbours, %d of the kind with five"),
							MeasureSeeds, MostOpen, TooOpen, Rerolled, Wide, Tight));
	TestEqual(TEXT("**floors walkable over more than 90% of their inside**"), TooOpen, 0);
	TestEqual(TEXT("floors under the least the generator promises"), TooSmall, 0);
	TestEqual(TEXT("**floors with no way to the stairs, or ground nobody can reach**"), NoWay, 0);
	TestTrue(TEXT("both kinds of cave are among them, each at least a third"),
			 Wide * 3 >= MeasureSeeds && Tight * 3 >= MeasureSeeds);
	return true;
}

// ---------------------------------------------------------------------------
// A Horde arena is smaller, and nothing else is
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorArenaIsSmallerTest,
	"Cataclysm.Dungeon.AnArenaIsShorterOnEachSideAndNothingElseIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorArenaIsSmallerTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// ISSUE #3020. The owner, 2026-12-02: "we should shrink the arena by like...
	// 25-50%"; 30% shorter per side, `FCataclysmFloorGenerator::ArenaSideShare`.
	const int32 LeastArenaSide = FMath::RoundToInt(
		FCataclysmFloorGenerator::LeastFloorSide * FCataclysmFloorGenerator::ArenaSideShare);
	const int32 MostArenaSide = FMath::RoundToInt(
		FCataclysmFloorGenerator::MostFloorSide * FCataclysmFloorGenerator::ArenaSideShare);
	TestEqual(TEXT("set-up: the arena's sides run 22 to 34 cells"),
		FString::Printf(TEXT("%d..%d"), LeastArenaSide, MostArenaSide), FString(TEXT("22..34")));

	int32 Rolled = 0;
	for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
	{
		// THE SAME STREAM ROLLED TWICE, once for a Halls floor and once for an
		// arena. Every number but the two sides has to come out the same, which is
		// what says the share is applied after every draw and the stream is drawn
		// as it was before the rule -- the property that keeps every other floor
		// the same floor for its seed.
		const int32 FloorSeed = FCataclysmFloorGenerator::SeedForFloor(Seed, 1);
		FCataclysmFloorRequest HallsRequest;
		HallsRequest.DungeonSeed = Seed;
		HallsRequest.FloorNumber = 1;
		HallsRequest.Layout = ECataclysmFloorLayout::Halls;
		FCataclysmFloorRequest ArenaRequest = HallsRequest;
		ArenaRequest.Layout = ECataclysmFloorLayout::Arena;

		FRandomStream HallsStream(FCataclysmFloorGenerator::SeedForFloor(FloorSeed, 1));
		FRandomStream ArenaStream(FCataclysmFloorGenerator::SeedForFloor(FloorSeed, 1));
		const FCataclysmFloorShape Halls = FCataclysmFloorGenerator::RollShape(HallsStream, HallsRequest);
		const FCataclysmFloorShape Arena = FCataclysmFloorGenerator::RollShape(ArenaStream, ArenaRequest);

		const bool bSidesShorter =
			Arena.Width == FMath::RoundToInt(Halls.Width * FCataclysmFloorGenerator::ArenaSideShare)
			&& Arena.Height == FMath::RoundToInt(Halls.Height * FCataclysmFloorGenerator::ArenaSideShare);
		const bool bRestTheSame =
			Arena.MinLeafSide == Halls.MinLeafSide
			&& Arena.ConnectionWidth == Halls.ConnectionWidth
			&& Arena.ExtraConnections == Halls.ExtraConnections
			&& Arena.MostRoomShrink == Halls.MostRoomShrink
			&& Arena.CavernInitialFloorChance == Halls.CavernInitialFloorChance
			&& Arena.CavernSmoothingPasses == Halls.CavernSmoothingPasses
			&& Arena.CavernSolidNeighboursToFill == Halls.CavernSolidNeighboursToFill
			&& Arena.ArenaScaleX == Halls.ArenaScaleX
			&& Arena.ArenaScaleY == Halls.ArenaScaleY;
		if (!bSidesShorter || !bRestTheSame)
		{
			AddError(FString::Printf(
				TEXT("dungeon %d: the arena rolled %dx%d against the halls' %dx%d; sides shorter %d, every other "
					 "number the same %d"),
				Seed, Arena.Width, Arena.Height, Halls.Width, Halls.Height,
				bSidesShorter ? 1 : 0, bRestTheSame ? 1 : 0));
			return false;
		}
		++Rolled;

		// AND THE FLOORS THAT COME OUT ARE THOSE SIZES, every attempt included:
		// a re-roll rolls a new shape and is shortened the same way.
		const FCataclysmFloorPlan ArenaPlan = Build(Seed, 1, ECataclysmFloorLayout::Arena);
		const FCataclysmFloorPlan HallsPlan = Build(Seed, 1, ECataclysmFloorLayout::Halls);
		if (ArenaPlan.Width < LeastArenaSide || ArenaPlan.Width > MostArenaSide
			|| ArenaPlan.Height < LeastArenaSide || ArenaPlan.Height > MostArenaSide
			|| HallsPlan.Width < FCataclysmFloorGenerator::LeastFloorSide
			|| HallsPlan.Width > FCataclysmFloorGenerator::MostFloorSide)
		{
			AddError(FString::Printf(
				TEXT("dungeon %d: an arena of %dx%d cells or a halls floor %d wide is outside its range"),
				Seed, ArenaPlan.Width, ArenaPlan.Height, HallsPlan.Width));
			return false;
		}
	}
	TestEqual(TEXT("set-up: every seed's two shapes were rolled and compared"), Rolled, SweepSeeds);

	// A REQUEST THAT NAMES ITS SIZE KEEPS IT, arena or not.
	FCataclysmFloorRequest Named;
	Named.DungeonSeed = 5;
	Named.FloorNumber = 1;
	Named.Layout = ECataclysmFloorLayout::Arena;
	Named.Width = 40;
	Named.Height = 36;
	FRandomStream NamedStream(7);
	const FCataclysmFloorShape NamedShape = FCataclysmFloorGenerator::RollShape(NamedStream, Named);
	TestEqual(TEXT("an arena asked to be 40 wide is 40 wide"), NamedShape.Width, 40);
	TestEqual(TEXT("and 36 deep is 36 deep"), NamedShape.Height, 36);

	return true;
}

// ---------------------------------------------------------------------------
// The Cataclysm boss room. Issue #3037
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossRoomSweepExceptionTest,
	"Cataclysm.Dungeon.TheSweepsLeaveOutOnlyTheCataclysmRooms",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossRoomSweepExceptionTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// THE SWEEPS ABOVE COVER EVERY LAYOUT BUT THE FOUR ROOMS MADE FOR A CATACLYSM'S BOSS, and a layout added later must
	// not drop out of them unseen.
	const TArray<ECataclysmFloorLayout> Swept = EveryLayout();
	TestEqual(TEXT("the sweeps cover every layout but five"), Swept.Num(),
			  static_cast<int32>(ECataclysmFloorLayout::Count) - 5);
	TestFalse(TEXT("the fifth is Death's village, whose floors are baked and not carved"), Swept.Contains(ECataclysmFloorLayout::DeathVillage));
	TestFalse(TEXT("one is the Cataclysm boss room"), Swept.Contains(ECataclysmFloorLayout::CataclysmBossRoom));
	TestFalse(TEXT("another the Death Cataclysm's graveyard"),
			  Swept.Contains(ECataclysmFloorLayout::CataclysmGraveyard));
	TestFalse(TEXT("the third the War Cataclysm's colosseum"),
			  Swept.Contains(ECataclysmFloorLayout::CataclysmColosseum));
	TestFalse(TEXT("and the fourth the Void Cataclysm's Nexus room"),
			  Swept.Contains(ECataclysmFloorLayout::CataclysmNexusRoom));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossRoomShapeTest,
	"Cataclysm.Dungeon.TheCataclysmBossRoomIsTheCellsWithin20MetresWithTheStairsInTheMiddleAndFourPillars",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossRoomShapeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// THE ROOM THE COORDINATING SESSION APPROVED, 2026-12-04, counted cell by cell: every cell whose centre is within
	// 5 cells (20 m) of the centre cell is walkable but the four pillars, and no other cell is. 81 cells are within 5,
	// so 77 are walkable.
	const FCataclysmFloorPlan Plan = Build(1, 1, ECataclysmFloorLayout::CataclysmBossRoom);
	if (!TestTrue(TEXT("set-up: the boss room is built"), Plan.IsBuilt()))
	{
		return false;
	}
	const int32 Side = FCataclysmFloorGenerator::CataclysmBossRoomSide;
	const FIntPoint Centre(Side / 2, Side / 2);
	TestEqual(TEXT("it is 13 cells a side"), Plan.Width, 13);
	TestEqual(TEXT("and 13 deep"), Plan.Height, 13);
	TestEqual(TEXT("its layout is the boss room"), static_cast<int32>(Plan.Layout),
			  static_cast<int32>(ECataclysmFloorLayout::CataclysmBossRoom));

	const FIntPoint Pillars[] = {Centre + FIntPoint(2, 0), Centre - FIntPoint(2, 0), Centre + FIntPoint(0, 2),
								 Centre - FIntPoint(0, 2)};
	int32 Wrong = 0;
	for (int32 Y = 0; Y < Plan.Height; ++Y)
	{
		for (int32 X = 0; X < Plan.Width; ++X)
		{
			const FIntPoint Cell(X, Y);
			const FIntPoint Off = Cell - Centre;
			const bool bWithin = Off.X * Off.X + Off.Y * Off.Y <= 25;
			const bool bPillar = Cell == Pillars[0] || Cell == Pillars[1] || Cell == Pillars[2] || Cell == Pillars[3];
			if (Plan.IsFloor(Cell) != (bWithin && !bPillar))
			{
				++Wrong;
				AddError(FString::Printf(TEXT("cell (%d, %d) is %s"), X, Y,
										 Plan.IsFloor(Cell) ? TEXT("walkable and should not be") : TEXT("solid and should not be")));
			}
		}
	}
	TestEqual(TEXT("**every cell within 20 m is walkable but the pillars, and no other**"), Wrong, 0);
	TestEqual(TEXT("**77 walkable cells**"), Plan.FloorCount(), 77);

	TestEqual(TEXT("**the stairs, where the boss stands, are on the centre cell**"), Plan.Exit, Centre);
	TestEqual(TEXT("**the player arrives at the west edge on the centre row**"), Plan.Entrance, Centre - FIntPoint(5, 0));
	TestFalse(TEXT("no doorway boss room is carved in it"), Plan.HasBossRoom());

	TestEqual(TEXT("**four pillar spots are listed**"), Plan.PillarSpots.Num(), 4);
	for (const FIntPoint& Pillar : Pillars)
	{
		TestTrue(FString::Printf(TEXT("the pillar at (%d, %d) is listed"), Pillar.X, Pillar.Y),
				 Plan.PillarSpots.Contains(Pillar));
		TestFalse(TEXT("and is solid"), Plan.IsFloor(Pillar));
	}

	// THE PILLAR CELLS' INNER EDGES ARE INSIDE PSYCHIC COLLAPSE'S 6.5 M CAP: a cell centre 8 m out, less half a cell.
	// This is the plan's cell, which is solid. The stone pillar standing on it is narrower since 2026-12-06
	// (`ACataclysmDungeonFloor::RoundRoomPillarRadiusCm`), so the stone's own near face is further out than this edge.
	const float PillarInnerFaceCm = FCataclysmFloorGenerator::CataclysmBossRoomPillarCells
		* FCataclysmFloorGenerator::CellSizeCm - FCataclysmFloorGenerator::CellSizeCm * 0.5f;
	TestEqual(TEXT("**a pillar cell's inner edge is 6 m from the centre**"), PillarInnerFaceCm, 600.0f);
	TestTrue(TEXT("which is inside the 6.5 m cap"), PillarInnerFaceCm < 650.0f);

	// EVERY WALKABLE CELL CAN BE WALKED TO FROM WHERE THE PLAYER ARRIVES.
	const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
	int32 Unreached = 0;
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		Unreached += (Plan.Cells[Index] == ECataclysmFloorCell::Floor && Distance[Index] == INDEX_NONE) ? 1 : 0;
	}
	TestEqual(TEXT("**every walkable cell can be walked to from the arrival**"), Unreached, 0);
	// SEVEN, NOT FIVE. The arrival is 5 cells west of the boss on the centre row, and the west pillar stands on that
	// row between them, 2 cells west of the boss. It is the cover the room was designed with, so the walk goes round it.
	TestEqual(TEXT("the boss is 7 cells' walk from the arrival, round the west pillar"),
			  Distance[Plan.IndexOf(Plan.Exit)], 7);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossRoomEverySeedTest,
	"Cataclysm.Dungeon.TheCataclysmBossRoomIsTheSameRoomOnEverySeedAndEveryFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossRoomEverySeedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// ONE ROOM, NOT CARVED: what is asked of the fight must not depend on the seed. A request's size does not change it.
	const FCataclysmFloorPlan First = Build(1, 1, ECataclysmFloorLayout::CataclysmBossRoom);
	int32 Different = 0;
	int32 Compared = 0;
	for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
	{
		for (int32 FloorNumber = 1; FloorNumber <= 3; ++FloorNumber)
		{
			FCataclysmFloorRequest Request;
			Request.DungeonSeed = Seed * 7919;
			Request.FloorNumber = FloorNumber;
			Request.Layout = ECataclysmFloorLayout::CataclysmBossRoom;
			Request.Width = (Seed % 2 == 0) ? 40 : 0;
			Request.Height = (Seed % 3 == 0) ? 36 : 0;
			Request.bBossRoom = Seed % 5 == 0;
			Request.bExitAlongTheWalk = Seed % 7 == 0;
			const FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);
			++Compared;
			const bool bSame = Plan.Width == First.Width && Plan.Height == First.Height && Plan.Cells == First.Cells
				&& Plan.Entrance == First.Entrance && Plan.Exit == First.Exit && Plan.PillarSpots == First.PillarSpots
				&& Plan.Seed == FCataclysmFloorGenerator::SeedForFloor(Request.DungeonSeed, FloorNumber);
			Different += bSame ? 0 : 1;
		}
	}
	TestEqual(TEXT("set-up: every seed and floor was compared"), Compared, SweepSeeds * 3);
	TestEqual(TEXT("**every seed and floor gives the same room, and keeps its own seed**"), Different, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossRoomPsykerRingsTest,
	"Cataclysm.Dungeon.ThePsykersRingsInTheCataclysmBossRoomStandOnWalkableCells",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossRoomPsykerRingsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	// THE ROOM IS SIZED TO THE PSYKER'S FIGHT (`docs/Proposal_Psyker_Boss_Fight.md`): its soul anchors and conduits
	// at 12 m, its Mirror Split bodies on circles of 13 m and 15 m, and its Dive to 14 m. On every bearing, each of
	// those points is over a walkable cell that is not a pillar: the cell a point is in is its offset in cells,
	// rounded, from the centre cell.
	const FCataclysmFloorPlan Plan = Build(1, 1, ECataclysmFloorLayout::CataclysmBossRoom);
	const FIntPoint Centre(Plan.Width / 2, Plan.Height / 2);
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;
	const float Rings[] = {1200.0f, 1300.0f, 1400.0f, 1500.0f};
	int32 Points = 0;
	int32 OffTheFloor = 0;
	for (const float Ring : Rings)
	{
		for (int32 Bearing = 0; Bearing < 360; ++Bearing)
		{
			const float Angle = FMath::DegreesToRadians(static_cast<float>(Bearing));
			const FIntPoint Here = Centre + FIntPoint(FMath::RoundToInt(FMath::Cos(Angle) * Ring / Cell),
													  FMath::RoundToInt(FMath::Sin(Angle) * Ring / Cell));
			++Points;
			if (!Plan.IsFloor(Here) || Plan.PillarSpots.Contains(Here))
			{
				++OffTheFloor;
				AddError(FString::Printf(TEXT("%.0f m on bearing %d is over cell (%d, %d), which is not open floor"),
										 Ring / 100.0f, Bearing, Here.X, Here.Y));
			}
		}
	}
	TestEqual(TEXT("set-up: four rings of 360 points"), Points, 4 * 360);
	TestEqual(TEXT("**every point of the Psyker's rings is over open floor**"), OffTheFloor, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveyardPlanTest,
	"Cataclysm.Dungeon.TheDeathGraveyardIsNineCellsBySevenWithTheBierInTheMiddleAndTheGate16MetresSouth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Death Cataclysm's graveyard as a plan, from `docs/Proposal_Death_Cataclysm_Boss.md`, "The yard as a floor plan",
 * counted cell by cell: an 11 by 9 grid, every cell within 4 of the centre along X and 3 along Y walkable, 63 of them,
 * and no other; the stairs and the boss on the centre cell, the bier; the player 4 cells (16 m) towards minus X on the
 * centre row; no pillar. The same on two seeds and two floors, because the yard draws nothing at random. Prints
 * "GRAVEYARD PLAN".
 */
bool FCataclysmGraveyardPlanTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;

	const FCataclysmFloorPlan Plan = Build(1, 1, ECataclysmFloorLayout::CataclysmGraveyard);
	if (!TestTrue(TEXT("set-up: the graveyard is built"), Plan.IsBuilt()))
	{
		return false;
	}
	const FIntPoint Centre(5, 4);
	TestEqual(TEXT("it is 11 cells along X"), Plan.Width, 11);
	TestEqual(TEXT("and 9 along Y"), Plan.Height, 9);
	TestEqual(TEXT("its layout is the graveyard"), static_cast<int32>(Plan.Layout),
			  static_cast<int32>(ECataclysmFloorLayout::CataclysmGraveyard));

	int32 Wrong = 0;
	for (int32 Y = 0; Y < Plan.Height; ++Y)
	{
		for (int32 X = 0; X < Plan.Width; ++X)
		{
			const FIntPoint Cell(X, Y);
			const bool bWithin = FMath::Abs(X - Centre.X) <= 4 && FMath::Abs(Y - Centre.Y) <= 3;
			if (Plan.IsFloor(Cell) != bWithin)
			{
				++Wrong;
				AddError(FString::Printf(TEXT("cell (%d, %d) is %s"), X, Y,
										 Plan.IsFloor(Cell) ? TEXT("walkable and should not be")
															: TEXT("solid and should not be")));
			}
		}
	}
	TestEqual(TEXT("**every cell within 4 along X and 3 along Y is walkable, and no other**"), Wrong, 0);
	TestEqual(TEXT("**63 walkable cells**"), Plan.FloorCount(), 63);
	TestEqual(TEXT("**the stairs, where the boss stands, are on the centre cell, the bier**"), Plan.Exit, Centre);
	TestEqual(TEXT("**the player arrives 4 cells towards minus X on the centre row**"), Plan.Entrance,
			  Centre - FIntPoint(4, 0));
	TestEqual(TEXT("**no pillar**"), Plan.PillarSpots.Num(), 0);
	TestFalse(TEXT("no doorway boss room is carved in it"), Plan.HasBossRoom());

	// THE ARRIVAL IS 16 M FROM THE BIER, AND THE WALK IS STRAIGHT: nothing stands between them.
	const float ArrivalCm = (Plan.Exit.X - Plan.Entrance.X) * FCataclysmFloorGenerator::CellSizeCm;
	TestEqual(TEXT("**the arrival is 16 m from the bier**"), ArrivalCm, 1600.0f);
	const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
	int32 Unreached = 0;
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		Unreached += (Plan.Cells[Index] == ECataclysmFloorCell::Floor && Distance[Index] == INDEX_NONE) ? 1 : 0;
	}
	TestEqual(TEXT("**every walkable cell can be walked to from the arrival**"), Unreached, 0);
	TestEqual(TEXT("the bier is 4 cells' walk from the arrival"), Distance[Plan.IndexOf(Plan.Exit)], 4);

	// THE SAME ON ANOTHER SEED AND FLOOR.
	const FCataclysmFloorPlan Other = Build(77, 3, ECataclysmFloorLayout::CataclysmGraveyard);
	TestTrue(TEXT("**another seed and floor give the same cells**"), Other.Cells == Plan.Cells);
	TestTrue(TEXT("and the same ends"), Other.Entrance == Plan.Entrance && Other.Exit == Plan.Exit);
	AddInfo(FString::Printf(TEXT("GRAVEYARD PLAN: %d by %d, %d walkable, arrival (%d, %d) %.0f cm from the bier at "
								 "(%d, %d)"),
							Plan.Width, Plan.Height, Plan.FloorCount(), Plan.Entrance.X, Plan.Entrance.Y, ArrivalCm,
							Plan.Exit.X, Plan.Exit.Y));
	return true;
}

// ---------------------------------------------------------------------------
// The War Cataclysm's colosseum. `docs/Proposal_War_Cataclysm_Boss.md`, slice W1
// ---------------------------------------------------------------------------

namespace CataclysmColosseumPlanTest
{
	/**
	 * The distance from (X, Y) to the true ellipse of half-lengths A and B, in centimetres, by sampling the ellipse at
	 * 65,536 equal steps of its parametric angle. The largest step along this ellipse is under 0.24 cm, so the distance
	 * found is within a few hundredths of a centimetre of the true one.
	 */
	double DistanceToEllipse(double X, double Y, double A, double B)
	{
		constexpr int32 Samples = 65536;
		double Nearest = TNumericLimits<double>::Max();
		for (int32 Index = 0; Index < Samples; ++Index)
		{
			const double T = 2.0 * UE_DOUBLE_PI * Index / Samples;
			Nearest = FMath::Min(Nearest, FMath::Sqrt(FMath::Square(X - A * FMath::Cos(T))
													   + FMath::Square(Y - B * FMath::Sin(T))));
		}
		return Nearest;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmColosseumPlanTest,
	"Cataclysm.Dungeon.TheColosseumIsAnOvalOf67CellsTheSameOnEverySeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The War Cataclysm's colosseum as a plan, from `docs/Proposal_War_Cataclysm_Boss.md`, "The arena as a floor plan",
 * counted cell by cell: a 13 by 11 grid; 67 walkable cells, by row 1, 7, 9, 11, 11, 11, 9, 7, 1; every walkable cell
 * centre at least 2 m from the wall's inner face, a true ellipse of 24 m by 18 m, MEASURED TO THAT ELLIPSE and not
 * read from the rule the generator uses; every other cell centre inside the wall nearer to it than 2 m; the stairs and
 * the boss on the centre cell (6, 5), where the centre stone lies; the player 5 cells (20 m) towards minus X on the
 * centre row; no pillar. The same on two seeds and two floors. Prints "COLOSSEUM PLAN".
 */
bool FCataclysmColosseumPlanTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorTest;
	using namespace CataclysmColosseumPlanTest;

	const FCataclysmFloorPlan Plan = Build(1, 1, ECataclysmFloorLayout::CataclysmColosseum);
	if (!TestTrue(TEXT("set-up: the colosseum is built"), Plan.IsBuilt()))
	{
		return false;
	}
	const FIntPoint Centre(6, 5);
	TestEqual(TEXT("it is 13 cells along X"), Plan.Width, 13);
	TestEqual(TEXT("and 11 along Y"), Plan.Height, 11);
	TestEqual(TEXT("its layout is the colosseum"), static_cast<int32>(Plan.Layout),
			  static_cast<int32>(ECataclysmFloorLayout::CataclysmColosseum));

	// EACH CELL CENTRE AGAINST THE TRUE WALL: walkable ones 2 m from it or more, the rest inside it nearer than 2 m.
	const double Cell = FCataclysmFloorGenerator::CellSizeCm;
	const double WallX = 2400.0;
	const double WallY = 1800.0;
	double NearestWalkable = TNumericLimits<double>::Max();
	double FurthestOther = 0.0;
	int32 Wrong = 0;
	TArray<int32> Rows;
	for (int32 Y = 0; Y < Plan.Height; ++Y)
	{
		int32 InRow = 0;
		for (int32 X = 0; X < Plan.Width; ++X)
		{
			const FIntPoint Here(X, Y);
			const double PX = (X - Centre.X) * Cell;
			const double PY = (Y - Centre.Y) * Cell;
			const bool bInsideTheWall = FMath::Square(PX / WallX) + FMath::Square(PY / WallY) < 1.0;
			const double FromTheWall = bInsideTheWall ? DistanceToEllipse(PX, PY, WallX, WallY) : 0.0;
			if (Plan.IsFloor(Here))
			{
				++InRow;
				NearestWalkable = FMath::Min(NearestWalkable, FromTheWall);
				if (!bInsideTheWall || FromTheWall < 199.9)
				{
					++Wrong;
					AddError(FString::Printf(TEXT("cell (%d, %d) is walkable %.1f cm from the wall"), X, Y, FromTheWall));
				}
			}
			else if (bInsideTheWall)
			{
				FurthestOther = FMath::Max(FurthestOther, FromTheWall);
				if (FromTheWall >= 199.9)
				{
					++Wrong;
					AddError(FString::Printf(TEXT("cell (%d, %d) is solid %.1f cm from the wall"), X, Y, FromTheWall));
				}
			}
		}
		if (InRow > 0)
		{
			Rows.Add(InRow);
		}
	}
	TestEqual(TEXT("**every cell centre 2 m or more inside the true oval wall is walkable, and no other**"), Wrong, 0);
	TestEqual(TEXT("**67 walkable cells**"), Plan.FloorCount(), 67);
	TestTrue(TEXT("**by row 1, 7, 9, 11, 11, 11, 9, 7, 1**"), Rows == TArray<int32>({1, 7, 9, 11, 11, 11, 9, 7, 1}));
	TestEqual(TEXT("**the nearest walkable centre is 2 m from the wall**"), NearestWalkable, 200.0, 0.1);
	TestEqual(TEXT("**the stairs, where the boss stands, are on the centre cell (6, 5)**"), Plan.Exit, Centre);
	TestEqual(TEXT("**the player arrives 5 cells towards minus X on the centre row**"), Plan.Entrance,
			  Centre - FIntPoint(5, 0));
	TestEqual(TEXT("**no pillar**"), Plan.PillarSpots.Num(), 0);
	TestFalse(TEXT("no doorway boss room is carved in it"), Plan.HasBossRoom());

	// THE ARRIVAL IS 20 M FROM THE CENTRE, AND EVERY WALKABLE CELL CAN BE WALKED TO FROM IT.
	const float ArrivalCm = (Plan.Exit.X - Plan.Entrance.X) * FCataclysmFloorGenerator::CellSizeCm;
	TestEqual(TEXT("**the arrival is 20 m from the centre**"), ArrivalCm, 2000.0f);
	const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
	int32 Unreached = 0;
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		Unreached += (Plan.Cells[Index] == ECataclysmFloorCell::Floor && Distance[Index] == INDEX_NONE) ? 1 : 0;
	}
	TestEqual(TEXT("**every walkable cell can be walked to from the arrival**"), Unreached, 0);

	// THE SAME ON ANOTHER SEED AND FLOOR.
	const FCataclysmFloorPlan Other = Build(77, 3, ECataclysmFloorLayout::CataclysmColosseum);
	TestTrue(TEXT("**another seed and floor give the same cells**"), Other.Cells == Plan.Cells);
	TestTrue(TEXT("and the same ends"), Other.Entrance == Plan.Entrance && Other.Exit == Plan.Exit);
	AddInfo(FString::Printf(TEXT("COLOSSEUM PLAN: %d by %d, %d walkable in %d rows, nearest walkable %.1f cm from the "
								 "wall, furthest other %.1f cm, arrival (%d, %d) %.0f cm from the centre at (%d, %d)"),
							Plan.Width, Plan.Height, Plan.FloorCount(), Rows.Num(), NearestWalkable, FurthestOther,
							Plan.Entrance.X, Plan.Entrance.Y, ArrivalCm, Plan.Exit.X, Plan.Exit.Y));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
