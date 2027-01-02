// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFloorGenerator.h"

#include "Dungeon/CataclysmCommandersField.h"
#include "Dungeon/CataclysmFieldStanding.h"
#include "Dungeon/CataclysmPlacedThingRoom.h"
#include "Dungeon/CataclysmTownStanding.h"
#include "Math/RandomStream.h"
#include "Misc/Optional.h"

namespace
{
	using FGen = FCataclysmFloorGenerator;

	/**
	 * The four orthogonal steps.
	 *
	 * SEPARATELY NAMED FROM THE ONE IN `CataclysmFloorPlan.cpp` on purpose.
	 * Unreal merges a module's `.cpp` files into one translation unit, so two
	 * files defining the same name in an anonymous namespace collide -- and only
	 * once both are committed, because UnrealBuildTool keeps modified files out
	 * of the merged unit. `tools/tests/test_no_two_files_share_an_anonymous_helper.py`
	 * guards it, and this is what complying with it looks like.
	 */
	const FIntPoint GenSteps[4] = {
		FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)
	};

	/** Whether a cell is inside the grid's solid outer wall. */
	bool GenIsInsideBorder(const FCataclysmFloorPlan& Plan, FIntPoint Cell)
	{
		return Cell.X > 0 && Cell.Y > 0
			&& Cell.X < Plan.Width - 1 && Cell.Y < Plan.Height - 1;
	}

	/**
	 * Fills every walkable cell that is not part of the largest connected group.
	 *
	 * WHAT IT IS FOR. A cavern falls out of a random fill in several pieces, and
	 * a piece the player can never reach is floor they can see across a wall and
	 * never stand on. Discarding all but the biggest is what makes
	 * `FCataclysmFloorQuality::UnreachableCells` zero.
	 */
	void GenKeepLargestRegion(FCataclysmFloorPlan& Plan)
	{
		const int32 Total = Plan.Cells.Num();
		TArray<int32> Region;
		Region.Init(INDEX_NONE, Total);

		int32 BestRegion = INDEX_NONE;
		int32 BestSize = 0;
		int32 NextRegion = 0;

		TArray<int32> Frontier;
		Frontier.Reserve(Total);

		for (int32 Start = 0; Start < Total; ++Start)
		{
			if (Plan.Cells[Start] != ECataclysmFloorCell::Floor
				|| Region[Start] != INDEX_NONE)
			{
				continue;
			}

			const int32 Id = NextRegion++;
			int32 Size = 0;
			Frontier.Reset();
			Frontier.Add(Start);
			Region[Start] = Id;

			for (int32 Read = 0; Read < Frontier.Num(); ++Read)
			{
				++Size;
				const FIntPoint Here = Plan.CellAt(Frontier[Read]);
				for (const FIntPoint& Step : GenSteps)
				{
					const int32 ThereIndex = Plan.IndexOf(Here + Step);
					if (ThereIndex == INDEX_NONE
						|| Region[ThereIndex] != INDEX_NONE
						|| Plan.Cells[ThereIndex] != ECataclysmFloorCell::Floor)
					{
						continue;
					}
					Region[ThereIndex] = Id;
					Frontier.Add(ThereIndex);
				}
			}

			if (Size > BestSize)
			{
				BestSize = Size;
				BestRegion = Id;
			}
		}

		if (BestRegion == INDEX_NONE)
		{
			return;
		}

		for (int32 Index = 0; Index < Total; ++Index)
		{
			if (Plan.Cells[Index] == ECataclysmFloorCell::Floor
				&& Region[Index] != BestRegion)
			{
				Plan.Cells[Index] = ECataclysmFloorCell::Solid;
			}
		}
	}

	/**
	 * Fills walkable cells that have only one walkable neighbour, repeatedly.
	 *
	 * A cell with one neighbour is the tip of a tendril: somewhere the player can
	 * walk to and can only walk back out of. Removing one cannot break the floor
	 * apart, because nothing reaches the rest of the floor through it.
	 */
	void GenPruneDeadEnds(FCataclysmFloorPlan& Plan)
	{
		TArray<FIntPoint> Doomed;
		for (int32 Pass = 0; Pass < Plan.Width + Plan.Height; ++Pass)
		{
			Doomed.Reset();
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				if (Plan.Cells[Index] != ECataclysmFloorCell::Floor)
				{
					continue;
				}
				const FIntPoint Cell = Plan.CellAt(Index);
				if (Plan.OrthogonalNeighbours(Cell) <= 1)
				{
					Doomed.Add(Cell);
				}
			}

			if (Doomed.Num() == 0)
			{
				return;
			}
			for (const FIntPoint& Cell : Doomed)
			{
				Plan.Fill(Cell);
			}
		}
	}

	/**
	 * Widens every passage that is one cell across.
	 *
	 * HOW IT AVOIDS MAKING THINGS WORSE. Widening a single cell would leave the
	 * cell it carved as a new dead end. So the whole run is decided first and
	 * carved together: a passage running east to west has the cell below each of
	 * its cells carved, which produces a second run alongside the first rather
	 * than a row of stubs. A corner has the cell diagonally outside it carved,
	 * which squares the corner off.
	 */
	void GenWidenNarrowPassages(FCataclysmFloorPlan& Plan)
	{
		TArray<FIntPoint> ToCarve;

		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			if (Plan.Cells[Index] != ECataclysmFloorCell::Floor)
			{
				continue;
			}

			const FIntPoint Cell = Plan.CellAt(Index);
			if (Plan.OrthogonalNeighbours(Cell) != 2)
			{
				continue;
			}

			const bool bEast = Plan.IsFloor(Cell + FIntPoint(1, 0));
			const bool bWest = Plan.IsFloor(Cell + FIntPoint(-1, 0));
			const bool bSouth = Plan.IsFloor(Cell + FIntPoint(0, 1));
			const bool bNorth = Plan.IsFloor(Cell + FIntPoint(0, -1));

			FIntPoint Widen;
			if (bEast && bWest)
			{
				Widen = Cell + FIntPoint(0, 1);
			}
			else if (bNorth && bSouth)
			{
				Widen = Cell + FIntPoint(1, 0);
			}
			else
			{
				// A corner. Carve the cell diagonally away from both openings.
				Widen = Cell + FIntPoint(bEast ? 1 : -1, bSouth ? 1 : -1);
			}

			if (GenIsInsideBorder(Plan, Widen) && !Plan.IsFloor(Widen))
			{
				ToCarve.Add(Widen);
			}
		}

		for (const FIntPoint& Cell : ToCarve)
		{
			Plan.Carve(Cell);
		}
	}

	/**
	 * Puts the entrance and the exit as far apart as the floor allows.
	 *
	 * THE TWO-SWEEP TRICK. Walk from any cell to the one furthest from it, then
	 * walk from there to the one furthest from THAT. On a floor that is one
	 * connected piece the second pair is the longest walk on the floor, or close
	 * to it. Two things fall out of it for free: the exit is reachable from the
	 * entrance by construction, and the walk between them is as long as the floor
	 * has to offer, which is what makes searching for the stairs take time.
	 *
	 * IT ASSUMES THE FLOOR IS ONE PIECE, so `GenKeepLargestRegion` must have run.
	 *
	 * @return false when there is no floor to stand on at all
	 */
	bool GenPlaceEndsFarApart(FCataclysmFloorPlan& Plan)
	{
		int32 AnyFloor = INDEX_NONE;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			if (Plan.Cells[Index] == ECataclysmFloorCell::Floor)
			{
				AnyFloor = Index;
				break;
			}
		}
		if (AnyFloor == INDEX_NONE)
		{
			return false;
		}

		auto FurthestFrom = [&Plan](FIntPoint From) -> int32
		{
			const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, From);
			int32 Best = INDEX_NONE;
			int32 BestDistance = INDEX_NONE;
			for (int32 Index = 0; Index < Distance.Num(); ++Index)
			{
				if (Distance[Index] > BestDistance)
				{
					BestDistance = Distance[Index];
					Best = Index;
				}
			}
			return Best;
		};

		const int32 First = FurthestFrom(Plan.CellAt(AnyFloor));
		if (First == INDEX_NONE)
		{
			return false;
		}
		const int32 Second = FurthestFrom(Plan.CellAt(First));
		if (Second == INDEX_NONE)
		{
			return false;
		}

		Plan.Entrance = Plan.CellAt(First);
		Plan.Exit = Plan.CellAt(Second);
		return true;
	}

	/** Carves a rectangle. `Max` is one past the last cell, as `FIntRect` reads. */
	void GenCarveRect(FCataclysmFloorPlan& Plan, const FIntRect& Rect)
	{
		for (int32 Y = Rect.Min.Y; Y < Rect.Max.Y; ++Y)
		{
			for (int32 X = Rect.Min.X; X < Rect.Max.X; ++X)
			{
				Plan.Carve(FIntPoint(X, Y));
			}
		}
	}

	/** The middle cell of a rectangle whose `Max` is one past the last cell. */
	FIntPoint GenCentreOf(const FIntRect& Rect)
	{
		return FIntPoint((Rect.Min.X + Rect.Max.X) / 2, (Rect.Min.Y + Rect.Max.Y) / 2);
	}

	/**
	 * Carves an L-shaped connection `Wide` cells across, from A to B.
	 *
	 * The horizontal leg runs at A's row and the vertical leg at B's column, so
	 * the two always cross and the connection is never in two pieces.
	 */
	TArray<FIntPoint> GenConnectionCells(FIntPoint A, FIntPoint B, int32 Wide)
	{
		// THE ONE LIST OF A CONNECTION'S CELLS. `GenCarveConnection` carves it and the gated shortcuts ask it which
		// cells a corridor would open, so the two cannot disagree about a connection's shape.
		TArray<FIntPoint> Cells;
		const int32 FirstX = FMath::Min(A.X, B.X);
		const int32 LastX = FMath::Max(A.X, B.X);
		for (int32 X = FirstX; X <= LastX; ++X)
		{
			for (int32 Offset = 0; Offset < Wide; ++Offset)
			{
				Cells.AddUnique(FIntPoint(X, A.Y + Offset));
			}
		}

		const int32 FirstY = FMath::Min(A.Y, B.Y);
		const int32 LastY = FMath::Max(A.Y, B.Y);
		for (int32 Y = FirstY; Y <= LastY; ++Y)
		{
			for (int32 Offset = 0; Offset < Wide; ++Offset)
			{
				Cells.AddUnique(FIntPoint(B.X + Offset, Y));
			}
		}
		return Cells;
	}

	void GenCarveConnection(FCataclysmFloorPlan& Plan, FIntPoint A, FIntPoint B, int32 Wide)
	{
		for (const FIntPoint& Cell : GenConnectionCells(A, B, Wide))
		{
			Plan.Carve(Cell);
		}
	}

	/** Whether every walkable cell can be walked to from the entrance. */
	bool GenEveryCellIsReachable(const FCataclysmFloorPlan& Plan)
	{
		const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			if (Plan.Cells[Index] == ECataclysmFloorCell::Floor && Distance[Index] == INDEX_NONE)
			{
				return false;
			}
		}
		return true;
	}

	/**
	 * Whether a corridor from A to B is a gated shortcut for the walk From -> To, which is `Base` cells today. Fills
	 * `Out` when it is. See `FCataclysmFloorGenerator::FindShortcutBetween`.
	 */
	bool GenCheckShortcut(const FCataclysmFloorPlan& Plan, FIntPoint A, FIntPoint B, FIntPoint From, FIntPoint To,
						  int32 Base, const TSet<FIntPoint>& Avoid, FCataclysmFloorShortcut& Out)
	{
		TArray<FIntPoint> NewCells;
		for (const FIntPoint& Cell : GenConnectionCells(A, B, FCataclysmFloorGenerator::ShortcutWidth))
		{
			if (Plan.IndexOf(Cell) == INDEX_NONE)
			{
				// OFF THE GRID: a corridor that would run off the plan is not carved at all.
				return false;
			}
			if (!Plan.IsFloor(Cell))
			{
				// NOR THE BOSS ROOM'S WALL: a corridor through it would be a second way in. Issue #3047.
				if (Avoid.Contains(Cell) || Plan.IsInBossRoomOrItsWall(Cell))
				{
					return false;
				}
				NewCells.Add(Cell);
			}
		}
		if (NewCells.Num() < 2)
		{
			return false;
		}

		FCataclysmFloorPlan Carved = Plan;
		for (const FIntPoint& Cell : NewCells)
		{
			Carved.Carve(Cell);
		}
		const int32 Saving = Base - CataclysmFloorDistancesFrom(Carved, From)[Carved.IndexOf(To)];
		if (Saving < FCataclysmFloorGenerator::ShortcutLeastSaving)
		{
			return false;
		}

		// A GATE OF TWO NEW CELLS, SIDE BY SIDE, whose closing gives the first walk back and strands nothing.
		for (const FIntPoint& Cell : NewCells)
		{
			for (const FIntPoint& Across : {FIntPoint(1, 0), FIntPoint(0, 1)})
			{
				const FIntPoint Other = Cell + Across;
				if (!NewCells.Contains(Other))
				{
					continue;
				}
				FCataclysmFloorPlan Closed = Carved;
				Closed.Cells[Closed.IndexOf(Cell)] = ECataclysmFloorCell::Solid;
				Closed.Cells[Closed.IndexOf(Other)] = ECataclysmFloorCell::Solid;
				if (CataclysmFloorDistancesFrom(Closed, From)[Closed.IndexOf(To)] == Base
					&& GenEveryCellIsReachable(Closed))
				{
					Out.A = A;
					Out.B = B;
					Out.NewCells = NewCells;
					Out.Gate = {Cell, Other};
					Out.Saving = Saving;
					return true;
				}
			}
		}
		return false;
	}

	/** One end, the other, and what the two searches say the corridor would save. */
	struct FGenShortcutCandidate
	{
		FIntPoint A;
		FIntPoint B;
		int32 Walk = 0;
		int32 Estimate = 0;
	};

	/** Best estimate first; ties by the cells themselves, so the same plan always gives the same order. */
	void GenSortShortcutCandidates(TArray<FGenShortcutCandidate>& Candidates)
	{
		Candidates.Sort([](const FGenShortcutCandidate& One, const FGenShortcutCandidate& Two)
		{
			if (One.Estimate != Two.Estimate)
			{
				return One.Estimate > Two.Estimate;
			}
			if (One.A != Two.A)
			{
				return One.A.Y != Two.A.Y ? One.A.Y < Two.A.Y : One.A.X < Two.A.X;
			}
			return One.B.Y != Two.B.Y ? One.B.Y < Two.B.Y : One.B.X < Two.B.X;
		});
	}

	// ------------------------------------------------------------------------------------------------------------
	// Where the entrance and the stairs go, and the boss room. Issues #3036 and #3047.
	// ------------------------------------------------------------------------------------------------------------

	/**
	 * Fills every walkable cell that cannot be walked to from `Keep`.
	 *
	 * NOT `GenKeepLargestRegion`. A boss room's wall can cut a floor in two, and the part the player arrives in is the
	 * part that stays, whatever its size.
	 */
	void GenKeepRegionOf(FCataclysmFloorPlan& Plan, FIntPoint Keep)
	{
		const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, Keep);
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			if (Plan.Cells[Index] == ECataclysmFloorCell::Floor && Distance[Index] == INDEX_NONE)
			{
				Plan.Cells[Index] = ECataclysmFloorCell::Solid;
			}
		}
	}

	/**
	 * Where the player arrives: the middle of a random room, issue #3036. A floor with no rooms, a cavern, takes a
	 * random walkable cell with walkable ground on all eight sides, so the player arrives in the open; failing that,
	 * any walkable cell. `(-1, -1)` on a floor with none.
	 */
	FIntPoint GenChooseEntrance(const FCataclysmFloorPlan& Plan, FRandomStream& Stream, const TArray<FIntRect>& Rooms)
	{
		TArray<FIntPoint> Candidates;
		for (const FIntRect& Room : Rooms)
		{
			const FIntPoint Middle = GenCentreOf(Room);
			if (Plan.IsFloor(Middle))
			{
				Candidates.Add(Middle);
			}
		}
		if (Candidates.IsEmpty())
		{
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				const FIntPoint Cell = Plan.CellAt(Index);
				bool bOpenAllRound = Plan.IsFloor(Cell);
				for (int32 Y = -1; Y <= 1 && bOpenAllRound; ++Y)
				{
					for (int32 X = -1; X <= 1 && bOpenAllRound; ++X)
					{
						bOpenAllRound = Plan.IsFloor(Cell + FIntPoint(X, Y));
					}
				}
				if (bOpenAllRound)
				{
					Candidates.Add(Cell);
				}
			}
		}
		if (Candidates.IsEmpty())
		{
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				if (Plan.Cells[Index] == ECataclysmFloorCell::Floor)
				{
					Candidates.Add(Plan.CellAt(Index));
				}
			}
		}
		return Candidates.IsEmpty() ? FIntPoint(-1, -1) : Candidates[Stream.RandRange(0, Candidates.Num() - 1)];
	}

	/**
	 * Every walkable cell between `ExitLeastShareOfLongestWalk` and `ExitMostShareOfLongestWalk` of the longest walk
	 * from the entrance, in row order. Issue #3036.
	 */
	TArray<FIntPoint> GenCellsAlongTheWalk(const FCataclysmFloorPlan& Plan, const TArray<int32>& FromEntrance)
	{
		int32 Longest = 0;
		for (const int32 Away : FromEntrance)
		{
			Longest = FMath::Max(Longest, Away);
		}
		const int32 Least = FMath::CeilToInt(Longest * FGen::ExitLeastShareOfLongestWalk);
		const int32 Most = FMath::FloorToInt(Longest * FGen::ExitMostShareOfLongestWalk);

		TArray<FIntPoint> Along;
		for (int32 Index = 0; Index < FromEntrance.Num(); ++Index)
		{
			if (Plan.Cells[Index] == ECataclysmFloorCell::Floor && FromEntrance[Index] >= Least
				&& FromEntrance[Index] <= Most)
			{
				Along.Add(Plan.CellAt(Index));
			}
		}
		return Along;
	}

	/**
	 * Builds the floor's boss room around one of `Sites`, and puts the stairs, with the boss's spot on them, in it. Issue #3047.
	 *
	 * THE ROOM, ITS WALL, ITS ONE DOORWAY. A square `BossRoomLeastSide` to `BossRoomMostSide` cells, rolled, is carved
	 * around the site, and the ring of cells just outside it is filled, so the room is cut off. Then
	 * `BossRoomDoorwayCells` cells of the ring are opened on the side the player comes from: of the ring's side cells
	 * whose outside neighbour can still be walked to from the entrance, the one with that neighbour nearest the
	 * entrance, walked. Whatever the wall cut off from the entrance is filled. The stairs go on the room cell
	 * furthest from the doorway's middle, walked, and the boss stands on them.
	 *
	 * A SITE IS REFUSED, and the next tried, when the room and its wall would hold the entrance, or the wall would
	 * leave the room unreachable. After `BossRoomTries` refusals the floor's attempt fails and the generator
	 * re-rolls, as it does for a floor too small.
	 *
	 * A SITE WHOSE WALL CUTS OFF MORE THAN A TENTH OF THE FLOOR IS KEPT ONLY AS A FALLBACK: the next is tried, and if
	 * none cuts off a tenth or less the one that cut off least is taken. A Python copy of this generator measured on
	 * 120 Halls floors, stairs 70% to 100% along: a median of 7 cells cut off and at most 103, against 7.5 and 152
	 * when the first site was taken. With the stairs 50% to 80% along, as they were until 2026-12-03, the same copy
	 * gave 9.5 and 203, against 13 and 433.
	 *
	 * @return whether a room was built; `Plan` is untouched when it was not
	 */
	bool GenBuildBossRoom(FCataclysmFloorPlan& Plan, FRandomStream& Stream, const TArray<FIntPoint>& Sites)
	{
		const int32 Side = Stream.RandRange(FGen::BossRoomLeastSide, FGen::BossRoomMostSide);

		// THE WALL STAYS INSIDE THE GRID'S SOLID BORDER: the room's first cell at least 2 in, its last at most 3 from
		// the far edge.
		const int32 MostMinX = Plan.Width - 2 - Side;
		const int32 MostMinY = Plan.Height - 2 - Side;
		if (MostMinX < 2 || MostMinY < 2 || Sites.IsEmpty())
		{
			return false;
		}

		TOptional<FCataclysmFloorPlan> Fallback;
		int32 FallbackCutOff = MAX_int32;
		for (int32 Try = 0; Try < FGen::BossRoomTries; ++Try)
		{
			const FIntPoint Site = Sites[Stream.RandRange(0, Sites.Num() - 1)];
			const FIntPoint Min(FMath::Clamp(Site.X - Side / 2, 2, MostMinX), FMath::Clamp(Site.Y - Side / 2, 2, MostMinY));
			const FIntRect Room(Min, Min + FIntPoint(Side, Side));

			FCataclysmFloorPlan Trial = Plan;
			Trial.BossRoom = Room;
			if (Trial.IsInBossRoomOrItsWall(Trial.Entrance))
			{
				continue;
			}

			GenCarveRect(Trial, Room);
			for (int32 Y = Room.Min.Y - 1; Y <= Room.Max.Y; ++Y)
			{
				for (int32 X = Room.Min.X - 1; X <= Room.Max.X; ++X)
				{
					const FIntPoint Cell(X, Y);
					if (!Trial.IsInBossRoom(Cell))
					{
						Trial.Fill(Cell);
					}
				}
			}

			// THE DOORWAY'S MIDDLE: the side cell, corners left out, whose outside neighbour is nearest the entrance.
			const TArray<int32> FromEntrance = CataclysmFloorDistancesFrom(Trial, Trial.Entrance);
			struct FSide
			{
				FIntPoint First;
				FIntPoint Along;
				FIntPoint Outward;
			};
			const FSide Sides[4] = {
				{FIntPoint(Room.Min.X, Room.Min.Y - 1), FIntPoint(1, 0), FIntPoint(0, -1)},
				{FIntPoint(Room.Min.X, Room.Max.Y), FIntPoint(1, 0), FIntPoint(0, 1)},
				{FIntPoint(Room.Min.X - 1, Room.Min.Y), FIntPoint(0, 1), FIntPoint(-1, 0)},
				{FIntPoint(Room.Max.X, Room.Min.Y), FIntPoint(0, 1), FIntPoint(1, 0)},
			};
			int32 BestSide = INDEX_NONE;
			int32 BestStep = 0;
			int32 BestAway = MAX_int32;
			for (int32 Which = 0; Which < 4; ++Which)
			{
				for (int32 Step = 0; Step < Side; ++Step)
				{
					const FIntPoint OnTheRing = Sides[Which].First + FIntPoint(Sides[Which].Along.X * Step,
																			   Sides[Which].Along.Y * Step);
					const int32 Outside = Trial.IndexOf(OnTheRing + Sides[Which].Outward);
					if (Outside == INDEX_NONE || Trial.Cells[Outside] != ECataclysmFloorCell::Floor
						|| FromEntrance[Outside] == INDEX_NONE)
					{
						continue;
					}
					if (FromEntrance[Outside] < BestAway)
					{
						BestAway = FromEntrance[Outside];
						BestSide = Which;
						BestStep = Step;
					}
				}
			}
			if (BestSide == INDEX_NONE)
			{
				continue;
			}

			// THE DOORWAY ITSELF, `BossRoomDoorwayCells` cells along that side around its middle, kept on the side.
			const FSide& Door = Sides[BestSide];
			const int32 Half = FGen::BossRoomDoorwayCells / 2;
			const int32 FirstStep = FMath::Clamp(BestStep - Half, 0, Side - FGen::BossRoomDoorwayCells);
			for (int32 Step = FirstStep; Step < FirstStep + FGen::BossRoomDoorwayCells; ++Step)
			{
				Trial.Carve(Door.First + FIntPoint(Door.Along.X * Step, Door.Along.Y * Step));
			}
			const FIntPoint DoorMiddle = Door.First + FIntPoint(Door.Along.X * BestStep, Door.Along.Y * BestStep);

			const int32 BeforeCutting = Trial.FloorCount();
			GenKeepRegionOf(Trial, Trial.Entrance);
			GenPruneDeadEnds(Trial);
			const int32 CutOff = BeforeCutting - Trial.FloorCount();
			if (!Trial.IsFloor(Trial.Entrance))
			{
				continue;
			}

			// EVERY ROOM CELL CAN BE WALKED TO, and the stairs go on the one furthest from the doorway.
			const TArray<int32> FromDoor = CataclysmFloorDistancesFrom(Trial, DoorMiddle);
			const TArray<int32> Reached = CataclysmFloorDistancesFrom(Trial, Trial.Entrance);
			bool bAllReached = true;
			FIntPoint Furthest(-1, -1);
			int32 FurthestAway = -1;
			for (int32 Y = Room.Min.Y; Y < Room.Max.Y; ++Y)
			{
				for (int32 X = Room.Min.X; X < Room.Max.X; ++X)
				{
					const int32 Index = Trial.IndexOf(FIntPoint(X, Y));
					bAllReached = bAllReached && Reached[Index] != INDEX_NONE;
					if (FromDoor[Index] > FurthestAway)
					{
						FurthestAway = FromDoor[Index];
						Furthest = FIntPoint(X, Y);
					}
				}
			}
			if (!bAllReached || !Trial.IsInBossRoom(Furthest))
			{
				continue;
			}

			// THE BOSS STANDS ON THE STAIRS, as every floor's boss stood before the room: the player crosses the room to
			// it. Every rule that reads the boss against the exit -- the light at a Void floor's stairs, the guide --
			// holds as it did.
			Trial.Exit = Furthest;
			Trial.BossSpot = Furthest;
			if (CutOff * 10 <= BeforeCutting)
			{
				Plan = MoveTemp(Trial);
				return true;
			}
			if (CutOff < FallbackCutOff)
			{
				FallbackCutOff = CutOff;
				Fallback = MoveTemp(Trial);
			}
		}
		if (Fallback.IsSet())
		{
			Plan = MoveTemp(Fallback.GetValue());
			return true;
		}
		return false;
	}

	/**
	 * Puts the entrance and the stairs on a floor that is not an arena, and its boss room when it is asked for one.
	 * Issues #3036 and #3047.
	 *
	 * `bAlongTheWalk` IS THE RULE OF ISSUE #3036: the entrance in a random room, the stairs on a random cell between
	 * `ExitLeastShareOfLongestWalk` and `ExitMostShareOfLongestWalk` of the longest walk from it. Without it the ends
	 * are the two ends of the longest walk, as every floor's were before: a floor divided into sections keeps that,
	 * because the section search is built on the stairs being at the far end.
	 *
	 * @return false when the floor has nowhere to put them; the generator then re-rolls
	 */
	bool GenPlaceEnds(FCataclysmFloorPlan& Plan, FRandomStream& Stream, const TArray<FIntRect>& Rooms,
					  bool bAlongTheWalk, bool bBossRoom)
	{
		TArray<FIntPoint> Sites;
		if (bAlongTheWalk)
		{
			Plan.Entrance = GenChooseEntrance(Plan, Stream, Rooms);
			if (!Plan.IsFloor(Plan.Entrance))
			{
				return false;
			}
			Sites = GenCellsAlongTheWalk(Plan, CataclysmFloorDistancesFrom(Plan, Plan.Entrance));
			if (Sites.IsEmpty())
			{
				return false;
			}
			if (!bBossRoom)
			{
				Plan.Exit = Sites[Stream.RandRange(0, Sites.Num() - 1)];
				return true;
			}
		}
		else
		{
			if (!GenPlaceEndsFarApart(Plan))
			{
				return false;
			}
			if (!bBossRoom)
			{
				return true;
			}
			Sites.Add(Plan.Exit);
		}
		return GenBuildBossRoom(Plan, Stream, Sites);
	}

	/**
	 * Large rectangular rooms joined by connections two cells across.
	 *
	 * `OutRooms` RECEIVES THE ROOMS IT CARVED, so the entrance can be put in one (issue #3036). Reading them draws
	 * nothing, so the floor is carved exactly as before.
	 */
	void GenCarveHalls(FCataclysmFloorPlan& Plan, FRandomStream& Stream,
					   const FCataclysmFloorShape& Shape, TArray<FIntRect>& OutRooms)
	{
		// Split the grid in half repeatedly, stopping when neither half would
		// still be MinLeafSide across. The split point is anywhere that leaves
		// both halves big enough, so the rooms are not all the same size.
		TArray<FIntRect> Leaves;
		Leaves.Add(FIntRect(FIntPoint(1, 1),
							FIntPoint(Plan.Width - 1, Plan.Height - 1)));

		bool bSplitSomething = true;
		while (bSplitSomething)
		{
			bSplitSomething = false;
			TArray<FIntRect> Next;
			Next.Reserve(Leaves.Num() * 2);

			for (const FIntRect& Leaf : Leaves)
			{
				const int32 LeafWidth = Leaf.Max.X - Leaf.Min.X;
				const int32 LeafHeight = Leaf.Max.Y - Leaf.Min.Y;
				const bool bCanSplitX = LeafWidth >= 2 * Shape.MinLeafSide;
				const bool bCanSplitY = LeafHeight >= 2 * Shape.MinLeafSide;

				if (!bCanSplitX && !bCanSplitY)
				{
					Next.Add(Leaf);
					continue;
				}

				bool bVertical;
				if (bCanSplitX && bCanSplitY)
				{
					bVertical = (LeafWidth != LeafHeight)
						? (LeafWidth > LeafHeight)
						: (Stream.RandRange(0, 1) == 0);
				}
				else
				{
					bVertical = bCanSplitX;
				}

				if (bVertical)
				{
					const int32 At = Leaf.Min.X + Shape.MinLeafSide
						+ Stream.RandRange(0, LeafWidth - 2 * Shape.MinLeafSide);
					Next.Add(FIntRect(Leaf.Min, FIntPoint(At, Leaf.Max.Y)));
					Next.Add(FIntRect(FIntPoint(At, Leaf.Min.Y), Leaf.Max));
				}
				else
				{
					const int32 At = Leaf.Min.Y + Shape.MinLeafSide
						+ Stream.RandRange(0, LeafHeight - 2 * Shape.MinLeafSide);
					Next.Add(FIntRect(Leaf.Min, FIntPoint(Leaf.Max.X, At)));
					Next.Add(FIntRect(FIntPoint(Leaf.Min.X, At), Leaf.Max));
				}
				bSplitSomething = true;
			}

			Leaves = MoveTemp(Next);
		}

		// One room per leaf, inset so that two rooms never share a wall, then
		// shrunk a little at random and never below MinRoomSide.
		TArray<FIntRect> Rooms;
		Rooms.Reserve(Leaves.Num());

		for (const FIntRect& Leaf : Leaves)
		{
			FIntRect Room(Leaf.Min + FIntPoint(1, 1), Leaf.Max - FIntPoint(1, 1));

			const int32 RoomWidth = Room.Max.X - Room.Min.X;
			const int32 RoomHeight = Room.Max.Y - Room.Min.Y;
			if (RoomWidth < FGen::MinRoomSide || RoomHeight < FGen::MinRoomSide)
			{
				continue;
			}

			const int32 ShrinkX = Stream.RandRange(0,
				FMath::Min(Shape.MostRoomShrink, RoomWidth - FGen::MinRoomSide));
			const int32 ShrinkY = Stream.RandRange(0,
				FMath::Min(Shape.MostRoomShrink, RoomHeight - FGen::MinRoomSide));
			const int32 LeftOf = Stream.RandRange(0, ShrinkX);
			const int32 TopOf = Stream.RandRange(0, ShrinkY);

			Room.Min.X += LeftOf;
			Room.Max.X -= (ShrinkX - LeftOf);
			Room.Min.Y += TopOf;
			Room.Max.Y -= (ShrinkY - TopOf);

			Rooms.Add(Room);
			GenCarveRect(Plan, Room);
		}
		OutRooms = Rooms;

		if (Rooms.Num() <= 1)
		{
			return;
		}

		TArray<FIntPoint> Centres;
		Centres.Reserve(Rooms.Num());
		for (const FIntRect& Room : Rooms)
		{
			Centres.Add(GenCentreOf(Room));
		}

		auto Apart = [&Centres](int32 A, int32 B) -> int32
		{
			return FMath::Abs(Centres[A].X - Centres[B].X)
				+ FMath::Abs(Centres[A].Y - Centres[B].Y);
		};

		// The connections that make the floor one piece: grow a tree outwards,
		// always joining the nearest room that is not in it yet.
		const int32 RoomCount = Rooms.Num();
		TArray<bool> Joined;
		Joined.Init(false, RoomCount);
		Joined[0] = true;

		TArray<TPair<int32, int32>> Connections;
		for (int32 Added = 1; Added < RoomCount; ++Added)
		{
			int32 BestFrom = INDEX_NONE;
			int32 BestTo = INDEX_NONE;
			int32 BestApart = MAX_int32;

			for (int32 From = 0; From < RoomCount; ++From)
			{
				if (!Joined[From])
				{
					continue;
				}
				for (int32 To = 0; To < RoomCount; ++To)
				{
					if (Joined[To])
					{
						continue;
					}
					const int32 Distance = Apart(From, To);
					if (Distance < BestApart)
					{
						BestApart = Distance;
						BestFrom = From;
						BestTo = To;
					}
				}
			}

			if (BestTo == INDEX_NONE)
			{
				break;
			}
			Joined[BestTo] = true;
			Connections.Add(TPair<int32, int32>(BestFrom, BestTo));
		}

		// The connections that close loops, so a side room is not a trip out and
		// back. Each joins a random room to its nearest room it is not already
		// joined to.
		for (int32 Extra = 0; Extra < Shape.ExtraConnections; ++Extra)
		{
			const int32 From = Stream.RandRange(0, RoomCount - 1);
			int32 BestTo = INDEX_NONE;
			int32 BestApart = MAX_int32;

			for (int32 To = 0; To < RoomCount; ++To)
			{
				if (To == From)
				{
					continue;
				}
				const bool bAlready = Connections.ContainsByPredicate(
					[From, To](const TPair<int32, int32>& Pair)
					{
						return (Pair.Key == From && Pair.Value == To)
							|| (Pair.Key == To && Pair.Value == From);
					});
				if (bAlready)
				{
					continue;
				}
				const int32 Distance = Apart(From, To);
				if (Distance < BestApart)
				{
					BestApart = Distance;
					BestTo = To;
				}
			}

			if (BestTo != INDEX_NONE)
			{
				Connections.Add(TPair<int32, int32>(From, BestTo));
			}
		}

		for (const TPair<int32, int32>& Pair : Connections)
		{
			GenCarveConnection(Plan, Centres[Pair.Key], Centres[Pair.Value],
							   Shape.ConnectionWidth);
		}
	}

	/** Rounded chambers with no straight walls. */
	void GenCarveCaverns(FCataclysmFloorPlan& Plan, FRandomStream& Stream,
						 const FCataclysmFloorShape& Shape)
	{
		for (int32 Y = 1; Y < Plan.Height - 1; ++Y)
		{
			for (int32 X = 1; X < Plan.Width - 1; ++X)
			{
				if (Stream.FRand() < Shape.CavernInitialFloorChance)
				{
					Plan.Carve(FIntPoint(X, Y));
				}
			}
		}

		for (int32 Pass = 0; Pass < Shape.CavernSmoothingPasses; ++Pass)
		{
			TArray<ECataclysmFloorCell> Next = Plan.Cells;
			for (int32 Y = 1; Y < Plan.Height - 1; ++Y)
			{
				for (int32 X = 1; X < Plan.Width - 1; ++X)
				{
					int32 Solid = 0;
					for (int32 DY = -1; DY <= 1; ++DY)
					{
						for (int32 DX = -1; DX <= 1; ++DX)
						{
							if (DX == 0 && DY == 0)
							{
								continue;
							}
							Solid += Plan.IsFloor(FIntPoint(X + DX, Y + DY)) ? 0 : 1;
						}
					}
					Next[Y * Plan.Width + X] = (Solid >= Shape.CavernSolidNeighboursToFill)
						? ECataclysmFloorCell::Solid
						: ECataclysmFloorCell::Floor;
				}
			}
			Plan.Cells = MoveTemp(Next);
		}

		// Tendrils first, then widen what is left. Order matters: widening a
		// tendril would lengthen it rather than remove it. `Generate` prunes
		// again afterwards, for every layout, so anything the widening left
		// behind goes with it.
		GenPruneDeadEnds(Plan);
		GenWidenNarrowPassages(Plan);
	}

	/** One open space, wobbled so that two seeds are not the same arena. */
	void GenCarveArena(FCataclysmFloorPlan& Plan, FRandomStream& Stream,
					   const FCataclysmFloorShape& Shape)
	{
		const float CentreX = (Plan.Width - 1) * 0.5f;
		const float CentreY = (Plan.Height - 1) * 0.5f;
		const float RadiusX = FMath::Max(1.0f, CentreX - 1.0f);
		const float RadiusY = FMath::Max(1.0f, CentreY - 1.0f);

		const float Phase = Stream.FRand() * 2.0f * PI;
		const int32 Lobes = Stream.RandRange(3, 6);
		const float Wobble = 0.06f + Stream.FRand() * 0.06f;
		const float ScaleX = Shape.ArenaScaleX;
		const float ScaleY = Shape.ArenaScaleY;

		for (int32 Y = 1; Y < Plan.Height - 1; ++Y)
		{
			for (int32 X = 1; X < Plan.Width - 1; ++X)
			{
				const float OffsetX = (X - CentreX) / (RadiusX * ScaleX);
				const float OffsetY = (Y - CentreY) / (RadiusY * ScaleY);
				const float Radius = FMath::Sqrt(OffsetX * OffsetX + OffsetY * OffsetY);
				const float Angle = FMath::Atan2(OffsetY, OffsetX);
				const float Edge = 1.0f + Wobble * FMath::Sin(Lobes * Angle + Phase);
				if (Radius <= Edge)
				{
					Plan.Carve(FIntPoint(X, Y));
				}
			}
		}
	}

	// ------------------------------------------------------------------------------------------------------------
	// Sections. See `FCataclysmFloorGenerator::FindSections`, whose comment states the rules these follow.
	// ------------------------------------------------------------------------------------------------------------

	/** Lines that, closed together, leave exactly two areas with the entrance in one and the exit in the other. */
	struct FGenSectionBoundary
	{
		TArray<FIntPoint> Cells;

		/** The same cells, line by line, the lower-numbered line first. */
		TArray<TArray<FIntPoint>> Lines;

		/** The lowest of `Cells`, comparing Y and then X. */
		FIntPoint First = FIntPoint(-1, -1);

		/** How many cells are in the entrance's area and in the exit's, with this boundary alone closed. */
		int32 EntranceSide = 0;
		int32 ExitSide = 0;

		/** The area of every cell with this boundary alone closed, and which of the two holds the entrance. */
		TArray<int32> AreaOf;
		int32 EntranceArea = INDEX_NONE;
	};

	/** Whether `One` is the lower cell: the lower Y, and on the same row the lower X. */
	bool GenSectionCellIsLower(FIntPoint One, FIntPoint Two)
	{
		return (One.Y != Two.Y) ? (One.Y < Two.Y) : (One.X < Two.X);
	}

	/** The lowest of some cells. The list must not be empty. */
	FIntPoint GenSectionLowestCell(const TArray<FIntPoint>& Cells)
	{
		FIntPoint Lowest = Cells[0];
		for (const FIntPoint& Cell : Cells)
		{
			if (GenSectionCellIsLower(Cell, Lowest))
			{
				Lowest = Cell;
			}
		}
		return Lowest;
	}

	/**
	 * The connected areas of a plan's walkable cells: which area every cell is in, `INDEX_NONE` for rock, and how many
	 * cells each area holds. Areas are numbered in the order their first cell is met, row by row.
	 */
	void GenSectionAreas(const FCataclysmFloorPlan& Plan, TArray<int32>& AreaOf, TArray<int32>& Sizes)
	{
		const int32 Total = Plan.Cells.Num();
		AreaOf.Init(INDEX_NONE, Total);
		Sizes.Reset();

		TArray<int32> Frontier;
		Frontier.Reserve(Total);

		for (int32 Start = 0; Start < Total; ++Start)
		{
			if (Plan.Cells[Start] != ECataclysmFloorCell::Floor || AreaOf[Start] != INDEX_NONE)
			{
				continue;
			}

			const int32 Id = Sizes.Num();
			int32 Size = 0;
			Frontier.Reset();
			Frontier.Add(Start);
			AreaOf[Start] = Id;

			for (int32 Read = 0; Read < Frontier.Num(); ++Read)
			{
				++Size;
				const FIntPoint Here = Plan.CellAt(Frontier[Read]);
				for (const FIntPoint& Step : GenSteps)
				{
					const int32 ThereIndex = Plan.IndexOf(Here + Step);
					if (ThereIndex == INDEX_NONE
						|| AreaOf[ThereIndex] != INDEX_NONE
						|| Plan.Cells[ThereIndex] != ECataclysmFloorCell::Floor)
					{
						continue;
					}
					AreaOf[ThereIndex] = Id;
					Frontier.Add(ThereIndex);
				}
			}
			Sizes.Add(Size);
		}
	}

	/**
	 * Whether closing `One.Cells` is a boundary, filling the rest of `One` when it is. `Work` is the plan; its cells
	 * are closed, asked about and opened again, so it leaves as it came. `Sizes` is scratch space.
	 */
	bool GenSectionIsBoundary(FCataclysmFloorPlan& Work, int32 LeastArea, FGenSectionBoundary& One, TArray<int32>& Sizes)
	{
		for (const FIntPoint& Cell : One.Cells)
		{
			Work.Fill(Cell);
		}
		GenSectionAreas(Work, One.AreaOf, Sizes);
		for (const FIntPoint& Cell : One.Cells)
		{
			Work.Carve(Cell);
		}

		// EXACTLY TWO AREAS, EACH A TENTH OR MORE, THE ENTRANCE IN ONE AND THE EXIT IN THE OTHER.
		if (Sizes.Num() != 2)
		{
			return false;
		}
		if (Sizes[0] < LeastArea || Sizes[1] < LeastArea)
		{
			return false;
		}
		One.EntranceArea = One.AreaOf[Work.IndexOf(Work.Entrance)];
		if (One.EntranceArea == One.AreaOf[Work.IndexOf(Work.Exit)])
		{
			return false;
		}
		One.EntranceSide = Sizes[One.EntranceArea];
		One.ExitSide = Sizes[1 - One.EntranceArea];
		One.First = GenSectionLowestCell(One.Cells);
		return true;
	}

	/**
	 * The section number of every cell from its area: 0 for the entrance's area, the last for the exit's, 1 for a
	 * third area, and `INDEX_NONE` where the cell is in no area.
	 */
	TArray<int32> GenSectionNumbers(const TArray<int32>& AreaOf, int32 EntranceArea, int32 ExitArea, int32 Sections)
	{
		TArray<int32> Numbers;
		Numbers.Init(INDEX_NONE, AreaOf.Num());
		for (int32 Index = 0; Index < AreaOf.Num(); ++Index)
		{
			if (AreaOf[Index] != INDEX_NONE)
			{
				Numbers[Index] = (AreaOf[Index] == EntranceArea) ? 0 : (AreaOf[Index] == ExitArea) ? Sections - 1 : 1;
			}
		}
		return Numbers;
	}

	/** The areas of `Work` with these cells closed. Every one of them must be walkable; `Work` leaves as it came. */
	void GenSectionAreasWithout(FCataclysmFloorPlan& Work, const TArray<FIntPoint>& Shut, TArray<int32>& AreaOf,
								TArray<int32>& Sizes)
	{
		for (const FIntPoint& Cell : Shut)
		{
			Work.Fill(Cell);
		}
		GenSectionAreas(Work, AreaOf, Sizes);
		for (const FIntPoint& Cell : Shut)
		{
			Work.Carve(Cell);
		}
	}

	/**
	 * Whether an answer that holds with the may-close cells open also holds with them closed. Ruled 2026-10-08.
	 *
	 * `InOrder` is the answer's boundaries, boundary 0 first, and `OpenNumbers` every cell's section number with the
	 * cells open. `Closable` is the may-close cells that are walkable in the plan. With them and every boundary
	 * closed there must be as many areas as sections, each `LeastArea` cells or more, the entrance and the exit in
	 * different ones, and every cell still walkable must be in the section it was in. Then, for three sections, each
	 * boundary alone is closed with them: the entrance must reach exactly the cells of the sections before that
	 * boundary. That is asked for as well as the numbers because the numbers alone do not show it: a middle section
	 * could keep its number and still be reached from the entrance's section only through a gate.
	 */
	bool GenSectionHoldsWithCellsClosed(FCataclysmFloorPlan& Work, const TArray<TArray<FIntPoint>>& InOrder,
										const TArray<FIntPoint>& Closable, const TArray<int32>& OpenNumbers,
										int32 LeastArea)
	{
		const int32 Sections = InOrder.Num() + 1;
		const int32 EntranceIndex = Work.IndexOf(Work.Entrance);
		const int32 ExitIndex = Work.IndexOf(Work.Exit);

		TArray<FIntPoint> Shut = Closable;
		for (const TArray<FIntPoint>& Boundary : InOrder)
		{
			Shut.Append(Boundary);
		}
		TArray<int32> AreaOf;
		TArray<int32> Sizes;
		GenSectionAreasWithout(Work, Shut, AreaOf, Sizes);
		if (Sizes.Num() != Sections)
		{
			return false;
		}
		for (const int32 Size : Sizes)
		{
			if (Size < LeastArea)
			{
				return false;
			}
		}
		const int32 EntranceArea = AreaOf[EntranceIndex];
		const int32 ExitArea = AreaOf[ExitIndex];
		if (EntranceArea == INDEX_NONE || ExitArea == INDEX_NONE || EntranceArea == ExitArea)
		{
			return false;
		}
		const TArray<int32> ClosedNumbers = GenSectionNumbers(AreaOf, EntranceArea, ExitArea, Sections);
		for (int32 Index = 0; Index < ClosedNumbers.Num(); ++Index)
		{
			if (ClosedNumbers[Index] != INDEX_NONE && ClosedNumbers[Index] != OpenNumbers[Index])
			{
				return false;
			}
		}

		// EACH BOUNDARY ALONE, for three sections. With two there is one boundary and the question above was this one.
		for (int32 Which = 0; Which < InOrder.Num() && Sections == 3; ++Which)
		{
			Shut = Closable;
			Shut.Append(InOrder[Which]);
			GenSectionAreasWithout(Work, Shut, AreaOf, Sizes);
			const int32 ReachedArea = AreaOf[EntranceIndex];
			for (int32 Index = 0; Index < AreaOf.Num(); ++Index)
			{
				if (AreaOf[Index] == INDEX_NONE || OpenNumbers[Index] == INDEX_NONE)
				{
					continue;
				}
				if ((AreaOf[Index] == ReachedArea) != (OpenNumbers[Index] <= Which))
				{
					return false;
				}
			}
		}
		return true;
	}

	/**
	 * What the one search for the fewest lines between the near part of a floor and the far part works with.
	 *
	 * PORTED FROM THE MEASUREMENT OF 2026-10-08, AND THE ORDER IN IT IS PART OF THE ANSWER. The search stops at a
	 * limit, so which separations it has found by then depends on the order cells are walked and lines are tried.
	 * The figures recorded for 20 Halls floors are the figures of this order: lines numbered as they are met, cell by
	 * cell in index order and along X before along Y; the walk started from every near cell in index order and
	 * stepping in `GenSteps`' order; a cell's first line tried before its second.
	 */
	struct FGenSectionSearch
	{
		const FCataclysmFloorPlan* Plan = nullptr;

		/** Every line of the plan, numbered in the order it was met. */
		TArray<TArray<FIntPoint>> Lines;

		/** For every cell, the first line met that holds it and the second, or `INDEX_NONE`. A cell is in two at most. */
		TArray<int32> FirstLineOfCell;
		TArray<int32> SecondLineOfCell;

		/** For every cell, whether it is in the near part and whether it is in the far part. */
		TArray<bool> bInNear;
		TArray<bool> bInFar;

		/** For every line, whether it may be closed: none of its cells is in the near part or the far part. */
		TArray<bool> bLineMayClose;

		/** Every set of lines found with no walk from the near part to the far part, each sorted by line number. */
		TArray<TArray<int32>> Separations;

		/** Every set of lines already walked with, so that none is walked with twice. See `GenSectionKeyOfLines`. */
		TSet<int64> Tried;

		int32 Walks = 0;
		bool bReachedTheLimit = false;
	};

	/**
	 * Finds every line of the plan and which lines each cell is in.
	 *
	 * CELL BY CELL IN INDEX ORDER, AND ALONG X BEFORE ALONG Y FROM ONE CELL. A line starts at a walkable cell whose
	 * neighbour before it is not walkable. It is a line when it is `SectionLineLeastCells` to `SectionLineMostCells`
	 * cells, none of them the entrance or the exit, and it is not left out.
	 */
	void GenSectionFindLines(const FCataclysmFloorPlan& Plan, FGenSectionSearch& Search)
	{
		const int32 Total = Plan.Cells.Num();
		Search.FirstLineOfCell.Init(INDEX_NONE, Total);
		Search.SecondLineOfCell.Init(INDEX_NONE, Total);
		for (int32 Index = 0; Index < Total; ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell))
			{
				continue;
			}
			for (const FIntPoint& Along : {FIntPoint(1, 0), FIntPoint(0, 1)})
			{
				if (Plan.IsFloor(Cell - Along))
				{
					continue;
				}
				int32 Length = 0;
				while (Length <= FGen::SectionLineMostCells && Plan.IsFloor(Cell + Along * Length))
				{
					++Length;
				}
				if (Length < FGen::SectionLineLeastCells || Length > FGen::SectionLineMostCells)
				{
					continue;
				}
				TArray<FIntPoint> Line;
				bool bUsable = true;
				for (int32 Offset = 0; Offset < Length; ++Offset)
				{
					const FIntPoint OnTheLine = Cell + Along * Offset;
					bUsable = bUsable && OnTheLine != Plan.Entrance && OnTheLine != Plan.Exit;
					Line.Add(OnTheLine);
				}

				// LEFT OUT WHEN THE SAME LINE LIES ON BOTH ITS SIDES: shifted one cell sideways each way it is a row of
				// the same length, all walkable, with a cell that is not walkable at each end. The inside of a corridor.
				const FIntPoint Across(Along.Y, Along.X);
				bool bSameOnBothSides = true;
				for (const int32 Side : {-1, 1})
				{
					bool bSame = !Plan.IsFloor(Cell - Along + Across * Side)
						&& !Plan.IsFloor(Cell + Along * Length + Across * Side);
					for (const FIntPoint& OnTheLine : Line)
					{
						bSame = bSame && Plan.IsFloor(OnTheLine + Across * Side);
					}
					bSameOnBothSides = bSameOnBothSides && bSame;
				}
				if (!bUsable || bSameOnBothSides)
				{
					continue;
				}
				const int32 LineId = Search.Lines.Add(Line);
				for (const FIntPoint& OnTheLine : Line)
				{
					const int32 CellIndex = Plan.IndexOf(OnTheLine);
					if (Search.FirstLineOfCell[CellIndex] == INDEX_NONE)
					{
						Search.FirstLineOfCell[CellIndex] = LineId;
					}
					else
					{
						Search.SecondLineOfCell[CellIndex] = LineId;
					}
				}
			}
		}
	}

	/**
	 * Marks the near part and the far part of the plan, and which lines may be closed.
	 *
	 * NEAR is every walkable cell with fewer than one in `SectionLeastAreaOneIn` of the walkable cells nearer the
	 * entrance, walked, than it. FAR is every cell with all but one in that many nearer, and the exit whatever its
	 * distance. A cell that cannot be walked to is in neither.
	 */
	void GenSectionMarkNearAndFar(const FCataclysmFloorPlan& Plan, FGenSectionSearch& Search)
	{
		const int32 Total = Plan.Cells.Num();
		const int32 Walkable = Plan.FloorCount();
		const int32 ExitIndex = Plan.IndexOf(Plan.Exit);
		const TArray<int32> FromEntrance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);

		// `Nearer[D]` IS HOW MANY WALKABLE CELLS ARE LESS THAN `D` FROM THE ENTRANCE.
		int32 Furthest = 0;
		for (const int32 Away : FromEntrance)
		{
			Furthest = FMath::Max(Furthest, Away);
		}
		TArray<int32> Nearer;
		Nearer.Init(0, Furthest + 2);
		for (int32 Index = 0; Index < Total; ++Index)
		{
			if (Plan.Cells[Index] == ECataclysmFloorCell::Floor && FromEntrance[Index] != INDEX_NONE)
			{
				++Nearer[FromEntrance[Index] + 1];
			}
		}
		for (int32 Index = 1; Index < Nearer.Num(); ++Index)
		{
			Nearer[Index] += Nearer[Index - 1];
		}

		Search.bInNear.Init(false, Total);
		Search.bInFar.Init(false, Total);
		for (int32 Index = 0; Index < Total; ++Index)
		{
			if (Plan.Cells[Index] != ECataclysmFloorCell::Floor || FromEntrance[Index] == INDEX_NONE)
			{
				continue;
			}
			const int32 Before = Nearer[FromEntrance[Index]];
			Search.bInNear[Index] = Before * FGen::SectionLeastAreaOneIn < Walkable;
			// THE BOSS ROOM AND ITS DOORWAY ARE IN THE FAR PART, so no line closes the one way to the boss. Issue #3047.
			Search.bInFar[Index] = Before * FGen::SectionLeastAreaOneIn >= (FGen::SectionLeastAreaOneIn - 1) * Walkable
				|| Index == ExitIndex || Plan.IsInBossRoomOrItsWall(Plan.CellAt(Index));
		}

		Search.bLineMayClose.Init(true, Search.Lines.Num());
		for (int32 LineId = 0; LineId < Search.Lines.Num(); ++LineId)
		{
			for (const FIntPoint& OnTheLine : Search.Lines[LineId])
			{
				const int32 CellIndex = Plan.IndexOf(OnTheLine);
				if (Search.bInNear[CellIndex] || Search.bInFar[CellIndex])
				{
					Search.bLineMayClose[LineId] = false;
				}
			}
		}
	}

	/**
	 * One number for a set of lines sorted by line number, the same for the same set. Each line takes eleven bits, so
	 * it tells sets apart on any plan of fewer than 2,047 lines; three lines fit an `int64` many times over.
	 */
	int64 GenSectionKeyOfLines(const TArray<int32>& SortedIds)
	{
		int64 Key = 0;
		for (const int32 Id : SortedIds)
		{
			Key = Key * 2048 + (Id + 1);
		}
		return Key;
	}

	/** How many distinct cells these lines hold between them. */
	int32 GenSectionCellsOfLines(const FGenSectionSearch& Search, const TArray<int32>& Ids)
	{
		TArray<FIntPoint> Cells;
		for (const int32 Id : Ids)
		{
			for (const FIntPoint& Cell : Search.Lines[Id])
			{
				Cells.AddUnique(Cell);
			}
		}
		return Cells.Num();
	}

	/**
	 * With these lines closed, walks from the near part toward the far part. No walk: the lines are a separation. A
	 * walk: every separation must close one of the lines that walk crosses, so each is tried in turn, to
	 * `SectionBoundaryMostLines` lines. Calls itself, three deep at most.
	 */
	void GenSectionWalk(FGenSectionSearch& Search, const TArray<int32>& Closed)
	{
		if (Search.Walks >= FGen::SectionMostWalks)
		{
			Search.bReachedTheLimit = true;
			return;
		}
		++Search.Walks;

		const FCataclysmFloorPlan& Plan = *Search.Plan;
		const int32 Total = Plan.Cells.Num();
		TArray<bool> bBlocked;
		bBlocked.Init(false, Total);
		for (const int32 Id : Closed)
		{
			for (const FIntPoint& Cell : Search.Lines[Id])
			{
				bBlocked[Plan.IndexOf(Cell)] = true;
			}
		}

		// A BREADTH-FIRST WALK FROM EVERY NEAR CELL AT ONCE, in index order. `Parent` is -1 for a cell not reached, -2
		// for a cell the walk started on, and otherwise the cell it was reached from.
		TArray<int32> Parent;
		Parent.Init(-1, Total);
		TArray<int32> Queue;
		Queue.Reserve(Total);
		for (int32 Index = 0; Index < Total; ++Index)
		{
			if (Search.bInNear[Index] && !bBlocked[Index])
			{
				Parent[Index] = -2;
				Queue.Add(Index);
			}
		}
		int32 Reached = -1;
		for (int32 Read = 0; Read < Queue.Num() && Reached == -1; ++Read)
		{
			const int32 Here = Queue[Read];
			if (Search.bInFar[Here])
			{
				Reached = Here;
				break;
			}
			const FIntPoint HereCell = Plan.CellAt(Here);
			for (const FIntPoint& Step : GenSteps)
			{
				const int32 There = Plan.IndexOf(HereCell + Step);
				if (There == INDEX_NONE || Plan.Cells[There] != ECataclysmFloorCell::Floor || bBlocked[There]
					|| Parent[There] != -1)
				{
					continue;
				}
				Parent[There] = Here;
				Queue.Add(There);
			}
		}
		if (Reached == -1)
		{
			if (!Closed.IsEmpty())
			{
				Search.Separations.Add(Closed);
			}
			return;
		}
		if (Closed.Num() >= FGen::SectionBoundaryMostLines)
		{
			return;
		}

		// THE LINES THE WALK CROSSES THAT MAY BE CLOSED, from the far cell back to where the walk started, a cell's
		// first line before its second.
		TArray<int32> Crossed;
		for (int32 At = Reached; At >= 0; At = Parent[At])
		{
			for (const int32 Id : {Search.FirstLineOfCell[At], Search.SecondLineOfCell[At]})
			{
				if (Id != INDEX_NONE && Search.bLineMayClose[Id])
				{
					Crossed.AddUnique(Id);
				}
			}
		}
		for (const int32 Id : Crossed)
		{
			TArray<int32> Next = Closed;
			Next.Add(Id);
			Next.Sort();
			if (GenSectionCellsOfLines(Search, Next) > FGen::SectionBoundaryMostCells)
			{
				continue;
			}
			const int64 Key = GenSectionKeyOfLines(Next);
			if (Search.Tried.Contains(Key))
			{
				continue;
			}
			Search.Tried.Add(Key);
			GenSectionWalk(Search, Next);
		}
	}

	/**
	 * The boundaries among the separations the search found, in the order they are met.
	 *
	 * THE SMALLEST SEPARATIONS FIRST, AND NONE THAT HOLDS A SMALLER ONE, so no line is closed that parts nothing. Each
	 * is then a boundary or it is not, by `GenSectionIsBoundary`. A boundary is left out when one already taken has
	 * the same entrance side, the same lowest cell and as many cells: it parts the plan in the same place.
	 *
	 * THE SORT IS BY THE NUMBER OF LINES ALONE AND `TArray::Sort` IS NOT STABLE. It is the same for the same input,
	 * so the same plan still gives the same answer. The order it leaves separations of one size in is the order the
	 * measured figures came from, and a tie-break added here would change which of two like boundaries is kept.
	 */
	TArray<FGenSectionBoundary> GenSectionBoundariesFound(FCataclysmFloorPlan& Work, FGenSectionSearch& Search,
														  int32 LeastArea)
	{
		Search.Separations.Sort([](const TArray<int32>& One, const TArray<int32>& Two) { return One.Num() < Two.Num(); });
		TArray<TArray<int32>> Smallest;
		for (const TArray<int32>& Separation : Search.Separations)
		{
			bool bHoldsASmaller = false;
			for (const TArray<int32>& Had : Smallest)
			{
				bool bAllIn = true;
				for (const int32 Id : Had)
				{
					bAllIn = bAllIn && Separation.Contains(Id);
				}
				bHoldsASmaller = bHoldsASmaller || bAllIn;
			}
			if (!bHoldsASmaller)
			{
				Smallest.Add(Separation);
			}
		}

		TArray<FGenSectionBoundary> Found;
		TArray<int32> Sizes;
		for (const TArray<int32>& Separation : Smallest)
		{
			FGenSectionBoundary One;
			for (const int32 Id : Separation)
			{
				One.Lines.Add(Search.Lines[Id]);
				for (const FIntPoint& OnTheLine : Search.Lines[Id])
				{
					One.Cells.AddUnique(OnTheLine);
				}
			}
			if (!GenSectionIsBoundary(Work, LeastArea, One, Sizes))
			{
				continue;
			}
			bool bHadIt = false;
			for (const FGenSectionBoundary& Had : Found)
			{
				bHadIt = bHadIt || (Had.EntranceSide == One.EntranceSide && Had.First == One.First
					&& Had.Cells.Num() == One.Cells.Num());
			}
			if (!bHadIt)
			{
				Found.Add(MoveTemp(One));
			}
		}
		return Found;
	}

	/**
	 * Sorts boundaries by how near the entrance's side is to `Numerator` over `Denominator` of the walkable cells,
	 * then by the fewer cells closed, then by the lower lowest cell, and keeps the first `SectionBoundariesKept`.
	 * Two boundaries cannot tie on all three and be different in size, lowest cell and count, because such a pair
	 * was not both taken; two that tie with entrance sides equally far either side of the share are left in the
	 * order the sort gives, which is the same for the same input.
	 */
	void GenSectionKeepNearest(TArray<FGenSectionBoundary>& Boundaries, int32 Walkable, int32 Numerator,
							   int32 Denominator)
	{
		Boundaries.Sort([Walkable, Numerator, Denominator](const FGenSectionBoundary& One, const FGenSectionBoundary& Two)
		{
			const int32 OffOne = FMath::Abs(One.EntranceSide * Denominator - Numerator * Walkable);
			const int32 OffTwo = FMath::Abs(Two.EntranceSide * Denominator - Numerator * Walkable);
			if (OffOne != OffTwo)
			{
				return OffOne < OffTwo;
			}
			if (One.Cells.Num() != Two.Cells.Num())
			{
				return One.Cells.Num() < Two.Cells.Num();
			}
			return GenSectionCellIsLower(One.First, Two.First);
		});
		if (Boundaries.Num() > FGen::SectionBoundariesKept)
		{
			Boundaries.SetNum(FGen::SectionBoundariesKept);
		}
	}
}

