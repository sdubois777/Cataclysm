// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dungeon/CataclysmArenaGate.h"
#include "Dungeon/CataclysmBreakablePillar.h"
#include "Dungeon/CataclysmColosseumShape.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmRoundMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "ProceduralMeshComponent.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for the geometry a dungeon floor is built out of.
 *
 * WHAT THESE COVER AND WHAT THEY CANNOT. Every one of them asks where a block
 * is, not what it looks like. The automation harness runs with `-nullrhi`, so
 * nothing here has been rendered and none of these would notice a floor that is
 * the wrong colour, unlit, or invisible. What they do notice is a floor whose
 * walkable surface is not the same set of cells the generator's tests measured,
 * which is the fault that would make every guarantee in
 * `CataclysmFloorGeneratorTests.cpp` stop meaning anything.
 *
 * They also do not cover navigation. Whether a character can path across this
 * geometry is the next piece of work and needs a running editor to answer.
 */

namespace CataclysmDungeonFloorTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	FCataclysmFloorPlan PlanFor(int32 Seed, ECataclysmFloorLayout Layout)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = 1;
		Request.Layout = Layout;
		return FCataclysmFloorGenerator::Generate(Request);
	}

	/** Every layout, so a sweep cannot miss one. */
	TArray<ECataclysmFloorLayout> EveryLayout()
	{
		TArray<ECataclysmFloorLayout> Out;
		for (uint8 Index = 0; Index < static_cast<uint8>(ECataclysmFloorLayout::Count); ++Index)
		{
			Out.Add(static_cast<ECataclysmFloorLayout>(Index));
		}
		return Out;
	}

	/**
	 * Every layout built as a block per walkable cell: every layout but the Cataclysm boss room, whose ground is one
	 * round floor (`ACataclysmDungeonFloor::RoundRoom`), issue #3037, the Death Cataclysm's graveyard, whose ground
	 * is one block at its exact size (`ACataclysmDungeonFloor::IsGraveyard`), the War Cataclysm's colosseum, whose
	 * ground is one oval floor (`ACataclysmDungeonFloor::IsColosseum`), and the Void Cataclysm's Nexus room, whose ground
	 * is one round floor (`ACataclysmDungeonFloor::IsNexusRoom`). The first three rooms' own tests are at the end of this
	 * file, and the Nexus room's are in `CataclysmVoidNexusRoomTests.cpp`.
	 */
	TArray<ECataclysmFloorLayout> EveryLayoutBuiltOfBlocks()
	{
		TArray<ECataclysmFloorLayout> Out = EveryLayout();
		Out.Remove(ECataclysmFloorLayout::CataclysmBossRoom);
		Out.Remove(ECataclysmFloorLayout::CataclysmGraveyard);
		Out.Remove(ECataclysmFloorLayout::CataclysmColosseum);
		Out.Remove(ECataclysmFloorLayout::CataclysmNexusRoom);
		return Out;
	}

	ACataclysmDungeonFloor* SpawnFloor(UWorld* World)
	{
		return World ? World->SpawnActor<ACataclysmDungeonFloor>(
			FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;
	}

	/** How many seeds each sweep covers. Building geometry is not free. */
	constexpr int32 SweepSeeds = 12;
}

// ---------------------------------------------------------------------------
// The surface matches the plan
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorGroundIsTheWalkableCellsTest,
	"Cataclysm.DungeonFloor.TheGroundIsExactlyTheCellsTheGeneratorSaidAreWalkable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorGroundIsTheWalkableCellsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonFloorTest;

	// THE ONE THAT MATTERS MOST. The generator's tests prove things about a set
	// of cells -- the exit is reachable, there is no single-file stretch longer
	// than three cells. Every one of those claims transfers to the game only if
	// the ground a player can stand on is that same set. A large plane under
	// everything would put walkable surface outside the walls and quietly break
	// the lot.
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}

	// NOT THE CATACLYSM BOSS ROOM, whose ground is one round floor and has no blocks. Issue #3037.
	// `Cataclysm.DungeonFloor.ABossRoomsFloorReachesItsRoundWallAndNothingLiesBeyondIt` asks it this test's question.
	for (const ECataclysmFloorLayout Layout : EveryLayoutBuiltOfBlocks())
	{
		for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
		{
			const FCataclysmFloorPlan Plan = PlanFor(Seed, Layout);
			ACataclysmDungeonFloor* Floor = SpawnFloor(World);
			if (!TestNotNull(TEXT("the floor actor spawned"), Floor))
			{
				World->DestroyWorld(false);
				return false;
			}

			TestTrue(FString::Printf(TEXT("%s seed %d builds"),
					 CataclysmFloorLayoutName(Layout), Seed), Floor->Build(Plan));

			// One ground block per walkable cell, and no more.
			TestEqual(FString::Printf(
				TEXT("%s seed %d: ground blocks equal walkable cells"),
				CataclysmFloorLayoutName(Layout), Seed),
				Floor->GroundBlockCount(), Plan.FloorCount());

			// And each of them is centred on a cell that really is walkable.
			// The count alone would pass on geometry placed at random.
			int32 NotOnWalkableGround = 0;
			for (int32 Index = 0; Index < Floor->GroundBlockCount(); ++Index)
			{
				FTransform Block;
				Floor->Ground->GetInstanceTransform(Index, Block, /*bWorldSpace=*/true);
				const FIntPoint Cell = Floor->CellOfWorld(Block.GetLocation());
				if (!Plan.IsFloor(Cell))
				{
					++NotOnWalkableGround;
				}
			}
			TestEqual(FString::Printf(
				TEXT("%s seed %d: every ground block is on a walkable cell"),
				CataclysmFloorLayoutName(Layout), Seed), NotOnWalkableGround, 0);

			Floor->Destroy();
		}
	}

	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorWallsEncloseTest,
	"Cataclysm.DungeonFloor.EveryWalkableCellIsWalledOffFromTheRock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorWallsEncloseTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonFloorTest;

	// A WALL IS A FACE, NOT A CELL. One piece stands on each side where walkable
	// ground meets rock, plus one in each corner where two of those meet at a
	// right angle and leave a hole. Nothing is built against rock nobody can see.
	//
	// This checks both directions: no piece stands where one is not needed, and
	// none is missing where one is.
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}

	int32 TotalWalls = 0;
	int32 TotalGround = 0;

	// NOT THE CATACLYSM BOSS ROOM, whose wall and pillars are round and have no blocks. Issue #3037.
	for (const ECataclysmFloorLayout Layout : EveryLayoutBuiltOfBlocks())
	{
		// NOR A TOWN, A WAR FIELD OR LAVA ISLANDS, whose edge is unseen and its own actor's:
		// `Cataclysm.VoidTown.ItsPiecesStandOnlyOnATownsFloor` and `Cataclysm.WarField.ItsPiecesStandOnlyOnAFieldsFloor`.
		if (PlanFor(1, Layout).HasOpenEdge())
		{
			continue;
		}
		for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
		{
			const FCataclysmFloorPlan Plan = PlanFor(Seed, Layout);
			ACataclysmDungeonFloor* Floor = SpawnFloor(World);
			if (!TestNotNull(TEXT("the floor actor spawned"), Floor))
			{
				World->DestroyWorld(false);
				return false;
			}
			Floor->Build(Plan);

			const int32 Wanted = ACataclysmDungeonFloor::WallPiecesFor(Plan);

			TestEqual(FString::Printf(
				TEXT("%s seed %d: a wall piece stands on every side where ground "
					 "meets rock, and in every corner, and nowhere else"),
				CataclysmFloorLayoutName(Layout), Seed),
				Floor->WallBlockCount(), Wanted);

			// EVERY PIECE STANDS AGAINST GROUND. A floor with no walkable cells
			// would need none, and a floor with some needs at least four -- the
			// grid's border is always rock, so the walkable area always ends
			// somewhere.
			TestTrue(FString::Printf(
				TEXT("%s seed %d: a floor with %d walkable cells has walls: %d"),
				CataclysmFloorLayoutName(Layout), Seed, Plan.FloorCount(),
				Floor->WallBlockCount()),
				Floor->WallBlockCount() >= 4);

			TotalWalls += Floor->WallBlockCount();
			TotalGround += Plan.FloorCount();

			Floor->Destroy();
		}
	}

	// AND THE WALL IS A SKIN, NOT A SOLID. Building walls as faces is only worth
	// anything if there are far fewer of them than there is ground: a floor whose
	// wall pieces outnumbered its walkable cells would be one where the walls
	// cost more than the room they enclose.
	//
	// ASKED OF THE WHOLE SWEEP RATHER THAN OF EACH FLOOR, because a small
	// enough floor can legitimately be almost all edge.
	TestTrue(FString::Printf(
		TEXT("across the sweep, %d wall pieces enclose %d walkable cells, which "
			 "is %.0f%% and the limit is 60%%"),
		TotalWalls, TotalGround,
		(TotalGround > 0) ? 100.0f * TotalWalls / TotalGround : 100.0f),
		TotalGround > 0 && TotalWalls <= TotalGround * 6 / 10);

	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorNeedsWallRuleTest,
	"Cataclysm.DungeonFloor.AWallIsBuiltOnEverySideAndInEveryCorner",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorNeedsWallRuleTest::RunTest(const FString& Parameters)
{
	// THE CONTROL FOR THE TEST ABOVE, which compares the built walls against
	// this same rule and would agree with it however wrong the rule was. Worked
	// out by hand here instead.
	//
	// ONE WALKABLE CELL ALONE ON A 5 BY 5 GRID needs eight pieces: four sides,
	// and four corners. A rule that skipped the corners would leave a hole you
	// can see through at every corner of every room, because each side piece
	// spans only its own cell's width.
	FCataclysmFloorPlan Alone;
	Alone.Reset(5, 5);
	Alone.Carve(FIntPoint(2, 2));

	TestEqual(TEXT("a lone walkable cell needs four sides and four corners"),
			  ACataclysmDungeonFloor::WallPiecesFor(Alone), 8);

	// TWO CELLS SIDE BY SIDE need six sides, not eight: the side they share is
	// ground on both sides and gets nothing. And four corners, not eight: on the
	// side each cell shares with the other there is no corner to fill, because
	// that side is ground.
	//
	// TWELVE WAS WRITTEN HERE FIRST AND THE CODE SAID TEN. The code was right.
	// That is what a hand-worked control is for; it is only worth having if it is
	// worked out independently, and independent means it can be the one that is
	// wrong.
	FCataclysmFloorPlan Pair;
	Pair.Reset(5, 5);
	Pair.Carve(FIntPoint(2, 2));
	Pair.Carve(FIntPoint(3, 2));

	TestEqual(TEXT("two cells side by side need six sides and four corners"),
			  ACataclysmDungeonFloor::WallPiecesFor(Pair), 10);

	// TWO CELLS TOUCHING ONLY AT A CORNER still get a piece in the corner
	// between them. Nothing can walk that diagonal, and without the piece there
	// is a two-metre hole the navigation mesh would route a character through.
	// Each cell needs four sides and four corners: sixteen.
	FCataclysmFloorPlan Diagonal;
	Diagonal.Reset(5, 5);
	Diagonal.Carve(FIntPoint(1, 1));
	Diagonal.Carve(FIntPoint(2, 2));

	TestEqual(TEXT("two cells touching only at a corner are still walled apart"),
			  ACataclysmDungeonFloor::WallPiecesFor(Diagonal), 16);

	// AN EMPTY PLAN NEEDS NOTHING, which is the case a rule that counted solid
	// cells rather than faces would get wrong: it would want a wall on all 25.
	FCataclysmFloorPlan Empty;
	Empty.Reset(5, 5);

	TestEqual(TEXT("a plan with no walkable cells needs no walls"),
			  ACataclysmDungeonFloor::WallPiecesFor(Empty), 0);

	return true;
}

