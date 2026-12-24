// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * What the makers of whole places (`FCataclysmTownMaker`, `FCataclysmFieldMaker`) ask of their cells while they make them.
 *
 * ON PLAIN CELLS AND NOT ON A FLOOR'S PLAN, because each maker has more kinds of cell than walkable and solid. How far
 * one cell is from another on a finished plan is `CataclysmFloorDistancesFrom`.
 */
struct CATACLYSM_API FCataclysmPlanChecks
{
	/**
	 * Which cells are in a square of 2 by 2 open cells that can be walked to by moving such a square one cell at a time
	 * from `Arrival`: no way over the others is 8 metres wide. When the squares at the arrival belong to pieces that touch
	 * only there, the largest piece is answered with.
	 *
	 * `Open` is `Width` times `Height` cells, row after row. ITS OUTERMOST CELLS MUST BE CLOSED, and `Arrival` is not one.
	 */
	static TArray<bool> ReachedTwoWide(const TArray<bool>& Open, int32 Width, int32 Height, FIntPoint Arrival);
};
