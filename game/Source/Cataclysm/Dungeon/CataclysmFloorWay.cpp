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

namespace
{
/**
 * The shortest way from `From` to `Plan`'s exit over the corners that are open in `Open`. Empty when they do not lead there.
 * With `Prices`, one for each corner, a step onto a corner counts that many times and the cheapest way is found.
 */
TArray<FVector2D> FloorWayOverCorners(const FCataclysmFloorPlan& Plan, const FCataclysmFloorPlan& Open, FIntPoint From,
									  const TArray<float>* Prices = nullptr)
{
	// IN EIGHT DIRECTIONS, searched from the way out.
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
		if (Open.IsFloor(Corner))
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
				if ((X == 0 && Y == 0) || !Open.IsFloor(There)
					|| (X != 0 && Y != 0
						&& (!Open.IsFloor(Here + FIntPoint(X, 0)) || !Open.IsFloor(Here + FIntPoint(0, Y)))))
				{
					continue;
				}
				const int32 Index = Plan.IndexOf(There);
				const float Through = Now.Cost + (X != 0 && Y != 0 ? UE_SQRT_2 : 1.0f) * (Prices ? (*Prices)[Index] : 1.0f);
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
		if (Open.IsFloor(Corner)
			&& Cost[Plan.IndexOf(Corner)] < (At == INDEX_NONE ? TNumericLimits<float>::Max() : Cost[At]))
		{
			At = Plan.IndexOf(Corner);
		}
	}

	// THE START MAY BE CUT OFF: its cost is then still the largest there is, and there is no corner to begin with.
	TArray<FVector2D> Corners;
	for (; At != INDEX_NONE; At = Next[At])
	{
		Corners.Add(FVector2D(Plan.CellAt(At)) + FVector2D(0.5, 0.5));
	}
	return Corners;
}

/** `Corners` made straight across open ground, from each point to the last one it has a clear way to, and on to the exit. */
TArray<FVector2D> FloorWayMadeStraight(const FCataclysmFloorPlan& Plan, const TArray<FVector2D>& Corners)
{
	TArray<FVector2D> Out;
	if (Corners.IsEmpty())
	{
		return Out;
	}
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

/** The cells that are closed round a place of a way, two to each side of it, and how far apart those places are. */
constexpr int32 FloorWayClosedEachSide = 2;
constexpr double FloorWayCloseEvery = 4.0;

/** Nothing is closed within three cells of either end. */
constexpr int32 FloorWayFromAnEnd = FloorWayClosedEachSide + 3;

/** No more ways than this are searched for with a square closed on one floor, and by price. */
constexpr int32 FloorWayMostSearches = 80;
constexpr int32 FloorWayPriceRounds = 10;

/** The place `Along` cells of a way in cell coordinates. */
FVector2D FloorWayPlaceAt(const TArray<FVector2D>& Way, double Along)
{
	for (int32 Index = 1; Index < Way.Num(); ++Index)
	{
		const double Leg = FVector2D::Distance(Way[Index - 1], Way[Index]);
		if (Along <= Leg)
		{
			return Leg > 0.0 ? FMath::Lerp(Way[Index - 1], Way[Index], FMath::Max(0.0, Along) / Leg) : Way[Index];
		}
		Along -= Leg;
	}
	return Way.IsEmpty() ? FVector2D::ZeroVector : Way.Last();
}

/** A place of every cell's length of a way, both ends among them. */
TArray<FVector2D> FloorWayPlacesOf(const TArray<FVector2D>& Way)
{
	TArray<FVector2D> Out;
	double Next = 0.0;
	double Before = 0.0;
	for (int32 Index = 1; Index < Way.Num(); ++Index)
	{
		const double Leg = FVector2D::Distance(Way[Index - 1], Way[Index]);
		for (; Leg > 0.0 && Next <= Before + Leg; Next += 1.0)
		{
			Out.Add(FMath::Lerp(Way[Index - 1], Way[Index], (Next - Before) / Leg));
		}
		Before += Leg;
	}
	if (!Way.IsEmpty())
	{
		Out.Add(Way.Last());
	}
	return Out;
}

double FloorWayDistanceTo(const TArray<FVector2D>& Way, const FVector2D& Place)
{
	double Nearest = Way.IsEmpty() ? TNumericLimits<double>::Max() : FVector2D::Distance(Way[0], Place);
	for (int32 Index = 1; Index < Way.Num(); ++Index)
	{
		Nearest = FMath::Min(Nearest, FVector2D::Distance(FMath::ClosestPointOnSegment2D(Place, Way[Index - 1], Way[Index]), Place));
	}
	return Nearest;
}
}

