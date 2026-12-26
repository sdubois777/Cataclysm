// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmEnemyCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFieldGround.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Dungeon/CataclysmIslandAir.h"
#include "Dungeon/CataclysmIslandGround.h"
#include "Dungeon/CataclysmIslandPlan.h"
#include "Dungeon/CataclysmIslandTerrain.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "MeshUVChannelInfo.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "StaticMeshAttributes.h"
#include "Tests/CataclysmOpenGroundFixture.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Demonic's lava islands in plain grey (`docs/DECISIONS.md`, 2026-12-25): the plan over 1,000 seeds, what is put up from it,
 * who stands on it, the lava's edge, and the console line `Cataclysm.LavaIslands`.
 *
 * WHAT THESE CANNOT SAY. The harness draws nothing, so whether one sees where the ground ends is for the pictures of
 * `Cataclysm.IslandShots` and for the owner's walk. That creatures walk round the lava is asked where there is a navigation
 * mesh, in the editor module's `Cataclysm.LavaIslands.` test. That a walk saved on islands is loaded on them is asked beside
 * the town, `Cataclysm.VoidTown.ASavedTownIsLoadedAsATownAndAnOlderFileHasNone`.
 */
namespace CataclysmLavaIslandsTest
{
	using namespace CataclysmOpenGroundFixture;

	FCataclysmFloorPlan IslandsOf(int32 Seed, int32 FloorNumber = 1, bool bBossRoom = false)
	{
		return Made(ECataclysmFloorLayout::LavaIslands, Seed, FloorNumber, bBossRoom);
	}

	/** How many cells of a rectangle are of a kind. */
	int32 CellsOfKind(const FCataclysmFloorPlan& Plan, const FIntRect& Rect, ECataclysmIslandCell Kind)
	{
		int32 Found = 0;
		for (int32 Y = Rect.Min.Y; Y < Rect.Max.Y; ++Y)
		{
			for (int32 X = Rect.Min.X; X < Rect.Max.X; ++X)
			{
				const int32 Index = Plan.IndexOf(FIntPoint(X, Y));
				Found += Index != INDEX_NONE && Plan.Islands.Cells[Index] == Kind ? 1 : 0;
			}
		}
		return Found;
	}

	/** How many things of a kind stand on one island, or on every other when `bElsewhere`. */
	int32 ThingsOfKind(const FCataclysmFloorPlan& Plan, ECataclysmIslandCell Kind, int32 Island, bool bElsewhere)
	{
		return Plan.Islands.Things.FilterByPredicate([&](const FCataclysmIslandThing& Thing)
		{
			return Thing.Kind == Kind && (Plan.Islands.IslandOf[Plan.IndexOf(Thing.Cells.Min)] == Island) != bElsewhere;
		}).Num();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsPlanTest,
	"Cataclysm.LavaIslands.AThousandSeedsGiveIslandsThatKeepEveryRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The rules of the plan over 1,000 seeds, on a dungeon's first five floors, one floor in four with a boss room: every walked
 * cell reached from the arrival, no passage under two cells, 850 to 1,050 cells, 50 to 80 of them to the stairs, a grid no
 * creature is too short-sighted for. LAVA WITHIN 8 M OF THREE WALKED CELLS IN FOUR, and a pool of it within an island. Seven
 * to nine islands, the largest two and a half times the smallest or more, of three that follow each other never all in a line,
 * roads of 8 or 12 m by 12 to 32, more roads than a tree needs, two short cuts or more over 8 or 12 m of lava that save 80 m
 * of walking, and nowhere less than 8 m between two islands. The yard with its furnace on one island and not the first, burnt houses on the first alone, on three floors,
 * one at least and fewer each. THE BOSS'S ROOM IS ITS ISLAND: of the box round it no cell of another island counts, and every cell of
 * its own and every road's does. Nothing high stands with walked ground straight behind it. Prints "ISLANDS".
 */
bool FCataclysmLavaIslandsPlanTest::RunTest(const FString&)
{
	using namespace CataclysmLavaIslandsTest;
	using Maker = FCataclysmIslandMaker;
	using ECell = ECataclysmIslandCell;

	constexpr int32 Seeds = 1000;
	TArray<int32> Cells;
	TArray<int32> Walks;
	int32 Outlines[static_cast<int32>(ECataclysmIslandOutline::Count)] = {};
	int32 HousesOnFloor[6] = {};
	int32 IslandsOnAFloor[10] = {};
	int32 Most = 0;
	int32 BoxesWithANeighbour = 0;
	TArray<int32> InSight;
	for (int32 Seed = 1; Seed <= Seeds; ++Seed)
	{
		const int32 Floor = 1 + Seed % 5;
		const FCataclysmFloorPlan Plan = IslandsOf(Seed, Floor, Seed % 4 == 0);
		const FCataclysmIslandPlan& Islands = Plan.Islands;
		const FString Which = FString::Printf(TEXT("islands %d, floor %d"), Seed, Floor);
		if (!TestTrue(Which + TEXT(" are made"), Plan.IsBuilt() && Islands.Cells.Num() == Plan.Cells.Num()))
		{
			return false;
		}
		const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
		int32 Unreached = 0;
		int32 NotAsTold = 0;
		int32 TooNear = 0;
		int32 Longest = 0;
		int32 NearLava = 0;
		TSet<int32> WithRoom;
		TArray<int32> Land;
		Land.Init(0, Islands.Islands.Num());
		int32 OfANeighbour = 0;
		int32 WrongInTheRoom = 0;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (Plan.HasBossRoom() && Plan.IsFloor(Cell))
			{
				const bool bInTheBox = Plan.BossRoom.Contains(Cell);
				const int32 Island = Islands.IslandOf[Index];
				const bool bANeighbours = Island != INDEX_NONE && Island != Islands.Islands.Num() - 1;
				OfANeighbour += bInTheBox && bANeighbours ? 1 : 0;
				WrongInTheRoom += Plan.IsInBossRoom(Cell) != (bInTheBox && !bANeighbours) ? 1 : 0;
				WrongInTheRoom += bANeighbours && Plan.IsInBossRoomOrItsWall(Cell) ? 1 : 0;
			}
			NotAsTold += Plan.IsFloor(Cell) == FCataclysmIslandPlan::IsOpen(Islands.Cells[Index]) ? 0 : 1;
			Longest = FMath::Max(Longest, Distance[Index]);
			Unreached += Plan.IsFloor(Cell) && Distance[Index] == INDEX_NONE ? 1 : 0;
			if (Plan.IsFloor(Cell))
			{
				bool bNear = false;
				for (int32 Y = -2; Y <= 2; ++Y)
				{
					for (int32 X = -2; X <= 2; ++X)
					{
						bNear |= X * X + Y * Y <= 4 && Deep(Plan, Cell + FIntPoint(X, Y));
					}
				}
				NearLava += bNear ? 1 : 0;
			}
			if (Islands.IslandOf[Index] == INDEX_NONE)
			{
				continue;
			}
			++Land[Islands.IslandOf[Index]];
			if (HasRoomForAFight(Plan, Cell))
			{
				WithRoom.Add(Islands.IslandOf[Index]);
			}
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(0, 1)})
			{
				for (int32 Far = 1; Far <= Maker::LeastGap; ++Far)
				{
					const int32 There = Plan.IndexOf(Cell + Step * Far);
					TooNear += There != INDEX_NONE && Islands.IslandOf[There] != INDEX_NONE
							&& Islands.IslandOf[There] != Islands.IslandOf[Index] ? 1 : 0;
				}
			}
		}
		const int32 Walk = Distance[Plan.IndexOf(Plan.Exit)];
		TestEqual(Which + TEXT(": walked cells not reached from the arrival"), Unreached, 0);
		TestEqual(Which + TEXT(": **cells of another island that count as the boss's room, or its own that do not**"), WrongInTheRoom, 0);
		BoxesWithANeighbour += OfANeighbour > 0 ? 1 : 0;
		TestEqual(Which + TEXT(": places cut off by a passage under two cells"), TwoWideCutOff(Plan), 0);
		TestEqual(Which + TEXT(": cells walked on that the islands say are not, or the other way"), NotAsTold, 0);
		TestEqual(Which + TEXT(": cells of two islands less than 8 m apart"), TooNear, 0);
		TestTrue(Which + FString::Printf(TEXT(": 850 to 1,050 walked cells (%d)"), Plan.FloorCount()),
				 Plan.FloorCount() >= 850 && Plan.FloorCount() <= 1050);
		TestTrue(Which + FString::Printf(TEXT(": 200 to 320 m to the stairs (%d cells)"), Walk), Walk >= 50 && Walk <= 80);
		TestTrue(Which + TEXT(": the stairs seven tenths of the longest walk away or more"), Walk * 10 >= Longest * 7);
		TestTrue(Which + TEXT(": no longer than a creature sees, 300 m from corner to corner"),
				 Plan.Width * Plan.Width + Plan.Height * Plan.Height <= 75 * 75);

