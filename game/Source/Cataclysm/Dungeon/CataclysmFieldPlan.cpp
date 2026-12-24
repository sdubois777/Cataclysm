// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFieldPlan.h"

#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmPlanChecks.h"
#include "Math/RandomStream.h"

namespace
{
	using EFieldCell = ECataclysmFieldCell;
	using FFieldMaker = FCataclysmFieldMaker;

	constexpr int32 FieldGridX = FFieldMaker::Length + 2;
	constexpr int32 FieldGridY = FFieldMaker::Across + 2;

	/**
	 * One attempt at a field, in whole numbers only.
	 *
	 * THE ORDER OF THE DRAWS IS THE FIELD. Every step takes its numbers from one stream, so a draw added, taken away or
	 * moved gives every seed another field. `docs/DECISIONS.md` has the rules each step keeps.
	 */
	class FFieldAttempt
	{
	public:
		explicit FFieldAttempt(FRandomStream& InStream) : Stream(InStream) {}

		bool Run()
		{
			return LayTrenches() && DigPits() && SetTheCamp() && KeepSquadPlaces() && (SetStakes(), Finish());
		}

		void Give(FCataclysmFloorPlan& OutPlan, bool bBossRoom) const;

	private:
		int32 FieldDraw(int32 Least, int32 Most)
		{
			return Stream.RandRange(Least, Most);
		}

		static int32 FieldIndexOf(int32 X, int32 Y)
		{
			return Y * FieldGridX + X;
		}

		void Fill(const FIntRect& Rect, EFieldCell Kind)
		{
			for (int32 Y = Rect.Min.Y; Y < Rect.Max.Y; ++Y)
			{
				for (int32 X = Rect.Min.X; X < Rect.Max.X; ++X)
				{
					Field.Cells[FieldIndexOf(X, Y)] = Kind;
				}
			}
		}

		/** Whether every cell of `Rect`, with `Margin` more on each side, is mud nothing has been kept free on. */
		bool IsFree(const FIntRect& Rect, int32 Margin = 0) const
		{
			for (int32 Y = Rect.Min.Y - Margin; Y < Rect.Max.Y + Margin; ++Y)
			{
				for (int32 X = Rect.Min.X - Margin; X < Rect.Max.X + Margin; ++X)
				{
					if (X < 0 || Y < 0 || X >= FieldGridX || Y >= FieldGridY || Field.Cells[FieldIndexOf(X, Y)] != EFieldCell::Mud
						|| Kept[FieldIndexOf(X, Y)])
					{
						return false;
					}
				}
			}
			return true;
		}

		TArray<bool> OpenCells() const
		{
			TArray<bool> Open;
			Open.SetNumUninitialized(Field.Cells.Num());
			for (int32 Index = 0; Index < Open.Num(); ++Index)
			{
				Open[Index] = FCataclysmFieldPlan::IsOpen(Field.Cells[Index]);
			}
			return Open;
		}

		/** Whether every open cell is in a square of 2 by 2 that can be walked to from the arrival. */
		bool IsAllReached() const
		{
			const TArray<bool> Open = OpenCells();
			return Open == FCataclysmPlanChecks::ReachedTwoWide(Open, FieldGridX, FieldGridY, Entrance);
		}

		bool LayTrenches();
		bool ChooseWays(const FCataclysmFieldTrench* Before, FCataclysmFieldTrench& Trench);
		TArray<FIntRect> PlacesBeforeTheTrench(int32 Strip, int32 Side) const;
		bool DigPits();
		bool SetTheCamp();
		bool KeepSquadPlaces();
		void SetStakes();
		bool Finish();

		FRandomStream& Stream;
		FCataclysmFieldPlan Field;
		TArray<bool> Kept;
		FIntPoint Entrance = FIntPoint(-1, -1);
		FIntPoint Exit = FIntPoint(-1, -1);
	};

