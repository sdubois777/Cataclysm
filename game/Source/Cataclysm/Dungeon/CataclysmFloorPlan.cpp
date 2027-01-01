// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFloorPlan.h"

namespace
{
	/**
	 * The four orthogonal steps.
	 *
	 * NAMED FOR THIS FILE AND NOT SHARED. Unreal merges a module's `.cpp` files
	 * into one translation unit, so two files defining the same helper in an
	 * anonymous namespace collide -- and only once both are committed, because
	 * UnrealBuildTool keeps modified files out of the merged unit. That is what
	 * `tools/tests/test_no_two_files_share_an_anonymous_helper.py` guards.
	 */
	const FIntPoint CataclysmFloorPlanSteps[4] = {
		FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)
	};
}

void FCataclysmFloorPlan::Reset(int32 InWidth, int32 InHeight)
{
	Width = FMath::Max(0, InWidth);
	Height = FMath::Max(0, InHeight);
	Cells.Reset();
	Cells.Init(ECataclysmFloorCell::Solid, Width * Height);
	Entrance = FIntPoint(-1, -1);
	Exit = FIntPoint(-1, -1);
	BossRoom = FIntRect(0, 0, 0, 0);
	BossSpot = FIntPoint(-1, -1);
	PillarSpots.Reset();
	Town = FCataclysmTownPlan();
	TakenCells.Reset();
	BarredCells.Reset();
	ColumnFeetCm.Reset();
	Field = FCataclysmFieldPlan();
	FieldStands.Reset();
	Islands = FCataclysmIslandPlan();
	Village = FCataclysmVillagePlan();
}

bool FCataclysmFloorPlan::HasASolidOn(FIntPoint Cell) const
{
	const int32 Index = IndexOf(Cell);
	if (!HasOpenEdge() || IsFloor(Cell))
	{
		return false;
	}
	if (Index == INDEX_NONE)
	{
		// OUTSIDE THE GRID lies the depth round a town and the lava round the islands. Round a War field it lies past the far end only: elsewhere the palisade closes the
		// land behind it.
		return Layout == ECataclysmFloorLayout::WarField && Cell.X < Width;
	}
	return (Town.Cells.IsValidIndex(Index) && Town.Cells[Index] != ECataclysmTownCell::Depth)
		|| (Field.Cells.IsValidIndex(Index) && !FCataclysmFieldPlan::IsDrop(Field.Cells[Index]))
		|| (Islands.Cells.IsValidIndex(Index) && !FCataclysmIslandPlan::IsDrop(Islands.Cells[Index]))
		|| (Village.Cells.IsValidIndex(Index) && !FCataclysmVillagePlan::IsDrop(Village.Cells[Index]));
}

int32 FCataclysmFloorPlan::FloorCount() const
{
	int32 Count = 0;
	for (const ECataclysmFloorCell Cell : Cells)
	{
		Count += (Cell == ECataclysmFloorCell::Floor) ? 1 : 0;
	}
	return Count;
}

int32 FCataclysmFloorPlan::OrthogonalNeighbours(FIntPoint Cell) const
{
	int32 Count = 0;
	for (const FIntPoint& Step : CataclysmFloorPlanSteps)
	{
		Count += IsFloor(Cell + Step) ? 1 : 0;
	}
	return Count;
}

