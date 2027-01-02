// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmWarFormation.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Dungeon/CataclysmFieldGround.h"
#include "Dungeon/CataclysmFieldPlan.h"
#include "Dungeon/CataclysmFieldStanding.h"
#include "Dungeon/CataclysmFieldTraces.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Dungeon/CataclysmTownGround.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Interface/CataclysmFloorMap.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Tests/CataclysmOpenGroundFixture.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * War's field: a battlefield with trenches across it (`docs/DECISIONS.md`, 2026-12-23). The plan over 200 seeds, what is put up
 * from it, the edge of a trench, the console line `Cataclysm.WarField`, and a dungeon played through it (2027-01-01).
 *
 * WHAT THESE CANNOT SAY. The harness draws nothing, so whether one sees where a trench can be crossed is for the pictures of
 * `Cataclysm.FieldShots` and for the owner's walk. That creatures walk round a trench and shoot over one is asked where there
 * is a navigation mesh, in the editor module's `Cataclysm.WarField.` tests. That a walk saved on a field is loaded on one is
 * asked beside the town, `Cataclysm.VoidTown.ASavedTownIsLoadedAsATownAndAnOlderFileHasNone`.
 */
namespace CataclysmWarFieldTest
{
	using namespace CataclysmOpenGroundFixture;