FCataclysmFloorShape FCataclysmFloorGenerator::RollShape(
	FRandomStream& Stream, const FCataclysmFloorRequest& Request)
{
	FCataclysmFloorShape Shape;

	// SIZE FIRST, AND THE TWO AXES SEPARATELY, so a floor can be long and
	// narrow rather than always square. A square floor of a fixed size is the
	// single biggest reason two floors read the same before anything inside
	// them is looked at.
	Shape.Width = (Request.Width > 0) ? Request.Width
		: Stream.RandRange(LeastFloorSide, MostFloorSide);
	Shape.Height = (Request.Height > 0) ? Request.Height
		: Stream.RandRange(LeastFloorSide, MostFloorSide);

	// HOW BIG A ROOM IS, WHICH DECIDES HOW MANY THERE ARE. The splitter halves
	// an area while both halves would still be this wide, so a large value
	// gives a handful of great halls and a small one gives a warren.
	//
	// CAPPED SO AT LEAST ONE SPLIT HAPPENS ON THE SHORTER AXIS. Without the cap
	// a large value on a small floor produces one room, which is an arena that
	// says it is a hall.
	const int32 Shorter = FMath::Min(Shape.Width, Shape.Height) - 2;
	Shape.MinLeafSide = Stream.RandRange(
		LeastLeafSide, FMath::Max(LeastLeafSide, FMath::Min(MostLeafSide, Shorter / 2)));

	// HOW WIDE A CORRIDOR IS. Two is the narrowest that is not single file;
	// four reads as a hall rather than a passage. Tied to the room size, because
	// a four-wide corridor into a five-wide room is not a corridor.
	Shape.ConnectionWidth = Stream.RandRange(
		LeastConnectionWidth,
		FMath::Max(LeastConnectionWidth,
				   FMath::Min(MostConnectionWidth, Shape.MinLeafSide / 3)));

	// HOW MANY WAYS ROUND. Connections beyond the ones that make the floor one
	// piece are what close loops, and a floor with none is a tree where every
	// side room is a trip out and back -- the fault Diablo 4 patched out of its
	// dungeons. So the least is one, never zero.
	Shape.ExtraConnections = Stream.RandRange(LeastExtraConnections,
											  MostExtraConnections);

	// HOW MUCH A ROOM MAY BE SMALLER THAN THE SPACE IT WAS GIVEN. At zero every
	// room fills its share exactly and the floor looks like a grid.
	Shape.MostRoomShrink = Stream.RandRange(0, MostRoomShrink);

	// HOW OPEN A CAVERN IS, and how smooth its walls. More floor to begin with
	// settles into wide caves; less settles into chambers joined by necks.
	Shape.CavernInitialFloorChance = Stream.FRandRange(LeastCavernFloorChance,
													   MostCavernFloorChance);
	Shape.CavernSmoothingPasses = Stream.RandRange(LeastCavernPasses,
												   MostCavernPasses);
	Shape.CavernSolidNeighboursToFill = Stream.RandRange(
		LeastCavernFillThreshold, MostCavernFillThreshold);

	// AND THE WIDE KIND STARTS WITH LESS GROUND, at the same place in its own range. NO DRAW OF ITS OWN, so every other
	// number here is the one it was for its seed.
	if (Shape.CavernSolidNeighboursToFill == MostCavernFillThreshold)
	{
		Shape.CavernInitialFloorChance = FMath::GetMappedRangeValueClamped(
			FVector2f(LeastCavernFloorChance, MostCavernFloorChance),
			FVector2f(LeastWideCavernFloorChance, MostWideCavernFloorChance), Shape.CavernInitialFloorChance);
	}

	// HOW LONG AN ARENA IS. Separately per axis, so an arena can be a corridor
	// of a room rather than always a circle.
	Shape.ArenaScaleX = Stream.FRandRange(LeastArenaScale, MostArenaScale);
	Shape.ArenaScaleY = Stream.FRandRange(LeastArenaScale, MostArenaScale);

	// AN ARENA'S GRID IS SHORTER ON BOTH SIDES, issue #3020: `ArenaSideShare`
	// says why. AFTER EVERY DRAW ABOVE, so the stream is drawn exactly as it was
	// before the rule and every other layout's floor is unchanged for its seed.
	// The room and corridor sizes above were drawn from the full sides; an arena
	// reads neither.
	if (Request.Layout == ECataclysmFloorLayout::Arena)
	{
		if (Request.Width <= 0)
		{
			Shape.Width = FMath::RoundToInt(static_cast<float>(Shape.Width) * ArenaSideShare);
		}
		if (Request.Height <= 0)
		{
			Shape.Height = FMath::RoundToInt(static_cast<float>(Shape.Height) * ArenaSideShare);
		}
	}

	return Shape;
}