TArray<FVector2D> FCataclysmFloorWay::ToTheExit(const FCataclysmFloorPlan& Plan, FIntPoint From)
{
	TArray<FVector2D> Out;
	if (!Plan.IsFloor(From) || !Plan.IsFloor(Plan.Exit))
	{
		return Out;
	}
	Out = FloorWayMadeStraight(Plan, FloorWayOverCorners(Plan, FloorWayOpenCorners(Plan), From));
	if (!Out.IsEmpty())
	{
		return Out;
	}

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

double FCataclysmFloorWay::LengthOf(const TArray<FVector2D>& Way)
{
	double Length = 0.0;
	for (int32 Index = 1; Index < Way.Num(); ++Index)
	{
		Length += FVector2D::Distance(Way[Index - 1], Way[Index]);
	}
	return Length;
}

bool FCataclysmFloorWay::AreDifferentWays(const TArray<FVector2D>& One, const TArray<FVector2D>& Other, double Share)
{
	const bool bOneIsLonger = LengthOf(One) >= LengthOf(Other);
	const TArray<FVector2D>& Shorter = bOneIsLonger ? Other : One;
	const TArray<FVector2D> Places = FloorWayPlacesOf(bOneIsLonger ? One : Other);
	int32 Apart = 0;
	for (const FVector2D& Place : Places)
	{
		Apart += FloorWayDistanceTo(Shorter, Place) > DiffersBeyondCells ? 1 : 0;
	}
	return !Places.IsEmpty() && Apart >= Share * Places.Num();
}

bool FCataclysmFloorWay::PassesAPlaceTwice(const TArray<FVector2D>& Way)
{
	constexpr int32 LaterByCells = 8;
	constexpr double WithinCells = 1.5;
	const TArray<FVector2D> Places = FloorWayPlacesOf(Way);
	for (int32 Early = 0; Early < Places.Num(); ++Early)
	{
		for (int32 Late = Early + LaterByCells; Late < Places.Num(); ++Late)
		{
			if (FVector2D::DistSquared(Places[Early], Places[Late]) < FMath::Square(WithinCells))
			{
				return true;
			}
		}
	}
	return false;
}

TArray<FCataclysmWayFound> FCataclysmFloorWay::WaysToTheExit(const FCataclysmFloorPlan& Plan, FIntPoint From, double Share,
															 double AtMost, bool bByPrice)
{
	TArray<FCataclysmWayFound> Out;
	const TArray<FVector2D> Shortest = ToTheExit(Plan, From);
	if (Shortest.IsEmpty())
	{
		return Out;
	}
	const double Least = LengthOf(Shortest);
	Out.Add({ECataclysmWayLength::Shortest, Shortest, Least});
	const FCataclysmFloorPlan Open = FloorWayOpenCorners(Plan);
	if (FloorWayOverCorners(Plan, Open, From).IsEmpty())
	{
		return Out; // Not two cells wide, and no other is looked for.
	}

	// THE OTHERS ARE SHORTEST WAYS TOO, of the same floor with something about it changed, so that none runs into a dead end or
	// turns for nothing. Each is judged by its real length.
	struct FOther
	{
		TArray<FVector2D> Points;
		double Length = 0.0;
		TArray<FIntPoint> Closed;
	};
	TArray<FOther> Others;
	TArray<TArray<FVector2D>> Looked;
	const auto Consider = [&](const TArray<FVector2D>& Corners, const TArray<FIntPoint>& Closed)
	{
		// MADE STRAIGHT LAST, because that costs more than the search: not a way already looked at, nor one that is the shortest
		// with a swerve in it.
		if (Corners.IsEmpty() || Looked.Contains(Corners))
		{
			return;
		}
		Looked.Add(Corners);
		if (!AreDifferentWays(Corners, Shortest, Share))
		{
			return;
		}
		FOther One;
		One.Points = FloorWayMadeStraight(Plan, Corners);
		One.Length = LengthOf(One.Points);
		One.Closed = Closed;
		if (One.Length <= AtMost * Least && AreDifferentWays(One.Points, Shortest, Share) && !PassesAPlaceTwice(One.Points))
		{
			Others.Add(MoveTemp(One));
		}
	};
	const auto IsNearAnEnd = [&Plan, From](const FIntPoint& Cell)
	{
		const auto IsNear = [&Cell](const FIntPoint& End)
		{
			return FMath::Max(FMath::Abs(Cell.X - End.X), FMath::Abs(Cell.Y - End.Y)) < FloorWayFromAnEnd;
		};
		// NOR AT THE ROOM OF THE BOSS, which has one doorway.
		return IsNear(From) || IsNear(Plan.Exit) || Plan.IsInBossRoomOrItsWall(Cell);
	};

	// BY PRICE: whatever lies within 12 m of a way found so far costs once more for each such way, so the next one keeps off the
	// whole of them wherever the floor lets it, and not off one place alone. A way found again raises its price again.
	if (bByPrice)
	{
		TArray<float> Prices;
		Prices.Init(1.0f, Plan.Cells.Num());
		TArray<FVector2D> Last = Shortest;
		for (int32 Round = 0; Round < FloorWayPriceRounds && !Last.IsEmpty(); ++Round)
		{
			for (int32 Index = 0; Index < Prices.Num(); ++Index)
			{
				const FIntPoint Corner = Plan.CellAt(Index);
				if (Open.IsFloor(Corner) && !IsNearAnEnd(Corner)
					&& FloorWayDistanceTo(Last, FVector2D(Corner) + FVector2D(0.5, 0.5)) <= DiffersBeyondCells)
				{
					Prices[Index] += 1.0f;
				}
			}
			Last = FloorWayOverCorners(Plan, Open, From, &Prices);
			Consider(Last, {});
		}
	}

	// WITH SQUARES CLOSED: one on the shortest way, then one more on each way that this gave.
	int32 Searches = 0;
	const auto SearchRound = [&](const TArray<FVector2D>& Way, const TArray<FIntPoint>& ClosedAlready)
	{
		const double Length = LengthOf(Way);
		for (double Along = FloorWayCloseEvery; Along < Length && Searches < FloorWayMostSearches; Along += FloorWayCloseEvery)
		{
			const FVector2D Place = FloorWayPlaceAt(Way, Along);
			const FIntPoint Middle(FMath::RoundToInt32(Place.X), FMath::RoundToInt32(Place.Y));
			if (IsNearAnEnd(Middle))
			{
				continue;
			}
			TArray<FIntPoint> Closed = ClosedAlready;
			Closed.Add(Middle);
			FCataclysmFloorPlan Left = Open;
			for (const FIntPoint& Square : Closed)
			{
				// A CORNER LIES BETWEEN ITS CELL AND THE NEXT ONE, so the corners of the cell before the square go too.
				for (int32 Y = -FloorWayClosedEachSide - 1; Y <= FloorWayClosedEachSide; ++Y)
				{
					for (int32 X = -FloorWayClosedEachSide - 1; X <= FloorWayClosedEachSide; ++X)
					{
						Left.Fill(Square + FIntPoint(X, Y));
					}
				}
			}
			++Searches;
			Consider(FloorWayOverCorners(Plan, Left, From), Closed);
		}
	};
	SearchRound(Shortest, {});
	const auto LongestFirst = [](const FOther& A, const FOther& B) { return A.Length > B.Length; };
	Others.StableSort(LongestFirst);
	TArray<FOther> Seeds;
	for (const FOther& One : Others)
	{
		if (!One.Closed.IsEmpty()
			&& !Seeds.ContainsByPredicate([&](const FOther& Seed) { return !AreDifferentWays(One.Points, Seed.Points, Share); }))
		{
			Seeds.Add(One);
		}
	}
	for (const FOther& Seed : Seeds)
	{
		SearchRound(Seed.Points, Seed.Closed);
	}
	if (Others.IsEmpty())
	{
		return Out;
	}
	Others.StableSort(LongestFirst);

	// THE LONGEST, and the one nearest to the middle between it and the shortest. Where no third one differs from the longest,
	// the longest of those that leave room for a third.
	for (int32 Long = 0; Long < Others.Num(); ++Long)
	{
		const double Middle = (Least + Others[Long].Length) * 0.5;
		const FOther* Between = nullptr;
		for (int32 Index = Long + 1; Index < Others.Num(); ++Index)
		{
			const FOther& One = Others[Index];
			if ((!Between || FMath::Abs(One.Length - Middle) < FMath::Abs(Between->Length - Middle))
				&& AreDifferentWays(One.Points, Others[Long].Points, Share))
			{
				Between = &One;
			}
		}
		if (Between)
		{
			Out.Add({ECataclysmWayLength::Middle, Between->Points, Between->Length});
			Out.Add({ECataclysmWayLength::Longest, Others[Long].Points, Others[Long].Length});
			return Out;
		}
	}
	Out.Add({ECataclysmWayLength::Longest, Others[0].Points, Others[0].Length});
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

TArray<FVector> FCataclysmFloorWay::PointsFrom(float FromCm) const
{
	TArray<FVector> Out;
	if (!Points.IsEmpty())
	{
		Out.Add(At(FromCm));
	}
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		if (Along[Index] > FromCm)
		{
			Out.Add(Points[Index]);
		}
	}
	return Out;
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
