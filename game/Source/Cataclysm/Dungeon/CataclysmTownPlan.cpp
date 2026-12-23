// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmTownPlan.h"

#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Math/RandomStream.h"

namespace
{
	using ETownCell = ECataclysmTownCell;
	using ETownPlace = ECataclysmTownPlace;
	using ETownOutline = ECataclysmTownOutline;
	using FTownMaker = FCataclysmTownMaker;

	/** The seed's names for the two things every town of a dungeon goes round in turn. */
	constexpr int32 TownOutlineSalt = 0x746F776E;
	constexpr int32 TownChapelSalt = 0x63686170;

	/** The most blocks of one kind a town has. */
	constexpr int32 TownMostOf(ETownPlace Kind)
	{
		switch (Kind)
		{
		case ETownPlace::Square: return 3;
		case ETownPlace::Yard: return 4;
		case ETownPlace::Garden: return 3;
		case ETownPlace::Row: return 4;
		case ETownPlace::Bridge: return 4;
		case ETownPlace::Houses: return 5;
		default: return 1;
		}
	}

	/** The four sides of a block, as the grid is drawn: -Y, +X, +Y, -X. */
	enum : int32
	{
		TownTop = 0,
		TownRight = 1,
		TownBottom = 2,
		TownLeft = 3,
	};

	bool TownSideIsAcross(int32 Side)
	{
		return Side == TownTop || Side == TownBottom;
	}

	int32 TownFloorDivide(int32 Of, int32 By)
	{
		return Of >= 0 ? Of / By : -((-Of + By - 1) / By);
	}

	/** A strip of street, or the gap of a torn town, and whether it runs along Y. */
	struct FTownStrip
	{
		FIntRect Rect;
		bool bAlongY = false;
	};

	/**
	 * One attempt at a town, in whole numbers only.
	 *
	 * THE ORDER OF THE DRAWS IS THE TOWN. Every step below takes its numbers from one stream, so a draw added, taken
	 * away or moved gives every seed another town. `docs/DECISIONS.md` has the rules each step keeps.
	 */
	class FTownAttempt
	{
	public:
		FTownAttempt(FRandomStream& InStream, int32 InWidth, int32 InHeight, bool bInBoss, ETownOutline InOutline,
					 int32 InWantedChapel)
			: Stream(InStream), Width(InWidth), Height(InHeight), bBoss(bInBoss), Outline(InOutline),
			  WantedChapel(InWantedChapel)
		{
			Cells.Init(ETownCell::Depth, Width * Height);
			BlockOf.Init(INDEX_NONE, Width * Height);
			Keep.Init(false, Width * Height);
		}

		bool Run();
		void Give(FCataclysmFloorPlan& OutPlan, bool bBossRoom) const;

	private:
		int32 Draw(int32 Least, int32 Most)
		{
			return Stream.RandRange(Least, Most);
		}

		bool Coin()
		{
			return Draw(0, 1) == 0;
		}

		template <typename T>
		void Shuffle(TArray<T>& Items)
		{
			for (int32 Index = Items.Num() - 1; Index > 0; --Index)
			{
				Items.Swap(Index, Draw(0, Index));
			}
		}

		int32 IndexOf(int32 X, int32 Y) const
		{
			return Y * Width + X;
		}

		/** Inside the ring of cells round the grid, which is always depth. */
		bool IsInside(int32 X, int32 Y) const
		{
			return X >= 1 && Y >= 1 && X < Width - 1 && Y < Height - 1;
		}

		ETownCell At(int32 X, int32 Y) const
		{
			return X >= 0 && Y >= 0 && X < Width && Y < Height ? Cells[IndexOf(X, Y)] : ETownCell::Depth;
		}

		static bool IsOpenCell(ETownCell Cell)
		{
			return Cell == ETownCell::Street || Cell == ETownCell::Ground;
		}

		bool IsOpen(int32 X, int32 Y) const
		{
			return IsOpenCell(At(X, Y));
		}

		bool IsOpen(const FIntPoint& Cell) const
		{
			return IsOpen(Cell.X, Cell.Y);
		}

		void Fill(int32 X0, int32 Y0, int32 X1, int32 Y1, ETownCell Kind);
		void Fill(int32 X0, int32 Y0, int32 X1, int32 Y1, ETownCell Kind, int32 Block);
		void KeepAround(int32 X0, int32 Y0, int32 X1, int32 Y1);

		int32 BlockOfKind(ETownPlace Kind) const
		{
			return Kinds.IndexOfByKey(Kind);
		}

		void Split(FIntRect Rect, int32 Depth);
		void LayOut();
		bool AreNeighbours(const FIntRect& One, const FIntRect& Other) const;
		TArray<int32> StreetSides(const FIntRect& Rect) const;
		TArray<FIntPoint> StreetBeside(const FIntRect& Rect) const;
		TArray<int32> Distances(const TArray<FIntPoint>& From) const;
		bool ChooseKinds();
		void Opening(const FIntRect& Rect, int32 Side, int32 Wide, int32 Deep, int32 Block);
		FIntRect HouseSides(const FIntRect& Rect, TArray<int32>& Sides, int32 Block, int32 Least);
		bool CarvePlaces();
		void CarveTheGate(const FIntRect& Rect, const TArray<int32>& Sides, int32 Block);
		void CarveTheChapel(const FIntRect& Rect, int32 Block);
		bool Bridge(const TArray<TArray<FIntPoint>>& Rows, int32 Short);
		bool Bridges();
		TArray<int32> Offsets(int32 Length, int32 Low, int32 High);
		FIntPoint Bent(FIntPoint Cell) const;
		void Bend();
		void Bite();
		void Crack();
		bool TryCut(const TArray<FIntPoint>& Cut, int32 LeastLoops, int32 MayLose, bool bEveryKind);
		int32 ReachAll();
		void Tidy();
		int32 CountLoops();
		void CutStreets();
		void BreakStubs();
		void FillPits();
		void BuildHouses();
		FCataclysmTownHouse Turned(int32 X, int32 Y, int32 Across, int32 Down, bool bBroken);
		bool Finish();

		FRandomStream& Stream;
		const int32 Width;
		const int32 Height;
		const bool bBoss;
		const ETownOutline Outline;
		const int32 WantedChapel;

		TArray<ETownCell> Cells;
		TArray<int32> BlockOf;
		TArray<bool> Keep;
		TArray<FIntRect> Leaves;
		TArray<ETownPlace> Kinds;
		TArray<FTownStrip> Strips;
		TArray<int32> Have;
		TArray<FCataclysmTownHouse> Houses;

		FTownStrip Gap;
		FIntRect Hole = FIntRect(0, 0, 0, 0);
		int32 Island = INDEX_NONE;
		TArray<FIntPoint> Held;
		bool bBentAlready = false;
		bool bRingOpen = false;

		int32 ChapelShape = INDEX_NONE;
		int32 ChapelAcross = 0;
		int32 ChapelDeep = 0;
		int32 ChapelSide = 0;
		FIntRect Room = FIntRect(0, 0, 0, 0);
		FIntPoint Door = FIntPoint(-1, -1);
		int32 FountainBlock = INDEX_NONE;
		FIntPoint Basin = FIntPoint(-1, -1);
		FIntPoint Entrance = FIntPoint(-1, -1);
		FIntPoint Exit = FIntPoint(-1, -1);
		TArray<int32> PushX;
		TArray<int32> PushY;
		int32 Loops = 0;
	};

	void FTownAttempt::Fill(int32 X0, int32 Y0, int32 X1, int32 Y1, ETownCell Kind)
	{
		for (int32 Y = Y0; Y < Y1; ++Y)
		{
			for (int32 X = X0; X < X1; ++X)
			{
				if (IsInside(X, Y))
				{
					Cells[IndexOf(X, Y)] = Kind;
				}
			}
		}
	}

	void FTownAttempt::Fill(int32 X0, int32 Y0, int32 X1, int32 Y1, ETownCell Kind, int32 Block)
	{
		Fill(X0, Y0, X1, Y1, Kind);
		for (int32 Y = Y0; Y < Y1; ++Y)
		{
			for (int32 X = X0; X < X1; ++X)
			{
				if (IsInside(X, Y))
				{
					BlockOf[IndexOf(X, Y)] = Block;
				}
			}
		}
	}

	void FTownAttempt::KeepAround(int32 X0, int32 Y0, int32 X1, int32 Y1)
	{
		for (int32 Y = Y0; Y < Y1; ++Y)
		{
			for (int32 X = X0; X < X1; ++X)
			{
				if (IsInside(X, Y))
				{
					Keep[IndexOf(X, Y)] = true;
				}
			}
		}
	}

	// ---------------------------------------------------------------- 1. the streets divide the town into blocks

	void FTownAttempt::Split(FIntRect Rect, int32 Depth)
	{
		constexpr int32 Leaf = FTownMaker::LeastBlockSide;
		const int32 W = Rect.Width();
		const int32 H = Rect.Height();
		const int32 Wide = Depth == 0 ? Draw(3, 4) : Draw(2, 3);
		const bool bCanX = W >= 2 * Leaf + Wide;
		const bool bCanY = H >= 2 * Leaf + Wide;
		const int32 Longer = FMath::Max(W, H);

		// NOW AND THEN A LONG BLOCK STAYS WHOLE, so that a chapel's nave finds one.
		const bool bForANave = FMath::Min(W, H) >= 12 && Longer >= 16 && Longer <= 18 && Draw(0, 2) == 0;
		if (!(bCanX || bCanY) || bForANave
			|| (Longer <= FTownMaker::MostBlockSide && Outline != ETownOutline::Ridge && Draw(0, 3) > 0))
		{
			Leaves.Add(Rect);
			return;
		}

		if (bCanX && (!bCanY || W > H || (W == H && Coin())))
		{
			const int32 Where = Rect.Min.X + Draw(Leaf, W - Wide - Leaf);
			Strips.Add({FIntRect(Where, Rect.Min.Y, Where + Wide, Rect.Max.Y), true});
			Split(FIntRect(Rect.Min.X, Rect.Min.Y, Where, Rect.Max.Y), Depth + 1);
			Split(FIntRect(Where + Wide, Rect.Min.Y, Rect.Max.X, Rect.Max.Y), Depth + 1);
		}
		else
		{
			const int32 Where = Rect.Min.Y + Draw(Leaf, H - Wide - Leaf);
			Strips.Add({FIntRect(Rect.Min.X, Where, Rect.Max.X, Where + Wide), false});
			Split(FIntRect(Rect.Min.X, Rect.Min.Y, Rect.Max.X, Where), Depth + 1);
			Split(FIntRect(Rect.Min.X, Where + Wide, Rect.Max.X, Rect.Max.Y), Depth + 1);
		}
	}