int32 FCataclysmFloorGenerator::SeedForFloor(int32 DungeonSeed, int32 FloorNumber)
{
	uint32 Mixed = static_cast<uint32>(DungeonSeed) * 0x9E3779B1u
		+ static_cast<uint32>(FloorNumber) * 0x85EBCA6Bu;
	Mixed ^= Mixed >> 16;
	Mixed *= 0x7FEB352Du;
	Mixed ^= Mixed >> 15;
	Mixed *= 0x846CA68Bu;
	Mixed ^= Mixed >> 16;
	return static_cast<int32>(Mixed & 0x7FFFFFFFu);
}

bool FCataclysmFloorGenerator::FindShortcutBetween(const FCataclysmFloorPlan& Plan, FIntPoint From, FIntPoint To,
												   const TSet<FIntPoint>& Avoid, FCataclysmFloorShortcut& Out)
{
	if (!Plan.IsFloor(From) || !Plan.IsFloor(To))
	{
		return false;
	}
	const TArray<int32> FromStart = CataclysmFloorDistancesFrom(Plan, From);
	const TArray<int32> FromEnd = CataclysmFloorDistancesFrom(Plan, To);
	const int32 Base = FromStart[Plan.IndexOf(To)];
	if (Base == INDEX_NONE)
	{
		return false;
	}

	// EVERY PAIR OF WALKABLE CELLS CLOSE ENOUGH TO JOIN, estimated from the two searches alone.
	TArray<FGenShortcutCandidate> Candidates;
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		if (Plan.Cells[Index] != ECataclysmFloorCell::Floor || FromStart[Index] == INDEX_NONE)
		{
			continue;
		}
		const FIntPoint A = Plan.CellAt(Index);
		for (int32 DY = -ShortcutMostLength; DY <= ShortcutMostLength; ++DY)
		{
			for (int32 DX = -ShortcutMostLength; DX <= ShortcutMostLength; ++DX)
			{
				const int32 Length = FMath::Abs(DX) + FMath::Abs(DY);
				const FIntPoint B = A + FIntPoint(DX, DY);
				if (Length < 3 || Length > ShortcutMostLength || !Plan.IsFloor(B))
				{
					continue;
				}
				const int32 Estimate = Base - (FromStart[Index] + Length + FromEnd[Plan.IndexOf(B)]);
				if (Estimate >= ShortcutLeastSaving)
				{
					Candidates.Add({A, B, Base, Estimate});
				}
			}
		}
	}
	GenSortShortcutCandidates(Candidates);
	for (int32 Index = 0; Index < Candidates.Num() && Index < ShortcutMostChecked; ++Index)
	{
		if (GenCheckShortcut(Plan, Candidates[Index].A, Candidates[Index].B, From, To, Base, Avoid, Out))
		{
			return true;
		}
	}
	return false;
}

