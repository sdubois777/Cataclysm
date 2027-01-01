// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmTownStanding.h"

#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmTownPieces.h"

namespace CataclysmTownStanding
{
	using EKind = ECataclysmTownPieceKind;
	using ECell = ECataclysmTownCell;

	constexpr float CellCm = 400.0f;
	constexpr float PlotInsetCm = 30.0f;

	/** So much of a piece may hang over walked ground: a fallen stone, an eave. */
	constexpr float HangsOverCm = 22.0f;
	constexpr int32 StandingSalt = 7331;

	const FIntPoint Ways[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};

	double YawOf(const FVector2D& Way)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X));
	}

	FVector2D Turned(const FVector2D& Of, double Yaw)
	{
		const double Turn = FMath::DegreesToRadians(Yaw), C = FMath::Cos(Turn), S = FMath::Sin(Turn);
		return FVector2D(Of.X * C - Of.Y * S, Of.X * S + Of.Y * C);
	}

	/** A box on the ground, in centimetres from the grid's corner. */
	struct FBlock
	{
		FVector2D Middle = FVector2D::ZeroVector;
		FVector2D Half = FVector2D::ZeroVector;
		double Yaw = 0.0;
	};

	/** Whether two boxes come nearer than `Apart`; below 0 they may reach so far into each other. */
	bool Meet(const FBlock& A, const FBlock& B, double Apart)
	{
		const FVector2D Between = B.Middle - A.Middle;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const FVector2D Way = Turned(FVector2D(1.0, 0.0), (Side < 2 ? A.Yaw : B.Yaw) + 90.0 * (Side % 2));
			double Reach = Apart;
			for (const FBlock* const One : {&A, &B})
			{
				const FVector2D X = Turned(FVector2D(1.0, 0.0), One->Yaw), Y(-X.Y, X.X);
				Reach += One->Half.X * FMath::Abs(X.X * Way.X + X.Y * Way.Y) + One->Half.Y * FMath::Abs(Y.X * Way.X + Y.Y * Way.Y);
			}
			if (FMath::Abs(Between.X * Way.X + Between.Y * Way.Y) >= Reach)
			{
				return false;
			}
		}
		return true;
	}

	/** One town being put up. */
	struct FMaker
	{
		FMaker(const FCataclysmFloorPlan& InPlan, FCataclysmTownStanding& InMade)
			: Plan(InPlan), Town(InPlan.Town), Made(InMade), Luck(FCataclysmFloorGenerator::SeedForFloor(InPlan.Seed, StandingSalt)), Rows(CataclysmTownPieces::All())
		{
		}

		const FCataclysmFloorPlan& Plan;
		const FCataclysmTownPlan& Town;
		FCataclysmTownStanding& Made;
		FRandomStream Luck;
		TConstArrayView<FCataclysmTownPieceRow> Rows;

		/** What stands so far, beside `Made.Blocked`. */
		TArray<FBlock> Blocks;
		TArray<FVector2D> Arms;
		int32 Groups = 0;

		/** Cells that an arm lies on: no heap there. And the first cells of the plots whose house stands already, with an arm round it. */
		TArray<FIntPoint> Taken;
		TArray<FIntPoint> Embraced;

		ECell At(const FIntPoint& Cell) const
		{
			const int32 Index = Plan.IndexOf(Cell);
			return Index == INDEX_NONE ? ECell::Depth : Town.Cells[Index];
		}
		bool IsDepth(const FIntPoint& Cell) const { return At(Cell) == ECell::Depth; }
		ECataclysmTownPlace PlaceOf(const FIntPoint& Cell) const
		{
			const int32 Index = Plan.IndexOf(Cell);
			const int32 Block = Index == INDEX_NONE ? INDEX_NONE : Town.BlockOf[Index];
			return Block == INDEX_NONE ? ECataclysmTownPlace::Count : Town.Blocks[Block].Kind;
		}
		bool IsLow(const FIntPoint& Cell) const { return ACataclysmOpenGround::HidesWalkedGround(Plan, FIntRect(Cell, Cell + FIntPoint(1, 1))); }
		static FVector2D MiddleOf(const FIntPoint& Cell) { return FVector2D(Cell.X + 0.5, Cell.Y + 0.5) * CellCm; }
		static FIntPoint CellOf(const FVector2D& Place) { return FIntPoint(FMath::FloorToInt32(Place.X / CellCm), FMath::FloorToInt32(Place.Y / CellCm)); }

		int32 Find(const TCHAR* Name) const
		{
			for (int32 Row = 0; Row < Rows.Num(); ++Row)
			{
				if (FCString::Stricmp(Rows[Row].Name, Name) == 0)
				{
					return Row;
				}
			}
			return INDEX_NONE;
		}
		bool Chance(float Share) { return Luck.FRand() < Share; }
		double Within(double Most) { return Most * (2.0 * Luck.FRand() - 1.0); }
		template <int32 Count>
		const TCHAR* Any(const TCHAR* const (&Names)[Count]) { return Names[Luck.RandHelper(Count)]; }

		static FBlock StopOf(const FCataclysmTownPieceStop& Stop, const FVector2D& Where, double Yaw, double Scale)
		{
			FBlock Block;
			Block.Middle = Where + Turned(Stop.Middle * Scale, Yaw);
			Block.Half = Stop.Half * Scale;
			Block.Yaw = Yaw + Stop.YawDegrees;
			return Block;
		}

		/** Whether all that stops of a piece has room, `Apart` from what stands. */
		bool HasRoom(int32 Row, const FVector2D& Where, double Yaw, double Scale, double Apart, int32 Group) const
		{
			for (const FCataclysmTownPieceStop& Stop : Rows[Row].Stops)
			{
				const FBlock Mine = StopOf(Stop, Where, Yaw, Scale);
				for (int32 Index = 0; Index < Blocks.Num(); ++Index)
				{
					if (Made.Blocked[Index].Group != Group && Meet(Mine, Blocks[Index], Apart))
					{
						return false;
					}
				}
			}
			return true;
		}

		/** How large its blocks may be where it stands: what its neighbours leave of them. */
		double RoomFor(int32 Row, const FVector2D& Where, double Yaw, double Scale, int32 Group) const
		{
			for (int32 Try = 0; Try < 8 && !HasRoom(Row, Where, Yaw, Scale, -20.0, Group); ++Try)
			{
				Scale *= 0.94;
			}
			return Scale;
		}

		/** Puts one piece up. `StopScale` below `Scale`: a house made larger still stands on its own plot; below 0 it stops nobody. `Squat`: so much of its height. */
		void Put(int32 Row, const FVector2D& Where, double Yaw, double Scale, ECell Kind, int32 Group, double Up = 0.0, double StopScale = 0.0, double Squat = 1.0)
		{
			if (Row == INDEX_NONE)
			{
				return;
			}
			if (Rows[Row].Kind == EKind::Heap)
			{
				// NO HEAP IS SO FLAT that one would ask what stops one there.
				Squat = FMath::Max(Squat, 25.0 / (Rows[Row].High.Z * Scale));
			}
			const FVector Middle = ACataclysmOpenGround::FromTheMiddle(Plan, Where.X / CellCm, Where.Y / CellCm);
			FCataclysmTownPlaced& One = Made.Pieces.AddDefaulted_GetRef();
			One.Row = Row;
			One.Place = FTransform(FRotator(0.0, Yaw, 0.0), Middle + FVector(0.0, 0.0, Up), FVector(Scale, Scale, Scale * Squat));
			One.Group = Group;
			for (const FCataclysmTownPieceStop& Stop : Rows[Row].Stops)
			{
				if (StopScale < 0.0)
				{
					break;
				}
				const FBlock Block = StopOf(Stop, Where, Yaw, StopScale > 0.0 ? StopScale : Scale);
				FCataclysmTownSolid& Blocked = Made.Blocked.AddDefaulted_GetRef();
				Blocked.Foot = ACataclysmOpenGround::FromTheMiddle(Plan, Block.Middle.X / CellCm, Block.Middle.Y / CellCm);
				Blocked.Size = FVector(2.0 * Block.Half.X, 2.0 * Block.Half.Y, Stop.HighCm * Scale * Squat + Up);
				Blocked.YawDegrees = static_cast<float>(Block.Yaw);
				Blocked.Kind = Kind;
				Blocked.Group = Group;
				for (const FVector2D& Corner : {FVector2D(1, 1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(-1, -1), FVector2D(0, 0)})
				{
					Blocked.bOnWalkedGround |= Plan.IsFloor(CellOf(Block.Middle + Turned(Corner * Block.Half * 0.97, Block.Yaw)));
				}
				Blocks.Add(Block);
			}
			const EKind What = Rows[Row].Kind;
			if (What == EKind::GrowthOnGround || What == EKind::GrowthOnWall)
			{
				Made.Dark.Add(FVector3f(static_cast<float>(Where.X), static_cast<float>(Where.Y), 150.0f + 60.0f * static_cast<float>(Scale)));
			}
		}
		void Put(const TCHAR* Name, const FVector2D& Where, double Yaw, double Scale, ECell Kind, int32 Group, double Up = 0.0, double StopScale = 0.0, double Squat = 1.0)
		{
			Put(Find(Name), Where, Yaw, Scale, Kind, Group, Up, StopScale, Squat);
		}

		// ---------------------------------------------------------------- houses

		/** Whether what is drawn of a piece stays off walked ground. */
		bool StaysOff(const FCataclysmTownPieceRow& Row, const FVector2D& Where, double Yaw, double Scale) const
		{
			constexpr int32 Steps = 8;
			for (int32 Step = 0; Step < 4 * Steps; ++Step)
			{
				const double Along = static_cast<double>(Step % Steps) / Steps;
				const int32 Side = Step / Steps;
				const FVector2D In(Side == 0 ? Along : Side == 1 ? 1.0 : Side == 2 ? 1.0 - Along : 0.0, Side == 0 ? 0.0 : Side == 1 ? Along : Side == 2 ? 1.0 : 1.0 - Along);
				const FVector2D Drawn(FMath::Lerp(Row.Low.X * Scale + HangsOverCm, Row.High.X * Scale - HangsOverCm, In.X), FMath::Lerp(Row.Low.Y * Scale + HangsOverCm, Row.High.Y * Scale - HangsOverCm, In.Y));
				if (Plan.IsFloor(CellOf(Where + Turned(Drawn, Yaw))))
				{
					return false;
				}
			}
			return true;
		}

		/** Whether its walls keep out of the cells of what is not a house. */
		bool KeepsItsPlot(const FCataclysmTownPieceRow& Row, const FVector2D& Where, double Yaw, double Scale) const
		{
			for (const FCataclysmTownPieceStop& Stop : Row.Stops)
			{
				for (const FVector2D& Corner : {FVector2D(1, 1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(-1, -1)})
				{
					const ECell There = At(CellOf(Where + Turned((Stop.Half * Scale - FVector2D(14.0, 14.0)) * Corner, Yaw)));
					if (There != ECell::House && There != ECell::Depth && !(Row.Kind == EKind::HouseLow && There == ECell::Ruin))
					{
						return false;
					}
				}
			}
			return true;
		}

		/** The piece of a kind for a plot of these cells that stands farthest from its like, and its quarter turn. */
		int32 Choose(EKind Kind, const FIntPoint& Plot, const FVector2D& Where, int32& Quarter, bool& bOutTwin)
		{
			TArray<int32> Apart;
			int32 Best = INDEX_NONE;
			double Farthest = -1.0;
			for (int32 Row = 0; Row < Rows.Num(); ++Row)
			{
				if (Rows[Row].Kind != Kind || !(Rows[Row].Cells == Plot || Rows[Row].Cells == FIntPoint(Plot.Y, Plot.X)))
				{
					continue;
				}
				double Nearest = 1.0e9;
				for (const FCataclysmTownPlaced& One : Made.Pieces)
				{
					if (One.Row == Row)
					{
						const FVector There = One.Place.GetLocation() - ACataclysmOpenGround::FromTheMiddle(Plan, Where.X / CellCm, Where.Y / CellCm);
						Nearest = FMath::Min(Nearest, There.Size2D());
					}
				}
				if (Nearest >= FCataclysmTownStanding::TwinsApartCm)
				{
					Apart.Add(Row);
				}
				if (Nearest > Farthest)
				{
					Farthest = Nearest;
					Best = Row;
				}
			}
			bOutTwin = Apart.IsEmpty();
			const int32 Found = bOutTwin ? Best : Apart[Luck.RandHelper(Apart.Num())];
			if (Found != INDEX_NONE)
			{
				const bool bSquare = Plot.X == Plot.Y;
				Quarter = bSquare ? Luck.RandHelper(4) : (Rows[Found].Cells == Plot ? 0 : 1) + 2 * Luck.RandHelper(2);
			}
			return Found;
		}

		/** A house, its ruin or its low walls on these cells. */
		void House(const FIntRect& Cells, double Turn, FVector2D Shift, bool bBroken, bool bKeptLow = false)
		{
			const FVector2D Middle = FVector2D(Cells.Min.X + Cells.Max.X, Cells.Min.Y + Cells.Max.Y) * 0.5 * CellCm;
			const FIntPoint Plot(Cells.Width(), Cells.Height());
			const bool bLow = bKeptLow || ACataclysmOpenGround::HidesWalkedGround(Plan, Cells);
			EKind Kind = bLow ? EKind::HouseLow : bBroken ? EKind::HouseRuin : EKind::House;
			int32 Quarter = 0;
			bool bTwin = false;
			int32 Row = Choose(Kind, Plot, Middle, Quarter, bTwin);
			if (!bLow && bTwin)
			{
				// ANOTHER HOUSE OF THIS SIZE, OR ITS RUIN, rather than the same one twice.
				bool bOther = false;
				int32 OtherQuarter = 0;
				const int32 Other = Choose(bBroken ? EKind::House : EKind::HouseRuin, Plot, Middle, OtherQuarter, bOther);
				if (Other != INDEX_NONE && !bOther)
				{
					Row = Other;
					Quarter = OtherQuarter;
				}
			}
			if (Row == INDEX_NONE)
			{
				return;
			}
			Kind = Rows[Row].Kind;
			const double Deep = Rows[Row].High.X - Rows[Row].Low.X, Across = Rows[Row].High.Y - Rows[Row].Low.Y;
			const FVector2D Own = FVector2D(Rows[Row].Cells.X, Rows[Row].Cells.Y) * CellCm - FVector2D(2.0 * PlotInsetCm);
			// THE SMALLER HOUSES ARE MADE TO FILL THEIR PLOT, so that one stands before the wall that stops one.
			double Scale = FMath::Clamp(FMath::Min(Own.X / Deep, Own.Y / Across), 1.0, 1.15);
			const FVector2D Off = FVector2D(Rows[Row].High.X + Rows[Row].Low.X, Rows[Row].High.Y + Rows[Row].Low.Y) * 0.5;
			for (int32 Try = 0; Try < 24; ++Try)
			{
				const double Yaw = 90.0 * Quarter + Turn;
				// WHAT IS DRAWN STANDS IN THE MIDDLE of the plot, a stone that fell to one side included, but the walls no more than 25 cm off it.
				const FVector2D Aside = Turned(FVector2D(FMath::Clamp(-Off.X, -25.0, 25.0), FMath::Clamp(-Off.Y, -25.0, 25.0)), Yaw);
				const double Stops = FMath::Min(Scale, 1.0);
				if ((StaysOff(Rows[Row], Middle + Shift + Aside, Yaw, Scale) && KeepsItsPlot(Rows[Row], Middle + Shift + Aside, Yaw, Stops) && HasRoom(Row, Middle + Shift + Aside, Yaw, Stops, -12.0, 0)) || Try == 23)
				{
					Put(Row, Middle + Shift + Aside, Yaw, Scale, ECell::House, ++Groups, 0.0, RoomFor(Row, Middle + Shift + Aside, Yaw, Stops, 0));
					if (Kind == EKind::HouseRuin && Chance(0.75f))
					{
						// WHAT FELL IN. Without it a ruin's floor looks swept.
						Put(TEXT("heap_3"), Middle + Shift + FVector2D(Within(70.0), Within(70.0)), 360.0 * Luck.FRand(), 1.0, ECell::House, Groups);
					}
					if (Kind != EKind::House)
					{
						Furnish(Rows[Row], Middle + Shift + Aside, Yaw, Kind == EKind::HouseRuin);
					}
					return;
				}
				// TOWARD STRAIGHT AND THE MIDDLE, and then smaller.
				Turn *= 0.7;
				Shift = Shift * 0.7;
				Scale = Try > 9 ? FMath::Max(0.84, Scale - 0.02) : Scale;
			}
		}

		/** Whether an arm that goes round a house may hang over a place: nothing as high as a stall stands there. */
		bool IsUnderAnArm(const FVector2D& Where, double Round) const
		{
			const FVector On = ACataclysmOpenGround::FromTheMiddle(Plan, Where.X / CellCm, Where.Y / CellCm);
			for (const FCataclysmTownPlaced& One : Made.Pieces)
			{
				const FCataclysmTownPieceRow& Row = Rows[One.Row];
				if (Row.Kind != EKind::ArmRoundHouse)
				{
					continue;
				}
				const FVector At = One.Place.InverseTransformPosition(On);
				if (At.X > Row.Low.X - Round && At.X < Row.High.X + Round && At.Y > Row.Low.Y - Round && At.Y < Row.High.Y + Round)
				{
					return true;
				}
			}
			return false;
		}

		/** What lay in a house whose floor is bare now. */
		void Furnish(const FCataclysmTownPieceRow& House, const FVector2D& Middle, double Yaw, bool bHasAWall)
		{
			const FVector2D Half = FVector2D(House.Cells.X, House.Cells.Y) * (0.5 * CellCm) - FVector2D(PlotInsetCm + 78.0);
			if (Half.X < 200.0 || Half.Y < 200.0)
			{
				return;
			}
			if (bHasAWall && Chance(0.45f))
			{
				Put(TEXT("hearth"), Middle + Turned(FVector2D(Half.X - 52.0, Within(Half.Y - 120.0)), Yaw), Yaw, 1.0, ECell::House, Groups);
			}
			if (Chance(0.5f))
			{
				Put(Any({TEXT("fill_heap"), TEXT("fill_slates"), TEXT("fill_rafters")}), Middle + Turned(FVector2D(-Half.X + 150.0, Within(FMath::Max(0.0, Half.Y - 215.0))), Yaw), Yaw + 180.0 * Luck.RandHelper(2), 1.0, ECell::House, Groups);
			}
			if (bHasAWall && Chance(0.3f))
			{
				Put(TEXT("bed"), Middle + Turned(FVector2D(-Half.X + 130.0, (Chance(0.5f) ? 1.0 : -1.0) * (Half.Y - 60.0)), Yaw), Yaw + 90.0, 0.95, ECell::House, Groups);
			}
		}

		/** The plan's plots: one house, two, or one and a low wall. */
		void Houses()
		{
			for (const FCataclysmTownHouse& One : Town.Houses)
			{
				const FIntRect& C = One.Cells;
				if (Embraced.Contains(C.Min))
				{
					continue;
				}
				const FVector2D Middle = FVector2D(C.Min.X + C.Max.X, C.Min.Y + C.Max.Y) * 0.5 * CellCm;
				const FVector2D Shift = FVector2D(One.MiddleCm.X, One.MiddleCm.Y) - Middle;
				const auto Ruined = [&]() { return One.bBroken || Chance(0.20f); };
				const double Turn = One.TurnDegrees;
				if (C.Width() == 4 && C.Height() == 3)
				{
					House(FIntRect(C.Min, FIntPoint(C.Min.X + 2, C.Max.Y)), Turn, Shift, Ruined());
					House(FIntRect(FIntPoint(C.Min.X + 2, C.Min.Y), C.Max), Within(4.0), FVector2D(Within(20.0), Within(20.0)), Ruined());
				}
				else if (C.Width() == 3 && C.Height() == 4)
				{
					House(FIntRect(C.Min, FIntPoint(C.Max.X, C.Min.Y + 2)), Turn, Shift, Ruined());
					House(FIntRect(FIntPoint(C.Min.X, C.Min.Y + 2), C.Max), Within(4.0), FVector2D(Within(20.0), Within(20.0)), Ruined());
				}
				else if (C.Width() == 3 && C.Height() == 3)
				{
					// WHERE THE WHOLE PLOT WOULD BE LOW, the house stands at the front and the low part behind it: four metres, more than a house hides.
					const bool bBehind = ACataclysmOpenGround::HidesWalkedGround(Plan, C);
					FIntRect Low = C, Tall = C;
					if (bBehind || Chance(0.35f))
					{
						Tall.Max.X = Low.Min.X = C.Min.X + 2;
					}
					else if (Chance(0.35f))
					{
						Low.Max.X = Tall.Min.X = C.Min.X + 1;
					}
					else if (Chance(0.5f))
					{
						Tall.Max.Y = Low.Min.Y = C.Min.Y + 2;
					}
					else
					{
						Low.Max.Y = Tall.Min.Y = C.Min.Y + 1;
					}
					House(Tall, Turn, Shift * 0.5, Ruined());
					Strip(Low);
				}
				else if (C.Width() == 3 && ACataclysmOpenGround::HidesWalkedGround(Plan, C) && Chance(0.7f))
				{
					// AS ABOVE: a smaller house at the front, and what is low behind it.
					House(FIntRect(C.Min, FIntPoint(C.Min.X + 2, C.Max.Y)), Turn * 0.5, FVector2D::ZeroVector, Ruined());
					Rubble(FIntRect(FIntPoint(C.Min.X + 2, C.Min.Y), C.Max));
				}
				else if (C.Width() == 2 && C.Height() == 3 && ACataclysmOpenGround::HidesWalkedGround(Plan, C) && Chance(0.5f))
				{
					const int32 Across = C.Min.Y + (Chance(0.5f) ? 1 : 2);
					const FIntRect Left(C.Min, FIntPoint(C.Max.X, Across)), Right(FIntPoint(C.Min.X, Across), C.Max);
					House(Left.Height() == 2 ? Left : Right, Turn * 0.5, FVector2D::ZeroVector, false);
					Rubble(Left.Height() == 2 ? Right : Left);
				}
				else
				{
					House(C, Turn, Shift, Ruined());
				}
			}
		}

		/** Three cells in a row: low walls on two of them and a heap on the third. */
		void Strip(const FIntRect& Cells)
		{
			const bool bAlongX = Cells.Width() > Cells.Height();
			const FIntPoint Step = bAlongX ? FIntPoint(1, 0) : FIntPoint(0, 1);
			const int32 First = Luck.RandHelper(2);
			Rubble(FIntRect(Cells.Min + Step * First, Cells.Min + Step * (First + 1) + FIntPoint(1, 1)));
			Heap(Cells.Min + Step * (First == 0 ? 2 : 0));
		}

		/** What is left of something small, on two cells: its walls, or one long heap, or two. */
		void Rubble(const FIntRect& Cells)
		{
			const float Which = Luck.FRand();
			if (Which < 0.45f)
			{
				House(Cells, Within(3.0), FVector2D::ZeroVector, false, true);
			}
			else if (Which < 0.72f)
			{
				// `heap_1` IS TWICE AS LONG AS WIDE, as two cells are.
				const double Yaw = (Cells.Width() > Cells.Height() ? 90.0 : 0.0) + 180.0 * Luck.RandHelper(2) + Within(2.5);
				const int32 Row = Find(TEXT("heap_1"));
				const FVector2D Off = FVector2D(Rows[Row].High.X + Rows[Row].Low.X, Rows[Row].High.Y + Rows[Row].Low.Y) * 0.66;
				const FVector2D Where = FVector2D(Cells.Min.X + Cells.Max.X, Cells.Min.Y + Cells.Max.Y) * 0.5 * CellCm - Turned(Off, Yaw);
				Put(Row, Where, Yaw, 1.32, ECell::Ruin, ++Groups, 0.0, RoomFor(Row, Where, Yaw, 1.24, 0));
			}
			else
			{
				Heap(Cells.Min);
				Heap(Cells.Max - FIntPoint(1, 1));
			}
		}

		/** What fell, over the whole of one cell. */
		void Heap(const FIntPoint& Cell, int32 Group = 0)
		{
			const int32 Mine = Group ? Group : ++Groups;
			const bool bSecond = Chance(0.5f);
			const int32 Row = Find(bSecond ? TEXT("heap_2") : TEXT("heap_3"));
			// `heap_2` FILLS A CELL, `heap_3` is narrower and is made larger.
			const double Scale = bSecond ? 0.95 : 1.10, Yaw = 90.0 * Luck.RandHelper(4) + Within(5.0);
			const FVector2D Off = FVector2D(Rows[Row].High.X + Rows[Row].Low.X, Rows[Row].High.Y + Rows[Row].Low.Y) * (0.5 * Scale);
			const FVector2D Where = MiddleOf(Cell) - Turned(Off, Yaw);
			Put(Row, Where, Yaw, Scale, ECell::Ruin, Mine, 0.0, RoomFor(Row, Where, Yaw, Scale * 0.94, Mine));
		}

		/** Small pits that were filled and ends of blocks: low walls where two lie side by side, else a heap. */
		void Ruins()
		{
			TArray<FIntPoint> Done;
			// A TOWN HAS ONE WELL, some stalls, some carts.
			int32 Carts = 3, Stalls = 3, Wells = 1;
			for (int32 Index = 0; Index < Town.Cells.Num(); ++Index)
			{
				const FIntPoint Here = Plan.CellAt(Index);
				if (At(Here) != ECell::Ruin || Done.Contains(Here) || Taken.Contains(Here))
				{
					continue;
				}
				bool bPaired = false;
				for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(0, 1)})
				{
					const FIntPoint Next = Here + Step;
					if (!bPaired && At(Next) == ECell::Ruin && !Done.Contains(Next) && !Taken.Contains(Next) && Chance(0.8f))
					{
						const FIntRect Both(Here, Next + FIntPoint(1, 1));
						if (Carts > 0 && Chance(0.35f) && !ACataclysmOpenGround::HidesWalkedGround(Plan, Both))
						{
							// A CART THAT WAS LEFT, its shafts toward +Y.
							const double Yaw = (Step.X ? 90.0 : 0.0) + 180.0 * Luck.RandHelper(2) + Within(9.0);
							const int32 Cart = Find(Any({TEXT("cart"), TEXT("cart_broken")}));
							const FVector2D Where = FVector2D(Both.Min.X + Both.Max.X, Both.Min.Y + Both.Max.Y) * 0.5 * CellCm - Turned(FVector2D(0.0, 78.0), Yaw);
							if (!IsUnderAnArm(Where, 240.0) && HasRoom(Cart, Where, Yaw, 1.0, 4.0, 0))
							{
								Put(Cart, Where, Yaw, 1.0, ECell::Ruin, ++Groups);
								--Carts;
							}
							else
							{
								Rubble(Both);
							}
						}
						else
						{
							Rubble(Both);
						}
						Done.Add(Next);
						bPaired = true;
					}
				}
				if (!bPaired && Wells + Stalls > 0 && Chance(0.40f) && !IsLow(Here))
				{
					// A STALL OR A WELL, where nothing walked lies behind it.
					const bool bWell = Wells > 0 && (Stalls == 0 || Chance(0.4f));
					const int32 Row = Find(bWell ? TEXT("well") : Any({TEXT("stall"), TEXT("stall_fallen")}));
					const double Yaw = Within(12.0);
					if (!IsUnderAnArm(MiddleOf(Here), 150.0) && HasRoom(Row, MiddleOf(Here), Yaw, 1.1, 4.0, 0))
					{
						Put(Row, MiddleOf(Here), Yaw, 1.1, ECell::Ruin, ++Groups);
						--(bWell ? Wells : Stalls);
					}
					else
					{
						Heap(Here);
					}
				}
				else if (!bPaired)
				{
					Heap(Here);
				}
			}
		}

		// ---------------------------------------------------------------- walls

		/** Whether a wall on this cell is tall. */
		bool IsTall(const FIntPoint& Cell) const
		{
			return At(Cell) == ECell::Wall && !IsLow(Cell) && (PlaceOf(Cell) == ECataclysmTownPlace::Chapel || PlaceOf(Cell) == ECataclysmTownPlace::Gate);
		}

		/** Whether what is built there is as high as a wall: the corner between a high wall and a low one is low. */
		bool StandsTall(const FIntPoint& Cell) const
		{
			if (!IsTall(Cell))
			{
				return false;
			}
			bool bCorner = true, bHigh = true;
			for (const FIntPoint& Way : Ways)
			{
				bCorner &= !Plan.IsFloor(Cell + Way) || (Town.ChapelRoom.Area() > 0 && PlaceOf(Cell) == ECataclysmTownPlace::Chapel && !Town.ChapelRoom.Contains(Cell + Way));
				bHigh &= At(Cell + Way) != ECell::Wall || IsTall(Cell + Way);
			}
			return !bCorner || bHigh;
		}

		/** What lies at the foot of a wall on the side nobody can walk to, up to the line that stops one. `Out` is the way from the wall to there. */
		void AtTheFootOf(const FIntPoint& Cell, const FIntPoint& OutWay, int32 Group, bool bButtress)
		{
			const FVector2D Out(OutWay.X, OutWay.Y), Along(-Out.Y, Out.X), Middle = MiddleOf(Cell);
			const double Yaw = YawOf(-Out);
			if (bButtress)
			{
				for (const double Side : {-1.0, 1.0})
				{
					Put(TEXT("heap_3"), Middle + Out * 62.0 + Along * (Side * 119.0), Yaw + 180.0 * Luck.RandHelper(2) + Within(4.0), 0.60 + 0.06 * Luck.FRand(), ECell::Ruin, Group);
				}
				return;
			}
			if (Chance(0.55f))
			{
				Put(TEXT("heap_1"), Middle + Out * 84.0, Yaw + 180.0 * Luck.RandHelper(2) + Within(3.0), 0.70, ECell::Ruin, Group);
				if (Chance(0.5f))
				{
					Put(Any({TEXT("growth_ground_2"), TEXT("growth_ground_4")}), Middle - Out * 60.0 + Along * Within(90.0), 360.0 * Luck.FRand(), 0.8, ECell::Ruin, Group);
				}
			}
			else
			{
				Put(TEXT("heap_2"), Middle + Out * 40.0, Yaw + 180.0 * Luck.RandHelper(2) + Within(4.0), 0.74, ECell::Ruin, Group);
			}
		}

		/** A wall along one side of its cell: `In` is the way to the side it is seen from. */
		void WallAlong(const FIntPoint& Cell, const FIntPoint& InWay, int32 Group)
		{
			const FVector2D In(InWay.X, InWay.Y), Along(-In.Y, In.X);
			const FVector2D Where = MiddleOf(Cell) + In * CataclysmTownPieces::WallAsideCm;
			const double Yaw = YawOf(In);
			if (!IsTall(Cell))
			{
				Put(Any({TEXT("wall_knee_1"), TEXT("wall_knee_2")}), Where, Yaw + 180.0 * Luck.RandHelper(2), 1.0, ECell::Wall, Group);
				return;
			}
			// BESIDE A LOW WALL OR NONE IT IS TORN DOWN TO IT: its broken end lies toward +Y.
			const FIntPoint Side(static_cast<int32>(Along.X), static_cast<int32>(Along.Y));
			const bool bEndsHere = !StandsTall(Cell + Side), bEndsThere = !StandsTall(Cell - Side);
			if (bEndsHere || bEndsThere)
			{
				Put(TEXT("wall_torn"), Where, Yaw + (bEndsHere ? 0.0 : 180.0), 1.0, ECell::Wall, Group);
			}
			else
			{
				const float Which = Luck.FRand();
				Put(Which < 0.36f ? TEXT("wall_whole_1") : Which < 0.68f ? TEXT("wall_whole_2") : TEXT("wall_window"), Where, Yaw + 180.0 * Luck.RandHelper(2), 1.0, ECell::Wall, Group);
				// RAFTERS only on the far wall: there they lean toward the camera and hide nothing but their own wall.
				if (InWay.X < 0 && Chance(0.35f))
				{
					Put(TEXT("rafters"), Where, Yaw, 1.0, ECell::Wall, Group);
				}
			}
		}

		/** Every wall of the plan. All of them are one group: they are built into each other. */
		void Walls()
		{
			const int32 Mine = ++Groups;
			for (int32 Index = 0; Index < Town.Cells.Num(); ++Index)
			{
				const FIntPoint Here = Plan.CellAt(Index);
				if (At(Here) != ECell::Wall)
				{
					continue;
				}
				const ECataclysmTownPlace Place = PlaceOf(Here);
				const bool bChapel = Place == ECataclysmTownPlace::Chapel, bGate = Place == ECataclysmTownPlace::Gate;
				TArray<FIntPoint> Inside, Outside;
				for (const FIntPoint& Way : Ways)
				{
					const bool bWalked = Plan.IsFloor(Here + Way);
					// A CHAPEL'S WALL IS SEEN FROM THE INSIDE. Any other wall has a face wherever one walks up to it.
					const bool bInside = bWalked && (bChapel ? Town.ChapelRoom.Contains(Here + Way) : !bGate || PlaceOf(Here + Way) == Place);
					if (bInside)
					{
						Inside.Add(Way);
					}
					else if (bWalked || (bChapel && IsDepth(Here + Way)))
					{
						Outside.Add(Way);
					}
				}
				const bool bBesideTheDoor = bChapel && FMath::Abs(Here.X - Town.ChapelDoor.X) + FMath::Abs(Here.Y - Town.ChapelDoor.Y) == 2
					&& (Here.X == Town.ChapelDoor.X || Here.Y == Town.ChapelDoor.Y);
				for (const FIntPoint& In : Inside)
				{
					const FVector2D Way(In.X, In.Y), Along(-Way.Y, Way.X);
					const FVector2D Where = MiddleOf(Here) + Way * CataclysmTownPieces::WallAsideCm;
					if (bBesideTheDoor)
					{
						// ITS DRESSED END LIES TOWARD +Y, and the doorway is there or on the other side.
						const FVector2D ToTheDoor = MiddleOf(Town.ChapelDoor) - MiddleOf(Here);
						const bool bPlusY = ToTheDoor.X * Along.X + ToTheDoor.Y * Along.Y > 0.0;
						Put(IsTall(Here) ? TEXT("door_side") : TEXT("door_low"), Where + Along * (bPlusY ? 20.0 : -20.0), YawOf(Way) + (bPlusY ? 0.0 : 180.0), 1.0, ECell::Wall, Mine);
					}
					else if (bGate && Here + In == Plan.Entrance && IsTall(Here))
					{
						Put(TEXT("doorway"), Where, YawOf(Way), 1.0, ECell::Wall, Mine);
					}
					else
					{
						WallAlong(Here, In, Mine);
					}
				}
				bool bFilled = false;
				if (bChapel && Inside.Num() == 1)
				{
					const FIntPoint Out(-Inside[0].X, -Inside[0].Y);
					const bool bButtress = IsTall(Here) && !bBesideTheDoor && (Here.X + Here.Y) % 2 == 0;
					if (bButtress)
					{
						Put(TEXT("buttress"), MiddleOf(Here) + FVector2D(Inside[0].X, Inside[0].Y) * (CataclysmTownPieces::WallAsideCm - 39.0), YawOf(FVector2D(Inside[0].X, Inside[0].Y)), 1.0, ECell::Wall, Mine);
					}
					if (Outside.Contains(Out))
					{
						AtTheFootOf(Here, Out, Mine, bButtress);
						bFilled = true;
					}
				}
				if (Inside.IsEmpty())
				{
					Corner(Here, bChapel, bGate, Mine);
				}
				if (!bFilled && !Outside.IsEmpty() && Inside.Num() != 1 && !Taken.Contains(Here))
				{
					// WHERE TWO WALLS MEET, one cannot walk up to them from outside: stones lie there.
					FVector2D Out = FVector2D::ZeroVector;
					for (const FIntPoint& Way : Outside)
					{
						Out = Out + FVector2D(Way.X, Way.Y);
					}
					Put(TEXT("heap_2"), MiddleOf(Here) + Out * 34.0, 90.0 * Luck.RandHelper(4) + Within(5.0), 0.78, ECell::Ruin, Mine);
				}
				else if (bGate && Inside.IsEmpty() && !Taken.Contains(Here) && Chance(0.55f))
				{
					Heap(Here, Mine);
				}
			}
		}

		/** A wall's cell with no walked cell at its side but one across its corner: what joins the two walls that meet there. */
		void Corner(const FIntPoint& Cell, bool bChapel, bool bGate, int32 Group)
		{
			for (const FIntPoint& Across : {FIntPoint(1, 1), FIntPoint(1, -1), FIntPoint(-1, 1), FIntPoint(-1, -1)})
			{
				const FIntPoint ByX = Cell + FIntPoint(Across.X, 0), ByY = Cell + FIntPoint(0, Across.Y), There = Cell + Across;
				if (!Plan.IsFloor(There) || At(ByX) != ECell::Wall || At(ByY) != ECell::Wall || (bChapel && !Town.ChapelRoom.Contains(There)))
				{
					continue;
				}
				const FVector2D Where = MiddleOf(Cell) + FVector2D(Across.X, Across.Y) * CataclysmTownPieces::WallAsideCm;
				// ITS ARMS REACH ALONG +X AND -Y: the one of the two ways whose right side is the other.
				const FVector2D First(Across.X, 0.0), Second(0.0, Across.Y);
				const bool bFirst = First.Y == Second.X && -First.X == Second.Y;
				Put((bChapel || bGate) && IsTall(ByX) && IsTall(ByY) ? TEXT("corner_tall") : TEXT("corner_low"), Where, YawOf(bFirst ? First : Second), 1.0, ECell::Wall, Group);
			}
		}

		// ---------------------------------------------------------------- what stands on single cells

		void Singles()
		{
			for (int32 Index = 0; Index < Town.Cells.Num(); ++Index)
			{
				const FIntPoint Here = Plan.CellAt(Index);
				const FVector2D Middle = MiddleOf(Here);
				switch (At(Here))
				{
				case ECell::Column:
				{
					// IN WHAT FELL FROM IT, which fills the cell nobody can walk on.
					Heap(Here);
					const bool bTall = !IsLow(Here);
					Put(bTall ? TEXT("column_standing") : Any({TEXT("column_broken_1"), TEXT("column_broken_2")}), Middle, Within(8.0), 1.0, ECell::Column, Groups);
					if (!bTall)
					{
						Put(Any({TEXT("drum_1"), TEXT("drum_2")}), Middle + Turned(FVector2D(105.0, 0.0), 360.0 * Luck.FRand()), 360.0 * Luck.FRand(), 1.0, ECell::Column, Groups, 14.0);
					}
					break;
				}
				case ECell::Tomb:
				{
					// TWO GRAVES SIDE BY SIDE fill the cell better than one.
					++Groups;
					const double Yaw = 90.0 * Luck.RandHelper(2) + Within(3.0);
					const int32 First = Luck.RandHelper(2);
					for (const double Side : {-1.0, 1.0})
					{
						Put((Side > 0.0) == (First == 0) ? TEXT("tomb_1") : TEXT("tomb_2"), Middle + Turned(FVector2D(Side * 95.0, Within(6.0)), Yaw), Yaw + (Side > 0.0 ? 180.0 : 0.0) + Within(3.0), 1.16, ECell::Tomb, Groups, 0.0, 0.0, 0.84);
					}
					break;
				}
				case ECell::Fountain:
					if (Here == Town.Fountain)
					{
						// LARGER THAN IT WAS DRAWN: two cells by two are closed for it.
						constexpr double Scale = 1.55;
						const FVector2D Where = FVector2D(Here.X + 1.0, Here.Y + 1.0) * CellCm + FVector2D(18.0, -8.0);
						++Groups;
						Put(TEXT("fountain"), Where, 0.0, Scale, ECell::Fountain, Groups);
						Put(TEXT("fountain_eye"), Where, 0.0, Scale, ECell::Fountain, Groups, 0.0, -1.0);
					}
					break;
				default:
					break;
				}
			}
		}

		// ---------------------------------------------------------------- the chapel's inside

		/** Whether the four cells round a corner of cells are walked on. */
		bool IsOpenRound(const FVector2D& Where) const
		{
			for (const FVector2D& Off : {FVector2D(1, 1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(-1, -1)})
			{
				if (!Plan.IsFloor(CellOf(Where + Off)))
				{
					return false;
				}
			}
			return true;
		}

		void Chapel()
		{
			const FIntRect& Room = Town.ChapelRoom;
			const FIntPoint Door = Town.ChapelDoor;
			if (Room.Area() <= 0)
			{
				return;
			}
			const FIntPoint InWay = Door.Y < Room.Min.Y ? FIntPoint(0, 1) : Door.Y >= Room.Max.Y ? FIntPoint(0, -1) : Door.X < Room.Min.X ? FIntPoint(1, 0) : FIntPoint(-1, 0);
			const FVector2D In(InWay.X, InWay.Y), Across(InWay.X == 0 ? 1.0 : 0.0, InWay.X == 0 ? 0.0 : 1.0);
			const int32 Deep = InWay.X == 0 ? Room.Height() : Room.Width(), Wide = InWay.X == 0 ? Room.Width() : Room.Height();
			const FVector2D Start = FVector2D(InWay.X < 0 ? Room.Max.X : Room.Min.X, InWay.Y < 0 ? Room.Max.Y : Room.Min.Y) * CellCm;
			const auto There = [&](double U, double V) { return Start + Across * (U * CellCm) + In * (V * CellCm); };
			const FVector2D Stairs = MiddleOf(Plan.Exit);
			const auto IsFree = [&](const FVector2D& Where) { return (Where - Stairs).Size() > 520.0; };

			// STEPS in the doorway, half sunk: one walks over them.
			for (int32 Cell = -1; Cell <= 1; ++Cell)
			{
				// CLOSER THAN A CELL: the slabs themselves are 30 cm shorter than their piece.
				const FVector2D Where = MiddleOf(Door) + Across * (Cell * (CellCm - 32.0)) + In * CataclysmTownPieces::WallAsideCm;
				Put(TEXT("door_steps"), Where, YawOf(In), 1.0, ECell::Ground, ++Groups, -9.0);
			}

			// TWO ROWS OF COLUMNS, on the corners of cells, so that every cell's middle stays free. One stands only where a single cell lies behind it.
			const int32 Aside = Wide >= 10 ? 2 : 1;
			TArray<FVector2D> Columns;
			int32 Farther = 0;
			const auto HasOneCellBehind = [this](const FVector2D& Where)
			{
				const FVector2D Behind = Where + FVector2D(1.5 * CellCm, 0.0);
				return !Plan.IsFloor(CellOf(Behind + FVector2D(0.0, 50.0))) && !Plan.IsFloor(CellOf(Behind - FVector2D(0.0, 50.0)));
			};
			for (const int32 U : {Aside, Wide - Aside})
			{
				for (int32 V = 2; V < Deep; V += 2)
				{
					const FVector2D Where = There(U, V);
					if (IsOpenRound(Where) && IsFree(Where))
					{
						Columns.Add(Where);
						Farther += HasOneCellBehind(Where) ? 1 : 0;
					}
				}
			}
			// WHERE NONE HAS THAT, two of them stand all the same: a shaft of 60 cm, not a house.
			int32 Anyway = Farther == 0 ? 2 : 0;
			{
				for (const FVector2D& Where : Columns)
				{
					const int32 Mine = ++Groups;
					const bool bMay = HasOneCellBehind(Where), bStands = bMay ? Chance(0.75f) : Anyway > 0 && Chance(0.35f);
					Anyway -= bStands && !bMay ? 1 : 0;
					Put(bStands ? TEXT("column_standing") : Any({TEXT("column_broken_1"), TEXT("column_broken_2")}), Where, 90.0 * Luck.RandHelper(4) + Within(4.0), 1.0, ECell::Column, Mine);
					if (!bStands && Chance(0.65f))
					{
						// ITS DRUM LIES IN THE ROW, touching it: no gap a body could be caught in, and between two cells.
						Put(Any({TEXT("drum_1"), TEXT("drum_2")}), Where + In * (Chance(0.5f) ? 82.0 : -82.0), YawOf(In) + Within(8.0), 1.0, ECell::Column, Mine, -4.0);
					}
				}
			}

			// THE ALTAR at the far end, before the middle of its wall.
			{
				const FVector2D Where = There(Wide * 0.5, Deep) - In * 76.0;
				if (IsFree(Where))
				{
					Put(TEXT("altar"), Where, YawOf(In), 1.0, ECell::Ground, ++Groups);
				}
			}

			// WHAT BREEDS: along the side wall whose face the camera sees, if one of the two is, else along either.
			const double Side = InWay.X == 0 ? 1.0 : Chance(0.5f) ? 1.0 : -1.0;
			const auto BesideAWall = [&](double Which, double V)
			{
				const FVector2D Foot = There(Which > 0.0 ? Wide : 0.0, V);
				return Plan.IsFloor(CellOf(Foot - Across * (Which * 50.0) + In * 50.0)) && Plan.IsFloor(CellOf(Foot - Across * (Which * 50.0) - In * 50.0))
					&& At(CellOf(Foot + Across * (Which * 50.0) + In * 50.0)) == ECell::Wall && At(CellOf(Foot + Across * (Which * 50.0) - In * 50.0)) == ECell::Wall;
			};
			TArray<int32> Along;
			for (int32 V = 1; V < Deep; ++V)
			{
				if (BesideAWall(Side, V))
				{
					Along.Add(V);
				}
			}
			if (!Along.IsEmpty())
			{
				const int32 Mine = ++Groups;
				const int32 At0 = Along[Luck.RandHelper(Along.Num())];
				const double From = (Along[0] - 0.8) * CellCm, To = (Along.Last() + 0.8) * CellCm;
				const FVector2D ToTheWall = Across * Side;
				const auto OnTheWall = [&](double Far) { return Start + Across * ((Side > 0.0 ? Wide : 0.0) * CellCm) + In * Far; };
				for (int32 Patch = -1; Patch <= 1; ++Patch)
				{
					const double Far = At0 * CellCm + Patch * 265.0;
					if (Far < From + 90.0 || Far > To - 90.0)
					{
						continue;
					}
					const FVector2D Foot = OnTheWall(Far);
					Put(Patch == 0 ? TEXT("growth_wall_1") : Any({TEXT("growth_wall_2"), TEXT("growth_wall_3")}), Foot - ToTheWall * 4.0, YawOf(ToTheWall), IsTall(CellOf(Foot + ToTheWall * 50.0)) ? 1.0 : 0.42, ECell::Wall, Mine);
					Put(Patch == 0 ? TEXT("growth_ground_1") : TEXT("growth_ground_3"), Foot - ToTheWall * 120.0, Patch == 0 ? 360.0 * Luck.FRand() : YawOf(ToTheWall), 1.0, ECell::Ground, Mine);
				}
				Put(TEXT("slime_1"), OnTheWall(At0 * CellCm + Within(150.0)) - ToTheWall * 190.0, 360.0 * Luck.FRand(), 1.1, ECell::Ground, Mine);
				// IN NESTS OF EVERY SIZE, as on the approved picture, and never a row: a few large ones at the wall, lesser ones round them, small ones before them.
				double Nests[3];
				for (int32 Nest = 0; Nest < 3; ++Nest)
				{
					Nests[Nest] = At0 * CellCm + (Nest - 1) * 250.0 + Within(90.0);
				}
				for (int32 Size = 0; Size < 3; ++Size)
				{
					const double Least[] = {1.15, 0.70, 0.36}, Most[] = {1.48, 1.00, 0.60}, Spread[] = {60.0, 110.0, 165.0};
					const int32 Many[] = {4, 8, 13};
					int32 Sacs = 0;
					for (int32 Try = 0; Try < 80 && Sacs < Many[Size]; ++Try)
					{
						const double Scale = FMath::Lerp(Least[Size], Most[Size], static_cast<double>(Luck.FRand()));
						const double Far = Nests[Luck.RandHelper(3)] + Within(Spread[Size]) + Within(0.5 * Spread[Size]), Off = 38.0 * Scale + 4.0 + FMath::Max(0.0, 112.0 - 80.0 * Scale) * Luck.FRand();
						const FVector2D Where = OnTheWall(Far) - ToTheWall * Off;
						const int32 Row = Find(Any({TEXT("sac_1"), TEXT("sac_2"), TEXT("sac_3")}));
						// THEY TOUCH AND NONE IS IN ANOTHER: their own group counts here.
						if (Far < From || Far > To || !HasRoom(Row, Where, 0.0, Scale, -4.0, 0))
						{
							continue;
						}
						Put(Row, Where, Within(12.0), Scale, ECell::Ground, Mine);
						++Sacs;
						if (Size < 2 && Chance(0.3f))
						{
							Put(TEXT("slime_2"), Where + ToTheWall * 20.0, Within(20.0), Scale, ECell::Ground, Mine);
						}
					}
				}
			}

			// TWO TOMBS at the other side wall, on the lines between cells.
			int32 Tombs = 0;
			for (int32 V = 3; V < Deep && Tombs < 2; V += 2)
			{
				const FVector2D ToTheWall = Across * -Side, Where = There(Side > 0.0 ? 0.0 : Wide, V) - ToTheWall * 62.0;
				const TCHAR* const Name = Tombs == 0 ? TEXT("tomb_2") : TEXT("tomb_1");
				if (BesideAWall(-Side, V) && IsFree(Where) && HasRoom(Find(Name), Where, YawOf(ToTheWall), 1.0, 130.0, 0))
				{
					Put(Name, Where, YawOf(ToTheWall), 1.0, ECell::Tomb, ++Groups);
					++Tombs;
				}
			}
		}

		// ---------------------------------------------------------------- the black arms

		bool IsAlone(const FVector2D& Where, double Apart) const
		{
			for (const FVector2D& Arm : Arms)
			{
				if ((Arm - Where).Size() < Apart)
				{
					return false;
				}
			}
			return true;
		}

		/** A house with an arm round it: before the other houses, because the arm was made for these. */
		void ArmsRoundHouses()
		{
			int32 Round = 0;
			for (const FCataclysmTownHouse& One : Town.Houses)
			{
				const FIntRect& C = One.Cells;
				if (Round >= 2 || C.Width() != 2 || C.Height() != 2 || ACataclysmOpenGround::HidesWalkedGround(Plan, C))
				{
					continue;
				}
				const FVector2D Middle = FVector2D(C.Min.X + C.Max.X, C.Min.Y + C.Max.Y) * 0.5 * CellCm;
				const auto Deep = [this](int32 X, int32 Y) { return IsDepth(FIntPoint(X, Y)); };
				const auto IsClear = [this](const FIntPoint& Cell) { return At(Cell) != ECell::House && At(Cell) != ECell::Wall && At(Cell) != ECell::Tomb; };
				// THE FIRST COMES UP BEHIND THE HOUSE and lies along its -Y side to its front; the second comes up at the far corner of +Y and lies over the roof.
				const bool bFirst = Deep(C.Max.X, C.Min.Y) && Deep(C.Max.X + 1, C.Min.Y) && Deep(C.Max.X, C.Min.Y - 1) && Deep(C.Max.X + 1, C.Min.Y - 1) && !Plan.IsFloor(FIntPoint(C.Max.X + 2, C.Min.Y))
					&& IsClear(FIntPoint(C.Min.X - 1, C.Min.Y - 1)) && IsClear(FIntPoint(C.Min.X, C.Min.Y - 1)) && IsClear(FIntPoint(C.Min.X + 1, C.Min.Y - 1)) && IsClear(FIntPoint(C.Min.X - 1, C.Min.Y));
				const bool bSecond = Deep(C.Max.X, C.Max.Y) && Deep(C.Max.X, C.Max.Y - 1) && Deep(C.Max.X, C.Max.Y + 1) && Deep(C.Max.X - 1, C.Max.Y + 1) && Deep(C.Max.X - 1, C.Max.Y)
					&& !Plan.IsFloor(FIntPoint(C.Max.X + 1, C.Max.Y)) && !Plan.IsFloor(FIntPoint(C.Max.X + 1, C.Max.Y - 1));
				if ((!bFirst && !bSecond) || !IsAlone(Middle, FCataclysmTownStanding::ArmsApartCm))
				{
					continue;
				}
				const bool bTakeFirst = bFirst && (!bSecond || Chance(0.5f));
				const TCHAR* const Names[3] = {TEXT("house_4"), TEXT("house_6"), TEXT("house_5")};
				int32 House = INDEX_NONE;
				for (int32 Try = 0, At0 = Luck.RandHelper(2); Try < (bTakeFirst ? 3 : 2) && House == INDEX_NONE; ++Try)
				{
					const int32 Row = Find(Names[Try == 2 ? 2 : (At0 + Try) % 2]);
					House = StaysOff(Rows[Row], Middle, 0.0, 1.0) ? Row : INDEX_NONE;
				}
				if (House == INDEX_NONE)
				{
					continue;
				}
				const int32 Mine = ++Groups;
				Put(House, Middle, 0.0, 1.0, ECell::House, Mine);
				Put(bTakeFirst ? TEXT("arm_house_1") : TEXT("arm_house_2"), Middle, 0.0, 1.0, ECell::Depth, Mine);
				const FVector2D Foot = Middle + (bTakeFirst ? FVector2D(-330.0, -380.0) : FVector2D(190.0, 430.0));
				Put(TEXT("growth_ground_1"), Foot, 360.0 * Luck.FRand(), 1.0, ECell::Depth, Mine);
				Put(TEXT("growth_ground_3"), Middle + (bTakeFirst ? FVector2D(-60.0, -410.0) : FVector2D(-60.0, 420.0)), 90.0, 0.9, ECell::Depth, Mine);
				Arms.Add(Middle);
				Embraced.Add(C.Min);
				Taken.Add(FIntPoint(C.Min.X - 1, bTakeFirst ? C.Min.Y : C.Max.Y - 1));
				for (int32 X = C.Min.X - 1; X <= C.Max.X; ++X)
				{
					Taken.Add(FIntPoint(X, bTakeFirst ? C.Min.Y - 1 : C.Max.Y));
				}
				++Round;
			}
		}

		/** Arms over the edge and out of the depth, where the depth lies behind the ground as the camera sees it. */
		void ArmsAtTheEdge()
		{
			struct FSpot
			{
				FIntPoint Ground;
				bool bLies = false;
				/** Room for the one arm that is narrow. */
				bool bNarrow = false;
				/** The depth is on its -Y side: the sun goes toward +Y, so an arm there lays its shadow over the way. */
				bool bAside = false;
			};
			TArray<FSpot> Spots;
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				const FIntPoint Here = Plan.CellAt(Index);
				if (!Plan.IsFloor(Here))
				{
					continue;
				}
				bool bAside = Here != Plan.Entrance && Here != Plan.Exit;
				for (int32 X = -1; X <= 2; ++X)
				{
					bAside &= IsDepth(Here + FIntPoint(X, -1)) && (X < 0 || X > 1 || IsDepth(Here + FIntPoint(X, -2)));
				}
				if (bAside)
				{
					FSpot& Spot = Spots.AddDefaulted_GetRef();
					Spot.Ground = Here;
					Spot.bAside = true;
				}
				bool bDeep = true;
				for (int32 X = 1; X <= 2; ++X)
				{
					for (int32 Y = -1; Y <= 1; ++Y)
					{
						bDeep &= IsDepth(Here + FIntPoint(X, Y));
					}
				}
				const bool bNarrow = !bDeep && IsDepth(Here + FIntPoint(1, 0)) && IsDepth(Here + FIntPoint(2, 0));
				if ((!bDeep && !bNarrow) || Plan.IsFloor(Here + FIntPoint(3, 0)))
				{
					continue;
				}
				// IT LIES ONLY WHERE THE GROUND IS WIDER THAN A STREET, and its edge straight for three cells.
				FSpot Spot;
				Spot.Ground = Here;
				Spot.bNarrow = bNarrow;
				Spot.bLies = bDeep;
				for (int32 X = 0; X <= 4; ++X)
				{
					for (int32 Y = -1; Y <= 1; ++Y)
					{
						Spot.bLies &= Plan.IsFloor(Here - FIntPoint(X, Y)) && Here - FIntPoint(X, Y) != Plan.Entrance && Here - FIntPoint(X, Y) != Plan.Exit;
					}
				}
				Spots.Add(Spot);
			}
			// IN AN ORDER OF CHANCE, the places where one can lie first: there are few.
			for (int32 Index = Spots.Num() - 1; Index > 0; --Index)
			{
				Spots.Swap(Index, Luck.RandHelper(Index + 1));
			}
			int32 Lying = 0, Aside = 0, Last = INDEX_NONE;
			// FIRST those that lie, then up to three beside a way, then the others.
			for (int32 Round = -1; Round < 4; ++Round)
			{
				for (const FSpot& Spot : Spots)
				{
					// A FLOOR WITH FEW EDGES has them closer together, and where the depth is a narrow cleft.
					const double Apart = (Round < 2 ? 1.0 : Round == 2 ? 0.8 : 0.6) * FCataclysmTownStanding::ArmsApartCm;
					const bool bLies = Round == -1;
					const FVector2D Edge = MiddleOf(Spot.Ground) + (Spot.bAside ? FVector2D(0.0, -0.5 * CellCm) : FVector2D(0.5 * CellCm, 0.0));
					if ((bLies && (!Spot.bLies || Lying >= 3)) || (Round == 0 && (!Spot.bAside || Aside >= 3)) || (Spot.bNarrow && Round < 3) || (Round >= 2 && Arms.Num() >= 4) || Arms.Num() >= FCataclysmTownStanding::MostArms || !IsAlone(Edge, Apart))
					{
						continue;
					}
					const int32 Mine = Groups + 1;
					if (bLies)
					{
						constexpr double Scale = 0.85;
						const int32 Row = Find(Any({TEXT("arm_edge_1"), TEXT("arm_edge_2")}));
						const FVector2D Where = Edge + FVector2D(92.0, 0.0);
						const double Yaw = Within(6.0);
						if (!HasRoom(Row, Where, Yaw, Scale, 150.0, 0))
						{
							continue;
						}
						++Groups;
						Put(Row, Where, Yaw, Scale, ECell::Depth, Mine);
						Put(TEXT("growth_ground_1"), Edge - FVector2D(30.0, 60.0), 360.0 * Luck.FRand(), 1.0, ECell::Depth, Mine);
						Put(TEXT("growth_ground_2"), Edge - FVector2D(10.0, -150.0), 360.0 * Luck.FRand(), 1.0, ECell::Depth, Mine);
						++Lying;
					}
					else
					{
						static const TCHAR* const Names[5] = {TEXT("arm_stand_1"), TEXT("arm_stand_2"), TEXT("arm_stand_3"), TEXT("arm_stand_4"), TEXT("arm_stand_5")};
						int32 Which = Luck.RandHelper(5);
						Which = Which == Last ? (Which + 2) % 5 : Which;
						Which = Spot.bNarrow ? 1 : Spot.bAside ? Which % 2 : Which;
						Last = Which;
						++Groups;
						if (Spot.bAside)
						{
							Put(Names[Which], Edge + FVector2D(Within(50.0), Which == 0 ? -155.0 : -205.0), Within(8.0), 1.0, ECell::Depth, Mine);
							Put(Any({TEXT("growth_ground_2"), TEXT("growth_ground_4")}), Edge + FVector2D(Within(70.0), 15.0), 360.0 * Luck.FRand(), 1.0, ECell::Depth, Mine);
							Arms.Add(Edge);
							++Aside;
							continue;
						}
						Put(Names[Which], Edge + FVector2D(185.0, Within(60.0)), Within(10.0), 1.0, ECell::Depth, Mine);
						Put(Any({TEXT("growth_ground_2"), TEXT("growth_ground_4")}), Edge + FVector2D(-20.0, Within(70.0)), 360.0 * Luck.FRand(), 1.0, ECell::Depth, Mine);
					}
					Arms.Add(Edge);
					// A FEW SACS AT ITS FOOT, past the line that stops one.
					for (int32 Sac = Luck.RandHelper(4); Sac > 0; --Sac)
					{
						const int32 Row = Find(Any({TEXT("sac_1"), TEXT("sac_2"), TEXT("sac_3")}));
						const FVector2D Where = Edge + FVector2D(-30.0 - 20.0 * Luck.FRand(), (Chance(0.5f) ? 1.0 : -1.0) * (95.0 + 90.0 * Luck.FRand()));
						if (HasRoom(Row, Where, 0.0, 0.8, 4.0, 0))
						{
							Put(Row, Where, Within(12.0), 0.8, ECell::Depth, Mine);
						}
					}
				}
			}
		}

		/** SMALL THINGS AT THE WALLS of houses, one to three together, in the strip of a cell that no way needs. */
		void Things()
		{
			struct FSpot
			{
				FIntPoint Cell, Way;
			};
			TArray<FSpot> Spots;
			const auto IsNear = [](const FIntPoint& A, const FIntPoint& B) { return FMath::Abs(A.X - B.X) <= 2 && FMath::Abs(A.Y - B.Y) <= 2; };
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				const FIntPoint Here = Plan.CellAt(Index);
				const ECataclysmTownPlace Place = PlaceOf(Here);
				if (!Plan.IsFloor(Here) || Town.ChapelRoom.Contains(Here) || Plan.BossRoom.Contains(Here) || Place == ECataclysmTownPlace::Bridge || IsNear(Here, Plan.Entrance) || IsNear(Here, Plan.Exit) || IsNear(Here, Town.ChapelDoor))
				{
					continue;
				}
				for (const FIntPoint& Way : Ways)
				{
					if (At(Here + Way) == ECell::House)
					{
						Spots.Add(FSpot{Here, Way});
					}
				}
			}
			for (int32 Index = Spots.Num() - 1; Index > 0; --Index)
			{
				Spots.Swap(Index, Luck.RandHelper(Index + 1));
			}
			TArray<FVector2D> Done;
			for (const FSpot& Spot : Spots)
			{
				const FVector2D Way(Spot.Way.X, Spot.Way.Y), Along(-Way.Y, Way.X), Edge = MiddleOf(Spot.Cell) + Way * (0.5 * CellCm);
				bool bApart = Done.Num() < 16;
				for (const FVector2D& Other : Done)
				{
					bApart &= (Other - Edge).Size() > 850.0;
				}
				if (!bApart)
				{
					continue;
				}
				Done.Add(Edge);
				const double Middle = Within(90.0);
				const int32 Many = 1 + Luck.RandHelper(3);
				for (int32 One = 0, Try = 0; One < Many && Try < 14; ++Try)
				{
					// BELOW WHAT HIDES WALKED GROUND: the barrel and the crates are 88 cm high as they were made.
					constexpr double Scale = 0.95;
					const TCHAR* const Name = One == 0 ? Any({TEXT("barrel"), TEXT("crates"), TEXT("sacks"), TEXT("bench"), TEXT("bench_over"), TEXT("barrel_lying"), TEXT("crate"), TEXT("jar")})
						: Any({TEXT("barrel"), TEXT("crate"), TEXT("sack"), TEXT("jar"), TEXT("jar_broken"), TEXT("wheel"), TEXT("planks"), TEXT("stone_big")});
					const int32 Row = Find(Name);
					if (Row == INDEX_NONE)
					{
						break;
					}
					const double Yaw = YawOf(-Way) + Within(Rows[Row].Kind == EKind::Bench ? 5.0 : 16.0);
					const double Deep = 0.5 * Scale * (Rows[Row].High.X - Rows[Row].Low.X), Wide = 0.5 * Scale * (Rows[Row].High.Y - Rows[Row].Low.Y);
					const double Reach = Deep + 0.27 * Wide, Off = Reach + 4.0 + FMath::Max(0.0, 122.0 - 2.0 * Reach) * Luck.FRand() * Luck.FRand();
					if (Off + Reach > 128.0)
					{
						continue;
					}
					const FVector2D Centre = Turned(FVector2D(Rows[Row].High.X + Rows[Row].Low.X, Rows[Row].High.Y + Rows[Row].Low.Y) * (0.5 * Scale), Yaw);
					const FVector2D Where = Edge - Way * Off + Along * FMath::Clamp(Middle + Within(95.0), -196.0 + Wide, 196.0 - Wide);
					FBlock Takes;
					Takes.Middle = Where;
					Takes.Half = FVector2D(Deep, Wide);
					Takes.Yaw = Yaw;
					bool bFree = true;
					for (const FBlock& Other : Blocks)
					{
						bFree &= !Meet(Takes, Other, 5.0);
					}
					if (bFree)
					{
						Put(Row, Where - Centre, Yaw, Scale, ECell::Ground, ++Groups);
						++One;
					}
				}
			}
		}

		// ---------------------------------------------------------------- what is seen in the depth

		/** THE BURNING CITY under the last floor: the closed-in pit nearest to the chapel, three cells by three, is the hole it is seen through. */
		void City()
		{
			if (Plan.BossRoom.Area() <= 0)
			{
				return;
			}
			const FVector2D Room = FVector2D(Plan.BossRoom.Min.X + Plan.BossRoom.Max.X, Plan.BossRoom.Min.Y + Plan.BossRoom.Max.Y) * 0.5 * CellCm;
			// ITS ARMS HOLD THE RIM where there is ground to hold: the approved scene's five, each round the hole by so much and turned by so much more,
			// so that all of them come down on the city.
			struct FHold
			{
				double Round;
				const TCHAR* Name;
				double More;
			};
			static const FHold Arms5[5] = {{0.50, TEXT("arm_city_1"), 0.0}, {1.45, TEXT("arm_city_1"), -49.0}, {2.40, TEXT("arm_city_2"), 0.0}, {3.25, TEXT("arm_city_2"), -53.0}, {5.78, TEXT("arm_city_1"), 52.0}};
			// The pit is square: where its border is, seen from its middle.
			const auto RimOf = [](double Round, double Far)
			{
				const FVector2D Way(FMath::Sin(Round), FMath::Cos(Round));
				return Way * (Far / FMath::Max(FMath::Abs(Way.X), FMath::Abs(Way.Y)));
			};
			const auto Holds = [this, &RimOf](const FIntPoint& Cell, double Round)
			{
				const FIntPoint At = CellOf(MiddleOf(Cell) + RimOf(Round, 780.0));
				return Plan.Contains(At) && !IsDepth(At);
			};
			double Best = -1.0e9;
			FIntPoint Hole = FIntPoint::ZeroValue;
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				const FIntPoint Here = Plan.CellAt(Index);
				int32 Rim = 0, Deep = 0;
				for (int32 Cell = 0; Cell < 25; ++Cell)
				{
					const FIntPoint Off(Cell % 5 - 2, Cell / 5 - 2);
					const bool bRim = FMath::Max(FMath::Abs(Off.X), FMath::Abs(Off.Y)) == 2, bDepth = !Plan.Contains(Here + Off) || IsDepth(Here + Off);
					Rim += bRim && !bDepth ? 1 : 0;
					Deep += !bRim && bDepth ? 1 : 0;
				}
				int32 Held = 0;
				for (const FHold& Arm : Arms5)
				{
					Held += Holds(Here, Arm.Round) ? 1 : 0;
				}
				// BEST where one walks up to it from the camera's side, with many arms, and not far from the chapel.
				const double Worth = Rim + (Plan.IsFloor(Here - FIntPoint(2, 0)) ? 10.0 : Plan.IsFloor(Here - FIntPoint(3, 0)) ? 5.0 : 0.0) + 3.0 * Held - 0.7 * (MiddleOf(Here) - Room).Size() / CellCm;
				if (Deep == 9 && Rim >= 5 && Worth > Best)
				{
					Best = Worth;
					Hole = Here;
				}
			}
			if (Best < -1.0e8)
			{
				return;
			}
			const FVector2D Middle = MiddleOf(Hole);
			Made.City = ACataclysmOpenGround::FromTheMiddle(Plan, Middle.X / CellCm, Middle.Y / CellCm);
			const int32 Mine = ++Groups;
			Put(TEXT("city"), Middle, 0.0, 1.0, ECell::Depth, Mine);
			for (const FHold& Arm : Arms5)
			{
				if (Holds(Hole, Arm.Round))
				{
					Put(Arm.Name, Middle + RimOf(Arm.Round, 505.0), -(FMath::RadiansToDegrees(Arm.Round) + 90.0 + Arm.More), 1.0, ECell::Depth, Mine);
					Put(TEXT("growth_ground_2"), Middle + RimOf(Arm.Round, 600.0), 360.0 * Luck.FRand(), 1.0, ECell::Depth, Mine);
				}
			}
			Arms.Add(Middle);
		}

		/** HOUSES THAT WENT DOWN with their ground. */
		void Sunken()
		{
			TArray<FVector2D> Done;
			const int32 Most = 3 + Luck.RandHelper(3);
			for (int32 Try = 0; Try < 260 && Done.Num() < Most; ++Try)
			{
				const FIntPoint Here(Luck.RandHelper(Plan.Width), Luck.RandHelper(Plan.Height));
				bool bFree = true;
				for (int32 Cell = 0; Cell < 9; ++Cell)
				{
					bFree &= IsDepth(Here + FIntPoint(Cell % 3 - 1, Cell / 3 - 1));
				}
				const FVector2D Where = MiddleOf(Here) + FVector2D(Within(120.0), Within(120.0));
				for (const FVector2D& Other : Done)
				{
					bFree &= (Other - Where).Size() > 1500.0;
				}
				if (!bFree || !IsAlone(Where, 900.0) || (Made.City && (ACataclysmOpenGround::FromTheMiddle(Plan, Where.X / CellCm, Where.Y / CellCm) - *Made.City).Size2D() < 2200.0))
				{
					continue;
				}
				static const TCHAR* const Names[4] = {TEXT("sunken_1"), TEXT("sunken_2"), TEXT("sunken_3"), TEXT("sunken_4")};
				Put(Names[(Done.Num() + Most) % 4], Where, 360.0 * Luck.FRand(), 1.0, ECell::Depth, ++Groups, -700.0 - 650.0 * Luck.FRand());
				FTransform& Place = Made.Pieces.Last().Place;
				Place = FTransform(FRotator(Within(13.0), Place.Rotator().Yaw, Within(13.0)), Place.GetLocation(), Place.GetScale3D());
				Done.Add(Where);
			}
		}

		/** STONES WHERE NOTHING IS SEEN though one is stopped: before a ruin that is smaller than its plot, a house that stands askew. */
		void Mend()
		{
			const int32 Before = Made.Pieces.Num();
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				const FIntPoint Here = Plan.CellAt(Index);
				if (Plan.IsFloor(Here) || At(Here) == ECell::Depth)
				{
					continue;
				}
				for (const FIntPoint& Way : Ways)
				{
					if (!Plan.IsFloor(Here + Way))
					{
						continue;
					}
					const FVector2D Out(Way.X, Way.Y), Along(-Out.Y, Out.X);
					double Missing = 0.0;
					int32 Many = 0;
					for (const double Side : {-120.0, 0.0, 120.0})
					{
						bool bSeen = false;
						for (const double Far : {5.0, 32.0, 59.0})
						{
							const FVector2D Place = MiddleOf(Here) + Out * (0.5 * CellCm - Far) + Along * Side;
							const FVector On = ACataclysmOpenGround::FromTheMiddle(Plan, Place.X / CellCm, Place.Y / CellCm);
							for (int32 One = 0; One < Before && !bSeen; ++One)
							{
								const FCataclysmTownPlaced& Piece = Made.Pieces[One];
								const FCataclysmTownPieceRow& Row = Rows[Piece.Row];
								const FVector Off = On - Piece.Place.GetLocation();
								if (Row.High.Z * Piece.Place.GetScale3D().Z < 22.0 || Row.Kind == EKind::GrowthOnWall || Row.Kind == EKind::Slime || Row.Kind == EKind::Rafters || Row.Kind == EKind::City || Row.Kind == EKind::ArmToCity || Off.Size2D() > 900.0)
								{
									continue;
								}
								const FVector2D In = Turned(FVector2D(Off.X, Off.Y), -Piece.Place.Rotator().Yaw) * (1.0 / Piece.Place.GetScale3D().X);
								bSeen = In.X > Row.Low.X && In.X < Row.High.X && In.Y > Row.Low.Y && In.Y < Row.High.Y;
							}
						}
						Missing += bSeen ? 0.0 : Side;
						Many += bSeen ? 0 : 1;
					}
					if (Many > 0)
					{
						const double Scale = Many == 1 ? 0.55 : Many == 2 && FMath::Abs(Missing) > 1.0 ? 0.75 : 0.95;
						Put(TEXT("heap_3"), MiddleOf(Here) + Out * (0.5 * CellCm - 139.0 * Scale) + Along * FMath::Clamp(Missing / Many, 185.0 * Scale - 200.0, 200.0 - 185.0 * Scale), YawOf(Out) + 180.0 * Luck.RandHelper(2) + Within(6.0), Scale, At(Here), ++Groups, 0.0, -1.0, 0.8 / Scale);
					}
				}
			}
		}

		void All()
		{
			ArmsRoundHouses();
			Singles();
			Houses();
			Ruins();
			Walls();
			Chapel();
			City();
			ArmsAtTheEdge();
			Things();
			// THE SECOND LOOK finds what the stones of the first one left.
			Mend();
			Mend();
			Sunken();
		}
	};
}

FCataclysmTownStanding FCataclysmTownStanding::Of(const FCataclysmFloorPlan& Plan)
{
	FCataclysmTownStanding Made;
	if (!Plan.Town.IsEmpty() && Plan.Town.Cells.Num() == Plan.Cells.Num())
	{
		CataclysmTownStanding::FMaker(Plan, Made).All();
	}
	return Made;
}
