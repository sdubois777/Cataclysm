// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * Demonic's lava islands: what stands on each cell of a floor carved as `ECataclysmFloorLayout::LavaIslands`.
 *
 * WHAT IT IS. Land the Cataclysm has already taken: islands of dark rock in a sea of lava, joined by roads of iron or
 * stone. A road is for walking and an island for fighting. On one island of every floor lies the yard, with its furnace,
 * its cages and its anvil; on the first island of a dungeon's first floors stand the last burnt houses of the player's own
 * land. The owner chose it on 2026-12-25 from three pictures ("Yes, build it"). `docs/DECISIONS.md` has the rules.
 *
 * THE FLOOR RUNS ALONG +X, which is up the screen, as a War field does: the camera never turns and looks along +X. So
 * nothing high stands before ground one walks on: furnace, cages, burnt houses and crags stand at an island's upper shore,
 * or have rubble behind them that nobody walks on.
 *
 * BESIDE THE PLAN'S CELLS AND NOT INSTEAD OF THEM, as `FCataclysmTownPlan` and `FCataclysmFieldPlan` are. The lava stops
 * bodies at its edge and lets shots and leaps pass; everything else that is not walked on is solid.
 */

/** What one cell of the islands is. `Rock`, `Cobble` and `Road` are walked on; nothing else is. */
enum class ECataclysmIslandCell : uint8
{
	Lava,
	Rock,
	/** The end of the player's own road, on the first floors only. */
	Cobble,
	Road,
	Furnace,
	Cage,
	Anvil,
	/** A row of spikes at the yard's lower shore, toward the land the player comes from. Low. */
	Spikes,
	House,
	Well,
	Cart,
	/** A horn of rock or a dead tree at an upper shore. */
	Crag,
	/** Broken rock or walls, too low to hide anything. */
	Rubble,
};

/** How the islands lie. Two floors of a dungeon in a row never have the same. */
enum class ECataclysmIslandOutline : uint8
{
	/** Five in a line that goes up in two steps to the side, with three beside it. */
	Chain,
	/** Six in a ring round one more. */
	Ring,
	/** Roads from the yard's island to four others. */
	Star,
	/** Two lines of four, with two roads across. */
	Rows,
	Count,
};

/** The outline's name, for a log and a drawing. */
CATACLYSM_API const TCHAR* CataclysmIslandOutlineName(ECataclysmIslandOutline Outline);

/** A road between two islands, straight along X or along Y. */
struct FCataclysmIslandRoad
{
	int32 From = INDEX_NONE;
	int32 To = INDEX_NONE;

	/** From shore to shore, `Max` one past the last cell. WHERE A SHORE IS UNEVEN some of these cells are the island's. */
	FIntRect Cells = FIntRect(0, 0, 0, 0);

	/** Of iron plates, rather than of stone. */
	bool bIron = false;
};

/** Two shores that no road joins, close enough to leap: the last cell of each. */
struct FCataclysmIslandShortCut
{
	FIntPoint Here = FIntPoint(-1, -1);
	FIntPoint There = FIntPoint(-1, -1);

	/** How many steps the walk from one to the other is. */
	int32 StepsRound = 0;
};

/** Something solid, on the cells it stands on. */
struct FCataclysmIslandThing
{
	ECataclysmIslandCell Kind = ECataclysmIslandCell::Rubble;

	/** `Max` one past the last cell. */
	FIntRect Cells = FIntRect(0, 0, 0, 0);
};

/** What the islands have beside their cells. Empty on every other floor. */
struct CATACLYSM_API FCataclysmIslandPlan
{
	/** What each cell is, indexed as `FCataclysmFloorPlan::Cells`. */
	TArray<ECataclysmIslandCell> Cells;

	/** Which island each cell belongs to; `INDEX_NONE` for lava and roads. */
	TArray<int32> IslandOf;

	/** The islands' cells, `Max` one past the last. THE FIRST IS WHERE THE PLAYER ARRIVES and the last has the stairs. */
	TArray<FIntRect> Islands;

	TArray<FCataclysmIslandRoad> Roads;
	TArray<FCataclysmIslandShortCut> ShortCuts;

	/** Every solid thing, in the order it was put up. */
	TArray<FCataclysmIslandThing> Things;

	ECataclysmIslandOutline Outline = ECataclysmIslandOutline::Chain;

	/** The island with the furnace, the cages and the anvil. Never the first. */
	int32 Yard = INDEX_NONE;

	/**
	 * Whether this is the last floor of its dungeon, whose stairs end it. The generator copies it from the request; it
	 * changes no cell. Only there does the fallen statue lie in the lava: `FCataclysmIslandMaker::StatueShoreOf`.
	 */
	bool bLastFloor = false;

	bool IsEmpty() const
	{
		return Cells.IsEmpty();
	}

	/** Whether a cell is walked on. */
	static bool IsOpen(ECataclysmIslandCell Cell)
	{
		return Cell == ECataclysmIslandCell::Rock || Cell == ECataclysmIslandCell::Cobble || Cell == ECataclysmIslandCell::Road;
	}

	/** Whether nothing stands there: bodies stop at its edge, shots and leaps pass over it. */
	static bool IsDrop(ECataclysmIslandCell Cell)
	{
		return Cell == ECataclysmIslandCell::Lava;
	}

