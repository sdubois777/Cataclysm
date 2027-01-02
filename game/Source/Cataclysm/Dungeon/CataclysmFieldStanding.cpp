// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFieldStanding.h"

#include "Dungeon/CataclysmFieldPieces.h"
#include "Dungeon/CataclysmFieldStandingPieces.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmPlanChecks.h"
#include "Math/RandomStream.h"

namespace CataclysmFieldStanding
{
	using EGroup = ECataclysmFieldGroup;

	constexpr float CellCm = 400.0f;
	constexpr int32 StandingSalt = 9173;

	/** What the plan already has to be seen, beside the groups of `EGroup`. */
	enum ESeen : int32 { Trench = FCataclysmFieldStanding::Kinds, Palisade, Stakes, Engine, Tent, Sword, AllSeen };

	/** Some of the way's cells, a bit for each. The plan's longest way has 106. */
	struct FCells
	{
		uint64 Low = 0;
		uint64 High = 0;

		FCells operator|(const FCells& Other) const { return {Low | Other.Low, High | Other.High}; }
		FCells operator&(const FCells& Other) const { return {Low & Other.Low, High & Other.High}; }
		FCells operator~() const { return {~Low, ~High}; }
		int32 Num() const { return static_cast<int32>(FMath::CountBits64(Low) + FMath::CountBits64(High)); }
		void Add(int32 Which) { (Which < 64 ? Low : High) |= static_cast<uint64>(1) << (Which & 63); }
	};

	/** One floor being filled. */
	struct FMaker
	{
		const FCataclysmFloorPlan& Plan;
		FCataclysmFieldStanding& Made;
		FRandomStream Luck;

		/** From which cells of the way each cell of the floor is seen; what is seen from each of them, by kind; and what of it is large, and higher than a metre. */
		TArray<FCells> SeenFrom;
		FCells Kinds[AllSeen];
		FCells Large;
		FCells High;

		/** No group at all, and none that stands. */
		TArray<bool> Kept;
		TArray<bool> KeptLow;
		TArray<bool> Open;
		int32 Left = 0;

		/** How many steps each cell is from the arrival, and how many places for creatures the empty floor has. */
		TArray<int32> Away;
		int32 PlacesAtFirst = 0;

		/** The cells of what stands where it has to, the sword and the table. */
		TArray<FIntPoint> Fixed;

		/** Whether a kind has a piece that may stand before walked ground. */
		bool LowPieces[FCataclysmFieldStanding::Kinds] = {};

		FMaker(const FCataclysmFloorPlan& InPlan, FCataclysmFieldStanding& InMade)
			: Plan(InPlan), Made(InMade), Luck(FCataclysmFloorGenerator::SeedForFloor(InPlan.Seed, StandingSalt))
		{
		}

		ECataclysmFieldCell At(int32 X, int32 Y) const { return Plan.Field.Cells[Y * Plan.Width + X]; }

		void Keep(TArray<bool>& In, const FIntRect& Cells)
		{
			for (int32 Y = FMath::Max(0, Cells.Min.Y); Y < FMath::Min(Plan.Height, Cells.Max.Y); ++Y)
			{
				for (int32 X = FMath::Max(0, Cells.Min.X); X < FMath::Min(Plan.Width, Cells.Max.X); ++X)
				{
					In[Y * Plan.Width + X] = true;
				}
			}
		}

