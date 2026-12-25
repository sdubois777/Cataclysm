// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "GameFramework/PlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for the way down to the next floor, issue #40.
 *
 * WHAT THEY REACH AND WHAT THEY DO NOT. The stairs notice the player by
 * comparing two positions rather than by an overlap, which is what makes the
 * whole floor change reachable from a headless test: `ArriveAt` takes a position,
 * so a test can hand it one. The one line these cannot reach is
 * `LookForThePlayer` finding the pawn through `GetFirstPlayerController`, because
 * an automation test has no player controller and cannot be given one --
 * `Tests/CataclysmTestWorld.h` records why. That line is the whole of what is
 * untested here.
 */

namespace CataclysmStairsTest
{
	ACataclysmDungeonGameMode* SpawnMode(UWorld* World)
	{
		return World ? World->SpawnActor<ACataclysmDungeonGameMode>() : nullptr;
	}

	/** A dungeon game mode standing on a built, populated floor with stairs. */
	ACataclysmDungeonGameMode* SpawnModeOnAFloor(UWorld* World, float EnemyScale)
	{
		ACataclysmDungeonGameMode* Mode = SpawnMode(World);
		if (!Mode)
		{
			return nullptr;
		}

		// A THIN FLOOR UNLESS A TEST ASKS OTHERWISE. These tests are about the
		// stairs, and spawning three floors' worth of characters to prove one
		// floor replaced another is slower for no extra evidence.
		Mode->EnemyScale = EnemyScale;
		return Mode->GoToFloor(1) ? Mode : nullptr;
	}
}