TArray<FCataclysmFloorShortcut> FCataclysmFloorGenerator::FindShortcuts(const FCataclysmFloorPlan& Plan,
																		FRandomStream& Stream, int32 Most,
																		const TSet<FIntPoint>& Avoid, FIntPoint Near,
																		int32 NearCells)
{
	TArray<FCataclysmFloorShortcut> Found;
	TArray<FIntPoint> Walkable;
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		if (Plan.Cells[Index] == ECataclysmFloorCell::Floor)
		{
			Walkable.Add(Plan.CellAt(Index));
		}
	}
	if (Most <= 0 || Walkable.IsEmpty())
	{
		return Found;
	}

	// WHERE TO SEARCH FROM: near a cell when one is named, else cells drawn on the floor's own stream.
	TArray<FIntPoint> Sources;
	if (Plan.IsFloor(Near))
	{
		for (const FIntPoint& Cell : Walkable)
		{
			if (FMath::Abs(Cell.X - Near.X) + FMath::Abs(Cell.Y - Near.Y) <= NearCells)
			{
				Sources.Add(Cell);
			}
		}
	}
	else
	{
		for (int32 Index = 0; Index < ShortcutSources; ++Index)
		{
			Sources.AddUnique(Walkable[Stream.RandRange(0, Walkable.Num() - 1)]);
		}
	}

	TArray<FGenShortcutCandidate> Candidates;
	for (const FIntPoint& A : Sources)
	{
		const TArray<int32> FromA = CataclysmFloorDistancesFrom(Plan, A);
		for (int32 DY = -ShortcutMostLength; DY <= ShortcutMostLength; ++DY)
		{
			for (int32 DX = -ShortcutMostLength; DX <= ShortcutMostLength; ++DX)
			{
				const int32 Length = FMath::Abs(DX) + FMath::Abs(DY);
				const FIntPoint B = A + FIntPoint(DX, DY);
				if (Length < 3 || Length > ShortcutMostLength || !Plan.IsFloor(B))
				{
					continue;
				}
				const int32 Walk = FromA[Plan.IndexOf(B)];
				if (Walk != INDEX_NONE && Walk - Length >= ShortcutLeastSaving)
				{
					Candidates.Add({A, B, Walk, Walk - Length});
				}
			}
		}
	}
	GenSortShortcutCandidates(Candidates);

	TSet<FIntPoint> Used = Avoid;
	for (int32 Index = 0; Index < Candidates.Num() && Index < ShortcutMostChecked && Found.Num() < Most; ++Index)
	{
		FCataclysmFloorShortcut One;
		if (GenCheckShortcut(Plan, Candidates[Index].A, Candidates[Index].B, Candidates[Index].A, Candidates[Index].B,
							 Candidates[Index].Walk, Used, One))
		{
			Used.Append(One.NewCells);
			Found.Add(One);
		}
	}
	return Found;
}