	/** The strips of ground, the trenches between them with their ways, what is round the field, and its two ends. */
	bool FFieldAttempt::LayTrenches()
	{
		Field.Cells.Init(EFieldCell::Palisade, FieldGridX * FieldGridY);
		Kept.Init(false, FieldGridX * FieldGridY);
		// THE BROW ABOVE THE PLAIN AT THE FAR END, where the city is seen.
		Fill(FIntRect(FieldGridX - 1, 1, FieldGridX, FieldGridY - 1), EFieldCell::Plain);
		Fill(FIntRect(1, 1, FieldGridX - 1, FieldGridY - 1), EFieldCell::Mud);

		const int32 Trenches = FieldDraw(FFieldMaker::LeastTrenches, FFieldMaker::MostTrenches);
		TArray<int32> Deep;
		Deep.Init(FFieldMaker::LeastStrip, Trenches + 1);
		Deep.Last() = FFieldMaker::LeastLastStrip;
		int32 Left = FFieldMaker::Length - Trenches - Trenches * FFieldMaker::LeastStrip - FFieldMaker::LeastLastStrip;
		while (Left > 0)
		{
			const int32 Strip = FieldDraw(0, Trenches);
			if (Deep[Strip] < FFieldMaker::MostStrip)
			{
				++Deep[Strip];
				--Left;
			}
		}

		int32 X = 1;
		for (int32 Strip = 0; Strip <= Trenches; ++Strip)
		{
			Field.Strips.Add(FIntRect(X, 1, X + Deep[Strip], FieldGridY - 1));
			X += Deep[Strip] + 1;
		}

		// THE PLAYER ARRIVES NEAR ONE SIDE and the stairs are near the other, so the walk leads across the field too.
		const bool bLow = FieldDraw(0, 1) == 0;
		const int32 From = FieldDraw(3, 5);
		const int32 To = FieldDraw(3, 5);
		Entrance = FIntPoint(2, bLow ? From : FieldGridY - 1 - From);
		Exit = FIntPoint(FieldGridX - 4, bLow ? FieldGridY - 1 - To : To);

		for (int32 Strip = 0; Strip < Trenches; ++Strip)
		{
			FCataclysmFieldTrench Trench;
			Trench.X = Field.Strips[Strip].Max.X;
			if (!ChooseWays(Field.Trenches.IsEmpty() ? nullptr : &Field.Trenches.Last(), Trench))
			{
				return false;
			}
			Field.Trenches.Add(Trench);
		}
		for (const FCataclysmFieldTrench& Trench : Field.Trenches)
		{
			Fill(FIntRect(Trench.X, 1, Trench.X + 1, FieldGridY - 1), EFieldCell::Trench);
			for (const int32 Way : Trench.Ways)
			{
				Fill(FIntRect(Trench.X, Way, Trench.X + 1, Way + FFieldMaker::WayWide),
					 FieldDraw(0, 2) == 0 ? EFieldCell::Filled : EFieldCell::Boards);
			}
		}

		// ONE FLOOR IN TWO HAS THE SWORD, over a filled way. NOT THE FIRST TRENCH AND NOT THE LAST: it is met on the way, and
		// the last strip is kept for a boss.
		if (FieldDraw(0, 1) == 0)
		{
			const FCataclysmFieldTrench& Over = Field.Trenches[FieldDraw(1, Trenches - 2)];
			const int32 Way = Over.Ways[FieldDraw(0, FFieldMaker::Ways - 1)];
			Field.Sword = FIntRect(Over.X, Way, Over.X + 1, Way + FFieldMaker::WayWide);
			Fill(Field.Sword, EFieldCell::Filled);
		}

		// KEPT FREE: the cells round both ends, and two cells before and behind every way over a trench.
		const auto Keep = [this](const FIntRect& Rect)
		{
			for (int32 Y = FMath::Max(1, Rect.Min.Y); Y < FMath::Min(FieldGridY - 1, Rect.Max.Y); ++Y)
			{
				for (int32 At = FMath::Max(1, Rect.Min.X); At < FMath::Min(FieldGridX - 1, Rect.Max.X); ++At)
				{
					Kept[FieldIndexOf(At, Y)] = true;
				}
			}
		};
		for (const FIntPoint& End : {Entrance, Exit})
		{
			Keep(FIntRect(End.X - 2, End.Y - 2, End.X + 3, End.Y + 3));
		}
		for (const FCataclysmFieldTrench& Trench : Field.Trenches)
		{
			for (const int32 Way : Trench.Ways)
			{
				Keep(FIntRect(Trench.X - 2, Way, Trench.X + 3, Way + FFieldMaker::WayWide));
			}
		}
		return true;
	}