bool CataclysmFloorCanBlock(const FCataclysmFloorPlan& Plan, const TArray<FIntPoint>& Cells, FIntPoint From,
							const TSet<FIntPoint>& Held, const TArray<FIntPoint>& TreatedAsOpen)
{
	if (Cells.IsEmpty() || !Plan.IsFloor(From))
	{
		return false;
	}
	FCataclysmFloorPlan Closed = Plan;

	// A BARRIER THAT WILL OPEN IS WALKABLE FOR THE STRANDING QUESTION. Only on the copy: the refusals in the loop below
	// read `Plan`, so a barrier's own cell, Solid in the plan, is still refused as rock.
	for (const FIntPoint& Open : TreatedAsOpen)
	{
		Closed.Carve(Open);
	}
	for (const FIntPoint& Cell : Cells)
	{
		if (!Plan.IsFloor(Cell) || Cell == Plan.Entrance || Cell == Plan.Exit || Cell == From || Held.Contains(Cell))
		{
			return false;
		}
		Closed.Cells[Closed.IndexOf(Cell)] = ECataclysmFloorCell::Solid;
	}

	// EVERY WALKABLE CELL LEFT, REACHED FROM WHERE THE PLAYER STANDS.
	const TArray<int32> Distance = CataclysmFloorDistancesFrom(Closed, From);
	for (int32 Index = 0; Index < Closed.Cells.Num(); ++Index)
	{
		if (Closed.Cells[Index] == ECataclysmFloorCell::Floor && Distance[Index] == INDEX_NONE)
		{
			return false;
		}
	}
	return true;
}

int32 CataclysmFloorAreaCount(const FCataclysmFloorPlan& Plan)
{
	// ONE FLOOD FILL FOR EACH AREA, started at the first walkable cell not yet seen, row by row.
	TArray<bool> Seen;
	Seen.Init(false, Plan.Cells.Num());
	TArray<int32> Queue;
	Queue.Reserve(Plan.Cells.Num());

	int32 Areas = 0;
	for (int32 First = 0; First < Plan.Cells.Num(); ++First)
	{
		if (Seen[First] || Plan.Cells[First] != ECataclysmFloorCell::Floor)
		{
			continue;
		}
		++Areas;
		Seen[First] = true;
		Queue.Reset();
		Queue.Add(First);
		for (int32 Taken = 0; Taken < Queue.Num(); ++Taken)
		{
			const FIntPoint Standing = Plan.CellAt(Queue[Taken]);
			for (const FIntPoint& Step : CataclysmFloorPlanSteps)
			{
				const int32 Beside = Plan.IndexOf(Standing + Step);
				if (Beside != INDEX_NONE && !Seen[Beside] && Plan.Cells[Beside] == ECataclysmFloorCell::Floor)
				{
					Seen[Beside] = true;
					Queue.Add(Beside);
				}
			}
		}
	}
	return Areas;
}

bool CataclysmFloorClosingSplitsAnArea(const FCataclysmFloorPlan& Plan, const TArray<FIntPoint>& Cells)
{
	FCataclysmFloorPlan Shut = Plan;
	for (const FIntPoint& Cell : Cells)
	{
		Shut.Fill(Cell);
	}
	return CataclysmFloorAreaCount(Shut) > CataclysmFloorAreaCount(Plan);
}

bool CataclysmFloorCanBlockBesideBarriers(const FCataclysmFloorPlan& Plan, const TArray<FIntPoint>& Cells,
										  FIntPoint From, const TSet<FIntPoint>& Held,
										  const TArray<FIntPoint>& ClosedBarriers)
{
	// NO BARRIER CLOSED: exactly the question asked before sections existed.
	if (ClosedBarriers.IsEmpty())
	{
		return CataclysmFloorCanBlock(Plan, Cells, From, Held);
	}

	// (a) NOTHING STRANDED WITH THE BARRIERS TREATED AS OPEN.
	if (!CataclysmFloorCanBlock(Plan, Cells, From, Held, ClosedBarriers))
	{
		return false;
	}

	// (b) AND NO AREA SPLIT WITH THE BARRIERS SHUT, which they are in `Plan`.
	return !CataclysmFloorClosingSplitsAnArea(Plan, Cells);
}