	/** The outline decides where blocks may be. */
	void FTownAttempt::LayOut()
	{
		Leaves.Reset();
		Strips.Reset();
		Island = INDEX_NONE;

		if (Outline == ETownOutline::Whole)
		{
			Split(FIntRect(2, 2, Width - 2, Height - 2), 0);
		}
		else if (Outline == ETownOutline::Ridge)
		{
			const int32 Across = Draw(FTownMaker::LeastRidgeAcross, FTownMaker::MostRidgeAcross);
			if (Width >= Height)
			{
				const int32 Y = (Height - Across) / 2;
				Split(FIntRect(2, Y, Width - 2, Y + Across), 0);
			}
			else
			{
				const int32 X = (Width - Across) / 2;
				Split(FIntRect(X, 2, X + Across, Height - 2), 0);
			}
		}
		else if (Outline == ETownOutline::Torn)
		{
			const int32 Wide = Draw(3, 5);
			const bool bAlongY = Width > Height || (Width == Height && Coin());
			const int32 Long = bAlongY ? Width : Height;
			const int32 Where = Draw(Long * 2 / 5, Long * 3 / 5 - Wide);
			if (bAlongY)
			{
				Gap = {FIntRect(Where, 0, Where + Wide, Height), true};
				Split(FIntRect(2, 2, Where, Height - 2), 1);
				Split(FIntRect(Where + Wide, 2, Width - 2, Height - 2), 1);
			}
			else
			{
				Gap = {FIntRect(0, Where, Width, Where + Wide), false};
				Split(FIntRect(2, 2, Width - 2, Where), 1);
				Split(FIntRect(2, Where + Wide, Width - 2, Height - 2), 1);
			}
		}
		else
		{
			const int32 HoleW = Draw(11, FMath::Min(14, Width - 25));
			const int32 HoleH = Draw(11, FMath::Min(14, Height - 25));
			const int32 X0 = (Width - HoleW) / 2 + Draw(-1, 1);
			const int32 Y0 = (Height - HoleH) / 2 + Draw(-1, 1);
			const int32 X1 = X0 + HoleW;
			const int32 Y1 = Y0 + HoleH;
			Hole = FIntRect(X0, Y0, X1, Y1);
			const int32 A = X0 - 3;
			const int32 B = Y0 - 3;
			const int32 C = X1 + 3;
			const int32 D = Y1 + 3;

			// A STREET ALL THE WAY ROUND THE HOLE, AND ONE FROM EACH OF ITS CORNERS TO THE OUTSIDE.
			Strips.Add({FIntRect(A, B, C, Y0), false});
			Strips.Add({FIntRect(A, Y1, C, D), false});
			Strips.Add({FIntRect(A, Y0, X0, Y1), true});
			Strips.Add({FIntRect(X1, Y0, C, Y1), true});
			Strips.Add({FIntRect(X1, 2, C, B), true});
			Strips.Add({FIntRect(C, Y1, Width - 2, D), false});
			Strips.Add({FIntRect(A, D, X0, Height - 2), true});
			Strips.Add({FIntRect(2, B, A, Y0), false});
			Split(FIntRect(2, 2, X1, B), 1);
			Split(FIntRect(C, 2, Width - 2, Y1), 1);
			Split(FIntRect(X0, D, Width - 2, Height - 2), 1);
			Split(FIntRect(2, Y0, A, Height - 2), 1);

			if (FMath::Min(HoleW, HoleH) >= 13 && Coin())
			{
				const int32 X = (X0 + X1) / 2 - 2;
				const int32 Y = (Y0 + Y1) / 2 - 2;
				Island = Leaves.Num();
				Leaves.Add(FIntRect(X, Y, X + 4, Y + 4));
			}
		}
	}

	/** Whether two blocks stand side by side, with at most a street between them. */
	bool FTownAttempt::AreNeighbours(const FIntRect& One, const FIntRect& Other) const
	{
		const int32 OverX = FMath::Min(One.Max.X, Other.Max.X) - FMath::Max(One.Min.X, Other.Min.X);
		const int32 OverY = FMath::Min(One.Max.Y, Other.Max.Y) - FMath::Max(One.Min.Y, Other.Min.Y);
		return (OverX >= 2 && OverY >= -4 && OverY <= 0) || (OverY >= 2 && OverX >= -4 && OverX <= 0);
	}

