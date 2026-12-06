// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsykerBodyCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Dungeon/CataclysmBreakablePillar.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Engine/World.h"
#include "NavModifierComponent.h"
#include "Player/CataclysmPlayerState.h"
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

	/** A creature on `Side` at `Where`, spawned far off and moved, so no capsule starts inside another. */
	template <typename T = ACataclysmEnemyCharacter>
	T* SpawnOn(UWorld* World, ECataclysmTeam Side, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		T* Actor = World->SpawnActor<T>(T::StaticClass(), FVector(30000.0f, 30000.0f, 0.0f), FRotator::ZeroRotator,
										Params);
		if (Actor)
		{
			Actor->SetGenericTeamId(UCataclysmTeams::IdFor(Side));
			Actor->SetHealth(100000.0f);
			Actor->SetActorLocation(Where);
		}
		return Actor;
	}

	/** What a shot said when it stopped: whether geometry blocked it, and what. */
	struct FStopped
	{
		bool bStopped = false;
		bool bBlocked = false;
		TWeakObjectPtr<AActor> By;
	};

	/** Listens for `Shot` to stop, then flies it until it does, in steps of 1/60 s, for at most 5 s. */
	FStopped FlyUntilItStops(ACataclysmProjectile* Shot)
	{
		TSharedRef<FStopped> Heard = MakeShared<FStopped>();
		if (!Shot)
		{
			return *Heard;
		}
		Shot->OnFinished.AddLambda([Heard](ACataclysmProjectile* Done)
		{
			Heard->bStopped = true;
			Heard->bBlocked = Done->bBlockedByGeometry;
			Heard->By = Done->WhatBlockedIt();
		});
		for (int32 Step = 0; Step < 300 && IsValid(Shot) && Shot->Step(1.0f / 60.0f); ++Step)
		{
		}
		return *Heard;
	}

	/** Where the Psyker stands and throws from: the room's centre, 1 m up, so the block flies above the floor. */
	const FVector ThrowFrom(0.0, 0.0, 100.0);

	/** Where it throws: 13 m east, past the east pillar, whose far face is its centre distance plus its radius
	 *  (`ACataclysmDungeonFloor::RoundRoomPillarRadiusCm`). */
	const FVector ThrowAt(1300.0, 0.0, 100.0);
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

	// THE LINE `TakeABlock` SAYS, the coordinating session's ruling of 2026-12-05: the owner's sixth fight could not say
	// which pillars the Nova wore. Its words here; that `TakeABlock` says it is read from its source in
	// `tools/tests/test_breakable_pillars_match_the_proposal.py`.
	const FString Name = Pillar->GetName();
	const FVector At = Pillar->GetActorLocation();
	TestEqual(TEXT("**after its second block it says one of three left**"),
			  ACataclysmBreakablePillar::BlockLine(Pillar, 2, /*bBroke=*/false),
			  FString::Printf(TEXT("PILLAR %s at X=%.0f Y=%.0f took a block: 1 of 3 left"), *Name, At.X, At.Y));
	TestEqual(TEXT("**and on its third that it broke**"), ACataclysmBreakablePillar::BlockLine(Pillar, 3, /*bBroke=*/true),
			  FString::Printf(TEXT("PILLAR %s at X=%.0f Y=%.0f broke on its block 3 of 3"), *Name, At.X, At.Y));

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

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPillarCountsThePsykersBlocksTest,
	"Cataclysm.BreakablePillar.APsykersBlockThatStopsOnItCountsAndTheThirdBreaksIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPillarCountsThePsykersBlocksTest::RunTest(const FString&)
{
	using namespace CataclysmBreakablePillarTest;

	// "Put a pillar between yourself and the Psyker: the block stops on geometry. Each pillar breaks after three
	// blocks." The Psyker in the room's centre throws Hurled Ruin east, through the east pillar 8 m out: each block stops
	// on it and is counted, and the third breaks it. A fourth, thrown the same way, then flies past where it stood.
	UWorld* World = MakeWorldThatHasBegunPlay();
	ACataclysmDungeonFloor* Floor = BuildBossRoom(World);
	ACataclysmBreakablePillar* Pillar = Floor ? EastPillar(*Floor) : nullptr;
	ACataclysmPsykerCharacter* Psyker =
		Pillar ? SpawnOn<ACataclysmPsykerCharacter>(World, ECataclysmTeam::Monsters, ThrowFrom) : nullptr;
	if (!TestNotNull(TEXT("set-up: a boss room, its east pillar and a Psyker in its centre"), Psyker))
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}

	FString Throws;
	for (int32 Throw = 1; Throw <= ACataclysmBreakablePillar::BlocksToBreak; ++Throw)
	{
		Psyker->UseEnemyAbility(ACataclysmPsykerCharacter::HurledRuinAbility, nullptr, ThrowAt);
		const FStopped Heard = FlyUntilItStops(Psyker->LastRuinHurled.Get());
		Throws += FString::Printf(TEXT("%sblock %d: stopped %s, blocked %s"), Throws.IsEmpty() ? TEXT("") : TEXT("; "),
								  Throw, Heard.bStopped ? TEXT("yes") : TEXT("NO"), Heard.bBlocked ? TEXT("yes") : TEXT("NO"));
		TestTrue(FString::Printf(TEXT("**block %d stopped on the pillar**"), Throw), Heard.bBlocked);
		// NOT ASKED OF THE THIRD: the Psyker hears it stop first and breaks the pillar, so by the time this test hears
		// it, what stopped it is gone.
		if (Throw < ACataclysmBreakablePillar::BlocksToBreak)
		{
			TestTrue(FString::Printf(TEXT("block %d named the pillar as what stopped it"), Throw), Heard.By.Get() == Pillar);
			TestEqual(FString::Printf(TEXT("**after block %d the pillar has counted %d**"), Throw, Throw),
					  Pillar->BlocksTaken(), Throw);
		}
	}
	AddInfo(Throws);
	TestFalse(TEXT("**the third block broke it**"), IsValid(Pillar));
	TestEqual(TEXT("three pillars stand"), Floor->StandingPillars().Num(), 3);

	Psyker->UseEnemyAbility(ACataclysmPsykerCharacter::HurledRuinAbility, nullptr, ThrowAt);
	const FStopped Fourth = FlyUntilItStops(Psyker->LastRuinHurled.Get());
	TestTrue(TEXT("set-up: the fourth block stopped"), Fourth.bStopped);
	TestFalse(TEXT("**the fourth flies past where the pillar stood**"), Fourth.bBlocked);

	World->DestroyWorld(false);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPillarIgnoresOtherShotsTest,
	"Cataclysm.BreakablePillar.AShotThatIsNotThePsykersBlockDoesNotCount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPillarIgnoresOtherShotsTest::RunTest(const FString&)
{
	using namespace CataclysmBreakablePillarTest;

	// THE COORDINATING SESSION'S JUDGEMENT, 2026-12-04: only the Psyker's Hurled Ruin wears a pillar down. A player's
	// shot fired the same way stops on the pillar, and names it, and is not counted, however many are fired.
	UWorld* World = MakeWorldThatHasBegunPlay();
	ACataclysmDungeonFloor* Floor = BuildBossRoom(World);
	ACataclysmBreakablePillar* Pillar = Floor ? EastPillar(*Floor) : nullptr;
	ACataclysmEnemyCharacter* Shooter =
		Pillar ? SpawnOn(World, ECataclysmTeam::Players, ThrowFrom) : nullptr;
	if (!TestNotNull(TEXT("set-up: a boss room, its east pillar and a shooter on the player's side"), Shooter))
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}

	int32 StoppedOnIt = 0;
	for (int32 Shot = 0; Shot < ACataclysmBreakablePillar::BlocksToBreak + 1; ++Shot)
	{
		ACataclysmProjectile* Fired = ACataclysmProjectile::Fire(
			Shooter, ThrowFrom, ThrowAt, ACataclysmPsykerCharacter::HurledRuinRadiusCm,
			ACataclysmPsykerCharacter::HurledRuinSpeedCmPerSecond, /*InPierce=*/0, /*bInReturns=*/false, 100.0f,
			FGameplayTagContainer(), /*bInBurns=*/false);
		const FStopped Heard = FlyUntilItStops(Fired);
		StoppedOnIt += (Heard.bBlocked && Heard.By.Get() == Pillar) ? 1 : 0;
	}
	TestEqual(TEXT("set-up: all four shots stopped on the pillar and named it"), StoppedOnIt, 4);
	TestTrue(TEXT("**the pillar still stands**"), IsValid(Pillar) && !Pillar->IsBroken());
	TestEqual(TEXT("**and has counted none of them**"), IsValid(Pillar) ? Pillar->BlocksTaken() : -1, 0);

	World->DestroyWorld(false);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPillarCountsASplitBodysBlocksTest,
	"Cataclysm.BreakablePillar.AMirrorSplitBodysBlockCountsAsThePsykersDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPillarCountsASplitBodysBlocksTest::RunTest(const FString&)
{
	using namespace CataclysmBreakablePillarTest;

	// "PILLARS BREAK AFTER THREE BLOCKS, AS BEFORE, AT THE SAME RATE AS ONE PSYKER" during Mirror Split. A body
	// (`ACataclysmPsykerBodyCharacter`) throws Hurled Ruin through the Psyker's own `UseEnemyAbility`, which listens for
	// the block to stop, so a body's block counts as the Psyker's does. A body throwing east from the room's centre, as
	// the Psyker does in the test above: each block stops on the east pillar and is counted, and the third breaks it.
	UWorld* World = MakeWorldThatHasBegunPlay();
	ACataclysmDungeonFloor* Floor = BuildBossRoom(World);
	ACataclysmBreakablePillar* Pillar = Floor ? EastPillar(*Floor) : nullptr;
	ACataclysmPsykerBodyCharacter* Body =
		Pillar ? SpawnOn<ACataclysmPsykerBodyCharacter>(World, ECataclysmTeam::Monsters, ThrowFrom) : nullptr;
	if (!TestNotNull(TEXT("set-up: a boss room, its east pillar and a Mirror Split body in its centre"), Body))
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}

	for (int32 Throw = 1; Throw <= ACataclysmBreakablePillar::BlocksToBreak; ++Throw)
	{
		Body->UseEnemyAbility(ACataclysmPsykerCharacter::HurledRuinAbility, nullptr, ThrowAt);
		ACataclysmProjectile* Block = Body->LastRuinHurled.Get();
		if (!TestNotNull(FString::Printf(TEXT("set-up: the body threw block %d"), Throw), Block))
		{
			World->DestroyWorld(false);
			return false;
		}
		const FStopped Heard = FlyUntilItStops(Block);
		TestTrue(FString::Printf(TEXT("**the body's block %d stopped on the pillar**"), Throw), Heard.bBlocked);
		if (Throw < ACataclysmBreakablePillar::BlocksToBreak)
		{
			TestEqual(FString::Printf(TEXT("**after the body's block %d the pillar has counted %d**"), Throw, Throw),
					  Pillar->BlocksTaken(), Throw);
		}
	}
	TestFalse(TEXT("**the body's third block broke it**"), IsValid(Pillar));
	TestEqual(TEXT("three pillars stand"), Floor->StandingPillars().Num(), 3);

	World->DestroyWorld(false);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPillarStopsAShotSentOnPastThePlayerTest,
	"Cataclysm.BreakablePillar.APillarShotSentOnPastWhereThePlayerStoodStopsOnAStonePillar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPillarStopsAShotSentOnPastThePlayerTest::RunTest(const FString&)
{
	using namespace CataclysmBreakablePillarTest;

	// THE COORDINATING SESSION, 2026-12-06: a pillar shot flies on past where the player stood to the room's width,
	// and "walls and stone pillars still stop them". The Psyker in the room's centre raises its anchors, and one is
	// moved 16 m north of the east stone pillar; the player stands half-way between the two, then steps 5 m aside. That
	// anchor's shot flies on past where the player stood and stops on the stone pillar, well short of 44 m, and the
	// pillar does not count it as a block, which only Hurled Ruin's are.
	UWorld* World = MakeWorldThatHasBegunPlay();
	ACataclysmDungeonFloor* Floor = BuildBossRoom(World);
	ACataclysmBreakablePillar* Stone = Floor ? EastPillar(*Floor) : nullptr;
	ACataclysmPsykerCharacter* Psyker =
		Stone ? SpawnOn<ACataclysmPsykerCharacter>(World, ECataclysmTeam::Monsters, ThrowFrom) : nullptr;
	ACataclysmPlayerState* State = Psyker ? World->SpawnActor<ACataclysmPlayerState>() : nullptr;
	ACataclysmPlayerCharacter* Player =
		State ? World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 1500.0, 100.0), FRotator::ZeroRotator)
			  : nullptr;
	if (!TestNotNull(TEXT("set-up: a boss room, its east stone pillar, a Psyker in its centre and a player"), Player))
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		return false;
	}
	Player->SetPlayerState(State);
	Player->OnRep_PlayerState();
	if (!TestEqual(TEXT("set-up: its three anchors rise"), Psyker->RaiseSoulAnchors(),
				   ACataclysmPsykerCharacter::SoulAnchorCount))
	{
		World->DestroyWorld(false);
		return false;
	}

	// ONE ANCHOR MOVED 16 M NORTH OF THE STONE PILLAR, so its line south to the pillar meets nothing else: the north
	// pillar stands 8 m off that line and the Psyker 8 m. Where the ring put it, every anchor's line to the east pillar
	// either is too short to stand a player half-way along or passes within a shot's reach of the north pillar.
	ACataclysmEnemyCharacter* Anchor = Psyker->SoulAnchors[0].Get();
	if (!TestNotNull(TEXT("set-up: the first anchor"), Anchor))
	{
		World->DestroyWorld(false);
		return false;
	}
	const FVector StoneAt = Stone->GetActorLocation();
	const FVector AnchorAt(StoneAt.X, StoneAt.Y + 1600.0, Anchor->GetActorLocation().Z);
	Anchor->SetActorLocation(AnchorAt);
	const FVector Toward = FVector(StoneAt.X - AnchorAt.X, StoneAt.Y - AnchorAt.Y, 0.0).GetSafeNormal();
	const FVector Stood(StoneAt.X, StoneAt.Y + 800.0, Player->GetActorLocation().Z);
	Player->SetActorLocation(Stood);
	const int32 Fired = Psyker->FirePillarShots();
	if (!TestEqual(TEXT("set-up: each anchor fired"), Fired, ACataclysmPsykerCharacter::SoulAnchorCount))
	{
		World->DestroyWorld(false);
		return false;
	}
	Player->SetActorLocation(Stood + FVector(-Toward.Y, Toward.X, 0.0) * 500.0);
	// THE MOVED ANCHOR'S SHOT: the one that started nearest it.
	ACataclysmProjectile* Shot = nullptr;
	for (const TWeakObjectPtr<ACataclysmProjectile>& Each : Psyker->LastPillarShots)
	{
		if (Each.IsValid() &&
			(!Shot || FVector::Dist2D(Each->StartedAt, AnchorAt) < FVector::Dist2D(Shot->StartedAt, AnchorAt)))
		{
			Shot = Each.Get();
		}
	}
	if (!TestTrue(TEXT("set-up: the moved anchor's shot"), Shot && FVector::Dist2D(Shot->StartedAt, AnchorAt) < 300.0))
	{
		World->DestroyWorld(false);
		return false;
	}
	const float ToWhereThePlayerStood = FVector::Dist2D(Shot->StartedAt, Stood);
	const FStopped Heard = FlyUntilItStops(Shot);
	const float Flew = IsValid(Shot) ? FVector::Dist2D(Shot->StartedAt, Shot->FurthestReached) : -1.0f;
	AddInfo(FString::Printf(TEXT("aimed %.0f cm out at where the player stood; flew %.0f cm; stopped %s, by geometry %s"),
							ToWhereThePlayerStood, Flew, Heard.bStopped ? TEXT("yes") : TEXT("NO"),
							Heard.bBlocked ? TEXT("yes") : TEXT("NO")));
	TestTrue(TEXT("set-up: the shot stopped"), Heard.bStopped);
	TestTrue(*FString::Printf(TEXT("**it flew on past where the player stood: %.0f cm, past %.0f**"), Flew,
							  ToWhereThePlayerStood), Flew > ToWhereThePlayerStood + 100.0f);
	TestTrue(TEXT("**it stopped on geometry**"), Heard.bBlocked);
	TestTrue(TEXT("**on the stone pillar**"), Heard.By.Get() == Stone);
	TestTrue(*FString::Printf(TEXT("**well short of its 44 m reach: %.0f cm**"), Flew),
			 Flew < ACataclysmPsykerCharacter::SteadyShotReachCm() - 1000.0f);
	TestTrue(TEXT("**the stone pillar still stands**"), IsValid(Stone) && !Stone->IsBroken());
	TestEqual(TEXT("**and counted no block: only Hurled Ruin's are**"), IsValid(Stone) ? Stone->BlocksTaken() : -1, 0);

	World->DestroyWorld(false);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