		void FindTheWay()
		{
			// ROUND THE SWORD'S GUARD, which stands before a way.
			FCataclysmFloorPlan Around = Plan;
			for (const FIntPoint& Cell : Made.Taken)
			{
				Around.Fill(Cell);
			}
			const TArray<int32> ToTheExit = CataclysmFloorDistancesFrom(Around, Plan.Exit);
			FIntPoint Here = Plan.Entrance;
			Made.Way.Add(Here);
			while (!(Here == Plan.Exit) && Made.Way.Num() < 128)
			{
				const int32 Steps = ToTheExit[Plan.IndexOf(Here)];
				for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(0, -1), FIntPoint(-1, 0)})
				{
					const FIntPoint Next = Here + Step;
					if (Around.IsFloor(Next) && ToTheExit[Plan.IndexOf(Next)] == Steps - 1)
					{
						Here = Next;
						break;
					}
				}
				Made.Way.Add(Here);
			}
		}

		void Close(const FIntPoint& Cell)
		{
			Made.Taken.AddUnique(Cell);
			Open[Plan.IndexOf(Cell)] = false;
		}

		FCells From(const FIntRect& Cells) const
		{
			FCells Sum;
			for (int32 Y = Cells.Min.Y; Y < Cells.Max.Y; ++Y)
			{
				for (int32 X = Cells.Min.X; X < Cells.Max.X; ++X)
				{
					Sum = Sum | SeenFrom[Y * Plan.Width + X];
				}
			}
			return Sum;
		}

		void See(int32 Kind, const FCells& Seen, bool bLarge, bool bHigh)
		{
			Kinds[Kind] = Kinds[Kind] | Seen;
			Large = bLarge ? Large | Seen : Large;
			High = bHigh ? High | Seen : High;
		}

		/** From where two different kinds are seen, one of them large, if `Kind` were seen from `More` as well. */
		FCells Rich(int32 Kind, const FCells& More, bool bLarge) const
		{
			FCells Any, Two;
			for (int32 Which = 0; Which < AllSeen; ++Which)
			{
				const FCells Here = Which == Kind ? Kinds[Which] | More : Kinds[Which];
				Two = Two | (Any & Here);
				Any = Any | Here;
			}
			return Two & (bLarge ? Large | More : Large);
		}

		FCells Anything() const
		{
			FCells Any;
			for (const FCells& Each : Kinds)
			{
				Any = Any | Each;
			}
			return Any;
		}

		void Prepare(bool bKeepsSquads)
		{
			const int32 Total = Plan.Width * Plan.Height;
			SeenFrom.SetNum(Total);
			Kept.Init(false, Total);
			KeptLow.Init(false, Total);
			for (int32 Y = 0; Y < Plan.Height; ++Y)
			{
				for (int32 X = 0; X < Plan.Width; ++X)
				{
					const int32 Index = Y * Plan.Width + X;
					for (int32 Which = 0; Which < Made.Way.Num(); ++Which)
					{
						if (FCataclysmFieldStanding::IsOnTheScreen(FVector2f(X * CellCm, Y * CellCm), FVector2f((X + 1) * CellCm, (Y + 1) * CellCm), Made.Way[Which]))
						{
							SeenFrom[Index].Add(Which);
						}
					}
					switch (At(X, Y))
					{
					// NOT COUNTED AS HIGH, though baskets and stakes reach a metre: they stand here and there along it, and a field of nothing else looks flat.
					case ECataclysmFieldCell::Trench: See(Trench, SeenFrom[Index], true, false); break;
					case ECataclysmFieldCell::Palisade: See(Palisade, SeenFrom[Index], true, true); break;
					case ECataclysmFieldCell::Stakes: See(Stakes, SeenFrom[Index], false, false); break;
					case ECataclysmFieldCell::Pit: See(Engine, SeenFrom[Index], true, true); break;
					case ECataclysmFieldCell::Tent: See(Tent, SeenFrom[Index], true, true); break;
					default: break;
					}
				}
			}
			if (Plan.Field.HasSword())
			{
				// ALL OF IT, four cells long.
				const FIntPoint Guard = CellOfTheSword(Plan);
				See(Sword, From(FIntRect(Guard, Guard + FIntPoint(4, 1))), true, false);
			}
			constexpr int32 Round = FCataclysmFieldStanding::FreeRoundAWay;
			for (const FIntPoint& End : {Plan.Entrance, Plan.Exit})
			{
				Keep(KeptLow, FIntRect(End.X - Round, End.Y - Round, End.X + Round + 1, End.Y + Round + 1));
				Keep(Kept, FIntRect(End.X - 1, End.Y - 1, End.X + 2, End.Y + 2));
			}
			for (const FCataclysmFieldTrench& Each : Plan.Field.Trenches)
			{
				for (const int32 Over : Each.WaysOver())
				{
					Keep(KeptLow, FIntRect(Each.X - Round, Over - Round, Each.X + Round + 1, Over + FCataclysmFieldMaker::WayWide + Round));
					Keep(Kept, FIntRect(Each.X - 1, Over, Each.X + 2, Over + FCataclysmFieldMaker::WayWide));
				}
			}
			for (const FIntPoint& Cell : Made.Taken)
			{
				Keep(Kept, FIntRect(Cell.X - 2, Cell.Y - 2, Cell.X + 3, Cell.Y + 3));
			}
			for (const FIntPoint& Here : Made.Way)
			{
				Keep(Kept, FIntRect(Here, Here + FIntPoint(1, 1)));
			}
			if (bKeepsSquads)
			{
				for (const FIntRect& Squad : Plan.Field.Squads)
				{
					Keep(KeptLow, Squad);
				}
			}
		}

		/** Whether a group has room there, with what has to stay free round it. */
		bool HasRoom(const FIntRect& Cells, bool bUpright) const
		{
			for (int32 Y = Cells.Min.Y; Y < Cells.Max.Y; ++Y)
			{
				for (int32 X = Cells.Min.X; X < Cells.Max.X; ++X)
				{
					const int32 Index = Y * Plan.Width + X;
					if (X >= Plan.Width || Y >= Plan.Height || At(X, Y) != ECataclysmFieldCell::Mud || Kept[Index] || (bUpright && KeptLow[Index]))
					{
						return false;
					}
				}
			}
			constexpr int32 Free = FCataclysmFieldStanding::FreeBetween;
			for (const FCataclysmFieldPlaced& Other : Made.Groups)
			{
				if (Meets(Cells, Other.Cells, Free))
				{
					return false;
				}
			}
			for (const TArray<FIntRect>* const Standing : {&Plan.Field.Pits, &Plan.Field.Tents})
			{
				for (const FIntRect& Other : *Standing)
				{
					if (Meets(Cells, Other, Free))
					{
						return false;
					}
				}
			}
			return true;
		}

		static bool Meets(const FIntRect& A, const FIntRect& B, int32 Free)
		{
			return A.Min.X < B.Max.X + Free && B.Min.X < A.Max.X + Free && A.Min.Y < B.Max.Y + Free && B.Min.Y < A.Max.Y + Free;
		}

		bool IsAtAnEngine(const FIntRect& Cells) const
		{
			for (const FIntRect& Pit : Plan.Field.Pits)
			{
				if (Meets(Cells, Pit, 4))
				{
					return true;
				}
			}
			return false;
		}

		/** One of the pieces that serve as this kind there, of those that stand least often on this floor; or none. */
		int32 PieceFor(EGroup Kind, const FIntRect& Cells)
		{
			const TConstArrayView<FCataclysmFieldPieceRow> Rows = CataclysmFieldPieces::All();
			const bool bBehindIsWalked = Plan.IsFloor(FIntPoint(Cells.Max.X, Cells.Min.Y)) || Plan.IsFloor(FIntPoint(Cells.Max.X, Cells.Max.Y - 1));
			TArray<int32> Best;
			int32 Least = MAX_int32;
			for (const int32 Row : PiecesOfKind(Kind))
			{
				if (bBehindIsWalked && FCataclysmFieldStanding::HidesPastItsCells(Rows[Row], Cells.Width()) > FCataclysmFieldStanding::MostHiddenCm)
				{
					continue;
				}
				int32 Same = 0;
				for (const FCataclysmFieldPlaced& Other : Made.Groups)
				{
					Same += Other.Row == Row ? 1 : 0;
				}
				if (Same < Least)
				{
					Least = Same;
					Best.Reset();
				}
				if (Same == Least)
				{
					Best.Add(Row);
				}
			}
			return Best.IsEmpty() ? INDEX_NONE : Best[Luck.RandRange(0, Best.Num() - 1)];
		}

		/** Whether `PieceFor` would answer with one. */
		bool HasAPieceFor(EGroup Kind, const FIntRect& Cells) const
		{
			if (Kind == EGroup::FullCrater || !(Plan.IsFloor(FIntPoint(Cells.Max.X, Cells.Min.Y)) || Plan.IsFloor(FIntPoint(Cells.Max.X, Cells.Max.Y - 1))))
			{
				return true;
			}
			return LowPieces[static_cast<int32>(Kind)];
		}

		/** Sets down the one group that helps most, or none. */
		bool SetOne(bool bUpright, int32& MayTake)
		{
			const FCells Any = Anything();
			const int32 RichNow = Rich(INDEX_NONE, FCells(), false).Num();
			float Best = 0.0f;
			FCataclysmFieldPlaced Chosen;
			for (int32 Which = 0; Which < FCataclysmFieldStanding::Kinds; ++Which)
			{
				const EGroup Kind = static_cast<EGroup>(Which);
				const int32 Side = Kind == EGroup::Camp || Kind == EGroup::Wreck ? 2 : 1;
				if (FCataclysmFieldStanding::IsUpright(Kind) != bUpright || (bUpright && Side * Side > MayTake))
				{
					continue;
				}
				int32 Same = 0;
				for (const FCataclysmFieldPlaced& Other : Made.Groups)
				{
					Same += Other.Kind == Kind ? 1 : 0;
				}
				const bool bLarge = FCataclysmFieldStanding::IsLarge(Kind);
				for (int32 Y = 1; Y + Side < Plan.Height; ++Y)
				{
					for (int32 X = 1; X + Side < Plan.Width; ++X)
					{
						const FIntRect Cells(X, Y, X + Side, Y + Side);
						const FCells Seen = From(Cells);
						if (Seen.Num() == 0 || !HasRoom(Cells, bUpright) || !HasAPieceFor(Kind, Cells) || (Kind == EGroup::Stones && !IsAtAnEngine(Cells)))
						{
							continue;
						}
						const float Helps = 3.0f * (Seen & ~Any).Num() + (Rich(Which, Seen, bLarge).Num() - RichNow) + (bUpright ? 1.5f * (Seen & ~High).Num() : 0.0f);
						const float Worth = Helps * (1.0f + 0.15f * Luck.FRand()) / (1.0f + 0.45f * Same) / (Side > 1 ? 1.1f : 1.0f);
						if (Worth > Best && (!bUpright || LeavesEnough(Cells)))
						{
							Best = Worth;
							Chosen.Kind = Kind;
							Chosen.Cells = Cells;
						}
					}
				}
			}
			if (Best <= 0.0f)
			{
				return false;
			}
			// ITS FRONT TO THE CAMERA, a little turned; what lies, lies as it fell.
			constexpr float Most = 10.0f;
			bool bMudAllRound = true;
			for (int32 Round = 0; Round < 9; ++Round)
			{
				bMudAllRound = bMudAllRound && Plan.IsFloor(Chosen.Cells.Min + FIntPoint(Round % 3 - 1, Round / 3 - 1));
			}
			// NO CORNER OF IT OVER THE BROW or a trench: there it lies nearly straight.
			Chosen.YawDegrees = bUpright ? Luck.FRandRange(-Most, Most) : bMudAllRound ? Luck.FRandRange(0.0f, 360.0f) : 90.0f * Luck.RandRange(0, 3) + Luck.FRandRange(-8.0f, 8.0f);
			Chosen.Row = Chosen.Kind == EGroup::FullCrater ? INDEX_NONE : PieceFor(Chosen.Kind, Chosen.Cells);
			See(static_cast<int32>(Chosen.Kind), From(Chosen.Cells), FCataclysmFieldStanding::IsLarge(Chosen.Kind), bUpright);
			if (bUpright)
			{
				MayTake -= Chosen.Cells.Area();
				for (int32 Y = Chosen.Cells.Min.Y; Y < Chosen.Cells.Max.Y; ++Y)
				{
					for (int32 X = Chosen.Cells.Min.X; X < Chosen.Cells.Max.X; ++X)
					{
						Close(FIntPoint(X, Y));
					}
				}
			}
			Made.Groups.Add(Chosen);
			return true;
		}

		/** Whether every cell that is left is still reached by a passage two cells wide, and creatures still have their places. */
		bool LeavesEnough(const FIntRect& Cells) const
		{
			TArray<bool> Then = Open;
			for (int32 Y = Cells.Min.Y; Y < Cells.Max.Y; ++Y)
			{
				for (int32 X = Cells.Min.X; X < Cells.Max.X; ++X)
				{
					Then[Y * Plan.Width + X] = false;
				}
			}
			const bool bPlaces = PlacesIn(Then) * 100 >= PlacesAtFirst * (100 - FCataclysmFieldStanding::MostPlacesLostInAHundred);
			// ROUND THE SWORD'S GUARD one cell is enough, and nothing else stands within two of it: it closes no way that was there.
			for (const FIntPoint& Cell : Fixed)
			{
				Then[Plan.IndexOf(Cell)] = true;
			}
			return bPlaces && Then == FCataclysmPlanChecks::ReachedTwoWide(Then, Plan.Width, Plan.Height, Plan.Entrance);
		}

		/** How many places for creatures there are, sixteen metres from one to the next and with open ground round each, as a floor is filled with them. */
		int32 PlacesIn(const TArray<bool>& Ground) const
		{
			constexpr int32 FromTheArrival = 8, Apart = 4;
			TArray<FIntPoint> Found;
			for (int32 Y = 1; Y + 1 < Plan.Height; ++Y)
			{
				for (int32 X = 1; X + 1 < Plan.Width; ++X)
				{
					const int32 Index = Y * Plan.Width + X;
					bool bRoom = Ground[Index] && Away[Index] >= FromTheArrival;
					for (int32 Round = 0; bRoom && Round < 9; ++Round)
					{
						bRoom = Ground[Index + (Round / 3 - 1) * Plan.Width + Round % 3 - 1];
					}
					for (int32 Other = Found.Num() - 1; bRoom && Other >= 0; --Other)
					{
						bRoom = FMath::Abs(Found[Other].X - X) + FMath::Abs(Found[Other].Y - Y) >= Apart;
					}
					if (bRoom)
					{
						Found.Add(FIntPoint(X, Y));
					}
				}
			}
			return Found.Num();
		}

		void Fill(bool bKeepsSquads)
		{
			if (Plan.Field.bCommanders)
			{
				// NOTHING STANDS IN THE SIEGE COMMANDER'S STRIPS: they are where his orders are read.
				FindTheWay();
				return;
			}
			const int32 Total = Plan.Width * Plan.Height;
			Open.Init(false, Total);
			for (int32 Index = 0; Index < Total; ++Index)
			{
				Open[Index] = Plan.IsFloor(Plan.CellAt(Index));
				Left += Open[Index] ? 1 : 0;
			}
			Away = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
			PlacesAtFirst = PlacesIn(Open);
			for (int32 Kind = 0; Kind < FCataclysmFieldStanding::Kinds; ++Kind)
			{
				for (const int32 Row : PiecesOfKind(static_cast<EGroup>(Kind)))
				{
					const int32 Deep = Kind == static_cast<int32>(EGroup::Camp) || Kind == static_cast<int32>(EGroup::Wreck) ? 2 : 1;
					LowPieces[Kind] |= FCataclysmFieldStanding::HidesPastItsCells(CataclysmFieldPieces::All()[Row], Deep) <= FCataclysmFieldStanding::MostHiddenCm;
				}
			}
			// BEFORE THE WAY IS LOOKED FOR, for it goes round them: what stands where it has to.
			for (const FIntPoint& Cell : {CellOfTheSword(Plan), CellOfTheTable(Plan)})
			{
				if (Plan.IsFloor(Cell))
				{
					Close(Cell);
					Fixed.Add(Cell);
				}
			}
			FindTheWay();
			Prepare(bKeepsSquads);
			const int32 Screens = Made.Way.Num();
			// A LITTLE MORE THAN WHAT IS ASKED: 80 screens of a hundred with two kinds, 60 with something higher than a metre.
			constexpr int32 MostUpright = 30, MostLying = 40, HighInAHundred = 75, RichInAHundred = 86;
			int32 MayTake = Left * FCataclysmFieldStanding::MostInAHundred / 100 - Made.Taken.Num();
			for (int32 Time = 0; Time < MostUpright && High.Num() * 100 < Screens * HighInAHundred; ++Time)
			{
				if (!SetOne(true, MayTake))
				{
					break;
				}
			}
			for (int32 Time = 0; Time < MostLying && (Anything().Num() < Screens || Rich(INDEX_NONE, FCells(), false).Num() * 100 < Screens * RichInAHundred); ++Time)
			{
				if (!SetOne(false, MayTake))
				{
					break;
				}
			}
		}
	};
}