// ---------------------------------------------------------------------------
// Where things are
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorCoordinatesRoundTripTest,
	"Cataclysm.DungeonFloor.ACellAndItsWorldPositionAgreeBothWays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorCoordinatesRoundTripTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonFloorTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}

	ACataclysmDungeonFloor* Floor = SpawnFloor(World);
	if (!TestNotNull(TEXT("the floor actor spawned"), Floor))
	{
		World->DestroyWorld(false);
		return false;
	}

	// AT AN OFFSET, NOT AT THE ORIGIN. Both conversions add and subtract the
	// actor's own location, and at the origin a version that forgot to would
	// pass.
	Floor->SetActorLocation(FVector(1234.0f, -5678.0f, 250.0f));
	Floor->Build(PlanFor(4242, ECataclysmFloorLayout::Halls));

	const FCataclysmFloorPlan& Plan = Floor->GetPlan();

	int32 Wrong = 0;
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		const FIntPoint Cell = Plan.CellAt(Index);
		if (Floor->CellOfWorld(Floor->WorldOfCell(Cell)) != Cell)
		{
			++Wrong;
		}
	}
	TestEqual(TEXT("every cell survives being turned into a world position and "
				   "back"), Wrong, 0);

	// Neighbouring cells are one cell apart in the world, which pins the scale.
	// A round trip alone would pass at any cell size, including zero.
	const float Apart = FVector::Dist2D(Floor->WorldOfCell(FIntPoint(3, 3)),
										Floor->WorldOfCell(FIntPoint(4, 3)));
	TestTrue(FString::Printf(TEXT("neighbouring cells are %.0f cm apart, and the "
								  "generator's cell is %.0f cm"),
			 Apart, FCataclysmFloorGenerator::CellSizeCm),
		FMath::IsNearlyEqual(Apart, FCataclysmFloorGenerator::CellSizeCm, 0.5f));

	// The middle cell of an odd-sized floor sits on the actor itself, which is
	// what "the floor is centred on the actor" means.
	if (Plan.Width % 2 == 1 && Plan.Height % 2 == 1)
	{
		const FVector Middle = Floor->WorldOfCell(
			FIntPoint(Plan.Width / 2, Plan.Height / 2));
		TestTrue(TEXT("the middle cell of an odd-sized floor is at the actor"),
			Middle.Equals(Floor->GetActorLocation(), 0.5f));
	}

	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorEndsAreOnGroundTest,
	"Cataclysm.DungeonFloor.TheArrivalPointAndTheStairsAreBothOnWalkableGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorEndsAreOnGroundTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonFloorTest;

	// A player put down on solid rock, or stairs buried in a wall, is the way
	// this breaks. The generator promises both are walkable cells; this asks
	// whether the world positions they turn into still land on them.
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}

	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		for (int32 Seed = 1; Seed <= SweepSeeds; ++Seed)
		{
			ACataclysmDungeonFloor* Floor = SpawnFloor(World);
			if (!TestNotNull(TEXT("the floor actor spawned"), Floor))
			{
				World->DestroyWorld(false);
				return false;
			}
			Floor->SetActorLocation(FVector(500.0f, -500.0f, 0.0f));
			Floor->Build(PlanFor(Seed, Layout));

			const FCataclysmFloorPlan& Plan = Floor->GetPlan();

			TestTrue(FString::Printf(
				TEXT("%s seed %d: the arrival point is on walkable ground"),
				CataclysmFloorLayoutName(Layout), Seed),
				Plan.IsFloor(Floor->CellOfWorld(Floor->EntranceWorld())));

			TestTrue(FString::Printf(
				TEXT("%s seed %d: the stairs are on walkable ground"),
				CataclysmFloorLayoutName(Layout), Seed),
				Plan.IsFloor(Floor->CellOfWorld(Floor->ExitWorld())));

			TestTrue(FString::Printf(
				TEXT("%s seed %d: the stairs are not where the player arrives"),
				CataclysmFloorLayoutName(Layout), Seed),
				Floor->EntranceWorld() != Floor->ExitWorld());

			Floor->Destroy();
		}
	}

	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorStandsOnTopTest,
	"Cataclysm.DungeonFloor.AGroundBlocksTopSurfaceIsWhereTheCharacterStands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorStandsOnTopTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonFloorTest;

	// A ground block is sunk by half its thickness so its top surface lands at
	// the actor's own height. Get this wrong and a character placed at
	// `WorldOfCell` is either standing inside the floor or hovering over it.
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}

	ACataclysmDungeonFloor* Floor = SpawnFloor(World);
	if (!TestNotNull(TEXT("the floor actor spawned"), Floor))
	{
		World->DestroyWorld(false);
		return false;
	}
	Floor->SetActorLocation(FVector(0.0f, 0.0f, 800.0f));
	Floor->Build(PlanFor(7, ECataclysmFloorLayout::Caverns));

	if (!TestTrue(TEXT("the floor built"), Floor->IsBuilt()))
	{
		World->DestroyWorld(false);
		return false;
	}

	FTransform Block;
	Floor->Ground->GetInstanceTransform(0, Block, /*bWorldSpace=*/true);

	const float HalfThickness =
		ACataclysmDungeonFloor::GroundThicknessCm * 0.5f;
	const float TopSurface = Block.GetLocation().Z + HalfThickness;

	TestTrue(FString::Printf(
		TEXT("a ground block's top surface is at %.1f and the actor is at %.1f"),
		TopSurface, Floor->GetActorLocation().Z),
		FMath::IsNearlyEqual(TopSurface, Floor->GetActorLocation().Z, 0.5f));

	// And a wall block sits on that surface rather than in it.
	if (Floor->WallBlockCount() > 0)
	{
		FTransform Wall;
		Floor->Walls->GetInstanceTransform(0, Wall, /*bWorldSpace=*/true);
		const float WallBottom =
			Wall.GetLocation().Z - ACataclysmDungeonFloor::WallHeightCm * 0.5f;
		TestTrue(FString::Printf(
			TEXT("a wall block's bottom is at %.1f, the walking surface is at %.1f"),
			WallBottom, Floor->GetActorLocation().Z),
			FMath::IsNearlyEqual(WallBottom, Floor->GetActorLocation().Z, 0.5f));
	}

	World->DestroyWorld(false);
	return true;
}

// ---------------------------------------------------------------------------
// Building again
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorRebuildTest,
	"Cataclysm.DungeonFloor.BuildingTwiceDoesNotDoubleTheGeometry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorRebuildTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonFloorTest;

	// REBUILDING IS THE ORDINARY CASE. Taking the stairs down replaces the
	// floor, so this happens once per floor of a dungeon that can run past 150.
	// A build that added instead of replacing would leave the last floor's walls
	// standing inside the next one.
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}

	ACataclysmDungeonFloor* Floor = SpawnFloor(World);
	if (!TestNotNull(TEXT("the floor actor spawned"), Floor))
	{
		World->DestroyWorld(false);
		return false;
	}

	const FCataclysmFloorPlan First = PlanFor(11, ECataclysmFloorLayout::Halls);
	Floor->Build(First);
	const int32 FirstGround = Floor->GroundBlockCount();
	const int32 FirstWalls = Floor->WallBlockCount();

	// The same floor again: identical counts, not doubled.
	Floor->Build(First);
	TestEqual(TEXT("building the same floor again leaves the ground count alone"),
			  Floor->GroundBlockCount(), FirstGround);
	TestEqual(TEXT("building the same floor again leaves the wall count alone"),
			  Floor->WallBlockCount(), FirstWalls);

	// A different floor: the counts become that floor's, not a sum.
	const FCataclysmFloorPlan Second = PlanFor(12, ECataclysmFloorLayout::Caverns);
	Floor->Build(Second);
	TestEqual(TEXT("building a different floor gives that floor's ground count"),
			  Floor->GroundBlockCount(), Second.FloorCount());
	TestTrue(TEXT("the plan the actor reports is the one it was last built from"),
			 Floor->GetPlan().Cells == Second.Cells);

	World->DestroyWorld(false);
	return true;
}

// ---------------------------------------------------------------------------
// The block itself
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorHasAMeshTest,
	"Cataclysm.DungeonFloor.TheBlocksHaveAMeshAndCollide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorHasAMeshTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonFloorTest;

	// WITHOUT THIS EVERY OTHER TEST HERE STILL PASSES. An instanced mesh
	// component happily records transforms with no mesh set, so the counts and
	// the positions would all be right and the floor would be invisible and
	// walked straight through. Collision matters twice over: it is what stops a
	// character falling, and the navigation mesh is built from it.
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}

	ACataclysmDungeonFloor* Floor = SpawnFloor(World);
	if (!TestNotNull(TEXT("the floor actor spawned"), Floor))
	{
		World->DestroyWorld(false);
		return false;
	}

	TestNotNull(TEXT("the ground component has a static mesh"),
				Floor->Ground->GetStaticMesh().Get());
	TestNotNull(TEXT("the wall component has a static mesh"),
				Floor->Walls->GetStaticMesh().Get());

	TestEqual(TEXT("the ground collides"),
			  Floor->Ground->GetCollisionEnabled(),
			  ECollisionEnabled::QueryAndPhysics);
	TestEqual(TEXT("the walls collide"),
			  Floor->Walls->GetCollisionEnabled(),
			  ECollisionEnabled::QueryAndPhysics);

	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorExtentTest,
	"Cataclysm.DungeonFloor.TheStatedExtentContainsEveryBlock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorExtentTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonFloorTest;

	// `Extent` is what a navigation bounds volume will be sized from in the next
	// piece of work. A volume that does not contain the whole floor produces a
	// navigation mesh with holes in it, and nothing reports that: enemies simply
	// stop pathing in the part that was left out.
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}

	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		ACataclysmDungeonFloor* Floor = SpawnFloor(World);
		if (!TestNotNull(TEXT("the floor actor spawned"), Floor))
		{
			World->DestroyWorld(false);
			return false;
		}
		Floor->SetActorLocation(FVector(-2000.0f, 3000.0f, 100.0f));
		Floor->Build(PlanFor(99, Layout));

		const FBox Bounds = FBox::BuildAABB(Floor->GetActorLocation(),
											Floor->Extent());

		int32 Outside = 0;
		for (int32 Index = 0; Index < Floor->GroundBlockCount(); ++Index)
		{
			FTransform Block;
			Floor->Ground->GetInstanceTransform(Index, Block, /*bWorldSpace=*/true);
			Outside += Bounds.IsInsideOrOn(Block.GetLocation()) ? 0 : 1;
		}
		for (int32 Index = 0; Index < Floor->WallBlockCount(); ++Index)
		{
			FTransform Block;
			Floor->Walls->GetInstanceTransform(Index, Block, /*bWorldSpace=*/true);
			Outside += Bounds.IsInsideOrOn(Block.GetLocation()) ? 0 : 1;
		}

		TestEqual(FString::Printf(
			TEXT("%s: every block's middle is inside the stated extent"),
			CataclysmFloorLayoutName(Layout)), Outside, 0);

		// The top of a wall is the highest thing on the floor and it has to be
		// inside too, which is the case the Z extent was got wrong on first.
		TestTrue(TEXT("the top of a wall is inside the stated extent"),
			Bounds.IsInsideOrOn(Floor->GetActorLocation()
								+ FVector(0.0f, 0.0f,
										  ACataclysmDungeonFloor::WallHeightCm)));

		Floor->Destroy();
	}

	World->DestroyWorld(false);
	return true;
}


// ---------------------------------------------------------------------------
// The grid's way to the exit. Issue #3005
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorGridWayToTheExitTest,
	"Cataclysm.DungeonFloor.StepByStepOnTheGridTheEntranceReachesTheExitOneWalkableNeighbourAtATime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `ACataclysmDungeonFloor::NextCellTowardTheExit`, what Demonic Guide's guide walks when the navigation mesh refuses
 * its way (issue #3005): from the entrance, each step is a walkable cell beside the last, never a diagonal, one nearer
 * the exit, and the walk reaches the exit in exactly as many steps as the floor's own distance says. Every layout, a
 * handful of seeds each. Prints "GRID WAY".
 */
bool FCataclysmFloorGridWayToTheExitTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonFloorTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ACataclysmDungeonFloor* Floor = SpawnFloor(World);
	if (!TestNotNull(TEXT("a test world was created"), World) || !TestNotNull(TEXT("the floor actor spawned"), Floor))
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}

	int32 Floors = 0;
	int32 Reached = 0;
	int32 BadSteps = 0;
	for (const ECataclysmFloorLayout Layout : EveryLayout())
	{
		for (int32 Seed = 1; Seed <= 4; ++Seed)
		{
			if (!Floor->Build(PlanFor(Seed, Layout)))
			{
				continue;
			}
			++Floors;
			const FCataclysmFloorPlan& Plan = Floor->GetPlan();
			const TArray<int32> Distances = CataclysmFloorDistancesFrom(Plan, Plan.Exit);
			const int32 Expected = Distances[Plan.IndexOf(Plan.Entrance)];
			FIntPoint Here = Plan.Entrance;
			int32 Steps = 0;
			while (Here != Plan.Exit && Steps <= Expected)
			{
				const FIntPoint Next = Floor->CellOfWorld(Floor->NextCellTowardTheExit(Floor->WorldOfCell(Here)));
				const FIntPoint Moved = Next - Here;
				BadSteps += !Plan.IsFloor(Next) || FMath::Abs(Moved.X) + FMath::Abs(Moved.Y) != 1 ? 1 : 0;
				Here = Next;
				++Steps;
			}
			Reached += Here == Plan.Exit && Steps == Expected ? 1 : 0;
		}
	}
	AddInfo(FString::Printf(TEXT("GRID WAY: %d floors, %d reached the exit in their distance, %d bad steps"), Floors,
							Reached, BadSteps));
	TestTrue(TEXT("set-up: floors were built"), Floors > 0);
	TestEqual(TEXT("**every floor's entrance reaches its exit in exactly its distance**"), Reached, Floors);
	TestEqual(TEXT("**every step is to a walkable cell beside the last**"), BadSteps, 0);
	TestEqual(TEXT("from the exit the next point is the exit"),
			  Floor->CellOfWorld(Floor->NextCellTowardTheExit(Floor->ExitWorld())), Floor->GetPlan().Exit);
	World->DestroyWorld(false);
	return true;
}

// ---------------------------------------------------------------------------
// The round Cataclysm boss room. Issue #3037
// ---------------------------------------------------------------------------

namespace CataclysmDungeonFloorTest
{
	/** The horizontal distance of a point from the floor actor's location. */
	double RoundRoomRadiusOf(const ACataclysmDungeonFloor& Floor, const FVector& World)
	{
		return FVector::Dist2D(World, Floor.GetActorLocation());
	}