	/** One of all the triples of ways that leave no cell too far from one and stand to the side of the trench before. */
	bool FFieldAttempt::ChooseWays(const FCataclysmFieldTrench* Before, FCataclysmFieldTrench& Trench)
	{
		// FROM THE PALISADE TO THE NEAREST WAY AT MOST 5 CELLS, which with two steps over the trench is the longest way round.
		constexpr int32 MostToASide = (FFieldMaker::MostStepsRoundATrench - 2) / 2;
		constexpr int32 LastWay = FieldGridY - 1 - FFieldMaker::WayWide;
		const auto IsAside = [Before](int32 Way)
		{
			for (int32 Other = 0; Before && Other < FFieldMaker::Ways; ++Other)
			{
				if (FMath::Abs(Way - Before->Ways[Other]) < FFieldMaker::LeastShift)
				{
					return false;
				}
			}
			return true;
		};
		TArray<FIntPoint> Outer;
		TArray<int32> Middle;
		for (int32 First = 1; First <= 1 + MostToASide; ++First)
		{
			for (int32 Third = LastWay - MostToASide; Third <= LastWay; ++Third)
			{
				for (int32 Second = Third - FFieldMaker::MostBetweenWays; Second <= First + FFieldMaker::MostBetweenWays; ++Second)
				{
					if (IsAside(First) && IsAside(Second) && IsAside(Third))
					{
						Outer.Add(FIntPoint(First, Third));
						Middle.Add(Second);
					}
				}
			}
		}
		if (Outer.IsEmpty())
		{
			return false;
		}
		const int32 Chosen = FieldDraw(0, Outer.Num() - 1);
		Trench.Ways[0] = Outer[Chosen].X;
		Trench.Ways[1] = Middle[Chosen];
		Trench.Ways[2] = Outer[Chosen].Y;
		return true;
	}

	/**
	 * Where a square thing can stand AT THE TRENCH AT THE FAR END OF A STRIP. There a thing may be higher than a step: the
	 * camera looks along +X, so what it hides is the trench and no walked ground.
	 */
	TArray<FIntRect> FFieldAttempt::PlacesBeforeTheTrench(int32 Strip, int32 Side) const
	{
		TArray<FIntRect> Places;
		const int32 Far = Field.Strips[Strip].Max.X;
		for (int32 Y = 1; Y + Side < FieldGridY; ++Y)
		{
			const FIntRect Place(Far - Side, Y, Far, Y + Side);
			if (IsFree(Place))
			{
				Places.Add(Place);
			}
		}
		return Places;
	}

	/** Four gun pits, at most two in a strip, none where the player arrives and none in the last strip. */
	bool FFieldAttempt::DigPits()
	{
		const int32 LastStrip = Field.Strips.Num() - 1;
		TArray<int32> InStrip;
		InStrip.Init(0, Field.Strips.Num());
		for (int32 Try = 0; Try < 60 && Field.Pits.Num() < FFieldMaker::GunPits; ++Try)
		{
			const int32 Strip = FieldDraw(1, LastStrip - 1);
			const TArray<FIntRect> Places = PlacesBeforeTheTrench(Strip, FFieldMaker::PitSide);
			if (InStrip[Strip] >= FFieldMaker::MostPitsInAStrip || Places.IsEmpty())
			{
				continue;
			}
			const FIntRect Pit = Places[FieldDraw(0, Places.Num() - 1)];
			Fill(Pit, EFieldCell::Pit);
			if (!IsAllReached())
			{
				Fill(Pit, EFieldCell::Mud);
				continue;
			}
			++InStrip[Strip];
			Field.Pits.Add(Pit);
		}
		return Field.Pits.Num() == FFieldMaker::GunPits;
	}

