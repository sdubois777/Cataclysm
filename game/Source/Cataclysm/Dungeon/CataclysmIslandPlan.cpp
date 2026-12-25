// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmIslandPlan.h"

#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmPlanChecks.h"
#include "Math/RandomStream.h"

namespace
{
	using EIslandCell = ECataclysmIslandCell;
	using EIslandOutline = ECataclysmIslandOutline;
	using FIslandMaker = FCataclysmIslandMaker;

	/** Mixed into the dungeon's seed for the order its outlines come in. */
	constexpr int32 IslandOutlineSalt = 0x6C617661;

	/** Lava round the islands while they are raised. The grid is cut to them afterwards. */
	constexpr int32 IslandMargin = 3;

	/**
	 * One attempt at a floor of islands, in whole numbers only.
	 *
	 * THE ORDER OF THE DRAWS IS THE FLOOR. Every step takes its numbers from one stream, so a draw added, taken away or
	 * moved gives every seed another floor. `docs/DECISIONS.md` has the rules each step keeps.
	 */
	class FIslandAttempt
	{
	public:
		FIslandAttempt(FRandomStream& InStream, EIslandOutline Outline, int32 InFloorNumber)
			: Stream(InStream), FloorNumber(InFloorNumber)
		{
			Plan.Outline = Outline;
		}

		bool RunIslands()
		{
			SetTheMiddles();
			return RaiseTheIslands() && LayTheRoads() && ReachForShortCuts() && ChooseTheEnds() && SetUpTheYard()
				&& (LeaveWhatWasHome(), StandTheCrags(), Finish());
		}

		void Give(FCataclysmFloorPlan& OutPlan, bool bBossRoom) const;

	private:
		/** The cells of a road or a short cut between two islands: a strip whose ends lie on their shores. */
		struct FCrossing
		{
			FIntRect Lava;
			bool bAlongX = true;
			/** `Lava` begins at the first island's shore rather than at the second's. */
			bool bForward = true;
			int32 Long = 0;
		};

		int32 IslandDraw(int32 Least, int32 Most)
		{
			return Stream.RandRange(Least, Most);
		}

		bool Contains(const FIntPoint& At) const
		{
			return At.X >= 0 && At.Y >= 0 && At.X < Width && At.Y < Height;
		}

		int32 IslandIndexOf(const FIntPoint& At) const
		{
			return At.Y * Width + At.X;
		}

		EIslandCell KindAt(const FIntPoint& At) const
		{
			return Contains(At) ? Plan.Cells[IslandIndexOf(At)] : EIslandCell::Lava;
		}

		int32 OwnerAt(const FIntPoint& At) const
		{
			return Contains(At) ? Plan.IslandOf[IslandIndexOf(At)] : INDEX_NONE;
		}

		void SetRock(const FIntPoint& At, int32 Island)
		{
			Plan.Cells[IslandIndexOf(At)] = EIslandCell::Rock;
			Plan.IslandOf[IslandIndexOf(At)] = Island;
		}

		template <typename PredicateType>
		static bool EveryCellOf(const FIntRect& Rect, PredicateType Is)
		{
			for (int32 Y = Rect.Min.Y; Y < Rect.Max.Y; ++Y)
			{
				for (int32 X = Rect.Min.X; X < Rect.Max.X; ++X)
				{
					if (!Is(FIntPoint(X, Y)))
					{
						return false;
					}
				}
			}
			return true;
		}

		void KeepFree(const FIntRect& Rect)
		{
			EveryCellOf(Rect, [this](const FIntPoint& At)
			{
				if (Contains(At))
				{
					Kept[IslandIndexOf(At)] = true;
				}
				return true;
			});
		}

		static FIntRect Round(const FIntPoint& At, int32 Reach)
		{
			return FIntRect(At - FIntPoint(Reach, Reach), At + FIntPoint(Reach + 1, Reach + 1));
		}

		TArray<bool> OpenIslandCells() const
		{
			TArray<bool> Open;
			for (const EIslandCell Kind : Plan.Cells)
			{
				Open.Add(FCataclysmIslandPlan::IsOpen(Kind));
			}
			return Open;
		}

		/** Whether everything one walks on is reached from the arrival by a passage two cells wide. */
		bool AreIslandsAllReached() const
		{
			const TArray<bool> Open = OpenIslandCells();
			return Open == FCataclysmPlanChecks::ReachedTwoWide(Open, Width, Height, Entrance);
		}

		/** Whether no two islands come nearer to each other than the least gap, along X or Y. A shore that was grown toward a
		 *  short cut may pass a corner of the other island beside it. */
		bool AreIslandsApart() const
		{
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				const FIntPoint Here(Index % Width, Index / Width);
				const int32 Island = OwnerAt(Here);
				for (int32 Far = 1; Island != INDEX_NONE && Far <= FIslandMaker::LeastGap; ++Far)
				{
					for (const FIntPoint& There : {Here + FIntPoint(Far, 0), Here + FIntPoint(0, Far)})
					{
						const int32 Other = OwnerAt(There);
						if (Other != INDEX_NONE && Other != Island)
						{
							return false;
						}
					}
				}
			}
			return true;
		}