	/** The point `Radius` from the actor's location on `Bearing` degrees, `Height` above it. */
	FVector RoundRoomPoint(const ACataclysmDungeonFloor& Floor, double Bearing, double Radius, double Height)
	{
		const double Angle = FMath::DegreesToRadians(Bearing);
		return Floor.GetActorLocation() + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, Height);
	}

	/** Whether `Value` is within `Tolerance` of any of `Wanted`. */
	bool RoundRoomIsOneOf(double Value, const TArray<double>& Wanted, double Tolerance)
	{
		for (const double One : Wanted)
		{
			if (FMath::Abs(Value - One) <= Tolerance)
			{
				return true;
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorBossRoomIsRoundTest,
	"Cataclysm.DungeonFloor.ABossRoomIsOneRoundFloorAndOneRoundWallWithItsInnerFaceAt22Metres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorBossRoomIsRoundTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonFloorTest;

	// THE OWNER, 2026-12-04: "If you can actually make the room circular that would be cool too. Right now every level
	// is just a bunch of corners", and "We have circle shapes in unreal". So the room is one round floor, one round
	// wall and four round pillars, and no block. Built away from the origin, because the blocks were once left at the origin when
	// the actor moved, and a mesh in the actor's own space can be wrong the same way.
	UWorld* World = MakeWorldThatHasBegunPlay();
	ACataclysmDungeonFloor* Floor = SpawnFloor(World);
	if (!TestNotNull(TEXT("a test world was created"), World) || !TestNotNull(TEXT("the floor actor spawned"), Floor))
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}
	Floor->SetActorLocation(FVector(300.0, -700.0, 50.0));
	const FCataclysmFloorPlan Plan = PlanFor(1, ECataclysmFloorLayout::CataclysmBossRoom);
	if (!TestTrue(TEXT("set-up: the boss room builds"), Floor->Build(Plan))
		|| !TestTrue(TEXT("set-up: it is a round room"), Floor->IsRoundRoom()))
	{
		World->DestroyWorld(false);
		return false;
	}

	// ITS PILLARS ARE ACTORS OF THEIR OWN since P4 of the Psyker's fight, so the room's own mesh is its floor and wall.
	TestEqual(TEXT("**it has two round sections, its floor and its wall**"), Floor->RoundRoomSectionCount(), 2);
	const TArray<ACataclysmBreakablePillar*> Pillars = Floor->StandingPillars();
	TestEqual(TEXT("**and four pillars stand**"), Pillars.Num(), 4);
	TestEqual(TEXT("**no ground block: the round floor is the only ground**"), Floor->GroundBlockCount(), 0);
	TestEqual(TEXT("**no wall block: the wall and the pillars are round**"), Floor->WallBlockCount(), 0);
	TestEqual(TEXT("which is what WallPiecesFor says it needs"), Floor->WallBlockCount(),
			  ACataclysmDungeonFloor::WallPiecesFor(Plan));

	// THE MATERIALS THE CUBES ARE DRAWN WITH, so the room looks like the rest of the dungeon: the floor as the ground
	// blocks, the wall and the pillars as the wall blocks. The cubes' material is the engine cube's own,
	// /Engine/EngineMaterials/WorldGridMaterial, which is also the engine's default surface material, so "not the
	// default" cannot be asked. What is asked: a section given no material answers null from GetMaterial, and the
	// cubes' material is not null, so the equality checks below fail if a SetMaterial call is missing.
	UMaterialInterface* GroundMaterial = Floor->Ground->GetMaterial(0);
	UMaterialInterface* WallMaterial = Floor->Walls->GetMaterial(0);
	TestNotNull(TEXT("set-up: the ground blocks have a material"), GroundMaterial);
	TestNotNull(TEXT("set-up: the wall blocks have a material"), WallMaterial);
	TestTrue(TEXT("**the round floor is drawn with the ground blocks' material**"),
			 Floor->RoundRoom->GetMaterial(ACataclysmDungeonFloor::RoundRoomFloorSection) == GroundMaterial);
	TestTrue(TEXT("**the round wall is drawn with the wall blocks' material**"),
			 Floor->RoundRoom->GetMaterial(ACataclysmDungeonFloor::RoundRoomWallSection) == WallMaterial);
	int32 PillarsInTheWallsMaterial = 0;
	for (const ACataclysmBreakablePillar* Pillar : Pillars)
	{
		PillarsInTheWallsMaterial += (Pillar->Shape()->GetMaterial(0) == WallMaterial) ? 1 : 0;
	}
	TestEqual(TEXT("**the pillars are drawn with the wall blocks' material**"), PillarsInTheWallsMaterial, 4);

	// WHERE THE PILLARS STAND: the middles of the four pillar cells, in the world.
	TArray<FVector> PillarMiddles;
	for (const FIntPoint& Pillar : Plan.PillarSpots)
	{
		PillarMiddles.Add(Floor->WorldOfCell(Pillar));
	}
	TestEqual(TEXT("set-up: four pillar cells"), PillarMiddles.Num(), 4);

	// THE SHAPES OF THE TWO SECTIONS AND THE FOUR PILLARS. Every floor vertex is at the centre or on the wall's outer
	// face, 24 m, on the floor's top or underside. Every wall vertex is on the wall's inner face, 22 m, or its outer
	// face, from the floor to a wall above it. Every pillar vertex is at a pillar's middle or its radius from it
	// (`RoundRoomPillarRadiusCm`), on the floor or a wall above it. A vertex anywhere else is a mesh that is not the room.
	const double Inner = ACataclysmDungeonFloor::RoundRoomWallRadiusCm;
	const double Outer = Inner + ACataclysmDungeonFloor::WallThicknessCm;
	const double Tall = ACataclysmDungeonFloor::WallHeightCm;
	const double Under = -ACataclysmDungeonFloor::GroundThicknessCm;
	const FBox Bounds = FBox::BuildAABB(Floor->GetActorLocation(), Floor->Extent());

	struct FSectionWanted
	{
		int32 Section;
		const TCHAR* Name;
		TArray<double> Radii;
		TArray<double> Heights;
		int32 Triangles;
		bool bAroundPillars;
		/** The pillar whose one section this is, or null for a section of the room's own mesh. */
		const ACataclysmBreakablePillar* Pillar = nullptr;
	};
	const int32 Sides = ACataclysmDungeonFloor::RoundRoomSides;
	TArray<FSectionWanted> Sections = {
		// The top and the underside, one triangle a side each, and the edge, two a side.
		{ACataclysmDungeonFloor::RoundRoomFloorSection, TEXT("floor"), {0.0, Outer}, {0.0, Under}, Sides * 4, false},
		// The inner face, the outer face and the top, two triangles a side each.
		{ACataclysmDungeonFloor::RoundRoomWallSection, TEXT("wall"), {Inner, Outer}, {0.0, Tall}, Sides * 6, false},
	};
	// Each pillar, a top of one triangle a side and a side of two: no underside, as it stands on the floor.
	for (const ACataclysmBreakablePillar* Pillar : Pillars)
	{
		Sections.Add({0, TEXT("pillar"), {0.0, ACataclysmDungeonFloor::RoundRoomPillarRadiusCm}, {0.0, Tall},
					  Sides * 3, true, Pillar});
	}
	for (const FSectionWanted& Wanted : Sections)
	{
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<int32> Triangles;
		FTransform Placed = Floor->GetActorTransform();
		if (Wanted.Pillar)
		{
			// THE PILLAR'S OWN MESH, in its own space.
			Placed = Wanted.Pillar->GetActorTransform();
			if (const FProcMeshSection* Built = Wanted.Pillar->Shape()->GetProcMeshSection(0))
			{
				for (const FProcMeshVertex& Vertex : Built->ProcVertexBuffer)
				{
					Positions.Add(Vertex.Position);
					Normals.Add(Vertex.Normal);
				}
				for (const uint32 Index : Built->ProcIndexBuffer)
				{
					Triangles.Add(static_cast<int32>(Index));
				}
			}
		}
		else
		{
			Floor->RoundRoomSection(Wanted.Section, Positions, Normals, Triangles);
		}

		int32 OffTheShape = 0;
		int32 OutsideTheExtent = 0;
		double Nearest = TNumericLimits<double>::Max();
		for (const FVector& Position : Positions)
		{
			const FVector World3 = Placed.TransformPosition(Position);
			double Radius = RoundRoomRadiusOf(*Floor, World3);
			if (Wanted.bAroundPillars)
			{
				Radius = TNumericLimits<double>::Max();
				for (const FVector& PillarMiddle : PillarMiddles)
				{
					Radius = FMath::Min(Radius, FVector::Dist2D(World3, PillarMiddle));
				}
			}
			OffTheShape += (RoundRoomIsOneOf(Radius, Wanted.Radii, 0.5)
							&& RoundRoomIsOneOf(Position.Z, Wanted.Heights, 0.01)) ? 0 : 1;
			OutsideTheExtent += Bounds.IsInsideOrOn(World3) ? 0 : 1;
			Nearest = (Radius > 1.0) ? FMath::Min(Nearest, Radius) : Nearest;
		}
		TestTrue(FString::Printf(TEXT("set-up: the %s has vertices: %d"), Wanted.Name, Positions.Num()),
				 Positions.Num() > 0);
		TestEqual(FString::Printf(TEXT("**every %s vertex is where the room's shape puts one**"), Wanted.Name),
				  OffTheShape, 0);
		TestEqual(FString::Printf(TEXT("every %s vertex is inside the floor's stated extent"), Wanted.Name),
				  OutsideTheExtent, 0);
		TestEqual(FString::Printf(TEXT("the %s has %d triangles"), Wanted.Name, Wanted.Triangles),
				  Triangles.Num() / 3, Wanted.Triangles);
		if (Wanted.Section == ACataclysmDungeonFloor::RoundRoomWallSection)
		{
			TestEqual(TEXT("**the wall's inner face is 22 m from the centre**"), Nearest, Inner, 0.5);
		}

		// EVERY TRIANGLE FACES THE WAY ITS VERTICES' NORMALS SAY, by the engine's rule: the front of (A, B, C) is where
		// (C - A) x (B - A) points (`UKismetProceduralMeshLibrary::GenerateBoxMesh`'s top face). A triangle the other
		// way round is drawn from its back only, and the room would be seen through from inside.
		int32 Backwards = 0;
		for (int32 Corner = 0; Corner + 2 < Triangles.Num(); Corner += 3)
		{
			const int32 A = Triangles[Corner];
			const int32 B = Triangles[Corner + 1];
			const int32 C = Triangles[Corner + 2];
			const FVector Front = FVector::CrossProduct(Positions[C] - Positions[A], Positions[B] - Positions[A]);
			Backwards += FVector::DotProduct(Front, Normals[A] + Normals[B] + Normals[C]) > 0.0 ? 0 : 1;
		}
		TestEqual(FString::Printf(TEXT("**every %s triangle faces the way its normals point**"), Wanted.Name),
				  Backwards, 0);
	}

	// AND A FLOOR BUILT AFTER IT HAS NO ROUND ROOM, then one built after that has it again.
	const FCataclysmFloorPlan Halls = PlanFor(1, ECataclysmFloorLayout::Halls);
	Floor->Build(Halls);
	TestEqual(TEXT("**a Halls floor built after the boss room has no round sections**"),
			  Floor->RoundRoomSectionCount(), 0);
	TestEqual(TEXT("**and no pillar**"), Floor->StandingPillars().Num(), 0);
	int32 PillarActorsLeft = 0;
	for (const ACataclysmBreakablePillar* Pillar : Pillars)
	{
		PillarActorsLeft += IsValid(Pillar) ? 1 : 0;
	}
	TestEqual(TEXT("**the boss room's pillars were destroyed with it**"), PillarActorsLeft, 0);
	TestEqual(TEXT("and its ground is its blocks"), Floor->GroundBlockCount(), Halls.FloorCount());
	Floor->Build(Plan);
	TestEqual(TEXT("the boss room built again has its two sections"), Floor->RoundRoomSectionCount(), 2);
	TestEqual(TEXT("and its four pillars"), Floor->StandingPillars().Num(), 4);
	TestEqual(TEXT("and no ground block"), Floor->GroundBlockCount(), 0);

	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorBossRoomWallStopsTest,
	"Cataclysm.DungeonFloor.ABossRoomsFloorReachesItsRoundWallAndNothingLiesBeyondIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorBossRoomWallStopsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonFloorTest;

	// THE ROOM'S COLLISION, ON 360 BEARINGS, one a degree. Just inside the wall there is floor to stand on; beyond the
	// wall there is nothing; and a shot or a walking capsule sent out from the middle of the room stops on the wall's
	// inner face. The traces start at 11 m, past the pillars' outer faces, their centre distance plus
	// their radius. Then a shot from the
	// centre along each axis meets that axis's pillar.
	UWorld* World = MakeWorldThatHasBegunPlay();
	ACataclysmDungeonFloor* Floor = SpawnFloor(World);
	if (!TestNotNull(TEXT("a test world was created"), World) || !TestNotNull(TEXT("the floor actor spawned"), Floor))
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}
	Floor->SetActorLocation(FVector(300.0, -700.0, 50.0));
	if (!TestTrue(TEXT("set-up: the boss room builds"),
				  Floor->Build(PlanFor(1, ECataclysmFloorLayout::CataclysmBossRoom))))
	{
		World->DestroyWorld(false);
		return false;
	}

	const double Inner = ACataclysmDungeonFloor::RoundRoomWallRadiusCm;
	const double Outer = Inner + ACataclysmDungeonFloor::WallThicknessCm;
	const double Ground = Floor->GetActorLocation().Z;
	const float CapsuleRadius = 34.0f;
	const float CapsuleHalfHeight = 88.0f;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(BossRoomWallTest), /*bTraceComplex=*/false);

	int32 NoFloorInside = 0;
	int32 FloorOutside = 0;
	int32 ShotNotStopped = 0;
	int32 ShotStoppedElsewhere = 0;
	int32 WalkerNotStopped = 0;
	int32 WalkerStoppedElsewhere = 0;
	double WorstShot = 0.0;
	double WorstWalker = 0.0;
	for (int32 Bearing = 0; Bearing < 360; ++Bearing)
	{
		FHitResult Hit;

		// 10 CM INSIDE THE WALL: THE ROUND FLOOR, at the floor's height.
		const bool bFloor = World->LineTraceSingleByChannel(
			Hit, RoundRoomPoint(*Floor, Bearing, Inner - 10.0, 100.0), RoundRoomPoint(*Floor, Bearing, Inner - 10.0, -100.0),
			ECC_Visibility, Query);
		NoFloorInside += (bFloor && Hit.GetComponent() == Floor->RoundRoom.Get() && FMath::Abs(Hit.ImpactPoint.Z - Ground) <= 1.0)
			? 0 : 1;

		// 50 CM BEYOND THE WALL'S OUTER FACE: NOTHING.
		FloorOutside += World->LineTraceSingleByChannel(
			Hit, RoundRoomPoint(*Floor, Bearing, Outer + 50.0, 100.0), RoundRoomPoint(*Floor, Bearing, Outer + 50.0, -500.0),
			ECC_Visibility, Query) ? 1 : 0;

		// A SHOT FROM 11 M OUT: STOPPED ON THE INNER FACE. The faces are flat between the 128 corners, so a shot between
		// two corners stops up to 0.66 cm short of 22 m; 2 cm is allowed.
		const FVector From = RoundRoomPoint(*Floor, Bearing, 1100.0, 100.0);
		const FVector To = RoundRoomPoint(*Floor, Bearing, 3000.0, 100.0);
		if (!World->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Query))
		{
			++ShotNotStopped;
		}
		else
		{
			const double Off = RoundRoomRadiusOf(*Floor, Hit.ImpactPoint) - Inner;
			WorstShot = FMath::Max(WorstShot, FMath::Abs(Off));
			ShotStoppedElsewhere += (Hit.GetComponent() == Floor->RoundRoom.Get() && FMath::Abs(Off) <= 2.0) ? 0 : 1;
		}

		// A WALKING CAPSULE, a pawn's shape, swept the same way just above the floor: its middle stops one capsule
		// radius short of the inner face.
		const FVector Lifted(0.0, 0.0, CapsuleHalfHeight + 2.0);
		const FVector WalkFrom = RoundRoomPoint(*Floor, Bearing, 1100.0, 0.0) + Lifted;
		const FVector WalkTo = RoundRoomPoint(*Floor, Bearing, 3000.0, 0.0) + Lifted;
		if (!World->SweepSingleByChannel(Hit, WalkFrom, WalkTo, FQuat::Identity, ECC_Pawn,
										 FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight), Query))
		{
			++WalkerNotStopped;
		}
		else
		{
			const double Off = RoundRoomRadiusOf(*Floor, Hit.Location) - (Inner - CapsuleRadius);
			WorstWalker = FMath::Max(WorstWalker, FMath::Abs(Off));
			WalkerStoppedElsewhere += (Hit.GetComponent() == Floor->RoundRoom.Get() && FMath::Abs(Off) <= 2.0) ? 0 : 1;
		}
	}
	// AND A SHOT FROM THE CENTRE ALONG EACH AXIS IS STOPPED BY THAT AXIS'S PILLAR, on its near face: the pillar's
	// centre distance (`CataclysmBossRoomPillarCells` cells) less its radius (`RoundRoomPillarRadiusCm`). Each axis meets
	// a corner of the pillar's 128 sides, so 1 cm is allowed.
	// THE PILLAR IS AN ACTOR OF ITS OWN since P4 (`ACataclysmBreakablePillar`), not part of `RoundRoom`: the shot counts
	// when what stopped it is the pillar standing on one of the plan's pillar spots, on this axis, at that centre distance.
	const double PillarCentreCm =
		FCataclysmFloorGenerator::CataclysmBossRoomPillarCells * FCataclysmFloorGenerator::CellSizeCm;
	const double PillarNearFaceCm = PillarCentreCm - ACataclysmDungeonFloor::RoundRoomPillarRadiusCm;
	int32 PillarMissed = 0;
	for (int32 Bearing = 0; Bearing < 360; Bearing += 90)
	{
		FHitResult Hit;
		const bool bStopped = World->LineTraceSingleByChannel(
			Hit, RoundRoomPoint(*Floor, Bearing, 0.0, 100.0), RoundRoomPoint(*Floor, Bearing, 3000.0, 100.0),
			ECC_Visibility, Query);
		const double At = bStopped ? RoundRoomRadiusOf(*Floor, Hit.ImpactPoint) : -1.0;
		AddInfo(FString::Printf(TEXT("a shot from the centre on bearing %d stopped at %.2f cm"), Bearing, At));
		const ACataclysmBreakablePillar* Pillar = bStopped ? ACataclysmBreakablePillar::From(Hit.GetActor()) : nullptr;
		const bool bItsPillar = Pillar && Floor->GetPlan().PillarSpots.Contains(Pillar->StandsOn())
			&& FVector::Dist2D(Pillar->GetActorLocation(), RoundRoomPoint(*Floor, Bearing, PillarCentreCm, 0.0)) <= 50.0;
		PillarMissed += (bItsPillar && FMath::Abs(At - PillarNearFaceCm) <= 1.0) ? 0 : 1;
	}
	TestEqual(FString::Printf(TEXT("**a shot from the centre along each axis stops on its pillar's near face, its centre "
									"distance less its radius: %.0f cm**"), PillarNearFaceCm),
			  PillarMissed, 0);

	AddInfo(FString::Printf(TEXT("BOSS ROOM WALL: shots stopped within %.2f cm of 22 m, capsules within %.2f cm of "
								 "where they touch"), WorstShot, WorstWalker));
	TestEqual(TEXT("**on every bearing there is floor 10 cm inside the wall, at the floor's height**"), NoFloorInside, 0);
	TestEqual(TEXT("**on no bearing is there anything 50 cm beyond the wall**"), FloorOutside, 0);
	TestEqual(TEXT("**on every bearing a shot from the middle is stopped**"), ShotNotStopped, 0);
	TestEqual(TEXT("**and by the round wall's inner face, within 2 cm of 22 m**"), ShotStoppedElsewhere, 0);
	TestEqual(TEXT("**on every bearing a walking capsule is stopped**"), WalkerNotStopped, 0);
	TestEqual(TEXT("**and by the round wall, touching its inner face**"), WalkerStoppedElsewhere, 0);

	World->DestroyWorld(false);
	return true;
}