void FCataclysmFloorGenerator::CarveShortcut(FCataclysmFloorPlan& Plan, const FCataclysmFloorShortcut& Shortcut)
{
	if (Shortcut.IsValid())
	{
		GenCarveConnection(Plan, Shortcut.A, Shortcut.B, ShortcutWidth);
	}
}

FCataclysmFloorSections FCataclysmFloorGenerator::FindSections(const FCataclysmFloorPlan& Plan,
	const TArray<FIntPoint>& MayClose)
{
	FCataclysmFloorSections Out;
	if (Plan.Layout != ECataclysmFloorLayout::Halls || !Plan.IsBuilt())
	{
		return Out;
	}

	const int32 Walkable = Plan.FloorCount();
	const int32 LeastArea = (Walkable + SectionLeastAreaOneIn - 1) / SectionLeastAreaOneIn;

	// THE MAY-CLOSE CELLS THAT ARE WALKABLE. One that is rock already is closed in both states and asks nothing.
	TArray<FIntPoint> Closable;
	for (const FIntPoint& Cell : MayClose)
	{
		if (Plan.IsFloor(Cell))
		{
			Closable.AddUnique(Cell);
		}
	}

	// THE ONE SEARCH: the fewest lines between the near part of the floor and the far part.
	FGenSectionSearch Search;
	Search.Plan = &Plan;
	GenSectionFindLines(Plan, Search);
	GenSectionMarkNearAndFar(Plan, Search);
	GenSectionWalk(Search, TArray<int32>());
	Out.Walks = Search.Walks;
	Out.bReachedTheWalkLimit = Search.bReachedTheLimit;

	// ONE COPY, CLOSED AND OPENED AGAIN FOR EVERY QUESTION, rather than a copy of the plan for each.
	FCataclysmFloorPlan Work = Plan;
	const int32 EntranceIndex = Plan.IndexOf(Plan.Entrance);
	const int32 ExitIndex = Plan.IndexOf(Plan.Exit);

	// ONE COLLECTION OF BOUNDARIES. THREE SECTIONS: one of the boundaries nearest one third with one of those nearest
	// two thirds.
	const TArray<FGenSectionBoundary> All = GenSectionBoundariesFound(Work, Search, LeastArea);
	TArray<FGenSectionBoundary> NearOneThird = All;
	TArray<FGenSectionBoundary> NearTwoThirds = All;
	GenSectionKeepNearest(NearOneThird, Walkable, 1, 3);
	GenSectionKeepNearest(NearTwoThirds, Walkable, 2, 3);

	const FGenSectionBoundary* BestFirst = nullptr;
	const FGenSectionBoundary* BestSecond = nullptr;
	int32 BestSmallest = 0;
	int32 BestClosed = 0;
	FIntPoint BestLowest(-1, -1);
	TArray<int32> BestNumbers;

	TArray<int32> AreaOf;
	TArray<int32> Sizes;
	for (const FGenSectionBoundary& Nearer : NearOneThird)
	{
		for (const FGenSectionBoundary& Further : NearTwoThirds)
		{
			TArray<FIntPoint> Closed = Nearer.Cells;
			for (const FIntPoint& Cell : Further.Cells)
			{
				Closed.AddUnique(Cell);
			}
			GenSectionAreasWithout(Work, Closed, AreaOf, Sizes);

			// EXACTLY THREE AREAS, EACH A TENTH OR MORE, THE ENTRANCE AND THE EXIT IN DIFFERENT ONES.
			if (Sizes.Num() != 3)
			{
				continue;
			}
			const int32 Smallest = FMath::Min3(Sizes[0], Sizes[1], Sizes[2]);
			if (Smallest < LeastArea)
			{
				continue;
			}
			const int32 EntranceArea = AreaOf[EntranceIndex];
			const int32 ExitArea = AreaOf[ExitIndex];
			if (EntranceArea == ExitArea)
			{
				continue;
			}

			// THE THREE AREAS LIE IN A ROW, ruled 2026-10-08. Each boundary alone already parts the entrance from the
			// exit, or it would not have been kept. One of them, alone, must leave the third area on the exit's side:
			// that one lies between sections 0 and 1. The other, alone, must leave it on the entrance's side. When
			// both leave it on the same side the third area is a pocket off one end, and no numbering of the two
			// boundaries could say "boundary 0 lies between sections 0 and 1": that pair is not a division.
			const int32 MiddleArea = 3 - EntranceArea - ExitArea;
			const int32 MiddleIndex = AreaOf.IndexOfByKey(MiddleArea);
			const bool bNearerHoldsItBack = Nearer.AreaOf[MiddleIndex] != Nearer.EntranceArea;
			const bool bFurtherHoldsItBack = Further.AreaOf[MiddleIndex] != Further.EntranceArea;
			if (bNearerHoldsItBack == bFurtherHoldsItBack)
			{
				continue;
			}

			// THE LARGEST SMALLEST AREA; then the fewer cells closed; then the lower lowest cell. A pair that ties on
			// all three loses to the one tried first.
			const FIntPoint Lowest = GenSectionLowestCell(Closed);
			const bool bBetter = !BestFirst
				|| Smallest > BestSmallest
				|| (Smallest == BestSmallest && Closed.Num() < BestClosed)
				|| (Smallest == BestSmallest && Closed.Num() == BestClosed && GenSectionCellIsLower(Lowest, BestLowest));
			if (!bBetter)
			{
				continue;
			}

			// AND IT HOLDS WITH THE MAY-CLOSE CELLS CLOSED, asked last because it labels the plan up to three times
			// more, and only of a pair that would otherwise be taken. With no such cells nothing is asked.
			const FGenSectionBoundary& LiesFirst = bNearerHoldsItBack ? Nearer : Further;
			const FGenSectionBoundary& LiesSecond = bNearerHoldsItBack ? Further : Nearer;
			TArray<int32> Numbers = GenSectionNumbers(AreaOf, EntranceArea, ExitArea, 3);
			if (!Closable.IsEmpty())
			{
				TArray<TArray<FIntPoint>> InOrder;
				InOrder.Add(LiesFirst.Cells);
				InOrder.Add(LiesSecond.Cells);
				if (!GenSectionHoldsWithCellsClosed(Work, InOrder, Closable, Numbers, LeastArea))
				{
					continue;
				}
			}
			BestFirst = &LiesFirst;
			BestSecond = &LiesSecond;
			BestSmallest = Smallest;
			BestClosed = Closed.Num();
			BestLowest = Lowest;
			BestNumbers = MoveTemp(Numbers);
		}
	}

	if (BestFirst && BestSecond)
	{
		Out.Boundaries.Add(BestFirst->Cells);
		Out.Boundaries.Add(BestSecond->Cells);
		Out.BoundaryLines.Add(BestFirst->Lines);
		Out.BoundaryLines.Add(BestSecond->Lines);
		Out.Section = MoveTemp(BestNumbers);
		return Out;
	}

	// TWO SECTIONS: the boundary of the same collection whose smaller side is largest; then the fewer cells closed;
	// then the lower lowest cell. A boundary that ties on all three loses to the one met first. It too must hold
	// with the may-close cells closed.
	const FGenSectionBoundary* Half = nullptr;
	for (const FGenSectionBoundary& One : All)
	{
		const int32 Smaller = FMath::Min(One.EntranceSide, One.ExitSide);
		const int32 HalfSmaller = Half ? FMath::Min(Half->EntranceSide, Half->ExitSide) : 0;
		const bool bBetter = !Half
			|| Smaller > HalfSmaller
			|| (Smaller == HalfSmaller && One.Cells.Num() < Half->Cells.Num())
			|| (Smaller == HalfSmaller && One.Cells.Num() == Half->Cells.Num()
				&& GenSectionCellIsLower(One.First, Half->First));
		if (!bBetter)
		{
			continue;
		}
		if (!Closable.IsEmpty())
		{
			TArray<TArray<FIntPoint>> InOrder;
			InOrder.Add(One.Cells);
			if (!GenSectionHoldsWithCellsClosed(
					Work, InOrder, Closable,
					GenSectionNumbers(One.AreaOf, One.EntranceArea, 1 - One.EntranceArea, 2), LeastArea))
			{
				continue;
			}
		}
		Half = &One;
	}
	if (Half)
	{
		Out.Boundaries.Add(Half->Cells);
		Out.BoundaryLines.Add(Half->Lines);
		Out.Section = GenSectionNumbers(Half->AreaOf, Half->EntranceArea, 1 - Half->EntranceArea, 2);
	}
	return Out;
}

