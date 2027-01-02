// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorPlan.h"

/**
 * WHERE DEATH'S BOSS STANDS TO BE FILMED, by both of its films (its body's, and its fights' in the lair). Where the floor puts it
 * is a corner behind two walls, and a camera on any side but one then films a wall: the engine's first run with its body, 2027-01-01.
 * THE MIDDLE OF THE WIDEST OPEN FLOOR: the cell farthest from every wall and pillar, and of those the one nearest their middle.
 * False for a floor with no open cell.
 */
inline bool CataclysmAbominationFilmsPlace(const ACataclysmDungeonFloor& Floor, FVector& OutWhere, int32& OutCellsToAWall)
{
	const FCataclysmFloorPlan& Plan = Floor.GetPlan();
	const TArray<int32> Rim = CataclysmFloorRimDistances(Plan);
	OutCellsToAWall = INDEX_NONE;
	for (const int32 Cells : Rim)
	{
		OutCellsToAWall = FMath::Max(OutCellsToAWall, Cells);
	}
	if (OutCellsToAWall < 0)
	{
		return false;
	}
	FVector2D Middle = FVector2D::ZeroVector;
	int32 Count = 0;
	for (int32 Index = 0; Index < Rim.Num(); ++Index)
	{
		if (Rim[Index] == OutCellsToAWall)
		{
			Middle += FVector2D(Plan.CellAt(Index));
			++Count;
		}
	}
	Middle /= Count;
	int32 Best = INDEX_NONE;
	for (int32 Index = 0; Index < Rim.Num(); ++Index)
	{
		if (Rim[Index] == OutCellsToAWall
			&& (Best == INDEX_NONE || FVector2D::DistSquared(FVector2D(Plan.CellAt(Index)), Middle) < FVector2D::DistSquared(FVector2D(Plan.CellAt(Best)), Middle)))
		{
			Best = Index;
		}
	}
	OutWhere = Floor.WorldOfCell(Plan.CellAt(Best));
	return true;
}