	/** The sides of a block a street runs along. */
	TArray<int32> FTownAttempt::StreetSides(const FIntRect& Rect) const
	{
		const int32 MidX = (Rect.Min.X + Rect.Max.X) / 2;
		const int32 MidY = (Rect.Min.Y + Rect.Max.Y) / 2;
		const FIntPoint Probes[4] = {FIntPoint(MidX, Rect.Min.Y - 1), FIntPoint(Rect.Max.X, MidY),
									 FIntPoint(MidX, Rect.Max.Y), FIntPoint(Rect.Min.X - 1, MidY)};
		TArray<int32> Sides;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			if (At(Probes[Side].X, Probes[Side].Y) == ETownCell::Street)
			{
				Sides.Add(Side);
			}
		}
		return Sides;
	}

	TArray<FIntPoint> FTownAttempt::StreetBeside(const FIntRect& Rect) const
	{
		TArray<FIntPoint> Out;
		const auto AddStreet = [this, &Out](int32 X, int32 Y)
		{
			if (At(X, Y) == ETownCell::Street)
			{
				Out.Add(FIntPoint(X, Y));
			}
		};
		for (int32 X = Rect.Min.X; X < Rect.Max.X; ++X)
		{
			AddStreet(X, Rect.Min.Y - 1);
			AddStreet(X, Rect.Max.Y);
		}
		for (int32 Y = Rect.Min.Y; Y < Rect.Max.Y; ++Y)
		{
			AddStreet(Rect.Min.X - 1, Y);
			AddStreet(Rect.Max.X, Y);
		}
		return Out;
	}

	/** How far each open cell is from the nearest of `From`. No open cell is on the border, so every step is on the grid. */
	TArray<int32> FTownAttempt::Distances(const TArray<FIntPoint>& From) const
	{
		TArray<int32> Away;
		Away.Init(INDEX_NONE, Width * Height);
		TArray<int32> Queue;
		Queue.Reserve(Width * Height);
		for (const FIntPoint& Cell : From)
		{
			if (IsOpen(Cell) && Away[IndexOf(Cell.X, Cell.Y)] < 0)
			{
				Away[IndexOf(Cell.X, Cell.Y)] = 0;
				Queue.Add(IndexOf(Cell.X, Cell.Y));
			}
		}
		const int32 Steps[4] = {1, -1, Width, -Width};
		for (int32 Read = 0; Read < Queue.Num(); ++Read)
		{
			const int32 Here = Queue[Read];
			for (const int32 Step : Steps)
			{
				if (Away[Here + Step] < 0 && IsOpenCell(Cells[Here + Step]))
				{
					Away[Here + Step] = Away[Here] + 1;
					Queue.Add(Here + Step);
				}
			}
		}
		return Away;
	}

	// ---------------------------------------------------------------- 2. what each block is

	bool FTownAttempt::ChooseKinds()
	{
		const int32 Count = Leaves.Num();
		Kinds.Init(ETownPlace::Count, Count);
		TArray<TArray<int32>> Near;
		Near.SetNum(Count);
		for (int32 One = 0; One < Count; ++One)
		{
			for (int32 Other = 0; Other < Count; ++Other)
			{
				if (Other != One && AreNeighbours(Leaves[One], Leaves[Other]))
				{
					Near[One].Add(Other);
				}
			}
		}

		// THE CHAPEL FIRST, in a block with room for it on the side of a street.
		TArray<int32> Shapes;
		if (WantedChapel != INDEX_NONE)
		{
			Shapes.Add(WantedChapel);
		}
		else
		{
			Shapes = {0, 1, 2};
			Shuffle(Shapes);
		}
		int32 Chapel = INDEX_NONE;
		for (const int32 Shape : Shapes)
		{
			int32 Across = 0;
			int32 Deep = 0;
			if (Shape == static_cast<int32>(ECataclysmTownChapel::Square))
			{
				Across = bBoss ? Draw(10, 12) : Draw(8, 9);
				Deep = Across;
			}
			else if (Shape == static_cast<int32>(ECataclysmTownChapel::Nave))
			{
				const bool bSmall = !bBoss && Coin();
				Across = bBoss ? 10 : (bSmall ? 7 : 8);
				Deep = bBoss ? 15 : (bSmall ? 11 : 12);
			}
			else
			{
				Across = bBoss ? Draw(10, 11) : Draw(8, 9);
				Deep = Across + (bBoss ? 2 : 1);
			}

			TArray<FIntPoint> Can;
			for (int32 Block = 0; Block < Count; ++Block)
			{
				if (Block == Island)
				{
					continue;
				}
				for (const int32 Side : StreetSides(Leaves[Block]))
				{
					const bool bAcross = TownSideIsAcross(Side);
					const int32 U = bAcross ? Leaves[Block].Width() : Leaves[Block].Height();
					const int32 V = bAcross ? Leaves[Block].Height() : Leaves[Block].Width();
					if (U >= Across + 2 && V >= Deep + 2)
					{
						Can.Add(FIntPoint(Block, Side));
					}
				}
			}
			if (Can.Num() > 0)
			{
				const FIntPoint Pick = Can[Draw(0, Can.Num() - 1)];
				Chapel = Pick.X;
				ChapelSide = Pick.Y;
				ChapelShape = Shape;
				ChapelAcross = Across;
				ChapelDeep = Deep;
				break;
			}
		}
		if (Chapel == INDEX_NONE)
		{
			return false;
		}
		Kinds[Chapel] = ETownPlace::Chapel;

		// THE GATE FAR FROM IT. Torn in two, on the other side of the gap, where no street of the chapel's leads yet.
		const TArray<int32> FromChapel = Distances(StreetBeside(Leaves[Chapel]));
		TArray<int32> Away;
		int32 Farthest = INDEX_NONE;
		for (const FIntRect& Leaf : Leaves)
		{
			int32 Least = INDEX_NONE;
			for (const FIntPoint& Cell : StreetBeside(Leaf))
			{
				const int32 Here = FromChapel[IndexOf(Cell.X, Cell.Y)];
				if (Here >= 0 && (Least < 0 || Here < Least))
				{
					Least = Here;
				}
			}
			Away.Add(Least);
			Farthest = FMath::Max(Farthest, Least);
		}
		TArray<int32> Edge;
		for (int32 Block = 0; Block < Count; ++Block)
		{
			const int32 Sides = StreetSides(Leaves[Block]).Num();
			const bool bFar = Outline == ETownOutline::Torn ? Away[Block] < 0 : Away[Block] * 10 >= Farthest * 4;
			if (Block != Chapel && Block != Island && !Near[Chapel].Contains(Block) && bFar && Sides >= 1 && Sides <= 3)
			{
				Edge.Add(Block);
			}
		}
		if (Edge.IsEmpty())
		{
			return false;
		}
		Kinds[Edge[Draw(0, Edge.Num() - 1)]] = ETownPlace::Gate;

		// EVERY TOWN HAS ITS OWN WEIGHTS, so one is all gardens and another all broken ground.
		constexpr ETownPlace Others[6] = {ETownPlace::Square, ETownPlace::Yard, ETownPlace::Garden,
										  ETownPlace::Row, ETownPlace::Bridge, ETownPlace::Houses};
		constexpr int32 WeightDraws[5] = {1, 1, 2, 3, 6};
		int32 Weights[static_cast<int32>(ETownPlace::Count)] = {};
		for (const ETownPlace Kind : Others)
		{
			Weights[static_cast<int32>(Kind)] = WeightDraws[Draw(0, 4)];
		}

		if (Island != INDEX_NONE)
		{
			Kinds[Island] = ETownPlace::Bridge;
		}
		TArray<int32> Rest;
		for (int32 Block = 0; Block < Count; ++Block)
		{
			if (Kinds[Block] == ETownPlace::Count)
			{
				Rest.Add(Block);
			}
		}
		Rest.Sort([this](int32 One, int32 Other)
		{
			const int32 AreaOne = Leaves[One].Area();
			const int32 AreaOther = Leaves[Other].Area();
			return AreaOne != AreaOther ? AreaOne > AreaOther : One < Other;
		});

		// ITS SQUARE WITH THE FOUNTAIN in the largest block that is not too long for one.
		constexpr int32 MostSquareSide = 13;
		for (const int32 Block : Rest)
		{
			if (FMath::Max(Leaves[Block].Width(), Leaves[Block].Height()) <= MostSquareSide)
			{
				FountainBlock = Block;
				break;
			}
		}
		if (FountainBlock == INDEX_NONE)
		{
			return false;
		}
		Rest.Remove(FountainBlock);
		Kinds[FountainBlock] = ETownPlace::Square;

		for (const int32 Block : Rest)
		{
			const FIntRect& Leaf = Leaves[Block];
			const int32 Least = FMath::Min(Leaf.Width(), Leaf.Height());
			const int32 Most = FMath::Max(Leaf.Width(), Leaf.Height());
			TArray<ETownPlace> Can;
			int32 Total = 0;
			for (const ETownPlace Kind : Others)
			{
				int32 Already = 0;
				for (const ETownPlace Taken : Kinds)
				{
					Already += Taken == Kind ? 1 : 0;
				}
				// NO TWO OF ONE KIND SIDE BY SIDE.
				const bool bBeside = Near[Block].ContainsByPredicate([this, Kind](int32 Other)
				{
					return Kinds[Other] == Kind;
				});
				if (bBeside || Already >= TownMostOf(Kind) || (Kind == ETownPlace::Yard && Least < 8)
					|| (Kind == ETownPlace::Bridge && StreetSides(Leaf).Num() < 2)
					|| (Kind == ETownPlace::Square && Most > MostSquareSide))
				{
					continue;
				}
				Can.Add(Kind);
				Total += Weights[static_cast<int32>(Kind)];
			}
			if (Can.IsEmpty())
			{
				return false;
			}
			int32 Pick = Draw(1, Total);
			for (const ETownPlace Kind : Can)
			{
				Pick -= Weights[static_cast<int32>(Kind)];
				if (Pick <= 0)
				{
					Kinds[Block] = Kind;
					break;
				}
			}
			int32& Weight = Weights[static_cast<int32>(Kinds[Block])];
			Weight = FMath::Max(1, Weight - 1);
		}
		return true;
	}

	// ---------------------------------------------------------------- 3. what stands in each block

	/** A way in from the street on one side, `Deep` cells long. */
	void FTownAttempt::Opening(const FIntRect& Rect, int32 Side, int32 Wide, int32 Deep, int32 Block)
	{
		const bool bAcross = TownSideIsAcross(Side);
		const int32 Low = bAcross ? Rect.Min.X : Rect.Min.Y;
		const int32 High = bAcross ? Rect.Max.X : Rect.Max.Y;
		const int32 Where = Draw(Low + 1, FMath::Max(Low + 1, High - Wide - 1));
		switch (Side)
		{
		case TownTop: Fill(Where, Rect.Min.Y, Where + Wide, Rect.Min.Y + Deep, ETownCell::Ground, Block); break;
		case TownBottom: Fill(Where, Rect.Max.Y - Deep, Where + Wide, Rect.Max.Y, ETownCell::Ground, Block); break;
		case TownLeft: Fill(Rect.Min.X, Where, Rect.Min.X + Deep, Where + Wide, ETownCell::Ground, Block); break;
		default: Fill(Rect.Max.X - Deep, Where, Rect.Max.X, Where + Wide, ETownCell::Ground, Block); break;
		}
	}

	/**
	 * Houses two cells deep along the sides of a block with no street and along one with a street, as long as `Least`
	 * cells stay open. Gives what is left of the block and takes the closed side out of `Sides`.
	 */
	FIntRect FTownAttempt::HouseSides(const FIntRect& Rect, TArray<int32>& Sides, int32 Block, int32 Least)
	{
		FIntRect Left = Rect;
		TArray<int32> Close;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			if (!Sides.Contains(Side))
			{
				Close.Add(Side);
			}
		}
		if (Sides.Num() > 1)
		{
			Close.Add(Sides.Pop());
		}
		for (const int32 Side : Close)
		{
			if ((TownSideIsAcross(Side) ? Left.Height() : Left.Width()) - 2 < Least)
			{
				continue;
			}
			switch (Side)
			{
			case TownTop:
				Fill(Left.Min.X, Left.Min.Y, Left.Max.X, Left.Min.Y + 2, ETownCell::House, Block);
				Left.Min.Y += 2;
				break;
			case TownBottom:
				Fill(Left.Min.X, Left.Max.Y - 2, Left.Max.X, Left.Max.Y, ETownCell::House, Block);
				Left.Max.Y -= 2;
				break;
			case TownLeft:
				Fill(Left.Min.X, Left.Min.Y, Left.Min.X + 2, Left.Max.Y, ETownCell::House, Block);
				Left.Min.X += 2;
				break;
			default:
				Fill(Left.Max.X - 2, Left.Min.Y, Left.Max.X, Left.Max.Y, ETownCell::House, Block);
				Left.Max.X -= 2;
				break;
			}
		}
		return Left;
	}

	bool FTownAttempt::CarvePlaces()
	{
		constexpr ETownCell Ground = ETownCell::Ground;
		for (int32 Block = 0; Block < Leaves.Num(); ++Block)
		{
			const FIntRect Leaf = Leaves[Block];
			const int32 X0 = Leaf.Min.X;
			const int32 Y0 = Leaf.Min.Y;
			const int32 X1 = Leaf.Max.X;
			const int32 Y1 = Leaf.Max.Y;
			if (Block == Island)
			{
				Fill(X0, Y0, X1, Y1, Ground, Block);
				continue;
			}
			TArray<int32> Sides = StreetSides(Leaf);
			Shuffle(Sides);
			if (Sides.IsEmpty())
			{
				return false;
			}

			switch (Kinds[Block])
			{
			case ETownPlace::Houses:
			{
				// ONE LANE INTO THE HOUSES, a small court at its end.
				Fill(X0, Y0, X1, Y1, ETownCell::House, Block);
				const int32 CX = Draw(X0 + 2, X1 - 5);
				const int32 CY = Draw(Y0 + 2, Y1 - 5);
				Fill(CX, CY, CX + 3, CY + 3, Ground, Block);
				switch (Sides[0])
				{
				case TownTop: Fill(CX, Y0, CX + 2, CY, Ground, Block); break;
				case TownBottom: Fill(CX, CY + 3, CX + 2, Y1, Ground, Block); break;
				case TownLeft: Fill(X0, CY, CX, CY + 2, Ground, Block); break;
				default: Fill(CX + 3, CY, X1, CY + 2, Ground, Block); break;
				}
				break;
			}
			case ETownPlace::Square:
			{
				Fill(X0, Y0, X1, Y1, Ground, Block);
				const FIntRect Left = HouseSides(Leaf, Sides, Block, 6);
				const int32 CX = (Left.Min.X + Left.Max.X) / 2 - 1 + Draw(-1, 1);
				const int32 CY = (Left.Min.Y + Left.Max.Y) / 2 - 1 + Draw(-1, 1);
				if (Block == FountainBlock)
				{
					// THE FOUNTAIN IS BUILT AFTER THE GROUND IS BENT, which would pull it apart.
					Basin = FIntPoint(CX, CY);
					break;
				}
				// A MARKET: two short rows of columns.
				for (const int32 U : {-2, 1, 4})
				{
					for (const int32 V : {-1, 3})
					{
						const bool bWide = Left.Width() >= Left.Height();
						const int32 X = CX + (bWide ? U : V);
						const int32 Y = CY + (bWide ? V : U);
						if (X > Left.Min.X && X < Left.Max.X - 1 && Y > Left.Min.Y && Y < Left.Max.Y - 1
							&& At(X, Y) == Ground)
						{
							Cells[IndexOf(X, Y)] = ETownCell::Column;
						}
					}
				}
				break;
			}
			case ETownPlace::Yard:
			{
				const int32 Deep = FMath::Min(Leaf.Width(), Leaf.Height()) < 10 ? 2 : Draw(2, 3);
				Fill(X0, Y0, X1, Y1, ETownCell::House, Block);
				Fill(X0 + Deep, Y0 + Deep, X1 - Deep, Y1 - Deep, Ground, Block);
				for (int32 Way = 0; Way < FMath::Min(2, Sides.Num()); ++Way)
				{
					Opening(TownSideIsAcross(Sides[Way]) ? FIntRect(X0 + Deep, Y0, X1 - Deep, Y1)
														 : FIntRect(X0, Y0 + Deep, X1, Y1 - Deep),
							Sides[Way], 2, Deep, Block);
				}
				break;
			}
			case ETownPlace::Garden:
			{
				const FIntRect Left = HouseSides(Leaf, Sides, Block, 6);
				Fill(Left.Min.X, Left.Min.Y, Left.Max.X, Left.Max.Y, ETownCell::Wall, Block);
				Fill(Left.Min.X + 1, Left.Min.Y + 1, Left.Max.X - 1, Left.Max.Y - 1, Ground, Block);
				for (int32 Way = 0; Way < FMath::Min(3, Sides.Num()); ++Way)
				{
					const int32 Wide = Draw(2, 3);
					Opening(Left, Sides[Way], Wide, 1, Block);
				}
				// THE SMALL GRAVES STOP NOBODY; one or two tombs do.
				for (int32 Tombs = Draw(1, 2); Tombs > 0; --Tombs)
				{
					const int32 X = Draw(Left.Min.X + 3, Left.Max.X - 4);
					const int32 Y = Draw(Left.Min.Y + 3, Left.Max.Y - 4);
					Fill(X, Y, X + 1, Y + 1, ETownCell::Tomb, Block);
				}
				break;
			}
			case ETownPlace::Row:
			{
				Fill(X0, Y0, X1, Y1, ETownCell::House, Block);
				const int32 AcrossSides = (Sides.Contains(TownTop) ? 1 : 0) + (Sides.Contains(TownBottom) ? 1 : 0);
				const int32 AlongSides = Sides.Num() - AcrossSides;
				if (AcrossSides == 2 || (AcrossSides > 0 && AlongSides < 2))
				{
					const int32 X = Draw(X0 + 2, X1 - 5);
					Fill(X, Y0, X + 3, Y1, Ground, Block);
				}
				else
				{
					const int32 Y = Draw(Y0 + 2, Y1 - 5);
					Fill(X0, Y, X1, Y + 3, Ground, Block);
				}
				break;
			}
			case ETownPlace::Bridge:
			{
				// AN ISLAND IN THE MIDDLE AND A BRIDGE OF GROUND TO EACH STREET.
				Fill(X0, Y0, X1, Y1, ETownCell::Depth, Block);
				const int32 CX = Draw(X0 + 2, X1 - 5);
				const int32 CY = Draw(Y0 + 2, Y1 - 5);
				Fill(CX, CY, CX + 3, CY + 3, Ground, Block);
				for (int32 Way = 0; Way < FMath::Min(3, Sides.Num()); ++Way)
				{
					switch (Sides[Way])
					{
					case TownTop: Fill(CX, Y0, CX + 2, CY, Ground, Block); break;
					case TownBottom: Fill(CX + 1, CY + 3, CX + 3, Y1, Ground, Block); break;
					case TownLeft: Fill(X0, CY + 1, CX, CY + 3, Ground, Block); break;
					default: Fill(CX + 3, CY, X1, CY + 2, Ground, Block); break;
					}
				}
				break;
			}
			case ETownPlace::Gate:
				CarveTheGate(Leaf, Sides, Block);
				break;
			default:
				CarveTheChapel(Leaf, Block);
				break;
			}
		}
		return true;
	}

	void FTownAttempt::CarveTheGate(const FIntRect& Rect, const TArray<int32>& Sides, int32 Block)
	{
		const int32 X0 = Rect.Min.X;
		const int32 Y0 = Rect.Min.Y;
		const int32 X1 = Rect.Max.X;
		const int32 Y1 = Rect.Max.Y;
		Fill(X0, Y0, X1, Y1, ETownCell::House, Block);

		// THE GATE IS IN A SIDE WITH NO STREET, and the yard behind it opens to the streets.
		TArray<int32> Out;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			if (!Sides.Contains(Side))
			{
				Out.Add(Side);
			}
		}
		const int32 GateSide = Out[Draw(0, Out.Num() - 1)];
		Fill(X0 + 2, Y0 + 2, X1 - 2, Y1 - 2, ETownCell::Ground, Block);
		for (int32 Way = 0; Way < FMath::Min(2, Sides.Num()); ++Way)
		{
			switch (Sides[Way])
			{
			case TownTop: Fill(X0 + 2, Y0, X1 - 2, Y0 + 2, ETownCell::Ground, Block); break;
			case TownBottom: Fill(X0 + 2, Y1 - 2, X1 - 2, Y1, ETownCell::Ground, Block); break;
			case TownLeft: Fill(X0, Y0 + 2, X0 + 2, Y1 - 2, ETownCell::Ground, Block); break;
			default: Fill(X1 - 2, Y0 + 2, X1, Y1 - 2, ETownCell::Ground, Block); break;
			}
		}
		const int32 MidX = (X0 + X1) / 2;
		const int32 MidY = (Y0 + Y1) / 2;
		switch (GateSide)
		{
		case TownTop:
			Entrance = FIntPoint(MidX, Y0 + 2);
			Fill(X0, Y0, X1, Y0 + 2, ETownCell::Wall, Block);
			break;
		case TownBottom:
			Entrance = FIntPoint(MidX, Y1 - 3);
			Fill(X0, Y1 - 2, X1, Y1, ETownCell::Wall, Block);
			break;
		case TownLeft:
			Entrance = FIntPoint(X0 + 2, MidY);
			Fill(X0, Y0, X0 + 2, Y1, ETownCell::Wall, Block);
			break;
		default:
			Entrance = FIntPoint(X1 - 3, MidY);
			Fill(X1 - 2, Y0, X1, Y1, ETownCell::Wall, Block);
			break;
		}
	}

	void FTownAttempt::CarveTheChapel(const FIntRect& Rect, int32 Block)
	{
		Fill(Rect.Min.X, Rect.Min.Y, Rect.Max.X, Rect.Max.Y, ETownCell::House, Block);
		const bool bAcross = TownSideIsAcross(ChapelSide);
		const int32 RoomW = bAcross ? ChapelAcross : ChapelDeep;
		const int32 RoomH = bAcross ? ChapelDeep : ChapelAcross;
		int32 X = Draw(Rect.Min.X + 1, Rect.Max.X - 1 - RoomW);
		int32 Y = Draw(Rect.Min.Y + 1, Rect.Max.Y - 1 - RoomH);
		switch (ChapelSide)
		{
		case TownTop: Y = Rect.Min.Y + 1; break;
		case TownBottom: Y = Rect.Max.Y - 1 - RoomH; break;
		case TownLeft: X = Rect.Min.X + 1; break;
		default: X = Rect.Max.X - 1 - RoomW; break;
		}
		Room = FIntRect(X, Y, X + RoomW, Y + RoomH);
		Fill(X - 1, Y - 1, X + RoomW + 1, Y + RoomH + 1, ETownCell::Wall, Block);
		Fill(X, Y, X + RoomW, Y + RoomH, ETownCell::Ground, Block);

		const int32 Middle = ChapelAcross / 2 - 1;
		FIntPoint First = FIntPoint(0, 0);
		switch (ChapelSide)
		{
		case TownTop: First = FIntPoint(X + Middle, Y - 1); break;
		case TownBottom: First = FIntPoint(X + Middle, Y + RoomH); break;
		case TownLeft: First = FIntPoint(X - 1, Y + Middle); break;
		default: First = FIntPoint(X + RoomW, Y + Middle); break;
		}
		const FIntPoint Along = bAcross ? FIntPoint(1, 0) : FIntPoint(0, 1);
		Fill(First.X, First.Y, First.X + 1 + 2 * Along.X, First.Y + 1 + 2 * Along.Y, ETownCell::Ground, Block);
		Door = First + Along;

		if (ChapelShape != static_cast<int32>(ECataclysmTownChapel::RoundEnd))
		{
			return;
		}
		// THE END ACROSS FROM THE DOORWAY IS HALF A CIRCLE: what is outside it is wall.
		const int32 Straight = ChapelDeep - ChapelAcross / 2;
		for (int32 V = Straight; V < ChapelDeep; ++V)
		{
			for (int32 U = 0; U < ChapelAcross; ++U)
			{
				const int32 DU = 2 * U + 1 - ChapelAcross;
				const int32 DV = 2 * (V - Straight) + 1;
				if (DU * DU + DV * DV <= ChapelAcross * ChapelAcross)
				{
					continue;
				}
				switch (ChapelSide)
				{
				case TownTop: Cells[IndexOf(X + U, Y + V)] = ETownCell::Wall; break;
				case TownBottom: Cells[IndexOf(X + U, Y + RoomH - 1 - V)] = ETownCell::Wall; break;
				case TownLeft: Cells[IndexOf(X + V, Y + U)] = ETownCell::Wall; break;
				default: Cells[IndexOf(X + RoomW - 1 - V, Y + U)] = ETownCell::Wall; break;
				}
			}
		}
	}

	/**
	 * One bridge of three cells' width. `Rows` go from one side of the gap to the other; the ground on both sides may be
	 * up to `Short` rows apart.
	 */
	bool FTownAttempt::Bridge(const TArray<TArray<FIntPoint>>& Rows, int32 Short)
	{
		int32 First = INDEX_NONE;
		int32 Last = INDEX_NONE;
		for (int32 Row = 0; Row < Rows.Num(); ++Row)
		{
			const bool bWhole = !Rows[Row].ContainsByPredicate([this](const FIntPoint& Cell) { return !IsOpen(Cell); });
			if (!bWhole)
			{
				continue;
			}
			if (Row < Rows.Num() / 2)
			{
				First = Row;
			}
			else if (Last == INDEX_NONE)
			{
				Last = Row;
			}
		}
		if (First == INDEX_NONE || Last == INDEX_NONE || Last - First - 1 > Short)
		{
			return false;
		}
		TArray<FIntPoint> Line;
		for (int32 Row = First + 1; Row < Last; ++Row)
		{
			Line.Append(Rows[Row]);
		}
		for (const FIntPoint& Cell : Line)
		{
			if (At(Cell.X, Cell.Y) == ETownCell::Wall)
			{
				const ETownPlace Kind = Kinds[BlockOf[IndexOf(Cell.X, Cell.Y)]];
				if (Kind == ETownPlace::Chapel || Kind == ETownPlace::Gate)
				{
					return false;
				}
			}
		}
		for (const FIntPoint& Cell : Line)
		{
			Cells[IndexOf(Cell.X, Cell.Y)] = ETownCell::Street;
			BlockOf[IndexOf(Cell.X, Cell.Y)] = INDEX_NONE;
		}
		Held.Append(Line);
		return true;
	}

	bool FTownAttempt::Bridges()
	{
		if (Outline == ETownOutline::Torn)
		{
			const int32 X0 = Gap.Rect.Min.X;
			const int32 Y0 = Gap.Rect.Min.Y;
			const int32 Wide = Gap.bAlongY ? Gap.Rect.Width() : Gap.Rect.Height();
			const int32 Span = Gap.bAlongY ? Gap.Rect.Height() : Gap.Rect.Width();
			const int32 Want = Draw(2, 3);
			TArray<int32> Tries;
			for (int32 Try = 4; Try < Span - 7; ++Try)
			{
				Tries.Add(Try);
			}
			Shuffle(Tries);
			TArray<int32> Built;
			for (const int32 Try : Tries)
			{
				if (Built.Num() == Want)
				{
					break;
				}
				if (Built.ContainsByPredicate([Try](int32 Other) { return FMath::Abs(Try - Other) < 9; }))
				{
					continue;
				}
				TArray<TArray<FIntPoint>> Rows;
				for (int32 Row = 0; Row < Wide + 12; ++Row)
				{
					TArray<FIntPoint>& Here = Rows.AddDefaulted_GetRef();
					for (int32 Beside = 0; Beside < 3; ++Beside)
					{
						Here.Add(Gap.bAlongY ? FIntPoint(X0 - 6 + Row, Try + Beside) : FIntPoint(Try + Beside, Y0 - 6 + Row));
					}
				}
				if (Bridge(Rows, Wide + 8))
				{
					Built.Add(Try);
				}
			}
			return Built.Num() >= 2;
		}
		if (Island != INDEX_NONE)
		{
			const FIntRect Middle = Leaves[Island];
			TArray<int32> Sides = {0, 1, 2, 3};
			Shuffle(Sides);
			Sides.SetNum(Draw(1, 2));
			for (const int32 Side : Sides)
			{
				const int32 Low = (TownSideIsAcross(Side) ? Middle.Min.X : Middle.Min.Y) + Draw(0, 1);
				const int32 From = Side == TownTop ? Hole.Min.Y : Side == TownBottom ? Middle.Max.Y
					: Side == TownLeft ? Hole.Min.X : Middle.Max.X;
				const int32 To = Side == TownTop ? Middle.Min.Y : Side == TownBottom ? Hole.Max.Y
					: Side == TownLeft ? Middle.Min.X : Hole.Max.X;
				for (int32 Beside = 0; Beside < 3; ++Beside)
				{
					for (int32 Row = From; Row < To; ++Row)
					{
						Held.Add(TownSideIsAcross(Side) ? FIntPoint(Low + Beside, Row) : FIntPoint(Row, Low + Beside));
					}
				}
			}
			for (const FIntPoint& Cell : Held)
			{
				Cells[IndexOf(Cell.X, Cell.Y)] = ETownCell::Street;
			}
		}
		return true;
	}

	// ---------------------------------------------------------------- 3b. nothing in the town is quite straight

	/** How far each row is pushed: none from `Low` to `High`, where the chapel is, and one more or less every few rows. */
	TArray<int32> FTownAttempt::Offsets(int32 Length, int32 Low, int32 High)
	{
		TArray<int32> Push;
		Push.Init(0, Length);
		for (const int32 Step : {1, -1})
		{
			int32 Now = 0;
			int32 Left = Draw(2, 5);
			int32 Way = Draw(0, 1) != 0 ? 1 : -1;
			for (int32 Row = Step > 0 ? High : Low - 1; Row >= 0 && Row < Length; Row += Step)
			{
				if (--Left <= 0)
				{
					if (Draw(0, 4) == 0 || FMath::Abs(Now + Way) > 3)
					{
						Way = -Way;
					}
					Now += Way;
					Left = Draw(2, 5);
				}
				Push[Row] = Now;
			}
		}
		return Push;
	}

	FIntPoint FTownAttempt::Bent(FIntPoint Cell) const
	{
		Cell.X += PushX[FMath::Clamp(Cell.Y, 0, Height - 1)];
		Cell.Y += PushY[FMath::Clamp(Cell.X, 0, Width - 1)];
		return Cell;
	}

	void FTownAttempt::Bend()
	{
		PushX = Offsets(Height, FMath::Max(0, Room.Min.Y - 2), FMath::Min(Height, Room.Max.Y + 2));
		PushY = Offsets(Width, FMath::Max(0, Room.Min.X - 2), FMath::Min(Width, Room.Max.X + 2));
		for (const bool bRows : {true, false})
		{
			TArray<ETownCell> NewCells;
			TArray<int32> NewBlocks;
			NewCells.Init(ETownCell::Depth, Width * Height);
			NewBlocks.Init(INDEX_NONE, Width * Height);
			const TArray<int32>& Push = bRows ? PushX : PushY;
			const int32 Along = bRows ? Width : Height;
			for (int32 Line = 0; Line < Push.Num(); ++Line)
			{
				const bool bSteps = Line > 0 && Push[Line - 1] != Push[Line];
				for (int32 Pass = 0; Pass < (bSteps ? 2 : 1); ++Pass)
				{
					const int32 By = Push[Line - Pass];
					for (int32 Spot = 0; Spot < Along; ++Spot)
					{
						const int32 X = bRows ? Spot : Line;
						const int32 Y = bRows ? Line : Spot;
						const int32 ToX = bRows ? Spot + By : Line;
						const int32 ToY = bRows ? Line : Spot + By;
						if (!IsInside(ToX, ToY))
						{
							continue;
						}
						const int32 From = IndexOf(X, Y);
						const int32 To = IndexOf(ToX, ToY);
						// WHERE A ROW STEPS ASIDE its ground is as wide as both rows, so no way becomes narrower.
						if (Pass == 0 || (IsOpenCell(Cells[From]) && !IsOpenCell(NewCells[To])))
						{
							NewCells[To] = Cells[From];
							NewBlocks[To] = BlockOf[From];
						}
					}
				}
			}
			Cells = MoveTemp(NewCells);
			BlockOf = MoveTemp(NewBlocks);
		}
		bBentAlready = true;

		// WHAT THE DEPTH MAY NEVER TAKE: the chapel, the fountain and the ground round it, the bridges and the gate.
		Entrance = Bent(Entrance);
		for (int32 Y = Room.Min.Y - 1; Y < Room.Max.Y + 1; ++Y)
		{
			for (int32 X = Room.Min.X - 1; X < Room.Max.X + 1; ++X)
			{
				Keep[IndexOf(X, Y)] = true;
			}
		}
		Basin = Bent(Basin);
		Fill(Basin.X - 2, Basin.Y - 2, Basin.X + 4, Basin.Y + 4, ETownCell::Ground, FountainBlock);
		Fill(Basin.X, Basin.Y, Basin.X + 2, Basin.Y + 2, ETownCell::Fountain, FountainBlock);
		KeepAround(Basin.X - 2, Basin.Y - 2, Basin.X + 4, Basin.Y + 4);
		for (const FIntPoint& Cell : Held)
		{
			const FIntPoint Now = Bent(Cell);
			KeepAround(Now.X, Now.Y, Now.X + 1, Now.Y + 1);
		}
		for (int32 Y = Entrance.Y - 3; Y < Entrance.Y + 4; ++Y)
		{
			for (int32 X = Entrance.X - 3; X < Entrance.X + 4; ++X)
			{
				if (IsInside(X, Y) && (At(X, Y) == ETownCell::Ground || At(X, Y) == ETownCell::Wall))
				{
					Keep[IndexOf(X, Y)] = true;
				}
			}
		}
	}

	// ---------------------------------------------------------------- 4. the depth takes its share

	/**
	 * The sides are eaten unevenly and a few great bites go deeper. Each bite is taken only when the town stays one town
	 * after it: `TryCut` says what that is.
	 */
	void FTownAttempt::Bite()
	{
		TArray<TArray<FIntPoint>> Bites;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const int32 Length = TownSideIsAcross(Side) ? Width : Height;
			int32 Deep = Draw(0, 4);
			TArray<FIntPoint> Part;
			for (int32 Spot = 0; Spot < Length; ++Spot)
			{
				if (Spot % 2 == 0)
				{
					Deep = FMath::Clamp(Deep + Draw(-2, 2), 0, 5);
				}
				for (int32 In = 0; In <= Deep; ++In)
				{
					Part.Add(Side == TownTop ? FIntPoint(Spot, In) : Side == TownBottom ? FIntPoint(Spot, Height - 1 - In)
						: Side == TownLeft ? FIntPoint(In, Spot) : FIntPoint(Width - 1 - In, Spot));
				}
				if (Spot % 6 == 5 || Spot == Length - 1)
				{
					Bites.Add(MoveTemp(Part));
					Part.Reset();
				}
			}
		}
		for (int32 Great = Draw(3, 6); Great > 0; --Great)
		{
			const int32 Side = Draw(0, 3);
			const int32 Radius = Draw(4, 8);
			const int32 Spot = Draw(0, (TownSideIsAcross(Side) ? Width : Height) - 1);
			const FIntPoint Middle = Side == TownTop ? FIntPoint(Spot, 1) : Side == TownBottom ? FIntPoint(Spot, Height - 2)
				: Side == TownLeft ? FIntPoint(1, Spot) : FIntPoint(Width - 2, Spot);
			TArray<FIntPoint>& Cut = Bites.AddDefaulted_GetRef();
			for (int32 Y = FMath::Max(0, Middle.Y - Radius); Y < FMath::Min(Height, Middle.Y + Radius + 1); ++Y)
			{
				for (int32 X = FMath::Max(0, Middle.X - Radius); X < FMath::Min(Width, Middle.X + Radius + 1); ++X)
				{
					const int32 Reach = Radius * Radius - Draw(0, Radius);
					if (FMath::Square(X - Middle.X) + FMath::Square(Y - Middle.Y) <= Reach)
					{
						Cut.Add(FIntPoint(X, Y));
					}
				}
			}
		}
		if (Outline == ETownOutline::Torn || Outline == ETownOutline::Ring)
		{
			// SMALL BITES OUT OF THE RIM OF THE GAP OR THE HOLE.
			const FIntRect Rim = Outline == ETownOutline::Ring ? Hole : Gap.Rect;
			for (int32 Small = Draw(6, 10); Small > 0; --Small)
			{
				const int32 Radius = Draw(1, 2);
				const bool bAlongY = Outline == ETownOutline::Ring ? Coin() : Gap.bAlongY;
				FIntPoint Middle;
				if (bAlongY)
				{
					Middle.X = Coin() ? Rim.Min.X : Rim.Max.X - 1;
					Middle.Y = Draw(FMath::Max(2, Rim.Min.Y), FMath::Min(Height - 3, Rim.Max.Y - 1));
				}
				else
				{
					Middle.X = Draw(FMath::Max(2, Rim.Min.X), FMath::Min(Width - 3, Rim.Max.X - 1));
					Middle.Y = Coin() ? Rim.Min.Y : Rim.Max.Y - 1;
				}
				Middle = Bent(Middle);
				TArray<FIntPoint>& Cut = Bites.AddDefaulted_GetRef();
				for (int32 Y = FMath::Max(0, Middle.Y - Radius); Y < FMath::Min(Height, Middle.Y + Radius + 1); ++Y)
				{
					for (int32 X = FMath::Max(0, Middle.X - Radius); X < FMath::Min(Width, Middle.X + Radius + 1); ++X)
					{
						Cut.Add(FIntPoint(X, Y));
					}
				}
			}
		}
		TArray<int32> Order;
		for (int32 Index = 0; Index < Bites.Num(); ++Index)
		{
			Order.Add(Index);
		}
		Shuffle(Order);
		for (const int32 Index : Order)
		{
			TryCut(Bites[Index], FTownMaker::LeastLoops, 2, /*bEveryKind=*/true);
		}
	}

	/** One break across the town, two or three cells wide. Two of the ways over it stay. */
	void FTownAttempt::Crack()
	{
		if (Draw(0, 3) == 0)
		{
			return;
		}
		const bool bAlongY = Coin();
		const int32 Long = bAlongY ? Height : Width;
		const int32 Across = bAlongY ? Width : Height;
		int32 Where = Draw(Across / 4, Across - Across / 4);
		const int32 Wide = Draw(2, 3);
		TArray<FIntPoint> Line;
		for (int32 Spot = 0; Spot < Long; ++Spot)
		{
			if (Spot % 2 == 1)
			{
				Where = FMath::Min(Across - 4, FMath::Max(3, Where + Draw(-1, 1)));
			}
			for (int32 Beside = 0; Beside < Wide; ++Beside)
			{
				Line.Add(bAlongY ? FIntPoint(Where + Beside, Spot) : FIntPoint(Spot, Where + Beside));
			}
		}
		TArray<TArray<FIntPoint>> Groups;
		TArray<FIntPoint> Current;
		for (const FIntPoint& Cell : Line)
		{
			if (IsOpen(Cell))
			{
				Current.Add(Cell);
			}
			else if (Current.Num() > 0 && !IsOpen(Cell.X + 1, Cell.Y) && !IsOpen(Cell.X - 1, Cell.Y)
					 && !IsOpen(Cell.X, Cell.Y + 1) && !IsOpen(Cell.X, Cell.Y - 1))
			{
				Groups.Add(MoveTemp(Current));
				Current.Reset();
			}
		}
		if (Current.Num() > 0)
		{
			Groups.Add(MoveTemp(Current));
		}
		for (const FIntPoint& Cell : Line)
		{
			if (!IsOpen(Cell) && IsInside(Cell.X, Cell.Y) && !Keep[IndexOf(Cell.X, Cell.Y)])
			{
				Cells[IndexOf(Cell.X, Cell.Y)] = ETownCell::Depth;
			}
		}
		TArray<int32> Order;
		for (int32 Index = 0; Index < Groups.Num(); ++Index)
		{
			Order.Add(Index);
		}
		Shuffle(Order);
		for (const int32 Index : Order)
		{
			TryCut(Groups[Index], FTownMaker::LeastLoops, 1, /*bEveryKind=*/false);
		}
	}

	/**
	 * Gives these cells to the depth when the town stays whole after it: enough ways round and places, a ring still
	 * closed, and the chapel, the fountain and the gate still reached. Puts everything back otherwise.
	 */
	bool FTownAttempt::TryCut(const TArray<FIntPoint>& Cut, int32 LeastLoops, int32 MayLose, bool bEveryKind)
	{
		TArray<int32> Taken;
		for (const FIntPoint& Cell : Cut)
		{
			const ETownCell Here = At(Cell.X, Cell.Y);
			if ((bEveryKind || IsOpenCell(Here)) && Here != ETownCell::Depth && !Keep[IndexOf(Cell.X, Cell.Y)])
			{
				Taken.Add(IndexOf(Cell.X, Cell.Y));
			}
		}
		if (Taken.IsEmpty())
		{
			return false;
		}
		const TArray<ETownCell> Before = Cells;
		const TArray<int32> Had = Have;
		int32 Reached = 0;
		for (const int32 Cells3By3 : Had)
		{
			Reached += Cells3By3 > 0 ? 1 : 0;
		}
		for (const int32 Index : Taken)
		{
			Cells[Index] = ETownCell::Depth;
		}
		Tidy();
		if (CountLoops() < LeastLoops || bRingOpen)
		{
			Cells = Before;
			return false;
		}
		if (ReachAll() < FMath::Max(FTownMaker::LeastPlaces(Outline), Reached - MayLose)
			|| Have[BlockOfKind(ETownPlace::Chapel)] == 0 || Have[FountainBlock] == 0
			|| Have[BlockOfKind(ETownPlace::Gate)] == 0)
		{
			Cells = Before;
			Have = Had;
			return false;
		}
		return true;
	}

	/** How many places can still be walked to with room for a group in them: a cell with all eight round it reached. */
	int32 FTownAttempt::ReachAll()
	{
		const TArray<int32> Away = Distances({Entrance});
		const int32 Round[8] = {1, -1, Width, -Width, Width + 1, Width - 1, 1 - Width, -1 - Width};
		Have.Init(0, Leaves.Num());
		for (int32 Index = Width + 1; Index < Width * (Height - 1) - 1; ++Index)
		{
			if (Away[Index] < 0 || BlockOf[Index] < 0)
			{
				continue;
			}
			bool bFree = true;
			for (const int32 Step : Round)
			{
				bFree = bFree && Away[Index + Step] >= 0;
			}
			Have[BlockOf[Index]] += bFree ? 1 : 0;
		}
		int32 Reached = 0;
		for (const int32 Here : Have)
		{
			Reached += Here > 0 ? 1 : 0;
		}
		return Reached;
	}

	/**
	 * No passage is under two cells: a cell stays when it is in a square of 2 by 2 that can be walked to by moving such a
	 * square one cell at a time from the entrance.
	 */
	void FTownAttempt::Tidy()
	{
		const int32 Total = Width * Height;
		TArray<bool> Open;
		Open.SetNumUninitialized(Total);
		for (int32 Index = 0; Index < Total; ++Index)
		{
			Open[Index] = IsOpenCell(Cells[Index]);
		}
		TArray<bool> Fits;
		Fits.Init(false, Total);
		for (int32 Index = 0; Index < Width * (Height - 1) - 1; ++Index)
		{
			Fits[Index] = Open[Index] && Open[Index + 1] && Open[Index + Width] && Open[Index + Width + 1];
		}

		// THE ARRIVAL MAY BELONG TO TWO PIECES that touch only in it: the larger is the town.
		const int32 Arrival = IndexOf(Entrance.X, Entrance.Y);
		const int32 Steps[4] = {1, -1, Width, -Width};
		TArray<int32> Best;
		for (const int32 Start : {Arrival, Arrival - 1, Arrival - Width, Arrival - Width - 1})
		{
			if (!Fits[Start])
			{
				continue;
			}
			TArray<int32> Found;
			Found.Reserve(Total);
			Fits[Start] = false;
			Found.Add(Start);
			for (int32 Read = 0; Read < Found.Num(); ++Read)
			{
				for (const int32 Step : Steps)
				{
					const int32 Next = Found[Read] + Step;
					if (Fits[Next])
					{
						Fits[Next] = false;
						Found.Add(Next);
					}
				}
			}
			if (Found.Num() > Best.Num())
			{
				Best = MoveTemp(Found);
			}
		}
		TArray<bool> Stays;
		Stays.Init(false, Total);
		for (const int32 Index : Best)
		{
			Stays[Index] = Stays[Index + 1] = Stays[Index + Width] = Stays[Index + Width + 1] = true;
		}
		for (int32 Index = 0; Index < Total; ++Index)
		{
			if (Open[Index] && !Stays[Index])
			{
				Cells[Index] = Cells[Index] == ETownCell::Street ? ETownCell::Depth : ETownCell::House;
			}
		}
	}

	/**
	 * Ways round: closed pieces of cells one cannot walk on, eight neighbours, of nine cells or more. Says as well whether
	 * the hole of a ring has been opened to the outside (`bRingOpen`).
	 */
	int32 FTownAttempt::CountLoops()
	{
		TArray<bool> Solid;
		Solid.SetNumUninitialized(Width * Height);
		for (int32 Index = 0; Index < Solid.Num(); ++Index)
		{
			const int32 X = Index % Width;
			const int32 Y = Index / Width;
			// THE BORDER IS CLOSED ALL THE WAY ROUND, so what touches it is one piece and no way round.
			Solid[Index] = IsInside(X, Y) && !IsOpenCell(Cells[Index]);
		}
		const int32 Round[8] = {1, -1, Width, -Width, Width + 1, Width - 1, 1 - Width, -1 - Width};
		TArray<int32> Queue;
		Queue.Reserve(Width * Height);
		const auto Flood = [&Solid, &Queue, &Round]()
		{
			int32 Size = 0;
			while (Queue.Num() > 0)
			{
				const int32 Here = Queue.Pop(EAllowShrinking::No);
				++Size;
				for (const int32 Step : Round)
				{
					if (Solid[Here + Step])
					{
						Solid[Here + Step] = false;
						Queue.Add(Here + Step);
					}
				}
			}
			return Size;
		};
		for (int32 Y = 1; Y < Height - 1; ++Y)
		{
			for (int32 X = 1; X < Width - 1; ++X)
			{
				if (Solid[IndexOf(X, Y)] && (X == 1 || Y == 1 || X == Width - 2 || Y == Height - 2))
				{
					Solid[IndexOf(X, Y)] = false;
					Queue.Add(IndexOf(X, Y));
				}
			}
		}
		Flood();
		if (Outline == ETownOutline::Ring && bBentAlready)
		{
			// ASKED IN ALL FOUR CORNERS OF THE HOLE, because the bridges to an island divide it.
			bRingOpen = false;
			for (const FIntPoint& Corner : {FIntPoint(Hole.Min.X + 1, Hole.Min.Y + 1), FIntPoint(Hole.Max.X - 2, Hole.Min.Y + 1),
											FIntPoint(Hole.Min.X + 1, Hole.Max.Y - 2), FIntPoint(Hole.Max.X - 2, Hole.Max.Y - 2)})
			{
				const FIntPoint Now = Bent(Corner);
				bRingOpen = bRingOpen || !Solid[IndexOf(Now.X, Now.Y)];
			}
		}
		constexpr int32 LeastPiece = 9;
		int32 Count = 0;
		for (int32 Index = Width + 1; Index < Width * (Height - 1) - 1; ++Index)
		{
			if (Solid[Index])
			{
				Solid[Index] = false;
				Queue.Add(Index);
				Count += Flood() >= LeastPiece ? 1 : 0;
			}
		}
		return Count;
	}

	void FTownAttempt::CutStreets()
	{
		const int32 Most = Draw(2, 4);
		for (int32 Try = 0; Try < 16; ++Try)
		{
			if (CountLoops() <= Most)
			{
				return;
			}
			const FTownStrip Strip = Strips[Draw(0, Strips.Num() - 1)];
			const int32 Long = Draw(2, 3);
			const int32 From = Strip.bAlongY ? Strip.Rect.Min.Y : Strip.Rect.Min.X;
			const int32 To = Strip.bAlongY ? Strip.Rect.Max.Y : Strip.Rect.Max.X;
			const int32 Where = Draw(From, FMath::Max(From, To - Long));
			FIntRect Piece = Strip.Rect;
			(Strip.bAlongY ? Piece.Min.Y : Piece.Min.X) = Where;
			(Strip.bAlongY ? Piece.Max.Y : Piece.Max.X) = Where + Long;
			TArray<FIntPoint> Cut;
			for (int32 Y = Piece.Min.Y; Y < Piece.Max.Y; ++Y)
			{
				for (int32 X = Piece.Min.X; X < Piece.Max.X; ++X)
				{
					Cut.Add(Bent(FIntPoint(X, Y)));
				}
			}
			TryCut(Cut, FTownMaker::LeastLoops, 0, /*bEveryKind=*/false);
		}
	}

	/** A street that leads to nothing breaks off three cells after its last way on. */
	void FTownAttempt::BreakStubs()
	{
		constexpr int32 Left = 3;
		for (const FTownStrip& Strip : Strips)
		{
			const FIntRect& Rect = Strip.Rect;
			TArray<TArray<FIntPoint>> Lines;
			for (int32 Row = Strip.bAlongY ? Rect.Min.Y : Rect.Min.X; Row < (Strip.bAlongY ? Rect.Max.Y : Rect.Max.X); ++Row)
			{
				TArray<FIntPoint>& Line = Lines.AddDefaulted_GetRef();
				for (int32 Spot = (Strip.bAlongY ? Rect.Min.X : Rect.Min.Y) - 1;
					 Spot < (Strip.bAlongY ? Rect.Max.X : Rect.Max.Y) + 1; ++Spot)
				{
					Line.Add(Bent(Strip.bAlongY ? FIntPoint(Spot, Row) : FIntPoint(Row, Spot)));
				}
			}
			for (const bool bBackwards : {false, true})
			{
				TArray<int32> Run;
				bool bStopped = false;
				for (int32 Step = 0; Step < Lines.Num() && !bStopped; ++Step)
				{
					const int32 Row = bBackwards ? Lines.Num() - 1 - Step : Step;
					const TArray<FIntPoint>& Line = Lines[Row];
					bool bHere = false;
					for (int32 Spot = 1; Spot < Line.Num() - 1; ++Spot)
					{
						bHere = bHere || IsOpen(Line[Spot]);
					}
					if (!bHere)
					{
						bStopped = Run.Num() > 0;
						continue;
					}
					if (IsOpen(Line[0]) || IsOpen(Line.Last()))
					{
						bStopped = true;
						continue;
					}
					Run.Add(Row);
				}
				if (!bStopped)
				{
					continue;
				}
				for (int32 Index = 0; Index < Run.Num() - Left; ++Index)
				{
					const TArray<FIntPoint>& Line = Lines[Run[Index]];
					for (int32 Spot = 1; Spot < Line.Num() - 1; ++Spot)
					{
						if (IsOpen(Line[Spot]) && !Keep[IndexOf(Line[Spot].X, Line[Spot].Y)])
						{
							Cells[IndexOf(Line[Spot].X, Line[Spot].Y)] = ETownCell::Depth;
						}
					}
				}
			}
		}
	}

	/** A hole in the ground of fewer than four cells is filled with rubble: a pit nobody would see coming. */
	void FTownAttempt::FillPits()
	{
		constexpr int32 LeastPit = 4;
		TArray<bool> Seen;
		Seen.Init(false, Width * Height);
		for (int32 Y = 1; Y < Height - 1; ++Y)
		{
			for (int32 X = 1; X < Width - 1; ++X)
			{
				if (At(X, Y) != ETownCell::Depth || Seen[IndexOf(X, Y)])
				{
					continue;
				}
				TArray<FIntPoint> Found = {FIntPoint(X, Y)};
				Seen[IndexOf(X, Y)] = true;
				for (int32 Read = 0; Read < Found.Num(); ++Read)
				{
					const FIntPoint Here = Found[Read];
					for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
					{
						const FIntPoint Next = Here + Step;
						if (Next.X >= 0 && Next.Y >= 0 && Next.X < Width && Next.Y < Height
							&& At(Next.X, Next.Y) == ETownCell::Depth && !Seen[IndexOf(Next.X, Next.Y)])
						{
							Seen[IndexOf(Next.X, Next.Y)] = true;
							Found.Add(Next);
						}
					}
				}
				if (Found.Num() < LeastPit)
				{
					for (const FIntPoint& Cell : Found)
					{
						Cells[IndexOf(Cell.X, Cell.Y)] = ETownCell::Ruin;
					}
				}
			}
		}
	}

	// ---------------------------------------------------------------- 5. houses on the solid ground that is left

	void FTownAttempt::BuildHouses()
	{
		// GROUND FOR HOUSES FARTHER THAN THREE CELLS FROM ANYWHERE ONE CAN WALK is not built.
		TArray<int32> Far;
		for (int32 Y = 0; Y < Height; ++Y)
		{
			for (int32 X = 0; X < Width; ++X)
			{
				if (At(X, Y) != ETownCell::House)
				{
					continue;
				}
				bool bNear = false;
				for (int32 DY = -3; DY <= 3 && !bNear; ++DY)
				{
					for (int32 DX = -3; DX <= 3 && !bNear; ++DX)
					{
						bNear = IsOpen(X + DX, Y + DY);
					}
				}
				if (!bNear)
				{
					Far.Add(IndexOf(X, Y));
				}
			}
		}
		for (const int32 Index : Far)
		{
			Cells[Index] = ETownCell::Depth;
		}

		const FIntPoint Sizes[2][6] = {
			{FIntPoint(3, 4), FIntPoint(4, 3), FIntPoint(3, 3), FIntPoint(2, 3), FIntPoint(3, 2), FIntPoint(2, 2)},
			{FIntPoint(4, 3), FIntPoint(3, 4), FIntPoint(3, 3), FIntPoint(3, 2), FIntPoint(2, 3), FIntPoint(2, 2)}};
		TArray<bool> Used;
		Used.Init(false, Width * Height);
		for (int32 Y = 1; Y < Height - 1; ++Y)
		{
			for (int32 X = 1; X < Width - 1; ++X)
			{
				if (At(X, Y) != ETownCell::House || Used[IndexOf(X, Y)])
				{
					continue;
				}
				FIntPoint Best(0, 0);
				for (const FIntPoint& Size : Sizes[Draw(0, 1)])
				{
					bool bFits = true;
					for (int32 V = 0; V < Size.Y && bFits; ++V)
					{
						for (int32 U = 0; U < Size.X && bFits; ++U)
						{
							bFits = At(X + U, Y + V) == ETownCell::House && !Used[IndexOf(X + U, Y + V)];
						}
					}
					if (bFits)
					{
						Best = Size;
						break;
					}
				}
				if (Best.X == 0)
				{
					Cells[IndexOf(X, Y)] = ETownCell::Ruin;
					continue;
				}
				for (int32 V = 0; V < Best.Y; ++V)
				{
					for (int32 U = 0; U < Best.X; ++U)
					{
						Used[IndexOf(X + U, Y + V)] = true;
					}
				}
				const bool bBroken = Draw(0, 5) == 0;
				Houses.Add(Turned(X, Y, Best.X, Best.Y, bBroken));
			}
		}
	}

	/**
	 * How a house stands on its cells: turned by up to 6 degrees and moved by up to 60 cm, and less where a corner would
	 * stand on ground one can walk on.
	 */
	FCataclysmTownHouse FTownAttempt::Turned(int32 X, int32 Y, int32 Across, int32 Down, bool bBroken)
	{
		// TEN THOUSAND TIMES THE SINE AND THE COSINE of 0 to 6 degrees, so every machine gives the same house.
		constexpr int32 Sines[FTownMaker::MostTurnDegrees + 1] = {0, 175, 349, 523, 698, 872, 1045};
		constexpr int32 Cosines[FTownMaker::MostTurnDegrees + 1] = {10000, 9998, 9994, 9986, 9976, 9962, 9945};
		constexpr int32 CellCm = static_cast<int32>(FCataclysmFloorGenerator::CellSizeCm);
		constexpr int32 InsideCm = 30;

		int32 Turn = Draw(-FTownMaker::MostTurnDegrees, FTownMaker::MostTurnDegrees);
		int32 MoveX = Draw(-FTownMaker::MostShiftCm, FTownMaker::MostShiftCm);
		int32 MoveY = Draw(-FTownMaker::MostShiftCm, FTownMaker::MostShiftCm);
		const int32 HalfX = Across * CellCm / 2 - InsideCm;
		const int32 HalfY = Down * CellCm / 2 - InsideCm;
		while (true)
		{
			const int32 Sine = Turn < 0 ? -Sines[-Turn] : Sines[Turn];
			const int32 Cosine = Cosines[FMath::Abs(Turn)];
			const FIntPoint Middle(X * CellCm + Across * CellCm / 2 + MoveX, Y * CellCm + Down * CellCm / 2 + MoveY);
			bool bFree = true;
			for (const FIntPoint& Corner : {FIntPoint(-HalfX, -HalfY), FIntPoint(HalfX, -HalfY), FIntPoint(HalfX, HalfY),
											FIntPoint(-HalfX, HalfY)})
			{
				const int32 AtX = Middle.X + TownFloorDivide(Corner.X * Cosine - Corner.Y * Sine, 10000);
				const int32 AtY = Middle.Y + TownFloorDivide(Corner.X * Sine + Corner.Y * Cosine, 10000);
				bFree = bFree && !IsOpen(TownFloorDivide(AtX, CellCm), TownFloorDivide(AtY, CellCm));
			}
			if (bFree || (Turn == 0 && MoveX == 0 && MoveY == 0))
			{
				FCataclysmTownHouse House;
				House.Cells = FIntRect(X, Y, X + Across, Y + Down);
				House.bBroken = bBroken;
				House.TurnDegrees = Turn;
				House.MiddleCm = Middle;
				return House;
			}
			// TOWARDS STRAIGHT, A STEP AT A TIME. Division rounds towards nought, so both moves come to nought.
			Turn -= FMath::Sign(Turn);
			MoveX = MoveX * 3 / 4;
			MoveY = MoveY * 3 / 4;
		}
	}

	bool FTownAttempt::Run()
	{
		const int32 LeastPlaces = FTownMaker::LeastPlaces(Outline);
		const int32 ChapelNeeds = bBoss ? 12 : 10;
		bool bLaidOut = false;
		for (int32 Try = 0; Try < 200 && !bLaidOut; ++Try)
		{
			LayOut();
			bLaidOut = Leaves.Num() >= LeastPlaces && Leaves.Num() <= FTownMaker::MostBlocks
				&& Leaves.ContainsByPredicate([ChapelNeeds](const FIntRect& Leaf)
				{
					return FMath::Min(Leaf.Width(), Leaf.Height()) >= ChapelNeeds;
				});
		}
		if (!bLaidOut)
		{
			return false;
		}
		for (const FTownStrip& Strip : Strips)
		{
			Fill(Strip.Rect.Min.X, Strip.Rect.Min.Y, Strip.Rect.Max.X, Strip.Rect.Max.Y, ETownCell::Street);
		}
		if (!ChooseKinds() || !CarvePlaces() || !Bridges())
		{
			return false;
		}
		Bend();
		if (!IsOpen(Entrance) || !IsInside(Entrance.X, Entrance.Y))
		{
			return false;
		}
		Tidy();
		ReachAll();
		Bite();
		int32 Reached = 0;
		for (const int32 Here : Have)
		{
			Reached += Here > 0 ? 1 : 0;
		}
		if (!IsOpen(Entrance) || Have[BlockOfKind(ETownPlace::Chapel)] == 0 || Reached < LeastPlaces
			|| CountLoops() < FTownMaker::LeastLoops || bRingOpen)
		{
			return false;
		}
		if (Outline == ETownOutline::Whole || Outline == ETownOutline::Ridge)
		{
			Crack();
		}
		CutStreets();
		BreakStubs();
		Tidy();
		FillPits();
		BuildHouses();
		return Finish();
	}

	/** Whether what is left keeps every rule, and where the stairs are. */
	bool FTownAttempt::Finish()
	{
		const int32 Reached = ReachAll();
		if (!IsOpen(Entrance))
		{
			return false;
		}
		// THE GATEHOUSE STILL STANDS, and the ring of ground round the fountain is whole.
		const int32 GateBlock = BlockOfKind(ETownPlace::Gate);
		int32 GateWalls = 0;
		for (int32 Y = Entrance.Y - 3; Y < Entrance.Y + 4; ++Y)
		{
			for (int32 X = Entrance.X - 3; X < Entrance.X + 4; ++X)
			{
				GateWalls += At(X, Y) == ETownCell::Wall && BlockOf[IndexOf(X, Y)] == GateBlock ? 1 : 0;
			}
		}
		int32 RoundTheFountain = 0;
		for (int32 Y = Basin.Y - 1; Y < Basin.Y + 3; ++Y)
		{
			for (int32 X = Basin.X - 1; X < Basin.X + 3; ++X)
			{
				RoundTheFountain += IsOpen(X, Y) ? 1 : 0;
			}
		}
		if (GateWalls < 5 || RoundTheFountain < 12 || Have[BlockOfKind(ETownPlace::Chapel)] == 0)
		{
			return false;
		}
		const TArray<int32> Away = Distances({Entrance});
		for (int32 Y = Room.Min.Y; Y < Room.Max.Y; ++Y)
		{
			for (int32 X = Room.Min.X; X < Room.Max.X; ++X)
			{
				if (Away[IndexOf(X, Y)] < 0 && At(X, Y) != ETownCell::Wall)
				{
					return false;
				}
			}
		}

		// THE STAIRS ARE THE HOLE IN THE CHAPEL'S FLOOR, across from the doorway, where the altar was.
		const FIntPoint Middle((Room.Min.X + Room.Max.X) / 2, (Room.Min.Y + Room.Max.Y) / 2);
		Exit = Door.Y < Room.Min.Y ? FIntPoint(Middle.X, Room.Max.Y - 3)
			: Door.Y >= Room.Max.Y ? FIntPoint(Middle.X, Room.Min.Y + 2)
			: Door.X < Room.Min.X ? FIntPoint(Room.Max.X - 3, Middle.Y)
								  : FIntPoint(Room.Min.X + 2, Middle.Y);
		int32 Longest = 0;
		int32 GroundCells = 0;
		for (int32 Index = 0; Index < Cells.Num(); ++Index)
		{
			Longest = FMath::Max(Longest, Away[Index]);
			GroundCells += IsOpenCell(Cells[Index]) ? 1 : 0;
		}
		Loops = CountLoops();
		const int32 ToTheStairs = Away[IndexOf(Exit.X, Exit.Y)];
		return !bRingOpen && ToTheStairs * 10 >= Longest * FTownMaker::LeastTenthsOfLongestWalk
			&& ToTheStairs <= FTownMaker::MostStepsToTheStairs
			&& Reached >= FTownMaker::LeastPlaces(Outline) && GroundCells <= FTownMaker::MostGroundCells
			&& GroundCells >= FTownMaker::LeastGroundCells && Loops >= FTownMaker::LeastLoops
			&& Loops <= FTownMaker::MostLoops;
	}

	void FTownAttempt::Give(FCataclysmFloorPlan& OutPlan, bool bBossRoom) const
	{
		OutPlan.Reset(Width, Height);
		OutPlan.Shape.Width = Width;
		OutPlan.Shape.Height = Height;
		for (int32 Index = 0; Index < Cells.Num(); ++Index)
		{
			OutPlan.Cells[Index] = IsOpenCell(Cells[Index]) ? ECataclysmFloorCell::Floor : ECataclysmFloorCell::Solid;
		}
		OutPlan.Entrance = Entrance;
		OutPlan.Exit = Exit;
		if (bBossRoom)
		{
			// THE CHAPEL IS THE BOSS'S ROOM, and the boss stands on the stairs as it does on every floor.
			OutPlan.BossRoom = Room;
			OutPlan.BossSpot = Exit;
		}

		FCataclysmTownPlan& Town = OutPlan.Town;
		Town = FCataclysmTownPlan();
		Town.Outline = Outline;
		Town.Chapel = static_cast<ECataclysmTownChapel>(ChapelShape);
		Town.Cells = Cells;
		Town.BlockOf = BlockOf;
		for (int32 Block = 0; Block < Leaves.Num(); ++Block)
		{
			Town.Blocks.Add({Leaves[Block], Kinds[Block], Have[Block] > 0});
		}
		Town.Houses = Houses;
		Town.ChapelRoom = Room;
		Town.ChapelDoor = Door;
		Town.Fountain = Basin;
		Town.Loops = Loops;
	}
}

