// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFloorWay.h"

#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorPlan.h"

namespace
{
	/** How far from the middle of a cell a way must be clear, in cells. */
	constexpr double FloorWayClearCells = 0.6;

	/** A part of a way is looked at every so many centimetres. */
	constexpr float FloorWayLookEveryCm = 100.0f;

	/** Whether the four cells that meet at the corner after `Corner` are open. */
	bool FloorWayCornerOpen(const FCataclysmFloorPlan& Plan, FIntPoint Corner)
	{
		return Plan.IsFloor(Corner) && Plan.IsFloor(Corner + FIntPoint(1, 0)) && Plan.IsFloor(Corner + FIntPoint(0, 1))
			&& Plan.IsFloor(Corner + FIntPoint(1, 1));
	}

	/** The four corners round a cell, as steps from it: a corner is named by the cell before it. */
	const FIntPoint FloorWayCornersOfACell[4] = {FIntPoint(0, 0), FIntPoint(-1, 0), FIntPoint(0, -1), FIntPoint(-1, -1)};

	/** `Plan`'s open corners as a plan of their own: a corner is walkable there when it is open. */
	FCataclysmFloorPlan FloorWayOpenCorners(const FCataclysmFloorPlan& Plan)
	{
		FCataclysmFloorPlan Out;
		Out.Reset(Plan.Width, Plan.Height);
		for (int32 Index = 0; Index < Out.Cells.Num(); ++Index)
		{
			if (FloorWayCornerOpen(Plan, Out.CellAt(Index)))
			{
				Out.Carve(Out.CellAt(Index));
			}
		}
		return Out;
	}

	bool FloorWayClearAt(const FCataclysmFloorPlan& Plan, const FVector2D& Point)
	{
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			for (int32 X = -1; X <= 1; ++X)
			{
				if (!Plan.IsFloor(FIntPoint(FMath::RoundToInt(Point.X + X * FloorWayClearCells),
											FMath::RoundToInt(Point.Y + Y * FloorWayClearCells))))
				{
					return false;
				}
			}
		}
		return true;
	}

	bool FloorWayClearBetween(const FCataclysmFloorPlan& Plan, const FVector2D& From, const FVector2D& To)
	{
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(FVector2D::Distance(From, To) * 4.0));
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			if (!FloorWayClearAt(Plan, FMath::Lerp(From, To, static_cast<double>(Step) / Steps)))
			{
				return false;
			}
		}
		return true;
	}
}