	FCataclysmFloorPlan FieldOf(int32 Seed, int32 FloorNumber = 1, bool bBossRoom = false)
	{
		return Made(ECataclysmFloorLayout::WarField, Seed, FloorNumber, bBossRoom);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldPlanTest,
	"Cataclysm.WarField.TwoHundredSeedsGiveFieldsThatKeepEveryRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The rules of the plan over 200 seeds, one floor in four with a boss room: every walked cell reached from the arrival, no
 * passage under two cells, 850 to 1,000 cells, the walk to the stairs 55 to 105 cells and seven tenths of the longest, the
 * arrival before the first trench and the stairs behind the last, four or five trenches with three ways of two cells each and
 * nothing else over them, none straight behind the way before it, at most 12 steps round, four gun pits, a camp, one place for a
 * squad in each strip but the arrival's, and room for twenty groups. What lies outside the grid is behind the palisade, but past
 * the far end nothing stands. Over the 200, some fields have the sword and some have none. Prints "FIELDS".
 */
bool FCataclysmWarFieldPlanTest::RunTest(const FString&)
{
	using namespace CataclysmWarFieldTest;
	using Maker = FCataclysmFieldMaker;

	constexpr int32 Seeds = 200;
	TArray<int32> Cells;
	TArray<int32> Walks;
	TArray<int32> Rounds;
	int32 WithSword = 0;
	int32 WithFive = 0;
	for (int32 Seed = 1; Seed <= Seeds; ++Seed)
	{
		const FCataclysmFloorPlan Plan = FieldOf(Seed, 1, Seed % 4 == 0);
		const FCataclysmFieldPlan& Field = Plan.Field;
		const FString Which = FString::Printf(TEXT("field %d"), Seed);
		if (!TestTrue(Which + TEXT(" is made"), Plan.IsBuilt() && Field.Cells.Num() == Plan.Cells.Num()))
		{
			return false;
		}
		const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
		int32 Unreached = 0;
		int32 Narrow = 0;
		int32 NotAsTold = 0;
		int32 Longest = 0;
		TArray<FIntPoint> Sites;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			NotAsTold += Plan.IsFloor(Cell) == FCataclysmFieldPlan::IsOpen(Field.Cells[Index]) ? 0 : 1;
			if (!Plan.IsFloor(Cell))
			{
				continue;
			}
			Longest = FMath::Max(Longest, Distance[Index]);
			Unreached += Distance[Index] == INDEX_NONE ? 1 : 0;
			Narrow += TwoWideAt(Plan, Cell) || TwoWideAt(Plan, Cell - FIntPoint(1, 0))
				|| TwoWideAt(Plan, Cell - FIntPoint(0, 1)) || TwoWideAt(Plan, Cell - FIntPoint(1, 1)) ? 0 : 1;
			const bool bFar = !Sites.ContainsByPredicate([&Cell](const FIntPoint& Other)
				{ return FMath::Abs(Other.X - Cell.X) + FMath::Abs(Other.Y - Cell.Y) < 4; });
			if (bFar && Distance[Index] >= FCataclysmFloorPopulator::LeastCellsFromEntrance && HasRoomForAFight(Plan, Cell)
				&& !Plan.IsInBossRoomOrItsWall(Cell))
			{
				Sites.Add(Cell);
			}
		}
		const int32 Walk = Distance[Plan.IndexOf(Plan.Exit)];
		TestEqual(Which + TEXT(": walked cells not reached from the arrival"), Unreached, 0);
		TestEqual(Which + TEXT(": walked cells in no square of two by two"), Narrow, 0);
		TestEqual(Which + TEXT(": places cut off by a passage under two cells"), TwoWideCutOff(Plan), 0);
		TestEqual(Which + TEXT(": cells walked on that the field says are not, or the other way"), NotAsTold, 0);
		TestTrue(Which + FString::Printf(TEXT(": 850 to 1,000 walked cells (%d)"), Plan.FloorCount()),
				 Plan.FloorCount() >= 850 && Plan.FloorCount() <= 1000);
		TestTrue(Which + FString::Printf(TEXT(": 220 to 420 m to the stairs (%d cells)"), Walk), Walk >= 55 && Walk <= 105);
		TestTrue(Which + FString::Printf(TEXT(": the stairs seven tenths of the longest walk away or more (%d of %d)"), Walk,
										 Longest),
				 Walk * 10 >= Longest * 7);
		TestTrue(Which + FString::Printf(TEXT(": room for twenty groups (%d)"), Sites.Num()), Sites.Num() >= 20);

		// THE TRENCHES, READ FROM THE CELLS and not from the list alone.
		TestTrue(Which + TEXT(": four or five trenches"), Field.Trenches.Num() == 4 || Field.Trenches.Num() == 5);
		TestTrue(Which + TEXT(": arrival before the first trench, stairs behind the last"),
				 Plan.Entrance.X < Field.Trenches[0].X && Plan.Exit.X > Field.Trenches.Last().X);
		int32 WrongOver = 0;
		int32 TooFarApart = 0;
		int32 StraightBehind = 0;
		int32 MostRound = 0;
		for (int32 At = 0; At < Field.Trenches.Num(); ++At)
		{
			const FCataclysmFieldTrench& Trench = Field.Trenches[At];
			int32 Open = 0;
			for (int32 Y = 0; Y < Plan.Height; ++Y)
			{
				const ECataclysmFieldCell Kind = Field.Cells[Plan.IndexOf(FIntPoint(Trench.X, Y))];
				Open += FCataclysmFieldPlan::IsOpen(Kind) ? 1 : 0;
				const bool bOnAWay = (Y >= Trench.Ways[0] && Y < Trench.Ways[0] + 2) || (Y >= Trench.Ways[1] && Y < Trench.Ways[1] + 2)
					|| (Y >= Trench.Ways[2] && Y < Trench.Ways[2] + 2);
				const bool bRight = bOnAWay
					? Kind == ECataclysmFieldCell::Boards || Kind == ECataclysmFieldCell::Filled
					: Kind == ECataclysmFieldCell::Trench || Kind == ECataclysmFieldCell::Palisade;
				WrongOver += bRight ? 0 : 1;
				// THE WAY ROUND, from before the trench to straight behind it.
				const FIntPoint Before(Trench.X - 1, Y);
				const FIntPoint Behind(Trench.X + 1, Y);
				if (Kind == ECataclysmFieldCell::Trench && Plan.IsFloor(Before) && Plan.IsFloor(Behind))
				{
					MostRound = FMath::Max(MostRound, CataclysmFloorDistancesFrom(Plan, Before)[Plan.IndexOf(Behind)]);
				}
			}
			TestEqual(Which + TEXT(": open cells over a trench"), Open, 6);
			for (int32 Way = 1; Way < 3; ++Way)
			{
				TooFarApart += Trench.Ways[Way] - Trench.Ways[Way - 1] > Maker::MostBetweenWays ? 1 : 0;
			}
			for (int32 Way = 0; At > 0 && Way < 9; ++Way)
			{
				StraightBehind +=
					FMath::Abs(Trench.Ways[Way / 3] - Field.Trenches[At - 1].Ways[Way % 3]) < Maker::LeastShift ? 1 : 0;
			}
		}
		TestEqual(Which + TEXT(": cells of a trench that are neither trench nor one of its ways"), WrongOver, 0);
		TestEqual(Which + TEXT(": ways more than 40 m from the next"), TooFarApart, 0);
		TestEqual(Which + TEXT(": ways straight behind one of the trench before"), StraightBehind, 0);
		TestTrue(Which + FString::Printf(TEXT(": at most 48 m round a trench (%d steps)"), MostRound), MostRound <= 12);
		TestEqual(Which + TEXT(": and as the plan says"), Field.LongestWayRound, MostRound);

		// WHAT STANDS ON IT.
		TestEqual(Which + TEXT(": four gun pits"), Field.Pits.Num(), 4);
		int32 WrongUnder = 0;
		const auto AllAre = [&Plan, &Field](const FIntRect& Rect, ECataclysmFieldCell Kind)
		{
			for (int32 Y = Rect.Min.Y; Y < Rect.Max.Y; ++Y)
			{
				for (int32 X = Rect.Min.X; X < Rect.Max.X; ++X)
				{
					const int32 Index = Plan.IndexOf(FIntPoint(X, Y));
					if (Index == INDEX_NONE || Field.Cells[Index] != Kind)
					{
						return false;
					}
				}
			}
			return true;
		};
		for (const FIntRect& Pit : Field.Pits)
		{
			WrongUnder += Pit.Width() == 3 && Pit.Height() == 3 && AllAre(Pit, ECataclysmFieldCell::Pit) ? 0 : 1;
		}
		for (const FIntRect& Tent : Field.Tents)
		{
			WrongUnder += AllAre(Tent, ECataclysmFieldCell::Tent) ? 0 : 1;
		}
		for (const FIntRect& Squad : Field.Squads)
		{
			WrongUnder += Squad.Width() == 5 && Squad.Height() == 5 && AllAre(Squad, ECataclysmFieldCell::Mud) ? 0 : 1;
		}
		TestEqual(Which + TEXT(": pits, tents and places for squads whose cells are something else"), WrongUnder, 0);
		TestTrue(Which + TEXT(": two or three tents"), Field.Tents.Num() == 2 || Field.Tents.Num() == 3);
		int32 StripsWithOne = 0;
		for (int32 Strip = 1; Strip < Field.Strips.Num(); ++Strip)
		{
			const FIntRect& Ground = Field.Strips[Strip];
			StripsWithOne += Field.Squads.FilterByPredicate([&Ground](const FIntRect& Squad)
								 { return Squad.Min.X >= Ground.Min.X && Squad.Max.X <= Ground.Max.X; }).Num() == 1 ? 1 : 0;
		}
		TestEqual(Which + TEXT(": strips behind the first with one place for a squad"), StripsWithOne, Field.Trenches.Num());
		TestTrue(Which + TEXT(": the palisade closes the land at the sides and behind the arrival"),
				 Plan.HasASolidOn(FIntPoint(-1, 5)) && Plan.HasASolidOn(FIntPoint(9, -1)) && Plan.HasASolidOn(FIntPoint(9, Plan.Height)));
		TestFalse(Which + TEXT(": something solid past the far end"), Plan.HasASolidOn(FIntPoint(Plan.Width, 5)));
		TestTrue(Which + TEXT(": the sword lies over a way that is filled up"),
				 !Field.HasSword() || AllAre(Field.Sword, ECataclysmFieldCell::Filled));
		Cells.Add(Plan.FloorCount());
		Walks.Add(Walk * 4);
		Rounds.Add(MostRound * 4);
		WithSword += Field.HasSword() ? 1 : 0;
		WithFive += Field.Trenches.Num() == 5 ? 1 : 0;
		if (HasAnyErrors())
		{
			return false;
		}
	}
	Cells.Sort();
	Walks.Sort();
	Rounds.Sort();
	AddInfo(FString::Printf(TEXT("FIELDS: %d seeds; walked cells %d, middle %d, %d; to the stairs %d m, middle %d, %d; the "
								 "longest way round a trench %d to %d m; %d with five trenches, %d with the sword"),
							Seeds, Cells[0], Cells[Seeds / 2], Cells.Last(), Walks[0], Walks[Seeds / 2], Walks.Last(), Rounds[0],
							Rounds.Last(), WithFive, WithSword));
	TestTrue(TEXT("some fields have four trenches and some five"), WithFive > 0 && WithFive < Seeds);
	TestTrue(TEXT("some have the sword and some have none"), WithSword > 0 && WithSword < Seeds);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldVarietyTest,
	"Cataclysm.WarField.SixtyFloorsOfADungeonAreLaidOutDifferently",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A field is one size, so what makes floors differ is where things are. Over sixty floors of one dungeon: the trenches lie at
 * twenty different sets of places or more, no two following floors have both the same trenches and the same ways, and both
 * numbers of trenches and fields with and without the sword occur. Prints "FIELD VARIETY".
 */
bool FCataclysmWarFieldVarietyTest::RunTest(const FString&)
{
	using namespace CataclysmWarFieldTest;

	TSet<FString> Places;
	TSet<int32> Counts;
	int32 WithSword = 0;
	int32 SameAsBefore = 0;
	FString Before;
	for (int32 Floor = 1; Floor <= 60; ++Floor)
	{
		const FCataclysmFieldPlan Field = FieldOf(1, Floor).Field;
		FString Trenches;
		FString Ways;
		for (const FCataclysmFieldTrench& Trench : Field.Trenches)
		{
			Trenches += FString::Printf(TEXT("%d "), Trench.X);
			Ways += FString::Printf(TEXT("%d %d %d "), Trench.Ways[0], Trench.Ways[1], Trench.Ways[2]);
		}
		Places.Add(Trenches);
		Counts.Add(Field.Trenches.Num());
		WithSword += Field.HasSword() ? 1 : 0;
		SameAsBefore += Trenches + Ways == Before ? 1 : 0;
		Before = Trenches + Ways;
	}
	AddInfo(FString::Printf(TEXT("FIELD VARIETY: %d sets of places for the trenches, %d with the sword"), Places.Num(), WithSword));
	TestTrue(TEXT("**the trenches lie at twenty different sets of places or more**"), Places.Num() >= 20);
	TestEqual(TEXT("**following floors with the same trenches and ways**"), SameAsBefore, 0);
	TestEqual(TEXT("four trenches and five both occur"), Counts.Num(), 2);
	TestTrue(TEXT("and fields with and without the sword"), WithSword > 0 && WithSword < 60);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldGroupsTest,
	"Cataclysm.WarField.SixtyFloorsHoldTheirSquadsOnWalkedGroundAndReachTheWayDown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Sixty floors as they are played, floors 1 to 10 of six dungeons, each tenth the last with its boss: every creature stands on
 * ground that is walked to from the start, none in a trench, an engine, a tent or the palisade and none past the brow; the way down
 * is reached; War's boss stands at the brow with 16 m of free ground and its own guard round it, and no other squad waits in its strip; nine
 * squads in ten have a free circle of 12 m. A FIELD IS PLANNED WITH WHAT A FLOOR OF HALLS IS, by `WarFieldCrowding`. Prints "FIELD CREATURES".
 */
bool FCataclysmWarFieldGroupsTest::RunTest(const FString&)
{
	using namespace CataclysmWarFieldTest;

	constexpr int32 Dungeons = 6;
	constexpr int32 FloorsEach = 10;
	constexpr int32 Floors = Dungeons * FloorsEach;
	constexpr float CellsOfHalls = 968.0f;
	int32 Squads = 0;
	int32 WithNoRoom = 0;
	int32 InWhatStands = 0;
	int32 OffTheGround = 0;
	int32 NotReached = 0;
	int32 NoWayDown = 0;
	int32 WithTheBoss = 0;
	int32 NoGuard = 0;
	int32 GuardsElsewhere = 0;
	int32 NoBoss = 0;
	int32 Ground = 0;
	int32 Wanted = 0;
	int32 Placed = 0;
	float Worst = 1.0e9f;
	FString Emptiest;
	for (int32 Number = 0; Number < Floors; ++Number)
	{
		const int32 Seed = 500 + Number / FloorsEach;
		FCataclysmFloorBrief Brief;
		Brief.Cataclysm = ECataclysmType::War;
		Brief.FloorNumber = 1 + Number % FloorsEach;
		Brief.bBossAtTheExit = Brief.FloorNumber == FloorsEach;
		const FCataclysmFloorPlan Plan = FieldOf(Seed, Brief.FloorNumber, Brief.bBossAtTheExit);
		const FString Which = FString::Printf(TEXT("dungeon %d floor %d"), Seed, Brief.FloorNumber);
		if (!TestTrue(Which + TEXT(" is made"), Plan.IsBuilt() && !Plan.Field.IsEmpty()))
		{
			continue;
		}
		const TArray<int32> Far = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
		NoWayDown += Plan.IsFloor(Plan.Exit) && Far[Plan.IndexOf(Plan.Exit)] > 0 ? 0 : 1;
		const FCataclysmFloorPopulation People = FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief);
		for (const FIntPoint& Site : People.PackSites)
		{
			++Squads;
			WithNoRoom += HasRoomForAFight(Plan, Site) ? 0 : 1;
		}
		int32 Bosses = 0;
		int32 Ordinary = 0;
		// A WAR FLOOR'S BOSS HAS A SQUAD OF ITS OWN ROUND IT, of its own pack, and it stands in its strip (`FCataclysmFloorPopulator::Populate`, 2026-12-12).
		const FCataclysmEnemyPlacement* const Boss = People.Enemies.FindByPredicate([](const FCataclysmEnemyPlacement& One) { return One.bFloorBoss; });
		int32 Guards = 0;
		for (const FCataclysmEnemyPlacement& Enemy : People.Enemies)
		{
			const int32 At = Plan.IndexOf(Enemy.Cell);
			const bool bGuard = Boss && &Enemy != Boss && Enemy.Pack == Boss->Pack;
			Guards += bGuard ? 1 : 0;
			GuardsElsewhere += bGuard && !Plan.IsInBossRoom(Enemy.Cell) ? 1 : 0;
			OffTheGround += Plan.IsFloor(Enemy.Cell) && FCataclysmFieldPlan::IsOpen(Plan.Field.Cells[At]) ? 0 : 1;
			InWhatStands += Plan.BarredCells.Contains(Enemy.Cell) ? 1 : 0;
			NotReached += At != INDEX_NONE && Far[At] >= 0 ? 0 : 1;
			Bosses += Enemy.bFloorBoss ? 1 : 0;
			Ordinary += Enemy.bFloorBoss ? 0 : 1;
			NoBoss += Enemy.bFloorBoss && Enemy.Cell != Plan.Exit ? 1 : 0;
			WithTheBoss += !Enemy.bFloorBoss && !bGuard && Plan.IsInBossRoomOrItsWall(Enemy.Cell) ? 1 : 0;
		}
		NoGuard += Brief.bBossAtTheExit && Guards == 0 ? 1 : 0;
		if (Brief.bBossAtTheExit)
		{
			// FOUR CELLS EACH WAY WITH THE BOSS IN THEM, all of it ground of the last strip.
			bool bPlace = false;
			for (int32 Corner = 0; Corner < 16 && !bPlace; ++Corner)
			{
				const FIntPoint From = Plan.BossSpot - FIntPoint(Corner % 4, Corner / 4);
				bPlace = true;
				for (int32 Cell = 0; Cell < 16; ++Cell)
				{
					const FIntPoint At = From + FIntPoint(Cell % 4, Cell / 4);
					bPlace &= Plan.IsFloor(At) && Plan.IsInBossRoom(At);
				}
			}
			NoBoss += bPlace && Bosses == 1 ? 0 : 1;
		}
		Ground += Plan.FloorCount();
		Wanted += People.Wanted;
		Placed += Ordinary;
		const float Share = static_cast<float>(Ordinary) / FMath::Max(1, People.Wanted);
		if (Share < Worst)
		{
			Worst = Share;
			Emptiest = Which;
		}
	}
	const float Mean = static_cast<float>(Placed) / FMath::Max(1, Wanted);
	const float Planned = static_cast<float>(Wanted) / Floors;
	const float OfHalls = CellsOfHalls * FCataclysmFloorPopulator::EnemiesPerWalkableCell;
	AddInfo(FString::Printf(TEXT("FIELD CREATURES: %d floors, %.1f cells of ground a floor; planned %.1f a floor (halls %.1f), placed %.1f, %.3f of "
								 "the planned; the emptiest %.3f (%s); %d squads, %d with no free circle"),
							Floors, static_cast<float>(Ground) / Floors, Planned, OfHalls, static_cast<float>(Placed) / Floors, Mean, Worst,
							*Emptiest, Squads, WithNoRoom));
	TestTrue(TEXT("CONTROL: squads were planned and placed"), Wanted > 0 && Placed > 0 && Squads > 0);
	TestEqual(TEXT("**creatures in a trench, in something solid or past the brow**"), OffTheGround, 0);
	TestEqual(TEXT("**creatures that stand in a tent, a cart or the great sword**"), InWhatStands, 0);
	TestEqual(TEXT("**creatures that cannot be walked to**"), NotReached, 0);
	TestEqual(TEXT("**floors whose way down is not reached**"), NoWayDown, 0);
	TestEqual(TEXT("**last floors without one boss at the brow with 16 m of room**"), NoBoss, 0);
	TestEqual(TEXT("**nobody but its own guard waits in the strip kept for a boss**"), WithTheBoss, 0);
	TestEqual(TEXT("**last floors whose boss has no guard**"), NoGuard, 0);
	TestEqual(TEXT("**guards that stand outside that strip**"), GuardsElsewhere, 0);
	TestTrue(TEXT("**nine squads in ten have a free circle of 12 m**"), WithNoRoom * 10 <= Squads);
	TestTrue(FString::Printf(TEXT("**as many are planned as for halls (%.1f and %.1f)**"), Planned, OfHalls), FMath::Abs(Planned - OfHalls) <= OfHalls * 0.05f);
	TestTrue(FString::Printf(TEXT("**the floors hold 0.80 of the planned on average (%.3f)**"), Mean), Mean >= 0.80f);
	TestTrue(FString::Printf(TEXT("**and none under 0.70 (%.3f, %s)**"), Worst, *Emptiest), Worst >= 0.70f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldTakenCellsTest,
	"Cataclysm.WarField.ItsPlanSaysWhatIsStoodOnAndWhatRollsGoesRoundIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** 40 floors, every other one with a boss, as the game makes them: what stands on a field is worked out once and is in the plan. Prints "FIELD TAKEN". */
bool FCataclysmWarFieldTakenCellsTest::RunTest(const FString&)
{
	int32 Taken = 0, Barred = 0, NotTheSame = 0, NotBarred = 0, StillOpen = 0, NoWay = 0, Lost = 0, Ways = 0, Stops = 0;
	FString First;
	double Slowest = 0.0;
	for (int32 Seed = 1; Seed <= 40; ++Seed)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.Layout = ECataclysmFloorLayout::WarField;
		Request.bBossRoom = Seed % 2 == 0;
		const FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);
		if (!TestTrue(TEXT("a floor brings what stands on it"), Plan.FieldStands.IsValid()))
		{
			return false;
		}
		const double Before = FPlatformTime::Seconds();
		const FCataclysmFieldStanding Again = FCataclysmFieldStanding::Of(Plan);
		Slowest = FMath::Max(Slowest, (FPlatformTime::Seconds() - Before) * 1000.0);
		NotTheSame += Again.Taken == Plan.TakenCells && Again.Pieces.Num() == Plan.FieldStands->Pieces.Num() ? 0 : 1;
		Lost += &FCataclysmFieldStanding::For(Plan).Get() == Plan.FieldStands.Get() ? 0 : 1;
		Taken += Plan.TakenCells.Num();
		Barred += Plan.BarredCells.Num();
		FCataclysmFloorPlan Left = Plan;
		FCataclysmFieldStanding::CloseForWhatRolls(Left);
		for (const FIntPoint& Cell : Plan.TakenCells)
		{
			NotBarred += Plan.BarredCells.Contains(Cell) ? 0 : 1;
			StillOpen += Left.IsFloor(Cell) ? 1 : 0;
		}
		TArray<const FCataclysmGroundSolid*> Solids;
		for (const FCataclysmFieldSolid& Solid : Plan.FieldStands->Blocked)
		{
			Solids.Add(&Solid);
		}
		const TArray<FCataclysmWayFound> WagonWays = FCataclysmFloorWay::WaysToTheExit(Left, Left.Entrance);
		Ways += WagonWays.Num();
		Stops += CataclysmOpenGroundFixture::PlacesWhereAWagonStops(Left, WagonWays, Solids, First);
		NoWay += CataclysmOpenGroundFixture::ReachesTheStairs(Left, WagonWays) ? 0 : 1;
	}
	AddInfo(FString::Printf(TEXT("FIELD TAKEN: %.1f cells a floor are stood on and %.1f have no room for the widest creature; worked out in %.1f ms at most"), Taken / 40.0, Barred / 40.0, Slowest));
	TestTrue(TEXT("set-up: something stands on walked ground"), Taken > 200);
	TestEqual(TEXT("**floors where it is not what the plan says**"), NotTheSame, 0);
	TestEqual(TEXT("**floors where it is worked out a second time**"), Lost, 0);
	TestEqual(TEXT("**cells stood on where a creature may be placed**"), NotBarred, 0);
	TestEqual(TEXT("**cells stood on that a wagon rolls over**"), StillOpen, 0);
	TestEqual(TEXT("**floors where a wagon finds no way round**"), NoWay, 0);
	TestEqual(FString::Printf(TEXT("**places where a wagon would stand in something solid (%s)**"), *First), Stops, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldPiecesTest,
	"Cataclysm.WarField.ItsPiecesStandOnlyOnAFieldsFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A floor actor built as four fields one after another, as a town and as Halls. The fields share one actor, which keeps its models; the town takes its place with an
 * actor of its own; the Halls have none. Along every side where walked ground ends lies the edge no body passes. The ground is mud whose surface goes down into every
 * trench and is level where one walks, and every piece and every block of `FCataclysmFieldStanding` is put up once. Where they stand is for
 * `Cataclysm.FieldFloor.ItsPiecesStandWhereTheyMayAndStopABodyAtWhatOneSees`. Prints "FIELD PIECES".
 */
bool FCataclysmWarFieldPiecesTest::RunTest(const FString&)
{
	using namespace CataclysmWarFieldTest;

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
	const auto Grounds = [World]()
	{
		int32 Found = 0;
		for (TActorIterator<ACataclysmOpenGround> It(World); It; ++It)
		{
			Found += IsValid(*It) ? 1 : 0;
		}
		return Found;
	};

	for (const int32 Seed : {1, 2, 3, 4})
	{
		const FCataclysmFloorPlan Plan = FieldOf(Seed);
		const ACataclysmOpenGround* Before = Floor->OpenGround();
		const ACataclysmFieldGround* Pieces = Floor->Build(Plan) ? Cast<ACataclysmFieldGround>(Floor->OpenGround()) : nullptr;
		if (!TestNotNull(TEXT("a field is built with its own pieces"), Pieces))
		{
			return false;
		}
		TestTrue(TEXT("a following field keeps the actor and its models"), Seed == 1 || Pieces == Before);
		FCataclysmFloorPlan AsHalls = Plan;
		AsHalls.Layout = ECataclysmFloorLayout::Halls;
		TestEqual(TEXT("**its edge has a piece for every side and corner where walked ground ends**"),
				  Pieces->Edge->GetInstanceCount(), ACataclysmDungeonFloor::WallPiecesFor(AsHalls));
		TestFalse(TEXT("the floor's own ground is not drawn"), Floor->Ground->IsVisible());

		// THE GROUND'S OWN PARTS, and how high they lie in the middle of a trench's cell and of a walked one.
		int64 Ground = 0;
		for (const UStaticMeshComponent* const Part : Pieces->GroundParts())
		{
			Ground += Part && Part->GetStaticMesh() ? Part->GetStaticMesh()->GetNumTriangles(0) : 0;
		}
		const FCataclysmFieldSoil Soil = FCataclysmFieldSoil::Of(FCataclysmFieldTraces::Of(Plan, *FCataclysmFieldStanding::For(Plan)));
		int32 OpenSides = 0, Trenches = 0, Walked = 0, TooShallow = 0, NotLevel = 0;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				OpenSides += Plan.IsFloor(Cell) && Deep(Plan, Cell + Step) ? 1 : 0;
			}
			const float Height = Soil.HeightAt(FVector2f(FCataclysmFieldTraces::BeyondCm, FCataclysmFieldTraces::BeyondCm) + FVector2f(Cell.X + 0.5f, Cell.Y + 0.5f) * FCataclysmFloorGenerator::CellSizeCm);
			if (Plan.Field.Cells[Index] == ECataclysmFieldCell::Trench)
			{
				++Trenches;
				TooShallow += Height > -150.0f ? 1 : 0;
			}
			else if (Plan.IsFloor(Cell) && !Pieces->GetStanding().IsTaken(Cell) && Plan.Field.Cells[Index] == ECataclysmFieldCell::Mud)
			{
				++Walked;
				NotLevel += Height > 1.5f || Height < -9.0f ? 1 : 0;
			}
		}
		TestTrue(TEXT("set-up: there are open sides, trenches and walked cells"), OpenSides > 100 && Trenches > 60 && Walked > 500);
		TestTrue(TEXT("**the ground itself stands**"), Pieces->GroundParts().Num() > 0 && Ground > 200000);
		TestEqual(TEXT("**cells of a trench that are not a metre and a half deep**"), TooShallow, 0);
		TestEqual(TEXT("**walked cells that are not level**"), NotLevel, 0);

		// WHAT STANDS: each piece once, with the flames of its fires, and each block once.
		const FCataclysmFieldStanding& Standing = Pieces->GetStanding();
		const TConstArrayView<FCataclysmFieldPieceRow> Rows = CataclysmFieldPieces::All();
		int32 Wanted = 0, WithModel = 0, Low = 0, High = 0, Closed = 0;
		for (const FCataclysmFieldStood& One : Standing.Pieces)
		{
			const bool bModel = CataclysmFieldPieces::ModelOf(Rows[One.Row]) != nullptr;
			WithModel += bModel ? 1 : 0;
			Wanted += bModel ? 1 : 0;
			for (const FCataclysmFieldPieceFire& Fire : Rows[One.Row].Fires)
			{
				Wanted += CataclysmFieldPieces::ModelOf(*CataclysmFieldPieces::Find(Fire.Flames)) ? 1 : 0;
			}
		}
		for (const FCataclysmFieldSolid& Solid : Standing.Blocked)
		{
			(!Solid.IsAStopOfItsOwn() ? Closed : Solid.Size.Z < FCataclysmGroundSolid::ShotsPassBelowCm ? Low : High) += 1;
		}
		AddInfo(FString::Printf(TEXT("FIELD PIECES: seed %d: %d of the edge, %lld triangles of ground, %lld in all, %d pieces, %d blocks a shot passes, %d on walked ground, %d others"), Seed, Pieces->Edge->GetInstanceCount(), Ground,
								Pieces->TriangleCount(), Pieces->PiecesUp(), Low, High, Closed));
		if (WithModel < Standing.Pieces.Num())
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("%d of %d pieces have no model here: tools/generate_war_pieces.py makes them"), Standing.Pieces.Num() - WithModel, Standing.Pieces.Num()));
		}
		TestEqual(TEXT("**every piece with a model stands once**"), Pieces->PiecesUp(), Wanted);
		TestEqual(TEXT("**blocks a shot passes**"), Pieces->LowStops->GetInstanceCount(), Low);
		TestEqual(TEXT("**blocks on walked ground**"), Pieces->HighStops->GetInstanceCount(), High);
		TestEqual(TEXT("**all other blocks**"), Pieces->Solids->GetInstanceCount(), Closed);
		int32 MayMove = 0;
		TInlineComponentArray<UPrimitiveComponent*> Parts(Pieces);
		for (const UPrimitiveComponent* Part : Parts)
		{
			MayMove += Part->Mobility == EComponentMobility::Static ? 0 : 1;
		}
		TestEqual(TEXT("none of its pieces may move"), MayMove, 0);
	}

	TestTrue(TEXT("a town is built"), Floor->Build(Made(ECataclysmFloorLayout::VoidTown, 1)));
	TestTrue(TEXT("**with a town's pieces and not the field's**"),
			 Floor->OpenGround() != nullptr && Floor->OpenGround()->IsA<ACataclysmTownGround>());
	TestEqual(TEXT("and only those"), Grounds(), 1);
	TestTrue(TEXT("Halls are built"), Floor->Build(Made(ECataclysmFloorLayout::Halls, 3)));
	TestNull(TEXT("**Halls have neither**"), Floor->OpenGround());
	TestEqual(TEXT("and none is left in the world"), Grounds(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldEdgeTest,
	"Cataclysm.WarField.ATrenchStopsAWalkAndAPushAndLetsAShotAndALeapOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Across a trench one cell wide: everything `CataclysmOpenGroundFixture::TheEdgeHolds` asks. */
bool FCataclysmWarFieldEdgeTest::RunTest(const FString&)
{
	using namespace CataclysmWarFieldTest;

	const FBrokenGround Break(ECataclysmFloorLayout::WarField);
	if (!TestTrue(TEXT("set-up: a field with ground on both sides of a trench"), Break.bFound))
	{
		return false;
	}
	TheEdgeHolds(*this, Break);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldRefusedLeapTest,
	"Cataclysm.WarField.ALeapIntoATrenchCostsNothingAndAShortClickOverOneWalksToGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Everything `CataclysmOpenGroundFixture::ALeapWithNoGroundCostsNothing` asks, at a trench. */
bool FCataclysmWarFieldRefusedLeapTest::RunTest(const FString&)
{
	using namespace CataclysmWarFieldTest;

	const FBrokenGround Break(ECataclysmFloorLayout::WarField);
	if (!TestTrue(TEXT("set-up: a field with ground on both sides of a trench"), Break.bFound))
	{
		return false;
	}
	ALeapWithNoGroundCostsNothing(*this, Break);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldThingsTest,
	"Cataclysm.WarField.WhatIsDroppedOrSummonedOverATrenchLiesOnGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Everything `CataclysmOpenGroundFixture::WhatIsDroppedLiesOnGround` asks, at a trench. */
bool FCataclysmWarFieldThingsTest::RunTest(const FString&)
{
	using namespace CataclysmWarFieldTest;

	const FBrokenGround Break(ECataclysmFloorLayout::WarField);
	if (!TestTrue(TEXT("set-up: a field with ground on both sides of a trench"), Break.bFound))
	{
		return false;
	}
	WhatIsDroppedLiesOnGround(*this, Break);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldLineTest,
	"Cataclysm.WarField.TheConsoleLineWalksABattlefieldOfWar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "2 77" begins a run that faces only War and walks a dungeon of it whose every floor is a field, with creatures on the
 * floor and none of them over a trench. A line that is not understood is answered with how this one is written. Prints
 * "FIELD LINE".
 */
bool FCataclysmWarFieldLineTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
	World->SetGameInstance(Instance);
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestNotNull(TEXT("set-up: a dungeon game mode"), Mode))
	{
		return false;
	}
	const FString Why = FCataclysmOpenDungeon::OpenAPlace(World, ECataclysmDungeonPlace::WarField, {TEXT("nine")});
	TestTrue(FString::Printf(TEXT("a word it does not know is named, and how the line is written: %s"), *Why),
			 Why.Contains(TEXT("nine"))
				 && Why.Contains(FCataclysmOpenDungeon::PlaceUsageText(ECataclysmDungeonPlace::WarField))
				 && Why.Contains(TEXT("Cataclysm.WarField")));
	const FString Said =
		FCataclysmOpenDungeon::OpenAPlace(World, ECataclysmDungeonPlace::WarField, {TEXT("2"), TEXT("77")});
	const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone=*/false);
	const FCataclysmDungeon* Walked = Run ? Run->FindDungeon(Mode->EmpireDungeonId) : nullptr;
	if (!TestNotNull(TEXT("a dungeon is walked"), Walked))
	{
		return false;
	}
	TestTrue(TEXT("War sent it"), Walked->Cataclysm == ECataclysmType::War);
	TestTrue(TEXT("**the dungeon is marked as a battlefield**"), Walked->Place == ECataclysmDungeonPlace::WarField);
	int32 Fields = 0;
	for (int32 Floor = 1; Floor <= Walked->Floors; ++Floor)
	{
		Fields += FCataclysmDungeonFloorRules::BriefFor(Mode->DungeonIdentity(), Floor).Layout
			== ECataclysmFloorLayout::WarField ? 1 : 0;
	}
	TestEqual(TEXT("**every floor of it is a field**"), Fields, Walked->Floors);
	const ACataclysmDungeonFloor* Built = ACataclysmDungeonFloor::FindWithAnOpenEdge(World);
	if (!TestNotNull(TEXT("and so is the floor that was built"), Built))
	{
		return false;
	}
	TestTrue(TEXT("with a field's pieces"), Built->OpenGround() && Built->OpenGround()->IsA<ACataclysmFieldGround>());
	int32 Creatures = 0;
	int32 OffTheGround = 0;
	for (TActorIterator<ACataclysmEnemyCharacter> It(World); It; ++It)
	{
		++Creatures;
		OffTheGround += Built->HasGroundUnder(It->GetActorLocation()) ? 0 : 1;
	}
	AddInfo(FString::Printf(TEXT("FIELD LINE: %s | %d creatures"), *Said, Creatures));
	TestTrue(TEXT("with creatures on it"), Creatures > 0);
	TestEqual(TEXT("**none of them over a trench**"), OffTheGround, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldWhichTest,
	"Cataclysm.WarField.TwoInThreeOfWarsOrdinaryDungeonsAreTheFieldAndAFloorComesBackTheSame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Of 3,000 ordinary dungeons of War about two in three are the battlefield, and every Quest dungeon of War, its siege; a Horde, a fallen
 * city, the Cataclysm's own dungeon and another Cataclysm's dungeons never are. A FLOOR COMES FROM THE DUNGEON'S SEED AND THE FLOOR'S
 * NUMBER ALONE, so a run loaded again, whose dungeon keeps its place and its seed, stands on the same floor: the same cells,
 * trenches, engines, start and way down. Prints "FIELD OF".
 */
bool FCataclysmWarFieldWhichTest::RunTest(const FString&)
{
	using namespace CataclysmWarFieldTest;

	constexpr int32 Many = 3000;
	constexpr int32 Mask = 0x2A5F31C7;
	constexpr ECataclysmDungeonPlace AsAField = ECataclysmDungeonPlace::WarField;
	FCataclysmDungeon Dungeon;
	int32 AreFields = 0;
	int32 Changed = 0;
	int32 Wrong = 0;
	for (int32 Id = 0; Id < Many; ++Id)
	{
		Dungeon.DungeonId = Id;
		Dungeon.Cataclysm = ECataclysmType::War;
		Dungeon.Type = ECataclysmDungeonType::Basic;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		const ECataclysmDungeonPlace Place = Dungeon.PlaceItIsMadeAs(Mask);
		AreFields += Place == AsAField ? 1 : 0;
		Wrong += Place != AsAField && Place != ECataclysmDungeonPlace::Carved ? 1 : 0;
		Changed += Dungeon.PlaceItIsMadeAs(Mask) != Place ? 1 : 0;
		Dungeon.SubType = ECataclysmDungeonSubType::Horde;
		Wrong += Dungeon.PlaceItIsMadeAs(Mask) == AsAField ? 1 : 0;
		Dungeon.SubType = ECataclysmDungeonSubType::Siege;
		for (const ECataclysmDungeonType Type : {ECataclysmDungeonType::Quest, ECataclysmDungeonType::FallenCity, ECataclysmDungeonType::Cataclysm})
		{
			Dungeon.Type = Type;
			// ITS QUEST DUNGEON IS THE SIEGE, every floor of it a field, since 2027-01-01.
			Wrong += (Dungeon.PlaceItIsMadeAs(Mask) == AsAField) != (Type == ECataclysmDungeonType::Quest) ? 1 : 0;
		}
		Dungeon.Type = ECataclysmDungeonType::Basic;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		for (const ECataclysmType Sender : {ECataclysmType::None, ECataclysmType::Demonic, ECataclysmType::Void, ECataclysmType::Death})
		{
			Dungeon.Cataclysm = Sender;
			Wrong += Dungeon.PlaceItIsMadeAs(Mask) == AsAField ? 1 : 0;
		}
	}
	AddInfo(FString::Printf(TEXT("FIELD OF %d ordinary dungeons of War: %d"), Many, AreFields));
	TestTrue(TEXT("**about two in three are the battlefield**"), FMath::Abs(AreFields - Many * 2 / 3) < Many / 25);
	TestEqual(TEXT("the same when asked again"), Changed, 0);
	TestEqual(TEXT("**none of another kind but its Quest dungeons, none of another Cataclysm, and no other place for War**"), Wrong, 0);

	// A FLOOR MADE AGAIN.
	int32 Another = 0;
	int32 SameAsTheNext = 0;
	for (int32 Seed = 1; Seed <= 12; ++Seed)
	{
		const bool bBoss = Seed % 3 == 0;
		const FCataclysmFloorPlan First = FieldOf(Seed, 3, bBoss);
		const FCataclysmFloorPlan Next = FieldOf(Seed, 4, bBoss);
		const FCataclysmFloorPlan Again = FieldOf(Seed, 3, bBoss);
		const bool bSame = First.Seed == Again.Seed && First.Cells == Again.Cells && First.Field.Cells == Again.Field.Cells
			&& First.Field.Pits == Again.Field.Pits && First.Field.Tents == Again.Field.Tents && First.Field.Sword == Again.Field.Sword
			&& First.Entrance == Again.Entrance && First.Exit == Again.Exit && First.BossSpot == Again.BossSpot;
		Another += bSame ? 0 : 1;
		SameAsTheNext += First.Cells == Next.Cells ? 1 : 0;
	}
	TestEqual(TEXT("**floors that came out otherwise when they were made again**"), Another, 0);
	TestEqual(TEXT("CONTROL: the next floor is another one"), SameAsTheNext, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldWayDownTest,
	"Cataclysm.WarField.AFloorIsLeftByItsWayDownAndTheLastOneHasItsBossAtTheBrow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A dungeon of three floors whose floors are fields, with nothing of the empire in it: the way down stands on the ground where the
 * plan has it, taking it leads to floor 2, which is another field, and one field stands, not two. The last floor has one creature
 * in its last strip, the boss. HALLS AFTER IT have no field. Prints "FIELD WAY DOWN".
 */
bool FCataclysmWarFieldWayDownTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const auto FieldsStanding = [World]()
	{
		int32 Standing = 0;
		for (TActorIterator<ACataclysmFieldGround> It(World); It; ++It)
		{
			Standing += IsValid(*It) && !It->IsActorBeingDestroyed() ? 1 : 0;
		}
		return Standing;
	};
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestNotNull(TEXT("set-up: a dungeon game mode"), Mode))
	{
		return false;
	}
	Mode->Layout = ECataclysmFloorLayout::WarField;
	Mode->DungeonSeed = 77;
	Mode->TotalFloors = 3;
	Mode->GoToFloor(1);
	const ACataclysmDungeonFloor* First = Mode->CurrentFloor;
	if (!TestTrue(TEXT("**the first floor is a field**"), First && First->GetPlan().Layout == ECataclysmFloorLayout::WarField && First->IsBuilt()))
	{
		return false;
	}
	const int32 FirstSeed = First->GetPlan().Seed;
	const TArray<ECataclysmFloorCell> FirstCells = First->GetPlan().Cells;
	TestEqual(TEXT("one field stands"), FieldsStanding(), 1);
	TestTrue(TEXT("**the way down stands where the plan has it, on ground**"),
			 Mode->Stairs && First->GetPlan().IsFloor(First->GetPlan().Exit) && FVector::Dist2D(Mode->Stairs->GetActorLocation(), First->ExitWorld()) < 1.0);

	const TArray<FName> Sealed = Mode->StairsSealedBy();
	TestTrue(FString::Printf(TEXT("nothing seals it (%s)"), Sealed.IsEmpty() ? TEXT("nothing") : *Sealed[0].ToString()), Sealed.IsEmpty());
	Mode->HandleStairsTaken();
	TestEqual(TEXT("**taking it leads to floor 2**"), Mode->FloorNumber, 2);
	TestEqual(TEXT("**as one floor descended**"), Mode->FloorsDescended, 1);
	const ACataclysmDungeonFloor* Second = Mode->CurrentFloor;
	TestTrue(TEXT("**which is another field**"),
			 Second && Second->GetPlan().Layout == ECataclysmFloorLayout::WarField && Second->GetPlan().Cells != FirstCells);
	TestEqual(TEXT("**and one field stands, not two**"), FieldsStanding(), 1);

	Mode->GoToFloor(3);
	const ACataclysmDungeonFloor* Last = Mode->CurrentFloor;
	if (TestTrue(TEXT("**the last floor is a field with a place for its boss**"),
				 Last && Last->GetPlan().Layout == ECataclysmFloorLayout::WarField && Last->GetPlan().HasBossRoom()))
	{
		int32 AtTheBrow = 0;
		for (TActorIterator<ACataclysmEnemyCharacter> It(World); It; ++It)
		{
			AtTheBrow += IsValid(*It) && Last->GetPlan().IsInBossRoom(Last->CellOfWorld(It->GetActorLocation())) ? 1 : 0;
		}
		TestEqual(TEXT("**one creature waits at the brow: the boss**"), AtTheBrow, 1);
	}

	Mode->Layout = ECataclysmFloorLayout::Halls;
	Mode->GoToFloor(2);
	const ACataclysmDungeonFloor* Halls = Mode->CurrentFloor;
	TestTrue(TEXT("set-up: the next floor is halls"), Halls && Halls->GetPlan().Layout == ECataclysmFloorLayout::Halls);
	TestEqual(TEXT("**no field stands over halls**"), FieldsStanding(), 0);
	AddInfo(FString::Printf(TEXT("FIELD WAY DOWN: floor 1 of seed %d, down to another field, the last with its boss, then halls"), FirstSeed));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldMapTest,
	"Cataclysm.WarField.ItsMapDrawsTrenchesDarkAndNothingPastTheBrow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** On a field seen whole every walked cell, the ways among them, is in the pale runs, every trench and solid thing in the dark ones, the plain in neither. */
bool FCataclysmWarFieldMapTest::RunTest(const FString&)
{
	using namespace CataclysmWarFieldTest;

	const FCataclysmFloorPlan Plan = FieldOf(5);
	TBitArray<> Seen(true, Plan.Width * Plan.Height);
	TMap<FIntPoint, int32> Drawn;
	constexpr int32 Pale = 1;
	constexpr int32 Dark = 100;
	const auto Mark = [&Drawn](const TArray<FCataclysmFloorMapRun>& Runs, int32 As)
	{
		for (const FCataclysmFloorMapRun& Run : Runs)
		{
			for (int32 Y = Run.FirstY; Y <= Run.LastY; ++Y)
			{
				Drawn.FindOrAdd(FIntPoint(Run.X, Y)) += As;
			}
		}
	};
	Mark(UCataclysmFloorMap::RunsOf(Plan, Seen), Pale);
	Mark(UCataclysmFloorMap::HouseRunsOf(Plan, Seen), Dark);
	int32 Wrong = 0;
	int32 Trench = 0;
	int32 Ways = 0;
	int32 Plain = 0;
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		const FIntPoint Cell = Plan.CellAt(Index);
		const ECataclysmFieldCell Kind = Plan.Field.Cells[Index];
		const int32 Expected = Plan.IsFloor(Cell) ? Pale : Kind == ECataclysmFieldCell::Plain ? 0 : Dark;
		Trench += Kind == ECataclysmFieldCell::Trench ? 1 : 0;
		Ways += Kind == ECataclysmFieldCell::Boards || Kind == ECataclysmFieldCell::Filled ? 1 : 0;
		Plain += Kind == ECataclysmFieldCell::Plain ? 1 : 0;
		Wrong += Drawn.FindRef(Cell) == Expected ? 0 : 1;
	}
	TestTrue(TEXT("CONTROL: the field has trenches, ways over them and the plain"), Trench > 0 && Ways > 0 && Plain > 0);
	TestEqual(TEXT("**cells drawn as something else than they are**"), Wrong, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldSquadGoalTest,
	"Cataclysm.WarField.ASquadsCentreIsLedRoundEveryTrenchAndNoPlaceOfItLiesInOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The rule alone, on twelve fields, at every trench: the squad's centre stands before it and its target half a metre behind it, so
 * that the place a swing's reach before the target lies in the trench. Led as `StepFormation` leads it, a quarter of a cell at a
 * time, the centre comes within that reach of the target on the target's side and is never over the trench, and of 24 places round
 * it none is off the ground. CONTROL: without the rule the goal is in the trench. Prints "FIELD SQUAD GOALS".
 */
bool FCataclysmWarFieldSquadGoalTest::RunTest(const FString&)
{
	using namespace CataclysmWarFieldTest;
	using Rules = FCataclysmWarFormationRules;

	/** The Shieldbearer's swing against the player, in cells: about two metres. */
	constexpr double Hold = 0.5;
	constexpr int32 MostSteps = 400;
	int32 Asked = 0;
	int32 InTheTrench = 0;
	int32 NotThere = 0;
	int32 OffTheGround = 0;
	int32 PlacesOff = 0;
	int32 LongestWalk = 0;
	for (int32 Seed = 1; Seed <= 12; ++Seed)
	{
		const FCataclysmFloorPlan Plan = FieldOf(Seed);
		const auto IsGround = [&Plan](const FVector2D& At)
		{
			return Plan.IsFloor(FIntPoint(FMath::FloorToInt(At.X), FMath::FloorToInt(At.Y)));
		};
		for (const FCataclysmFieldTrench& Trench : Plan.Field.Trenches)
		{
			for (int32 Y = 3; Y < Plan.Height - 3; Y += 5)
			{
				FVector2D Centre(Trench.X - 0.5, Y + 0.5);
				const FVector2D Target(Trench.X + 1.125, Y + 0.5);
				if (!IsGround(Centre) || !IsGround(Target) || IsGround(FVector2D(Trench.X + 0.5, Y + 0.5)))
				{
					continue;
				}
				++Asked;
				const auto PlainGoal = [&Target, Hold](const FVector2D& From) { return Target - (Target - From).GetSafeNormal() * Hold; };
				InTheTrench += IsGround(PlainGoal(Centre)) ? 0 : 1;
				float Yaw = 0.0f;
				int32 Step = 0;
				for (; Step < MostSteps && !(Centre.X > Trench.X + 1.0 && FVector2D::Distance(Centre, Target) <= Hold + 0.3); ++Step)
				{
					const FVector2D Goal = Rules::GoalOnGround(Plan, PlainGoal(Centre), Target);
					Rules::StepAnchor(Centre, Yaw, Rules::AimOnTheGrid(Plan, Centre, Goal), 0.0f, /*a cell a second*/ 1.0f, 0.25f);
					OffTheGround += IsGround(Centre) ? 0 : 1;
					for (int32 Place = 0; Place < 24; ++Place)
					{
						const double Angle = UE_DOUBLE_TWO_PI * (Place % 8) / 8.0;
						const FVector2D At = Centre + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * (0.4 + 0.6 * (Place / 8));
						PlacesOff += IsGround(Rules::PlaceOnGround(Plan, Centre, At)) ? 0 : 1;
					}
				}
				NotThere += Step < MostSteps ? 0 : 1;
				LongestWalk = FMath::Max(LongestWalk, Step);
			}
		}
	}
	AddInfo(FString::Printf(TEXT("FIELD SQUAD GOALS: %d places behind a trench, %d of them with the line's own goal in it; the longest walk %d "
								 "steps of a metre"),
							Asked, InTheTrench, LongestWalk));
	TestTrue(TEXT("set-up: at least a hundred places were asked"), Asked >= 100);
	TestEqual(TEXT("CONTROL: at each the line's own goal lies in the trench"), InTheTrench, Asked);
	TestEqual(TEXT("**squads that never came to their target**"), NotThere, 0);
	TestEqual(TEXT("**steps on which the centre was over a trench**"), OffTheGround, 0);
	TestEqual(TEXT("**places of a squad off the ground**"), PlacesOff, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldSquadGroupTest,
	"Cataclysm.WarField.NoPlaceOfASquadLiesUnderAGroupOrFartherAwayThanItWas",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The rule alone, on twelve fields. At every group that stands: the target half a metre behind it, the squad's centre led there from
 * its other side as `StepFormation` leads it; the centre comes to the target, and then none of 24 places round it lies under a group
 * or off the ground. And over some ten thousand places of the same fields, from any free cell up to three cells out: the answer is
 * never farther from the centre than the place was, so nobody is sent away. Prints "FIELD SQUAD PLACES".
 */
bool FCataclysmWarFieldSquadGroupTest::RunTest(const FString&)
{
	using namespace CataclysmWarFieldTest;
	using Rules = FCataclysmWarFormationRules;

	constexpr double Hold = 0.5;
	constexpr int32 MostSteps = 200;
	int32 Groups = 0;
	int32 GoalsUnder = 0;
	int32 NotThere = 0;
	int32 Under = 0;
	int32 PlainlyUnder = 0;
	int32 Asked = 0;
	int32 Moved = 0;
	int32 SentAway = 0;
	double Farthest = 0.0;
	for (int32 Seed = 1; Seed <= 12; ++Seed)
	{
		const FCataclysmFloorPlan Plan = FieldOf(Seed);
		const auto IsFree = [&Plan](const FVector2D& At)
		{
			const FIntPoint Cell(FMath::FloorToInt(At.X), FMath::FloorToInt(At.Y));
			return Plan.IsFloor(Cell) && !Plan.TakenCells.Contains(Cell);
		};
		const TSharedRef<const FCataclysmFieldStanding> Stands = FCataclysmFieldStanding::For(Plan);
		for (const FCataclysmFieldPlaced& Group : Stands->Groups)
		{
			const double Middle = 0.5 * (Group.Cells.Min.Y + Group.Cells.Max.Y);
			FVector2D Centre(Group.Cells.Min.X - 1.5, Middle);
			const FVector2D Target(Group.Cells.Max.X + 0.125, Middle);
			if (!FCataclysmFieldStanding::IsUpright(Group.Kind) || !IsFree(Centre) || !IsFree(Target))
			{
				continue;
			}
			++Groups;
			const auto PlainGoal = [&Target, Hold](const FVector2D& From) { return Target - (Target - From).GetSafeNormal() * Hold; };
			GoalsUnder += IsFree(PlainGoal(Centre)) ? 0 : 1;
			float Yaw = 0.0f;
			int32 Step = 0;
			for (; Step < MostSteps && !(IsFree(Centre) && FVector2D::Distance(Centre, Target) <= Hold + 0.3); ++Step)
			{
				const FVector2D Goal = Rules::GoalOnGround(Plan, PlainGoal(Centre), Target);
				Rules::StepAnchor(Centre, Yaw, Rules::AimOnTheGrid(Plan, Centre, Goal), 0.0f, /*a cell a second*/ 1.0f, 0.25f);
			}
			NotThere += Step < MostSteps ? 0 : 1;
			for (int32 Place = 0; Place < 24; ++Place)
			{
				const double Angle = UE_DOUBLE_TWO_PI * (Place % 8) / 8.0;
				const FVector2D At = Centre + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * (0.4 + 0.6 * (Place / 8));
				PlainlyUnder += IsFree(At) ? 0 : 1;
				Under += IsFree(Rules::PlaceOnGround(Plan, Centre, At)) ? 0 : 1;
			}
		}
		FRandomStream Luck(Seed);
		for (int32 Try = 0; Try < 1500; ++Try)
		{
			const FVector2D From(Luck.FRandRange(0.0f, static_cast<float>(Plan.Width)), Luck.FRandRange(0.0f, static_cast<float>(Plan.Height)));
			const double Angle = UE_DOUBLE_TWO_PI * Luck.FRand();
			const FVector2D At = From + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * (3.0 * Luck.FRand());
			if (!IsFree(From))
			{
				continue;
			}
			const FVector2D Answer = Rules::PlaceOnGround(Plan, From, At);
			const double Off = FVector2D::Distance(At, Answer);
			++Asked;
			Moved += Off > 0.01 ? 1 : 0;
			SentAway += FVector2D::Distance(From, Answer) > FVector2D::Distance(From, At) + 0.01 ? 1 : 0;
			Under += IsFree(Answer) ? 0 : 1;
			Farthest = FMath::Max(Farthest, Off);
		}
	}
	AddInfo(FString::Printf(TEXT("FIELD SQUAD PLACES: %d groups with the target behind, %d of the line's own goals under them, %d of %d places round it; "
								 "of %d places anywhere %d moved, by at most %.1f m"),
							Groups, GoalsUnder, PlainlyUnder, 24 * Groups, Asked, Moved, 4.0 * Farthest));
	TestTrue(TEXT("set-up: thirty groups and ten thousand places were asked"), Groups >= 30 && Asked >= 10000 && Moved > 100);
	TestTrue(TEXT("CONTROL: the line's own goal lies under a group, and so do places"), GoalsUnder == Groups && PlainlyUnder > 20);
	TestEqual(TEXT("**squads that never came to their target**"), NotThere, 0);
	TestEqual(TEXT("**places under a group or off the ground**"), Under, 0);
	TestEqual(TEXT("**places farther from the centre than they were**"), SentAway, 0);
	TestTrue(TEXT("**nobody is sent more than twelve metres from his place**"), Farthest <= 3.01);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
