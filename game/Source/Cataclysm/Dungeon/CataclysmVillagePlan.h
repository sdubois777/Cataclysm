// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

struct FCataclysmVillageFile;

/**
 * Death's silent village: what each cell of a floor made as `ECataclysmFloorLayout::DeathVillage` is, beside the plan's cells and
 * not instead of them, as `FCataclysmIslandPlan` is for the lava islands.
 *
 * A FLOOR IS NOT CARVED HERE. It is one of the floors that `tools/bake_village_floor.py` made and checked, chosen by the dungeon's
 * seed and the floor's number and turned by a quarter, a half or three quarters (`FCataclysmVillageFile::ChoiceOf`). The file says
 * what each cell is to the rules, where the player arrives, where the stairs lie and where the last floor's boss is fought.
 *
 * THE NUMBERS ARE THE FILE'S (`FCataclysmVillageFile::ECell`): the baker writes them and this reads them.
 */
enum class ECataclysmVillageCell : uint8
{
	/** Not walked on, and a shot passes: the land outside the village, a garden, graves, the pond. */
	Outside = 0,
	Ground = 1,
	/** A house, a shed, the chapel, the makers' yard: it stops bodies and shots. */
	Solid = 2,
	/** Walked ground on whose middle something stands. No ground to the rules, so nothing is put there and nobody walks in. */
	Taken = 3,
	/** The same, but the only way leads through it: it stays ground, and no creature is put on it. */
	Barred = 4,
};

/** What the village has beside its cells. Empty on every other floor. */
struct CATACLYSM_API FCataclysmVillagePlan
{
	/** What each cell is, indexed as `FCataclysmFloorPlan::Cells`. */
	TArray<ECataclysmVillageCell> Cells;

	/** The baked floor's name in `FCataclysmVillageFile::Folder`, and by how many quarters it is turned: the world reads it again by these. */
	FString File;
	int32 Quarters = 0;

	bool IsEmpty() const
	{
		return Cells.IsEmpty();
	}

	/**
	 * Whether a thing stands in this cell of walked ground (a grave, a cart): bodies go round it, and no creature and no object of
	 * a modifier is placed on it. `Index` is the plan's own, row by row. False on every floor that is not a village.
	 */
	bool IsBarredAt(int32 Index) const
	{
		return Cells.IsValidIndex(Index) && Cells[Index] == ECataclysmVillageCell::Barred;
	}

	/** Whether a cell is walked on. */
	static bool IsOpen(ECataclysmVillageCell Cell)
	{
		return Cell == ECataclysmVillageCell::Ground || Cell == ECataclysmVillageCell::Barred;
	}

	/** Whether nothing stands there that stops a shot: bodies stop at its edge, shots and leaps pass over it. */
	static bool IsDrop(ECataclysmVillageCell Cell)
	{
		return Cell == ECataclysmVillageCell::Outside;
	}
};

struct FCataclysmFloorPlan;

/** Makes the game's plan of a floor of Death's village from a baked floor. */
class CATACLYSM_API FCataclysmVillageMaker
{
public:
	/**
	 * Fills `OutPlan` with the floor a dungeon's floor gets: its cells, its ends, its boss room when `bBossRoom`, and `Village`.
	 * False when there is no baked floor that can be played, and then `OutPlan` holds none: the generator carves halls instead,
	 * and the log says why.
	 */
	static bool Make(FCataclysmFloorPlan& OutPlan, int32 DungeonSeed, int32 FloorNumber, bool bBossRoom);

	/** The same from a floor already read and turned. `Name` is its file's name, `Seed` the plan's. */
	static bool MakeFrom(FCataclysmFloorPlan& OutPlan, const FCataclysmVillageFile& File, const FString& Name, int32 Seed, bool bBossRoom);
};
