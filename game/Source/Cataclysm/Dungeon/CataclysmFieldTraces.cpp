// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFieldTraces.h"

#include "Dungeon/CataclysmCommandersField.h"
#include "Dungeon/CataclysmFieldPieces.h"
#include "Dungeon/CataclysmFieldStanding.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Math/RandomStream.h"

namespace CataclysmFieldTraces
{
	using EGroup = ECataclysmFieldGroup;
	using FLine = TArray<FVector2f>;

	constexpr float CellCm = 400.0f;
	constexpr int32 TracesSalt = 6151;

	/** Half a cart with its ruts and a hand's breadth. */
	constexpr float CartCm = 110.0f;

	/** Roads of one lay stay so far from each other: two wheels' reach of both, so that no groove is cut off by another. */
	constexpr float LaysApartCm = 300.0f;

	struct FMaker
	{
		const FCataclysmFloorPlan& Plan;
		const FCataclysmFieldStanding& Standing;
		FCataclysmFieldMarks Made;
		FRandomStream Luck;
		TArray<bool> Free;
		TArray<FVector2f> Crossings;

		FMaker(const FCataclysmFloorPlan& InPlan, const FCataclysmFieldStanding& InStanding)
			: Plan(InPlan), Standing(InStanding), Luck(FCataclysmFloorGenerator::SeedForFloor(InPlan.Seed, TracesSalt))
		{
		}

		static FVector2f Place(float X, float Y) { return FVector2f(X * CellCm + FCataclysmFieldTraces::BeyondCm, Y * CellCm + FCataclysmFieldTraces::BeyondCm); }
		static FVector2f MiddleOf(const FIntPoint& Cell) { return Place(static_cast<float>(Cell.X) + 0.5f, static_cast<float>(Cell.Y) + 0.5f); }
		static FIntPoint CellOf(const FVector2f& At)
		{
			return FIntPoint(FMath::FloorToInt32((At.X - FCataclysmFieldTraces::BeyondCm) / CellCm), FMath::FloorToInt32((At.Y - FCataclysmFieldTraces::BeyondCm) / CellCm));
		}
		bool IsFree(const FIntPoint& Cell) const
		{
			const int32 Index = Plan.IndexOf(Cell);
			return Index != INDEX_NONE && Free[Index];
		}
		bool HasRoom(const FVector2f& At, float Round) const
		{
			return IsFree(CellOf(At + FVector2f(Round, Round))) && IsFree(CellOf(At + FVector2f(Round, -Round))) && IsFree(CellOf(At + FVector2f(-Round, Round))) && IsFree(CellOf(At + FVector2f(-Round, -Round)));
		}