TArray<int32> CataclysmFloorDistancesFrom(const FCataclysmFloorPlan& Plan, FIntPoint Start)
{
	TArray<int32> Distance;
	Distance.Init(INDEX_NONE, Plan.Cells.Num());

	const int32 StartIndex = Plan.IndexOf(Start);
	if (StartIndex == INDEX_NONE || !Plan.IsFloor(Start))
	{
		return Distance;
	}

	// A plain breadth-first search. Every step costs one, so the first time a
	// cell is reached is the shortest way to it and it never needs revisiting.
	Distance[StartIndex] = 0;

	TArray<int32> Frontier;
	Frontier.Reserve(Plan.Cells.Num());
	Frontier.Add(StartIndex);

	for (int32 Read = 0; Read < Frontier.Num(); ++Read)
	{
		const int32 Index = Frontier[Read];
		const FIntPoint Here = Plan.CellAt(Index);
		const int32 Next = Distance[Index] + 1;

		for (const FIntPoint& Step : CataclysmFloorPlanSteps)
		{
			const FIntPoint There = Here + Step;
			const int32 ThereIndex = Plan.IndexOf(There);
			if (ThereIndex == INDEX_NONE || Distance[ThereIndex] != INDEX_NONE)
			{
				continue;
			}
			if (Plan.Cells[ThereIndex] != ECataclysmFloorCell::Floor)
			{
				continue;
			}
			Distance[ThereIndex] = Next;
			Frontier.Add(ThereIndex);
		}
	}

	return Distance;
}

TArray<int32> CataclysmFloorRimDistances(const FCataclysmFloorPlan& Plan)
{
	TArray<int32> Distance;
	Distance.Init(INDEX_NONE, Plan.Cells.Num());

	TArray<int32> Frontier;
	Frontier.Reserve(Plan.Cells.Num());

	// THE WHOLE RIM GOES INTO THE QUEUE FIRST, which is the only difference
	// between this and the single-source search above. A breadth-first search
	// started from many cells at once answers "how far is the nearest of them"
	// for every cell, in one sweep.
	//
	// A CELL IS ON THE RIM WHEN IT HAS FEWER THAN FOUR WALKABLE NEIGHBOURS.
	// `OrthogonalNeighbours` counts only the four that share an edge and answers
	// for a cell off the grid as though it were solid, so a walkable cell on the
	// very edge of the grid is on the rim without needing a separate case.
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		if (Plan.Cells[Index] != ECataclysmFloorCell::Floor)
		{
			continue;
		}

		if (Plan.OrthogonalNeighbours(Plan.CellAt(Index)) < 4)
		{
			Distance[Index] = 0;
			Frontier.Add(Index);
		}
	}

	for (int32 Read = 0; Read < Frontier.Num(); ++Read)
	{
		const int32 Index = Frontier[Read];
		const FIntPoint Here = Plan.CellAt(Index);
		const int32 Next = Distance[Index] + 1;

		for (const FIntPoint& Step : CataclysmFloorPlanSteps)
		{
			const FIntPoint There = Here + Step;
			const int32 ThereIndex = Plan.IndexOf(There);
			if (ThereIndex == INDEX_NONE || Distance[ThereIndex] != INDEX_NONE)
			{
				continue;
			}
			if (Plan.Cells[ThereIndex] != ECataclysmFloorCell::Floor)
			{
				continue;
			}
			Distance[ThereIndex] = Next;
			Frontier.Add(ThereIndex);
		}
	}

	return Distance;
}

