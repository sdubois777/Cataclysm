// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Dungeon/CataclysmBreakablePillar.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Engine/World.h"
#include "NavModifierComponent.h"
#include "ProceduralMeshComponent.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The round boss room's pillars that break. Issue #3037, slice S4, P4 of `docs/Proposal_Psyker_Boss_Fight.md`: "Put a
 * pillar between yourself and the Psyker: the block stops on geometry. Each pillar breaks after three blocks".
 *
 * The pillar on its own: three blocks break it and two do not, a struck pillar darkens, a broken one opens its cell and
 * no longer stops a shot's trace. The Psyker's Hurled Ruin counting its blocks is tested after these, and the
 * navigation mesh in the editor module (`CataclysmDungeonNavigationTests.cpp`).
 */

namespace CataclysmBreakablePillarTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	/** A round boss room, built at the origin, or null. */
	ACataclysmDungeonFloor* BuildBossRoom(UWorld* World)
	{
		if (!World)
		{
			return nullptr;
		}
		ACataclysmDungeonFloor* Floor =
			World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = 1;
		Request.FloorNumber = 1;
		Request.Layout = ECataclysmFloorLayout::CataclysmBossRoom;
		return (Floor && Floor->Build(FCataclysmFloorGenerator::Generate(Request))) ? Floor : nullptr;
	}

	/** The east pillar: the first the generator lists. */
	ACataclysmBreakablePillar* EastPillar(const ACataclysmDungeonFloor& Floor)
	{
		for (ACataclysmBreakablePillar* Pillar : Floor.StandingPillars())
		{
			if (Pillar->StandsOn() == Floor.GetPlan().PillarSpots[0])
			{
				return Pillar;
			}
		}
		return nullptr;
	}

	/**
	 * Whether a Visibility trace 1 m above the floor, from 3 m west of `Middle` to 3 m east of it, stops on anything:
	 * the trace a shot makes for geometry (`ACataclysmProjectile::TraceStep`), across the pillar's middle.
	 */
	bool ATraceAcrossStops(UWorld* World, const FVector& Middle, AActor** OutHit = nullptr)
	{
		FHitResult Hit;
		const FVector Up(0.0, 0.0, 100.0);
		const bool bStopped = World->LineTraceSingleByChannel(Hit, Middle + Up - FVector(300.0, 0.0, 0.0),
															  Middle + Up + FVector(300.0, 0.0, 0.0), ECC_Visibility);
		if (OutHit)
		{
			*OutHit = bStopped ? Hit.GetActor() : nullptr;
		}
		return bStopped;
	}
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPillarBreaksOnItsThirdBlockTest,
	"Cataclysm.BreakablePillar.ItBreaksOnItsThirdBlockAndNotBefore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPillarBreaksOnItsThirdBlockTest::RunTest(const FString&)
{
	using namespace CataclysmBreakablePillarTest;

	// THE PROPOSAL: "Each pillar breaks after three blocks". The coordinating session, 2026-12-04: it breaks as the
	// third block's burst lands, so a pillar always stops three; it darkens a step with each of the first two; broken,
	// its cell is walkable in the plan and the actor is gone.
	UWorld* World = MakeWorldThatHasBegunPlay();
	ACataclysmDungeonFloor* Floor = BuildBossRoom(World);
	if (!TestNotNull(TEXT("set-up: a boss room was built"), Floor))
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}
	ACataclysmBreakablePillar* Pillar = EastPillar(*Floor);
	if (!TestNotNull(TEXT("set-up: its east pillar stands"), Pillar))
	{
		World->DestroyWorld(false);
		return false;
	}
	const FIntPoint Cell = Pillar->StandsOn();
	TestEqual(TEXT("set-up: three blocks break one"), ACataclysmBreakablePillar::BlocksToBreak, 3);
	TestFalse(TEXT("set-up: its cell is not walkable"), Floor->GetPlan().IsFloor(Cell));
	TestTrue(TEXT("set-up: it is drawn with the walls' material"), Pillar->DrawnBrightness() < 0.0f);
	TestNotNull(TEXT("set-up: it has its navigation modifier"), Pillar->NavigationBlock());

	TestFalse(TEXT("**the first block does not break it**"), Pillar->TakeABlock());
	TestEqual(TEXT("**and it darkens to its first step**"), Pillar->DrawnBrightness(),
			  ACataclysmBreakablePillar::BrightnessAfterOneBlock);
	TestFalse(TEXT("**the second does not**"), Pillar->TakeABlock());
	TestEqual(TEXT("**and it darkens to its second step**"), Pillar->DrawnBrightness(),
			  ACataclysmBreakablePillar::BrightnessAfterTwoBlocks);
	TestEqual(TEXT("it has taken two"), Pillar->BlocksTaken(), 2);
	TestFalse(TEXT("**after two its cell is still not walkable**"), Floor->GetPlan().IsFloor(Cell));
	TestEqual(TEXT("and four pillars stand"), Floor->StandingPillars().Num(), 4);

	TestTrue(TEXT("**the third breaks it**"), Pillar->TakeABlock());
	TestTrue(TEXT("it says it is broken"), Pillar->IsBroken());
	TestFalse(TEXT("**the actor is gone**"), IsValid(Pillar));
	TestTrue(TEXT("**its cell is walkable in the plan**"), Floor->GetPlan().IsFloor(Cell));
	TestEqual(TEXT("**three pillars stand**"), Floor->StandingPillars().Num(), 3);

	// AND NO OTHER CELL OPENS THAT WAY: only a pillar spot that is still Solid.
	TestFalse(TEXT("a cell that is not a pillar spot is not opened"), Floor->OpenPillarCell(FIntPoint(0, 0)));
	TestFalse(TEXT("nor one already open"), Floor->OpenPillarCell(Cell));

	World->DestroyWorld(false);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPillarStopsATraceUntilItBreaksTest,
	"Cataclysm.BreakablePillar.ItStopsAShotsTraceUntilItBreaks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPillarStopsATraceUntilItBreaksTest::RunTest(const FString&)
{
	using namespace CataclysmBreakablePillarTest;

	// A SHOT FINDS GEOMETRY WITH A VISIBILITY TRACE, so that is what a pillar must stop, and stop as itself: the shot
	// is told which actor stopped it, and that actor must be the pillar for its block to count. Broken, nothing is
	// there: the trace across its middle reaches 3 m past it.
	UWorld* World = MakeWorldThatHasBegunPlay();
	ACataclysmDungeonFloor* Floor = BuildBossRoom(World);
	ACataclysmBreakablePillar* Pillar = Floor ? EastPillar(*Floor) : nullptr;
	if (!TestNotNull(TEXT("set-up: a boss room with its east pillar"), Pillar))
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}
	const FVector Middle = Pillar->GetActorLocation();

	AActor* Stopper = nullptr;
	TestTrue(TEXT("**a trace across a standing pillar stops**"), ATraceAcrossStops(World, Middle, &Stopper));
	TestTrue(TEXT("**on the pillar itself**"), Stopper == Pillar);
	TestTrue(TEXT("which the shot can name as a pillar"), ACataclysmBreakablePillar::From(Stopper) == Pillar);

	Pillar->TakeABlock();
	Pillar->TakeABlock();
	TestTrue(TEXT("after two blocks it still stops one"), ATraceAcrossStops(World, Middle));
	Pillar->TakeABlock();
	TestFalse(TEXT("**broken, the same trace passes**"), ATraceAcrossStops(World, Middle));

	World->DestroyWorld(false);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