		void Join(int32 From, int32 To)
		{
			Links.Add(FIntPoint(From, To));
		}

		bool AreJoined(int32 One, int32 Other) const
		{
			return Links.Contains(FIntPoint(One, Other)) || Links.Contains(FIntPoint(Other, One));
		}

		void SetTheMiddles();
		bool RaiseTheIslands();
		void RaiseOne(int32 Island);
		bool CutTheGrid();
		bool LayTheRoads();
		bool ReachForShortCuts();
		bool ChooseTheEnds();
		bool SetUpTheYard();
		void LeaveWhatWasHome();
		void StandTheCrags();
		bool Finish();

		TArray<FCrossing> CrossingsBetween(int32 From, int32 To, int32 Wide, int32 Least, int32 Most) const;
		bool Stand(int32 Island, const FIntPoint& Size, EIslandCell Kind, const FIntPoint* Near = nullptr);

		FRandomStream& Stream;
		const int32 FloorNumber;
		FCataclysmIslandPlan Plan;
		int32 Width = 0;
		int32 Height = 0;
		/** In cells, the arrival's island first and the stairs' last. */
		TArray<FIntPoint> Middles;
		/** Pairs of islands a road joins. */
		TArray<FIntPoint> Links;
		/** Ground nothing may be stood on. */
		TArray<bool> Kept;
		FIntPoint Entrance = FIntPoint(-1, -1);
		FIntPoint Exit = FIntPoint(-1, -1);
	};

	/**
	 * WHERE THE ISLANDS LIE, in tenths of the distance from one to the next: on a lattice of triangles, so an island has
	 * neighbours all round it. Two neighbours that no road joins are where a short cut can be.
	 */
	void FIslandAttempt::SetTheMiddles()
	{
		TArray<FIntPoint> At;
		int32 Yard = INDEX_NONE;
		switch (Plan.Outline)
		{
		case EIslandOutline::Ring:
		{
			// THE RING'S SIX, FROM THE ARRIVAL ROUND, and the seventh in the middle, which one road reaches.
			const FIntPoint Six[6] = {FIntPoint(6, 8), FIntPoint(10, 0), FIntPoint(20, 0),
									  FIntPoint(24, 8), FIntPoint(20, 16), FIntPoint(10, 16)};
			for (const int32 Slot : {0, 1, 2, 4, 5})
			{
				At.Add(Six[Slot]);
			}
			At.Add(FIntPoint(15, 8));
			At.Add(Six[3]);
			Join(0, 1);
			Join(1, 2);
			Join(2, 6);
			Join(6, 3);
			Join(3, 4);
			Join(4, 0);
			Join(5, IslandDraw(1, 4));
			Yard = 5;
			// THE STAIRS ON AN EIGHTH, past the ring's far side.
			At.Add(FIntPoint(34, 8 + IslandDraw(-3, 3)));
			Join(6, 7);
			break;
		}
		case EIslandOutline::Star:
		{
			// THE YARD IN THE MIDDLE, a road through it from the arrival's arm to the stairs', and three more round it.
			const int32 Bend = IslandDraw(0, 1);
			At.Add(FIntPoint(1, Bend ? 0 : 16));
			At.Add(FIntPoint(5, 8));
			At.Add(FIntPoint(15, 8));
			At.Add(FIntPoint(25, 8));
			Join(0, 1);
			Join(1, 2);
			Join(2, 3);
			Yard = 2;
			// THE ONE THAT CLOSES THE RING lies between two arms and is joined to both; the others hang on the yard alone.
			const FIntPoint Others[4] = {FIntPoint(11, 16), FIntPoint(19, 16), FIntPoint(19, 0), FIntPoint(11, 0)};
			const int32 First = IslandDraw(0, 3);
			for (int32 Other = 0; Other < 3; ++Other)
			{
				const int32 Slot = (First + Other) % 4;
				At.Add(Others[Slot]);
				Join(2, 4 + Other);
				if (Other == 0)
				{
					Join(4, Slot == 0 || Slot == 3 ? 1 : 3);
				}
			}
			At.Add(FIntPoint(29, IslandDraw(0, 1) ? 0 : 16));
			Join(3, 7);
			break;
		}
		case EIslandOutline::Rows:
		{
			const int32 Shift = IslandDraw(-2, 4);
			for (int32 Row = 0; Row < 2; ++Row)
			{
				for (int32 Each = 0; Each < 4; ++Each)
				{
					At.Add(FIntPoint(Each * 10 + Row * Shift, Row * 10));
				}
				for (int32 Each = 0; Each < 3; ++Each)
				{
					Join(Row * 4 + Each, Row * 4 + Each + 1);
				}
			}
			// TWO OF THE FOUR ACROSS: the other two are short cuts.
			const int32 First = IslandDraw(0, 2);
			const int32 Second = IslandDraw(First + 1, 3);
			Join(First, 4 + First);
			Join(Second, 4 + Second);
			break;
		}
		default:
		{
			// THE LINE GOES UP IN TWO STEPS TO THE SIDE. Five straight on would be longer than a creature sees across
			// (`MostDiagonalCells`).
			const FIntPoint Line[5] = {FIntPoint(0, 0), FIntPoint(10, 0), FIntPoint(15, 8), FIntPoint(25, 8), FIntPoint(30, 16)};
			for (int32 Each = 0; Each < 4; ++Each)
			{
				At.Add(Line[Each]);
			}
			// THREE BESIDE IT, each in a corner between two or three of the line. One is joined to two of them, which closes a
			// ring; the others to one, and a short cut from the rest.
			const FIntPoint Beside[3] = {FIntPoint(5, 8), FIntPoint(20, 0), FIntPoint(20, 16)};
			const auto InTheLine = [](int32 Each) { return Each == 4 ? 7 : Each; };
			const int32 Closed = IslandDraw(0, 2);
			for (int32 Side = 0; Side < 3; ++Side)
			{
				At.Add(Beside[Side]);
				const int32 First = Side + (Side == 2 ? 0 : IslandDraw(0, 1));
				Join(InTheLine(First), 4 + Side);
				if (Side == Closed)
				{
					Join(4 + Side, InTheLine(First + 1));
				}
			}
			At.Add(Line[4]);
			for (int32 Each = 0; Each < 4; ++Each)
			{
				Join(InTheLine(Each), InTheLine(Each + 1));
			}
			break;
		}
		}
		Plan.Yard = Yard != INDEX_NONE ? Yard : IslandDraw(1, At.Num() - 2);

		const int32 Spacing = IslandDraw(FIslandMaker::LeastSpacing, FIslandMaker::MostSpacing);
		const bool bMirrored = IslandDraw(0, 1) == 1;
		FIntPoint Least(MAX_int32, MAX_int32);
		FIntPoint Most(MIN_int32, MIN_int32);
		for (const FIntPoint& Place : At)
		{
			const FIntPoint Middle(Place.X * Spacing / 10 + IslandDraw(-1, 1),
								   (bMirrored ? -Place.Y : Place.Y) * Spacing / 10 + IslandDraw(-1, 1));
			Middles.Add(Middle);
			Least = FIntPoint(FMath::Min(Least.X, Middle.X), FMath::Min(Least.Y, Middle.Y));
			Most = FIntPoint(FMath::Max(Most.X, Middle.X), FMath::Max(Most.Y, Middle.Y));
		}
		const int32 Edge = FIslandMaker::MostSide / 2 + IslandMargin;
		for (FIntPoint& Middle : Middles)
		{
			Middle = Middle - Least + FIntPoint(Edge, Edge);
		}
		Width = Most.X - Least.X + 2 * Edge + 1;
		Height = Most.Y - Least.Y + 2 * Edge + 1;
		Plan.Cells.Init(EIslandCell::Lava, Width * Height);
		Plan.IslandOf.Init(INDEX_NONE, Width * Height);
	}

	bool FIslandAttempt::RaiseTheIslands()
	{
		for (int32 Island = 0; Island < Middles.Num(); ++Island)
		{
			RaiseOne(Island);
		}
		if (!CutTheGrid())
		{
			return false;
		}

		// WHAT IS NOT IN A SQUARE OF TWO BY TWO OF ITS OWN ISLAND GOES BACK TO THE LAVA, and with it what is cut off.
		for (int32 Island = 0; Island < Middles.Num(); ++Island)
		{
			TArray<bool> Own;
			for (const int32 Owner : Plan.IslandOf)
			{
				Own.Add(Owner == Island);
			}
			const TArray<bool> Reached = FCataclysmPlanChecks::ReachedTwoWide(Own, Width, Height, Middles[Island]);
			FIntRect Box(Width, Height, 0, 0);
			for (int32 Index = 0; Index < Own.Num(); ++Index)
			{
				if (Own[Index] && !Reached[Index])
				{
					Plan.Cells[Index] = EIslandCell::Lava;
					Plan.IslandOf[Index] = INDEX_NONE;
				}
				else if (Own[Index])
				{
					const FIntPoint Here(Index % Width, Index / Width);
					Box.Min = FIntPoint(FMath::Min(Box.Min.X, Here.X), FMath::Min(Box.Min.Y, Here.Y));
					Box.Max = FIntPoint(FMath::Max(Box.Max.X, Here.X + 1), FMath::Max(Box.Max.Y, Here.Y + 1));
				}
			}
			if (Box.Width() < FIslandMaker::LeastSide || Box.Height() < FIslandMaker::LeastSide
				|| Box.Width() > FIslandMaker::MostSide || Box.Height() > FIslandMaker::MostSide)
			{
				return false;
			}
			Plan.Islands.Add(Box);
		}
		return true;
	}

	/** The grid ends one cell past the outermost ground. False when that is longer than a creature sees. */
	bool FIslandAttempt::CutTheGrid()
	{
		FIntRect Box(Width, Height, 0, 0);
		for (int32 Index = 0; Index < Plan.IslandOf.Num(); ++Index)
		{
			if (Plan.IslandOf[Index] != INDEX_NONE)
			{
				const FIntPoint Here(Index % Width, Index / Width);
				Box.Min = FIntPoint(FMath::Min(Box.Min.X, Here.X), FMath::Min(Box.Min.Y, Here.Y));
				Box.Max = FIntPoint(FMath::Max(Box.Max.X, Here.X + 1), FMath::Max(Box.Max.Y, Here.Y + 1));
			}
		}
		const FIntPoint First = Box.Min - FIntPoint(1, 1);
		const FIntPoint Size = Box.Max - Box.Min + FIntPoint(2, 2);
		TArray<EIslandCell> Cells;
		TArray<int32> Owners;
		for (int32 Index = 0; Index < Size.X * Size.Y; ++Index)
		{
			const FIntPoint Was = First + FIntPoint(Index % Size.X, Index / Size.X);
			Cells.Add(KindAt(Was));
			Owners.Add(OwnerAt(Was));
		}
		Plan.Cells = MoveTemp(Cells);
		Plan.IslandOf = MoveTemp(Owners);
		for (FIntPoint& Middle : Middles)
		{
			Middle = Middle - First;
		}
		Width = Size.X;
		Height = Size.Y;
		Kept.Init(false, Width * Height);
		return Width * Width + Height * Height <= FIslandMaker::MostDiagonalCells * FIslandMaker::MostDiagonalCells;
	}

	/** A shape between a square and a circle, with two lumps at its rim and two bites out of it. */
	void FIslandAttempt::RaiseOne(int32 Island)
	{
		// ABOUT EVERY TENTH IS SMALL, but not the arrival's, the yard's or the stairs'.
		const bool bLarge = Island == 0 || Island == Plan.Yard || Island == Middles.Num() - 1 || IslandDraw(0, 9) > 0;
		const FIntPoint Side(bLarge ? IslandDraw(11, FIslandMaker::MostSide) : IslandDraw(8, 9),
							 bLarge ? IslandDraw(11, FIslandMaker::MostSide) : IslandDraw(8, 9));
		const FIntPoint First = Middles[Island] - FIntPoint(Side.X / 2, Side.Y / 2);
		struct FLump
		{
			FIntPoint At;
			int32 Reach;
			bool bBite;
		};
		TArray<FLump> Lumps;
		for (int32 Each = 0; Each < 4; ++Each)
		{
			// ON THE RIM: one coordinate anywhere, the other at an end.
			FIntPoint At(IslandDraw(1, Side.X - 2), IslandDraw(1, Side.Y - 2));
			const bool bBite = Each >= 2;
			const int32 End = IslandDraw(0, 3);
			const int32 In = bBite ? 0 : 2;
			(End < 2 ? At.X : At.Y) = End % 2 == 0 ? In : (End < 2 ? Side.X : Side.Y) - 1 - In;
			Lumps.Add({At, bBite ? IslandDraw(1, 2) : IslandDraw(2, 3), bBite});
		}
		for (int32 Y = 0; Y < Side.Y; ++Y)
		{
			for (int32 X = 0; X < Side.X; ++X)
			{
				// |2x/a|^3 + |2y/b|^3 at most 1, from the middle of each cell.
				const int64 A = FMath::Abs(2 * X + 1 - Side.X);
				const int64 B = FMath::Abs(2 * Y + 1 - Side.Y);
				const int64 SideX = Side.X;
				const int64 SideY = Side.Y;
				bool bIn = A * A * A * SideY * SideY * SideY + B * B * B * SideX * SideX * SideX
					<= SideX * SideX * SideX * SideY * SideY * SideY;
				for (const FLump& Lump : Lumps)
				{
					const FIntPoint Off = FIntPoint(X, Y) - Lump.At;
					if (Off.X * Off.X + Off.Y * Off.Y <= Lump.Reach * Lump.Reach + 1)
					{
						bIn = !Lump.bBite;
					}
				}
				const FIntPoint Here = First + FIntPoint(X, Y);
				// NO NEARER TO ANOTHER ISLAND THAN A SHORT CUT IS LONG.
				if (bIn && EveryCellOf(Round(Here, FIslandMaker::LeastGap),
									   [this, Island](const FIntPoint& At)
									   { return OwnerAt(At) == INDEX_NONE || OwnerAt(At) == Island; }))
				{
					SetRock(Here, Island);
				}
			}
		}
	}

	/**
	 * Every strip `Wide` cells across that leads straight from one island to the other over `Least` to `Most` cells of
	 * lava and touches nothing else on its way.
	 */
	TArray<FIslandAttempt::FCrossing> FIslandAttempt::CrossingsBetween(int32 From, int32 To, int32 Wide, int32 Least,
																	   int32 Most) const
	{
		TArray<FCrossing> Found;
		for (const bool bAlongX : {true, false})
		{
			const auto Turned = [bAlongX](int32 Along, int32 Across)
			{ return bAlongX ? FIntPoint(Along, Across) : FIntPoint(Across, Along); };
			const int32 Length = bAlongX ? Width : Height;
			const int32 Breadth = bAlongX ? Height : Width;
			const FIntPoint Way = Middles[To] - Middles[From];
			const bool bForward = (bAlongX ? Way.X : Way.Y) > 0;
			const int32 Lower = bForward ? From : To;
			const int32 Upper = bForward ? To : From;
			for (int32 Across = 1; Across + Wide < Breadth; ++Across)
			{
				// THE NEAREST SHORES OF EACH LINE, and the strip from the least of the lower ones to the most of the upper.
				int32 Begin = MAX_int32;
				int32 End = MIN_int32;
				int32 Shortest = MAX_int32;
				for (int32 Line = Across; Line < Across + Wide; ++Line)
				{
					int32 Last = MIN_int32;
					int32 First = MAX_int32;
					for (int32 Along = 0; Along < Length; ++Along)
					{
						const int32 Owner = OwnerAt(Turned(Along, Line));
						Last = Owner == Lower ? Along : Last;
						First = Owner == Upper && First == MAX_int32 ? Along : First;
					}
					if (Last == MIN_int32 || First == MAX_int32)
					{
						Shortest = MIN_int32;
						break;
					}
					Begin = FMath::Min(Begin, Last + 1);
					End = FMath::Max(End, First);
					Shortest = FMath::Min(Shortest, First - Last - 1);
				}
				if (Shortest < FIslandMaker::LeastGap || End - Begin < Least || End - Begin > Most)
				{
					continue;
				}
				const FIntPoint A = Turned(Begin, Across);
				const FIntPoint B = Turned(End, Across + Wide);
				const FIntRect Strip(A, B);
				// ITS OWN CELLS are lava or one of the two; ONE CELL ROUND IT is that as well, so it runs beside no other road;
				// two cells round it lies no third island. AND THE GROUND IT BEGINS AND ENDS ON is as wide as it is.
				const auto IsOurs = [this, From, To](const FIntPoint& At)
				{
					const int32 Owner = OwnerAt(At);
					return Owner == From || Owner == To || KindAt(At) == EIslandCell::Lava;
				};
				const auto IsNoThird = [this, From, To](const FIntPoint& At)
				{
					const int32 Owner = OwnerAt(At);
					return Owner == INDEX_NONE || Owner == From || Owner == To;
				};
				const auto Belongs = [this](int32 Island)
				{ return [this, Island](const FIntPoint& At) { return OwnerAt(At) == Island; }; };
				if (EveryCellOf(FIntRect(A - FIntPoint(1, 1), B + FIntPoint(1, 1)), IsOurs)
					&& EveryCellOf(FIntRect(A - FIntPoint(2, 2), B + FIntPoint(2, 2)), IsNoThird)
					&& EveryCellOf(FIntRect(Turned(Begin - 2, Across), Turned(Begin, Across + Wide)), Belongs(Lower))
					&& EveryCellOf(FIntRect(Turned(End, Across), Turned(End + 2, Across + Wide)), Belongs(Upper)))
				{
					Found.Add({Strip, bAlongX, bForward, End - Begin});
				}
			}
		}
		return Found;
	}

	bool FIslandAttempt::LayTheRoads()
	{
		for (const FIntPoint& Link : Links)
		{
			const int32 Wide = IslandDraw(FIslandMaker::LeastRoadWide, FIslandMaker::MostRoadWide);
			TArray<FCrossing> Places =
				CrossingsBetween(Link.X, Link.Y, Wide, FIslandMaker::LeastRoadLong, FIslandMaker::MostRoadLong);
			if (Places.IsEmpty())
			{
				return false;
			}
			const FCrossing Place = Places[IslandDraw(0, Places.Num() - 1)];
			FCataclysmIslandRoad Road;
			Road.From = Link.X;
			Road.To = Link.Y;
			Road.Cells = Place.Lava;
			Road.bIron = IslandDraw(0, 1) == 1;
			EveryCellOf(Road.Cells, [this](const FIntPoint& At)
			{
				EIslandCell& Kind = Plan.Cells[IslandIndexOf(At)];
				Kind = Kind == EIslandCell::Lava ? EIslandCell::Road : Kind;
				return true;
			});
			// NOTHING STANDS IN THE MOUTH OF A ROAD.
			KeepFree(FIntRect(Road.Cells.Min - FIntPoint(2, 2), Road.Cells.Max + FIntPoint(2, 2)));
			Plan.Roads.Add(Road);
		}
		return true;
	}

	/** Two shores no road joins grow toward each other until 8 or 12 metres of lava are left between them. */
	bool FIslandAttempt::ReachForShortCuts()
	{
		TArray<FIntPoint> Pairs;
		for (int32 One = 0; One < Middles.Num(); ++One)
		{
			for (int32 Other = One + 1; Other < Middles.Num(); ++Other)
			{
				if (!AreJoined(One, Other))
				{
					Pairs.Add(FIntPoint(One, Other));
				}
			}
		}
		for (int32 Last = Pairs.Num() - 1; Last > 0; --Last)
		{
			Pairs.Swap(Last, IslandDraw(0, Last));
		}
		for (const FIntPoint& Pair : Pairs)
		{
			if (Plan.ShortCuts.Num() == FIslandMaker::MostShortCuts)
			{
				break;
			}
			const TArray<FCrossing> Places = CrossingsBetween(Pair.X, Pair.Y, FIslandMaker::SpurWide, FIslandMaker::LeastGap,
															  FIslandMaker::MostGap + 2 * FIslandMaker::MostSpur);
			if (Places.IsEmpty())
			{
				continue;
			}
			const FCrossing Place = Places[IslandDraw(0, Places.Num() - 1)];
			const int32 Gap = FMath::Min(Place.Long, IslandDraw(FIslandMaker::LeastGap, FIslandMaker::MostGap));
			const int32 ToGrow = Place.Long - Gap;
			const int32 Lower = FMath::Clamp(IslandDraw(0, ToGrow), ToGrow - FIslandMaker::MostSpur, FIslandMaker::MostSpur);
			const FIntPoint Along = Place.bAlongX ? FIntPoint(1, 0) : FIntPoint(0, 1);
			EveryCellOf(Place.Lava, [&](const FIntPoint& At)
			{
				const FIntPoint Off = At - Place.Lava.Min;
				const int32 Step = Place.bAlongX ? Off.X : Off.Y;
				if (Plan.Cells[IslandIndexOf(At)] == EIslandCell::Lava && (Step < Lower || Step >= Lower + Gap))
				{
					SetRock(At, (Step < Lower) == Place.bForward ? Pair.X : Pair.Y);
				}
				else if (Step >= Lower && Step < Lower + Gap)
				{
					// AN UNEVEN SHORE IS CUT STRAIGHT, so the gap is the same along the whole of it.
					Plan.Cells[IslandIndexOf(At)] = EIslandCell::Lava;
					Plan.IslandOf[IslandIndexOf(At)] = INDEX_NONE;
				}
				return true;
			});
			KeepFree(FIntRect(Place.Lava.Min - FIntPoint(1, 1), Place.Lava.Max + FIntPoint(1, 1)));
			const FIntPoint Middle =
				Place.Lava.Min + (Place.bAlongX ? FIntPoint(0, FIslandMaker::SpurWide / 2) : FIntPoint(FIslandMaker::SpurWide / 2, 0));
			const FIntPoint Before = Middle + Along * (Lower - 1);
			const FIntPoint Beyond = Middle + Along * (Lower + Gap);
			FCataclysmIslandShortCut Cut;
			Cut.Here = Place.bForward ? Before : Beyond;
			Cut.There = Place.bForward ? Beyond : Before;
			Plan.ShortCuts.Add(Cut);
		}
		return Plan.ShortCuts.Num() >= FIslandMaker::LeastShortCuts;
	}

	/** The player arrives at the lowest place of the first island with room round it; the stairs are at the last one's farthest. */
	bool FIslandAttempt::ChooseTheEnds()
	{
		const auto HasRoom = [this](const FIntPoint& At, int32 Island)
		{
			return EveryCellOf(Round(At, 1), [this, Island](const FIntPoint& Each) { return OwnerAt(Each) == Island; });
		};
		const auto LowestOf = [&](int32 Island, int32 Sign)
		{
			FIntPoint Best(-1, -1);
			int32 Least = MAX_int32;
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				const FIntPoint Here(Index % Width, Index / Width);
				const int32 Worth = Sign * Here.X * 4 + FMath::Abs(Here.Y - Middles[Island].Y);
				if (Worth < Least && HasRoom(Here, Island))
				{
					Least = Worth;
					Best = Here;
				}
			}
			return Best;
		};
		Entrance = LowestOf(0, 1);
		Exit = LowestOf(Middles.Num() - 1, -1);
		KeepFree(Round(Entrance, 1));
		KeepFree(Round(Exit, 1));
		return Entrance.X >= 0 && Exit.X >= 0 && AreIslandsApart() && AreIslandsAllReached();
	}

	/**
	 * Stands something on an island where it hides no ground: at the upper shore, or, when there is no place left, further
	 * in with a row of rubble behind it. Something low may stand anywhere. As close to `Near` as it goes when one is given.
	 * False when nothing would be left to walk by.
	 */
	bool FIslandAttempt::Stand(int32 Island, const FIntPoint& Size, EIslandCell Kind, const FIntPoint* Near)
	{
		const bool bLow = FCataclysmIslandPlan::IsLow(Kind);
		for (const bool bAtTheShore : {true, false})
		{
			TArray<FIntPoint> Places;
			const int32 Deep = Size.X + (bLow || bAtTheShore ? 0 : 1);
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				const FIntPoint At(Index % Width, Index / Width);
				const FIntRect Taken(At, At + FIntPoint(Deep, Size.Y));
				const bool bFree = EveryCellOf(Taken, [this, Island](const FIntPoint& Each)
				{
					return OwnerAt(Each) == Island && Plan.Cells[IslandIndexOf(Each)] == EIslandCell::Rock
						&& !Kept[IslandIndexOf(Each)];
				});
				const FIntRect Behind(FIntPoint(Taken.Max.X, At.Y), FIntPoint(Taken.Max.X + 1, At.Y + Size.Y));
				if (bFree && (bLow || !bAtTheShore
							  || EveryCellOf(Behind, [this](const FIntPoint& Each) { return KindAt(Each) == EIslandCell::Lava; })))
				{
					Places.Add(At);
				}
			}
			for (int32 Try = 0; Try < 6 && !Places.IsEmpty(); ++Try)
			{
				int32 Which = IslandDraw(0, Places.Num() - 1);
				for (int32 Other = 0; Near && Other < Places.Num(); ++Other)
				{
					const FIntPoint Off = Places[Other] - *Near;
					const FIntPoint Best = Places[Which] - *Near;
					Which = Off.X * Off.X + Off.Y * Off.Y < Best.X * Best.X + Best.Y * Best.Y ? Other : Which;
				}
				const FIntPoint At = Places[Which];
				Places.RemoveAt(Which);
				const FIntRect Taken(At, At + FIntPoint(Deep, Size.Y));
				EveryCellOf(Taken, [&](const FIntPoint& Each)
				{
					Plan.Cells[IslandIndexOf(Each)] = Each.X - At.X < Size.X ? Kind : EIslandCell::Rubble;
					return true;
				});
				if (AreIslandsAllReached())
				{
					Plan.Things.Add({Kind, FIntRect(At, At + Size)});
					if (Deep > Size.X)
					{
						Plan.Things.Add({EIslandCell::Rubble, FIntRect(At + FIntPoint(Size.X, 0), Taken.Max)});
					}
					return true;
				}
				EveryCellOf(Taken, [&](const FIntPoint& Each)
				{
					Plan.Cells[IslandIndexOf(Each)] = EIslandCell::Rock;
					return true;
				});
			}
			if (bLow)
			{
				break;
			}
		}
		return false;
	}

	/** Furnace, two cages, anvil and two rows of spikes. Without furnace, a cage and an anvil it is no yard. */
	bool FIslandAttempt::SetUpTheYard()
	{
		if (!Stand(Plan.Yard, FIntPoint(2, 3), EIslandCell::Furnace))
		{
			return false;
		}
		const int32 First = Plan.Cells.IndexOfByKey(EIslandCell::Furnace);
		const FIntPoint Furnace(First % Width, First / Width);

		// A CAGE ON EACH SIDE OF IT WITH A WAY BETWEEN, the anvil two cells before its mouth, and the spikes at the lower shore.
		int32 Cages = 0;
		for (const int32 Side : {-4, 5})
		{
			const FIntPoint Near = Furnace + FIntPoint(1, Side);
			Cages += Stand(Plan.Yard, FIntPoint(1, 2), EIslandCell::Cage, &Near) ? 1 : 0;
		}
		const FIntPoint Mouth = Furnace + FIntPoint(-3, 1);
		const bool bAnvil = Stand(Plan.Yard, FIntPoint(1, 1), EIslandCell::Anvil, &Mouth);
		for (const int32 Side : {-3, 2})
		{
			const FIntPoint Near(Plan.Islands[Plan.Yard].Min.X, Middles[Plan.Yard].Y + Side);
			Stand(Plan.Yard, FIntPoint(1, 2), EIslandCell::Spikes, &Near);
		}
		return Cages > 0 && bAnvil;
	}

	/** THE PLAYER'S OWN LAND ENDS HERE: burnt houses, a well, a cart and the road, on the first floors and fewer each floor. */
	void FIslandAttempt::LeaveWhatWasHome()
	{
		const int32 Houses = FIslandMaker::HousesOnTheFirstFloor + 1 - FMath::Max(1, FloorNumber);
		if (Houses <= 0)
		{
			return;
		}
		// THE COBBLES, straight up the screen from where the player stands: to the island's end on the first floor, two cells
		// less far on each floor after it.
		const int32 Far = FIslandMaker::MostSide - 4 * (FIslandMaker::HousesOnTheFirstFloor - Houses);
		const FIntRect Way(Entrance - FIntPoint(1, 0), Entrance + FIntPoint(Far, 2));
		EveryCellOf(Way, [this](const FIntPoint& At)
		{
			if (OwnerAt(At) == 0 && Plan.Cells[IslandIndexOf(At)] == EIslandCell::Rock)
			{
				Plan.Cells[IslandIndexOf(At)] = EIslandCell::Cobble;
			}
			return true;
		});
		for (int32 House = 0; House < Houses; ++House)
		{
			Stand(0, IslandDraw(0, 1) ? FIntPoint(2, 2) : FIntPoint(2, 3), EIslandCell::House);
		}
		if (Houses > 1)
		{
			Stand(0, FIntPoint(1, 1), EIslandCell::Well);
			Stand(0, IslandDraw(0, 1) ? FIntPoint(1, 2) : FIntPoint(2, 1), EIslandCell::Cart);
		}
	}

	void FIslandAttempt::StandTheCrags()
	{
		for (int32 Island = 0; Island < Middles.Num(); ++Island)
		{
			const int32 Crags = IslandDraw(1, 2);
			for (int32 Crag = 0; Crag < Crags; ++Crag)
			{
				Stand(Island, FIntPoint(1, IslandDraw(1, 2)), EIslandCell::Crag);
			}
			if (IslandDraw(0, 2) > 0)
			{
				Stand(Island, IslandDraw(0, 1) ? FIntPoint(1, 2) : FIntPoint(2, 1), EIslandCell::Rubble);
			}
		}
	}

	bool FIslandAttempt::Finish()
	{
		int32 Ground = 0;
		for (const EIslandCell Kind : Plan.Cells)
		{
			Ground += FCataclysmIslandPlan::IsOpen(Kind) ? 1 : 0;
		}
		if (Ground < FIslandMaker::LeastGroundCells || Ground > FIslandMaker::MostGroundCells)
		{
			return false;
		}

		FCataclysmFloorPlan Floor;
		Give(Floor, /*bBossRoom=*/false);
		int32 Longest = 0;
		const TArray<int32> Away = CataclysmFloorDistancesFrom(Floor, Entrance);
		for (const int32 Steps : Away)
		{
			Longest = FMath::Max(Longest, Steps);
		}
		const int32 ToTheStairs = Away[IslandIndexOf(Exit)];
		if (ToTheStairs < FIslandMaker::LeastStepsToTheStairs || ToTheStairs > FIslandMaker::MostStepsToTheStairs
			|| ToTheStairs * 10 < Longest * FIslandMaker::LeastTenthsOfLongestWalk)
		{
			return false;
		}

		// ONLY WHAT SAVES A LONG WALK IS A SHORT CUT.
		int32 WorthIt = 0;
		for (FCataclysmIslandShortCut& Cut : Plan.ShortCuts)
		{
			Cut.StepsRound = CataclysmFloorDistancesFrom(Floor, Cut.Here)[IslandIndexOf(Cut.There)];
			WorthIt += Cut.StepsRound >= FIslandMaker::LeastStepsRound ? 1 : 0;
		}
		Plan.ShortCuts.RemoveAll([](const FCataclysmIslandShortCut& Cut)
			{ return Cut.StepsRound < FIslandMaker::LeastStepsRound; });
		if (WorthIt < FIslandMaker::LeastShortCuts)
		{
			return false;
		}

		// AND THE ISLANDS' SIZES AS THEY ARE NOW, with what juts out toward a short cut.
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			if (Plan.IslandOf[Index] != INDEX_NONE)
			{
				const FIntPoint Here(Index % Width, Index / Width);
				FIntRect& Box = Plan.Islands[Plan.IslandOf[Index]];
				Box.Min = FIntPoint(FMath::Min(Box.Min.X, Here.X), FMath::Min(Box.Min.Y, Here.Y));
				Box.Max = FIntPoint(FMath::Max(Box.Max.X, Here.X + 1), FMath::Max(Box.Max.Y, Here.Y + 1));
			}
		}
		return true;
	}

	void FIslandAttempt::Give(FCataclysmFloorPlan& OutPlan, bool bBossRoom) const
	{
		OutPlan.Reset(Width, Height);
		OutPlan.Shape.Width = Width;
		OutPlan.Shape.Height = Height;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			OutPlan.Cells[Index] =
				FCataclysmIslandPlan::IsOpen(Plan.Cells[Index]) ? ECataclysmFloorCell::Floor : ECataclysmFloorCell::Solid;
		}
		OutPlan.Entrance = Entrance;
		OutPlan.Exit = Exit;
		if (bBossRoom)
		{
			// THE LAST ISLAND IS THE BOSS'S ROOM, with the lava for its wall and its roads for its doorways.
			OutPlan.BossRoom = Plan.Islands.Last();
			OutPlan.BossSpot = Exit;
		}
		OutPlan.Islands = Plan;
	}
}