TArray<FVector2D> FCataclysmFloorWay::ToTheExit(const FCataclysmFloorPlan& Plan, FIntPoint From)
{
	TArray<FVector2D> Out;
	if (!Plan.IsFloor(From) || !Plan.IsFloor(Plan.Exit))
	{
		return Out;
	}

	// THE SHORTEST WAY OVER THE OPEN CORNERS, in eight directions, searched from the way out.
	struct FReached
	{
		float Cost = 0.0f;
		int32 Index = INDEX_NONE;
		bool operator<(const FReached& Other) const { return Cost < Other.Cost; }
	};
	TArray<float> Cost;
	TArray<int32> Next;
	Cost.Init(TNumericLimits<float>::Max(), Plan.Cells.Num());
	Next.Init(INDEX_NONE, Plan.Cells.Num());
	TArray<FReached> Heap;
	for (const FIntPoint& Around : FloorWayCornersOfACell)
	{
		const FIntPoint Corner = Plan.Exit + Around;
		if (FloorWayCornerOpen(Plan, Corner))
		{
			Cost[Plan.IndexOf(Corner)] = 0.0f;
			Heap.HeapPush({0.0f, Plan.IndexOf(Corner)});
		}
	}
	while (!Heap.IsEmpty())
	{
		FReached Now;
		Heap.HeapPop(Now);
		if (Now.Cost > Cost[Now.Index])
		{
			continue;
		}
		const FIntPoint Here = Plan.CellAt(Now.Index);
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			for (int32 X = -1; X <= 1; ++X)
			{
				const FIntPoint There = Here + FIntPoint(X, Y);
				if ((X == 0 && Y == 0) || !FloorWayCornerOpen(Plan, There)
					|| (X != 0 && Y != 0
						&& (!FloorWayCornerOpen(Plan, Here + FIntPoint(X, 0))
							|| !FloorWayCornerOpen(Plan, Here + FIntPoint(0, Y)))))
				{
					continue;
				}
				const int32 Index = Plan.IndexOf(There);
				const float Through = Now.Cost + (X != 0 && Y != 0 ? UE_SQRT_2 : 1.0f);
				if (Through < Cost[Index])
				{
					Cost[Index] = Through;
					Next[Index] = Now.Index;
					Heap.HeapPush({Through, Index});
				}
			}
		}
	}

	int32 At = INDEX_NONE;
	for (const FIntPoint& Around : FloorWayCornersOfACell)
	{
		const FIntPoint Corner = From + Around;
		if (FloorWayCornerOpen(Plan, Corner)
			&& Cost[Plan.IndexOf(Corner)] < (At == INDEX_NONE ? TNumericLimits<float>::Max() : Cost[At]))
		{
			At = Plan.IndexOf(Corner);
		}
	}

	if (At == INDEX_NONE)
	{
		// NO WAY TWO CELLS WIDE: from cell to cell, along the shortest walk.
		const TArray<int32> Left = CataclysmFloorDistancesFrom(Plan, Plan.Exit);
		FIntPoint Here = From;
		if (Left[Plan.IndexOf(Here)] == INDEX_NONE)
		{
			return Out;
		}
		Out.Add(FVector2D(Here));
		while (Here != Plan.Exit)
		{
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				if (Plan.IsFloor(Here + Step) && Left[Plan.IndexOf(Here + Step)] == Left[Plan.IndexOf(Here)] - 1)
				{
					Here += Step;
					break;
				}
			}
			Out.Add(FVector2D(Here));
		}
		return Out;
	}

	TArray<FVector2D> Corners;
	for (; At != INDEX_NONE; At = Next[At])
	{
		Corners.Add(FVector2D(Plan.CellAt(At)) + FVector2D(0.5, 0.5));
	}

	// AND STRAIGHT ACROSS OPEN GROUND: from each point to the last one it has a clear way to.
	Out.Add(Corners[0]);
	for (int32 Here = 0; Here < Corners.Num() - 1;)
	{
		int32 Far = Here + 1;
		while (Far + 1 < Corners.Num() && FloorWayClearBetween(Plan, Corners[Here], Corners[Far + 1]))
		{
			++Far;
		}
		Out.Add(Corners[Far]);
		Here = Far;
	}
	Out.Add(FVector2D(Plan.Exit));
	return Out;
}

bool FCataclysmFloorWay::StaysWide(const FCataclysmFloorPlan& Before, const FCataclysmFloorPlan& After)
{
	// WHICH OPEN CORNERS LEAD TO THE EXIT, from any of the four round it, as `ToTheExit` searches.
	const auto LeadThere = [&Before](const FCataclysmFloorPlan& Open)
	{
		TArray<bool> Out;
		Out.Init(false, Open.Cells.Num());
		for (const FIntPoint& Around : FloorWayCornersOfACell)
		{
			const FIntPoint Corner = Before.Exit + Around;
			if (Open.IsFloor(Corner) && !Out[Open.IndexOf(Corner)])
			{
				const TArray<int32> Steps = CataclysmFloorDistancesFrom(Open, Corner);
				for (int32 Index = 0; Index < Out.Num(); ++Index)
				{
					Out[Index] |= Steps[Index] != INDEX_NONE;
				}
			}
		}
		return Out;
	};
	const auto AtTheEntrance = [&Before](const TArray<bool>& Leads)
	{
		for (const FIntPoint& Around : FloorWayCornersOfACell)
		{
			const int32 Index = Before.IndexOf(Before.Entrance + Around);
			if (Index != INDEX_NONE && Leads[Index])
			{
				return true;
			}
		}
		return false;
	};
	const FCataclysmFloorPlan Open = FloorWayOpenCorners(After);
	const TArray<bool> Led = LeadThere(FloorWayOpenCorners(Before));
	const TArray<bool> Leads = LeadThere(Open);

	// WHAT IS CLOSED ITSELF IS NOT MISSED, only a corner that is still open and leads there no longer. NOR MAY THE PLACE
	// WHERE THE PLAYER ARRIVES BE LOST, for a wagon begins there.
	for (int32 Index = 0; Index < Led.Num(); ++Index)
	{
		if (Led[Index] && !Leads[Index] && Open.Cells[Index] == ECataclysmFloorCell::Floor)
		{
			return false;
		}
	}
	return Leads.Contains(true) == Led.Contains(true) && AtTheEntrance(Leads) == AtTheEntrance(Led);
}