FCataclysmFloorQuality CataclysmMeasureFloor(const FCataclysmFloorPlan& Plan)
{
	FCataclysmFloorQuality Quality;

	const int32 Total = Plan.Cells.Num();
	if (Total <= 0)
	{
		return Quality;
	}

	TArray<bool> Narrow;
	Narrow.Init(false, Total);

	for (int32 Index = 0; Index < Total; ++Index)
	{
		if (Plan.Cells[Index] != ECataclysmFloorCell::Floor)
		{
			continue;
		}
		++Quality.FloorCells;

		const int32 Neighbours = Plan.OrthogonalNeighbours(Plan.CellAt(Index));
		if (Neighbours <= 1)
		{
			++Quality.DeadEnds;
		}
		if (Neighbours <= 2)
		{
			++Quality.NarrowCells;
			Narrow[Index] = true;
		}
	}

	// The longest unbroken stretch of single-file floor: the largest group of
	// narrow cells that touch each other. See the field's comment for why this
	// is asked separately from the fraction above.
	{
		TArray<bool> Counted;
		Counted.Init(false, Total);
		TArray<int32> Frontier;

		for (int32 Start = 0; Start < Total; ++Start)
		{
			if (!Narrow[Start] || Counted[Start])
			{
				continue;
			}

			int32 Size = 0;
			Frontier.Reset();
			Frontier.Add(Start);
			Counted[Start] = true;

			for (int32 Read = 0; Read < Frontier.Num(); ++Read)
			{
				++Size;
				const FIntPoint Here = Plan.CellAt(Frontier[Read]);
				for (const FIntPoint& Step : CataclysmFloorPlanSteps)
				{
					const int32 ThereIndex = Plan.IndexOf(Here + Step);
					if (ThereIndex == INDEX_NONE || Counted[ThereIndex]
						|| !Narrow[ThereIndex])
					{
						continue;
					}
					Counted[ThereIndex] = true;
					Frontier.Add(ThereIndex);
				}
			}

			Quality.LongestNarrowRun = FMath::Max(Quality.LongestNarrowRun, Size);
		}
	}

	Quality.OpenFraction = static_cast<float>(Quality.FloorCells) / static_cast<float>(Total);
	Quality.NarrowFraction = (Quality.FloorCells > 0)
		? static_cast<float>(Quality.NarrowCells) / static_cast<float>(Quality.FloorCells)
		: 0.0f;

	// Reachability is measured from the entrance, because that is the only place
	// the player can start. A floor that is fully connected to itself but not to
	// the entrance is exactly as broken as one that is in pieces.
	if (!Plan.IsFloor(Plan.Entrance))
	{
		Quality.UnreachableCells = Quality.FloorCells;
		return Quality;
	}

	const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
	for (int32 Index = 0; Index < Total; ++Index)
	{
		if (Plan.Cells[Index] == ECataclysmFloorCell::Floor && Distance[Index] == INDEX_NONE)
		{
			++Quality.UnreachableCells;
		}
	}

	const int32 ExitIndex = Plan.IndexOf(Plan.Exit);
	if (ExitIndex != INDEX_NONE && Distance[ExitIndex] != INDEX_NONE)
	{
		Quality.bExitReachable = true;
		Quality.PathLength = Distance[ExitIndex];
	}

	return Quality;
}

const TCHAR* CataclysmFloorLayoutName(ECataclysmFloorLayout Layout)
{
	switch (Layout)
	{
	case ECataclysmFloorLayout::Halls:   return TEXT("Halls");
	case ECataclysmFloorLayout::Caverns: return TEXT("Caverns");
	case ECataclysmFloorLayout::Arena:   return TEXT("Arena");
	case ECataclysmFloorLayout::CataclysmBossRoom: return TEXT("CataclysmBossRoom");
	case ECataclysmFloorLayout::CataclysmGraveyard: return TEXT("CataclysmGraveyard");
	case ECataclysmFloorLayout::CataclysmColosseum: return TEXT("CataclysmColosseum");
	case ECataclysmFloorLayout::CataclysmNexusRoom: return TEXT("CataclysmNexusRoom");
	case ECataclysmFloorLayout::VoidTown: return TEXT("VoidTown");
	case ECataclysmFloorLayout::WarField: return TEXT("WarField");
	case ECataclysmFloorLayout::LavaIslands: return TEXT("LavaIslands");
	case ECataclysmFloorLayout::DeathVillage: return TEXT("DeathVillage");
	default:                            return TEXT("Unknown");
	}
}