bool FCataclysmFieldStanding::IsOnTheScreen(const FVector2f& Low, const FVector2f& High, const FIntPoint& From)
{
	constexpr float Least = 60.0f, Ahead = 920.0f, Behind = 390.0f;
	const float X = (static_cast<float>(From.X) + 0.5f) * CataclysmFieldStanding::CellCm, Y = (static_cast<float>(From.Y) + 0.5f) * CataclysmFieldStanding::CellCm;
	const float Nearest = FMath::Max(Low.X, X - Behind), Farthest = FMath::Min(High.X, X + Ahead);
	if (Farthest - Nearest <= Least)
	{
		return false;
	}
	// AS WIDE AS THE PICTURE IS where the box ends farthest up the screen.
	const float Aside = Farthest < X ? 800.0f + 0.5f * (Farthest - X) : 800.0f + (Farthest - X) / 3.0f;
	return FMath::Min(High.Y, Y + Aside) - FMath::Max(Low.Y, Y - Aside) > Least;
}

bool FCataclysmFieldStanding::IsTaken(const FIntPoint& Cell) const
{
	for (const FCataclysmFieldPlaced& Each : Groups)
	{
		if (Cell.X >= Each.Cells.Min.X && Cell.Y >= Each.Cells.Min.Y && Cell.X < Each.Cells.Max.X && Cell.Y < Each.Cells.Max.Y)
		{
			return true;
		}
	}
	return IsBlocked(Cell);
}