int32 FCataclysmTownPlan::PlacesReached() const
{
	int32 Reached = 0;
	for (const FCataclysmTownBlock& Block : Blocks)
	{
		Reached += Block.bReached ? 1 : 0;
	}
	return Reached;
}

ECataclysmTownOutline FCataclysmTownMaker::OutlineOf(int32 DungeonSeed, int32 FloorNumber)
{
	const int64 Turn = static_cast<int64>(FCataclysmFloorGenerator::SeedForFloor(DungeonSeed, TownOutlineSalt)) + FloorNumber;
	return static_cast<ECataclysmTownOutline>(Turn % static_cast<int32>(ECataclysmTownOutline::Count));
}

ECataclysmTownChapel FCataclysmTownMaker::ChapelOf(int32 DungeonSeed, int32 FloorNumber)
{
	const int64 Turn = static_cast<int64>(FCataclysmFloorGenerator::SeedForFloor(DungeonSeed, TownChapelSalt)) + FloorNumber;
	return static_cast<ECataclysmTownChapel>(Turn % static_cast<int32>(ECataclysmTownChapel::Count));
}

bool FCataclysmTownMaker::Make(FCataclysmFloorPlan& OutPlan, int32 DungeonSeed, int32 FloorNumber, bool bBossRoom)
{
	// THE LARGEST GRID OF EACH OUTLINE STILL LETS A CREATURE SEE ACROSS IT. `MostDiagonalCells` says why.
	static_assert(MostSide * MostSide * 2 <= MostDiagonalCells * MostDiagonalCells
					  && MostRingSide * MostRingSide * 2 <= MostDiagonalCells * MostDiagonalCells
					  && MostRidgeLength * MostRidgeLength + (MostRidgeAcross + RidgeMargin) * (MostRidgeAcross + RidgeMargin)
						  <= MostDiagonalCells * MostDiagonalCells,
				  "A town's grid is too long from corner to corner for the creatures that must notice across a floor.");

	const ECataclysmTownOutline Outline = OutlineOf(DungeonSeed, FloorNumber);
	const int32 Chapel = static_cast<int32>(ChapelOf(DungeonSeed, FloorNumber));
	const int32 Seed = FCataclysmFloorGenerator::SeedForFloor(DungeonSeed, FloorNumber);
	OutPlan = FCataclysmFloorPlan();
	OutPlan.Layout = ECataclysmFloorLayout::VoidTown;
	OutPlan.Seed = Seed;
	for (int32 Attempt = 0; Attempt < MostAttempts; ++Attempt)
	{
		OutPlan.Attempts = Attempt + 1;
		FRandomStream Stream(FCataclysmFloorGenerator::SeedForFloor(Seed, Attempt));
		int32 Width = 0;
		int32 Height = 0;
		if (Outline == ECataclysmTownOutline::Ridge)
		{
			Width = Stream.RandRange(LeastRidgeLength, MostRidgeLength);
			Height = MostRidgeAcross + RidgeMargin;
			if (Stream.RandRange(0, 1) == 0)
			{
				Swap(Width, Height);
			}
		}
		else
		{
			const bool bRing = Outline == ECataclysmTownOutline::Ring;
			Width = bRing ? Stream.RandRange(LeastRingSide, MostRingSide) : Stream.RandRange(LeastSide, MostSide);
			Height = bRing ? Stream.RandRange(LeastRingSide, MostRingSide) : Stream.RandRange(LeastSide, MostSide);
		}
		FTownAttempt Town(Stream, Width, Height, bBossRoom, Outline,
						  Attempt < AttemptsForTheChapel ? Chapel : INDEX_NONE);
		if (Town.Run())
		{
			Town.Give(OutPlan, bBossRoom);
			return true;
		}
	}
	return false;
}

const TCHAR* CataclysmTownOutlineName(ECataclysmTownOutline Outline)
{
	switch (Outline)
	{
	case ECataclysmTownOutline::Whole: return TEXT("whole");
	case ECataclysmTownOutline::Torn: return TEXT("torn in two");
	case ECataclysmTownOutline::Ring: return TEXT("round a hole");
	case ECataclysmTownOutline::Ridge: return TEXT("a ridge");
	default: return TEXT("unknown");
	}
}