		// LAVA IN SIGHT, round the islands and within them.
		TestTrue(Which + FString::Printf(TEXT(": lava within 8 m of three walked cells in four (%d of %d)"), NearLava, Plan.FloorCount()),
				 NearLava * 4 >= Plan.FloorCount() * 3);
		TArray<int32> Sea;
		Sea.Add(0);
		TSet<int32> Seen;
		Seen.Add(0);
		for (int32 Read = 0; Read < Sea.Num(); ++Read)
		{
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				const int32 There = Plan.IndexOf(Plan.CellAt(Sea[Read]) + Step);
				if (There != INDEX_NONE && !Seen.Contains(There)
					&& (Islands.Cells[There] == ECell::Lava || Islands.Cells[There] == ECell::Road))
				{
					Seen.Add(There);
					Sea.Add(There);
				}
			}
		}
		int32 InPools = 0;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			InPools += Islands.Cells[Index] == ECell::Lava && !Seen.Contains(Index) ? 1 : 0;
		}
		TestTrue(Which + FString::Printf(TEXT(": a pool of four cells or more within an island (%d)"), InPools), InPools >= 4);

		// THE ISLANDS AND THEIR ROADS.
		TestTrue(Which + FString::Printf(TEXT(": seven to nine islands (%d)"), Islands.Islands.Num()),
				 Islands.Islands.Num() >= Maker::LeastIslands && Islands.Islands.Num() <= Maker::MostIslands);
		TestTrue(Which + FString::Printf(TEXT(": the largest two and a half times the smallest or more (%d and %d cells)"),
										 FMath::Max(Land), FMath::Min(Land)),
				 FMath::Max(Land) * 2 >= FMath::Min(Land) * 5);
		TestEqual(Which + TEXT(": every one with room for a fight"), WithRoom.Num(), Islands.Islands.Num());
		int32 WrongSize = 0;
		for (const FIntRect& Island : Islands.Islands)
		{
			// WITH WHAT JUTS OUT toward a short cut at each end.
			WrongSize += FMath::Min(Island.Width(), Island.Height()) < Maker::LeastSide
					|| FMath::Max(Island.Width(), Island.Height()) > Maker::MostSide + 2 * Maker::MostSpur ? 1 : 0;
		}
		TestEqual(Which + TEXT(": islands too small or too large"), WrongSize, 0);
		TestTrue(Which + TEXT(": the arrival on the first and the stairs on the last"),
				 Islands.IslandOf[Plan.IndexOf(Plan.Entrance)] == 0
					 && Islands.IslandOf[Plan.IndexOf(Plan.Exit)] == Islands.Islands.Num() - 1);
		// A TREE HAS ONE ROAD FEWER THAN ISLANDS, and everything is reached, so one more closes a ring.
		TestTrue(Which + FString::Printf(TEXT(": a ring (%d roads)"), Islands.Roads.Num()),
				 Islands.Roads.Num() >= Islands.Islands.Num());
		int32 WrongRoad = 0;
		int32 RoadCells = 0;
		for (const FCataclysmIslandRoad& Road : Islands.Roads)
		{
			const int32 Wide = FMath::Min(Road.Cells.Width(), Road.Cells.Height());
			const int32 Long = FMath::Max(Road.Cells.Width(), Road.Cells.Height());
			const int32 OnRoad = CellsOfKind(Plan, Road.Cells, ECell::Road);
			RoadCells += OnRoad;
			WrongRoad += Wide < 2 || Wide > 3 || Long < 3 || Long > 8 || OnRoad < Wide * 2 ? 1 : 0;
		}
		TestEqual(Which + TEXT(": roads of another size"), WrongRoad, 0);
		// OFF THE GRID: two roads that meet on an island join three whose middles lie 12 m off one line or more.
		int32 InALine = 0;
		for (int32 First = 0; First < Islands.Roads.Num(); ++First)
		{
			for (int32 Second = First + 1; Second < Islands.Roads.Num(); ++Second)
			{
				TSet<int32> Three = {Islands.Roads[First].From, Islands.Roads[First].To, Islands.Roads[Second].From,
									 Islands.Roads[Second].To};
				if (Three.Num() != 3)
				{
					continue;
				}
				FIntRect Middles(MAX_int32, MAX_int32, MIN_int32, MIN_int32);
				for (const int32 Each : Three)
				{
					const FIntPoint Middle = Islands.Islands[Each].Min + Islands.Islands[Each].Max;
					Middles.Min = FIntPoint(FMath::Min(Middles.Min.X, Middle.X), FMath::Min(Middles.Min.Y, Middle.Y));
					Middles.Max = FIntPoint(FMath::Max(Middles.Max.X, Middle.X), FMath::Max(Middles.Max.Y, Middle.Y));
				}
				InALine += FMath::Min(Middles.Width(), Middles.Height()) < 2 * Maker::LeastOffTheLine ? 1 : 0;
			}
		}
		TestEqual(Which + TEXT(": three islands in a line"), InALine, 0);
		TestEqual(Which + TEXT(": road cells that belong to no road"),
				  CellsOfKind(Plan, FIntRect(0, 0, Plan.Width, Plan.Height), ECell::Road), RoadCells);

		// THE SHORT CUTS, WALKED AGAIN.
		TestTrue(Which + TEXT(": two short cuts or more"), Islands.ShortCuts.Num() >= 2);
		int32 WrongCut = 0;
		for (const FCataclysmIslandShortCut& Cut : Islands.ShortCuts)
		{
			const FIntPoint Way = Cut.There - Cut.Here;
			const int32 Over = FMath::Abs(Way.X) + FMath::Abs(Way.Y) - 1;
			const FIntPoint Step(FMath::Sign(Way.X), FMath::Sign(Way.Y));
			bool bRight = (Way.X == 0 || Way.Y == 0) && (Over == 2 || Over == 3) && Plan.IsFloor(Cut.Here) && Plan.IsFloor(Cut.There)
				&& CataclysmFloorDistancesFrom(Plan, Cut.Here)[Plan.IndexOf(Cut.There)] >= Maker::LeastStepsRound;
			for (int32 Each = 1; Each <= Over; ++Each)
			{
				bRight &= Deep(Plan, Cut.Here + Step * Each);
			}
			WrongCut += bRight ? 0 : 1;
		}
		TestEqual(Which + TEXT(": short cuts that are none"), WrongCut, 0);

		// WHAT STANDS ON THEM.
		TestTrue(Which + TEXT(": the yard is not on the first island"), Islands.Yard > 0 && Islands.Yard < Islands.Islands.Num());
		TestEqual(Which + TEXT(": the furnace stands in the yard"), ThingsOfKind(Plan, ECell::Furnace, Islands.Yard, false), 1);
		TestTrue(Which + TEXT(": with a cage and an anvil"),
				 ThingsOfKind(Plan, ECell::Cage, Islands.Yard, false) > 0 && ThingsOfKind(Plan, ECell::Anvil, Islands.Yard, false) == 1);
		TestEqual(Which + TEXT(": and none of them elsewhere"), ThingsOfKind(Plan, ECell::Furnace, Islands.Yard, true)
				  + ThingsOfKind(Plan, ECell::Cage, Islands.Yard, true) + ThingsOfKind(Plan, ECell::Anvil, Islands.Yard, true), 0);
		TestEqual(Which + TEXT(": burnt houses off the first island"), ThingsOfKind(Plan, ECell::House, 0, true), 0);
		const int32 Houses = ThingsOfKind(Plan, ECell::House, 0, false);
		TestTrue(Which + TEXT(": one to three burnt houses, one fewer on each floor"),
				 Houses <= FMath::Max(0, 4 - Floor) && (Houses > 0 || Floor > 3));
		HousesOnFloor[Floor] += Houses;
		int32 HighBefore = 0;
		int32 WrongUnder = 0;
		int32 Solid = 0;
		for (const FCataclysmIslandThing& Thing : Islands.Things)
		{
			HighBefore += !FCataclysmIslandPlan::IsLow(Thing.Kind) && ACataclysmOpenGround::HidesWalkedGround(Plan, Thing.Cells) ? 1 : 0;
			WrongUnder += CellsOfKind(Plan, Thing.Cells, Thing.Kind) == Thing.Cells.Area() ? 0 : 1;
			Solid += Thing.Cells.Area();
		}
		TestEqual(Which + TEXT(": high things with walked ground straight behind them"), HighBefore, 0);
		TestEqual(Which + TEXT(": things whose cells are something else"), WrongUnder, 0);
		TestEqual(Which + TEXT(": every solid cell belongs to a thing"), Solid,
				  Plan.Cells.Num() - Plan.FloorCount() - CellsOfKind(Plan, FIntRect(0, 0, Plan.Width, Plan.Height), ECell::Lava));
		Cells.Add(Plan.FloorCount());
		Walks.Add(Walk * 4);
		InSight.Add(NearLava * 100 / Plan.FloorCount());
		++IslandsOnAFloor[FMath::Clamp(Islands.Islands.Num(), 0, 9)];
		++Outlines[static_cast<int32>(Islands.Outline)];
		Most = FMath::Max(Most, Plan.Attempts);
		if (HasAnyErrors())
		{
			return false;
		}
	}
	Cells.Sort();
	Walks.Sort();
	InSight.Sort();
	AddInfo(FString::Printf(TEXT("ISLANDS: %d seeds; walked cells %d, middle %d, %d; to the stairs %d m, middle %d, %d; at most %d "
								 "tries; chain %d, ring %d, star %d, rows %d; houses on floors 1 to 5: %d %d %d %d %d; lava "
								 "within 8 m of %d in 100, middle %d; floors of 7, 8 and 9 islands: %d %d %d; of %d boxes round a boss's island %d held "
								 "ground of another"),
							Seeds, Cells[0], Cells[Seeds / 2], Cells.Last(), Walks[0], Walks[Seeds / 2], Walks.Last(), Most,
							Outlines[0], Outlines[1], Outlines[2], Outlines[3], HousesOnFloor[1], HousesOnFloor[2],
							HousesOnFloor[3], HousesOnFloor[4], HousesOnFloor[5], InSight[0], InSight[Seeds / 2],
							IslandsOnAFloor[7], IslandsOnAFloor[8], IslandsOnAFloor[9], Seeds / 4, BoxesWithANeighbour));
	TestTrue(TEXT("CONTROL: some of those boxes do hold ground of another island"), BoxesWithANeighbour > 0);
	TestTrue(TEXT("the middle of all ways to the stairs is 250 to 280 m"), Walks[Seeds / 2] >= 250 && Walks[Seeds / 2] <= 280);
	TestTrue(TEXT("the player's own land shows on the first floors, less on each"),
			 HousesOnFloor[1] > HousesOnFloor[2] && HousesOnFloor[2] > HousesOnFloor[3] && HousesOnFloor[3] > 0);
	TestEqual(TEXT("and is gone after them"), HousesOnFloor[4] + HousesOnFloor[5], 0);
	for (const int32 Seen : Outlines)
	{
		TestTrue(TEXT("every outline is used on a tenth of the floors or more"), Seen >= Seeds / 10);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsOutlineTest,
	"Cataclysm.LavaIslands.NoTwoFloorsInARowHaveOneOutlineAndASeedGivesTheSameFloorAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Sixty floors of twenty dungeons: never the same outline twice in a row, and all four in each. And a floor made twice is one. */
bool FCataclysmLavaIslandsOutlineTest::RunTest(const FString&)
{
	using namespace CataclysmLavaIslandsTest;

	int32 Twice = 0;
	for (int32 Dungeon = 1; Dungeon <= 20; ++Dungeon)
	{
		TSet<ECataclysmIslandOutline> Seen;
		for (int32 Floor = 1; Floor <= 60; ++Floor)
		{
			const ECataclysmIslandOutline Here = FCataclysmIslandMaker::OutlineOf(Dungeon, Floor);
			Twice += Floor > 1 && Here == FCataclysmIslandMaker::OutlineOf(Dungeon, Floor - 1) ? 1 : 0;
			Seen.Add(Here);
		}
		TestEqual(TEXT("all four outlines occur in a dungeon"), Seen.Num(), 4);
	}
	TestEqual(TEXT("**floors with the outline of the floor before**"), Twice, 0);
	for (int32 Floor = 1; Floor <= 8; ++Floor)
	{
		const FCataclysmFloorPlan First = IslandsOf(5, Floor);
		const FCataclysmFloorPlan Second = IslandsOf(5, Floor);
		TestTrue(TEXT("**the same seed and floor give the same islands**"),
				 First.Islands.Cells == Second.Islands.Cells && First.Entrance == Second.Entrance && First.Exit == Second.Exit);
		TestTrue(TEXT("with the outline that was named"), First.Islands.Outline == FCataclysmIslandMaker::OutlineOf(5, Floor));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsGroupsTest,
	"Cataclysm.LavaIslands.LargeGroupsStandWhereThereIsRoomAndNoCreatureOnARoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Sixty floors with Demonic's own creatures, the last island kept for a boss: none on a road, none off the ground, every
 * group of more than four round a free circle of 12 m, and each floor holds three quarters of its number or more. SMALLER ONES
 * STAND NEAR THE SHORE TOO, about a third of all: a floor of Demonic asks for more than sixty groups, and the places with a
 * free circle are used up before that. It is the town's rule. Prints "ISLAND GROUPS".
 */
bool FCataclysmLavaIslandsGroupsTest::RunTest(const FString&)
{
	using namespace CataclysmLavaIslandsTest;

	FCataclysmFloorBrief Brief;
	Brief.Cataclysm = ECataclysmType::Demonic;
	int32 Groups = 0;
	int32 WithNoRoom = 0;
	int32 Large = 0;
	int32 LargeWithNoRoom = 0;
	int32 OffTheGround = 0;
	int32 OnARoad = 0;
	int32 Wanted = 0;
	int32 Placed = 0;
	float Worst = 1.0f;
	for (int32 Seed = 1; Seed <= 60; ++Seed)
	{
		const FCataclysmFloorPlan Plan = IslandsOf(Seed, 1, /*bBossRoom=*/true);
		const FCataclysmFloorPopulation People = FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief);
		TArray<int32> InGroup;
		InGroup.SetNumZeroed(People.PackSites.Num());
		for (const FCataclysmEnemyPlacement& Enemy : People.Enemies)
		{
			if (InGroup.IsValidIndex(Enemy.Pack))
			{
				++InGroup[Enemy.Pack];
			}
			OffTheGround += Plan.IsFloor(Enemy.Cell) ? 0 : 1;
			OnARoad += Plan.Islands.Cells[Plan.IndexOf(Enemy.Cell)] == ECataclysmIslandCell::Road ? 1 : 0;
		}
		for (int32 Group = 0; Group < InGroup.Num(); ++Group)
		{
			const bool bHasRoom = HasRoomForAFight(Plan, People.PackSites[Group]);
			++Groups;
			WithNoRoom += bHasRoom ? 0 : 1;
			Large += InGroup[Group] > 4 ? 1 : 0;
			LargeWithNoRoom += InGroup[Group] > 4 && !bHasRoom ? 1 : 0;
		}
		Wanted += People.Wanted;
		Placed += People.Enemies.Num();
		Worst = FMath::Min(Worst, static_cast<float>(People.Enemies.Num()) / FMath::Max(1, People.Wanted));
	}
	AddInfo(FString::Printf(TEXT("ISLAND GROUPS: 60 floors, %d groups, %d with no free circle, %d of more than four; wanted %d, placed %d, the emptiest "
								 "%.2f of its number"),
							Groups, WithNoRoom, Large, Wanted, Placed, Worst));
	TestTrue(TEXT("set-up: groups were placed"), Groups > 0);
	TestEqual(TEXT("**creatures on ground nobody walks on**"), OffTheGround, 0);
	TestEqual(TEXT("**creatures on a road**"), OnARoad, 0);
	TestTrue(TEXT("CONTROL: groups of more than four were placed"), Large > 60);
	TestEqual(TEXT("**groups of more than four where there is no free circle of 12 m**"), LargeWithNoRoom, 0);
	TestTrue(TEXT("and more than half of all groups have one"), WithNoRoom * 2 < Groups);
	TestTrue(TEXT("**the emptiest holds three quarters of its number**"), Worst >= 0.75f);
	// Creatures that find no place for a group of their own join one that has room. Before they did, these floors held 0.955 of their number, and 0.985 since.
	TestTrue(TEXT("**all floors together hold 97 in a hundred of their number, since those without a place join a group**"), Placed >= FMath::CeilToInt(0.97f * Wanted));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsPiecesTest,
	"Cataclysm.LavaIslands.TheirPiecesStandOnlyOnAFloorOfIslands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A floor actor built as islands of each outline, then as a field and as Halls. The islands' actor is there for the islands,
 * the same one; the field takes its place with its own; the Halls have none. Plates lie on every cell of an iron road, a rail
 * along each of its sides over the lava, one plate of lava under all of it, ground or dressed blocks on every other cell. No solid
 * thing stands on a walked cell, and none with walked ground straight behind it is high; nor does any of the far-off ones stand there. Prints "ISLAND PIECES".
 */
bool FCataclysmLavaIslandsPiecesTest::RunTest(const FString&)
{
	using namespace CataclysmLavaIslandsTest;
	using EPiece = ECataclysmIslandPiece;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmDungeonFloor* Floor = World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a floor"), Floor))
	{
		return false;
	}
	TSet<ECataclysmIslandOutline> Seen;
	const ACataclysmOpenGround* Before = nullptr;
	int32 HornsOnAll = 0;
	for (int32 Seed = 1; Seed <= 40 && Seen.Num() < 4; ++Seed)
	{
		const FCataclysmFloorPlan Plan = IslandsOf(Seed);
		if (Seen.Contains(Plan.Islands.Outline))
		{
			continue;
		}
		Seen.Add(Plan.Islands.Outline);
		const ACataclysmIslandGround* Pieces = Floor->Build(Plan) ? Cast<ACataclysmIslandGround>(Floor->OpenGround()) : nullptr;
		if (!TestNotNull(TEXT("islands are built with their own pieces"), Pieces))
		{
			return false;
		}
		TestTrue(TEXT("a following floor keeps the actor and its models"), Before == nullptr || Pieces == Before);
		Before = Pieces;
		FCataclysmFloorPlan AsHalls = Plan;
		AsHalls.Layout = ECataclysmFloorLayout::Halls;
		TestEqual(TEXT("**the edge has a piece for every side and corner where walked ground ends**"),
				  Pieces->Edge->GetInstanceCount(), ACataclysmDungeonFloor::WallPiecesFor(AsHalls));

		int32 OpenSides = 0;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				OpenSides += Plan.IsFloor(Cell) && Deep(Plan, Cell + Step) ? 1 : 0;
			}
		}
		int32 IronCells = 0;
		for (const FCataclysmIslandRoad& Road : Plan.Islands.Roads)
		{
			IronCells += Road.bIron ? CellsOfKind(Plan, Road.Cells, ECataclysmIslandCell::Road) : 0;
		}
		TestTrue(TEXT("set-up: there are open sides"), OpenSides > 200);
		TestEqual(TEXT("**plates on every cell of an iron road**"), Pieces->PieceCount(EPiece::Plate), IronCells);

		// WHERE A STONE ROAD STOPS lies what has broken off it: one piece for each side of its cells that no road goes on from.
		int32 RoadStops = 0;
		for (const FCataclysmIslandRoad& Road : Plan.Islands.Roads)
		{
			for (int32 Index = 0; !Road.bIron && Index < Plan.Islands.Cells.Num(); ++Index)
			{
				const FIntPoint Cell = Plan.CellAt(Index);
				if (!Road.Cells.Contains(Cell) || Plan.Islands.Cells[Index] != ECataclysmIslandCell::Road)
				{
					continue;
				}
				for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
				{
					const int32 Next = Plan.IndexOf(Cell + Step);
					RoadStops += Next == INDEX_NONE || Plan.Islands.Cells[Next] != ECataclysmIslandCell::Road ? 1 : 0;
				}
			}
		}
		TestEqual(TEXT("**broken slabs along every side of a stone road where it stops**"), Pieces->PieceCount(EPiece::RoadShard), RoadStops);
		// NO HOLE IN WHAT ONE WALKS ON: each cell has its ground or its road's stones, and what the lava reaches of a road of iron has a rail.
		int32 StoneCells = 0;
		int32 GroundCells = 0;
		int32 IronSides = 0;
		for (int32 Index = 0; Index < Plan.Islands.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			const ECataclysmIslandCell Is = Plan.Islands.Cells[Index];
			const bool bIron = Is == ECataclysmIslandCell::Road
				&& Plan.Islands.Roads.ContainsByPredicate([&Cell](const FCataclysmIslandRoad& Road) { return Road.bIron && Road.Cells.Contains(Cell); });
			StoneCells += Is == ECataclysmIslandCell::Road && !bIron ? 1 : 0;
			GroundCells += Is != ECataclysmIslandCell::Road && Is != ECataclysmIslandCell::Lava ? 1 : 0;
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				const int32 Next = Plan.IndexOf(Cell + Step);
				IronSides += bIron && (Next == INDEX_NONE || Plan.Islands.Cells[Next] == ECataclysmIslandCell::Lava) ? 1 : 0;
			}
		}
		TestEqual(TEXT("**a piece of ground on every cell that is no road**"), Pieces->PieceCount(EPiece::Ground), GroundCells);
		TestEqual(TEXT("**dressed blocks on every cell of a stone road**"), Pieces->PieceCount(EPiece::RoadStone), StoneCells);
		TestEqual(TEXT("**a rail along every side of an iron road where the lava is**"), Pieces->PieceCount(EPiece::Rail), IronSides);
		int32 EmptyParts = 0;
		for (const UStaticMeshComponent* Part : Pieces->Shores)
		{
			EmptyParts += !Part || !Part->GetStaticMesh() || Part->GetStaticMesh()->GetNumTriangles(0) == 0 || Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision ? 1 : 0;
		}
		TestTrue(TEXT("the land that nobody walks on is there, in parts"), Pieces->Shores.Num() > 1);
		TestEqual(TEXT("parts of it that are empty or stop somebody"), EmptyParts, 0);
		TestEqual(TEXT("one plate of lava"), Pieces->PieceCount(EPiece::Lava), 1);
		TestEqual(TEXT("one furnace"), Pieces->PieceCount(EPiece::Furnace), 1);
		const auto Planned = [&Plan](ECataclysmIslandCell Kind)
		{
			int32 Many = 0;
			for (const FCataclysmIslandThing& Thing : Plan.Islands.Things)
			{
				Many += Thing.Kind == Kind ? 1 : 0;
			}
			return Many;
		};
		TestEqual(TEXT("three cages for every row of them"), Pieces->PieceCount(EPiece::Cage), ACataclysmIslandGround::WholeCages * Planned(ECataclysmIslandCell::Cage));
		// HOUSES, CRAGS AND TREES stand where the plan says. OTHERS stand far off in the land, and nobody walks straight behind one, as the camera looks.
		TMap<EPiece, int32> AsPlanned;
		int32 FarOff = 0;
		int32 FarOffInTheWay = 0;
		TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(Pieces);
		for (const EPiece Kind : {EPiece::House, EPiece::Crag, EPiece::Tree})
		{
			const FString Name = FString::Printf(TEXT("Piece_%d_"), static_cast<int32>(Kind));
			for (const UInstancedStaticMeshComponent* Each : Parts)
			{
				for (int32 Index = 0; Each->GetName().StartsWith(Name) && Index < Each->GetInstanceCount(); ++Index)
				{
					FTransform Stands;
					Each->GetInstanceTransform(Index, Stands, /*bWorldSpace=*/true);
					const int32 On = Plan.IndexOf(Floor->CellOfWorld(Stands.GetLocation()));
					if (On != INDEX_NONE && Plan.Islands.Cells[On] != ECataclysmIslandCell::Lava)
					{
						++AsPlanned.FindOrAdd(Kind);
						continue;
					}
					++FarOff;
					for (int32 Behind = 0; Behind <= 1; ++Behind)
					{
						FarOffInTheWay += Plan.IsFloor(Floor->CellOfWorld(Stands.GetLocation() + FVector(Behind * FCataclysmFloorGenerator::CellSizeCm, 0.0, 0.0))) ? 1 : 0;
					}
				}
			}
		}
		TestEqual(TEXT("a model for every house"), AsPlanned.FindRef(EPiece::House), Planned(ECataclysmIslandCell::House));
		TestEqual(TEXT("a crag or a tree for every upper shore that has one"), AsPlanned.FindRef(EPiece::Crag) + AsPlanned.FindRef(EPiece::Tree), Planned(ECataclysmIslandCell::Crag));
		TestTrue(TEXT("set-up: some stand far off"), FarOff > 0);
		TestEqual(TEXT("**far-off ones on walked ground or before it**"), FarOffInTheWay, 0);
		// EVERY LARGE THING IS FINISHED: a model of its own, no slot of it empty.
		int32 Unfinished = 0;
		int32 Large = 0;
		for (const UInstancedStaticMeshComponent* Each : Parts)
		{
			// WHAT THROWS A SHADOW is large, or a rail.
			const UStaticMesh* Shape = Each->GetStaticMesh();
			const bool bLarge = Each->GetName().StartsWith(TEXT("Piece_")) && Each->CastShadow;
			Large += bLarge ? 1 : 0;
			Unfinished += bLarge && (!Shape || Shape->HasAnyFlags(RF_Transient)) ? 1 : 0;
			for (int32 Slot = 0; bLarge && Slot < Each->GetNumMaterials(); ++Slot)
			{
				// WHAT IS TOLD THE LAVA'S LEVEL is made in play, from a finished one.
				UMaterialInterface* Wears = Each->GetMaterial(Slot);
				Unfinished += !Wears || !Wears->GetBaseMaterial() || !Wears->GetBaseMaterial()->GetPathName().StartsWith(TEXT("/Game/Models/LavaIslands/")) ? 1 : 0;
			}
		}
		TestTrue(TEXT("set-up: large things were looked at"), Large > 20);
		TestEqual(TEXT("**large things without a finished model or look**"), Unfinished, 0);

		// NO HORN STANDS BEFORE WALKED GROUND, or on it.
		const TArray<FCataclysmIslandHorn> Horns = ACataclysmIslandGround::HornsOf(Plan);
		int32 HornsInTheWay = 0;
		for (const FCataclysmIslandHorn& Horn : Horns)
		{
			for (int32 Behind = 0; Behind <= 2; ++Behind)
			{
				HornsInTheWay += Plan.IsFloor(Floor->CellOfWorld(Horn.Foot + FVector(Behind * FCataclysmFloorGenerator::CellSizeCm, 0.0, 0.0))) ? 1 : 0;
			}
		}
		HornsOnAll += Horns.Num();
		TestEqual(TEXT("**horns on walked ground or before it**"), HornsInTheWay, 0);
		TestEqual(TEXT("every horn is drawn"), Pieces->PieceCount(EPiece::Horn), Horns.Num());

		int32 OnWalkedGround = 0;
		int32 HighBefore = 0;
		const TArray<FCataclysmIslandSolid> Solids = ACataclysmIslandGround::SolidsOf(Plan);
		for (const FCataclysmIslandSolid& Solid : Solids)
		{
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				const FVector Off((Corner % 2 ? 0.5 : -0.5) * Solid.Size.X, (Corner / 2 ? 0.5 : -0.5) * Solid.Size.Y, 0.0);
				OnWalkedGround += Plan.IsFloor(Floor->CellOfWorld(Solid.Foot + Off)) ? 1 : 0;
			}
			const FVector Behind = Solid.Foot + FVector((Solid.Size.X + FCataclysmFloorGenerator::CellSizeCm) * 0.5, 0.0, 0.0);
			HighBefore +=
				Solid.Size.Z > ACataclysmOpenGround::LowCm + 1.0f && Plan.IsFloor(Floor->CellOfWorld(Behind)) ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("ISLAND PIECES: seed %d, %s: %d of the edge, %d solid, %lld triangles, land in %d parts"), Seed,
								CataclysmIslandOutlineName(Plan.Islands.Outline), Pieces->Edge->GetInstanceCount(), Solids.Num(),
								Pieces->TriangleCount(), Pieces->Shores.Num()));
		TestTrue(TEXT("set-up: solid things stand"), Solids.Num() > 15);
		TestEqual(TEXT("**corners of solid things on walked ground**"), OnWalkedGround, 0);
		TestEqual(TEXT("**high things with walked ground straight behind them**"), HighBefore, 0);
	}
	TestEqual(TEXT("set-up: all four outlines were built"), Seen.Num(), 4);
	TestTrue(TEXT("set-up: there are horns"), HornsOnAll > 0);

	TestTrue(TEXT("a field is built"), Floor->Build(Made(ECataclysmFloorLayout::WarField, 1)));
	TestTrue(TEXT("**with a field's pieces and not the islands'**"),
			 Floor->OpenGround() != nullptr && Floor->OpenGround()->IsA<ACataclysmFieldGround>());
	TestTrue(TEXT("Halls are built"), Floor->Build(Made(ECataclysmFloorLayout::Halls, 3)));
	TestNull(TEXT("**Halls have neither**"), Floor->OpenGround());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsFloorsInARowTest,
	"Cataclysm.LavaIslands.FloorsInARowKeepAsManyMaterialsAndParts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A dungeon's floors are built one after another by the same actor. A second floor and the first one once more: as many materials that are told the lava's level,
 * and the first floor again with as many parts of land, pieces of lava, models of the air and components as it had.
 */
