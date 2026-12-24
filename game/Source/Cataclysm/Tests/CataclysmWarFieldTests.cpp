// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmEnemyCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFieldGround.h"
#include "Dungeon/CataclysmFieldPlan.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Dungeon/CataclysmTownGround.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Tests/CataclysmOpenGroundFixture.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * War's field, step 1 of 3: a battlefield with trenches across it (`docs/DECISIONS.md`, 2026-12-23). The plan over 200 seeds,
 * what is put up from it, the edge of a trench, and the console line `Cataclysm.WarField`.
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
	"Cataclysm.WarField.WarsSquadsStandWhereThereIsRoomAndTheFieldIsAsFullAsAnyFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Sixty fields with War's own creatures, the last strip kept for a boss: every creature on walked ground, none behind the
 * last trench, at least nine squads in ten round a free circle of 12 m, and each field holds three quarters of its number or
 * more. Prints "FIELD GROUPS".
 */
bool FCataclysmWarFieldGroupsTest::RunTest(const FString&)
{
	using namespace CataclysmWarFieldTest;

	FCataclysmFloorBrief Brief;
	Brief.Cataclysm = ECataclysmType::War;
	int32 Squads = 0;
	int32 WithNoRoom = 0;
	int32 OffTheGround = 0;
	int32 WithTheBoss = 0;
	int32 Wanted = 0;
	int32 Placed = 0;
	float Worst = 1.0f;
	for (int32 Seed = 1; Seed <= 60; ++Seed)
	{
		const FCataclysmFloorPlan Plan = FieldOf(Seed, 1, /*bBossRoom=*/true);
		const FCataclysmFloorPopulation People = FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief);
		for (const FIntPoint& Site : People.PackSites)
		{
			++Squads;
			WithNoRoom += HasRoomForAFight(Plan, Site) ? 0 : 1;
		}
		for (const FCataclysmEnemyPlacement& Enemy : People.Enemies)
		{
			OffTheGround += Plan.IsFloor(Enemy.Cell) ? 0 : 1;
			WithTheBoss += Plan.IsInBossRoomOrItsWall(Enemy.Cell) ? 1 : 0;
		}
		Wanted += People.Wanted;
		Placed += People.Enemies.Num();
		Worst = FMath::Min(Worst, static_cast<float>(People.Enemies.Num()) / FMath::Max(1, People.Wanted));
	}
	AddInfo(FString::Printf(TEXT("FIELD GROUPS: 60 fields, %d squads, %d with no free circle; wanted %d, placed %d, the emptiest "
								 "%.2f of its number"),
							Squads, WithNoRoom, Wanted, Placed, Worst));
	TestTrue(TEXT("set-up: squads were placed"), Squads > 0);
	TestEqual(TEXT("**creatures on ground nobody walks on**"), OffTheGround, 0);
	TestTrue(TEXT("**nine squads in ten have a free circle of 12 m**"), WithNoRoom * 10 <= Squads);
	TestEqual(TEXT("nothing waits in the strip kept for a boss"), WithTheBoss, 0);
	TestTrue(TEXT("**the emptiest holds three quarters of its number**"), Worst >= 0.75f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarFieldPiecesTest,
	"Cataclysm.WarField.ItsPiecesStandOnlyOnAFieldsFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A floor actor built as a field, as another field, as a town and as Halls. The field's actor is there for the two fields, the
 * same one; the town takes its place with an actor of its own; the Halls have neither. A rim lies along every side where
 * walked ground ends at a trench or at the brow, and every way has its boards or its filled ground. No solid thing stands on a
 * walked cell, and a thing with walked ground straight behind it, as the camera sees it, is low. Prints "FIELD PIECES".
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

		int32 OpenSides = 0;
		int32 Boarded = 0;
		int32 Filled = 0;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			Boarded += Plan.Field.Cells[Index] == ECataclysmFieldCell::Boards ? 1 : 0;
			Filled += Plan.Field.Cells[Index] == ECataclysmFieldCell::Filled ? 1 : 0;
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				OpenSides += Plan.IsFloor(Cell) && Deep(Plan, Cell + Step) ? 1 : 0;
			}
		}
		TestTrue(TEXT("set-up: there are open sides and boarded cells"), OpenSides > 100 && Boarded > 0);
		TestEqual(TEXT("**a rim along every side where walked ground ends in the open**"),
				  Pieces->PieceCount(ECataclysmFieldPiece::Rim), OpenSides);
		TestEqual(TEXT("**eight boards on every boarded cell**"), Pieces->PieceCount(ECataclysmFieldPiece::Board), Boarded * 8);
		TestEqual(TEXT("and filled ground on every filled one"), Pieces->PieceCount(ECataclysmFieldPiece::Filled), Filled);
		TestEqual(TEXT("**the sword's three parts, or none**"), Pieces->PieceCount(ECataclysmFieldPiece::Sword),
				  Plan.Field.HasSword() ? 3 : 0);
		TestEqual(TEXT("a weapon in every pit"), Pieces->PieceCount(ECataclysmFieldPiece::Weapon), 4);

		int32 OnWalkedGround = 0;
		int32 HighBefore = 0;
		const TArray<FCataclysmFieldSolid> Solids = ACataclysmFieldGround::SolidsOf(Plan);
		for (const FCataclysmFieldSolid& Solid : Solids)
		{
			// THE FOUR CORNERS, a centimetre in: a solid may end where its cells do.
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				const FVector Off((Corner % 2 ? 0.5 : -0.5) * (Solid.Size.X - 2.0), (Corner / 2 ? 0.5 : -0.5) * (Solid.Size.Y - 2.0), 0.0);
				OnWalkedGround += Plan.IsFloor(Floor->CellOfWorld(Solid.Foot + Off)) ? 1 : 0;
			}
			const FVector Behind =
				Solid.Foot + FVector(Solid.Size.X * 0.5 + FCataclysmFloorGenerator::CellSizeCm * 0.5, 0.0, 0.0);
			HighBefore +=
				Solid.Size.Z > ACataclysmOpenGround::LowCm + 1.0f && Plan.IsFloor(Floor->CellOfWorld(Behind)) ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("FIELD PIECES: seed %d: %d of the edge, %d solid, %lld triangles, %d of the rim"), Seed,
								Pieces->Edge->GetInstanceCount(), Solids.Num(), Pieces->TriangleCount(), OpenSides));
		TestTrue(TEXT("set-up: solid things stand"), Solids.Num() > 50);
		TestEqual(TEXT("**corners of solid things on walked ground**"), OnWalkedGround, 0);
		TestEqual(TEXT("**high things with walked ground straight behind them**"), HighBefore, 0);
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

#endif // WITH_AUTOMATION_TESTS
