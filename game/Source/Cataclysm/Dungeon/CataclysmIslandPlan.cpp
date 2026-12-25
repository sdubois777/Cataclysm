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

	/** The grid the islands are raised on, and where its targets begin. It is cut to the islands afterwards. */
	constexpr int32 IslandGridWidth = 84;
	constexpr int32 IslandGridHeight = 76;
	const FIntPoint IslandGridOrigin(14, 20);

	/** How large an island is meant to be: room for one group, for the arrival's houses, for a fight, or for a fight round a pool. */
	enum class EIslandSize : uint8
	{
		Small,
		Home,
		Medium,
		Large
	};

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
			ChooseThePlaces();
			return RaiseTheIslands() && ReachForShortCuts() && ChooseTheEnds() && SetUpTheYard()
				&& LeaveWhatWasHome() && LetTheLavaIn() && (StandTheCrags(), Finish());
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

		void SetLava(const FIntPoint& At)
		{
			Plan.Cells[IslandIndexOf(At)] = EIslandCell::Lava;
			Plan.IslandOf[IslandIndexOf(At)] = INDEX_NONE;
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

		/** An island before it lies anywhere: its cells, its middle and the size of the box round it. */
		struct FIslandShape
		{
			TArray<FIntPoint> Cells;
			FIntPoint Middle = FIntPoint(0, 0);
			FIntPoint Size = FIntPoint(0, 0);
		};

		static void Widen(FIntRect& Box, const FIntPoint& At)
		{
			Box.Min = FIntPoint(FMath::Min(Box.Min.X, At.X), FMath::Min(Box.Min.Y, At.Y));
			Box.Max = FIntPoint(FMath::Max(Box.Max.X, At.X + 1), FMath::Max(Box.Max.Y, At.Y + 1));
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

		void ChooseThePlaces();
		void Place(int32 U, int32 V, EIslandSize Size);
		FIslandShape DrawAShape(EIslandSize Size);
		bool RaiseTheIslands();
		bool RaiseOne(int32 Island);
		bool AreIslandsOutOfLine() const;
		bool CutTheGrid();
		bool WidenTheShores();
		bool LayTheRoad(const FIntPoint& Link);
		bool LetTheLavaIn();
		TArray<bool> FarFromLava() const;
		bool ReachForShortCuts();
		bool ChooseTheEnds();
		bool SetUpTheYard();
		bool LeaveWhatWasHome();
		void StandTheCrags();
		bool Finish();

		TArray<FCrossing> CrossingsBetween(int32 From, int32 To, int32 Wide, int32 Least, int32 Most) const;
		bool Stand(int32 Island, const FIntPoint& Size, EIslandCell Kind, const FIntPoint* Near = nullptr);

		FRandomStream& Stream;
		const int32 FloorNumber;
		FCataclysmIslandPlan Plan;
		int32 Width = 0;
		int32 Height = 0;
		/** Where each island is meant to lie, in cells, and how large. The arrival's island first and the stairs' last. */
		TArray<FIntPoint> WantedPlaces;
		TArray<EIslandSize> Sizes;
		/** A cell in the middle of each. */
		TArray<FIntPoint> Middles;
		/** Pairs of islands a road joins. */
		TArray<FIntPoint> Links;
		/** Ground nothing may be stood on. */
		TArray<bool> Kept;
		FIntPoint Entrance = FIntPoint(-1, -1);
		FIntPoint Exit = FIntPoint(-1, -1);
	};

	void FIslandAttempt::Place(int32 U, int32 V, EIslandSize Size)
	{
		WantedPlaces.Add(FIntPoint(U, V));
		Sizes.Add(Size);
	}

	/**
	 * WHERE THE ISLANDS ARE MEANT TO LIE, in cells, and which of them a road joins. U goes up the screen, V to its side.
	 * `RaiseOne` looks round each place for one where the island fits. Two that no road joins are where a short cut can be.
	 */
	void FIslandAttempt::ChooseThePlaces()
	{
		constexpr EIslandSize Small = EIslandSize::Small;
		constexpr EIslandSize Medium = EIslandSize::Medium;
		constexpr EIslandSize Large = EIslandSize::Large;
		constexpr EIslandSize Home = EIslandSize::Home;
		int32 Yard = INDEX_NONE;
		switch (Plan.Outline)
		{
		case EIslandOutline::Ring:
		{
			// FROM THE ARRIVAL UP BOTH SIDES TO THE STAIRS, and the yard within, which one road reaches.
			const bool bLargeLeft = IslandDraw(0, 1) == 1;
			Place(0, 12, Home);
			Place(10, -2, bLargeLeft ? Large : Medium);
			Place(24, -1, bLargeLeft ? Medium : Large);
			Place(12, 28, bLargeLeft ? Medium : Large);
			Place(27, 27, bLargeLeft ? Large : Medium);
			Place(18, 13, Medium);
			Join(0, 1);
			Join(1, 2);
			Join(0, 3);
			Join(3, 4);
			Join(5, IslandDraw(1, 4));
			Yard = 5;
			// A SMALL ONE OUTSIDE IT, on one side or on both.
			const int32 Outside = IslandDraw(1, 2);
			for (int32 Each = 0; Each < Outside; ++Each)
			{
				const bool bLeft = (Each == 0) == bLargeLeft;
				Place(IslandDraw(0, 1) ? 0 : 36, bLeft ? -1 : 28, Small);
				Join(WantedPlaces.Last().X == 0 ? (bLeft ? 1 : 3) : (bLeft ? 2 : 4), WantedPlaces.Num() - 1);
			}
			Place(37, 13, Medium);
			Join(2, WantedPlaces.Num() - 1);
			Join(4, WantedPlaces.Num() - 1);
			break;
		}
		case EIslandOutline::Star:
		{
			// THE YARD IN THE MIDDLE, a road to it from the arrival and one from the stairs, and others round it. The second is
			// joined to the arrival too, which closes the ring.
			Place(0, 3, Home);
			Place(17, 13, Large);
			Place(3, 21, Medium);
			Join(0, 1);
			Join(1, 2);
			Join(0, 2);
			Yard = 1;
			const FIntPoint Others[3] = {FIntPoint(19, 30), FIntPoint(16, -4), FIntPoint(33, 3)};
			const int32 First = IslandDraw(0, 2);
			for (int32 Each = 0; Each < 3; ++Each)
			{
				const FIntPoint& Other = Others[(First + Each) % 3];
				Place(Other.X, Other.Y, Each == 0 ? Small : Each == 1 ? Large : Medium);
				Join(1, WantedPlaces.Num() - 1);
			}
			if (IslandDraw(0, 1) == 1)
			{
				Place(5, 35, Small);
				Join(2, WantedPlaces.Num() - 1);
			}
			Place(35, 21, Medium);
			Join(1, WantedPlaces.Num() - 1);
			break;
		}
		case EIslandOutline::Rows:
		{
			// TWO ROWS THAT BEND ROUND ONE SIDE, with two roads across: where there is none is a short cut.
			const int32 Little = IslandDraw(0, 2);
			const int32 Broad = (Little + IslandDraw(1, 2)) % 3;
			Place(0, 13, Home);
			Place(12, 3, Little == 0 ? Small : Large);
			Place(26, 0, Little == 1 ? Small : Little == 0 ? Large : Medium);
			Place(38, 6, Little == 2 ? Small : Medium);
			Place(3, 28, Medium);
			Place(15, 20, Broad == 1 ? Large : Medium);
			Place(28, 16, Broad == 2 ? Large : Medium);
			Place(38, 26, Medium);
			for (const int32 Each : {0, 1, 2, 4, 5, 6})
			{
				Join(Each, Each + 1);
			}
			const int32 First = IslandDraw(0, 2);
			const int32 Second = IslandDraw(First + 1, 3);
			Join(First, 4 + First);
			Join(Second, 4 + Second);
			break;
		}
		default:
		{
			// A LINE OF FIVE THAT GOES FROM SIDE TO SIDE. Two of its middle three are large.
			const int32 Lesser = IslandDraw(1, 3);
			Place(0, 4, Home);
			Place(11, 13, Lesser == 1 ? Medium : Large);
			Place(23, 5, Lesser == 2 ? Medium : Large);
			Place(33, 15, Lesser == 3 ? Medium : Large);
			// TWO TO FOUR BESIDE IT, the first joined to two of the line, which closes a ring.
			const FIntPoint Beside[4] = {FIntPoint(22, 22), FIntPoint(4, 26), FIntPoint(11, -6), FIntPoint(38, 29)};
			const int32 Joined[4] = {1, 1, 2, 3};
			const int32 Left = IslandDraw(1, 3);
			const int32 Many = IslandDraw(2, 3);
			for (int32 Each = 0; Each < 4; ++Each)
			{
				if (Each != 0 && Each == Left && Many == 2)
				{
					continue;
				}
				Place(Beside[Each].X, Beside[Each].Y, Each == 0 || Each == Left % 3 + 1 ? Medium : Small);
				Join(Joined[Each], WantedPlaces.Num() - 1);
				if (Each == 0)
				{
					Join(3, WantedPlaces.Num() - 1);
				}
			}
			Place(44, 5, Medium);
			for (int32 Each = 0; Each < 3; ++Each)
			{
				Join(Each, Each + 1);
			}
			Join(3, WantedPlaces.Num() - 1);
			break;
		}
		}
		if (Yard == INDEX_NONE)
		{
			// NOT ON A SMALL ONE, where it would leave no room.
			TArray<int32> Fit;
			for (int32 Island = 1; Island < Sizes.Num() - 1; ++Island)
			{
				if (Sizes[Island] != Small)
				{
					Fit.Add(Island);
				}
			}
			Yard = Fit[IslandDraw(0, Fit.Num() - 1)];
		}
		Plan.Yard = Yard;

		const bool bMirrored = IslandDraw(0, 1) == 1;
		for (FIntPoint& Where : WantedPlaces)
		{
			Where = IslandGridOrigin + FIntPoint(Where.X * 19 / 20, bMirrored ? 26 - Where.Y : Where.Y);
		}
		Width = IslandGridWidth;
		Height = IslandGridHeight;
		Plan.Cells.Init(EIslandCell::Lava, Width * Height);
		Plan.IslandOf.Init(INDEX_NONE, Width * Height);
		Kept.Init(false, Width * Height);
	}

	/**
	 * A BENT BAND AND NOT A DISC: a round brush drawn along two lines that meet at an angle, broader or narrower as it goes,
	 * with bays bitten out of its shore. A small one is little more than the brush, and the arrival's is short and broad,
	 * because houses stand on it. All in tenths of a cell.
	 */
	FIslandAttempt::FIslandShape FIslandAttempt::DrawAShape(EIslandSize Size)
	{
		const bool bSmall = Size == EIslandSize::Small;
		const bool bLarge = Size == EIslandSize::Large;
		const bool bHome = Size == EIslandSize::Home;
		int32 Reach[3];
		for (int32& One : Reach)
		{
			One = bSmall ? IslandDraw(25, 29) : bHome ? IslandDraw(36, 41) : bLarge ? IslandDraw(33, 38) : IslandDraw(29, 36);
		}
		if (bLarge)
		{
			// BROAD ENOUGH AT ONE PLACE FOR A POOL with ground round it.
			Reach[IslandDraw(0, 2)] = IslandDraw(39, 42);
		}
		const int32 Long = bSmall ? IslandDraw(5, 22) : bHome ? IslandDraw(50, 70) : bLarge ? IslandDraw(75, 85) : IslandDraw(80, 95);
		const int32 Side = IslandDraw(0, 1) ? 1 : -1;
		const int32 Bend = Side * (bSmall ? IslandDraw(0, 6) : bHome ? IslandDraw(15, 30) : bLarge ? IslandDraw(55, 80) : IslandDraw(25, 55));
		// THE OTHER END ON THE SAME SIDE AS THE FIRST, or as far out as the bend, or farther.
		const int32 End = bSmall ? 0 : Bend * IslandDraw(0, bLarge ? 2 : 4) / 3;
		const int32 Half = Long * IslandDraw(35, 65) / 100;
		const FIntPoint Along[3] = {FIntPoint(0, 0), FIntPoint(Half, Bend), FIntPoint(Long, End)};
		const bool bUpright = IslandDraw(0, 1) == 1;

		constexpr int32 Room = 32;
		constexpr int32 Before = 14;
		TArray<bool> In;
		In.Init(false, Room * Room);
		for (int32 Leg = 0; Leg < 2; ++Leg)
		{
			for (int32 Step = 0; Step <= 20; ++Step)
			{
				const FIntPoint At = Along[Leg] + (Along[Leg + 1] - Along[Leg]) * Step / 20;
				const int32 Wide = Reach[Leg] + (Reach[Leg + 1] - Reach[Leg]) * Step / 20;
				for (int32 Index = 0; Index < In.Num(); ++Index)
				{
					const FIntPoint Off = FIntPoint(Index % Room - Before, Index / Room - Before) * 10 - At;
					In[Index] = In[Index] || Off.X * Off.X + Off.Y * Off.Y <= Wide * Wide;
				}
			}
		}
		const FIntPoint Middle = (Along[1] + FIntPoint(5, 5) + FIntPoint(Before, Before) * 10) / 10;

		const int32 Bays = bSmall ? 0 : bLarge ? IslandDraw(2, 3) : IslandDraw(1, bHome ? 1 : 2);
		for (int32 Bay = 0; Bay < Bays; ++Bay)
		{
			TArray<FIntPoint> Shore;
			for (int32 Index = 0; Index < In.Num(); ++Index)
			{
				const FIntPoint At(Index % Room, Index / Room);
				const FIntPoint Off = At - Middle;
				if (In[Index] && Off.X * Off.X + Off.Y * Off.Y > 9
					&& (!In[Index - 1] || !In[Index + 1] || !In[Index - Room] || !In[Index + Room]))
				{
					Shore.Add(At);
				}
			}
			if (Shore.IsEmpty())
			{
				break;
			}
			const FIntPoint At = Shore[IslandDraw(0, Shore.Num() - 1)];
			const int32 Deep = IslandDraw(1, 3);
			for (int32 Index = 0; Index < In.Num(); ++Index)
			{
				const FIntPoint Off = FIntPoint(Index % Room, Index / Room) - At;
				In[Index] = In[Index] && Off.X * Off.X + Off.Y * Off.Y > Deep;
			}
		}

		// WHAT IS NOT IN A SQUARE OF TWO BY TWO GOES BACK TO THE LAVA, and with it what is cut off.
		const TArray<bool> Reached = FCataclysmPlanChecks::ReachedTwoWide(In, Room, Room, Middle);
		FIntRect Box(Room, Room, 0, 0);
		FIslandShape Shape;
		for (int32 Index = 0; Index < In.Num(); ++Index)
		{
			if (Reached[Index])
			{
				const FIntPoint At(Index % Room, Index / Room);
				Shape.Cells.Add(bUpright ? At : FIntPoint(At.Y, At.X));
				Widen(Box, Shape.Cells.Last());
			}
		}
		for (FIntPoint& At : Shape.Cells)
		{
			At = At - Box.Min;
		}
		Shape.Middle = (bUpright ? Middle : FIntPoint(Middle.Y, Middle.X)) - Box.Min;
		Shape.Size = Shape.Cells.IsEmpty() ? FIntPoint(0, 0) : Box.Max - Box.Min;
		return Shape;
	}

	/**
	 * Puts one island down as near to its place as it fits, and the roads from it to those that lie there already. It keeps a
	 * short cut's length away from everything. Four shapes are drawn, and for each the ground up to five cells round the place
	 * is tried in an order of its own, so no two islands lie in a row by rule.
	 */
	bool FIslandAttempt::RaiseOne(int32 Island)
	{
		constexpr int32 Around = 5;
		constexpr int32 Wide = 2 * Around + 1;
		// WHERE NOTHING MORE MAY LIE: every cell that is not lava, and a short cut's length round it.
		TArray<bool> Taken;
		Taken.Init(false, Width * Height);
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			if (Plan.Cells[Index] != EIslandCell::Lava)
			{
				EveryCellOf(Round(FIntPoint(Index % Width, Index / Width), FIslandMaker::LeastGap), [&](const FIntPoint& At)
				{
					if (Contains(At))
					{
						Taken[IslandIndexOf(At)] = true;
					}
					return true;
				});
			}
		}
		for (int32 Drawn = 0; Drawn < 4; ++Drawn)
		{
			const FIslandShape Shape = DrawAShape(Sizes[Island]);
			if (FMath::Min(Shape.Size.X, Shape.Size.Y) < FIslandMaker::LeastSide
				|| FMath::Max(Shape.Size.X, Shape.Size.Y) > FIslandMaker::MostSide)
			{
				continue;
			}
			// EVERY OFFSET ONCE, from a drawn one on: the step shares no divisor with 121.
			const int32 Begin = IslandDraw(0, Wide * Wide - 1);
			for (int32 Try = 0; Try < Wide * Wide; ++Try)
			{
				const int32 Which = (Begin + Try * 47) % (Wide * Wide);
				const FIntPoint First = WantedPlaces[Island] + FIntPoint(Which % Wide - Around, Which / Wide - Around)
					- FIntPoint(Shape.Size.X / 2, Shape.Size.Y / 2);
				bool bFits = true;
				for (const FIntPoint& At : Shape.Cells)
				{
					bFits = Contains(First + At) && !Taken[IslandIndexOf(First + At)];
					if (!bFits)
					{
						break;
					}
				}
				if (!bFits)
				{
					continue;
				}
				for (const FIntPoint& At : Shape.Cells)
				{
					SetRock(First + At, Island);
				}
				Middles.Add(First + Shape.Middle);
				Plan.Islands.Add(FIntRect(First, First + Shape.Size));
				const int32 RoadsBefore = Plan.Roads.Num();
				bool bJoined = true;
				for (const FIntPoint& Link : Links)
				{
					bJoined = bJoined && (FMath::Max(Link.X, Link.Y) != Island || LayTheRoad(Link));
				}
				if (bJoined && AreIslandsOutOfLine())
				{
					return true;
				}
				while (Plan.Roads.Num() > RoadsBefore)
				{
					EveryCellOf(Plan.Roads.Pop().Cells, [this](const FIntPoint& At)
					{
						EIslandCell& Kind = Plan.Cells[IslandIndexOf(At)];
						Kind = Kind == EIslandCell::Road ? EIslandCell::Lava : Kind;
						return true;
					});
				}
				for (const FIntPoint& At : Shape.Cells)
				{
					SetLava(First + At);
				}
				Middles.Pop();
				Plan.Islands.Pop();
			}
		}
		return false;
	}

	/** Whether of every three islands that follow each other by roads one lies off the line of the others. */
	bool FIslandAttempt::AreIslandsOutOfLine() const
	{
		const auto MiddleOf = [this](int32 Island) { return Plan.Islands[Island].Min + Plan.Islands[Island].Max; };
		for (int32 Between = 0; Between < Plan.Islands.Num(); ++Between)
		{
			for (int32 One = 0; One < Plan.Islands.Num(); ++One)
			{
				for (int32 Other = One + 1; Other < Plan.Islands.Num(); ++Other)
				{
					if (One == Between || Other == Between || !AreJoined(One, Between) || !AreJoined(Between, Other))
					{
						continue;
					}
					// TWICE THE MIDDLES, which are halves of cells.
					const FIntPoint A = MiddleOf(One);
					const FIntPoint B = MiddleOf(Between);
					const FIntPoint C = MiddleOf(Other);
					const int32 AlongX = FMath::Max3(A.X, B.X, C.X) - FMath::Min3(A.X, B.X, C.X);
					const int32 AlongY = FMath::Max3(A.Y, B.Y, C.Y) - FMath::Min3(A.Y, B.Y, C.Y);
					if (FMath::Min(AlongX, AlongY) < 2 * FIslandMaker::LeastOffTheLine)
					{
						return false;
					}
				}
			}
		}
		return true;
	}

	bool FIslandAttempt::RaiseTheIslands()
	{
		for (int32 Island = 0; Island < WantedPlaces.Num(); ++Island)
		{
			if (!RaiseOne(Island))
			{
				return false;
			}
		}
		if (!CutTheGrid() || !WidenTheShores())
		{
			return false;
		}
		// NOTHING STANDS IN THE MOUTH OF A ROAD.
		for (const FCataclysmIslandRoad& Road : Plan.Roads)
		{
			KeepFree(FIntRect(Road.Cells.Min - FIntPoint(2, 2), Road.Cells.Max + FIntPoint(2, 2)));
		}
		return true;
	}

	/**
	 * LUMPS GROW FROM THE SHORES, a brush of 20 m at a time, until a floor has ground enough for what is taken from it afterwards.
	 * Not on a small island, not beside a road, and no nearer to another island than a short cut is long.
	 */
	bool FIslandAttempt::WidenTheShores()
	{
		int32 Ground = 0;
		TArray<int32> Shore;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const int32 Island = Plan.IslandOf[Index];
			Ground += Plan.Cells[Index] != EIslandCell::Lava ? 1 : 0;
			if (Island != INDEX_NONE && Sizes[Island] != EIslandSize::Small
				&& !EveryCellOf(Round(FIntPoint(Index % Width, Index / Width), 1), [this](const FIntPoint& At)
					{ return KindAt(At) != EIslandCell::Lava; }))
			{
				Shore.Add(Index);
			}
		}
		const int32 Wanted = FIslandMaker::LeastGroundCells + IslandDraw(60, 110);
		for (int32 Lump = 0; Lump < 60 && Ground < Wanted; ++Lump)
		{
			const int32 Index = Shore[IslandDraw(0, Shore.Num() - 1)];
			const FIntPoint Middle(Index % Width, Index / Width);
			const int32 Island = Plan.IslandOf[Index];
			EveryCellOf(Round(Middle, 2), [&](const FIntPoint& At)
			{
				const FIntPoint Off = At - Middle;
				FIntRect Box = Plan.Islands[Island];
				Widen(Box, At);
				if (Off.X * Off.X + Off.Y * Off.Y <= 5 && At.X > 0 && At.Y > 0 && At.X < Width - 1 && At.Y < Height - 1
					&& Plan.Cells[IslandIndexOf(At)] == EIslandCell::Lava
					&& FMath::Max(Box.Width(), Box.Height()) <= FIslandMaker::MostSide
					&& EveryCellOf(Round(At, 1), [this](const FIntPoint& Each) { return KindAt(Each) != EIslandCell::Road; })
					&& EveryCellOf(Round(At, FIslandMaker::LeastGap), [this, Island](const FIntPoint& Each)
						{ return OwnerAt(Each) == INDEX_NONE || OwnerAt(Each) == Island; }))
				{
					SetRock(At, Island);
					Plan.Islands[Island] = Box;
					++Ground;
				}
				return true;
			});
		}
		// WHAT IS NOT IN A SQUARE OF TWO BY TWO OF ITS OWN ISLAND GOES BACK TO THE LAVA.
		for (int32 Island = 0; Island < Middles.Num(); ++Island)
		{
			TArray<bool> Own;
			for (const int32 Owner : Plan.IslandOf)
			{
				Own.Add(Owner == Island);
			}
			const TArray<bool> Reached = FCataclysmPlanChecks::ReachedTwoWide(Own, Width, Height, Middles[Island]);
			for (int32 Index = 0; Index < Own.Num(); ++Index)
			{
				if (Own[Index] && !Reached[Index])
				{
					SetLava(FIntPoint(Index % Width, Index / Width));
				}
			}
		}
		return Ground >= Wanted;
	}

	/** The grid ends one cell past the outermost ground. False when that is longer than a creature sees. */
	bool FIslandAttempt::CutTheGrid()
	{
		FIntRect Box(Width, Height, 0, 0);
		for (const FIntRect& Island : Plan.Islands)
		{
			Widen(Box, Island.Min);
			Widen(Box, Island.Max - FIntPoint(1, 1));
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
		for (FIntRect& Island : Plan.Islands)
		{
			Island = FIntRect(Island.Min - First, Island.Max - First);
		}
		for (FCataclysmIslandRoad& Road : Plan.Roads)
		{
			Road.Cells = FIntRect(Road.Cells.Min - First, Road.Cells.Max - First);
		}
		Width = Size.X;
		Height = Size.Y;
		Kept.Init(false, Width * Height);
		return Width * Width + Height * Height <= FIslandMaker::MostDiagonalCells * FIslandMaker::MostDiagonalCells;
	}

	/** Which walked cells have no lava within sight. */
	TArray<bool> FIslandAttempt::FarFromLava() const
	{
		TArray<bool> Far;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Here(Index % Width, Index / Width);
			Far.Add(FCataclysmIslandPlan::IsOpen(Plan.Cells[Index])
					&& EveryCellOf(Round(Here, FIslandMaker::SightOfLava), [this, &Here](const FIntPoint& At)
			{
				const FIntPoint Off = At - Here;
				return Off.X * Off.X + Off.Y * Off.Y > FIslandMaker::SightOfLava * FIslandMaker::SightOfLava
					|| KindAt(At) != EIslandCell::Lava;
			}));
		}
		return Far;
	}

	/**
	 * POOLS OF LAVA WITHIN THE ISLANDS: one in the largest on every floor, and more, each where it brings lava into sight of
	 * the most places, until it is in sight from as many as is wanted. False when the largest has no room for one.
	 */
	bool FIslandAttempt::LetTheLavaIn()
	{
		TArray<int32> Land;
		Land.Init(0, Middles.Num());
		int32 Ground = 0;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			Ground += FCataclysmIslandPlan::IsOpen(Plan.Cells[Index]) ? 1 : 0;
			if (Plan.IslandOf[Index] != INDEX_NONE)
			{
				++Land[Plan.IslandOf[Index]];
			}
		}
		const int32 Largest = Land.IndexOfByKey(FMath::Max(Land));
		for (int32 Pool = 0; Pool < 2 * FIslandMaker::MostIslands; ++Pool)
		{
			const TArray<bool> Far = FarFromLava();
			int32 HowFar = 0;
			for (const bool bFar : Far)
			{
				HowFar += bFar ? 1 : 0;
			}
			if (Pool > 0 && HowFar * 100 <= Ground * (100 - FIslandMaker::WantedHundredthsInSightOfLava))
			{
				break;
			}
			FIntRect Best;
			int32 Most = 0;
			for (int32 Long = FIslandMaker::LeastPoolSide; Long <= FIslandMaker::MostPoolSide; ++Long)
			{
				for (int32 Broad = FIslandMaker::LeastPoolSide; Broad <= FIslandMaker::MostPoolSide; ++Broad)
				{
					if (Long == FIslandMaker::MostPoolSide && Broad == FIslandMaker::MostPoolSide)
					{
						continue;
					}
					for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
					{
						const FIntPoint At(Index % Width, Index / Width);
						const int32 Island = Plan.IslandOf[Index];
						if (Island == INDEX_NONE || (Pool == 0 && Island != Largest))
						{
							continue;
						}
						const FIntPoint Room(FIslandMaker::GroundRoundAPool, FIslandMaker::GroundRoundAPool);
						const FIntRect Lava(At, At + FIntPoint(Long, Broad));
						if (!EveryCellOf(Lava, [this](const FIntPoint& Each) { return Contains(Each) && !Kept[IslandIndexOf(Each)]; })
							|| !EveryCellOf(FIntRect(Lava.Min - Room, Lava.Max + Room), [this, Island](const FIntPoint& Each)
								{ return OwnerAt(Each) == Island && Plan.Cells[IslandIndexOf(Each)] == EIslandCell::Rock; }))
						{
							continue;
						}
						// WHAT IT BRINGS INTO SIGHT, less a third of the ground it takes.
						int32 Worth = 0;
						EveryCellOf(FIntRect(Lava.Min - Room, Lava.Max + Room), [&](const FIntPoint& Each)
						{
							Worth += Far[IslandIndexOf(Each)] ? 3 : 0;
							return true;
						});
						Worth -= Long * Broad;
						if (Worth > Most)
						{
							Most = Worth;
							Best = Lava;
						}
					}
				}
			}
			if (Most <= 0)
			{
				return Pool > 0;
			}
			// A LARGER ONE LOSES A CORNER, so it is no rectangle.
			const FIntPoint Size = Best.Max - Best.Min;
			const FIntPoint Corner(IslandDraw(0, 1) ? Best.Min.X : Best.Max.X - 1, IslandDraw(0, 1) ? Best.Min.Y : Best.Max.Y - 1);
			EveryCellOf(Best, [&](const FIntPoint& Each)
			{
				if (Size.X + Size.Y < 5 || Each != Corner)
				{
					SetLava(Each);
					--Ground;
				}
				return true;
			});
		}
		return true;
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
			// ONLY WHERE BOTH LIE: the lines the two boxes share, from the lower end of the one to the upper of the other.
			const FIntRect& One = Plan.Islands[From];
			const FIntRect& Other = Plan.Islands[To];
			const int32 FirstAcross = bAlongX ? FMath::Max(One.Min.Y, Other.Min.Y) : FMath::Max(One.Min.X, Other.Min.X);
			const int32 LastAcross = bAlongX ? FMath::Min(One.Max.Y, Other.Max.Y) : FMath::Min(One.Max.X, Other.Max.X);
			const int32 FirstAlong = bAlongX ? FMath::Min(One.Min.X, Other.Min.X) : FMath::Min(One.Min.Y, Other.Min.Y);
			const int32 LastAlong = bAlongX ? FMath::Max(One.Max.X, Other.Max.X) : FMath::Max(One.Max.Y, Other.Max.Y);
			const FIntPoint Way = Middles[To] - Middles[From];
			const bool bForward = (bAlongX ? Way.X : Way.Y) > 0;
			const int32 Lower = bForward ? From : To;
			const int32 Upper = bForward ? To : From;
			for (int32 Across = FirstAcross; Across + Wide <= LastAcross; ++Across)
			{
				// THE NEAREST SHORES OF EACH LINE, and the strip from the least of the lower ones to the most of the upper.
				int32 Begin = MAX_int32;
				int32 End = MIN_int32;
				int32 Shortest = MAX_int32;
				for (int32 Line = Across; Line < Across + Wide; ++Line)
				{
					int32 Last = MIN_int32;
					int32 First = MAX_int32;
					for (int32 Along = FirstAlong; Along < LastAlong; ++Along)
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

	/** A strip of iron plates or stone from one shore to the other, 12 metres wide where that fits and it was drawn, else 8. */
	bool FIslandAttempt::LayTheRoad(const FIntPoint& Link)
	{
		TArray<FCrossing> Strips;
		for (int32 Wide = IslandDraw(FIslandMaker::LeastRoadWide, FIslandMaker::MostRoadWide);
			 Strips.IsEmpty() && Wide >= FIslandMaker::LeastRoadWide; --Wide)
		{
			Strips = CrossingsBetween(Link.X, Link.Y, Wide, FIslandMaker::LeastRoadLong, FIslandMaker::MostRoadLong);
		}
		if (Strips.IsEmpty())
		{
			return false;
		}
		FCataclysmIslandRoad Road;
		Road.From = Link.X;
		Road.To = Link.Y;
		Road.Cells = Strips[IslandDraw(0, Strips.Num() - 1)].Lava;
		Road.bIron = IslandDraw(0, 1) == 1;
		EveryCellOf(Road.Cells, [this](const FIntPoint& At)
		{
			EIslandCell& Kind = Plan.Cells[IslandIndexOf(At)];
			Kind = Kind == EIslandCell::Lava ? EIslandCell::Road : Kind;
			return true;
		});
		Plan.Roads.Add(Road);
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
					SetLava(At);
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

	/** THE PLAYER'S OWN LAND ENDS HERE: burnt houses, a well, a cart and the road, on the first floors and fewer each floor.
	 *  False when not one house found room. */
	bool FIslandAttempt::LeaveWhatWasHome()
	{
		const int32 Houses = FIslandMaker::HousesOnTheFirstFloor + 1 - FMath::Max(1, FloorNumber);
		if (Houses <= 0)
		{
			return true;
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
		int32 Built = 0;
		for (int32 House = 0; House < Houses; ++House)
		{
			Built += Stand(0, IslandDraw(0, 1) ? FIntPoint(2, 2) : FIntPoint(2, 3), EIslandCell::House) ? 1 : 0;
		}
		if (Houses > 1)
		{
			Stand(0, FIntPoint(1, 1), EIslandCell::Well);
			Stand(0, IslandDraw(0, 1) ? FIntPoint(1, 2) : FIntPoint(2, 1), EIslandCell::Cart);
		}
		return Built > 0;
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

		// ONLY WHAT SAVES A LONG WALK IS A SHORT CUT, and only with nothing but lava between its two shores: what one short
		// cut lets jut out may lie in the gap of another.
		int32 WorthIt = 0;
		for (FCataclysmIslandShortCut& Cut : Plan.ShortCuts)
		{
			const FIntPoint Over = Cut.There - Cut.Here;
			const FIntPoint Step(FMath::Sign(Over.X), FMath::Sign(Over.Y));
			bool bOverLava = Plan.IsOpen(KindAt(Cut.Here)) && Plan.IsOpen(KindAt(Cut.There));
			for (FIntPoint Each = Cut.Here + Step; Each != Cut.There; Each += Step)
			{
				bOverLava = bOverLava && KindAt(Each) == EIslandCell::Lava;
			}
			Cut.StepsRound = bOverLava ? CataclysmFloorDistancesFrom(Floor, Cut.Here)[IslandIndexOf(Cut.There)] : 0;
			WorthIt += Cut.StepsRound >= FIslandMaker::LeastStepsRound ? 1 : 0;
		}
		Plan.ShortCuts.RemoveAll([](const FCataclysmIslandShortCut& Cut)
			{ return Cut.StepsRound < FIslandMaker::LeastStepsRound; });
		if (WorthIt < FIslandMaker::LeastShortCuts)
		{
			return false;
		}

		// LAVA IN SIGHT from three places in four, and the largest island two and a half times the smallest or more. EVERY ISLAND
		// HAS A FREE CIRCLE OF 12 METRES for a fight. THE BOXES ROUND THE ISLANDS AS THEY ARE NOW, with what juts out toward a short cut.
		int32 Far = 0;
		for (const bool bFar : FarFromLava())
		{
			Far += bFar ? 1 : 0;
		}
		TArray<int32> Land;
		Land.Init(0, Middles.Num());
		TSet<int32> WithRoom;
		Plan.Islands.Init(FIntRect(Width, Height, 0, 0), Middles.Num());
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			if (Plan.IslandOf[Index] != INDEX_NONE)
			{
				++Land[Plan.IslandOf[Index]];
				Widen(Plan.Islands[Plan.IslandOf[Index]], FIntPoint(Index % Width, Index / Width));
				if (EveryCellOf(Round(FIntPoint(Index % Width, Index / Width), 1),
								[this](const FIntPoint& At) { return FCataclysmIslandPlan::IsOpen(KindAt(At)); }))
				{
					WithRoom.Add(Plan.IslandOf[Index]);
				}
			}
		}
		return WithRoom.Num() == Middles.Num() && Far * 100 <= Ground * (100 - FIslandMaker::LeastHundredthsInSightOfLava)
			&& FMath::Max(Land) * 10 >= FMath::Min(Land) * FIslandMaker::LeastTenthsLargestToSmallest && AreIslandsOutOfLine();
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

FIntPoint FCataclysmIslandMaker::StatueShoreOf(const FCataclysmFloorPlan& Plan)
{
	FIntPoint Best(-1, -1);
	const FCataclysmIslandPlan& Islands = Plan.Islands;
	const int32 Exit = Plan.IndexOf(Plan.Exit);
	if (!Islands.bLastFloor || Islands.IsEmpty() || Exit == INDEX_NONE)
	{
		return Best;
	}

	// EVERY CELL OF A SHORTEST WAY TO THE STAIRS: the steps to it and the steps from it on are the whole walk together.
	const TArray<int32> FromTheStart = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
	const TArray<int32> FromTheStairs = CataclysmFloorDistancesFrom(Plan, Plan.Exit);
	const int32 Last = Islands.Islands.Num() - 1;
	TArray<FIntPoint> Way;
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		if (FromTheStart[Index] >= 0 && FromTheStart[Index] + FromTheStairs[Index] == FromTheStart[Exit])
		{
			Way.Add(Plan.CellAt(Index));
		}
	}

	const auto HasRoom = [&](const FIntPoint& Shore)
	{
		for (int32 X = 1; X <= StatueAhead; ++X)
		{
			for (int32 Y = -StatueAside; Y <= StatueAside; ++Y)
			{
				const FIntPoint At = Shore + FIntPoint(X, Y);
				const int32 Here = Plan.IndexOf(At);
				if (Here != INDEX_NONE && Islands.Cells[Here] != ECataclysmIslandCell::Lava)
				{
					return false;
				}
				for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
				{
					const int32 Beside = Plan.IndexOf(At + Step);
					if (Beside != INDEX_NONE && Islands.Cells[Beside] == ECataclysmIslandCell::Road)
					{
						return false;
					}
				}
				for (const FCataclysmIslandShortCut& Cut : Islands.ShortCuts)
				{
					if (At.X >= FMath::Min(Cut.Here.X, Cut.There.X) && At.X <= FMath::Max(Cut.Here.X, Cut.There.X)
						&& At.Y >= FMath::Min(Cut.Here.Y, Cut.There.Y) && At.Y <= FMath::Max(Cut.Here.Y, Cut.There.Y))
					{
						return false;
					}
				}
			}
		}
		return true;
	};
	int32 Nearest = TNumericLimits<int32>::Max();
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		const FIntPoint Shore = Plan.CellAt(Index);
		if (Islands.IslandOf[Index] != Last || !Plan.IsFloor(Shore) || !HasRoom(Shore))
		{
			continue;
		}
		for (const FIntPoint& Walked : Way)
		{
			const FIntPoint Off = Shore - Walked;
			if (FMath::Abs(Off.X) <= MostStatueAhead && FMath::Abs(Off.Y) <= MostStatueAside && Off.SizeSquared() < Nearest)
			{
				Nearest = Off.SizeSquared();
				Best = Shore;
			}
		}
	}
	return Best;
}