	/** Whether what stands there is never higher than `ACataclysmOpenGround::LowCm`. */
	static bool IsLow(ECataclysmIslandCell Cell)
	{
		return Cell == ECataclysmIslandCell::Anvil || Cell == ECataclysmIslandCell::Spikes || Cell == ECataclysmIslandCell::Well
			|| Cell == ECataclysmIslandCell::Cart || Cell == ECataclysmIslandCell::Rubble;
	}
};

struct FCataclysmFloorPlan;

/** Makes a floor of lava islands from a seed. */
class CATACLYSM_API FCataclysmIslandMaker
{
public:
	/** Islands on a floor, few large ones or more small ones: 850 cells need seven to nine of them. */
	static constexpr int32 LeastIslands = 7;
	static constexpr int32 MostIslands = 9;

	/** An island's length and breadth in cells, without what juts out toward a short cut: 16 to 64 metres. */
	static constexpr int32 LeastSide = 4;
	static constexpr int32 MostSide = 16;

	/** On every floor the largest island has at least this many tenths of the smallest one's cells. */
	static constexpr int32 LeastTenthsLargestToSmallest = 25;

	/**
	 * FROM THREE PLACES IN FOUR LAVA IS IN SIGHT: from the middle of a cell to the middle of one of lava at most two cells,
	 * 8 metres, which is what the camera shows to each side of the player. `LeastHundredthsInSightOfLava` is what a floor
	 * must keep and `WantedHundredths...` what the pools are laid for, because what is stood on it afterwards changes the share.
	 */
	static constexpr int32 SightOfLava = 2;
	static constexpr int32 LeastHundredthsInSightOfLava = 75;
	static constexpr int32 WantedHundredthsInSightOfLava = 77;

	/** A pool of lava within an island: from 2 by 2 to 3 by 4 cells, with ground this wide all round it. */
	static constexpr int32 LeastPoolSide = 2;
	static constexpr int32 MostPoolSide = 4;
	static constexpr int32 GroundRoundAPool = 2;

	/** Of three islands that follow each other by roads, the middles lie this far off one line, along X and along Y. */
	static constexpr int32 LeastOffTheLine = 3;

	/**
	 * The most cells from one corner of the grid to the other, as in a town: three rules need a creature that notices from
	 * 10 m, times 30, to see across a whole floor. 300 m, which is 75 cells.
	 */
	static constexpr int32 MostDiagonalCells = 75;

	/** A road: 8 or 12 metres wide, and 12 to 32 from shore to shore. */
	static constexpr int32 LeastRoadWide = 2;
	static constexpr int32 MostRoadWide = 3;
	static constexpr int32 LeastRoadLong = 3;
	static constexpr int32 MostRoadLong = 8;

	/** Lava between the two shores of a short cut: 8 or 12 metres. Nowhere is less between two islands. */
	static constexpr int32 LeastGap = 2;
	static constexpr int32 MostGap = 3;

	/** How wide a shore is at a short cut, and the most it juts out to come near the other. */
	static constexpr int32 SpurWide = 3;
	static constexpr int32 MostSpur = 4;

	static constexpr int32 LeastShortCuts = 2;
	static constexpr int32 MostShortCuts = 3;

	/** Two shores are a short cut only where the walk round is this long: 80 metres. */
	static constexpr int32 LeastStepsRound = 20;

	/** The least and the most cells one can walk on, beside today's 969 of a carved floor. */
	static constexpr int32 LeastGroundCells = 850;
	static constexpr int32 MostGroundCells = 1050;

	/** The walk to the stairs, in cells: 200 to 320 metres. */
	static constexpr int32 LeastStepsToTheStairs = 50;
	static constexpr int32 MostStepsToTheStairs = 80;

	/** And at least this share, in tenths, of the longest walk on the floor. */
	static constexpr int32 LeastTenthsOfLongestWalk = 7;

	/** What is left of the player's own land: this many burnt houses on a dungeon's first floor, one fewer on each after it. */
	static constexpr int32 HousesOnTheFirstFloor = 3;

	/** How often a floor is tried again before it is given up. */
	static constexpr int32 MostAttempts = 1000;

	/** Which outline a floor of a dungeon has. */
	static ECataclysmIslandOutline OutlineOf(int32 DungeonSeed, int32 FloorNumber);

	/**
	 * Fills `OutPlan` with a floor of islands: its size, its cells, its ends, its boss room when `bBossRoom`, and
	 * `Islands`. False when no attempt gave one that keeps every rule, and then `OutPlan` holds none.
	 */
	static bool Make(FCataclysmFloorPlan& OutPlan, int32 DungeonSeed, int32 FloorNumber, bool bBossRoom);

	/** The lava the fallen statue needs before its shore, in cells: so far ahead, and so far to each side. */
	static constexpr int32 StatueAhead = 2;
	static constexpr int32 StatueAside = 1;

	/** From the way to the stairs to the statue's shore: at most so many cells back and ahead, and so many to a side. */
	static constexpr int32 MostStatueAhead = 1;
	static constexpr int32 MostStatueAside = 2;

	/**
	 * The shore cell of the last island before which the fallen statue lies in the lava, on a dungeon's last floor; (-1, -1)
	 * where no shore has room, and on every other floor. THE CAMERA LOOKS ALONG +X, so the statue lies on that side of the
	 * shore: all of `StatueAhead` by the cells to each side is lava, so nothing one can walk on is under it or hidden behind
	 * it, no road runs beside it and no short cut leads over it. Of such shores it is the one nearest to a shortest way to
	 * the stairs. No random number is asked, so nothing else on the floor moves.
	 */
	static FIntPoint StatueShoreOf(const FCataclysmFloorPlan& Plan);
};