const TCHAR* CataclysmIslandOutlineName(ECataclysmIslandOutline Outline)
{
	switch (Outline)
	{
	case ECataclysmIslandOutline::Chain: return TEXT("chain");
	case ECataclysmIslandOutline::Ring: return TEXT("ring");
	case ECataclysmIslandOutline::Star: return TEXT("star");
	case ECataclysmIslandOutline::Rows: return TEXT("rows");
	default: return TEXT("none");
	}
}

ECataclysmIslandOutline FCataclysmIslandMaker::OutlineOf(int32 DungeonSeed, int32 FloorNumber)
{
	// ONE TO THREE FURTHER ON WITH EVERY FLOOR, so never the same twice in a row and not always in the same order.
	constexpr int32 Outlines = static_cast<int32>(ECataclysmIslandOutline::Count);
	const int32 Order = FCataclysmFloorGenerator::SeedForFloor(DungeonSeed, IslandOutlineSalt);
	int32 Which = Order % Outlines;
	for (int32 Floor = 2; Floor <= FloorNumber; ++Floor)
	{
		Which = (Which + 1 + FCataclysmFloorGenerator::SeedForFloor(Order, Floor) % (Outlines - 1)) % Outlines;
	}
	return static_cast<ECataclysmIslandOutline>(Which);
}

bool FCataclysmIslandMaker::Make(FCataclysmFloorPlan& OutPlan, int32 DungeonSeed, int32 FloorNumber, bool bBossRoom)
{
	const int32 Seed = FCataclysmFloorGenerator::SeedForFloor(DungeonSeed, FloorNumber);
	const ECataclysmIslandOutline Outline = OutlineOf(DungeonSeed, FloorNumber);
	OutPlan = FCataclysmFloorPlan();
	OutPlan.Layout = ECataclysmFloorLayout::LavaIslands;
	OutPlan.Seed = Seed;
	for (int32 Attempt = 0; Attempt < MostAttempts; ++Attempt)
	{
		OutPlan.Attempts = Attempt + 1;
		FRandomStream Stream(FCataclysmFloorGenerator::SeedForFloor(Seed, Attempt));
		FIslandAttempt Islands(Stream, Outline, FloorNumber);
		if (Islands.RunIslands())
		{
			Islands.Give(OutPlan, bBossRoom);
			return true;
		}
	}
	return false;
}