FCataclysmFloorPlan FCataclysmFloorGenerator::CataclysmBossRoomPlan(int32 Seed)
{
	FCataclysmFloorPlan Plan;
	Plan.Reset(CataclysmBossRoomSide, CataclysmBossRoomSide);
	Plan.Layout = ECataclysmFloorLayout::CataclysmBossRoom;
	Plan.Seed = Seed;
	Plan.Attempts = 1;
	Plan.Shape.Width = CataclysmBossRoomSide;
	Plan.Shape.Height = CataclysmBossRoomSide;

	// EVERY CELL WHOSE CENTRE IS WITHIN THE RADIUS, measured from centre to centre and compared squared, so the room
	// is the same disc of cells on every compiler.
	const FIntPoint Centre(CataclysmBossRoomSide / 2, CataclysmBossRoomSide / 2);
	const int32 RadiusSquared = CataclysmBossRoomRadiusCells * CataclysmBossRoomRadiusCells;
	for (int32 Y = 0; Y < Plan.Height; ++Y)
	{
		for (int32 X = 0; X < Plan.Width; ++X)
		{
			const int32 DX = X - Centre.X;
			const int32 DY = Y - Centre.Y;
			if (DX * DX + DY * DY <= RadiusSquared)
			{
				Plan.Carve(FIntPoint(X, Y));
			}
		}
	}

	// THE FOUR PILLARS, on the axes, east, west, south and north, in that order.
	const FIntPoint PillarSteps[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};
	for (const FIntPoint& Step : PillarSteps)
	{
		const FIntPoint Pillar = Centre + Step * CataclysmBossRoomPillarCells;
		Plan.Fill(Pillar);
		Plan.PillarSpots.Add(Pillar);
	}

	// THE BOSS AND THE STAIRS ON THE CENTRE, AND THE PLAYER AT THE WEST EDGE on the centre row: the walkable cell
	// furthest along minus X, 20 m from the boss.
	Plan.Exit = Centre;
	Plan.Entrance = Centre - FIntPoint(CataclysmBossRoomRadiusCells, 0);
	return Plan;
}