TArray<FIntPoint> FCataclysmFieldStanding::CellsWithoutRoomFor(const FCataclysmFloorPlan& Plan, float RadiusCm) const
{
	TArray<FIntPoint> Out = Taken;
	for (const FCataclysmFieldSolid& Solid : Blocked)
	{
		Solid.BarCells(Plan, RadiusCm, Out);
	}
	return Out;
}

float FCataclysmFieldStanding::HidesPastItsCells(const FCataclysmFieldPieceRow& Row, int32 CellsDeep)
{
	// A THING HIDES WHAT LIES BEHIND IT for its height divided by the tangent of 60 degrees.
	constexpr float Behind = 0.5774f;
	if (Row.Kind == ECataclysmFieldPieceKind::Tent)
	{
		// A TENT'S ROOF reaches farther than its block: never before walked ground.
		return MAX_flt;
	}
	float Farthest = 0.0f;
	for (const FCataclysmFieldPieceStop& Stop : Row.Stops)
	{
		const double Turned = FMath::DegreesToRadians(Stop.YawDegrees);
		const double Reach = Stop.Middle.X + FMath::Abs(FMath::Cos(Turned)) * Stop.Half.X + FMath::Abs(FMath::Sin(Turned)) * Stop.Half.Y;
		Farthest = FMath::Max(Farthest, static_cast<float>(Reach) + Behind * FMath::Min(Stop.HighCm, static_cast<float>(Row.High.Z)));
	}
	return Farthest - 0.5f * CataclysmFieldStanding::CellCm * static_cast<float>(CellsDeep);
}

TSharedRef<const FCataclysmFieldStanding> FCataclysmFieldStanding::For(const FCataclysmFloorPlan& Plan)
{
	return Plan.FieldStands.IsValid() ? Plan.FieldStands.ToSharedRef() : MakeShared<const FCataclysmFieldStanding>(Of(Plan));
}

void FCataclysmFieldStanding::CloseForWhatRolls(FCataclysmFloorPlan& Plan)
{
	if (!Plan.Field.IsEmpty())
	{
		// A COPY: filling a cell may not take away what is being read.
		const TArray<FIntPoint> Closed = Plan.TakenCells;
		for (const FIntPoint& Cell : Closed)
		{
			Plan.Fill(Cell);
		}
	}
}

FCataclysmFieldStanding FCataclysmFieldStanding::Of(const FCataclysmFloorPlan& Plan, bool bKeepsSquads)
{
	FCataclysmFieldStanding Made;
	if (!Plan.Field.IsEmpty() && Plan.Field.Cells.Num() == Plan.Cells.Num() && Plan.IsBuilt())
	{
		CataclysmFieldStanding::FMaker(Plan, Made).Fill(bKeepsSquads);
		CataclysmFieldStanding::SetThePiecesDown(Plan, Made);
	}
	return Made;
}
