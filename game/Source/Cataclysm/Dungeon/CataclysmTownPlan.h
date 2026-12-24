// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * The Void's town: what stands on each cell of a floor carved as `ECataclysmFloorLayout::VoidTown`.
 *
 * WHAT IT IS. A piece of a town that floats in the depth: streets, a gate, a square with a fountain, a chapel with the
 * stairs in it, houses, and a torn edge past which there is no ground. The owner chose it on 2026-12-23 from three
 * pictures ("yes the void one looks incredible"), and asked to see how the pictures become floors made by chance.
 * `docs/DECISIONS.md` has the rules.
 *
 * BESIDE THE PLAN'S CELLS AND NOT INSTEAD OF THEM. `FCataclysmFloorPlan::Cells` still says where one can walk, and
 * everything that reads a floor reads that. This says what a cell that cannot be walked on IS, which the walls and the
 * edge are built from: a house stops a shot, and the depth does not.
 */

/** What one cell of a town is. `Street` and `Ground` are walked on; nothing else is. */
enum class ECataclysmTownCell : uint8
{
	/** Nothing: no ground. Bodies stop at its edge, shots pass over it. */
	Depth,
	Street,
	/** Ground inside a place: a square, a yard, the chapel's floor. */
	Ground,
	/** Under a house. `FCataclysmTownPlan::Houses` lists the houses. */
	House,
	Fountain,
	Wall,
	Tomb,
	/** Rubble: solid ground nobody stands on. */
	Ruin,
	Column,
};

/** What one block of a town is. */
enum class ECataclysmTownPlace : uint8
{
	Gate,
	Square,
	Yard,
	Garden,
	Row,
	/** Broken ground: an island with a bridge to each street. */
	Bridge,
	Houses,
	Chapel,
	Count,
};

/** Which shape a town has as a whole. Two floors that follow each other never share one. */
enum class ECataclysmTownOutline : uint8
{
	/** One piece with bites out of its sides. */
	Whole,
	/** Two pieces with a gap right across, joined by two or three bridges. */
	Torn,
	/** A ring round a hole, sometimes with an island in it. */
	Ring,
	/** Long and narrow. */
	Ridge,
	Count,
};

/** The chapel's shape. */
enum class ECataclysmTownChapel : uint8
{
	Square,
	/** Longer than wide, about 3 to 2. */
	Nave,
	/** The end across from the doorway is half a circle. */
	RoundEnd,
	Count,
};

/** One block of the town. */
struct FCataclysmTownBlock
{
	/** In cells, `Max` one past the last, BEFORE the ground was bent: for what stands beside what, not for a cell. */
	FIntRect Rect = FIntRect(0, 0, 0, 0);

	ECataclysmTownPlace Kind = ECataclysmTownPlace::Houses;

	/** Whether it can still be walked to, with room for a group in it. The depth may have taken a block. */
	bool bReached = false;
};

/** One house. */
struct FCataclysmTownHouse
{
	/** The cells it stands on, `Max` one past the last. */
	FIntRect Cells = FIntRect(0, 0, 0, 0);

	/** Whether it is a ruin rather than a whole house. */
	bool bBroken = false;

	/** How far it is turned, in whole degrees, at most 6 either way, so no row of houses is a ruler's line. */
	int32 TurnDegrees = 0;

	/** Its middle in centimetres from the grid's corner, moved by at most 60 cm from the middle of its cells. */
	FIntPoint MiddleCm = FIntPoint(0, 0);
};

/** What a town floor has beside its cells. Empty on every other floor. */
struct CATACLYSM_API FCataclysmTownPlan
{
	ECataclysmTownOutline Outline = ECataclysmTownOutline::Whole;
	ECataclysmTownChapel Chapel = ECataclysmTownChapel::Square;

	/** What each cell is, indexed as `FCataclysmFloorPlan::Cells`. */
	TArray<ECataclysmTownCell> Cells;

	/** Which block each cell belongs to, or `INDEX_NONE`. */
	TArray<int32> BlockOf;

	TArray<FCataclysmTownBlock> Blocks;
	TArray<FCataclysmTownHouse> Houses;

	/** The chapel's inside, `Max` one past the last. Its rounded end, if it has one, is `Wall` within it. */
	FIntRect ChapelRoom = FIntRect(0, 0, 0, 0);