// ---------------------------------------------------------------------------
// The Death Cataclysm's graveyard. `docs/Proposal_Death_Cataclysm_Boss.md`
// ---------------------------------------------------------------------------

namespace CataclysmGraveyardFloorTest
{
	/** One block's box in the floor's own space, from its instance: centre less the actor, half its scaled size. */
	FBox BoxOf(const ACataclysmDungeonFloor& Floor, const UInstancedStaticMeshComponent& Blocks, int32 Index)
	{
		FTransform Block;
		Blocks.GetInstanceTransform(Index, Block, /*bWorldSpace=*/true);
		const FVector Centre = Block.GetLocation() - Floor.GetActorLocation();
		const FVector Half = Block.GetScale3D() * 50.0;
		return FBox(Centre - Half, Centre + Half);
	}

	/** Whether two boxes agree to within a centimetre on every face. */
	bool SameBox(const FBox& A, const FBox& B)
	{
		return A.Min.Equals(B.Min, 1.0) && A.Max.Equals(B.Max, 1.0);
	}

	FString Describe(const FBox& Box)
	{
		return FString::Printf(TEXT("X %.0f..%.0f, Y %.0f..%.0f, Z %.0f..%.0f"), Box.Min.X, Box.Max.X, Box.Min.Y,
							   Box.Max.Y, Box.Min.Z, Box.Max.Z);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorGraveyardBlocksTest,
	"Cataclysm.DungeonFloor.TheGraveyardIsOneGroundBlockFourWallsAndAMausoleumAtTheirExactSizes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Death Cataclysm's graveyard as built, from `docs/Proposal_Death_Cataclysm_Boss.md`, "The yard as a floor plan": a
 * yard 40 m along X and 30 m along Y inside a wall 2 m thick and 4 m tall, the ground reaching under the wall to its
 * outer faces (44 m by 34 m), and the mausoleum 8 m wide standing 2 m into the yard against the wall at plus X. Every
 * box is read from its block's instance and compared face by face to a centimetre. Built away from the origin, as the
 * round room's test is. Prints "GRAVEYARD BLOCKS".
 */
bool FCataclysmFloorGraveyardBlocksTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonFloorTest;
	using namespace CataclysmGraveyardFloorTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ACataclysmDungeonFloor* Floor = SpawnFloor(World);
	if (!TestNotNull(TEXT("a test world was created"), World) || !TestNotNull(TEXT("the floor actor spawned"), Floor))
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}
	Floor->SetActorLocation(FVector(300.0, -700.0, 50.0));
	const FCataclysmFloorPlan Plan = PlanFor(1, ECataclysmFloorLayout::CataclysmGraveyard);
	if (!TestTrue(TEXT("set-up: the graveyard builds"), Floor->Build(Plan))
		|| !TestTrue(TEXT("set-up: it is the graveyard"), Floor->IsGraveyard()))
	{
		World->DestroyWorld(false);
		return false;
	}

	TestFalse(TEXT("it is not the round room"), Floor->IsRoundRoom());
	TestEqual(TEXT("**no round section**"), Floor->RoundRoomSectionCount(), 0);
	TestEqual(TEXT("**no pillar**"), Floor->StandingPillars().Num(), 0);
	TestEqual(TEXT("**one ground block**"), Floor->GroundBlockCount(), 1);
	TestEqual(TEXT("**five wall blocks: four walls and the mausoleum**"), Floor->WallBlockCount(), 5);
	TestEqual(TEXT("which is what WallPiecesFor says it needs"), Floor->WallBlockCount(),
			  ACataclysmDungeonFloor::WallPiecesFor(Plan));

	// THE GROUND: to the wall's outer faces, its top at the actor's height, as thick as every ground block.
	const FBox Ground = BoxOf(*Floor, *Floor->Ground, 0);
	const FBox GroundWanted(FVector(-2200.0, -1700.0, -ACataclysmDungeonFloor::GroundThicknessCm),
							FVector(2200.0, 1700.0, 0.0));
	TestTrue(FString::Printf(TEXT("**the ground is 44 m by 34 m with its top at the floor: %s**"), *Describe(Ground)),
			 SameBox(Ground, GroundWanted));

	// THE WALLS AND THE MAUSOLEUM, in any order.
	const double Tall = ACataclysmDungeonFloor::WallHeightCm;
	const TArray<FBox> Wanted = {
		FBox(FVector(-2200.0, -1700.0, 0.0), FVector(-2000.0, 1700.0, Tall)), // the gate's wall, minus X
		FBox(FVector(2000.0, -1700.0, 0.0), FVector(2200.0, 1700.0, Tall)),   // the far wall, plus X
		FBox(FVector(-2000.0, -1700.0, 0.0), FVector(2000.0, -1500.0, Tall)), // minus Y
		FBox(FVector(-2000.0, 1500.0, 0.0), FVector(2000.0, 1700.0, Tall)),   // plus Y
		FBox(FVector(1800.0, -400.0, 0.0), FVector(2000.0, 400.0, Tall)),     // the mausoleum
	};
	TArray<bool> Found;
	Found.Init(false, Wanted.Num());
	FString Built;
	for (int32 Index = 0; Index < Floor->WallBlockCount(); ++Index)
	{
		const FBox Box = BoxOf(*Floor, *Floor->Walls, Index);
		Built += FString::Printf(TEXT("%s[%s]"), Built.IsEmpty() ? TEXT("") : TEXT(" "), *Describe(Box));
		for (int32 Which = 0; Which < Wanted.Num(); ++Which)
		{
			Found[Which] = Found[Which] || SameBox(Box, Wanted[Which]);
		}
	}
	const TCHAR* Names[] = {TEXT("the gate's wall, its inner face 20 m towards minus X"),
							TEXT("the far wall, its inner face 20 m towards plus X"),
							TEXT("the wall 15 m towards minus Y"), TEXT("the wall 15 m towards plus Y"),
							TEXT("the mausoleum, 8 m wide, its front face 18 m towards plus X")};
	for (int32 Which = 0; Which < Wanted.Num(); ++Which)
	{
		TestTrue(FString::Printf(TEXT("**%s stands at its exact size**"), Names[Which]), Found[Which]);
	}
	AddInfo(FString::Printf(TEXT("GRAVEYARD BLOCKS: ground [%s]; walls %s"), *Describe(Ground), *Built));
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorGraveyardCollisionTest,
	"Cataclysm.DungeonFloor.TheGraveyardsWallsAndMausoleumStopAShotAndAWalkerAtTheirFaces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The graveyard's collision, which is what keeps the player and a creature in the yard. NO TEST IN THIS PROJECT BUILDS A
 * NAVIGATION MESH, so this is asked of collision, as the round room's wall is
 * (`Cataclysm.DungeonFloor.ABossRoomsFloorReachesItsRoundWallAndNothingLiesBeyondIt`): from the bier, a shot along
 * each axis stops on that wall's inner face, the one towards plus X on the mausoleum's front face, and one beside the
 * mausoleum on the far wall; a walking capsule stops one capsule radius short of the gate's wall; there is ground just
 * inside every corner and nothing beyond the wall. Prints "GRAVEYARD COLLISION".
 */
bool FCataclysmFloorGraveyardCollisionTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonFloorTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ACataclysmDungeonFloor* Floor = SpawnFloor(World);
	if (!TestNotNull(TEXT("a test world was created"), World) || !TestNotNull(TEXT("the floor actor spawned"), Floor))
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}
	Floor->SetActorLocation(FVector(300.0, -700.0, 50.0));
	if (!TestTrue(TEXT("set-up: the graveyard builds"),
				  Floor->Build(PlanFor(1, ECataclysmFloorLayout::CataclysmGraveyard))))
	{
		World->DestroyWorld(false);
		return false;
	}

	const FVector Bier = Floor->GetActorLocation();
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(GraveyardWallTest), /*bTraceComplex=*/false);
	const FVector Up(0.0, 0.0, 100.0);
	FString Seen;

	// A SHOT FROM THE BIER, OR FROM BESIDE IT, STOPS WHERE IT SHOULD, on a wall block.
	struct FShot
	{
		const TCHAR* What;
		FVector From;
		FVector Towards;
		double StopsAt; // along the direction, from the bier's line
	};
	const FShot Shots[] = {
		{TEXT("towards minus X, the gate's wall at 20 m"), FVector::ZeroVector, FVector(-1.0, 0.0, 0.0), 2000.0},
		{TEXT("towards plus X, the mausoleum's front face at 18 m"), FVector::ZeroVector, FVector(1.0, 0.0, 0.0), 1800.0},
		{TEXT("towards plus X 6 m to one side, past the mausoleum to the far wall at 20 m"), FVector(0.0, 600.0, 0.0),
		 FVector(1.0, 0.0, 0.0), 2000.0},
		{TEXT("towards minus Y, the wall at 15 m"), FVector::ZeroVector, FVector(0.0, -1.0, 0.0), 1500.0},
		{TEXT("towards plus Y, the wall at 15 m"), FVector::ZeroVector, FVector(0.0, 1.0, 0.0), 1500.0},
	};
	for (const FShot& Shot : Shots)
	{
		FHitResult Hit;
		const FVector From = Bier + Shot.From + Up;
		const bool bHit = World->LineTraceSingleByChannel(Hit, From, From + Shot.Towards * 3000.0, ECC_Visibility, Query);
		const double Along = bHit ? FVector::DotProduct(Hit.ImpactPoint - (Bier + Shot.From), Shot.Towards) : -1.0;
		Seen += FString::Printf(TEXT("%s%.0f"), Seen.IsEmpty() ? TEXT("shots stop at ") : TEXT(", "), Along);
		TestTrue(FString::Printf(TEXT("**a shot %s stops there, on a wall block (%.1f cm)**"), Shot.What, Along),
				 bHit && Hit.GetComponent() == Floor->Walls.Get() && FMath::Abs(Along - Shot.StopsAt) <= 1.0);
	}

	// A WALKING CAPSULE, a pawn's shape, from the bier towards the gate: its middle stops one radius short of the wall.
	const float CapsuleRadius = 34.0f;
	const float CapsuleHalfHeight = 88.0f;
	{
		FHitResult Hit;
		const FVector Lifted(0.0, 0.0, CapsuleHalfHeight + 2.0);
		const bool bHit = World->SweepSingleByChannel(Hit, Bier + Lifted, Bier + Lifted - FVector(3000.0, 0.0, 0.0),
													  FQuat::Identity, ECC_Pawn,
													  FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight), Query);
		const double Along = bHit ? Bier.X - Hit.Location.X : -1.0;
		Seen += FString::Printf(TEXT("; a walker stops at %.0f"), Along);
		TestTrue(FString::Printf(TEXT("**a walker towards the gate stops one radius short of its wall (%.1f cm)**"), Along),
				 bHit && Hit.GetComponent() == Floor->Walls.Get()
					 && FMath::Abs(Along - (2000.0 - CapsuleRadius)) <= 2.0);
	}

	// GROUND JUST INSIDE EVERY CORNER, at the floor's height, and NOTHING 50 CM BEYOND THE WALL'S OUTER FACES.
	int32 NoGround = 0;
	int32 Beyond = 0;
	for (const double SideX : {-1.0, 1.0})
	{
		for (const double SideY : {-1.0, 1.0})
		{
			FHitResult Hit;
			// Inside the corner, clear of the mausoleum, which stands only between -4 m and +4 m along Y.
			const FVector Inside = Bier + FVector(SideX * 1990.0, SideY * 1490.0, 0.0);
			const bool bGround = World->LineTraceSingleByChannel(Hit, Inside + Up, Inside - Up, ECC_Visibility, Query);
			NoGround += bGround && Hit.GetComponent() == Floor->Ground.Get() && FMath::Abs(Hit.ImpactPoint.Z - Bier.Z) <= 1.0
				? 0 : 1;
			const FVector Out = Bier + FVector(SideX * 2250.0, SideY * 1750.0, 0.0);
			Beyond += World->LineTraceSingleByChannel(Hit, Out + Up, Out - Up * 5.0, ECC_Visibility, Query) ? 1 : 0;
		}
	}
	TestEqual(TEXT("**ground just inside every corner**"), NoGround, 0);
	TestEqual(TEXT("**nothing beyond the wall's outer faces**"), Beyond, 0);
	AddInfo(FString::Printf(TEXT("GRAVEYARD COLLISION: %s; corners without ground %d, things beyond the wall %d"), *Seen,
							NoGround, Beyond));
	World->DestroyWorld(false);
	return true;
}
// ---------------------------------------------------------------------------
// The War Cataclysm's colosseum. `docs/Proposal_War_Cataclysm_Boss.md`, slices W1 and W2
// ---------------------------------------------------------------------------

