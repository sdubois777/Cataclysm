// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Empire/CataclysmDungeonKind.h"

/**
 * War's battlefield: what stands on each cell of a floor carved as `ECataclysmFloorLayout::WarField`.
 *
 * WHAT IT IS. A field of mud before a city, with four or five trenches right across it, three ways over each, gun pits, a
 * camp, rows of stakes, a palisade round it and the plain below its far end. The owner chose it on 2026-12-23 from three
 * pictures ("Yes, build it"). `docs/DECISIONS.md` has the rules.
 *
 * THE FIELD RUNS ALONG +X, which is up the screen: the camera never turns and looks along +X. The player arrives at the
 * bottom, the trenches lie across the picture, and the stairs and the city are at the top.
 *
 * BESIDE THE PLAN'S CELLS AND NOT INSTEAD OF THEM, as `FCataclysmTownPlan` is: `FCataclysmFloorPlan::Cells` says where one
 * can walk, and this says what a cell that cannot be walked on IS. A trench and the plain below stop bodies at their edge
 * and let shots and leaps pass; everything else is solid.
 */

/** What one cell of the field is. `Mud`, `Boards` and `Filled` are walked on; nothing else is. */
enum class ECataclysmFieldCell : uint8
{
	/** Past the brow: the plain far below. */
	Plain,
	Mud,
	/** A way over a trench: boards on logs. */
	Boards,
	/** A way over a trench: filled up with earth. */
	Filled,
	Trench,
	Stakes,
	/** Under a gun pit. `FCataclysmFieldPlan::Pits` lists them. */
	Pit,
	/** Under a tent or a stack of stores. `FCataclysmFieldPlan::Tents` lists them. */
	Tent,
	Palisade,
};

/** One trench, right across the field and one cell wide. */
struct FCataclysmFieldTrench
{
	/** Its cells' X. */
	int32 X = 0;

	/** The first of the two cells of each way over it, by Y, from the smallest. */
	int32 Ways[3] = {0, 0, 0};

	/** Its ways, or none: the trench before the Siege Commander's hill has no way over it (`Ways` all INDEX_NONE there). */
	TConstArrayView<int32> WaysOver() const { return Ways[0] == INDEX_NONE ? TConstArrayView<int32>() : TConstArrayView<int32>(Ways); }
};

/** What a War field has beside its cells. Empty on every other floor. */
struct CATACLYSM_API FCataclysmFieldPlan
{
	/** What each cell is, indexed as `FCataclysmFloorPlan::Cells`. */
	TArray<ECataclysmFieldCell> Cells;

	/**
	 * Whether it is the Siege Commander's own field (`FCataclysmCommandersField`): open ground with nothing on it but the
	 * flags along its three strips, and behind its one trench, where nobody walks, his hill and the great weapon.
	 */
	bool bCommanders = false;

	/** From the player's arrival to the city. */
	TArray<FCataclysmFieldTrench> Trenches;

	/** The ground between the trenches, from the arrival to the city: one more than there are trenches. */
	TArray<FIntRect> Strips;

	/**
	 * The gun pits, `Max` one past the last cell. A LIST, because War's siege floors mark each on the floor map and have
	 * the player clear them one by one.
	 */
	TArray<FIntRect> Pits;

	/** The camp's tents and stores. */
	TArray<FIntRect> Tents;

	/** Open ground of 5 by 5 cells kept free, one in a strip, for a squad. */
	TArray<FIntRect> Squads;

	/** The filled way the great sword lies over, or none. */
	FIntRect Sword = FIntRect(0, 0, 0, 0);

	/** The most steps from a cell before a trench to the cell straight behind it. */
	int32 LongestWayRound = 0;

	/**
	 * What War's siege asks on this floor, or nothing. ON A WEAPONS' FLOOR THE PITS ARE WALKED ON: `FCataclysmFloorPlan::Cells`
	 * has them as ground, while `Cells` here still says `Pit`.
	 */
	ECataclysmSiegePart Siege = ECataclysmSiegePart::None;

	bool IsEmpty() const
	{
		return Cells.IsEmpty();
	}

	bool HasSword() const
	{
		return Sword.Area() > 0;
	}

	/** Whether a cell is walked on. */
	static bool IsOpen(ECataclysmFieldCell Cell)
	{
		return Cell == ECataclysmFieldCell::Mud || Cell == ECataclysmFieldCell::Boards || Cell == ECataclysmFieldCell::Filled;
	}

	/** Whether nothing stands there: bodies stop at its edge, shots and leaps pass over it. */
	static bool IsDrop(ECataclysmFieldCell Cell)
	{
		return Cell == ECataclysmFieldCell::Trench || Cell == ECataclysmFieldCell::Plain;
	}
};

struct FCataclysmFloorPlan;

/** Makes a War field from a seed. */
class CATACLYSM_API FCataclysmFieldMaker
{
public:
	/** The field in cells, without the ring round it: 160 by 104 metres. */
	static constexpr int32 Length = 40;
	static constexpr int32 Across = 26;

	static constexpr int32 LeastTrenches = 4;
	static constexpr int32 MostTrenches = 5;

	/** How deep a strip of ground between two trenches is, in cells, and the last one, where a boss stands. */
	static constexpr int32 LeastStrip = 5;
	static constexpr int32 MostStrip = 8;
	static constexpr int32 LeastLastStrip = 7;

	/** Ways over a trench: how many, how wide, and the most from one to the next: 40 metres from middle to middle. */
	static constexpr int32 Ways = 3;
	static constexpr int32 WayWide = 2;
	static constexpr int32 MostBetweenWays = 10;

	/** No way stands straight behind one of the trench before it: at least this many cells to the side. */
	static constexpr int32 LeastShift = 3;

	static constexpr int32 GunPits = 4;
	static constexpr int32 PitSide = 3;
	static constexpr int32 MostPitsInAStrip = 2;

	static constexpr int32 LeastTents = 2;
	static constexpr int32 MostTents = 3;
	static constexpr int32 TentSide = 2;

	/** The most cells from the camp's first tent to another. */
	static constexpr int32 CampReach = 8;

	static constexpr int32 SquadSide = 5;

	/** The least gap in a row of stakes, and the most rows in a strip. */
	static constexpr int32 StakesGap = 2;
	static constexpr int32 MostRowsOfStakes = 2;

	/** The least and the most cells one can walk on, beside today's 969 of a carved floor. */
	static constexpr int32 LeastGroundCells = 850;
	static constexpr int32 MostGroundCells = 1000;

	/** The most steps round a trench to the cell straight behind it: 48 metres. */
	static constexpr int32 MostStepsRoundATrench = 12;

	/**
	 * The walk to the stairs, in cells: 220 to 420 metres. THREE WAYS OVER EVERY TRENCH KEEP IT SHORT: one of them nearly
	 * always leads on, so the walk is little more than the field's length and its breadth together.
	 */
	static constexpr int32 LeastStepsToTheStairs = 55;
	static constexpr int32 MostStepsToTheStairs = 105;

	/** And at least this share, in tenths, of the longest walk on the floor. */
	static constexpr int32 LeastTenthsOfLongestWalk = 7;

	/** How often a field is tried again before the floor is given up. */
	static constexpr int32 MostAttempts = 400;

	/**
	 * Fills `OutPlan` with a field: its size, its cells, its ends, its boss room when `bBossRoom`, and `Field`. False when
	 * no attempt gave a field that keeps every rule, and then `OutPlan` holds none.
	 */
	static bool Make(FCataclysmFloorPlan& OutPlan, int32 DungeonSeed, int32 FloorNumber, bool bBossRoom);
};