	/** Two or three tents and stacks of stores in one strip. */
	bool FFieldAttempt::SetTheCamp()
	{
		const int32 Wanted = FieldDraw(FFieldMaker::LeastTents, FFieldMaker::MostTents);
		for (int32 Try = 0; Try < 12; ++Try)
		{
			const int32 Strip = FieldDraw(0, Field.Strips.Num() - 2);
			while (Field.Tents.Num() < Wanted)
			{
				TArray<FIntRect> Places;
				for (const FIntRect& Place : PlacesBeforeTheTrench(Strip, FFieldMaker::TentSide))
				{
					// ONE CAMP: every tent near the first.
					if (Field.Tents.IsEmpty() || FMath::Abs(Place.Min.Y - Field.Tents[0].Min.Y) <= FFieldMaker::CampReach)
					{
						Places.Add(Place);
					}
				}
				if (Places.IsEmpty())
				{
					break;
				}
				const FIntRect Tent = Places[FieldDraw(0, Places.Num() - 1)];
				Fill(Tent, EFieldCell::Tent);
				if (!IsAllReached())
				{
					Fill(Tent, EFieldCell::Mud);
					break;
				}
				Field.Tents.Add(Tent);
			}
			if (Field.Tents.Num() == Wanted)
			{
				return true;
			}
			for (const FIntRect& Tent : Field.Tents)
			{
				Fill(Tent, EFieldCell::Mud);
			}
			Field.Tents.Reset();
		}
		return false;
	}

	/** In every strip but the arrival's, open ground of 5 by 5 cells that no stakes are put on. */
	bool FFieldAttempt::KeepSquadPlaces()
	{
		for (int32 Strip = 1; Strip < Field.Strips.Num(); ++Strip)
		{
			const FIntRect& Ground = Field.Strips[Strip];
			TArray<FIntRect> Places;
			for (int32 Y = Ground.Min.Y; Y + FFieldMaker::SquadSide <= Ground.Max.Y; ++Y)
			{
				for (int32 X = Ground.Min.X; X + FFieldMaker::SquadSide <= Ground.Max.X; ++X)
				{
					bool bMud = true;
					for (int32 Off = 0; bMud && Off < FFieldMaker::SquadSide * FFieldMaker::SquadSide; ++Off)
					{
						bMud = Field.Cells[FieldIndexOf(X + Off % FFieldMaker::SquadSide, Y + Off / FFieldMaker::SquadSide)]
							== EFieldCell::Mud;
					}
					if (bMud)
					{
						Places.Add(FIntRect(X, Y, X + FFieldMaker::SquadSide, Y + FFieldMaker::SquadSide));
					}
				}
			}
			if (Places.IsEmpty())
			{
				return false;
			}
			const FIntRect Place = Places[FieldDraw(0, Places.Num() - 1)];
			Field.Squads.Add(Place);
			for (int32 Y = Place.Min.Y; Y < Place.Max.Y; ++Y)
			{
				for (int32 X = Place.Min.X; X < Place.Max.X; ++X)
				{
					Kept[FieldIndexOf(X, Y)] = true;
				}
			}
		}
		return true;
	}

	/** At most two rows of stakes in a strip, 3 to 5 cells long, with a gap of two cells or more between them. */
	void FFieldAttempt::SetStakes()
	{
		for (int32 Strip = 0; Strip < Field.Strips.Num() - 1; ++Strip)
		{
			const FIntRect& Ground = Field.Strips[Strip];
			const int32 X = FieldDraw(Ground.Min.X + 2, Ground.Max.X - 3);
			int32 Y = FieldDraw(1, 9);
			int32 Rows = 0;
			while (Y < FieldGridY - 1 && Rows < FFieldMaker::MostRowsOfStakes)
			{
				const int32 Long = FieldDraw(3, 5);
				const FIntRect Row(X, Y, X + 1, FMath::Min(Y + Long, FieldGridY - 1));
				if (IsFree(Row))
				{
					Fill(Row, EFieldCell::Stakes);
					if (IsAllReached())
					{
						++Rows;
					}
					else
					{
						Fill(Row, EFieldCell::Mud);
					}
				}
				Y += Long + FieldDraw(FFieldMaker::StakesGap, FFieldMaker::StakesGap + 3);
			}
		}
	}