namespace CataclysmColosseumFloorTest
{
	constexpr double ColosseumA = ACataclysmDungeonFloor::ColosseumInnerHalfLengthCm;
	constexpr double ColosseumB = ACataclysmDungeonFloor::ColosseumInnerHalfWidthCm;

	/** How far the inner ellipse is from its centre along a bearing in degrees: 1 / sqrt((cos / A)^2 + (sin / B)^2). */
	double ColosseumInnerAlong(double Bearing)
	{
		const double Angle = FMath::DegreesToRadians(Bearing);
		return 1.0 / FMath::Sqrt(FMath::Square(FMath::Cos(Angle) / ColosseumA) + FMath::Square(FMath::Sin(Angle) / ColosseumB));
	}

	/** A point `Along` from the floor's centre on a bearing in degrees, `Height` above the floor. */
	FVector ColosseumPoint(const ACataclysmDungeonFloor& Floor, double Bearing, double Along, double Height)
	{
		const double Angle = FMath::DegreesToRadians(Bearing);
		return Floor.GetActorLocation() + FVector(FMath::Cos(Angle) * Along, FMath::Sin(Angle) * Along, Height);
	}

	/** How far a point is off the ellipse of half-lengths A and B, as (X / A)^2 + (Y / B)^2 - 1. */
	double OffTheEllipse(const FVector& Point, double A, double B)
	{
		return FMath::Square(Point.X / A) + FMath::Square(Point.Y / B) - 1.0;
	}

	/** Builds the colosseum on a floor spawned away from the origin, in a world that has begun play, or returns null. */
	ACataclysmDungeonFloor* BuildColosseum(FAutomationTestBase& Test, UWorld*& OutWorld)
	{
		using namespace CataclysmDungeonFloorTest;
		OutWorld = MakeWorldThatHasBegunPlay();
		ACataclysmDungeonFloor* Floor = SpawnFloor(OutWorld);
		if (!Test.TestNotNull(TEXT("a test world was created"), OutWorld)
			|| !Test.TestNotNull(TEXT("the floor actor spawned"), Floor))
		{
			return nullptr;
		}
		Floor->SetActorLocation(FVector(300.0, -700.0, 50.0));
		if (!Test.TestTrue(TEXT("set-up: the colosseum builds"),
						   Floor->Build(PlanFor(1, ECataclysmFloorLayout::CataclysmColosseum)))
			|| !Test.TestTrue(TEXT("set-up: it is the colosseum"), Floor->IsColosseum()))
		{
			return nullptr;
		}
		return Floor;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOvalMeshTest,
	"Cataclysm.DungeonFloor.AnOvalRingsInnerFaceIsTheEllipseAndEveryOuterPointIsTwoMetresOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The oval helpers (`CataclysmRoundMesh::OvalRing` and `AddOval`) on the colosseum's own figures, with no world: every
 * vertex of the wall's inner face is ON the ellipse of 24 m by 18 m and faces the centre; every vertex of its outer face
 * is 2 m from the inner vertex of the same index, along the ellipse's normal there, and faces away; the floor's rim is
 * those same outer points. Prints "OVAL MESH".
 */
bool FCataclysmOvalMeshTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmColosseumFloorTest;

	const int32 Sides = ACataclysmDungeonFloor::ColosseumSides;
	const double Thick = ACataclysmDungeonFloor::WallThicknessCm;
	const FCataclysmRoundMesh Ring = CataclysmRoundMesh::OvalRing(ColosseumA, ColosseumB, Thick, 0.0, 400.0, Sides);

	// THE RING'S FIRST 2 x (SIDES + 1) VERTICES ARE ITS INNER FACE, top and bottom by index; the next as many its outer.
	const int32 PerFace = 2 * (Sides + 1);
	if (!TestTrue(TEXT("set-up: the ring has its two faces and its top"), Ring.Positions.Num() == 3 * PerFace))
	{
		return false;
	}
	double WorstOnTheEllipse = 0.0;
	double WorstThickness = 0.0;
	int32 InnerFacingOut = 0;
	int32 OuterFacingIn = 0;
	for (int32 Index = 0; Index < PerFace; ++Index)
	{
		const FVector& In = Ring.Positions[Index];
		const FVector& Out = Ring.Positions[PerFace + Index];
		WorstOnTheEllipse = FMath::Max(WorstOnTheEllipse, FMath::Abs(OffTheEllipse(In, ColosseumA, ColosseumB)));
		const FVector Normal = CataclysmRoundMesh::OvalNormal(Index / 2, Sides, ColosseumA, ColosseumB);
		WorstThickness = FMath::Max(WorstThickness, (Out - (In + Normal * Thick)).Size());
		InnerFacingOut += FVector::DotProduct(Ring.Normals[Index], Normal) <= -0.99 ? 0 : 1;
		OuterFacingIn += FVector::DotProduct(Ring.Normals[PerFace + Index], Normal) >= 0.99 ? 0 : 1;
	}
	TestTrue(FString::Printf(TEXT("**every inner vertex is on the ellipse of 24 m by 18 m (worst %.2e)**"),
							 WorstOnTheEllipse),
			 WorstOnTheEllipse <= 1.0e-6);
	TestTrue(FString::Printf(TEXT("**every outer vertex is 2 m out along the normal (worst %.4f cm off)**"),
							 WorstThickness),
			 WorstThickness <= 0.01);
	TestEqual(TEXT("**the inner face faces the centre**"), InnerFacingOut, 0);
	TestEqual(TEXT("**the outer face faces away**"), OuterFacingIn, 0);

	// THE WALL'S EXTENT ON THE AXES: 24 m and 18 m inside, 26 m and 20 m outside.
	double InnerX = 0.0, InnerY = 0.0, OuterX = 0.0, OuterY = 0.0;
	for (int32 Index = 0; Index < PerFace; ++Index)
	{
		InnerX = FMath::Max(InnerX, Ring.Positions[Index].X);
		InnerY = FMath::Max(InnerY, Ring.Positions[Index].Y);
		OuterX = FMath::Max(OuterX, Ring.Positions[PerFace + Index].X);
		OuterY = FMath::Max(OuterY, Ring.Positions[PerFace + Index].Y);
	}
	TestEqual(TEXT("**the inner face reaches 24 m along X**"), InnerX, 2400.0, 0.01);
	TestEqual(TEXT("**and 18 m along Y**"), InnerY, 1800.0, 0.01);
	TestEqual(TEXT("**the outer face reaches 26 m along X**"), OuterX, 2600.0, 0.01);
	TestEqual(TEXT("**and 20 m along Y**"), OuterY, 2000.0, 0.01);

	// THE FLOOR'S RIM IS THE WALL'S OUTER FACE, so the floor reaches under all of the wall and no further.
	FCataclysmRoundMesh Oval;
	CataclysmRoundMesh::AddOval(Oval, FVector::ZeroVector, ColosseumA, ColosseumB, Thick, -40.0, 0.0, Sides,
								/*bUnderside=*/true);
	double WorstRim = 0.0;
	for (int32 Index = 0; Index <= Sides; ++Index)
	{
		// The top face's rim: vertex 0 is its middle, then Sides + 1 rim points.
		WorstRim = FMath::Max(WorstRim, (Oval.Positions[1 + Index]
										 - CataclysmRoundMesh::OvalPointOut(Index, Sides, ColosseumA, ColosseumB, Thick))
											.Size());
	}
	TestTrue(FString::Printf(TEXT("**the floor's rim is the wall's outer face (worst %.4f cm off)**"), WorstRim),
			 WorstRim <= 0.01);
	AddInfo(FString::Printf(TEXT("OVAL MESH: inner on the ellipse to %.2e, thickness off by %.4f cm at worst, inner "
								 "%.1f by %.1f cm, outer %.1f by %.1f cm, floor rim off by %.4f cm"),
							WorstOnTheEllipse, WorstThickness, InnerX, InnerY, OuterX, OuterY, WorstRim));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorColosseumIsOvalTest,
	"Cataclysm.DungeonFloor.TheColosseumIsAnOvalFloorAnOvalWallAndACentreStone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The War Cataclysm's colosseum as built: four sections of the round room's mesh, its oval floor, its oval wall, its
 * centre stone and its paths (slice W3, `TheColosseumsTwoPathsAreTwoMetresWide...` has the paths); no ground block, no wall block and no pillar; the floor and the wall in the blocks' materials and the
 * stone in the walls'; the wall's inner face on the ellipse of 24 m by 18 m and 4 m tall; the floor's top at the
 * floor's height, reaching to 26 m and 20 m. Built away from the origin. Prints "COLOSSEUM BUILT".
 */
bool FCataclysmFloorColosseumIsOvalTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmColosseumFloorTest;

	UWorld* World = nullptr;
	ACataclysmDungeonFloor* Floor = BuildColosseum(*this, World);
	if (!Floor)
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}

	TestFalse(TEXT("it is not the round room"), Floor->IsRoundRoom());
	TestFalse(TEXT("nor the graveyard"), Floor->IsGraveyard());
	TestEqual(TEXT("**four sections: the oval floor, the oval wall, the centre stone and the paths**"),
			  Floor->RoundRoomSectionCount(), ACataclysmDungeonFloor::ColosseumSectionsBuilt);
	TestEqual(TEXT("**no ground block**"), Floor->GroundBlockCount(), 0);
	TestEqual(TEXT("**no wall block**"), Floor->WallBlockCount(), 0);
	TestEqual(TEXT("which is what WallPiecesFor says it needs"), Floor->WallBlockCount(),
			  ACataclysmDungeonFloor::WallPiecesFor(Floor->GetPlan()));
	TestEqual(TEXT("**no pillar**"), Floor->StandingPillars().Num(), 0);
	TestTrue(TEXT("the floor says it is built"), Floor->IsBuilt());

	UMaterialInterface* GroundMaterial = Floor->Ground->GetMaterial(0);
	UMaterialInterface* WallMaterial = Floor->Walls->GetMaterial(0);
	TestTrue(TEXT("**the oval floor is drawn with the ground blocks' material**"),
			 GroundMaterial && Floor->RoundRoom->GetMaterial(ACataclysmDungeonFloor::ColosseumFloorSection) == GroundMaterial);
	TestTrue(TEXT("**the oval wall with the wall blocks'**"),
			 WallMaterial && Floor->RoundRoom->GetMaterial(ACataclysmDungeonFloor::ColosseumWallSection) == WallMaterial);
	TestTrue(TEXT("**and the centre stone with the wall blocks' too**"),
			 Floor->RoundRoom->GetMaterial(ACataclysmDungeonFloor::ColosseumCentreStoneSection) == WallMaterial);
	TestTrue(TEXT("**the floor and the wall collide**"),
			 Floor->RoundRoomSectionCollides(ACataclysmDungeonFloor::ColosseumFloorSection)
				 && Floor->RoundRoomSectionCollides(ACataclysmDungeonFloor::ColosseumWallSection));

	// THE WALL: its vertices on the inner ellipse are its inner face; their heights are 0 and 4 m.
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<int32> Triangles;
	Floor->RoundRoomSection(ACataclysmDungeonFloor::ColosseumWallSection, Positions, Normals, Triangles);
	int32 OnTheInnerFace = 0;
	double Tallest = 0.0;
	double OuterX = 0.0;
	double OuterY = 0.0;
	for (const FVector& Position : Positions)
	{
		OnTheInnerFace += FMath::Abs(OffTheEllipse(Position, ColosseumA, ColosseumB)) <= 1.0e-5 ? 1 : 0;
		Tallest = FMath::Max(Tallest, Position.Z);
		OuterX = FMath::Max(OuterX, Position.X);
		OuterY = FMath::Max(OuterY, Position.Y);
	}
	const int32 Sides = ACataclysmDungeonFloor::ColosseumSides;
	TestEqual(TEXT("**the wall's inner face and the inner edge of its top lie on the ellipse of 24 m by 18 m**"),
			  OnTheInnerFace, 3 * (Sides + 1));
	TestEqual(TEXT("**the wall is 4 m tall**"), Tallest, static_cast<double>(ACataclysmDungeonFloor::WallHeightCm), 0.01);
	TestEqual(TEXT("**its outer face reaches 26 m along X**"), OuterX, 2600.0, 0.01);
	TestEqual(TEXT("**and 20 m along Y**"), OuterY, 2000.0, 0.01);

