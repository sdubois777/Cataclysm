// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Dungeon/CataclysmFieldStanding.h"

/** The half of `FCataclysmFieldStanding` that knows the pieces. Only `CataclysmFieldStanding.cpp` asks it. */
namespace CataclysmFieldStanding
{
	/** Every piece that serves as a group of this kind, as `CataclysmFieldPieces::All` counts them. None for a crater. */
	TArray<int32> PiecesOfKind(ECataclysmFieldGroup Kind);

	/** The cell before its way that the great sword's guard and hilt stand in. No cell of a floor without one. */
	FIntPoint CellOfTheSword(const FCataclysmFloorPlan& Plan);

	/** Where the general's table stands on a floor with a boss: at the brow, five cells beside the stairs. No cell of the floor elsewhere. */
	FIntPoint CellOfTheTable(const FCataclysmFloorPlan& Plan);

	/** Every piece of the floor, and every block that stops a body. */
	void SetThePiecesDown(const FCataclysmFloorPlan& Plan, FCataclysmFieldStanding& Made);
}