FCataclysmFloorPlan FCataclysmFloorGenerator::CataclysmGraveyardPlan(int32 Seed)
{
	FCataclysmFloorPlan Plan;
	Plan.Reset(CataclysmGraveyardWidth, CataclysmGraveyardHeight);
	Plan.Layout = ECataclysmFloorLayout::CataclysmGraveyard;
	Plan.Seed = Seed;
	Plan.Attempts = 1;
	Plan.Shape.Width = CataclysmGraveyardWidth;
	Plan.Shape.Height = CataclysmGraveyardHeight;

	// EVERY CELL WITHIN THE REACH ALONG BOTH AXES: the rectangle of cells whose centres are at least 2 m inside the wall.
	const FIntPoint Centre(CataclysmGraveyardWidth / 2, CataclysmGraveyardHeight / 2);
	for (int32 Y = 0; Y < Plan.Height; ++Y)
	{
		for (int32 X = 0; X < Plan.Width; ++X)
		{
			if (FMath::Abs(X - Centre.X) <= CataclysmGraveyardReachCellsX
				&& FMath::Abs(Y - Centre.Y) <= CataclysmGraveyardReachCellsY)
			{
				Plan.Carve(FIntPoint(X, Y));
			}
		}
	}

	// THE BOSS AND THE STAIRS ON THE BIER, AND THE PLAYER AT THE GATE'S END on the centre row.
	Plan.Exit = Centre;
	Plan.Entrance = Centre - FIntPoint(CataclysmGraveyardReachCellsX, 0);
	return Plan;
}

bool FCataclysmFloorGenerator::IsInsideTheColosseumsWalkableEllipse(const FIntPoint& Offset)
{
	// IN WHOLE CENTIMETRES, SQUARED, so a centre exactly on the ellipse -- the two cells 16 m from the centre on Y are
	// -- is inside it without depending on how a float rounds: (X / A)^2 + (Y / B)^2 <= 1 is X^2 B^2 + Y^2 A^2 <= A^2 B^2.
	const int64 A = CataclysmColosseumWalkHalfLengthCm;
	const int64 B = CataclysmColosseumWalkHalfWidthCm;
	const int64 X = static_cast<int64>(Offset.X) * static_cast<int64>(CellSizeCm);
	const int64 Y = static_cast<int64>(Offset.Y) * static_cast<int64>(CellSizeCm);
	return X * X * B * B + Y * Y * A * A <= A * A * B * B;
}