	// THE FLOOR: its top at the floor's height and its rim at the wall's outer face.
	Floor->RoundRoomSection(ACataclysmDungeonFloor::ColosseumFloorSection, Positions, Normals, Triangles);
	double FloorTop = -TNumericLimits<double>::Max();
	double FloorX = 0.0;
	double FloorY = 0.0;
	for (const FVector& Position : Positions)
	{
		FloorTop = FMath::Max(FloorTop, Position.Z);
		FloorX = FMath::Max(FloorX, Position.X);
		FloorY = FMath::Max(FloorY, Position.Y);
	}
	TestEqual(TEXT("**the floor's top is at the floor's height**"), FloorTop, 0.0, 0.01);
	TestEqual(TEXT("**the floor reaches 26 m along X**"), FloorX, 2600.0, 0.01);
	TestEqual(TEXT("**and 20 m along Y**"), FloorY, 2000.0, 0.01);
	AddInfo(FString::Printf(TEXT("COLOSSEUM BUILT: %d sections; wall %d vertices on the inner ellipse, %.0f cm tall, "
								 "outer %.1f by %.1f cm; floor top %.2f cm, to %.1f by %.1f cm"),
							Floor->RoundRoomSectionCount(), OnTheInnerFace, Tallest, OuterX, OuterY, FloorTop, FloorX,
							FloorY));
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorColosseumWallStopsTest,
	"Cataclysm.DungeonFloor.TheColosseumsWallStopsAWalkerAtItsInnerFace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The colosseum's collision, on 360 bearings, one a degree, as the round room's is asked: 10 cm inside the wall there
 * is floor to stand on at the floor's height; 50 cm beyond the wall's outer face there is nothing; a shot from the
 * centre stops on the inner ellipse, within 1.5 cm (a side's largest gap from the true ellipse is 0.72 cm). A walking
 * capsule sent from the centre along each axis stops one capsule radius short of the wall: at 24 m along X and 18 m
 * along Y. Prints "COLOSSEUM COLLISION".
 */
bool FCataclysmFloorColosseumWallStopsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmColosseumFloorTest;

	UWorld* World = nullptr;
	ACataclysmDungeonFloor* Floor = BuildColosseum(*this, World);
	if (!Floor)
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}

	const double Ground = Floor->GetActorLocation().Z;
	const double Thick = ACataclysmDungeonFloor::WallThicknessCm;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ColosseumWallTest), /*bTraceComplex=*/false);
	int32 NoFloorInside = 0;
	int32 SomethingBeyond = 0;
	int32 ShotWrong = 0;
	double WorstShot = 0.0;
	for (int32 Bearing = 0; Bearing < 360; ++Bearing)
	{
		const double Inner = ColosseumInnerAlong(Bearing);
		FHitResult Hit;
		const bool bFloor = World->LineTraceSingleByChannel(Hit, ColosseumPoint(*Floor, Bearing, Inner - 10.0, 100.0),
															ColosseumPoint(*Floor, Bearing, Inner - 10.0, -100.0),
															ECC_Visibility, Query);
		NoFloorInside += (bFloor && Hit.GetComponent() == Floor->RoundRoom.Get()
						  && FMath::Abs(Hit.ImpactPoint.Z - Ground) <= 1.0)
			? 0
			: 1;

		// BEYOND THE OUTER FACE BY 50 CM OR MORE. Along a bearing the wall is wider than its thickness, because a bearing
		// meets it at a slant: the largest angle between a bearing and the ellipse's normal here is 16.3 degrees (computed
		// for this branch), so the wall is at most 1.04 times its thickness wide along one. Twice the thickness covers it.
		const double Past = Inner + 2.0 * Thick + 50.0;
		SomethingBeyond += World->LineTraceSingleByChannel(Hit, ColosseumPoint(*Floor, Bearing, Past, 100.0),
														   ColosseumPoint(*Floor, Bearing, Past, -500.0),
														   ECC_Visibility, Query)
			? 1
			: 0;

		const bool bShot = World->LineTraceSingleByChannel(Hit, ColosseumPoint(*Floor, Bearing, 0.0, 100.0),
														   ColosseumPoint(*Floor, Bearing, 3500.0, 100.0),
														   ECC_Visibility, Query);
		const double Along = bShot ? FVector::Dist2D(Hit.ImpactPoint, Floor->GetActorLocation()) : -1.0;
		WorstShot = FMath::Max(WorstShot, FMath::Abs(Along - Inner));
		ShotWrong += (bShot && Hit.GetComponent() == Floor->RoundRoom.Get() && FMath::Abs(Along - Inner) <= 1.5) ? 0 : 1;
	}
	TestEqual(TEXT("**floor 10 cm inside the wall on every bearing**"), NoFloorInside, 0);
	TestEqual(TEXT("**nothing beyond the wall's outer face on any bearing**"), SomethingBeyond, 0);
	TestEqual(TEXT("**a shot from the centre stops on the inner ellipse on every bearing**"), ShotWrong, 0);

	// A WALKING CAPSULE, a pawn's shape, from the centre along each axis.
	const float CapsuleRadius = 34.0f;
	const float CapsuleHalfHeight = 88.0f;
	const FVector Centre = Floor->GetActorLocation();
	const FVector Lifted(0.0, 0.0, CapsuleHalfHeight + 2.0);
	FString Walkers;
	int32 WalkerWrong = 0;
	for (const FVector& Towards : {FVector(1.0, 0.0, 0.0), FVector(-1.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0),
								   FVector(0.0, -1.0, 0.0)})
	{
		FHitResult Hit;
		const bool bHit = World->SweepSingleByChannel(Hit, Centre + Lifted, Centre + Lifted + Towards * 3500.0,
													  FQuat::Identity, ECC_Pawn,
													  FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight), Query);
		const double Along = bHit ? FVector::DotProduct(Hit.Location - Centre, Towards) : -1.0;
		const double Wall = Towards.X != 0.0 ? ColosseumA : ColosseumB;
		Walkers += FString::Printf(TEXT("%s%.1f"), Walkers.IsEmpty() ? TEXT("") : TEXT(", "), Along);
		WalkerWrong += (bHit && Hit.GetComponent() == Floor->RoundRoom.Get()
						&& FMath::Abs(Along - (Wall - CapsuleRadius)) <= 2.0)
			? 0
			: 1;
	}
	TestEqual(TEXT("**a walker along each axis stops one radius short of the wall, at 24 m along X and 18 m along Y**"),
			  WalkerWrong, 0);
	AddInfo(FString::Printf(TEXT("COLOSSEUM COLLISION: floor missing inside on %d bearings, something beyond on %d, shots "
								 "wrong on %d (worst %.2f cm off the ellipse); walkers stop at %s"),
							NoFloorInside, SomethingBeyond, ShotWrong, WorstShot, *Walkers));
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorColosseumCentreStoneTest,
	"Cataclysm.DungeonFloor.TheColosseumsCentreStoneLiesOnTheCentreCellAndBlocksNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Slice W2: the centre stone, a disc 9.4 m across, 2 cm proud of the floor, centred on the plan's centre cell
 * (`Plan.Exit`, where the boss and the stairs stand), made with no collision. Asked three ways: its rim's vertices are
 * 4.7 m from the centre cell's centre and its heights 0 and 2 cm; a trace down onto it lands on the floor's top and
 * not its own; and a capsule swept across it 1 cm above the floor meets nothing. Prints "CENTRE STONE".
 */
bool FCataclysmFloorColosseumCentreStoneTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmColosseumFloorTest;

	UWorld* World = nullptr;
	ACataclysmDungeonFloor* Floor = BuildColosseum(*this, World);
	if (!Floor)
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}

	const FIntPoint CentreCell = Floor->GetPlan().Exit;
	TestEqual(TEXT("set-up: the centre cell is (6, 5)"), CentreCell, FIntPoint(6, 5));
	const FVector CellCentre = Floor->WorldOfCell(CentreCell) - Floor->GetActorLocation();
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<int32> Triangles;
	Floor->RoundRoomSection(ACataclysmDungeonFloor::ColosseumCentreStoneSection, Positions, Normals, Triangles);
	if (!TestTrue(TEXT("set-up: the centre stone has vertices"), Positions.Num() > 0))
	{
		World->DestroyWorld(false);
		return false;
	}
	double Nearest = TNumericLimits<double>::Max();
	double Furthest = 0.0;
	double Lowest = TNumericLimits<double>::Max();
	double Highest = -TNumericLimits<double>::Max();
	for (const FVector& Position : Positions)
	{
		const double From = FVector::Dist2D(Position, CellCentre);
		if (From > 1.0)
		{
			Nearest = FMath::Min(Nearest, From);
		}
		Furthest = FMath::Max(Furthest, From);
		Lowest = FMath::Min(Lowest, Position.Z);
		Highest = FMath::Max(Highest, Position.Z);
	}
	const double Radius = ACataclysmDungeonFloor::ColosseumCentreStoneRadiusCm;
	TestEqual(TEXT("**every rim vertex of the stone is 4.7 m from the centre cell's centre**"), Nearest, Radius, 0.01);
	TestEqual(TEXT("**and none is further**"), Furthest, Radius, 0.01);
	TestEqual(TEXT("**it lies on the floor's top**"), Lowest, 0.0, 0.01);
	TestEqual(TEXT("**and stands 1 cm proud of it**"), Highest, 1.0, 0.01);
	TestEqual(TEXT("**which is the height the header names**"), Highest,
			  static_cast<double>(ACataclysmDungeonFloor::ColosseumCentreStoneHeightCm), 0.01);
	// UNDER EVERYTHING DRAWN ON THE FLOOR (2026-12-30). The stone has no collision, so a drawing over it is put
	// `LiftCm` above the floor under the stone: at 2 cm the stone's top lay in every flat telegraph piece.
	TestTrue(TEXT("**its top lies under what is drawn on the floor, a telegraph's flat pieces among it**"),
			 Highest < static_cast<double>(CataclysmEffectPlacement::FloorMarksStayUnderCm)
				 && CataclysmEffectPlacement::FloorMarksStayUnderCm < CataclysmEffectPlacement::LiftCm);
	TestTrue(TEXT("**and under the lowest piece of a telegraph marker, a circle's dark edge**"),
			 Highest < static_cast<double>(ACataclysmTelegraphMarker::LowestPieceOverTheFloorCm));
	TestFalse(TEXT("**its section is made with no collision**"),
			  Floor->RoundRoomSectionCollides(ACataclysmDungeonFloor::ColosseumCentreStoneSection));

	// A TRACE DOWN 2 M FROM THE CENTRE LANDS ON THE FLOOR'S TOP, through the stone.
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ColosseumStoneTest), /*bTraceComplex=*/false);
	const FVector OnTheStone = Floor->WorldOfCell(CentreCell) + FVector(200.0, 0.0, 0.0);
	FHitResult Hit;
	const bool bDown = World->LineTraceSingleByChannel(Hit, OnTheStone + FVector(0.0, 0.0, 100.0),
													   OnTheStone - FVector(0.0, 0.0, 100.0), ECC_Visibility, Query);
	const double Landed = bDown ? Hit.ImpactPoint.Z - Floor->GetActorLocation().Z : -1.0;
	TestTrue(FString::Printf(TEXT("**a trace down onto the stone lands on the floor's top, not 2 cm up (%.2f cm)**"),
							 Landed),
			 bDown && FMath::Abs(Landed) <= 0.5);

	// A CAPSULE SWEPT ACROSS THE STONE, ITS FOOT 1 CM ABOVE THE FLOOR, BELOW THE STONE'S TOP, MEETS NOTHING.
	const float CapsuleRadius = 34.0f;
	const float CapsuleHalfHeight = 88.0f;
	const FVector Lifted(0.0, 0.0, CapsuleHalfHeight + 1.0);
	const FVector Across = Floor->WorldOfCell(CentreCell) + Lifted;
	const bool bBlocked = World->SweepSingleByChannel(Hit, Across - FVector(900.0, 0.0, 0.0),
													  Across + FVector(900.0, 0.0, 0.0), FQuat::Identity, ECC_Pawn,
													  FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight), Query);
	TestFalse(TEXT("**a walker's capsule crosses the stone unblocked**"), bBlocked);
	AddInfo(FString::Printf(TEXT("CENTRE STONE: on cell (%d, %d); rim %.2f to %.2f cm from its centre; heights %.2f to "
								 "%.2f cm; collides %s; a trace down lands at %.2f cm; a capsule across it %s"),
							CentreCell.X, CentreCell.Y, Nearest, Furthest, Lowest, Highest,
							Floor->RoundRoomSectionCollides(ACataclysmDungeonFloor::ColosseumCentreStoneSection)
								? TEXT("yes")
								: TEXT("no"),
							Landed, bBlocked ? TEXT("is blocked") : TEXT("crosses")));
	World->DestroyWorld(false);
	return true;
}

// ------------------------------------------------------------------------------------------------------------------
// THE WAR CATACLYSM'S COLOSSEUM, SLICE W3: its four gates, its two paths and its answers to its boss
// (`docs/Proposal_War_Cataclysm_Boss.md`, "What the room generator needs").
// ------------------------------------------------------------------------------------------------------------------

namespace CataclysmColosseumGateTest
{
	/** A gate's bars' own-space bounds, read from its one mesh section. False when it has none. */
	bool BarBounds(const ACataclysmArenaGate& Gate, FBox& OutBounds)
	{
		const FProcMeshSection* Section = Gate.Shape() ? Gate.Shape()->GetProcMeshSection(0) : nullptr;
		if (!Section || Section->ProcVertexBuffer.Num() == 0)
		{
			return false;
		}
		OutBounds = FBox(ForceInit);
		for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
		{
			OutBounds += FVector(Vertex.Position);
		}
		return true;
	}

	/**
	 * How far the middle of a gate's lower edge stands in from the wall's inner face at the gate, towards the centre, in
	 * world centimetres: the bars' face nearest the wall, at their bottom, read through the gate's own transform.
	 */
	double LowerEdgeInFromTheFace(const ACataclysmArenaGate& Gate, const FCataclysmColosseumShape& Room,
								  const FBox& Bars, FVector& OutLowerEdge)
	{
		OutLowerEdge = Gate.GetActorTransform().TransformPosition(FVector(Bars.Min.X, 0.0, Bars.Min.Z));
		const FVector Face = Room.GateCentre(Gate.Which());
		const FVector Inward = (Room.Centre - Face).GetSafeNormal2D();
		return FVector::DotProduct(OutLowerEdge - Face, Inward);
	}

	ACataclysmArenaGate* GateOf(const ACataclysmDungeonFloor& Floor, ECataclysmArenaGate Which)
	{
		for (ACataclysmArenaGate* Gate : Floor.Gates())
		{
			if (Gate->Which() == Which)
			{
				return Gate;
			}
		}
		return nullptr;
	}

	/**
	 * A gate's width as the proposal states it, written here rather than read from `FCataclysmColosseumShape`: "Two great
	 * gates 6 m wide, at the east and west ends; two lesser gates 4 m wide, at the north and south". A check that read the
	 * shape's own constant would move with it and could not notice a wrong width.
	 */
	double ProposalWidthCm(ECataclysmArenaGate Which)
	{
		return (Which == ECataclysmArenaGate::East || Which == ECataclysmArenaGate::West) ? 600.0 : 400.0;
	}