	/** Whether the field keeps every rule. */
	bool FFieldAttempt::Finish()
	{
		int32 GroundCells = 0;
		for (const EFieldCell Cell : Field.Cells)
		{
			GroundCells += FCataclysmFieldPlan::IsOpen(Cell) ? 1 : 0;
		}
		if (GroundCells < FFieldMaker::LeastGroundCells || GroundCells > FFieldMaker::MostGroundCells || !IsAllReached())
		{
			return false;
		}

		FCataclysmFloorPlan Plan;
		Give(Plan, /*bBossRoom=*/false);
		const TArray<int32> Away = CataclysmFloorDistancesFrom(Plan, Entrance);
		int32 Longest = 0;
		for (const int32 Steps : Away)
		{
			Longest = FMath::Max(Longest, Steps);
		}
		const int32 ToTheStairs = Away[FieldIndexOf(Exit.X, Exit.Y)];
		if (ToTheStairs < FFieldMaker::LeastStepsToTheStairs || ToTheStairs > FFieldMaker::MostStepsToTheStairs
			|| ToTheStairs * 10 < Longest * FFieldMaker::LeastTenthsOfLongestWalk)
		{
			return false;
		}

		// THE WAY ROUND A TRENCH, from every cell before it to the cell straight behind.
		for (const FCataclysmFieldTrench& Trench : Field.Trenches)
		{
			for (int32 Y = 1; Y < FieldGridY - 1; ++Y)
			{
				const FIntPoint Before(Trench.X - 1, Y);
				const FIntPoint Behind(Trench.X + 1, Y);
				if (!Plan.IsFloor(Before) || !Plan.IsFloor(Behind) || Plan.IsFloor(FIntPoint(Trench.X, Y)))
				{
					continue;
				}
				const int32 Round = CataclysmFloorDistancesFrom(Plan, Before)[FieldIndexOf(Behind.X, Behind.Y)];
				if (Round > FFieldMaker::MostStepsRoundATrench)
				{
					return false;
				}
				Field.LongestWayRound = FMath::Max(Field.LongestWayRound, Round);
			}
		}
		return true;
	}

	void FFieldAttempt::Give(FCataclysmFloorPlan& OutPlan, bool bBossRoom) const
	{
		OutPlan.Reset(FieldGridX, FieldGridY);
		OutPlan.Shape.Width = FieldGridX;
		OutPlan.Shape.Height = FieldGridY;
		for (int32 Index = 0; Index < Field.Cells.Num(); ++Index)
		{
			OutPlan.Cells[Index] =
				FCataclysmFieldPlan::IsOpen(Field.Cells[Index]) ? ECataclysmFloorCell::Floor : ECataclysmFloorCell::Solid;
		}
		OutPlan.Entrance = Entrance;
		OutPlan.Exit = Exit;
		if (bBossRoom)
		{
			// THE LAST STRIP IS THE BOSS'S ROOM, with the city behind it and the last trench's ways as its doorways.
			OutPlan.BossRoom = Field.Strips.Last();
			OutPlan.BossSpot = Exit;
		}
		OutPlan.Field = Field;
	}
}

bool FCataclysmFieldMaker::Make(FCataclysmFloorPlan& OutPlan, int32 DungeonSeed, int32 FloorNumber, bool bBossRoom)
{
	const int32 Seed = FCataclysmFloorGenerator::SeedForFloor(DungeonSeed, FloorNumber);
	OutPlan = FCataclysmFloorPlan();
	OutPlan.Layout = ECataclysmFloorLayout::WarField;
	OutPlan.Seed = Seed;
	for (int32 Attempt = 0; Attempt < MostAttempts; ++Attempt)
	{
		OutPlan.Attempts = Attempt + 1;
		FRandomStream Stream(FCataclysmFloorGenerator::SeedForFloor(Seed, Attempt));
		FFieldAttempt Field(Stream);
		if (Field.Run())
		{
			Field.Give(OutPlan, bBossRoom);
			return true;
		}
	}
	return false;
}