FCataclysmFloorPlan FCataclysmFloorGenerator::CataclysmColosseumPlan(int32 Seed)
{
	FCataclysmFloorPlan Plan;
	Plan.Reset(CataclysmColosseumWidth, CataclysmColosseumHeight);
	Plan.Layout = ECataclysmFloorLayout::CataclysmColosseum;
	Plan.Seed = Seed;
	Plan.Attempts = 1;
	Plan.Shape.Width = CataclysmColosseumWidth;
	Plan.Shape.Height = CataclysmColosseumHeight;

	// EVERY CELL WHOSE CENTRE IS INSIDE THE WALKABLE ELLIPSE: 2 m inside the oval wall on each axis.
	const FIntPoint Centre(CataclysmColosseumWidth / 2, CataclysmColosseumHeight / 2);
	for (int32 Y = 0; Y < Plan.Height; ++Y)
	{
		for (int32 X = 0; X < Plan.Width; ++X)
		{
			if (IsInsideTheColosseumsWalkableEllipse(FIntPoint(X, Y) - Centre))
			{
				Plan.Carve(FIntPoint(X, Y));
			}
		}
	}

	// THE BOSS AND THE STAIRS ON THE CENTRE CELL, WHERE THE CENTRE STONE LIES, AND THE PLAYER BY THE WEST GREAT GATE.
	Plan.Exit = Centre;
	Plan.Entrance = Centre - FIntPoint(CataclysmColosseumReachCellsX, 0);
	return Plan;
}

FCataclysmFloorPlan FCataclysmFloorGenerator::CataclysmNexusRoomPlan(int32 Seed)
{
	FCataclysmFloorPlan Plan;
	Plan.Reset(CataclysmNexusRoomSide, CataclysmNexusRoomSide);
	Plan.Layout = ECataclysmFloorLayout::CataclysmNexusRoom;
	Plan.Seed = Seed;
	Plan.Attempts = 1;
	Plan.Shape.Width = CataclysmNexusRoomSide;
	Plan.Shape.Height = CataclysmNexusRoomSide;

	// EVERY CELL WHOSE CENTRE IS WITHIN THE RADIUS, compared squared, as the round boss room's are.
	const FIntPoint Centre(CataclysmNexusRoomSide / 2, CataclysmNexusRoomSide / 2);
	const int32 RadiusSquared = CataclysmNexusRoomRadiusCells * CataclysmNexusRoomRadiusCells;
	for (int32 Y = 0; Y < Plan.Height; ++Y)
	{
		for (int32 X = 0; X < Plan.Width; ++X)
		{
			const int32 DX = X - Centre.X;
			const int32 DY = Y - Centre.Y;
			if (DX * DX + DY * DY <= RadiusSquared)
			{
				Plan.Carve(FIntPoint(X, Y));
			}
		}
	}

	// THE BOSS AND THE STAIRS IN THE MIDDLE, AND THE PLAYER AT THE WEST EDGE on the centre row.
	Plan.Exit = Centre;
	Plan.Entrance = Centre - FIntPoint(CataclysmNexusRoomRadiusCells, 0);
	return Plan;
}

FCataclysmFloorPlan FCataclysmFloorGenerator::Generate(const FCataclysmFloorRequest& Request)
{
	const int32 Seed = SeedForFloor(Request.DungeonSeed, Request.FloorNumber);

	// THE CATACLYSM BOSS ROOM IS ONE ROOM AND IS NOT CARVED, so it skips everything below: the shape roll, the
	// re-rolls, the pruning and the placing of the ends. Issue #3037. A request's width and height do not change it.
	if (Request.Layout == ECataclysmFloorLayout::CataclysmBossRoom)
	{
		return CataclysmBossRoomPlan(Seed);
	}
	// AND THE DEATH CATACLYSM'S GRAVEYARD, FOR THE SAME REASON.
	if (Request.Layout == ECataclysmFloorLayout::CataclysmGraveyard)
	{
		return CataclysmGraveyardPlan(Seed);
	}
	// AND THE WAR CATACLYSM'S COLOSSEUM, FOR THE SAME REASON.
	if (Request.Layout == ECataclysmFloorLayout::CataclysmColosseum)
	{
		return CataclysmColosseumPlan(Seed);
	}
	// AND THE VOID CATACLYSM'S NEXUS ROOM, FOR THE SAME REASON.
	if (Request.Layout == ECataclysmFloorLayout::CataclysmNexusRoom)
	{
		return CataclysmNexusRoomPlan(Seed);
	}
	// AND THE VOID'S TOWN IS CARVED BY ITS OWN MAKER, which re-rolls for itself and takes its outline from the dungeon's
	// seed and the floor's number. A request's width and height do not change it.
	if (Request.Layout == ECataclysmFloorLayout::VoidTown)
	{
		FCataclysmFloorPlan Town;
		if (FCataclysmTownMaker::Make(Town, Request.DungeonSeed, Request.FloorNumber, Request.bBossRoom))
		{
			// WHAT STANDS ON ITS OPEN GROUND, so that whoever places a creature or a rule's object on this plan knows of it.
			const FCataclysmTownStanding Standing = FCataclysmTownStanding::Of(Town);
			Town.TakenCells = Standing.Groups;
			for (const FCataclysmTownSolid& Solid : Standing.Blocked)
			{
				if (Solid.Kind == ECataclysmTownCell::Column && Solid.bOnWalkedGround)
				{
					Town.ColumnFeetCm.Add(FVector2D(Solid.Foot.X, Solid.Foot.Y));
				}
			}
			Town.BarredCells = Standing.CellsWithoutRoomFor(Town, FCataclysmPlacedThingRoom::WidestCreatureRadiusCm);
		}
		return Town;
	}
	// AND WAR'S FIELD BY ITS OWN MAKER, whose size is the same on every seed.
	if (Request.Layout == ECataclysmFloorLayout::WarField)
	{
		if (Request.Siege == ECataclysmSiegePart::Commander)
		{
			return FCataclysmCommandersField::Generate(Request);
		}
		FCataclysmFloorPlan Field;
		if (FCataclysmFieldMaker::Make(Field, Request.DungeonSeed, Request.FloorNumber, Request.bBossRoom))
		{
			// WHAT STANDS ON IT, worked out here and nowhere else: the plan brings it to whoever places, draws or rolls something.
			Field.Field.Siege = Request.Siege;
			if (Request.Siege == ECataclysmSiegePart::Weapons)
			{
				// NO STAKES BEFORE A GAP. Each pit has one way in, and a row of them across it would shut the weapon in and the stairs with it. Cleared
				// before anything is set up, so that none is driven in there.
				for (const FIntRect& Pit : Field.Field.Pits)
				{
					for (int32 Aside = -1; Aside <= 1; ++Aside)
					{
						const FIntPoint Before = FCataclysmSiege::GateOf(Pit) + FIntPoint(0, Aside);
						if (Field.Contains(Before) && Field.Field.Cells[Field.IndexOf(Before)] == ECataclysmFieldCell::Stakes)
						{
							Field.Field.Cells[Field.IndexOf(Before)] = ECataclysmFieldCell::Mud;
							Field.Carve(Before);
						}
					}
				}
			}
			const TSharedRef<FCataclysmFieldStanding> Standing = MakeShared<FCataclysmFieldStanding>(FCataclysmFieldStanding::Of(Field, Request.Siege != ECataclysmSiegePart::None));
			if (Request.Siege == ECataclysmSiegePart::Weapons)
			{
				// THE PITS ARE OPENED ONCE EVERYTHING STANDS, so that the way, the groups and the roads are those of a field. They are taken:
				// nobody is placed in one and nothing rolls through.
				for (const FIntRect& Pit : Field.Field.Pits)
				{
					for (int32 Cell = 0; Cell < Pit.Area(); ++Cell)
					{
						const FIntPoint At = Pit.Min + FIntPoint(Cell % Pit.Width(), Cell / Pit.Width());
						Field.Carve(At);
						Standing->Taken.AddUnique(At);
					}
				}
			}
			Field.TakenCells = Standing->Taken;
			Field.BarredCells = Standing->CellsWithoutRoomFor(Field, FCataclysmPlacedThingRoom::WidestCreatureRadiusCm);
			if (Request.Siege == ECataclysmSiegePart::Weapons)
			{
				// AND THE CELL BEFORE EACH GAP: an altar, a portal or a coffin there would shut the weapon in, and the stairs wait for it.
				for (const FIntRect& Pit : Field.Field.Pits)
				{
					Field.BarredCells.AddUnique(FCataclysmSiege::GateOf(Pit));
				}
			}
			Field.FieldStands = Standing;
		}
		return Field;
	}
	// AND DEMONIC'S LAVA ISLANDS, whose outline comes from the dungeon's seed and the floor's number as a town's does.
	if (Request.Layout == ECataclysmFloorLayout::LavaIslands)
	{
		FCataclysmFloorPlan Islands;
		FCataclysmIslandMaker::Make(Islands, Request.DungeonSeed, Request.FloorNumber, Request.bBossRoom);
		Islands.Islands.bLastFloor = Request.bLastFloor;
		return Islands;
	}
	// AND DEATH'S VILLAGE IS NOT CARVED AT ALL: one of the baked floors, by the dungeon's seed and the floor's number. WITHOUT ONE
	// THAT CAN BE PLAYED THE FLOOR IS HALLS, so a dungeon is never left without a floor for a file that is missing.
	if (Request.Layout == ECataclysmFloorLayout::DeathVillage)
	{
		FCataclysmFloorPlan Village;
		if (FCataclysmVillageMaker::Make(Village, Request.DungeonSeed, Request.FloorNumber, Request.bBossRoom))
		{
			return Village;
		}
		FCataclysmFloorRequest Halls = Request;
		Halls.Layout = ECataclysmFloorLayout::Halls;
		return Generate(Halls);
	}

	FCataclysmFloorPlan Plan;

	for (int32 Attempt = 1; Attempt <= MaxAttempts; ++Attempt)
	{
		// A re-roll is as deterministic as the first try: its stream is derived
		// from the floor's own seed and the attempt number, so the whole sequence
		// is fixed by the seed.
		FRandomStream Stream(SeedForFloor(Seed, Attempt));

		// THE SHAPE IS ROLLED BEFORE ANYTHING IS CARVED, and a re-roll rolls a
		// new one. That matters: an attempt fails when the floor came out too
		// small, and trying the same shape again with a different arrangement is
		// a worse bet than trying a different shape.
		const FCataclysmFloorShape Shape = RollShape(Stream, Request);
		const int32 EnoughFloor =
			FMath::CeilToInt(MinOpenFraction * Shape.Width * Shape.Height);

		Plan.Reset(Shape.Width, Shape.Height);
		Plan.Layout = Request.Layout;
		TArray<FIntRect> Rooms;
		Plan.Seed = Seed;
		Plan.Attempts = Attempt;
		Plan.Shape = Shape;

		switch (Request.Layout)
		{
		case ECataclysmFloorLayout::Caverns:
			GenCarveCaverns(Plan, Stream, Shape);
			break;
		case ECataclysmFloorLayout::Arena:
			GenCarveArena(Plan, Stream, Shape);
			break;
		case ECataclysmFloorLayout::Halls:
		default:
			GenCarveHalls(Plan, Stream, Shape, Rooms);
			break;
		}

		// Every layout gets the same two guarantees, rather than each family
		// remembering to ask for them: the floor is one connected piece, and
		// nowhere on it is a cell the player can walk to and only walk back out
		// of. The arena's wobbled edge produced a couple of one-cell tips before
		// the pruning was moved here.
		GenKeepLargestRegion(Plan);
		GenPruneDeadEnds(Plan);

		// THE ENDS, AND THE BOSS ROOM. An arena keeps the two ends of its longest walk and gets no boss room: only a
		// Horde dungeon is carved as one, and it has no stairs. Issues #3036 and #3047.
		const bool bEnds = (Request.Layout == ECataclysmFloorLayout::Arena)
			? GenPlaceEndsFarApart(Plan)
			: GenPlaceEnds(Plan, Stream, Rooms, Request.bExitAlongTheWalk, Request.bBossRoom);

		// A CAVERN THAT IS NEARLY ALL OPEN IS NOT A CAVE. See `MostCavernOpenShare`.
		const bool bTooOpen = Request.Layout == ECataclysmFloorLayout::Caverns
			&& Plan.FloorCount() > MostCavernOpenShare * (Shape.Width - 2) * (Shape.Height - 2);

		if (bEnds && Plan.IsBuilt() && Plan.FloorCount() >= EnoughFloor && !bTooOpen)
		{
			return Plan;
		}
	}

	// Every attempt was too small, too open for a cavern, or produced nothing to stand on. The plan is
	// returned as it stands rather than faked, so the caller and the tests see
	// the truth: `IsBuilt` is false or `OpenFraction` is below MinOpenFraction,
	// and `Attempts` says the re-rolls were used up.
	return Plan;
}