void FCataclysmFloorWay::Set(const TArray<FVector>& InPoints, const TSet<FIntPoint>& InMayBeShut,
							 const ACataclysmDungeonFloor* InFloor)
{
	Floor = InFloor;
	MayBeShut = InMayBeShut;
	Points = InPoints;
	Along.Reset();
	Length = 0.0f;
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		Length += Index > 0 ? static_cast<float>(FVector::Dist2D(Points[Index - 1], Points[Index])) : 0.0f;
		Along.Add(Length);
	}
}

FVector FCataclysmFloorWay::At(float AlongCm) const
{
	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		if (AlongCm <= Along[Index])
		{
			const float Leg = Along[Index] - Along[Index - 1];
			return Leg > 0.0f
				? FMath::Lerp(Points[Index - 1], Points[Index], FMath::Max(0.0f, AlongCm - Along[Index - 1]) / Leg)
				: Points[Index];
		}
	}
	return Points.IsEmpty() ? FVector::ZeroVector : Points.Last();
}

float FCataclysmFloorWay::NearestCm(const FVector& Where, float FromCm) const
{
	if (Points.IsEmpty())
	{
		return TNumericLimits<float>::Max();
	}
	const FVector Flat(Where.X, Where.Y, 0.0);
	FVector Before = At(FromCm) * FVector(1.0, 1.0, 0.0);
	double Nearest = FVector::Dist2D(Before, Flat);
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		if (Along[Index] > FromCm)
		{
			const FVector Next(Points[Index].X, Points[Index].Y, 0.0);
			Nearest = FMath::Min(Nearest, FMath::PointDistToSegment(Flat, Before, Next));
			Before = Next;
		}
	}
	return static_cast<float>(Nearest);
}

void FCataclysmFloorWay::AddCellsAt(float AlongCm, TSet<FIntPoint>& Out) const
{
	if (!Floor.IsValid())
	{
		return;
	}
	const FVector2D Middle = Floor->CellPositionOfWorld(At(AlongCm));
	for (int32 Y = -1; Y <= 1; ++Y)
	{
		for (int32 X = -1; X <= 1; ++X)
		{
			Out.Add(FIntPoint(FMath::RoundToInt(Middle.X + X * FloorWayClearCells),
							  FMath::RoundToInt(Middle.Y + Y * FloorWayClearCells)));
		}
	}
}

TSet<FIntPoint> FCataclysmFloorWay::CellsBetween(float FromCm, float ToCm) const
{
	TSet<FIntPoint> Cells;
	const float To = FMath::Min(ToCm, Length);
	for (float Here = FMath::Max(0.0f, FromCm); Here < To; Here += FloorWayLookEveryCm)
	{
		AddCellsAt(Here, Cells);
	}
	AddCellsAt(To, Cells);
	return Cells;
}

bool FCataclysmFloorWay::IsShutBetween(float FromCm, float ToCm) const
{
	if (MayBeShut.IsEmpty() || !Floor.IsValid())
	{
		return false;
	}
	for (const FIntPoint& Cell : CellsBetween(FromCm, ToCm))
	{
		if (MayBeShut.Contains(Cell) && !Floor->GetPlan().IsFloor(Cell))
		{
			return true;
		}
	}
	return false;
}