	const ECataclysmArenaGate AllGates[] = {ECataclysmArenaGate::East, ECataclysmArenaGate::West,
											ECataclysmArenaGate::North, ECataclysmArenaGate::South};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmColosseumGatesTest,
	"Cataclysm.DungeonFloor.TheColosseumRaisesFourGatesOnItsWallTwoOfSixMetresAndTwoOfFour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The colosseum's four gates as the floor raises them (slice W3): one each at (+24, 0) and (-24, 0) m from the centre,
 * east and west, 6 m wide, and at (0, -18) and (0, +18) m, north and south, 4 m wide. Each hangs from the wall's top on
 * its inner face, facing the centre; its bars are the wall's 4 m tall, stand 5 cm to 15 cm out from the face, and have
 * no collision and no part in navigation. Then the control: the same floor built again as the round room, and as the
 * graveyard, has no gate, and the colosseum's four are gone from the world. Prints "COLOSSEUM GATES".
 */
bool FCataclysmColosseumGatesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmColosseumFloorTest;
	using namespace CataclysmColosseumGateTest;

	UWorld* World = nullptr;
	ACataclysmDungeonFloor* Floor = BuildColosseum(*this, World);
	if (!Floor)
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}

	const FCataclysmColosseumShape Room = Floor->ColosseumShape();
	TestEqual(TEXT("**four gates**"), Floor->Gates().Num(), 4);
	FString Said;
	int32 Missing = 0;
	int32 PlacedWrong = 0;
	int32 FacingWrong = 0;
	int32 SizeWrong = 0;
	int32 Collides = 0;
	int32 LowerEdgeOutside = 0;
	for (const ECataclysmArenaGate Which : AllGates)
	{
		ACataclysmArenaGate* Gate = GateOf(*Floor, Which);
		FBox Bars;
		if (!Gate || !BarBounds(*Gate, Bars))
		{
			++Missing;
			continue;
		}
		const FVector Top = Gate->GetActorLocation();
		const FVector Expected = Room.GateCentre(Which) + FVector(0.0, 0.0, ACataclysmDungeonFloor::WallHeightCm);
		PlacedWrong += FVector::Dist(Top, Expected) <= 1.0 ? 0 : 1;
		FacingWrong += FVector::DotProduct(Gate->GetActorForwardVector(), (Room.Centre - Top).GetSafeNormal2D())
				>= 0.9999
			? 0
			: 1;
		const double Wide = Bars.Max.Y - Bars.Min.Y;
		const double Tall = Bars.Max.Z - Bars.Min.Z;
		SizeWrong += (FMath::Abs(Wide - ProposalWidthCm(Which)) <= 0.01
					  && FMath::Abs(Tall - ACataclysmDungeonFloor::WallHeightCm) <= 0.01
					  && FMath::Abs(Bars.Min.X - ACataclysmArenaGate::FromFaceCm) <= 0.01
					  && FMath::Abs(Bars.Max.X - ACataclysmArenaGate::FromFaceCm - ACataclysmArenaGate::BarSizeCm) <= 0.01)
			? 0
			: 1;
		Collides += (Gate->Shape()->GetCollisionEnabled() == ECollisionEnabled::NoCollision
					 && !Gate->Shape()->CanEverAffectNavigation())
			? 0
			: 1;
		FVector Lower;
		const double In = LowerEdgeInFromTheFace(*Gate, Room, Bars, Lower);
		LowerEdgeOutside += (In > 0.0 && OffTheEllipse(Lower - Room.Centre, ColosseumA, ColosseumB) < 0.0) ? 0 : 1;
		const FVector Local = Top - Room.Centre;
		Said += FString::Printf(TEXT("%s%s at (%.0f, %.0f) %.0f cm wide %.0f tall"), Said.IsEmpty() ? TEXT("") : TEXT("; "),
								FCataclysmColosseumShape::GateName(Which), Local.X, Local.Y, Wide, Tall);
	}
	TestEqual(TEXT("set-up: each of the four gates is there, with its bars"), Missing, 0);
	TestEqual(TEXT("**each hangs from the wall's top at its gate's middle on the inner face, within 1 cm**"), PlacedWrong,
			  0);
	TestEqual(TEXT("**each faces the centre**"), FacingWrong, 0);
	TestEqual(TEXT("**the great gates are 6 m wide and the lesser 4 m, each 4 m tall, 5 cm to 15 cm out from the face**"),
			  SizeWrong, 0);
	TestEqual(TEXT("**none collides or changes the navigation mesh**"), Collides, 0);
	TestEqual(TEXT("**an upright gate's lower edge is on the centre's side of the inner face**"), LowerEdgeOutside, 0);

	// THE CONTROL: built again as another room, the floor has no gate, and the colosseum's gates are gone.
	TArray<TWeakObjectPtr<ACataclysmArenaGate>> Before;
	for (ACataclysmArenaGate* Gate : Floor->Gates())
	{
		Before.Add(Gate);
	}
	const bool bRound = Floor->Build(CataclysmDungeonFloorTest::PlanFor(1, ECataclysmFloorLayout::CataclysmBossRoom));
	int32 StillThere = 0;
	for (const TWeakObjectPtr<ACataclysmArenaGate>& Gate : Before)
	{
		StillThere += IsValid(Gate.Get()) ? 1 : 0;
	}
	int32 InTheWorld = 0;
	for (TActorIterator<ACataclysmArenaGate> It(World); It; ++It)
	{
		InTheWorld += IsValid(*It) ? 1 : 0;
	}
	TestTrue(TEXT("set-up: the same floor builds as the round room"), bRound && Floor->IsRoundRoom());
	TestEqual(TEXT("**the round room has no gate**"), Floor->Gates().Num(), 0);
	TestEqual(TEXT("**and the colosseum's four are destroyed**"), StillThere, 0);
	TestEqual(TEXT("**with none left in the world**"), InTheWorld, 0);
	const bool bGraveyard =
		Floor->Build(CataclysmDungeonFloorTest::PlanFor(1, ECataclysmFloorLayout::CataclysmGraveyard));
	TestTrue(TEXT("set-up: the same floor builds as the graveyard"), bGraveyard && Floor->IsGraveyard());
	TestEqual(TEXT("**the graveyard has no gate**"), Floor->Gates().Num(), 0);

	AddInfo(FString::Printf(TEXT("COLOSSEUM GATES: %s; placed wrong %d, facing wrong %d, sized wrong %d, colliding %d, "
								 "lower edge outside %d; after a rebuild as the round room %d gate(s), %d in the world"),
							*Said, PlacedWrong, FacingWrong, SizeWrong, Collides, LowerEdgeOutside, Floor->Gates().Num(),
							InTheWorld));
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmColosseumGateCrashesTest,
	"Cataclysm.DungeonFloor.AGateHoldsTwoCrashesShowsEachAndStopsNoChargeAfterTheSecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A gate's crashes (slice W3): "Each holds two crashes", shown "bent after one, hanging broken after two". The east
 * gate takes three: the first two are counted and each stops the charge, the third is not. After one it is drawn at 0.4
 * of white and leans 8 degrees, after two at 0.15 and 25 degrees, and then stops no charge. It LEANS INTO THE SAND, the
 * coordinating session's ruling of 2026-12-11: its top edge stays where it hung and its lower edge comes further in from
 * the wall's face with each crash, on the centre's side of it. The west gate, not struck, is untouched. Prints "GATE
 * CRASHES".
 */
bool FCataclysmColosseumGateCrashesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmColosseumFloorTest;
	using namespace CataclysmColosseumGateTest;

	UWorld* World = nullptr;
	ACataclysmDungeonFloor* Floor = BuildColosseum(*this, World);
	ACataclysmArenaGate* East = Floor ? GateOf(*Floor, ECataclysmArenaGate::East) : nullptr;
	ACataclysmArenaGate* West = Floor ? GateOf(*Floor, ECataclysmArenaGate::West) : nullptr;
	FBox Bars;
	if (!TestNotNull(TEXT("set-up: the east gate"), East) || !TestNotNull(TEXT("set-up: the west gate"), West)
		|| !TestTrue(TEXT("set-up: its bars"), BarBounds(*East, Bars)))
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}
	const FCataclysmColosseumShape Room = Floor->ColosseumShape();
	const FVector Hung = East->GetActorLocation();

	FVector Lower;
	const double InWhole = LowerEdgeInFromTheFace(*East, Room, Bars, Lower);
	TestTrue(TEXT("whole, it stops a charge"), East->WillStopACharge());
	TestEqual(TEXT("whole, it has taken no crash"), East->CrashesTaken(), 0);
	TestEqual(TEXT("whole, it stands upright"), East->TiltDegrees(), 0.0f);
	TestTrue(TEXT("whole, it has the walls' material"), East->DrawnBrightness() < 0.0f);

	const bool bFirst = East->TakeACrash();
	const double InAfterOne = LowerEdgeInFromTheFace(*East, Room, Bars, Lower);
	const bool bInsideAfterOne = OffTheEllipse(Lower - Room.Centre, ColosseumA, ColosseumB) < 0.0;
	TestTrue(TEXT("**the first crash is counted and stops the charge**"), bFirst);
	TestEqual(TEXT("**one crash taken**"), East->CrashesTaken(), 1);
	TestTrue(TEXT("**after one it still stops a charge**"), East->WillStopACharge());
	TestEqual(TEXT("**bent: 0.4 of white**"), East->DrawnBrightness(), 0.4f);
	TestEqual(TEXT("**and leaning 8 degrees**"), East->TiltDegrees(), 8.0f);

	const bool bSecond = East->TakeACrash();
	const double InAfterTwo = LowerEdgeInFromTheFace(*East, Room, Bars, Lower);
	const bool bInsideAfterTwo = OffTheEllipse(Lower - Room.Centre, ColosseumA, ColosseumB) < 0.0;
	TestTrue(TEXT("**the second crash is counted and stops the charge**"), bSecond);
	TestEqual(TEXT("**two crashes taken**"), East->CrashesTaken(), 2);
	TestFalse(TEXT("**after two it stops no charge**"), East->WillStopACharge());
	TestEqual(TEXT("**hanging broken: 0.15 of white**"), East->DrawnBrightness(),
			  0.15f);
	TestEqual(TEXT("**and leaning 25 degrees**"), East->TiltDegrees(), 25.0f);

	const bool bThird = East->TakeACrash();
	TestFalse(TEXT("**a third is not counted: the charge is not stopped with a crash**"), bThird);
	TestEqual(TEXT("**still two crashes taken**"), East->CrashesTaken(), 2);
	TestEqual(TEXT("**and still leaning 25 degrees**"), East->TiltDegrees(), 25.0f);

	// LEANING INTO THE SAND, about its top edge: a lower edge 4 m below that edge comes in by 4 m times the sine.
	const double Tall = ACataclysmDungeonFloor::WallHeightCm;
	TestEqual(TEXT("**its top edge stays where it hung**"), FVector::Dist(East->GetActorLocation(), Hung), 0.0, 0.01);
	TestTrue(FString::Printf(TEXT("**after one crash its lower edge comes in from the face: %.1f cm against %.1f "
								  "upright**"),
							 InAfterOne, InWhole),
			 InAfterOne > InWhole + Tall * FMath::Sin(FMath::DegreesToRadians(8.0)) * 0.9 && bInsideAfterOne);
	TestTrue(FString::Printf(TEXT("**after two, further in, on the centre's side of the inner face: %.1f cm**"),
							 InAfterTwo),
			 InAfterTwo > InAfterOne + Tall * (FMath::Sin(FMath::DegreesToRadians(25.0))
											   - FMath::Sin(FMath::DegreesToRadians(8.0))) * 0.9
				 && bInsideAfterTwo);

	TestEqual(TEXT("**the west gate, not struck, has taken no crash**"), West->CrashesTaken(), 0);
	TestEqual(TEXT("**and stands upright**"), West->TiltDegrees(), 0.0f);
	TestTrue(TEXT("the line for a first crash says one is left"),
			 ACataclysmArenaGate::CrashLine(ECataclysmArenaGate::East, 1).Contains(TEXT("1 left")));
	TestTrue(TEXT("the line for a second says it stops no more charges"),
			 ACataclysmArenaGate::CrashLine(ECataclysmArenaGate::East, 2).Contains(TEXT("stops no more charges")));

	AddInfo(FString::Printf(TEXT("GATE CRASHES: crashes counted %d %d %d, taken %d, stops a charge %s; lower edge in "
								 "from the face %.1f cm upright, %.1f after one, %.1f after two; west taken %d"),
							bFirst ? 1 : 0, bSecond ? 1 : 0, bThird ? 1 : 0, East->CrashesTaken(),
							East->WillStopACharge() ? TEXT("yes") : TEXT("no"), InWhole, InAfterOne, InAfterTwo,
							West->CrashesTaken()));
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmColosseumPathsTest,
	"Cataclysm.DungeonFloor.TheColosseumsTwoPathsAreTwoMetresWideAndCrossAtTheCentreAndBlockNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The colosseum's two paths (slice W3): one section of the round room's mesh, two flat slabs 2 m wide, one along X to
 * the wall's inner face at 24 m and one along Y to it at 18 m, 1 cm tall, under the centre stone's 2 cm; drawn in the
 * walls' material and made with NO COLLISION, so a trace down onto a path lands on the floor's top and a walker's
 * capsule crosses each from end to end. Prints "COLOSSEUM PATHS".
 */
bool FCataclysmColosseumPathsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmColosseumFloorTest;

	UWorld* World = nullptr;
	ACataclysmDungeonFloor* Floor = BuildColosseum(*this, World);
	if (!Floor)
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}

	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<int32> Triangles;
	Floor->RoundRoomSection(ACataclysmDungeonFloor::ColosseumPathsSection, Positions, Normals, Triangles);
	if (!TestTrue(TEXT("set-up: the paths' section is built"), Positions.Num() > 0))
	{
		World->DestroyWorld(false);
		return false;
	}
	const double Half = 100.0; // the proposal's "2 m wide", written here so a wrong width is noticed
	double LongestX = 0.0;
	double LongestY = 0.0;
	double WidestAlongX = 0.0;
	double WidestAlongY = 0.0;
	double Lowest = TNumericLimits<double>::Max();
	double Highest = -TNumericLimits<double>::Max();
	int32 Stray = 0;
	for (const FVector& Position : Positions)
	{
		LongestX = FMath::Max(LongestX, FMath::Abs(Position.X));
		LongestY = FMath::Max(LongestY, FMath::Abs(Position.Y));
		Lowest = FMath::Min(Lowest, Position.Z);
		Highest = FMath::Max(Highest, Position.Z);
		if (FMath::Abs(Position.X) > Half + 1.0)
		{
			WidestAlongX = FMath::Max(WidestAlongX, FMath::Abs(Position.Y));
		}
		if (FMath::Abs(Position.Y) > Half + 1.0)
		{
			WidestAlongY = FMath::Max(WidestAlongY, FMath::Abs(Position.X));
		}
		const bool bOnOne = (FMath::Abs(Position.Y) <= Half + 0.01 && FMath::Abs(Position.X) <= ColosseumA + 0.01)
			|| (FMath::Abs(Position.X) <= Half + 0.01 && FMath::Abs(Position.Y) <= ColosseumB + 0.01);
		Stray += bOnOne ? 0 : 1;
	}
	TestEqual(TEXT("**the path along X reaches the wall's inner face at 24 m**"), LongestX, ColosseumA, 0.01);
	TestEqual(TEXT("**the path along Y reaches it at 18 m**"), LongestY, ColosseumB, 0.01);
	TestEqual(TEXT("**the path along X is 2 m wide**"), 2.0 * WidestAlongX, 200.0, 0.01);
	TestEqual(TEXT("**the path along Y is 2 m wide**"), 2.0 * WidestAlongY, 200.0, 0.01);
	TestEqual(TEXT("**every vertex is on one of the two paths**"), Stray, 0);
	TestEqual(TEXT("**they lie on the floor's top**"), Lowest, 0.0, 0.01);
	TestEqual(TEXT("**half a centimetre tall**"), Highest, 0.5, 0.01);
	TestEqual(TEXT("**which is the height the header names**"), Highest,
			  static_cast<double>(ACataclysmDungeonFloor::ColosseumPathHeightCm), 0.01);
	TestTrue(TEXT("**under the centre stone's top, so the stone is drawn over the crossing**"),
			 ACataclysmDungeonFloor::ColosseumPathHeightCm < ACataclysmDungeonFloor::ColosseumCentreStoneHeightCm);
	TestFalse(TEXT("**the paths' section is made with no collision**"),
			  Floor->RoundRoomSectionCollides(ACataclysmDungeonFloor::ColosseumPathsSection));
	TestTrue(TEXT("**drawn with the wall blocks' material**"),
			 Floor->RoundRoom->GetMaterial(ACataclysmDungeonFloor::ColosseumPathsSection) == Floor->Walls->GetMaterial(0));

	// A TRACE DOWN ONTO EACH PATH lands on the floor's top, and A WALKER'S CAPSULE crosses each, end to end.
	const FVector Centre = Floor->GetActorLocation();
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ColosseumPathsTest), /*bTraceComplex=*/false);
	int32 LandedWrong = 0;
	for (const FVector& Offset :
		 {FVector(1000.0, 0.0, 0.0), FVector(-2000.0, 0.0, 0.0), FVector(0.0, 1000.0, 0.0), FVector(0.0, -1500.0, 0.0)})
	{
		FHitResult Hit;
		const bool bHit = World->LineTraceSingleByChannel(Hit, Centre + Offset + FVector(0.0, 0.0, 100.0),
														  Centre + Offset - FVector(0.0, 0.0, 100.0), ECC_Visibility, Query);
		LandedWrong += (bHit && FMath::Abs(Hit.ImpactPoint.Z - Centre.Z) <= 0.01) ? 0 : 1;
	}
	TestEqual(TEXT("**a trace down onto a path lands on the floor's top, not 1 cm up**"), LandedWrong, 0);
	const float CapsuleRadius = 34.0f;
	const float CapsuleHalfHeight = 88.0f;
	const FVector Lifted(0.0, 0.0, CapsuleHalfHeight + 2.0);
	int32 Blocked = 0;
	for (const TPair<FVector, FVector>& Walk :
		 {TPair<FVector, FVector>(FVector(-2000.0, 0.0, 0.0), FVector(2000.0, 0.0, 0.0)),
		  TPair<FVector, FVector>(FVector(0.0, -1400.0, 0.0), FVector(0.0, 1400.0, 0.0))})
	{
		FHitResult Hit;
		Blocked += World->SweepSingleByChannel(Hit, Centre + Walk.Key + Lifted, Centre + Walk.Value + Lifted,
											   FQuat::Identity, ECC_Pawn,
											   FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight), Query)
			? 1
			: 0;
	}
	TestEqual(TEXT("**a walker's capsule crosses each path from end to end unblocked**"), Blocked, 0);

	AddInfo(FString::Printf(TEXT("COLOSSEUM PATHS: along X to %.1f cm, %.1f wide; along Y to %.1f cm, %.1f wide; heights "
								 "%.2f to %.2f cm; collides %s; traces landing wrong %d; walkers blocked %d"),
							LongestX, 2.0 * WidestAlongX, LongestY, 2.0 * WidestAlongY, Lowest, Highest,
							Floor->RoundRoomSectionCollides(ACataclysmDungeonFloor::ColosseumPathsSection) ? TEXT("yes")
																										   : TEXT("no"),
							LandedWrong, Blocked));
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmColosseumAnswersTest,
	"Cataclysm.DungeonFloor.TheColosseumAnswersItsCentreHalfLengthsWhichGateAWallPointIsOnAndWhichQuarter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The colosseum's answers to its boss (slice W3), which the Warlord's slice reads: `FindColosseum` finds the built
 * colosseum and no other room; its centre is the floor's location and its half-lengths 24 m and 18 m. `WallPointAlong`,
 * from the centre and four other points on 72 bearings each, lands on the inner ellipse ahead of the point, and refuses
 * a point outside the wall. `GateAt` names each gate at its middle and 10 cm inside each edge, and no gate 10 cm outside
 * an edge, between gates, or 1 m in from the face. A line aimed at a gate's middle from elsewhere ends on that gate.
 * `QuarterOf` names eight points' quarters, NORTH BEING MINUS Y. Prints "COLOSSEUM ANSWERS".
 */
bool FCataclysmColosseumAnswersTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmColosseumFloorTest;
	using namespace CataclysmColosseumGateTest;

	UWorld* World = nullptr;
	ACataclysmDungeonFloor* Floor = BuildColosseum(*this, World);
	if (!Floor)
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}

	TestTrue(TEXT("**the built colosseum is found**"), ACataclysmDungeonFloor::FindColosseum(World) == Floor);
	const FCataclysmColosseumShape Room = Floor->ColosseumShape();
	const FVector Centre = Room.Centre;
	TestEqual(TEXT("**its centre is the floor's location**"), FVector::Dist(Centre, Floor->GetActorLocation()), 0.0,
			  0.001);
	TestEqual(TEXT("**half its length is 24 m**"), Room.HalfLengthCm, ColosseumA, 0.001);
	TestEqual(TEXT("**half its width is 18 m**"), Room.HalfWidthCm, ColosseumB, 0.001);

	// WHERE A LINE MEETS THE WALL.
	int32 Lines = 0;
	int32 LinesWrong = 0;
	double WorstOff = 0.0;
	for (const FVector& Offset : {FVector(0.0, 0.0, 0.0), FVector(1000.0, 500.0, 0.0), FVector(-1500.0, -800.0, 0.0),
								  FVector(0.0, 1200.0, 0.0), FVector(2000.0, 0.0, 0.0)})
	{
		const FVector From = Centre + Offset + FVector(0.0, 0.0, 37.0);
		for (int32 Bearing = 0; Bearing < 360; Bearing += 5)
		{
			++Lines;
			const double Angle = FMath::DegreesToRadians(static_cast<double>(Bearing));
			const FVector Towards(FMath::Cos(Angle), FMath::Sin(Angle), 0.25);
			FVector Wall;
			const bool bFound = Room.WallPointAlong(From, Towards, Wall);
			const double Off = FMath::Abs(OffTheEllipse(Wall - Centre, ColosseumA, ColosseumB));
			WorstOff = bFound ? FMath::Max(WorstOff, Off) : WorstOff;
			LinesWrong += (bFound && Off <= 1.0e-6 && FVector::DotProduct(Wall - From, Towards.GetSafeNormal2D()) >= 0.0
						   && FMath::Abs(Wall.Z - From.Z) <= 0.001)
				? 0
				: 1;
		}
	}
	TestEqual(TEXT("**a line from inside meets the inner ellipse ahead of it, at its own height**"), LinesWrong, 0);
	FVector Unused;
	TestFalse(TEXT("**a line from outside the wall is refused**"),
			  Room.WallPointAlong(Centre + FVector(3000.0, 0.0, 0.0), FVector(-1.0, 0.0, 0.0), Unused));
	TestFalse(TEXT("**and a line with no horizontal direction**"),
			  Room.WallPointAlong(Centre, FVector(0.0, 0.0, 1.0), Unused));

	// WHICH GATE A POINT ON THE WALL IS ON.
	auto OnTheWallAtY = [&](double Y, double SignX)
	{
		return Centre + FVector(SignX * ColosseumA * FMath::Sqrt(1.0 - FMath::Square(Y / ColosseumB)), Y, 0.0);
	};
	auto OnTheWallAtX = [&](double X, double SignY)
	{
		return Centre + FVector(X, SignY * ColosseumB * FMath::Sqrt(1.0 - FMath::Square(X / ColosseumA)), 0.0);
	};
	int32 GatesWrong = 0;
	FString GateSaid;
	for (const ECataclysmArenaGate Which : AllGates)
	{
		const bool bGreat = Which == ECataclysmArenaGate::East || Which == ECataclysmArenaGate::West;
		const double Sign = (Which == ECataclysmArenaGate::East || Which == ECataclysmArenaGate::South) ? 1.0 : -1.0;
		const double HalfWide = ProposalWidthCm(Which) * 0.5;
		const FVector Middle = Room.GateCentre(Which);
		const FVector InsideEdge = bGreat ? OnTheWallAtY(HalfWide - 10.0, Sign) : OnTheWallAtX(HalfWide - 10.0, Sign);
		const FVector OutsideEdge = bGreat ? OnTheWallAtY(HalfWide + 10.0, Sign) : OnTheWallAtX(HalfWide + 10.0, Sign);
		const FVector Inward = (Centre - Middle).GetSafeNormal2D();
		const bool bRight = Room.GateAt(Middle) == Which && Room.GateAt(InsideEdge) == Which
			&& Room.GateAt(OutsideEdge) == ECataclysmArenaGate::None
			&& Room.GateAt(Middle + Inward * 40.0) == Which
			&& Room.GateAt(Middle + Inward * 100.0) == ECataclysmArenaGate::None;
		GatesWrong += bRight ? 0 : 1;

		// AIMED AT IT from a point that is not on either axis.
		FVector Ended;
		const FVector From = Centre + FVector(-1500.0, 700.0, 0.0);
		const bool bEnded = Room.WallPointAlong(From, Middle - From, Ended);
		GatesWrong += (bEnded && Room.GateAt(Ended) == Which) ? 0 : 1;
		GateSaid += FString::Printf(TEXT("%s%s %s"), GateSaid.IsEmpty() ? TEXT("") : TEXT(", "),
									FCataclysmColosseumShape::GateName(Which), bRight ? TEXT("right") : TEXT("WRONG"));
	}
	int32 BetweenOnAGate = 0;
	for (const double Bearing : {45.0, 135.0, 225.0, 315.0})
	{
		BetweenOnAGate += Room.GateAt(ColosseumPoint(*Floor, Bearing, ColosseumInnerAlong(Bearing), 0.0))
				== ECataclysmArenaGate::None
			? 0
			: 1;
	}
	TestEqual(TEXT("**each gate at its middle and 10 cm inside each edge, not 10 cm outside, 40 cm in and not 1 m in, "
				   "and at the end of a line aimed at it**"),
			  GatesWrong, 0);
	TestEqual(TEXT("**a wall point between gates is on no gate**"), BetweenOnAGate, 0);

	// WHICH QUARTER. North is minus Y; a point on a line between quarters is on its plus side.
	const TPair<FVector, ECataclysmArenaQuarter> Quarters[] = {
		{FVector(500.0, -500.0, 0.0), ECataclysmArenaQuarter::EastNorth},
		{FVector(500.0, 500.0, 0.0), ECataclysmArenaQuarter::EastSouth},
		{FVector(-500.0, -500.0, 0.0), ECataclysmArenaQuarter::WestNorth},
		{FVector(-500.0, 500.0, 0.0), ECataclysmArenaQuarter::WestSouth},
		{FVector(2000.0, -1.0, 0.0), ECataclysmArenaQuarter::EastNorth},
		{FVector(-1.0, 1.0, 0.0), ECataclysmArenaQuarter::WestSouth},
		{FVector(0.0, -300.0, 0.0), ECataclysmArenaQuarter::EastNorth},
		{FVector(-300.0, 0.0, 0.0), ECataclysmArenaQuarter::WestSouth},
	};
	int32 QuartersWrong = 0;
	for (const TPair<FVector, ECataclysmArenaQuarter>& Asked : Quarters)
	{
		QuartersWrong += Room.QuarterOf(Centre + Asked.Key) == Asked.Value ? 0 : 1;
	}
	TestEqual(TEXT("**each of eight points is in its quarter, north being minus Y**"), QuartersWrong, 0);

	// THE CONTROL: a world whose only floor is the round room has no colosseum.
	UWorld* Other = CataclysmDungeonFloorTest::MakeWorldThatHasBegunPlay();
	ACataclysmDungeonFloor* Round = Other ? CataclysmDungeonFloorTest::SpawnFloor(Other) : nullptr;
	const bool bRound = Round
		&& Round->Build(CataclysmDungeonFloorTest::PlanFor(1, ECataclysmFloorLayout::CataclysmBossRoom));
	TestTrue(TEXT("set-up: the other world holds a built round room"), bRound);
	TestNull(TEXT("**a world with only the round room has no colosseum**"), ACataclysmDungeonFloor::FindColosseum(Other));

	AddInfo(FString::Printf(TEXT("COLOSSEUM ANSWERS: %d lines to the wall, %d wrong (worst %.2e off the ellipse); gates %s; "
								 "between gates on a gate %d; quarters wrong %d of 8; round room's world has a colosseum %s"),
							Lines, LinesWrong, WorstOff, *GateSaid, BetweenOnAGate, QuartersWrong,
							ACataclysmDungeonFloor::FindColosseum(Other) ? TEXT("yes") : TEXT("no")));
	if (Other)
	{
		Other->DestroyWorld(false);
	}
	World->DestroyWorld(false);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