	/** The middle cell of the chapel's doorway, which is three cells wide. */
	FIntPoint ChapelDoor = FIntPoint(-1, -1);

	/** The first of the fountain's 2 by 2 cells. */
	FIntPoint Fountain = FIntPoint(-1, -1);

	/** Ways round: pieces of nine or more closed cells that can be walked round. */
	int32 Loops = 0;

	bool IsEmpty() const
	{
		return Cells.IsEmpty();
	}

	/** How many blocks can still be walked to. */
	int32 PlacesReached() const;
};

struct FCataclysmFloorPlan;

/** Makes a town from a seed. */
class CATACLYSM_API FCataclysmTownMaker
{
public:
	/** The shortest side of a block, and the side past which a block is always divided. */
	static constexpr int32 LeastBlockSide = 7;
	static constexpr int32 MostBlockSide = 11;

	/** The most blocks a town is divided into. */
	static constexpr int32 MostBlocks = 22;

	/** The least and the most cells one can walk on. The middle of 200 towns is near today's 969 of a carved floor. */
	static constexpr int32 LeastGroundCells = 600;
	static constexpr int32 MostGroundCells = 1250;

	/** The grid's sides, by outline. A ridge's short side is its width across and 10 more. */
	static constexpr int32 LeastSide = 46;
	static constexpr int32 MostSide = 52;
	static constexpr int32 LeastRingSide = 50;
	static constexpr int32 MostRingSide = 53;
	static constexpr int32 LeastRidgeLength = 60;
	static constexpr int32 MostRidgeLength = 62;
	static constexpr int32 LeastRidgeAcross = 28;
	static constexpr int32 MostRidgeAcross = 30;
	static constexpr int32 RidgeMargin = 10;

	/**
	 * The most cells from one corner of a town's grid to the other. A FLOOR'S LONGEST SIDE IS LONGER THAN
	 * `FCataclysmFloorGenerator::MostFloorSide` IN A TOWN, and three rules need a creature that notices from 10 m, times
	 * 30, to see across a whole floor: 300 m, which is 75 cells.
	 */
	static constexpr int32 MostDiagonalCells = 75;

	/** How many places a town must still have when the depth has taken its share. */
	static constexpr int32 LeastPlaces(ECataclysmTownOutline Outline)
	{
		return Outline == ECataclysmTownOutline::Ridge ? 10 : 12;
	}

	/** Ways round: the least a town may have and the most. */
	static constexpr int32 LeastLoops = 2;
	static constexpr int32 MostLoops = 5;

	/** The walk to the stairs is at least this share, in tenths, of the longest walk on the floor. */
	static constexpr int32 LeastTenthsOfLongestWalk = 7;

	/** The longest walk to the stairs, in cells: 420 m, the longest of 200 floors of today's halls and caverns (2026-12-23). */
	static constexpr int32 MostStepsToTheStairs = 105;

	/** How often a town is tried again before the floor is given up, and how often with the chapel's shape held. */
	static constexpr int32 MostAttempts = 400;
	static constexpr int32 AttemptsForTheChapel = 40;

	/** The most a house is turned, in degrees, and moved, in centimetres. */
	static constexpr int32 MostTurnDegrees = 6;
	static constexpr int32 MostShiftCm = 60;

	/** The outline of a dungeon's floor: the first floor's is drawn from the seed and each later one takes the next. */
	static ECataclysmTownOutline OutlineOf(int32 DungeonSeed, int32 FloorNumber);

	/** The chapel's shape, going round in the same way. Another is taken when no block has room for it. */
	static ECataclysmTownChapel ChapelOf(int32 DungeonSeed, int32 FloorNumber);

	/**
	 * Fills `OutPlan` with a town: its size, its cells, its ends, its boss room when `bBossRoom`, and `Town`. False when
	 * no attempt gave a town that keeps every rule, and then `OutPlan` holds none.
	 */
	static bool Make(FCataclysmFloorPlan& OutPlan, int32 DungeonSeed, int32 FloorNumber, bool bBossRoom);
};

/** For a log line or a test's message. */
CATACLYSM_API const TCHAR* CataclysmTownOutlineName(ECataclysmTownOutline Outline);