bool FCataclysmLavaIslandsFloorsInARowTest::RunTest(const FString&)
{
	using namespace CataclysmLavaIslandsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmDungeonFloor* Floor = World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
	struct FCounts
	{
		int32 Looks = 0;
		int32 Land = 0;
		int32 Lava = 0;
		int32 Air = 0;
		int32 Components = 0;
	};
	const auto CountsOf = [&](int32 Seed)
	{
		FCounts Counts;
		const ACataclysmIslandGround* Pieces = Floor && Floor->Build(IslandsOf(Seed)) ? Cast<ACataclysmIslandGround>(Floor->OpenGround()) : nullptr;
		if (TestNotNull(TEXT("islands are built"), Pieces))
		{
			TInlineComponentArray<UStaticMeshComponent*> All(Pieces);
			Counts = {Pieces->LooksAtTheLava().Num(), Pieces->Shores.Num(), Pieces->PieceCount(ECataclysmIslandPiece::Lava), Pieces->Air.Num(), All.Num()};
		}
		return Counts;
	};
	const FCounts First = CountsOf(1);
	const FCounts Second = CountsOf(2);
	const FCounts Again = CountsOf(1);
	AddInfo(FString::Printf(TEXT("FLOORS IN A ROW: %d, %d and %d materials told the level; %d, %d and %d parts of land"), First.Looks, Second.Looks, Again.Looks, First.Land, Second.Land, Again.Land));
	TestTrue(TEXT("set-up: there are materials, land and air"), First.Looks > 5 && First.Land > 1 && First.Air == 3);
	TestEqual(TEXT("**a second floor adds no material**"), Second.Looks, First.Looks);
	TestEqual(TEXT("**nor does a third**"), Again.Looks, First.Looks);
	TestEqual(TEXT("**as many parts of land**"), Again.Land, First.Land);
	TestEqual(TEXT("one piece of lava on each"), First.Lava + Second.Lava + Again.Lava, 3);
	TestEqual(TEXT("as many models of the air"), Again.Air, First.Air);
	TestEqual(TEXT("**as many components in all**"), Again.Components, First.Components);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsLandTest,
	"Cataclysm.LavaIslands.TheLandIsLevelWhereOneWalksAndLowNearIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The heights of the land over 50 seeds, against the plan's own cells: nought on every place of a cell with ground, and nothing higher than 78 cm within 12 m of ground or
 * of a road of stone. Beside a road of iron the lava lies, and a hill beyond it is so far off that it hides nobody on the road. That rubble lies where the player is stopped
 * is decided by the ground's material, so no test asks for it. Prints "THE LAND".
 */
bool FCataclysmLavaIslandsLandTest::RunTest(const FString&)
{
	using namespace CataclysmLavaIslandsTest;
	constexpr int32 Seeds = 50;
	constexpr double Cell = FCataclysmFloorGenerator::CellSizeCm;
	/** The camera looks 60 degrees down, so a thing hides so much of the ground behind it for each centimetre of its height. */
	constexpr double HidesForItsHeight = 0.58;
	int32 OnGround = 0;
	int32 NotLevel = 0;
	int32 TooHigh = 0;
	int32 HidesARoad = 0;
	int32 WithoutLava = 0;
	float Highest = 0.0f;
	for (int32 Seed = 1; Seed <= Seeds; ++Seed)
	{
		const FCataclysmFloorPlan Plan = IslandsOf(Seed, 1 + Seed % 5);
		const FCataclysmIslandTerrain Land = FCataclysmIslandTerrain::Of(Plan, ACataclysmIslandGround::LavaBelowCm);
		const auto Is = [&Plan](const FIntPoint& At)
		{
			const int32 Index = Plan.IndexOf(At);
			return Index == INDEX_NONE ? ECataclysmIslandCell::Lava : Plan.Islands.Cells[Index];
		};
		const auto IsIron = [&](const FIntPoint& At)
		{
			return Is(At) == ECataclysmIslandCell::Road && Plan.Islands.Roads.ContainsByPredicate([&At](const FCataclysmIslandRoad& Road) { return Road.bIron && Road.Cells.Contains(At); });
		};
		bool bLava = false;
		for (int32 Index = 0; Index < Land.Height.Num(); ++Index)
		{
			const FVector2D At = Land.PlaceOf(Index % Land.Wide, Index / Land.Wide);
			const FVector2D InCells = At / Cell + FVector2D(Plan.Width, Plan.Height) * 0.5;
			const FIntPoint Here(FMath::FloorToInt32(InCells.X), FMath::FloorToInt32(InCells.Y));
			const float High = Land.Height[Index];
			bLava = bLava || Land.IsLava(Index);
			Highest = FMath::Max(Highest, High);
			if (Is(Here) != ECataclysmIslandCell::Lava && Is(Here) != ECataclysmIslandCell::Road)
			{
				++OnGround;
				NotLevel += High != 0.0f ? 1 : 0;
				continue;
			}
			if (High <= FCataclysmIslandTerrain::MostNearWalkedGroundCm)
			{
				continue;
			}
			constexpr int32 Reach = 4;
			for (int32 Y = -Reach; Y <= Reach; ++Y)
			{
				for (int32 X = -Reach; X <= Reach; ++X)
				{
					const FIntPoint Next = Here + FIntPoint(X, Y);
					if (Is(Next) == ECataclysmIslandCell::Lava)
					{
						continue;
					}
					const FVector2D Nearest(FMath::Clamp(InCells.X, Next.X, Next.X + 1.0), FMath::Clamp(InCells.Y, Next.Y, Next.Y + 1.0));
					const double Off = FVector2D::Distance(Nearest, InCells) * Cell;
					// HALF A STEP LESS than the twelve metres, because the land counts from place to place of its grid.
					TooHigh += !IsIron(Next) && Off < FCataclysmIslandTerrain::NearWalkedGroundM * 100.0 - 0.5 * FCataclysmIslandTerrain::StepCm ? 1 : 0;
					HidesARoad += IsIron(Next) && Off < High * HidesForItsHeight ? 1 : 0;
				}
			}
		}
		WithoutLava += bLava ? 0 : 1;
	}
	AddInfo(FString::Printf(TEXT("THE LAND: %d floors, %d places on walked ground, the highest land anywhere %.0f cm"), Seeds, OnGround, Highest));
	TestTrue(TEXT("set-up: places on walked ground were asked"), OnGround > 1000 * Seeds);
	TestTrue(TEXT("set-up: some land is high"), Highest > 2.0f * FCataclysmIslandTerrain::MostNearWalkedGroundCm);
	TestEqual(TEXT("floors without lava"), WithoutLava, 0);
	TestEqual(TEXT("**places on walked ground that are not level**"), NotLevel, 0);
	TestEqual(TEXT("**land over 78 cm within 12 m of ground or a stone road**"), TooHigh, 0);
	TestEqual(TEXT("**land that hides a place on an iron road**"), HidesARoad, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsAsManyCreaturesTest,
	"Cataclysm.LavaIslands.AFloorHoldsAsManyCreaturesAsAFloorOfHalls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * As many creatures stand on the islands as in halls, over 200 seeds with Demonic's own creatures. Ordered 2026-12-25: 213 stood on one floor of islands and 264 in the
 * halls beside it. Prints "ISLANDS AND HALLS".
 */
bool FCataclysmLavaIslandsAsManyCreaturesTest::RunTest(const FString&)
{
	using namespace CataclysmLavaIslandsTest;
	FCataclysmFloorBrief Brief;
	Brief.Cataclysm = ECataclysmType::Demonic;
	constexpr int32 Seeds = 200;
	int32 Cells[2] = {0, 0};
	int32 Wanted[2] = {0, 0};
	int32 Placed[2] = {0, 0};
	int32 Groups[2] = {0, 0};
	int32 Imps[2] = {0, 0};
	int32 Fewest = MAX_int32;
	int32 Most = 0;
	for (int32 Seed = 1; Seed <= Seeds; ++Seed)
	{
		for (int32 Which = 0; Which < 2; ++Which)
		{
			const FCataclysmFloorPlan Plan = Made(Which == 0 ? ECataclysmFloorLayout::Halls : ECataclysmFloorLayout::LavaIslands, Seed, 1 + Seed % 3, false);
			const FCataclysmFloorPopulation People = FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief);
			Cells[Which] += Plan.FloorCount();
			Wanted[Which] += People.Wanted;
			Placed[Which] += People.Enemies.Num();
			Groups[Which] += People.PackCount;
			Imps[Which] += People.HowMany(ECataclysmDungeonCreature::Imp);
			if (Which == 1)
			{
				Fewest = FMath::Min(Fewest, People.Enemies.Num());
				Most = FMath::Max(Most, People.Enemies.Num());
			}
		}
	}
	for (int32 Which = 0; Which < 2; ++Which)
	{
		AddInfo(FString::Printf(TEXT("ISLANDS AND HALLS: %s, a floor: %.0f cells, %.1f wanted, %.1f creatures, %.1f of them imps, in %.1f groups"), Which == 0 ? TEXT("halls") : TEXT("islands"),
								Cells[Which] / float(Seeds), Wanted[Which] / float(Seeds), Placed[Which] / float(Seeds), Imps[Which] / float(Seeds), Groups[Which] / float(Seeds)));
	}
	AddInfo(FString::Printf(TEXT("ISLANDS AND HALLS: the islands hold %d to %d"), Fewest, Most));
	const float Share = static_cast<float>(Placed[1]) / FMath::Max(1, Placed[0]);
	TestTrue(FString::Printf(TEXT("**the islands hold as many as the halls, within five in a hundred: %.3f of them**"), Share), FMath::Abs(Share - 1.0f) <= 0.05f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsReadyTest,
	"Cataclysm.LavaIslands.TheirFilesAreAskedForEarlyAndAModelMadeInPlaySaysHowLargeItsPictureIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two faults that only the packaged game had, 2026-12-25: the first lava floor held the game for 5.8 seconds while its files were loaded, and the texture streaming
 * reported an error for each model made in play, because nothing said how large a picture lies on it.
 */
bool FCataclysmLavaIslandsReadyTest::RunTest(const FString&)
{
	using namespace CataclysmLavaIslandsTest;
	const TArray<FString> Files = ACataclysmIslandGround::Files();
	int32 Missing = 0;
	for (const FString& File : Files)
	{
		Missing += LoadObject<UObject>(nullptr, *File) ? 0 : 1;
	}
	TestTrue(TEXT("set-up: there are models and materials"), Files.Num() > 60);
	TestEqual(TEXT("files that are not there"), Missing, 0);

	// 8 M BY 2 M, with two pictures along it and one across: 4 m and 2 m for one picture, and the square root of 8 square metres for one.
	FMeshDescription Shape;
	FStaticMeshAttributes Attributes(Shape);
	Attributes.Register();
	const FPolygonGroupID Group = Shape.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = ACataclysmOpenGround::MaterialSlot;
	TArray<FVertexInstanceID> Corners;
	for (const FVector2f At : {FVector2f(0.0f, 0.0f), FVector2f(0.0f, 1.0f), FVector2f(1.0f, 1.0f), FVector2f(1.0f, 0.0f)})
	{
		const FVertexID Vertex = Shape.CreateVertex();
		Attributes.GetVertexPositions()[Vertex] = FVector3f(At.X * 800.0f, At.Y * 200.0f, 0.0f);
		Corners.Add(Shape.CreateVertexInstance(Vertex));
		Attributes.GetVertexInstanceNormals()[Corners.Last()] = FVector3f::UpVector;
		Attributes.GetVertexInstanceTangents()[Corners.Last()] = FVector3f::ForwardVector;
		Attributes.GetVertexInstanceBinormalSigns()[Corners.Last()] = 1.0f;
		Attributes.GetVertexInstanceUVs().Set(Corners.Last(), 0, FVector2f(At.X * 2.0f, At.Y));
	}
	Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({Corners[0], Corners[1], Corners[2]}));
	Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({Corners[0], Corners[2], Corners[3]}));
	TestNearlyEqual(TEXT("**centimetres for one picture**"), ACataclysmOpenGround::DensityOf(Shape, ACataclysmOpenGround::MaterialSlot).LocalUVDensities[0], FMath::Sqrt(80000.0f), 0.1f);
	TestEqual(TEXT("nothing for a slot that has no triangles"), ACataclysmOpenGround::DensityOf(Shape, ACataclysmOpenGround::UpperSlot).LocalUVDensities[0], 0.0f);
	const UStaticMesh* const Model = ACataclysmOpenGround::BuildModel(GetTransientPackage(), Shape, nullptr, nullptr);
	if (TestNotNull(TEXT("a model"), Model))
	{
		const FMeshUVChannelInfo* const Said = Model->GetUVChannelData(0);
		TestTrue(TEXT("**the model says it**"), Said && Said->bInitialized && FMath::IsNearlyEqual(Said->LocalUVDensities[0], FMath::Sqrt(80000.0f), 0.1f));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsSavedLandTest,
	"Cataclysm.LavaIslands.TheSameSeedGivesTheSameLandAfterASaveAndALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The land is not saved: it is made again from the dungeon's seed, which is its number and the run's mask. The mask is written into a run's file and read again, and the
 * dungeon's own `WalkSeed` makes the seed of it, as the game does: the same land to the last bit, its heights, its lava, the way the lava runs, and as much smoke in the same
 * room. Another mask gives another land.
 */
bool FCataclysmLavaIslandsSavedLandTest::RunTest(const FString&)
{
	using namespace CataclysmLavaIslandsTest;
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	UCataclysmRunSave* Run = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(Text, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Reason));
	if (!TestNotNull(TEXT("set-up: a run's file is read"), Run))
	{
		return false;
	}
	constexpr int32 Mask = 26834;
	Run->WalkSeedMask = Mask;
	FString Written;
	if (!TestTrue(TEXT("the run is written"), FCataclysmSaveStorage::ToJson(Run, Written, Reason)))
	{
		return false;
	}
	const UCataclysmRunSave* Loaded = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(Written, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Reason));
	if (!TestNotNull(TEXT("and read again"), Loaded))
	{
		return false;
	}
	FCataclysmDungeon Dungeon;
	Dungeon.DungeonId = 6;
	const auto LandOf = [&Dungeon](int32 Of) { return FCataclysmIslandTerrain::Of(IslandsOf(Dungeon.WalkSeed(Of), 2), ACataclysmIslandGround::LavaBelowCm); };
	const FCataclysmIslandTerrain Before = LandOf(Mask);
	const FCataclysmIslandTerrain After = LandOf(Loaded->WalkSeedMask);
	TestTrue(TEXT("set-up: there is land"), Before.Height.Num() > 10000);
	TestTrue(TEXT("**the same heights**"), Before.Height == After.Height);
	TestTrue(TEXT("**the same lava, and it runs the same way**"), Before.FromLava == After.FromLava && Before.Run == After.Run && Before.Stream == After.Stream);
	TestFalse(TEXT("another seed gives another land"), Before.Height == LandOf(Mask + 1).Height);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const auto SmokeOver = [&](const FCataclysmIslandTerrain& Land)
	{
		AActor* const Owner = World->SpawnActor<AActor>();
		TArray<TObjectPtr<UMaterialInstanceDynamic>> Looks;
		const TArray<UStaticMeshComponent*> Air = Owner ? FCataclysmIslandAir().Raise(*Owner, Land, Looks) : TArray<UStaticMeshComponent*>();
		UStaticMeshComponent* const* Smoke = Air.FindByPredicate([](const UStaticMeshComponent* Each) { return Each->GetName().StartsWith(TEXT("AirSmoke")); });
		return Smoke ? (*Smoke)->GetStaticMesh() : nullptr;
	};
	const UStaticMesh* const Smoke = SmokeOver(Before);
	const UStaticMesh* const Again = SmokeOver(After);
	if (TestNotNull(TEXT("smoke"), Smoke) && TestNotNull(TEXT("smoke after the load"), Again))
	{
		TestTrue(TEXT("**as much smoke, in the same room**"), Smoke->GetNumTriangles(0) > 100 && Smoke->GetNumTriangles(0) == Again->GetNumTriangles(0)
			&& Smoke->GetBoundingBox() == Again->GetBoundingBox());
		TestTrue(TEXT("**its box holds what rises off the lava**"), Smoke->GetBoundingBox().Max.Z > 200.0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsLevelTest,
	"Cataclysm.LavaIslands.TheLavasLevelMovesItsSurfaceTheGlowAndTheStatueUntilTheNextFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The lava is raised to 20 cm below the walked ground and lowered to 120. What the lava, the land, the broken rock in it, the smoke and the statue's stone wear is told
 * so. The next floor begins at 65 cm again. HOW IT LOOKS is not asked here: nothing is drawn.
 */
bool FCataclysmLavaIslandsLevelTest::RunTest(const FString&)
{
	using namespace CataclysmLavaIslandsTest;
	using EPiece = ECataclysmIslandPiece;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	int32 Seed = 0;
	FCataclysmFloorPlan Plan;
	do
	{
		Plan = IslandsOf(++Seed, 1, true);
		Plan.Islands.bLastFloor = true;
	} while (Seed < 20 && FCataclysmIslandMaker::StatueShoreOf(Plan).X < 0);
	ACataclysmDungeonFloor* Floor = World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmIslandGround* Pieces = Floor && Floor->Build(Plan) ? Cast<ACataclysmIslandGround>(Floor->OpenGround()) : nullptr;
	if (!TestNotNull(TEXT("islands are built"), Pieces))
	{
		return false;
	}
	TestEqual(TEXT("set-up: with a statue"), Pieces->PieceCount(EPiece::Statue), 1);
	const auto IsAt = [&](float BelowCm, const TCHAR* When)
	{
		const float Wanted = static_cast<float>(Pieces->GetActorLocation().Z) - BelowCm;
		const auto Told = [&](const UMeshComponent* Part, const TCHAR* What)
		{
			float At = 0.0f;
			const UMaterialInstanceDynamic* Wears = Part ? Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)) : nullptr;
			TestTrue(FString::Printf(TEXT("**%s: %s is told %.0f**"), When, What, Wanted), Wears && Wears->GetScalarParameterValue(FName(TEXT("LavaAt")), At) && At == Wanted);
		};
		TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(Pieces);
		const TPair<EPiece, const TCHAR*> Kinds[] = {{EPiece::Lava, TEXT("the lava's surface")}, {EPiece::Block, TEXT("the rock in the lava")}, {EPiece::Heap, TEXT("the broken lava")}, {EPiece::Statue, TEXT("the statue")}};
		for (const TPair<EPiece, const TCHAR*>& Kind : Kinds)
		{
			const FString Name = FString::Printf(TEXT("Piece_%d_0"), static_cast<int32>(Kind.Key));
			const UInstancedStaticMeshComponent* const* Part = Parts.FindByPredicate([&Name](const UInstancedStaticMeshComponent* Each) { return Each->GetName() == Name; });
			Told(Part ? *Part : nullptr, Kind.Value);
			if (Kind.Key == EPiece::Statue && Part)
			{
				TestEqual(TEXT("the statue's first slot is its stone"), (*Part)->GetMaterialSlotNames()[0], FName(TEXT("lava_statue")));
			}
		}
		Told(Pieces->Shores.IsEmpty() ? nullptr : Pieces->Shores[0].Get(), TEXT("the land"));
		for (const UStaticMeshComponent* Part : Pieces->Air)
		{
			Told(Part, TEXT("the air"));
		}
	};
	IsAt(ACataclysmIslandGround::LavaBelowCm, TEXT("a new floor"));
	Pieces->SetLavaLevel(20.0f);
	IsAt(20.0f, TEXT("raised"));
	Pieces->SetLavaLevel(120.0f);
	IsAt(120.0f, TEXT("lowered"));
	TestTrue(TEXT("the next floor is built"), Floor->Build(IslandsOf(Seed + 1)));
	TestTrue(TEXT("set-up: by the same actor"), Floor->OpenGround() == Pieces);
	IsAt(ACataclysmIslandGround::LavaBelowCm, TEXT("the next floor"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsEdgeTest,
	"Cataclysm.LavaIslands.TheLavaStopsAWalkAndAPushAndLetsAShotAndALeapOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Across two cells of lava, each on a floor of its own: everything `TheEdgeHolds`, `ALeapWithNoGroundCostsNothing` and
 * `WhatIsDroppedLiesOnGround` of `CataclysmOpenGroundFixture` ask.
 */
bool FCataclysmLavaIslandsEdgeTest::RunTest(const FString&)
{
	using namespace CataclysmLavaIslandsTest;

	for (const auto Asks : {&TheEdgeHolds, &ALeapWithNoGroundCostsNothing, &WhatIsDroppedLiesOnGround})
	{
		const FBrokenGround Break(ECataclysmFloorLayout::LavaIslands);
		if (!TestTrue(TEXT("set-up: islands with ground on both sides of the lava"), Break.bFound))
		{
			return false;
		}
		Asks(*this, Break);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsLineTest,
	"Cataclysm.LavaIslands.TheConsoleLineWalksIslandsOfDemonic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "2 77" begins a run that faces only Demonic and walks a dungeon of it whose every floor is islands, with creatures on them
 * and none over the lava. A line that is not understood is answered with how this one is written. Prints "ISLAND LINE".
 */
bool FCataclysmLavaIslandsLineTest::RunTest(const FString&)
{
	constexpr ECataclysmDungeonPlace Place = ECataclysmDungeonPlace::LavaIslands;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->SetGameInstance(NewObject<UCataclysmGameInstance>());
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestNotNull(TEXT("set-up: a dungeon game mode"), Mode))
	{
		return false;
	}
	const FString Why = FCataclysmOpenDungeon::OpenAPlace(World, Place, {TEXT("nine")});
	TestTrue(FString::Printf(TEXT("a word it does not know is named, and how the line is written: %s"), *Why),
			 Why.Contains(TEXT("nine")) && Why.Contains(TEXT("Cataclysm.LavaIslands")));
	const FString Said = FCataclysmOpenDungeon::OpenAPlace(World, Place, {TEXT("2"), TEXT("77")});
	const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone=*/false);
	const FCataclysmDungeon* Walked = Run ? Run->FindDungeon(Mode->EmpireDungeonId) : nullptr;
	if (!TestNotNull(TEXT("a dungeon is walked"), Walked))
	{
		return false;
	}
	TestTrue(TEXT("Demonic sent it"), Walked->Cataclysm == ECataclysmType::Demonic);
	TestTrue(TEXT("**the dungeon is marked as islands**"), Walked->Place == Place);
	int32 OfIslands = 0;
	for (int32 Floor = 1; Floor <= Walked->Floors; ++Floor)
	{
		OfIslands += FCataclysmDungeonFloorRules::BriefFor(Mode->DungeonIdentity(), Floor).Layout
			== ECataclysmFloorLayout::LavaIslands ? 1 : 0;
	}
	TestEqual(TEXT("**every floor of it is islands**"), OfIslands, Walked->Floors);
	const ACataclysmDungeonFloor* Built = ACataclysmDungeonFloor::FindWithAnOpenEdge(World);
	if (!TestNotNull(TEXT("and so is the floor that was built"), Built))
	{
		return false;
	}
	TestTrue(TEXT("with their pieces"), Built->OpenGround() && Built->OpenGround()->IsA<ACataclysmIslandGround>());
	int32 Creatures = 0;
	int32 OffTheGround = 0;
	for (TActorIterator<ACataclysmEnemyCharacter> It(World); It; ++It)
	{
		++Creatures;
		OffTheGround += Built->HasGroundUnder(It->GetActorLocation()) ? 0 : 1;
	}
	AddInfo(FString::Printf(TEXT("ISLAND LINE: %s | %d creatures"), *Said, Creatures));
	TestTrue(TEXT("with creatures on it"), Creatures > 0);
	TestEqual(TEXT("**none of them over the lava**"), OffTheGround, 0);

	// ONLY THE LAST FLOOR IS TOLD THAT IT IS THE LAST, and the fallen statue lies only there.
	TestTrue(TEXT("set-up: the dungeon has more than one floor"), Walked->Floors > 1);
	TestFalse(TEXT("**the first floor is not the last**"), Built->GetPlan().Islands.bLastFloor);
	const int32 Last = Walked->Floors;
	TestTrue(TEXT("the last floor is built"), Mode->GoToFloor(Last));
	const ACataclysmDungeonFloor* AtTheEnd = ACataclysmDungeonFloor::FindWithAnOpenEdge(World);
	TestTrue(TEXT("**the last floor is**"), AtTheEnd && AtTheEnd->GetPlan().Islands.bLastFloor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsStatueTest,
	"Cataclysm.LavaIslands.AFallenStatueLiesInTheLavaBesideTheLastIslandOfTheLastFloorOnly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The fallen statue. Over 300 seeds a floor has a shore for it only when it is the last one, and then nearly always; that shore is
 * on the last island, near a shortest way to the stairs, and no walked ground is under the statue or hidden behind it. On ONE floor
 * that is built: one statue on the last floor and none on the same floor when it is not the last; it is finished, it has at most
 * 15,000 triangles, it stops nothing, and no other broken rock lies in it. Prints "THE STATUE".
 */
bool FCataclysmLavaIslandsStatueTest::RunTest(const FString&)
{
	using namespace CataclysmLavaIslandsTest;
	using EPiece = ECataclysmIslandPiece;
	constexpr int32 Seeds = 300;
	constexpr int32 MostTriangles = 15000;
	int32 WithAStatue = 0;
	int32 OnAnotherFloor = 0;
	int32 ElsewhereThanTheLastIsland = 0;
	int32 FarFromTheWay = 0;
	int32 HidesGround = 0;
	int32 SeedToBuild = 0;
	const auto FootOf = [](const FCataclysmFloorPlan& Plan, const FIntPoint& Shore)
	{
		return ACataclysmOpenGround::FromTheMiddle(Plan, Shore.X + 0.5, Shore.Y + 0.5) + FVector(ACataclysmIslandGround::StatuePastItsShoreCm, 0.0, 0.0);
	};
	for (int32 Seed = 1; Seed <= Seeds; ++Seed)
	{
		FCataclysmFloorPlan Plan = IslandsOf(Seed, 1 + Seed % 5, true);
		OnAnotherFloor += FCataclysmIslandMaker::StatueShoreOf(Plan).X >= 0 ? 1 : 0;
		Plan.Islands.bLastFloor = true;
		const FIntPoint Shore = FCataclysmIslandMaker::StatueShoreOf(Plan);
		if (Shore.X < 0)
		{
			continue;
		}
		++WithAStatue;
		SeedToBuild = SeedToBuild == 0 ? Seed : SeedToBuild;
		const int32 On = Plan.IndexOf(Shore);
		ElsewhereThanTheLastIsland += Plan.IsFloor(Shore) && Plan.Islands.IslandOf[On] == Plan.Islands.Islands.Num() - 1 ? 0 : 1;
		const TArray<int32> From = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
		const TArray<int32> To = CataclysmFloorDistancesFrom(Plan, Plan.Exit);
		bool bNear = false;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Off = Plan.CellAt(Index) - Shore;
			bNear = bNear || (From[Index] >= 0 && From[Index] + To[Index] == From[Plan.IndexOf(Plan.Exit)] && FMath::Abs(Off.X) <= 1 && FMath::Abs(Off.Y) <= 2);
		}
		FarFromTheWay += bNear ? 0 : 1;
		// WHAT IT COVERS AND HIDES, from the edge of its own shore on, asked every half metre.
		const FVector Foot = FootOf(Plan, Shore);
		const double Cell = FCataclysmFloorGenerator::CellSizeCm;
		bool bHides = false;
		for (double X = Cell * 0.5 + 1.0 - ACataclysmIslandGround::StatuePastItsShoreCm; X <= ACataclysmIslandGround::StatueHidesCm; X += 50.0)
		{
			for (double Y = -ACataclysmIslandGround::StatueHalfWideCm; Y <= ACataclysmIslandGround::StatueHalfWideCm; Y += 46.0)
			{
				const FIntPoint At(FMath::FloorToInt32((Foot.X + X) / Cell + Plan.Width * 0.5), FMath::FloorToInt32((Foot.Y + Y) / Cell + Plan.Height * 0.5));
				bHides = bHides || Plan.IsFloor(At);
			}
		}
		HidesGround += bHides ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("THE STATUE: %d of %d last floors have room for it"), WithAStatue, Seeds));
	TestEqual(TEXT("**none on a floor that is not the last**"), OnAnotherFloor, 0);
	TestTrue(TEXT("nearly every last floor has one"), WithAStatue > Seeds * 9 / 10);
	TestEqual(TEXT("its shore is on the last island"), ElsewhereThanTheLastIsland, 0);
	TestEqual(TEXT("**beside a shortest way to the stairs**"), FarFromTheWay, 0);
	TestEqual(TEXT("**no walked ground under it or hidden by it**"), HidesGround, 0);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmDungeonFloor* Floor = World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
	FCataclysmFloorPlan Plan = IslandsOf(SeedToBuild, 1 + SeedToBuild % 5, true);
	const ACataclysmIslandGround* Pieces = Floor && Floor->Build(Plan) ? Cast<ACataclysmIslandGround>(Floor->OpenGround()) : nullptr;
	if (!TestNotNull(TEXT("islands are built"), Pieces))
	{
		return false;
	}
	TestEqual(TEXT("**no statue on a floor that is not the last**"), Pieces->PieceCount(EPiece::Statue), 0);
	const int32 SolidsBefore = ACataclysmIslandGround::SolidsOf(Plan).Num();
	Plan.Islands.bLastFloor = true;
	TestTrue(TEXT("the same floor as the last one"), Floor->Build(Plan));
	Pieces = Cast<ACataclysmIslandGround>(Floor->OpenGround());
	if (!TestNotNull(TEXT("islands are built again"), Pieces))
	{
		return false;
	}
	TestEqual(TEXT("**one statue on the last floor**"), Pieces->PieceCount(EPiece::Statue), 1);
	TestEqual(TEXT("and nothing more that is solid"), ACataclysmIslandGround::SolidsOf(Plan).Num(), SolidsBefore);
	const FVector Foot = Floor->GetActorLocation() + FootOf(Plan, FCataclysmIslandMaker::StatueShoreOf(Plan));
	const FString StatueName = FString::Printf(TEXT("Piece_%d_"), static_cast<int32>(EPiece::Statue));
	const FString BlockName = FString::Printf(TEXT("Piece_%d_"), static_cast<int32>(EPiece::Block));
	int32 RocksInIt = 0;
	bool bFinished = false;
	TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(Pieces);
	for (const UInstancedStaticMeshComponent* Each : Parts)
	{
		for (int32 Index = 0; Index < Each->GetInstanceCount(); ++Index)
		{
			FTransform Stands;
			Each->GetInstanceTransform(Index, Stands, /*bWorldSpace=*/true);
			const FVector Off = Stands.GetLocation() - Foot;
			if (Each->GetName().StartsWith(StatueName))
			{
				const UStaticMesh* Shape = Each->GetStaticMesh();
				bFinished = Shape && !Shape->HasAnyFlags(RF_Transient) && Shape->GetNumTriangles(0) <= MostTriangles;
				TestTrue(TEXT("it lies sunk in the lava, before its shore"), Off.Size2D() < 1.0 && FMath::IsNearlyEqual(Off.Z, -ACataclysmIslandGround::LavaBelowCm - ACataclysmIslandGround::StatueSinksCm, 1.0));
				TestTrue(TEXT("**it stops nothing**"), Each->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			}
			RocksInIt += Each->GetName().StartsWith(BlockName) && FMath::Abs(Off.X) < ACataclysmIslandGround::StatueHalfDeepCm && FMath::Abs(Off.Y) < ACataclysmIslandGround::StatueHalfWideCm ? 1 : 0;
		}
	}
	TestTrue(TEXT("**it is a finished model of at most 15,000 triangles**"), bFinished);
	TestEqual(TEXT("no other broken rock lies in it"), RocksInIt, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLavaIslandsWhichTest,
	"Cataclysm.LavaIslands.TwoInThreeOrdinaryDungeonsOfDemonicAreIslands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Which dungeons are islands. 3,000 ordinary ones of Demonic: about two in three, the same ones when asked again, and others in
 * another run. No Quest dungeon, Dungeon City, Cataclysm's own dungeon or Horde, and none that another Cataclysm sent. The run gives
 * a dungeon its place when it gives it its rows, leaves a place alone that is set, and every dungeon of a run that faces only
 * Demonic has the place its seed says. THE FLOOR'S BOSS stands at the exit, which is on the last island. Prints "ISLANDS OF".
 */
bool FCataclysmLavaIslandsWhichTest::RunTest(const FString&)
{
	constexpr int32 Many = 3000;
	constexpr int32 Mask = 0x2A5F31C7;
	constexpr ECataclysmDungeonPlace Islands = ECataclysmDungeonPlace::LavaIslands;
	FCataclysmDungeon Dungeon;
	Dungeon.Cataclysm = ECataclysmType::Demonic;
	int32 AreIslands = 0;
	int32 OtherInAnotherRun = 0;
	int32 Changed = 0;
	int32 Wrong = 0;
	for (int32 Id = 0; Id < Many; ++Id)
	{
		Dungeon.DungeonId = Id;
		Dungeon.Type = ECataclysmDungeonType::Basic;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		const ECataclysmDungeonPlace Place = Dungeon.PlaceItIsMadeAs(Mask);
		AreIslands += Place == Islands ? 1 : 0;
		Changed += Dungeon.PlaceItIsMadeAs(Mask) != Place ? 1 : 0;
		OtherInAnotherRun += Dungeon.PlaceItIsMadeAs(Mask ^ 0x11111111) != Place ? 1 : 0;
		Dungeon.SubType = ECataclysmDungeonSubType::Horde;
		Wrong += Dungeon.PlaceItIsMadeAs(Mask) == Islands ? 1 : 0;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		for (const ECataclysmDungeonType Type :
			 {ECataclysmDungeonType::Quest, ECataclysmDungeonType::FallenCity, ECataclysmDungeonType::Cataclysm})
		{
			Dungeon.Type = Type;
			Wrong += Dungeon.PlaceItIsMadeAs(Mask) == Islands ? 1 : 0;
		}
		Dungeon.Type = ECataclysmDungeonType::Basic;
		for (const ECataclysmType Sender : {ECataclysmType::None, ECataclysmType::Death, ECataclysmType::War, ECataclysmType::Void})
		{
			Dungeon.Cataclysm = Sender;
			Wrong += Dungeon.PlaceItIsMadeAs(Mask) == Islands ? 1 : 0;
		}
		Dungeon.Cataclysm = ECataclysmType::Demonic;
	}
	AddInfo(FString::Printf(TEXT("ISLANDS OF %d ordinary dungeons of Demonic: %d; other in another run: %d"), Many, AreIslands, OtherInAnotherRun));
	TestTrue(TEXT("**about two in three are islands**"), FMath::Abs(AreIslands - Many * 2 / 3) < Many / 25);
	TestEqual(TEXT("the same when asked again"), Changed, 0);
	TestTrue(TEXT("and not the same dungeons in another run"), OtherInAnotherRun > Many / 4);
	TestEqual(TEXT("**none of another kind or another Cataclysm**"), Wrong, 0);

	// WHAT A RUN DOES WITH IT.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
	World->SetGameInstance(Instance);
	UCataclysmEmpireRun* Run = Instance->BeginEmpireRunFacing(77, {ECataclysmType::Demonic}, 2);
	if (!TestTrue(TEXT("set-up: a run with dungeons"), Run && !Run->Dungeons.IsEmpty()))
	{
		return false;
	}
	for (const FCataclysmDungeon& Each : Run->Dungeons)
	{
		TestTrue(FString::Printf(TEXT("**dungeon %d of the run is what its seed says**"), Each.DungeonId),
				 Each.Place == Each.PlaceItIsMadeAs(Run->WalkSeedMask));
	}
	FCataclysmDungeon Made = Run->Dungeons[0];
	Made.Type = ECataclysmDungeonType::Basic;
	Made.SubType = ECataclysmDungeonSubType::None;
	int32 Given = 0;
	int32 Kept = 0;
	for (int32 Id = 1000; Id < 1060; ++Id)
	{
		Made.DungeonId = Id;
		Made.Place = ECataclysmDungeonPlace::Carved;
		Run->GiveModifiers(Made);
		Given += Made.Place == Made.PlaceItIsMadeAs(Run->WalkSeedMask) ? 1 : 0;
		Made.Place = ECataclysmDungeonPlace::VoidTown;
		Run->GiveModifiers(Made);
		Kept += Made.Place == ECataclysmDungeonPlace::VoidTown ? 1 : 0;
	}
	TestEqual(TEXT("**a dungeon has its place when it has its rows**"), Given, 60);
	TestEqual(TEXT("**a place that is set stays**"), Kept, 60);

	for (int32 Seed = 1; Seed <= 40; ++Seed)
	{
		const FCataclysmFloorPlan Plan = CataclysmLavaIslandsTest::IslandsOf(Seed, 3, /*bBossRoom=*/true);
		TestEqual(FString::Printf(TEXT("**seed %d: the boss stands on the last island**"), Seed),
				  Plan.Islands.IslandOf[Plan.IndexOf(Plan.Exit)], Plan.Islands.Islands.Num() - 1);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