// ---------------------------------------------------------------------------
// The marker itself
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStairsReachTest,
	"Cataclysm.DungeonStairs.TheyAreTakenByStandingOnThemAndNotFromAcrossTheRoom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStairsReachTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStairsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmDungeonStairs* Stairs =
		World->SpawnActor<ACataclysmDungeonStairs>();
	if (!TestNotNull(TEXT("the stairs spawned"), Stairs))
	{
		return false;
	}

	const FVector Exit(1000.0f, 2000.0f, 50.0f);
	Stairs->PlaceAt(Exit);

	TestTrue(TEXT("standing on them is close enough"),
			 Stairs->IsWithinReach(Exit));

	// THE REACH IS HALF A CELL, so the next cell along is not close enough. A
	// reach that covered the neighbouring cells would take the player down a
	// floor as they walked past the stairs on their way somewhere else.
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;
	TestFalse(FString::Printf(
		TEXT("the next cell along, %.0f cm away, is not"), Cell),
		Stairs->IsWithinReach(Exit + FVector(Cell, 0.0f, 0.0f)));

	TestTrue(TEXT("just inside the reach is close enough"),
			 Stairs->IsWithinReach(
				 Exit + FVector(ACataclysmDungeonStairs::ReachCm - 1.0f, 0.0f, 0.0f)));
	TestFalse(TEXT("and just outside it is not"),
			  Stairs->IsWithinReach(
				  Exit + FVector(ACataclysmDungeonStairs::ReachCm + 1.0f, 0.0f, 0.0f)));

	// HEIGHT IS IGNORED, because the marker is a platform the player may be
	// standing on top of. A distance that counted height would ask the player to
	// be at the marker's own height as well as its position, and standing on the
	// top step would then not count as arriving.
	TestTrue(FString::Printf(
		TEXT("standing on the top step, %.0f cm up, still counts"),
		ACataclysmDungeonStairs::TierCount * ACataclysmDungeonStairs::TierRiseCm),
		Stairs->IsWithinReach(Exit + FVector(0.0f, 0.0f,
			ACataclysmDungeonStairs::TierCount * ACataclysmDungeonStairs::TierRiseCm)));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStairsShapeTest,
	"Cataclysm.DungeonStairs.TheyAreBuiltAsStepsAPlayerCanWalkUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStairsShapeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStairsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmDungeonStairs* Stairs =
		World->SpawnActor<ACataclysmDungeonStairs>();
	if (!TestNotNull(TEXT("the stairs spawned"), Stairs))
	{
		return false;
	}

	TestEqual(TEXT("nothing is drawn before they are placed"),
			  Stairs->StepBlockCount(), 0);

	Stairs->PlaceAt(FVector(500.0f, 500.0f, 0.0f));
	TestEqual(TEXT("placing them builds one block per step"),
			  Stairs->StepBlockCount(), ACataclysmDungeonStairs::TierCount);

	// PLACING THEM AGAIN MOVES THEM RATHER THAN DRAWING A SECOND SET. Going down
	// a floor moves this actor, so a marker that added its blocks again would
	// leave a taller and taller pile after every flight.
	Stairs->PlaceAt(FVector(9000.0f, 9000.0f, 0.0f));
	TestEqual(TEXT("placing them a second time still draws one block per step"),
			  Stairs->StepBlockCount(), ACataclysmDungeonStairs::TierCount);
	TestTrue(TEXT("and they are where they were put"),
			 FVector::Dist(Stairs->GetActorLocation(),
						   FVector(9000.0f, 9000.0f, 0.0f)) < 1.0f);

	// EVERY STEP IS ONE A CHARACTER CAN WALK UP. Unreal's default
	// `MaxStepHeight` is 45 cm; a step taller than that would stop the player at
	// the bottom of a marker they are supposed to be able to stand on, and would
	// also be an obstacle the navigation mesh does not know about.
	constexpr float MostACharacterStepsOverCm = 45.0f;
	TestTrue(FString::Printf(
		TEXT("each step rises %.0f cm, which a character can walk up"),
		ACataclysmDungeonStairs::TierRiseCm),
		ACataclysmDungeonStairs::TierRiseCm < MostACharacterStepsOverCm);

	// AND THE MARKER FITS THE CELL IT MARKS. A marker wider than a cell would
	// stand in the cells beside the exit, which may be solid rock.
	TestTrue(FString::Printf(
		TEXT("the widest step is %.0f cm, within a cell's %.0f"),
		ACataclysmDungeonStairs::WidestTierCm,
		FCataclysmFloorGenerator::CellSizeCm),
		ACataclysmDungeonStairs::WidestTierCm
			<= FCataclysmFloorGenerator::CellSizeCm);

	// IT MUST NOT CHANGE THE NAVIGATION MESH. The floor's own tests measure what
	// can be walked on against the floor plan, and the exit is the one cell the
	// player has to be able to reach.
	if (const UInstancedStaticMeshComponent* Blocks = Stairs->Steps)
	{
		TestFalse(TEXT("the steps are invisible to navigation"),
				  Blocks->CanEverAffectNavigation());
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStairsLookTest,
	"Cataclysm.DungeonStairs.TheyAreSeenAsStoneAndWalkedOnAsBlocks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStairsLookTest::RunTest(const FString& Parameters)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmDungeonStairs* Stairs = World->SpawnActor<ACataclysmDungeonStairs>();
	if (!TestNotNull(TEXT("the stairs spawned"), Stairs)
		|| !TestNotNull(TEXT("their model is there"), Stairs->Look->GetStaticMesh().Get())
		|| !TestNotNull(TEXT("and their grate's"), Stairs->Grate->GetStaticMesh().Get()))
	{
		return false;
	}
	Stairs->PlaceAt(FVector(500.0f, 500.0f, 0.0f));

	TestTrue(TEXT("the model is seen"), Stairs->AreSeen() && Stairs->Look->IsVisible());
	TestFalse(TEXT("**and the blocks are not**"), Stairs->Steps->IsVisible());
	TestEqual(TEXT("**which stop whoever walks into them, as before**"), Stairs->Steps->GetCollisionProfileName(), FName(TEXT("BlockAll")));
	TestFalse(TEXT("the model stops nobody"), Stairs->Look->IsCollisionEnabled() || Stairs->Grate->IsCollisionEnabled());

	// WHAT IS SEEN IS WHERE WHAT IS WALKED ON IS. Some broken stones lie up to 12 cm before the lowest step.
	// THE BLOCKS ARE ASKED TO MEASURE THEMSELVES: the engine does it for such blocks only when it draws them, and these are never drawn.
	Stairs->Steps->UpdateBounds();
	const FBox Seen = Stairs->Look->Bounds.GetBox();
	const FBox Walked = Stairs->Steps->Bounds.GetBox();
	TestTrue(FString::Printf(TEXT("the model fits the blocks: %s against %s"), *Seen.ToString(), *Walked.ToString()),
			 Seen.Min.Equals(Walked.Min, 12.0) && Seen.Max.Equals(Walked.Max, 12.0));

	// THE FLIGHT GOES DOWN AWAY FROM THE CAMERA, which looks along +X: the broken corner is before it, on its right.
	TestTrue(TEXT("the pieces of the broken corner lie before them and to the right"),
			 Walked.Min.X - Seen.Min.X > 2.0 && Seen.Max.Y - Walked.Max.Y > 2.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStairsGrateTest,
	"Cataclysm.DungeonStairs.AGrateLiesOverThemWhileTheyAreShutAndFallsAsTheyOpen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStairsGrateTest::RunTest(const FString& Parameters)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmDungeonStairs* Stairs = World->SpawnActor<ACataclysmDungeonStairs>();
	if (!TestNotNull(TEXT("the stairs spawned"), Stairs))
	{
		return false;
	}
	Stairs->PlaceAt(FVector(500.0f, 500.0f, 0.0f));
	TestFalse(TEXT("no grate where nothing shuts them"), Stairs->AreBarred() || Stairs->GrateIsSeen());

	Stairs->Bar();
	TestTrue(TEXT("shut, it lies there"), Stairs->AreBarred() && Stairs->GrateIsSeen());
	TestEqual(TEXT("at rest"), static_cast<float>(Stairs->Grate->GetRelativeLocation().Z), 0.0f, 0.01f);

	Stairs->Unbar(/*bAtOnce=*/false);
	Stairs->AdvanceSteps(0.3f);
	TestTrue(TEXT("0.3 s after they open it is still falling"), Stairs->AreBarred() && Stairs->GrateIsSeen());
	TestTrue(TEXT("and has gone down"), Stairs->Grate->GetRelativeLocation().Z < -30.0);
	Stairs->Unbar(/*bAtOnce=*/false);
	Stairs->AdvanceSteps(0.15f);
	TestFalse(TEXT("**after 0.45 s it is gone, though it was asked twice**"), Stairs->AreBarred() || Stairs->GrateIsSeen());

	// SHUT AGAIN AS IT FALLS, and opened at once.
	Stairs->Bar();
	Stairs->Unbar(/*bAtOnce=*/false);
	Stairs->AdvanceSteps(0.2f);
	Stairs->Bar();
	Stairs->AdvanceSteps(5.0f);
	TestEqual(TEXT("shut again, it lies there whole"), Stairs->HowFarTheGrateFell(), 0.0f, 0.001f);
	Stairs->Unbar(/*bAtOnce=*/true);
	TestFalse(TEXT("a load's is gone without a fall"), Stairs->AreBarred());

	// UNDER WINGS OR A SEAL IT IS NOT SEEN, and it comes up with the stairs where another rule still holds them.
	Stairs->Bar();
	Stairs->LieUnder(19.0f);
	TestFalse(TEXT("**never seen under what lies on the stairs**"), Stairs->GrateIsSeen());
	Stairs->Rise(0.0f, /*bAtOnce=*/true);
	TestTrue(TEXT("seen once that is open and another rule still shuts them"), Stairs->GrateIsSeen());

	Stairs->PlaceAt(FVector(9000.0f, 9000.0f, 0.0f));
	TestFalse(TEXT("and it stays behind when they are placed anew"), Stairs->AreBarred());
	return true;
}

// ---------------------------------------------------------------------------
// Taking them
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStairsAdvanceTest,
	"Cataclysm.DungeonStairs.WalkingIntoThemBuildsTheNextFloorAndMovesThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStairsAdvanceTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStairsTest;

	// THE WHOLE POINT OF THE FEATURE, IN ONE TEST. Before this, `FloorNumber` was
	// a setting: a person could look at floor 7 by typing a console command and
	// there was no way to walk to it.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmDungeonGameMode* Mode = SpawnModeOnAFloor(World, /*EnemyScale=*/0.1f);
	if (!TestNotNull(TEXT("a game mode is standing on a floor"), Mode))
	{
		return false;
	}
	if (!TestNotNull(TEXT("and the stairs were placed on it"), Mode->Stairs.Get()))
	{
		return false;
	}

	TestEqual(TEXT("it starts on floor 1"), Mode->FloorNumber, 1);
	TestEqual(TEXT("having gone down no floors"), Mode->FloorsDescended, 0);

	// THE STAIRS STAND AT THE FLOOR'S EXIT, which is the cell the generator chose
	// and not a cell this test picked.
	const FVector FirstExit = Mode->CurrentFloor->ExitWorld();
	TestTrue(TEXT("the stairs stand at the floor's exit"),
			 FVector::Dist2D(Mode->Stairs->GetActorLocation(), FirstExit) < 1.0f);

	const TArray<ECataclysmFloorCell> FirstCells = Mode->CurrentFloor->GetPlan().Cells;

	// AND WALKING SOMEWHERE ELSE DOES NOTHING. Without this the test below passes
	// on stairs that fire wherever the player is, which would send the player
	// down a floor the moment play began.
	const FVector FarAway = FirstExit + FVector(50000.0f, 50000.0f, 0.0f);
	TestFalse(TEXT("standing across the floor does not take the stairs"),
			  Mode->Stairs->ArriveAt(FarAway));
	TestEqual(TEXT("so the floor is unchanged"), Mode->FloorNumber, 1);

	// WALKING INTO THEM DOES.
	TestTrue(TEXT("standing on them takes them"),
			 Mode->Stairs->ArriveAt(FirstExit));

	TestEqual(TEXT("the player is now on floor 2"), Mode->FloorNumber, 2);
	TestEqual(TEXT("having gone down one floor"), Mode->FloorsDescended, 1);

	if (!TestNotNull(TEXT("and there is a floor to stand on"),
					 Mode->CurrentFloor.Get()))
	{
		return false;
	}

	TestFalse(TEXT("it is a different floor"),
			  Mode->CurrentFloor->GetPlan().Cells == FirstCells);
	TestTrue(TEXT("and it is a floor with ground and stairs on it"),
			 Mode->CurrentFloor->IsBuilt());

	// THE STAIRS CAME WITH THE PLAYER, to the new floor's exit. A marker left at
	// the old floor's exit would be standing in whatever the new floor has there,
	// which is as likely to be solid rock as walkable ground.
	const FVector SecondExit = Mode->CurrentFloor->ExitWorld();
	TestTrue(TEXT("the stairs moved to the new floor's exit"),
			 FVector::Dist2D(Mode->Stairs->GetActorLocation(), SecondExit) < 1.0f);

	// AND THE NEW FLOOR HAS ITS OWN CREATURES.
	TestTrue(FString::Printf(
		TEXT("the new floor has creatures on it: %d"), Mode->FloorEnemies.Num()),
		Mode->FloorEnemies.Num() > 0);

	// GOING DOWN AGAIN WORKS, which is what rules out a first flight that happens
	// to work and a second that finds the stairs no longer watching.
	TestTrue(TEXT("the stairs on the second floor can be taken too"),
			 Mode->Stairs->ArriveAt(SecondExit));
	TestEqual(TEXT("which reaches floor 3"), Mode->FloorNumber, 3);
	TestEqual(TEXT("having gone down two floors"), Mode->FloorsDescended, 2);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStairsPlayerMovedTest,
	"Cataclysm.DungeonStairs.ThePlayerArrivesAtTheNewFloorsEntrance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStairsPlayerMovedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStairsTest;

	// THE FAULT THIS RULES OUT LEAVES THE PLAYER IN THE VOID. The floor is
	// replaced inside the same actor, so a player who is not moved is standing
	// wherever the old floor's exit was, which on the new floor is as likely to
	// be solid rock, or nothing at all, as walkable ground.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmDungeonGameMode* Mode = SpawnModeOnAFloor(World, /*EnemyScale=*/0.0f);
	if (!TestNotNull(TEXT("a game mode is standing on a floor"), Mode))
	{
		return false;
	}

	ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(
			FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a player character spawned"), Player))
	{
		return false;
	}

	// STOOD AT THE FIRST FLOOR'S ENTRANCE, the way beginning play does it.
	if (!TestTrue(TEXT("the player is placed on the first floor"),
				  Mode->PlaceAtEntrance(Player)))
	{
		return false;
	}
	const FVector FirstEntrance = Player->GetActorLocation();

	// THE PAWN IS HANDED TO THE FLOOR CHANGE RATHER THAN LOOKED UP. In play,
	// `GoToFloor` finds it through `GetFirstPlayerController`, and an automation
	// test world has no player controller. Passing it here is what makes the step
	// reachable at all: without it, the most player-visible thing about the
	// stairs would be the one thing no test could see.
	//
	// NOTHING MOVES THE PLAYER IN THIS TEST BUT THE FLOOR CHANGE ITSELF. That is
	// the point: where the player ends up below is where taking the stairs put
	// them.
	if (!TestTrue(TEXT("the player goes down a floor"),
				  Mode->GoDownOneFloor(Player)))
	{
		return false;
	}

	const FVector SecondEntrance = Player->GetActorLocation();
	const FVector Entrance = Mode->CurrentFloor->EntranceWorld();

	TestTrue(FString::Printf(
		TEXT("the player stands at the new floor's entrance: at %s, the "
			 "entrance is %s"),
		*SecondEntrance.ToCompactString(), *Entrance.ToCompactString()),
		FVector::Dist2D(SecondEntrance, Entrance) < 1.0f);

	TestTrue(TEXT("which is walkable ground on the new floor"),
			 Mode->CurrentFloor->GetPlan().IsFloor(
				 Mode->CurrentFloor->CellOfWorld(SecondEntrance)));

	// AND IT IS NOT WHERE THEY WERE. Two floors whose entrances happened to be the
	// same cell would make this test pass while nothing moved, so it is worth
	// saying that they are not.
	TestFalse(TEXT("and it is not where they were standing"),
			  FVector::Dist2D(SecondEntrance, FirstEntrance) < 1.0f);

	// THEY ARE ON THE SURFACE RATHER THAN IN IT, the same check beginning play
	// makes, because being moved to the right cell at the wrong height is a fall
	// through the world.
	const float HalfHeight =
		Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	TestTrue(FString::Printf(
		TEXT("the capsule's bottom rests on the surface: middle at %.1f, half "
			 "height %.1f, surface at %.1f"),
		SecondEntrance.Z, HalfHeight, Entrance.Z),
		FMath::IsNearlyEqual(SecondEntrance.Z - HalfHeight, Entrance.Z, 1.0f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStairsWatchTest,
	"Cataclysm.DungeonStairs.TheyStopWatchingWhileTheFloorIsBeingReplaced",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStairsWatchTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStairsTest;

	// THE FAULT THIS RULES OUT IS A FLIGHT OF STAIRS THAT GOES DOWN TWICE. The
	// floor is rebuilt from inside the broadcast the stairs make, so a look
	// arriving part way through would take the stairs again on a floor that is
	// half replaced.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmDungeonGameMode* Mode = SpawnModeOnAFloor(World, /*EnemyScale=*/0.0f);
	if (!TestNotNull(TEXT("a game mode is standing on a floor"), Mode))
	{
		return false;
	}
	if (!TestNotNull(TEXT("and the stairs were placed on it"), Mode->Stairs.Get()))
	{
		return false;
	}

	TestTrue(TEXT("the stairs watch for the player once placed"),
			 Mode->Stairs->IsWatching());

	// TAKING THEM STOPS THE WATCH AND PLACING THEM AGAIN RESTARTS IT, which is
	// what makes the second flight work as well as the first.
	TestTrue(TEXT("the stairs are taken"),
			 Mode->Stairs->ArriveAt(Mode->Stairs->GetActorLocation()));
	TestTrue(TEXT("and they are watching again on the new floor"),
			 Mode->Stairs->IsWatching());

	Mode->Stairs->StopWatching();
	TestFalse(TEXT("stopping the watch stops it"), Mode->Stairs->IsWatching());

	// AND A STOPPED WATCH DOES NOT STOP THE STAIRS BEING TAKEN BY HAND. The watch
	// is how the player is noticed, not what decides whether the stairs work.
	const int32 Before = Mode->FloorNumber;
	TestTrue(TEXT("they can still be taken while not watching"),
			 Mode->Stairs->ArriveAt(Mode->Stairs->GetActorLocation()));
	TestEqual(TEXT("and the floor advanced"), Mode->FloorNumber, Before + 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStairsConsoleFloorTest,
	"Cataclysm.DungeonStairs.TheyWorkFromAFloorAskedForAtTheConsole",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStairsConsoleFloorTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStairsTest;

	// THE FAULT THIS RULES OUT MAKES THE STAIRS LOOK BROKEN AND IS NOT IN THEM.
	// `Cataclysm.DungeonFloor 5` wins over the game mode's own setting every time
	// a floor is built, so without the override following the floor being walked,
	// taking the stairs from floor 5 would set the setting to 6 and build floor 5
	// again -- the same floor, the same creatures, the same stairs.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	IConsoleVariable* FloorVariable =
		IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DungeonFloor"));
	if (!TestNotNull(TEXT("the floor console variable exists"), FloorVariable))
	{
		return false;
	}

	const int32 Previous = FloorVariable->GetInt();
	ON_SCOPE_EXIT { FloorVariable->Set(Previous, ECVF_SetByConsole); };

	FloorVariable->Set(5, ECVF_SetByConsole);

	ACataclysmDungeonGameMode* Mode = SpawnMode(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode))
	{
		return false;
	}
	Mode->EnemyScale = 0.0f;

	if (!TestTrue(TEXT("it stands on the floor the console asked for"),
				  Mode->GoToFloor(Mode->ChooseFloorNumber())))
	{
		return false;
	}
	TestEqual(TEXT("which is floor 5"), Mode->ChooseFloorNumber(), 5);

	const TArray<ECataclysmFloorCell> FifthCells = Mode->CurrentFloor->GetPlan().Cells;

	if (!TestTrue(TEXT("the player goes down a floor"), Mode->GoDownOneFloor()))
	{
		return false;
	}

	TestEqual(TEXT("the floor being walked is now 6"), Mode->ChooseFloorNumber(), 6);
	TestEqual(TEXT("and the console variable followed it"),
			  FloorVariable->GetInt(), 6);
	TestFalse(TEXT("and the floor built is a different floor"),
			  Mode->CurrentFloor->GetPlan().Cells == FifthCells);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStairsFloorNumberTest,
	"Cataclysm.DungeonStairs.AFloorNumberIsNeverBelowOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStairsFloorNumberTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStairsTest;

	// FLOORS ARE COUNTED FROM 1 AND ZERO MEANS SOMETHING ELSE. `FCataclysmSavedFloor`
	// reads a floor of zero as "nobody is in a dungeon", so a game mode that
	// reached floor 0 would write a record saying the fight is not happening.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmDungeonGameMode* Mode = SpawnMode(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode))
	{
		return false;
	}
	Mode->EnemyScale = 0.0f;

	TestTrue(TEXT("going to floor zero builds a floor anyway"),
			 Mode->GoToFloor(0));
	TestEqual(TEXT("and it is floor 1"), Mode->FloorNumber, 1);

	TestTrue(TEXT("going to a negative floor builds a floor anyway"),
			 Mode->GoToFloor(-40));
	TestEqual(TEXT("and it is floor 1"), Mode->FloorNumber, 1);

	return true;
}

namespace CataclysmStairsFollowersTest
{
	/** Metres, so the assertions read the way the ruling does. */
	constexpr float M = 100.0f;

	/** A creature spawned beside the player and taken by it. */
	ACataclysmEnemyCharacter* TakeAThrall(UWorld* World, ACataclysmPlayerCharacter* Player)
	{
		ACataclysmEnemyCharacter* Creature = World->SpawnActor<ACataclysmEnemyCharacter>(
			Player->GetActorLocation() + FVector(3 * M, 0, 0), FRotator::ZeroRotator);
		if (Creature && UCataclysmCommand::Subjugate(Player, Creature))
		{
			return Creature;
		}
		return nullptr;
	}

	/** A minion of the named type, the player's, beside it. */
	ACataclysmMinion* SummonFor(ACataclysmPlayerCharacter* Player, const TCHAR* Type, float Along)
	{
		return ACataclysmMinion::Spawn(
			Player, Player->GetActorLocation() + FVector(0, Along * M, 0),
			/*Lifetime=*/60.0f, /*bBurns=*/false, Type);
	}

	bool Gone(const AActor* Actor)
	{
		return !IsValid(Actor) || Actor->IsActorBeingDestroyed();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStairsFollowersTest,
	"Cataclysm.DungeonStairs.AThrallAndAnImpComeDownWithThePlayerAndAGadgetDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #1202, ruled 2026-09-30. A thrall is taken "permanently" and "fights
 * for you until it dies" (Subjugate's row), so it goes down the stairs with
 * the player; so does a summoned imp. A deployed gadget stays where it was put
 * rather than following, so it goes with the floor. An enemy nobody took is
 * cleared as before. The player here holds no follow passive; a gadget that
 * follows comes down the stairs, which
 * `AFollowingGadgetComesDownTheStairsAndAStandingOneDoesNot` tests.
 */
bool FCataclysmStairsFollowersTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStairsTest;
	using namespace CataclysmStairsFollowersTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmDungeonGameMode* Mode = SpawnModeOnAFloor(World, /*EnemyScale=*/0.0f);
	if (!TestNotNull(TEXT("a game mode is standing on a floor"), Mode))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>(
		FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a player character spawned"), Player)
		|| !TestTrue(TEXT("placed on the first floor"), Mode->PlaceAtEntrance(Player)))
	{
		return false;
	}

	ACataclysmEnemyCharacter* Thrall = TakeAThrall(World, Player);
	ACataclysmMinion* Imp = SummonFor(Player, TEXT("Imp"), 2.0f);
	ACataclysmMinion* Turret = SummonFor(Player, TEXT("BoltTurret"), -2.0f);
	ACataclysmEnemyCharacter* Stranger = World->SpawnActor<ACataclysmEnemyCharacter>(
		Player->GetActorLocation() + FVector(-3 * M, 0, 0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a thrall was taken"), Thrall)
		|| !TestNotNull(TEXT("an imp was summoned"), Imp)
		|| !TestNotNull(TEXT("a turret was deployed"), Turret)
		|| !TestNotNull(TEXT("and an enemy nobody took stands there"), Stranger))
	{
		return false;
	}
	TestTrue(TEXT("the turret is a gadget"), Turret->IsDeployable());
	TestFalse(TEXT("and the imp is not"), Imp->IsDeployable());
	const FVector OldSpot = Thrall->GetActorLocation();

	if (!TestTrue(TEXT("the player goes down a floor"), Mode->GoDownOneFloor(Player)))
	{
		return false;
	}
	const FVector Arrived = Player->GetActorLocation();

	for (AActor* Follower : {static_cast<AActor*>(Thrall), static_cast<AActor*>(Imp)})
	{
		if (!TestFalse(FString::Printf(TEXT("%s came down the stairs"), *GetNameSafe(Follower)),
					   Gone(Follower)))
		{
			continue;
		}
		const float Metres =
			static_cast<float>(FVector::Dist2D(Follower->GetActorLocation(), Arrived)) / M;
		TestTrue(FString::Printf(TEXT("%s stands beside the player: %.2f m away"),
								 *GetNameSafe(Follower), Metres),
				 Metres <= 2.0f);
		TestTrue(FString::Printf(TEXT("%s stands on walkable floor"), *GetNameSafe(Follower)),
				 Mode->CurrentFloor->GetPlan().IsFloor(
					 Mode->CurrentFloor->CellOfWorld(Follower->GetActorLocation())));
	}
	if (!Gone(Thrall))
	{
		TestFalse(TEXT("the thrall is not where it stood on the last floor"),
				  FVector::Dist2D(Thrall->GetActorLocation(), OldSpot) < 1.0f);
		TestEqual(TEXT("and the player still commands both"),
				  UCataclysmCommand::ThingsCommandedBy(Player).Num(), 2);
	}
	TestTrue(TEXT("the turret went with the floor"), Gone(Turret));
	TestTrue(TEXT("and so did the enemy nobody took"), Gone(Stranger));
	return true;
}

namespace CataclysmStairsFollowingGadgetTest
{
	/** The Fervour each turret holds back in the test: any figure above nought that fits the pool of 100. */
	constexpr float StairsGadgetReserve = 5.0f;

	/**
	 * A possessed player with a pool of 100 holding 100, so the player has an ability system to hold the follow passive
	 * and Fervour to reserve. The stairs tests' other players are not possessed and have neither.
	 */
	ACataclysmPlayerCharacter* SpawnPossessedStairsPlayer(UWorld* World, UCataclysmAbilitySystemComponent*& OutSystem)
	{
		OutSystem = nullptr;
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Player =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!State || !Controller || !Player)
		{
			return nullptr;
		}
		Controller->SetPlayerState(State);
		Controller->Possess(Player);
		OutSystem = State->GetCataclysmAbilitySystemComponent();
		if (OutSystem)
		{
			OutSystem->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
											   100.0f);
			OutSystem->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
		}
		return Player;
	}

	/** Walking Arsenal's reach of 8 m on the player's stat line when `bFollows`, and an empty stat line when not. */
	void GiveTheFollowPassive(UCataclysmAbilitySystemComponent* System, bool bFollows)
	{
		TMap<FName, FCataclysmStatInputs> Stats;
		if (bFollows)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::PassiveKeystone;
			Row.Value = 8.0f;
			Stats.FindOrAdd(FName(ACataclysmMinion::GadgetFollowWithinMetresStat)).Modifiers.Add(Row);
		}
		System->SetStatInputs(MoveTemp(Stats));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStairsFollowingGadgetTest,
	"Cataclysm.DungeonStairs.AFollowingGadgetComesDownTheStairsAndAStandingOneDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ruled by the owner on 2026-12-04, choosing "Following ones come (Recommended)": "A gadget that follows you (through the
 * follow passive) goes down the stairs with you. A gadget left standing where you placed it is still destroyed."
 *
 * TWO WORLDS, because one player cannot hold one gadget that follows and one that stands: the follow passive
 * (`gadget_follow_within_metres`) reaches every gadget the player has. In the first the player holds it, and the Bolt
 * Turret comes down the stairs and stands beside the player, still holding its Fervour back. In the second, the control,
 * the player does not, and the turret goes with the floor and its reserve with it.
 */
bool FCataclysmStairsFollowingGadgetTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStairsTest;
	using namespace CataclysmStairsFollowersTest;
	using namespace CataclysmStairsFollowingGadgetTest;

	for (const bool bFollows : {true, false})
	{
		const TCHAR* const Case = bFollows ? TEXT("following") : TEXT("standing");

		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(FString::Printf(TEXT("%s: a test world was created"), Case), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmDungeonGameMode* Mode = SpawnModeOnAFloor(World, /*EnemyScale=*/0.0f);
		UCataclysmAbilitySystemComponent* System = nullptr;
		ACataclysmPlayerCharacter* Player = Mode ? SpawnPossessedStairsPlayer(World, System) : nullptr;
		if (!TestNotNull(FString::Printf(TEXT("%s: a possessed player on a floor"), Case), Player)
			|| !TestNotNull(FString::Printf(TEXT("%s: with an ability system"), Case), System)
			|| !TestTrue(FString::Printf(TEXT("%s: placed on the first floor"), Case), Mode->PlaceAtEntrance(Player)))
		{
			return false;
		}
		GiveTheFollowPassive(System, bFollows);

		ACataclysmMinion* Turret = SummonFor(Player, TEXT("BoltTurret"), -2.0f);
		if (!TestNotNull(FString::Printf(TEXT("%s: a turret was deployed"), Case), Turret))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s: the turret is a gadget"), Case), Turret->IsGadget());
		TestEqual(FString::Printf(TEXT("%s: the turret follows its summoner only with the passive"), Case),
				  Turret->FollowsItsSummoner(), bFollows);
		UCataclysmCommand::HoldReserve(Player, Turret, StairsGadgetReserve, nullptr);
		TestEqual(FString::Printf(TEXT("%s: on the first floor the turret holds Fervour back"), Case),
				  UCataclysmCommand::ReservedFervourOf(Player), StairsGadgetReserve, 0.001f);

		if (!TestTrue(FString::Printf(TEXT("%s: the player goes down a floor"), Case), Mode->GoDownOneFloor(Player)))
		{
			return false;
		}
		const FVector Arrived = Player->GetActorLocation();

		if (bFollows)
		{
			if (!TestFalse(TEXT("following: the turret came down the stairs"), Gone(Turret)))
			{
				continue;
			}
			const float Metres = static_cast<float>(FVector::Dist2D(Turret->GetActorLocation(), Arrived)) / M;
			TestTrue(FString::Printf(TEXT("following: the turret stands beside the player: %.2f m away"), Metres),
					 Metres <= 2.0f);
			TestTrue(TEXT("following: the turret stands on walkable floor"),
					 Mode->CurrentFloor->GetPlan().IsFloor(Mode->CurrentFloor->CellOfWorld(Turret->GetActorLocation())));
			TestTrue(TEXT("following: the player still commands it"),
					 UCataclysmCommand::ThingsCommandedBy(Player).Contains(Turret));
			TestEqual(TEXT("following: on the new floor it still holds the same Fervour back"),
					  UCataclysmCommand::ReservedFervourOf(Player), StairsGadgetReserve, 0.001f);
		}
		else
		{
			TestTrue(TEXT("standing: the turret went with the floor"), Gone(Turret));
			TestEqual(TEXT("standing: and its Fervour is no longer held back"),
					  UCataclysmCommand::ReservedFervourOf(Player), 0.0f, 0.001f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLeavingEndsFollowersTest,
	"Cataclysm.DungeonStairs.LeavingTheDungeonEndsEveryThrallImpAndGadget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #1202, ruled 2026-09-30: leaving the dungeon ends the run, and every
 * thrall, imp and gadget the player holds ends with it. Their Fervour reserves
 * go too, because the reserve is read from what is commanded.
 */
bool FCataclysmLeavingEndsFollowersTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStairsTest;
	using namespace CataclysmStairsFollowersTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmDungeonGameMode* Mode = SpawnModeOnAFloor(World, /*EnemyScale=*/0.0f);
	ACataclysmPlayerCharacter* Player = Mode
		? World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator)
		: nullptr;
	if (!TestNotNull(TEXT("a player on a floor"), Player)
		|| !TestTrue(TEXT("placed on the first floor"), Mode->PlaceAtEntrance(Player)))
	{
		return false;
	}

	ACataclysmEnemyCharacter* Thrall = TakeAThrall(World, Player);
	ACataclysmMinion* Imp = SummonFor(Player, TEXT("Imp"), 2.0f);
	ACataclysmMinion* Turret = SummonFor(Player, TEXT("BoltTurret"), -2.0f);
	if (!TestNotNull(TEXT("a thrall"), Thrall) || !TestNotNull(TEXT("an imp"), Imp)
		|| !TestNotNull(TEXT("a turret"), Turret))
	{
		return false;
	}
	TestEqual(TEXT("the player commands three"),
			  UCataclysmCommand::ThingsCommandedBy(Player).Num(), 3);

	Mode->LeaveEmpireDungeon();

	TestTrue(TEXT("the thrall ended with the run"), Gone(Thrall));
	TestTrue(TEXT("the imp ended with the run"), Gone(Imp));
	TestTrue(TEXT("the turret ended with the run"), Gone(Turret));
	TestEqual(TEXT("and the player commands nothing"),
			  UCataclysmCommand::ThingsCommandedBy(Player).Num(), 0);
	TestEqual(TEXT("so nothing holds Fervour back"),
			  UCataclysmCommand::ReservedFervourOf(Player), 0.0f, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