		/** Cell by cell over free ground to the nearest of `To`, or nothing. */
		TArray<FIntPoint> WayTo(const FIntPoint& From, const TArray<FIntPoint>& To) const
		{
			TArray<FIntPoint> Found;
			TArray<int32> Came;
			Came.Init(INDEX_NONE, Plan.Width * Plan.Height);
			if (!IsFree(From))
			{
				return Found;
			}
			TArray<bool> Wanted;
			Wanted.Init(false, Came.Num());
			for (const FIntPoint& Each : To)
			{
				Wanted[Plan.IndexOf(Each)] = true;
			}
			TArray<int32> Queue;
			Queue.Add(Plan.IndexOf(From));
			Came[Queue[0]] = Queue[0];
			for (int32 Read = 0; Read < Queue.Num(); ++Read)
			{
				const int32 Index = Queue[Read];
				if (Wanted[Index])
				{
					for (int32 Back = Index; ; Back = Came[Back])
					{
						Found.Insert(Plan.CellAt(Back), 0);
						if (Came[Back] == Back)
						{
							return Found;
						}
					}
				}
				for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(0, -1), FIntPoint(-1, 0)})
				{
					const FIntPoint Next = Plan.CellAt(Index) + Step;
					if (IsFree(Next) && Came[Plan.IndexOf(Next)] == INDEX_NONE)
					{
						Came[Plan.IndexOf(Next)] = Index;
						Queue.Add(Plan.IndexOf(Next));
					}
				}
			}
			return Found;
		}

		/** The stairs of a way from cell to cell drawn out into a line somebody would walk or drive, never nearer than `Round` to what stops them. */
		FLine Drawn(const TArray<FIntPoint>& Cells, float Round, float Strays)
		{
			FLine Line;
			for (int32 Which = 0; Which < Cells.Num(); ++Which)
			{
				Line.Add(MiddleOf(Cells[Which]));
				if (Which + 1 < Cells.Num())
				{
					Line.Add((MiddleOf(Cells[Which]) + MiddleOf(Cells[Which + 1])) * 0.5f);
				}
			}
			for (int32 Point = 1; Point + 1 < Line.Num(); ++Point)
			{
				const FVector2f Moved = Line[Point] + FVector2f(Luck.FRandRange(-Strays, Strays), Luck.FRandRange(-Strays, Strays));
				Line[Point] = HasRoom(Moved, Round) ? Moved : Line[Point];
			}
			for (int32 Time = 0; Time < 140; ++Time)
			{
				FLine Next = Line;
				// AT LAST ROUND ITS CORNERS, a little nearer to what stands in them: a cart does not turn on the spot.
				const float Room = Time < 115 ? Round : 0.5f * Round;
				for (int32 Point = 1; Point + 1 < Line.Num(); ++Point)
				{
					const FVector2f Pulled = Line[Point - 1] * 0.3f + Line[Point] * 0.4f + Line[Point + 1] * 0.3f;
					Next[Point] = HasRoom(Pulled, Room) ? Pulled : Line[Point];
				}
				Line = Next;
			}
			return Line;
		}

		static float Nearest(const FVector2f& At, const FLine& Line)
		{
			float Least = 1.0e9f;
			for (int32 Leg = 0; Leg + 1 < Line.Num(); ++Leg)
			{
				const FVector2f Way = Line[Leg + 1] - Line[Leg], To = At - Line[Leg];
				Least = FMath::Min(Least, (To - Way * FMath::Clamp((To | Way) / FMath::Max(Way.SizeSquared(), 1.0f), 0.0f, 1.0f)).Size());
			}
			return Least;
		}

		/** Where two lines cross, added to `Into`. */
		static void Cross(const FLine& A, const FLine& B, TArray<FVector2f>& Into)
		{
			for (int32 One = 0; One + 1 < A.Num(); ++One)
			{
				for (int32 Other = 0; Other + 1 < B.Num(); ++Other)
				{
					const FVector2f P = A[One], R = A[One + 1] - P, S = B[Other + 1] - B[Other], Q = B[Other] - P;
					const float Turn = R.X * S.Y - R.Y * S.X;
					if (FMath::Abs(Turn) < 1.0f)
					{
						continue;
					}
					const float T = (Q.X * S.Y - Q.Y * S.X) / Turn, U = (Q.X * R.Y - Q.Y * R.X) / Turn;
					if (T >= 0.0f && T < 1.0f && U >= 0.0f && U < 1.0f)
					{
						Into.Add(P + R * T);
					}
				}
			}
		}

		/** Lays a road where the others leave it room; `bJoins`: its end meets another, which counts as a crossing. */
		bool Lay(const FLine& Line, float Strong, float Wet, bool bJoins)
		{
			if (Line.Num() < 4)
			{
				return false;
			}
			TArray<FVector2f> New;
			for (const FCataclysmFieldMarks::FTrack& Other : Made.Tracks)
			{
				Cross(Line, Other.Points, New);
			}
			if (bJoins && !New.FindByPredicate([&Line](const FVector2f& At) { return FVector2f::Distance(At, Line[Line.Num() - 1]) < 400.0f; }))
			{
				New.Add(Line[Line.Num() - 1]);
			}
			for (int32 One = 0; One < New.Num(); ++One)
			{
				for (const FVector2f& Known : Crossings)
				{
					if (FVector2f::Distance(New[One], Known) < FCataclysmFieldTraces::CrossingsApartCm)
					{
						return false;
					}
				}
				for (int32 Other = 0; Other < One; ++Other)
				{
					if (FVector2f::Distance(New[One], New[Other]) < FCataclysmFieldTraces::CrossingsApartCm)
					{
						return false;
					}
				}
			}
			for (int32 Which = 0; Which < FCataclysmFieldSoil::RutLays; ++Which)
			{
				bool bRoom = true;
				for (const FCataclysmFieldMarks::FTrack& Other : Made.Tracks)
				{
					for (int32 Point = 0; bRoom && Other.Lay == Which && Point < Line.Num(); ++Point)
					{
						bRoom = Nearest(Line[Point], Other.Points) >= LaysApartCm;
					}
				}
				if (bRoom)
				{
					FCataclysmFieldMarks::FTrack Track;
					Track.Points = Line;
					Track.Strong = Strong;
					Track.Lay = Which;
					Track.Wet = Wet;
					Made.Tracks.Add(Track);
					for (const FVector2f& At : New)
					{
						Crossings.Add(At);
					}
					return true;
				}
			}
			return false;
		}

		void Walk(const FLine& Line, int32 People, float Spread, float Back)
		{
			if (Line.Num() >= 2)
			{
				FCataclysmFieldMarks::FWalk One;
				One.Points = Line;
				One.People = People;
				One.SpreadCm = Spread;
				One.Back = Back;
				Made.Walks.Add(One);
			}
		}

		void Dig()
		{
			const FCataclysmFieldPlan& Field = Plan.Field;
			Made.Size = FVector2f(static_cast<float>(Plan.Width) * CellCm, static_cast<float>(Plan.Height) * CellCm) + FVector2f(2.0f, 2.0f) * FCataclysmFieldTraces::BeyondCm;
			Made.Seed = Plan.Seed % 100003;
			Made.FallsAt = Place(static_cast<float>(Plan.Width - 1), 0.0f).X;
			for (const FCataclysmFieldTrench& Each : Field.Trenches)
			{
				FCataclysmFieldMarks::FTrench Trench;
				Trench.At = Place(static_cast<float>(Each.X), 0.0f).X;
				Trench.From = Place(0.0f, 1.0f).Y;
				Trench.To = Place(0.0f, static_cast<float>(Plan.Height - 1)).Y;
				for (const int32 Way : Each.WaysOver())
				{
					const FVector2f Over(Place(0.0f, static_cast<float>(Way)).Y, Place(0.0f, static_cast<float>(Way + FCataclysmFieldMaker::WayWide)).Y);
					const bool bBoards = Field.Cells[Plan.IndexOf(FIntPoint(Each.X, Way))] == ECataclysmFieldCell::Boards;
					(bBoards ? Trench.Boarded : Trench.Filled).Add(Over);
				}
				Made.Trenches.Add(Trench);
			}
			for (int32 Which = 0; Which < Field.Pits.Num(); ++Which)
			{
				const FIntRect& Pit = Field.Pits[Which];
				FCataclysmFieldMarks::FRing Ring;
				// A LONG ENGINE has only a narrow bank beside it.
				if (Standing.Engines.IsValidIndex(Which) && Standing.Engines[Which] != INDEX_NONE && CataclysmFieldPieces::All()[Standing.Engines[Which]].High.X > 400.0)
				{
					Ring.ThickCm = 130.0f;
					Ring.HighCm = 60.0f;
				}
				if (!Standing.Weapons.IsEmpty())
				{
					// ONE WALKS INTO IT: a gap where its road ends, and a bank that leaves room round the weapon.
					Ring.GapCm = FCataclysmSiege::GapCm;
					Ring.ThickCm = static_cast<float>(FCataclysmFieldStanding::OpenBankThickCm(Ring.ThickCm < 200.0f));
				}
				Ring.At = Place(0.5f * static_cast<float>(Pit.Min.X + Pit.Max.X), 0.5f * static_cast<float>(Pit.Min.Y + Pit.Max.Y));
				Ring.HalfCm = 0.5f * CellCm * static_cast<float>(FCataclysmFieldMaker::PitSide);
				Made.Rings.Add(Ring);
				Made.Burnt.Add({Ring.At + FVector2f(static_cast<float>(Luck.FRandRange(-90.0f, 90.0f)), static_cast<float>(Luck.FRandRange(-90.0f, 90.0f))), static_cast<float>(Luck.FRandRange(330.0f, 470.0f))});
			}
			// EARTH THROWN UP UNDER EVERY ROW OF STAKES, from side to side of its cells: so a body stops at what one sees.
			for (int32 X = 0; X < Plan.Width; ++X)
			{
				for (int32 Y = 0; Y < Plan.Height; ++Y)
				{
					const int32 From = Y;
					while (Y < Plan.Height && Field.Cells[Plan.IndexOf(FIntPoint(X, Y))] == ECataclysmFieldCell::Stakes)
					{
						++Y;
					}
					if (Y > From)
					{
						FCataclysmFieldMarks::FBank Bank;
						Bank.Low = Place(static_cast<float>(X), static_cast<float>(From));
						Bank.High = Place(static_cast<float>(X + 1), static_cast<float>(Y));
						Made.Banks.Add(Bank);
					}
				}
			}
			if (Field.bCommanders)
			{
				// THE HILL OF HIS STANDARD, earth heaped up behind the trench, where nobody walks.
				const FIntRect Hill = FCataclysmCommandersField::Hill();
				FCataclysmFieldMarks::FBank Heap;
				Heap.Low = Place(static_cast<float>(Hill.Min.X), static_cast<float>(Hill.Min.Y));
				Heap.High = Place(static_cast<float>(Hill.Max.X), static_cast<float>(Hill.Max.Y));
				Heap.HighCm = FCataclysmCommandersField::HillHighCm;
				Heap.SlopeCm = FCataclysmCommandersField::HillSlopeCm;
				Made.Banks.Add(Heap);
			}
			for (const FCataclysmFieldPlaced& Group : Standing.Groups)
			{
				const FVector2f Middle = Place(0.5f * static_cast<float>(Group.Cells.Min.X + Group.Cells.Max.X), 0.5f * static_cast<float>(Group.Cells.Min.Y + Group.Cells.Max.Y));
				if (Group.Kind == EGroup::FullCrater)
				{
					FCataclysmFieldMarks::FCrater Crater;
					Crater.At = Middle;
					Crater.RadiusCm = Luck.FRandRange(142.0f, 162.0f);
					Crater.WaterCm = 3.0f;
					Made.Craters.Add(Crater);
				}
				else if (Group.Kind == EGroup::Wreck || Group.Kind == EGroup::FallenEngine)
				{
					Made.Burnt.Add({Middle, static_cast<float>(Luck.FRandRange(230.0f, 330.0f))});
				}
			}
		}

		void LeadTheRoads()
		{
			// THE ROAD from the arrival to the far end, and a branch from the bank behind every engine to it.
			Lay(Drawn(Standing.Way, CartCm, 70.0f), 1.0f, 0.60f, false);
			Walk(Drawn(Standing.Way, 60.0f, 60.0f), 13, 75.0f, 0.3f);
			for (const FIntRect& Pit : Plan.Field.Pits)
			{
				const FIntPoint Gate(Pit.Min.X - 1, Pit.Min.Y + FCataclysmFieldMaker::PitSide / 2);
				TArray<FIntPoint> Way = WayTo(Gate, Standing.Way);
				if (Way.Num() == 0)
				{
					continue;
				}
				FLine Line = Drawn(Way, CartCm, 50.0f);
				// UP TO THE FOOT OF THE BANK, and no farther; through its gap where it has one.
				Line.Insert(MiddleOf(Gate) + FVector2f(Standing.Weapons.IsEmpty() ? 0.5f * CellCm - 35.0f : 0.5f * CellCm + 250.0f, 0.0f), 0);
				Lay(Line, 0.85f, 0.5f, true);
				Walk(Line, 6, 60.0f, 0.5f);
			}
			// AND AN OLDER ONE along some strips, from one side to the other, where it crosses nothing twice.
			for (const FIntRect& Strip : Plan.Field.Strips)
			{
				const int32 X = Strip.Min.X + Luck.RandRange(1, 2);
				const FIntPoint From(X, 1), To(X, Plan.Height - 2);
				if (Luck.FRand() < 0.75f && IsFree(From) && IsFree(To))
				{
					TArray<FIntPoint> Ends;
					Ends.Add(To);
					Lay(Drawn(WayTo(From, Ends), CartCm, 80.0f), 0.65f, 0.45f, false);
				}
			}
		}

		void LetThemWalk()
		{
			// WHERE A SQUAD STOOD, in four blocks that looked at the city, and the way they came.
			for (const FIntRect& Squad : Plan.Field.Squads)
			{
				const FVector2f Middle = Place(0.5f * static_cast<float>(Squad.Min.X + Squad.Max.X), 0.5f * static_cast<float>(Squad.Min.Y + Squad.Max.Y));
				for (int32 Block = 0; Block < 4; ++Block)
				{
					FCataclysmFieldMarks::FStood Stood;
					Stood.Half = FVector2f(210.0f, 330.0f);
					Stood.At = Middle + FVector2f(Block < 2 ? -330.0f : 330.0f, Block % 2 == 0 ? -470.0f : 470.0f);
					Stood.Degrees = Luck.FRandRange(-8.0f, 8.0f);
					Stood.Steps = 620;
					if (HasRoom(Stood.At, 150.0f))
					{
						Made.Stood.Add(Stood);
					}
				}
				Walk(Drawn(WayTo(FIntPoint((Squad.Min.X + Squad.Max.X) / 2, (Squad.Min.Y + Squad.Max.Y) / 2), Standing.Way), 60.0f, 60.0f), 6, 80.0f, 0.2f);
			}
			for (const FIntRect& Tent : Plan.Field.Tents)
			{
				Walk(Drawn(WayTo(FIntPoint(Tent.Min.X - 1, Tent.Min.Y), Standing.Way), 60.0f, 60.0f), 6, 55.0f, 0.5f);
			}
			for (const FCataclysmFieldPlaced& Group : Standing.Groups)
			{
				if (FCataclysmFieldStanding::IsUpright(Group.Kind))
				{
					Walk(Drawn(WayTo(FIntPoint(Group.Cells.Min.X - 1, Group.Cells.Min.Y), Standing.Way), 60.0f, 60.0f), 4, 45.0f, 0.5f);
				}
			}
			// ONE ALONE, here and there across everything.
			constexpr int32 Alone = 9;
			for (int32 One = 0; One < Alone; ++One)
			{
				const FIntRect& Strip = Plan.Field.Strips[Luck.RandRange(0, Plan.Field.Strips.Num() - 1)];
				const auto Somewhere = [&]() { return FIntPoint(Luck.RandRange(Strip.Min.X, Strip.Max.X - 1), Luck.RandRange(Strip.Min.Y, Strip.Max.Y - 1)); };
				const FIntPoint From = Somewhere();
				TArray<FIntPoint> Ends;
				Ends.Add(Somewhere());
				if (IsFree(Ends[0]))
				{
					Walk(Drawn(WayTo(From, Ends), 60.0f, 90.0f), Luck.RandRange(1, 2), 25.0f, 0.0f);
				}
			}
		}

		void WearItDown()
		{
			const FCataclysmFieldPlan& Field = Plan.Field;
			for (const FCataclysmFieldTrench& Trench : Field.Trenches)
			{
				for (const int32 Way : Trench.WaysOver())
				{
					const float Middle = static_cast<float>(Way) + 0.5f * static_cast<float>(FCataclysmFieldMaker::WayWide);
					Made.Worn.Add({Place(static_cast<float>(Trench.X) - 0.6f, Middle), 620.0f});
					Made.Worn.Add({Place(static_cast<float>(Trench.X) + 1.6f, Middle), 620.0f});
				}
			}
			for (const FCataclysmFieldMarks::FRing& Ring : Made.Rings)
			{
				Made.Worn.Add({Ring.At, Ring.HalfCm + 420.0f});
			}
			for (const FIntRect& Tent : Field.Tents)
			{
				Made.Worn.Add({Place(0.5f * static_cast<float>(Tent.Min.X + Tent.Max.X) - 0.5f, 0.5f * static_cast<float>(Tent.Min.Y + Tent.Max.Y)), 900.0f});
			}
			for (const FCataclysmFieldPlaced& Group : Standing.Groups)
			{
				if (FCataclysmFieldStanding::IsUpright(Group.Kind))
				{
					Made.Worn.Add({Place(0.5f * static_cast<float>(Group.Cells.Min.X + Group.Cells.Max.X), 0.5f * static_cast<float>(Group.Cells.Min.Y + Group.Cells.Max.Y)), 560.0f});
				}
			}
			for (const FIntPoint& End : {Plan.Entrance, Plan.Exit})
			{
				Made.Worn.Add({MiddleOf(End), 700.0f});
			}
		}

		void LetItRain()
		{
			// WATER GATHERS beside the roads, and here and there in the open; never at an end of the floor or over a trench.
			const auto Pool = [&](const FVector2f& At, float Radius, float Rise)
			{
				bool bRoom = HasRoom(At, 0.75f * Radius) && Plan.Field.Cells[Plan.IndexOf(CellOf(At))] == ECataclysmFieldCell::Mud
					&& FVector2f::Distance(At, MiddleOf(Plan.Entrance)) > 500.0f && FVector2f::Distance(At, MiddleOf(Plan.Exit)) > 500.0f;
				for (const FCataclysmFieldMarks::FPool& Other : Made.Pools)
				{
					bRoom = bRoom && FVector2f::Distance(Other.At, At) > 900.0f;
				}
				for (const FCataclysmFieldMarks::FCrater& Crater : Made.Craters)
				{
					bRoom = bRoom && FVector2f::Distance(Crater.At, At) > 700.0f;
				}
				if (bRoom)
				{
					Made.Pools.Add({At, Radius, Rise});
				}
			};
			for (const FCataclysmFieldMarks::FTrack& Track : Made.Tracks)
			{
				for (int32 Point = 3; Point + 3 < Track.Points.Num(); Point += Luck.RandRange(4, 9))
				{
					Pool(Track.Points[Point] + FVector2f(Luck.FRandRange(-150.0f, 150.0f), Luck.FRandRange(-150.0f, 150.0f)), Luck.FRandRange(75.0f, 130.0f), Luck.FRandRange(7.0f, 9.0f));
				}
			}
			constexpr int32 Open = 60;
			for (int32 Time = 0; Time < Open; ++Time)
			{
				Pool(Place(Luck.FRandRange(1.5f, static_cast<float>(Plan.Width) - 2.5f), Luck.FRandRange(1.5f, static_cast<float>(Plan.Height) - 1.5f)), Luck.FRandRange(110.0f, 180.0f), Luck.FRandRange(8.0f, 10.0f));
			}
		}

		FCataclysmFieldMarks Make()
		{
			Free.Init(false, Plan.Width * Plan.Height);
			for (int32 Index = 0; Index < Free.Num(); ++Index)
			{
				const FIntPoint Cell = Plan.CellAt(Index);
				Free[Index] = Plan.IsFloor(Cell) && !Standing.IsTaken(Cell);
			}
			Dig();
			LeadTheRoads();
			LetThemWalk();
			WearItDown();
			LetItRain();
			return Made;
		}
	};
}

FCataclysmFieldMarks FCataclysmFieldTraces::Of(const FCataclysmFloorPlan& Plan, const FCataclysmFieldStanding& Standing)
{
	if (Plan.Field.IsEmpty() || Standing.Way.Num() < 2)
	{
		return FCataclysmFieldMarks();
	}
	return CataclysmFieldTraces::FMaker(Plan, Standing).Make();
}
