// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Character/CataclysmEnemyController.h"

#if WITH_AUTOMATION_TESTS

#include "AI/NavigationSystemBase.h"
#include "CataclysmLevelAuthoring.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFieldStanding.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "Tests/CataclysmTestWorld.h"
#include "AI/NavDataGenerator.h"
#include <atomic>

#include "HAL/Event.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/IQueuedWork.h"
#include "Misc/QueuedThreadPool.h"
#include "Dungeon/CataclysmBreakablePillar.h"
#include "Dungeon/CataclysmFloorObstacle.h"

// For a clicked walk on a real navigation mesh. Issues #1174 and #793.
#include "AIController.h"
#include "Blueprint/AIBlueprintHelperLibrary.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "GameFramework/PlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"

// The crowd on a navigable floor. Issue #761. (AIController.h is above.)
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmBruteCharacter.h"
// Round a break in a town, 2026-12-23.
#include "Character/CataclysmVoidlingCharacter.h"
// And round a trench of War's field, or a shot over it, the same day.
#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmLegionaryCharacter.h"
#include "Character/CataclysmShieldbearerCharacter.h"
#include "Dungeon/CataclysmTownPlan.h"
// The ring of the player's and the monsters' Imps round the guide, 2026-12-02.
#include "AbilitySystem/CataclysmTeams.h"
#include "Engine/World.h"
#include "Navigation/CrowdFollowingComponent.h"

// A bounds volume's brush and its collision. Issue #3053.
#include "Components/BrushComponent.h"
#include "Engine/Level.h"
#include "Engine/Polys.h"
#include "Model.h"
#include "PhysicsEngine/BodySetup.h"
#include "Navigation/CrowdManager.h"
#include "UObject/UnrealType.h"

// A dead creature leaves the crowd. Ruled 2026-11-02.
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"

// A player's copy walked by its brain plays the run, 2026-12-21.
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmCorruptedStalkerCharacter.h"
// The Corrupted Sentinel's width of 2026-12-23, round a corner.
#include "Character/CataclysmCorruptedSentinelCharacter.h"

/**
 * Whether a character can actually walk a generated dungeon floor.
 *
 * WHY THIS IS THE TEST THAT MATTERS. `CataclysmFloorGeneratorTests.cpp` proves
 * things about a grid of cells: the exit is reachable, there is no single-file
 * stretch longer than three cells. `CataclysmDungeonFloorTests.cpp` proves the
 * blocks are placed on those cells. **Neither of them proves anything can move.**
 * Movement in this game goes through Unreal's navigation mesh -- click-to-move
 * calls `SimpleMoveToLocation`, and every enemy paths -- and that mesh is built
 * by a system with its own rules about what counts as ground. A floor that is
 * correct in every way above and has no navigation mesh over it is a floor
 * nothing can cross, and nothing else here would notice.
 *
 * IT FOUND A REAL FAULT ON THE FIRST RUN. `bCanEverAffectNavigation` is set to
 * false in `UActorComponent`'s constructor and again in `UPrimitiveComponent`'s,
 * and no mesh component turns it back on, so a mesh created in C++ is invisible
 * to the navigation system however solid it is. The dungeon floor could never
 * have had a navigation mesh over it. The first run of this test reported the
 * navigable world bounds as zero-sized while the floor's own extent was 8,000 by
 * 8,000 centimetres.
 *
 * WHY IT LIVES IN THE EDITOR MODULE. A navigation mesh is only built inside a
 * bounds volume, and a bounds volume takes its size from a brush built by
 * `UCubeBuilder`, which is editor-only. That is the whole reason
 * `UCataclysmLevelAuthoring` exists -- it is what gives `L_Sandbox` its
 * navigation bounds -- and this uses the same three steps the sandbox's own
 * generator uses. Putting the test here rather than in the `Cataclysm` module is
 * what lets it build a real volume instead of approximating one.
 *
 * TWO OTHER ROUTES WERE TRIED AND BOTH FAILED, recorded so they are not tried
 * again. `UNavigationSystemV1::bWholeWorldNavigable`, which asks the system to
 * work the bounds out from the geometry, left the bounds zero-sized; the engine's
 * own comment beside that flag reads "currently broken". And
 * `AddNavigationBoundsUpdateRequest`, which would register bounds directly, is
 * protected.
 */

namespace CataclysmDungeonNavTest
{
	/** A floor in a world, with a navigation mesh built over it. */
	struct FNavigableFloor
	{
		UWorld* World = nullptr;
		ACataclysmDungeonFloor* Floor = nullptr;
		UNavigationSystemV1* Navigation = nullptr;
		ANavigationData* NavData = nullptr;

		/** Empty when everything worked, otherwise what stopped it. */
		FString Trouble;

		bool IsReady() const
		{
			return World && Floor && Navigation && NavData && Trouble.IsEmpty();
		}
	};

	/** How much wider than the floor the navigation bounds are made. */
	constexpr double BoundsMarginCm = 800.0;

	/** How tall the navigation bounds are. Walls are 400 cm. */
	constexpr double BoundsHeightCm = 1600.0;

	/**
	 * `ChangeThePlan` is given the generated plan before the floor is built from it, and before any navigation
	 * system exists. A test that needs a floor the generator does not make by itself, a carved shortcut, changes the
	 * plan there, which is where the game mode changes it.
	 */
	FNavigableFloor Build(int32 Seed, ECataclysmFloorLayout Layout,
						  TFunctionRef<void(FCataclysmFloorPlan&)> ChangeThePlan = [](FCataclysmFloorPlan&) {})
	{
		FNavigableFloor Out;

		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			Out.Trouble = TEXT("no test world could be created");
			return Out;
		}

		Out.Floor = Out.World->SpawnActor<ACataclysmDungeonFloor>(
			FVector::ZeroVector, FRotator::ZeroRotator);
		if (!Out.Floor)
		{
			Out.Trouble = TEXT("the floor actor did not spawn");
			return Out;
		}

		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = 1;
		Request.Layout = Layout;
		FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);
		ChangeThePlan(Plan);
		if (!Out.Floor->Build(Plan))
		{
			Out.Trouble = TEXT("the floor did not build");
			return Out;
		}

		// THE BOUNDS VOLUME GOES IN BEFORE THE NAVIGATION SYSTEM, and the order is
		// not a preference. A navigation system spawns its navigation data while
		// it initialises, and only when there is somewhere to build -- meaning at
		// least one bounds volume already registered. Added afterwards, the volume
		// is there, the build reports success, and `GetDefaultNavDataInstance`
		// answers null because no navigation data was ever created. That is what
		// the first attempt got, and the failure said only "the navigation system
		// built no navigation data".
		//
		// It is also the order a real level uses: the volume is placed in the map
		// and the navigation system initialises afterwards.
		//
		// The bounds are centred on the walls rather than on the walking surface,
		// so the volume contains the geometry from the underside of a ground
		// block to the top of a wall with room to spare on both sides.
		const FVector Extent = Out.Floor->Extent();
		const FVector Origin = Out.Floor->GetActorLocation()
			+ FVector(0.0, 0.0, ACataclysmDungeonFloor::WallHeightCm * 0.5);
		const FVector Size(Extent.X * 2.0 + BoundsMarginCm,
						   Extent.Y * 2.0 + BoundsMarginCm,
						   BoundsHeightCm);

		ANavMeshBoundsVolume* Volume =
			UCataclysmLevelAuthoring::AddNavMeshBounds(Out.World, Origin, Size);
		if (!Volume)
		{
			Out.Trouble = TEXT("the navigation bounds volume could not be built");
			return Out;
		}

		// Checked, not assumed, exactly as the sandbox's generator checks it: a
		// volume whose brush failed to build reports a zero extent, covers
		// nothing, and produces an empty navigation mesh with no error anywhere.
		const FVector Built = UCataclysmLevelAuthoring::GetVolumeExtent(Volume);
		if (Built.X < Extent.X || Built.Y < Extent.Y)
		{
			Out.Trouble = FString::Printf(
				TEXT("the navigation bounds volume built to extent %s, which does "
					 "not cover a floor of extent %s"),
				*Built.ToCompactString(), *Extent.ToCompactString());
			return Out;
		}

		FNavigationSystem::AddNavigationSystemToWorld(
			*Out.World, FNavigationSystemRunMode::GameMode,
			/*NavigationSystemConfig=*/nullptr,
			/*bInitializeForWorld=*/true,
			/*bOverridePreviousNavSys=*/true);

		Out.Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Out.World);
		if (!Out.Navigation)
		{
			Out.Trouble = TEXT("no navigation system was created for the world");
			return Out;
		}

		// Synchronous: `BuildNavigation` releases the build locks and calls
		// `Build`, which rebuilds every navigation data and waits for completion.
		// There is nothing to tick afterwards.
		if (!UCataclysmLevelAuthoring::BuildNavigation(Out.World))
		{
			Out.Trouble = TEXT("the navigation build did not run");
			return Out;
		}

		Out.NavData = Out.Navigation->GetDefaultNavDataInstance(
			FNavigationSystem::DontCreate);
		if (!Out.NavData)
		{
			Out.Trouble = TEXT("the navigation system built no navigation data");
			return Out;
		}

		return Out;
	}

	void TearDown(FNavigableFloor& Setup)
	{
		if (Setup.World)
		{
			Setup.World->DestroyWorld(false);
			Setup.World = nullptr;
		}
	}

	/** How far off a point may be and still count as on the navigation mesh. */
	const FVector CloseEnough(150.0, 150.0, 300.0);
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorHasANavigationMeshTest,
	"Cataclysm.DungeonFloor.AGeneratedFloorGetsANavigationMeshOverIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorHasANavigationMeshTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"),
				  *Setup.Trouble), Setup.IsReady()))
	{
		TearDown(Setup);
		return false;
	}

	const FCataclysmFloorPlan& Plan = Setup.Floor->GetPlan();

	FNavLocation Where;
	TestTrue(TEXT("where the player arrives is on the navigation mesh"),
		Setup.Navigation->ProjectPointToNavigation(
			Setup.Floor->EntranceWorld(), Where, CloseEnough));

	TestTrue(TEXT("the stairs are on the navigation mesh"),
		Setup.Navigation->ProjectPointToNavigation(
			Setup.Floor->ExitWorld(), Where, CloseEnough));

	// And the floor generally, not only its two named cells. The count of misses
	// is reported rather than stopping at the first, because "a few tiles are
	// missing" and "there is no navigation mesh" are different faults and only
	// the number tells them apart.
	int32 Walkable = 0;
	int32 Missed = 0;
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		const FIntPoint Cell = Plan.CellAt(Index);
		if (!Plan.IsFloor(Cell))
		{
			continue;
		}
		++Walkable;
		FNavLocation Landed;
		if (!Setup.Navigation->ProjectPointToNavigation(
				Setup.Floor->WorldOfCell(Cell), Landed, CloseEnough))
		{
			++Missed;
		}
	}

	// ZERO IS NOT DEMANDED AND SHOULD NOT BE. Recast insets the navigation mesh
	// from the edge of the walking surface by the agent's radius, so the middle
	// of a cell hard against a wall can legitimately sit just outside it. What
	// this rules out is the fault that matters: no navigation mesh, or one over
	// a fraction of the floor.
	const float MissedShare = (Walkable > 0)
		? static_cast<float>(Missed) / static_cast<float>(Walkable) : 1.0f;

	TestTrue(FString::Printf(
		TEXT("%d of %d walkable cells are on the navigation mesh; %d are not, "
			 "which is %.1f%% and the limit is 15%%"),
		Walkable - Missed, Walkable, Missed, MissedShare * 100.0f),
		MissedShare <= 0.15f);

	TearDown(Setup);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorCanBeWalkedTest,
	"Cataclysm.DungeonFloor.ACharacterCanPathFromTheArrivalPointToTheStairs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorCanBeWalkedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	// THE QUESTION THE WHOLE DUNGEON RESTS ON. The generator promises the stairs
	// are reachable from where the player arrives, and proves it over a grid of
	// cells. This asks the navigation system the same question about the geometry
	// that grid turned into, and the two can disagree: a corridor is two cells,
	// which is eight metres, but Recast insets the navigation mesh at every edge
	// by the agent's radius, so a narrow enough passage has surface on it that a
	// character cannot use.
	for (uint8 Which = 0; Which < static_cast<uint8>(ECataclysmFloorLayout::Count); ++Which)
	{
		const ECataclysmFloorLayout Layout = static_cast<ECataclysmFloorLayout>(Which);

		FNavigableFloor Setup = Build(21 + Which, Layout);
		if (!TestTrue(FString::Printf(TEXT("%s: a navigable floor was set up: %s"),
					  CataclysmFloorLayoutName(Layout), *Setup.Trouble),
					  Setup.IsReady()))
		{
			TearDown(Setup);
			return false;
		}

		FPathFindingQuery Query(nullptr, *Setup.NavData,
								Setup.Floor->EntranceWorld(),
								Setup.Floor->ExitWorld());

		// PARTIAL PATHS REFUSED, AND THE DEFAULT IS TO ALLOW THEM. A partial path
		// gets as close as it can, gives up, and reports success. Left alone this
		// test would pass on a floor cut in half.
		Query.SetAllowPartialPaths(false);

		const FPathFindingResult Result = Setup.Navigation->FindPathSync(Query);

		TestTrue(FString::Printf(
			TEXT("%s: a path exists from where the player arrives to the stairs"),
			CataclysmFloorLayoutName(Layout)), Result.IsSuccessful());

		if (Result.IsSuccessful() && Result.Path.IsValid())
		{
			TestFalse(FString::Printf(TEXT("%s: and it is not a partial path"),
					  CataclysmFloorLayoutName(Layout)), Result.Path->IsPartial());
		}

		TearDown(Setup);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossRoomNavigationTest,
	"Cataclysm.DungeonFloor.ABossRoomGetsANavigationMeshUpToItsRoundWallAndNotBeyond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossRoomNavigationTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	// THE ROUND BOSS ROOM'S NAVIGATION MESH, issue #3037, built from the round floor's and the round wall's own
	// triangles. On 72 bearings, one every 5 degrees: a point 20 m out, 2 m inside the wall, is on the mesh; a point
	// inside the wall itself, 23 m out, and one beyond it, 26 m out, are not. Asked with a search box 60 cm across
	// and 1 m high, so a point counts as on the mesh only when the mesh is under it, and the wall's top, 4 m up, is
	// out of reach. And the middles of the four pillars' cells, which each pillar covers, are not on it either.
	FNavigableFloor Setup = Build(1, ECataclysmFloorLayout::CataclysmBossRoom);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady())
		|| !TestTrue(TEXT("set-up: it is the round room"), Setup.Floor->IsRoundRoom()))
	{
		TearDown(Setup);
		return false;
	}

	const FVector Tight(60.0, 60.0, 100.0);
	const FVector Middle = Setup.Floor->GetActorLocation();
	auto OnTheMesh = [&Setup, &Tight](const FVector& Point)
	{
		FNavLocation Landed;
		return Setup.Navigation->ProjectPointToNavigation(Point, Landed, Tight);
	};
	auto Out = [&Middle](int32 Bearing, double Radius)
	{
		const double Angle = FMath::DegreesToRadians(static_cast<double>(Bearing));
		return Middle + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.0);
	};

	int32 Bearings = 0;
	int32 InsideOff = 0;
	int32 InTheWallOn = 0;
	int32 BeyondOn = 0;
	for (int32 Bearing = 0; Bearing < 360; Bearing += 5)
	{
		++Bearings;
		InsideOff += OnTheMesh(Out(Bearing, 2000.0)) ? 0 : 1;
		InTheWallOn += OnTheMesh(Out(Bearing, 2300.0)) ? 1 : 0;
		BeyondOn += OnTheMesh(Out(Bearing, 2600.0)) ? 1 : 0;
	}
	int32 PillarsOn = 0;
	for (const FIntPoint& Pillar : Setup.Floor->GetPlan().PillarSpots)
	{
		PillarsOn += OnTheMesh(Setup.Floor->WorldOfCell(Pillar)) ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("BOSS ROOM MESH: of %d bearings, 20 m off the mesh on %d, 23 m on it on %d, 26 m on "
								 "it on %d; %d of 4 pillar cells on it"),
							Bearings, InsideOff, InTheWallOn, BeyondOn, PillarsOn));
	TestEqual(TEXT("set-up: 72 bearings"), Bearings, 72);
	TestEqual(TEXT("**20 m out, 2 m inside the wall, is on the mesh on every bearing**"), InsideOff, 0);
	TestEqual(TEXT("**23 m out, inside the wall, is on it on none**"), InTheWallOn, 0);
	TestEqual(TEXT("**26 m out, beyond the wall, is on it on none**"), BeyondOn, 0);
	TestEqual(TEXT("**no pillar cell's middle is on it**"), PillarsOn, 0);
	TestTrue(TEXT("where the player arrives is on it"), OnTheMesh(Setup.Floor->EntranceWorld()));

	TearDown(Setup);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusRoomNavigationTest,
	"Cataclysm.VoidNexus.ItsRoomGetsANavigationMeshUpToItsWallAndNotBeyond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusRoomNavigationTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	// THE VOID NEXUS'S ROOM'S NAVIGATION MESH, step 6 of the Void plan, asked as the round boss room's above. On 72
	// bearings, one every 5 degrees: a point 16 m out, 2 m inside the wall, is on the mesh; one at 19 m, inside the wall
	// itself, and one at 22.5 m, beyond it, are not. And the five seals leave the floor under them on it, so what walks in
	// this room can walk over one: each middle, and a point 2.5 m to either side of it.
	FNavigableFloor Setup = Build(1, ECataclysmFloorLayout::CataclysmNexusRoom);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady())
		|| !TestTrue(TEXT("set-up: it is the Nexus room"), Setup.Floor->IsNexusRoom()))
	{
		TearDown(Setup);
		return false;
	}

	const FVector Tight(60.0, 60.0, 100.0);
	const FVector Middle = Setup.Floor->GetActorLocation();
	auto OnTheMesh = [&Setup, &Tight](const FVector& Point)
	{
		FNavLocation Landed;
		return Setup.Navigation->ProjectPointToNavigation(Point, Landed, Tight);
	};
	int32 Bearings = 0;
	int32 InsideOff = 0;
	int32 InTheWallOn = 0;
	int32 BeyondOn = 0;
	for (int32 Bearing = 0; Bearing < 360; Bearing += 5)
	{
		const double Angle = FMath::DegreesToRadians(static_cast<double>(Bearing));
		const FVector Along(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
		++Bearings;
		InsideOff += OnTheMesh(Middle + Along * 1600.0) ? 0 : 1;
		InTheWallOn += OnTheMesh(Middle + Along * 1900.0) ? 1 : 0;
		BeyondOn += OnTheMesh(Middle + Along * 2250.0) ? 1 : 0;
	}
	int32 SealsOff = 0;
	for (int32 Which = 0; Which < ACataclysmDungeonFloor::NexusSealCount; ++Which)
	{
		const FVector Seal = Setup.Floor->NexusSealMiddle(Which);
		for (const double Aside : {-250.0, 0.0, 250.0})
		{
			SealsOff += OnTheMesh(Seal + FVector(0.0, Aside, 0.0)) ? 0 : 1;
		}
	}
	AddInfo(FString::Printf(TEXT("NEXUS ROOM MESH: of %d bearings, 16 m off the mesh on %d, 19 m on it on %d, 22.5 m on it "
								 "on %d; %d of 15 points on the seals off it"),
							Bearings, InsideOff, InTheWallOn, BeyondOn, SealsOff));
	TestEqual(TEXT("set-up: 72 bearings"), Bearings, 72);
	TestEqual(TEXT("**16 m out, 2 m inside the wall, is on the mesh on every bearing**"), InsideOff, 0);
	TestEqual(TEXT("**19 m out, inside the wall, is on it on none**"), InTheWallOn, 0);
	TestEqual(TEXT("**22.5 m out, beyond the wall, is on it on none**"), BeyondOn, 0);
	TestEqual(TEXT("**the floor under the seals is on it**"), SealsOff, 0);
	TestTrue(TEXT("where the player arrives is on it"), OnTheMesh(Setup.Floor->EntranceWorld()));

	TearDown(Setup);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmColosseumNavigationTest,
	"Cataclysm.DungeonFloor.TheColosseumGetsANavigationMeshUpToItsOvalWallAndNotBeyond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmColosseumNavigationTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	// THE WAR CATACLYSM'S COLOSSEUM'S NAVIGATION MESH (`docs/Proposal_War_Cataclysm_Boss.md`, slices W1 and W2), built
	// from the oval floor's and the oval wall's own triangles, as the round room's test asks it. On 72 bearings, one
	// every 5 degrees, with the inner ellipse's distance along that bearing as R: a point at R less 2 m is on the mesh;
	// one at R plus 1 m, inside the wall itself, and one at R plus 4.5 m, beyond its outer face, are not. And the centre
	// stone, made with no collision, leaves the floor under it on the mesh: the centre cell and four points 3 m out on
	// the stone. Asked with a search box 60 cm across and 1 m high.
	FNavigableFloor Setup = Build(1, ECataclysmFloorLayout::CataclysmColosseum);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady())
		|| !TestTrue(TEXT("set-up: it is the colosseum"), Setup.Floor->IsColosseum()))
	{
		TearDown(Setup);
		return false;
	}

	const FVector Tight(60.0, 60.0, 100.0);
	const FVector Middle = Setup.Floor->GetActorLocation();
	auto OnTheMesh = [&Setup, &Tight](const FVector& Point)
	{
		FNavLocation Landed;
		return Setup.Navigation->ProjectPointToNavigation(Point, Landed, Tight);
	};
	auto Out = [&Middle](int32 Bearing, double Along)
	{
		const double Angle = FMath::DegreesToRadians(static_cast<double>(Bearing));
		return Middle + FVector(FMath::Cos(Angle) * Along, FMath::Sin(Angle) * Along, 0.0);
	};
	auto InnerAlong = [](int32 Bearing)
	{
		const double Angle = FMath::DegreesToRadians(static_cast<double>(Bearing));
		return 1.0 / FMath::Sqrt(FMath::Square(FMath::Cos(Angle) / ACataclysmDungeonFloor::ColosseumInnerHalfLengthCm)
								 + FMath::Square(FMath::Sin(Angle) / ACataclysmDungeonFloor::ColosseumInnerHalfWidthCm));
	};

	int32 Bearings = 0;
	int32 InsideOff = 0;
	int32 InTheWallOn = 0;
	int32 BeyondOn = 0;
	for (int32 Bearing = 0; Bearing < 360; Bearing += 5)
	{
		++Bearings;
		const double Inner = InnerAlong(Bearing);
		InsideOff += OnTheMesh(Out(Bearing, Inner - 200.0)) ? 0 : 1;
		InTheWallOn += OnTheMesh(Out(Bearing, Inner + 100.0)) ? 1 : 0;
		BeyondOn += OnTheMesh(Out(Bearing, Inner + 450.0)) ? 1 : 0;
	}
	int32 StoneOff = OnTheMesh(Setup.Floor->ExitWorld()) ? 0 : 1;
	for (int32 Bearing = 0; Bearing < 360; Bearing += 90)
	{
		const double Angle = FMath::DegreesToRadians(static_cast<double>(Bearing));
		StoneOff += OnTheMesh(Setup.Floor->ExitWorld()
							  + FVector(FMath::Cos(Angle) * 300.0, FMath::Sin(Angle) * 300.0, 0.0))
			? 0
			: 1;
	}
	AddInfo(FString::Printf(TEXT("COLOSSEUM MESH: of %d bearings, 2 m inside the wall off the mesh on %d, 1 m into the "
								 "wall on it on %d, 4.5 m past its inner face on it on %d; %d of 5 points on the centre "
								 "stone off it"),
							Bearings, InsideOff, InTheWallOn, BeyondOn, StoneOff));
	TestEqual(TEXT("set-up: 72 bearings"), Bearings, 72);
	TestEqual(TEXT("**2 m inside the wall is on the mesh on every bearing**"), InsideOff, 0);
	TestEqual(TEXT("**1 m into the wall is on it on none**"), InTheWallOn, 0);
	TestEqual(TEXT("**4.5 m past the inner face, beyond the wall, is on it on none**"), BeyondOn, 0);
	TestEqual(TEXT("**the floor under the centre stone is on it everywhere asked**"), StoneOff, 0);
	TestTrue(TEXT("where the player arrives is on it"), OnTheMesh(Setup.Floor->EntranceWorld()));

	TearDown(Setup);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorRockIsNotWalkableTest,
	"Cataclysm.DungeonFloor.TheRockBetweenTheRoomsIsNotWalkable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorRockIsNotWalkableTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	// THE CONTROL FOR THE TWO TESTS ABOVE. Both would pass on a navigation mesh
	// that covered the whole grid regardless of what was carved: every cell would
	// project onto it and every path would be found, on a floor with no walls at
	// all. This asks the opposite question.
	//
	// IT SAMPLES BURIED ROCK -- a solid cell with no walkable cell within two
	// cells of it. Rock that faces the floor is right beside walkable surface,
	// and asking whether a point four metres from the navigation mesh is on it is
	// a question about the search extent rather than about the floor.
	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"),
				  *Setup.Trouble), Setup.IsReady()))
	{
		TearDown(Setup);
		return false;
	}

	const FCataclysmFloorPlan& Plan = Setup.Floor->GetPlan();

	// FIRST, THAT THERE IS A NAVIGATION MESH AT ALL, because without this line
	// the rest of this test passes when everything is broken. Measured: with the
	// ground made invisible to navigation, the two tests above fail and this one
	// passed, because "no buried rock is on the navigation mesh" is true when
	// there is no navigation mesh. A control that survives the fault it is a
	// control for is not one.
	FNavLocation Where;
	if (!TestTrue(TEXT("there is a navigation mesh to be off, so this test can "
					   "mean something"),
		Setup.Navigation->ProjectPointToNavigation(
			Setup.Floor->EntranceWorld(), Where, CloseEnough)))
	{
		TearDown(Setup);
		return false;
	}

	int32 Buried = 0;
	int32 WronglyWalkable = 0;

	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		const FIntPoint Cell = Plan.CellAt(Index);
		if (Plan.IsFloor(Cell))
		{
			continue;
		}

		bool bNearTheFloor = false;
		for (int32 OffsetY = -2; OffsetY <= 2 && !bNearTheFloor; ++OffsetY)
		{
			for (int32 OffsetX = -2; OffsetX <= 2 && !bNearTheFloor; ++OffsetX)
			{
				bNearTheFloor = Plan.IsFloor(Cell + FIntPoint(OffsetX, OffsetY));
			}
		}
		if (bNearTheFloor)
		{
			continue;
		}

		++Buried;
		FNavLocation Landed;
		if (Setup.Navigation->ProjectPointToNavigation(
				Setup.Floor->WorldOfCell(Cell), Landed, CloseEnough))
		{
			++WronglyWalkable;
		}
	}

	// The sample has to be a real one, or the check below passes on nothing.
	TestTrue(FString::Printf(TEXT("the floor has buried rock to sample: %d cells"),
			 Buried), Buried > 50);

	TestEqual(FString::Printf(
		TEXT("no buried rock is on the navigation mesh; %d of %d cells are"),
		WronglyWalkable, Buried), WronglyWalkable, 0);

	TearDown(Setup);
	return true;
}

// ---------------------------------------------------------------------------
// The runtime floor obstacle on a real navigation mesh. Issues #1820 and #41. Method C as measured on 2026-10-02: the
// obstacle's NavArea_Null modifier, not its geometry, takes its cells off the mesh.
// ---------------------------------------------------------------------------

namespace CataclysmDungeonNavTest
{
	/** Whether the navigation system has nothing left to build. */
	bool TheNavigationMeshIsBuilt(FNavigableFloor& Setup)
	{
		const FNavDataGenerator* Generator = Setup.NavData->GetGenerator();
		return !Setup.Navigation->IsNavigationBuildInProgress()
			&& (!Generator || Generator->GetNumRemaningBuildTasks() == 0);
	}

	/**
	 * THE WAIT THESE TESTS USED UNTIL ISSUE #2222, kept so one test can show what was wrong with it: tick the
	 * navigation system until it is not building, at most `MostTicks`; whether it finished.
	 *
	 * A COUNT OF TICKS IS NOT AN AMOUNT OF TIME. The mesh's tiles are rebuilt by tasks on the engine's worker threads
	 * (`FRecastNavMeshGenerator` starts each with `StartBackgroundTask`), and a tick only collects the ones that
	 * have finished. This loop does not sleep, so its 600 ticks last as long as 600 calls take, and it fails
	 * whenever no worker finishes the tile in that time.
	 */
	bool TickOnlyForTheNavigationMesh(FNavigableFloor& Setup, int32 MostTicks = 600)
	{
		for (int32 Tick = 0; Tick < MostTicks; ++Tick)
		{
			Setup.Navigation->Tick(1.0f / 60.0f);
			if (Tick >= 2 && TheNavigationMeshIsBuilt(Setup))
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * Tick the navigation system and BLOCK ON ITS TILE BUILDS until it is not building; whether it finished.
	 *
	 * `EnsureBuildCompletion` IS WHAT THE FIRST BUILD OF EVERY ONE OF THESE FLOORS ALREADY USES, through
	 * `UNavigationSystemV1::Build`. It waits for each running tile task, and runs one itself when no worker has
	 * started it, so it does not depend on a worker thread being free. Issue #2222.
	 *
	 * THE LIMIT IS SECONDS ON THE CLOCK, for the reason the tick-only wait above gives. WHEN IT DOES NOT FINISH IT
	 * SAYS WHAT IT SAW, so the next failure names its cause: the ticks run, the seconds, the tasks left, and whether
	 * a build was still in progress.
	 */
	bool WaitForTheNavigationMesh(FNavigableFloor& Setup, double MostSeconds = 60.0)
	{
		const double Began = FPlatformTime::Seconds();
		int32 Tick = 0;
		for (;; ++Tick)
		{
			Setup.Navigation->Tick(1.0f / 60.0f);
			Setup.NavData->EnsureBuildCompletion();
			if (Tick >= 2 && TheNavigationMeshIsBuilt(Setup))
			{
				// HOW LONG IT TOOK, EVERY TIME, so a run's log says whether the limit is generous or tight.
				UE_LOG(LogTemp, Display, TEXT("Navigation wait finished: %d ticks in %.4f s. Issue #2222."), Tick + 1,
					FPlatformTime::Seconds() - Began);
				return true;
			}
			if (FPlatformTime::Seconds() - Began > MostSeconds)
			{
				break;
			}
		}
		const FNavDataGenerator* Generator = Setup.NavData->GetGenerator();
		UE_LOG(LogTemp, Warning,
			TEXT("The navigation mesh did not finish building: %d ticks in %.3f s, %d build tasks left, build in "
				 "progress %d. Issue #2222."),
			Tick + 1, FPlatformTime::Seconds() - Began, Generator ? Generator->GetNumRemaningBuildTasks() : -1,
			Setup.Navigation->IsNavigationBuildInProgress() ? 1 : 0);
		return false;
	}

	/** One piece of work that holds a worker thread until it is let go. */
	class FHeldWorker : public IQueuedWork
	{
	public:
		FHeldWorker(FEvent* InLetGo, std::atomic<int32>* InStarted) : LetGo(InLetGo), Started(InStarted) {}

		virtual void DoThreadedWork() override
		{
			++(*Started);
			LetGo->Wait();
		}

		virtual void Abandon() override {}

	private:
		FEvent* LetGo;
		std::atomic<int32>* Started;
	};

	/**
	 * Every thread of the engine's pool held, until this goes out of scope. It is how the fault of issue #2222 is
	 * made to happen every time: with no worker free, a tile task that is started in the background is not begun.
	 */
	struct FEveryWorkerHeld
	{
		FEveryWorkerHeld()
		{
			LetGo = FPlatformProcess::GetSynchEventFromPool(/*bIsManualReset=*/true);
			const int32 Threads = GThreadPool ? GThreadPool->GetNumThreads() : 0;
			for (int32 Index = 0; Index < Threads; ++Index)
			{
				Held.Add(new FHeldWorker(LetGo, &Started));
				GThreadPool->AddQueuedWork(Held.Last());
			}
			// UNTIL EACH HAS BEGUN, at most five seconds: work that is only queued holds nothing.
			const double Began = FPlatformTime::Seconds();
			while (Started.load() < Threads && FPlatformTime::Seconds() - Began < 5.0)
			{
				FPlatformProcess::Sleep(0.001f);
			}
			bEveryOneHeld = Threads > 0 && Started.load() == Threads;
		}

		~FEveryWorkerHeld()
		{
			// WORK NO THREAD BEGAN IS TAKEN BACK, and the rest is let go and waited for, so nothing touches the
			// counter or the event after they are gone.
			int32 TakenBack = 0;
			for (FHeldWorker* Work : Held)
			{
				if (GThreadPool->RetractQueuedWork(Work))
				{
					++TakenBack;
				}
			}
			const int32 Begun = Held.Num() - TakenBack;
			const double Began = FPlatformTime::Seconds();
			while (Started.load() < Begun && FPlatformTime::Seconds() - Began < 5.0)
			{
				FPlatformProcess::Sleep(0.001f);
			}
			LetGo->Trigger();
			// A MOMENT FOR EACH TO LEAVE `Wait` before the work is deleted; the event goes back to its pool.
			FPlatformProcess::Sleep(0.05f);
			for (FHeldWorker* Work : Held)
			{
				delete Work;
			}
			FPlatformProcess::ReturnSynchEventToPool(LetGo);
		}

		FEvent* LetGo = nullptr;
		std::atomic<int32> Started{0};
		TArray<FHeldWorker*> Held;
		bool bEveryOneHeld = false;
	};

	/** A floor cell with every cell of a Side + 2 square around it walkable, or (-1, -1). */
	FIntPoint OpenSquareCorner(const FCataclysmFloorPlan& Plan, int32 Side)
	{
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Corner = Plan.CellAt(Index);
			bool bOpen = true;
			for (int32 Y = -1; Y <= Side && bOpen; ++Y)
			{
				for (int32 X = -1; X <= Side && bOpen; ++X)
				{
					const FIntPoint Cell = Corner + FIntPoint(X, Y);
					bOpen = Plan.IsFloor(Cell) && Cell != Plan.Entrance && Cell != Plan.Exit;
				}
			}
			if (bOpen)
			{
				return Corner;
			}
		}
		return FIntPoint(-1, -1);
	}

	/** The length of a whole path between two points, and how close it comes to `Near`; -1 when there is none. */
	double PathAround(FNavigableFloor& Setup, const FVector& From, const FVector& To, const FVector& Near,
					  double& ClosestCm)
	{
		FPathFindingQuery Query(nullptr, *Setup.NavData, From, To);
		Query.SetAllowPartialPaths(false);
		const FPathFindingResult Result = Setup.Navigation->FindPathSync(Query);
		ClosestCm = -1.0;
		if (!Result.IsSuccessful() || !Result.Path.IsValid() || Result.Path->IsPartial())
		{
			return -1.0;
		}
		const TArray<FNavPathPoint>& Points = Result.Path->GetPathPoints();
		ClosestCm = 1.0e9;
		for (int32 Index = 1; Index < Points.Num(); ++Index)
		{
			const FVector A(Points[Index - 1].Location.X, Points[Index - 1].Location.Y, 0.0);
			const FVector B(Points[Index].Location.X, Points[Index].Location.Y, 0.0);
			ClosestCm = FMath::Min(ClosestCm, FMath::PointDistToSegment(FVector(Near.X, Near.Y, 0.0), A, B));
		}
		return Result.Path->GetLength();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmObstacleNavigationTest,
	"Cataclysm.DungeonFloor.ARuntimeObstacleTakesItsCellsOffTheNavigationMeshAndAPathGoesRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmObstacleNavigationTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	for (const ECataclysmObstacleKind Kind : {ECataclysmObstacleKind::Pillar, ECataclysmObstacleKind::Pit})
	{
		const int32 Side = Kind == ECataclysmObstacleKind::Pillar ? 1 : 2;
		const TCHAR* Name = Kind == ECataclysmObstacleKind::Pillar ? TEXT("pillar") : TEXT("pit");
		FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
		if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady()))
		{
			TearDown(Setup);
			return false;
		}
		const FIntPoint Corner = OpenSquareCorner(Setup.Floor->GetPlan(), Side);
		if (!TestTrue(FString::Printf(TEXT("set-up: an open square for a %s"), Name), Corner.X >= 0))
		{
			TearDown(Setup);
			return false;
		}
		TArray<FIntPoint> Cells;
		for (int32 Y = 0; Y < Side; ++Y)
		{
			for (int32 X = 0; X < Side; ++X)
			{
				Cells.Add(Corner + FIntPoint(X, Y));
			}
		}
		const FVector West = Setup.Floor->WorldOfCell(Corner - FIntPoint(1, 0));
		const FVector East = Setup.Floor->WorldOfCell(Corner + FIntPoint(Side, 0));
		FVector Middle = FVector::ZeroVector;
		for (const FIntPoint& Cell : Cells)
		{
			Middle += Setup.Floor->WorldOfCell(Cell);
		}
		Middle /= static_cast<double>(Cells.Num());
		double ClosestBefore = 0.0;
		const double Before = PathAround(Setup, West, East, Middle, ClosestBefore);

		ACataclysmFloorObstacle* Obstacle =
			ACataclysmFloorObstacle::Place(Setup.World, *Setup.Floor, Cells, Kind, NAME_None, NAME_None);
		if (!TestNotNull(FString::Printf(TEXT("a %s was placed"), Name), Obstacle))
		{
			TearDown(Setup);
			return false;
		}
		Obstacle->Raise();
		TestTrue(FString::Printf(TEXT("the %s's mesh rebuild finished"), Name), WaitForTheNavigationMesh(Setup));

		// A PIT HAS EIGHT SIDES, so in a corner of its square the mesh begins about 145 cm from that cell's middle, each way.
		const FVector Within = Kind == ECataclysmObstacleKind::Pit ? FVector(100.0, 100.0, CloseEnough.Z) : CloseEnough;
		int32 StillOnTheMesh = 0;
		for (const FIntPoint& Cell : Cells)
		{
			FNavLocation Landed;
			StillOnTheMesh += Setup.Navigation->ProjectPointToNavigation(Setup.Floor->WorldOfCell(Cell), Landed, Within) ? 1 : 0;
		}
		TestEqual(FString::Printf(TEXT("no cell under the %s is on the navigation mesh"), Name), StillOnTheMesh, 0);

		double ClosestAfter = 0.0;
		const double After = PathAround(Setup, West, East, Middle, ClosestAfter);
		TestTrue(FString::Printf(TEXT("a %s: a path still goes from one side to the other"), Name), After > 0.0);
		TestTrue(FString::Printf(TEXT("a %s: and it is longer, %.0f cm against %.0f"), Name, After, Before),
				 After > Before + 100.0);
		TestTrue(FString::Printf(TEXT("a %s: and keeps %.0f cm from its middle, more than half its width"), Name,
								 ClosestAfter),
				 ClosestAfter > Obstacle->HalfWidthCm());
		TearDown(Setup);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmObstacleRemovedTest,
	"Cataclysm.DungeonFloor.ARemovedObstacleGivesItsCellsBackToTheNavigationMesh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmObstacleRemovedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady()))
	{
		TearDown(Setup);
		return false;
	}
	const FIntPoint Cell = OpenSquareCorner(Setup.Floor->GetPlan(), 1);
	if (!TestTrue(TEXT("set-up: an open cell"), Cell.X >= 0))
	{
		TearDown(Setup);
		return false;
	}
	ACataclysmFloorObstacle* Obstacle = ACataclysmFloorObstacle::Place(
		Setup.World, *Setup.Floor, {Cell}, ECataclysmObstacleKind::Pillar, NAME_None, NAME_None);
	if (!TestNotNull(TEXT("a pillar was placed"), Obstacle))
	{
		TearDown(Setup);
		return false;
	}
	Obstacle->Raise();
	WaitForTheNavigationMesh(Setup);
	FNavLocation Landed;
	TestFalse(TEXT("set-up: the cell is off the mesh"),
			  Setup.Navigation->ProjectPointToNavigation(Setup.Floor->WorldOfCell(Cell), Landed, CloseEnough));

	Obstacle->Destroy();
	TestTrue(TEXT("the rebuild after removing it finished"), WaitForTheNavigationMesh(Setup));
	TestTrue(TEXT("the cell is on the navigation mesh again"),
			 Setup.Navigation->ProjectPointToNavigation(Setup.Floor->WorldOfCell(Cell), Landed, CloseEnough));
	TearDown(Setup);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBrokenPillarNavigationTest,
	"Cataclysm.DungeonFloor.ABrokenBossRoomPillarGivesItsCellToTheNavigationMesh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBrokenPillarNavigationTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	// A ROUND BOSS ROOM'S PILLAR, issue #3037, P4 of the Psyker's fight: off the mesh while it stands, by its own
	// navigation modifier, and its cell back on the mesh once three blocks have broken it. The other three stay off.
	FNavigableFloor Setup = Build(1, ECataclysmFloorLayout::CataclysmBossRoom);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady())
		|| !TestTrue(TEXT("set-up: it is the round room"), Setup.Floor->IsRoundRoom()))
	{
		TearDown(Setup);
		return false;
	}
	const TArray<ACataclysmBreakablePillar*> Pillars = Setup.Floor->StandingPillars();
	if (!TestEqual(TEXT("set-up: four pillars stand"), Pillars.Num(), 4))
	{
		TearDown(Setup);
		return false;
	}
	FNavLocation Landed;
	// ASKED INSIDE THE PILLAR'S OWN FOOTPRINT, not with `CloseEnough`. The pillar's navigation block is its footprint,
	// a square its radius each side of the cell's middle (`RoundRoomPillarRadiusCm`), and since the pillars were halved
	// on 2026-12-06 that is less than `CloseEnough`'s 150 cm, so a search that wide finds the floor beside a standing
	// pillar. A search inside half its radius cannot reach mesh while the pillar stands.
	const double InsideTheFootprint = ACataclysmDungeonFloor::RoundRoomPillarRadiusCm * 0.5;
	const FVector Footprint(InsideTheFootprint, InsideTheFootprint, CloseEnough.Z);
	auto OnTheMesh = [&Setup, &Landed, &Footprint](FIntPoint Cell)
	{
		return Setup.Navigation->ProjectPointToNavigation(Setup.Floor->WorldOfCell(Cell), Landed, Footprint);
	};
	ACataclysmBreakablePillar* Broken = Pillars[0];
	const FIntPoint Cell = Broken->StandsOn();
	TestFalse(TEXT("set-up: its footprint is off the mesh while it stands"), OnTheMesh(Cell));

	for (int32 Block = 0; Block < ACataclysmBreakablePillar::BlocksToBreak; ++Block)
	{
		Broken->TakeABlock();
	}
	TestTrue(TEXT("the rebuild after it broke finished"), WaitForTheNavigationMesh(Setup));
	TestTrue(TEXT("**the broken pillar's cell is on the navigation mesh**"), OnTheMesh(Cell));
	int32 StandingOn = 0;
	for (int32 Index = 1; Index < Pillars.Num(); ++Index)
	{
		StandingOn += OnTheMesh(Pillars[Index]->StandsOn()) ? 1 : 0;
	}
	TestEqual(TEXT("**the three still standing are still off it**"), StandingOn, 0);
	TearDown(Setup);
	return true;
}

// ---------------------------------------------------------------------------
// The wait itself. Issue #2222: four whole-suite runs in two days failed one of the tests above at "the mesh rebuild
// finished", and every one passed when run again alone.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNavigationWaitTest,
	"Cataclysm.DungeonFloor.TheNavigationWaitFinishesWhenNoWorkerThreadIsFree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNavigationWaitTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady()))
	{
		TearDown(Setup);
		return false;
	}
	const FIntPoint Cell = OpenSquareCorner(Setup.Floor->GetPlan(), 1);
	if (!TestTrue(TEXT("set-up: an open cell"), Cell.X >= 0))
	{
		TearDown(Setup);
		return false;
	}
	FNavLocation Landed;
	const FVector Where = Setup.Floor->WorldOfCell(Cell);
	if (!TestTrue(TEXT("set-up: the cell is on the mesh before anything stands on it"),
				  Setup.Navigation->ProjectPointToNavigation(Where, Landed, CloseEnough)))
	{
		TearDown(Setup);
		return false;
	}

	{
		// EVERY WORKER IS BUSY, which is what a whole-suite run can do to these tests and a run of them alone does
		// not.
		FEveryWorkerHeld Workers;
		if (!TestTrue(TEXT("set-up: every worker thread is held"), Workers.bEveryOneHeld))
		{
			TearDown(Setup);
			return false;
		}
		ACataclysmFloorObstacle* Obstacle = ACataclysmFloorObstacle::Place(
			Setup.World, *Setup.Floor, {Cell}, ECataclysmObstacleKind::Pillar, NAME_None, NAME_None);
		if (!TestNotNull(TEXT("a pillar was placed"), Obstacle))
		{
			TearDown(Setup);
			return false;
		}
		Obstacle->Raise();

		// THE FAULT: 600 ticks pass and the tile is not rebuilt, because nothing was free to rebuild it.
		TestFalse(TEXT("control: counting 600 ticks does not finish the rebuild while no worker is free"),
				  TickOnlyForTheNavigationMesh(Setup));

		// THE WAIT: it finishes anyway, and the mesh is the changed one.
		TestTrue(TEXT("the wait finishes the rebuild while no worker is free"), WaitForTheNavigationMesh(Setup));
		TestFalse(TEXT("and the cell under the pillar is off the mesh"),
				  Setup.Navigation->ProjectPointToNavigation(Where, Landed, CloseEnough));
	}
	TearDown(Setup);
	return true;
}

// ---------------------------------------------------------------------------
// A gated shortcut on a real navigation mesh. Issues #1820 and #41.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShortcutNavigationTest,
	"Cataclysm.DungeonFloor.AShortcutsGateClosesItOnTheNavigationMeshAndOpeningItShortensThePath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShortcutNavigationTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	// A SHORTCUT CARVED INTO THE PLAN BEFORE THE FLOOR IS BUILT FROM IT, which is the order the game mode uses for a
	// floor carrying a gate row.
	//
	// NOT BUILT A SECOND TIME. This test first built the plain floor, then carved, then built the same floor actor
	// again once the navigation system existed. On its first run, 2026-10-05, both waits for the mesh below answered
	// false while the path assertions passed, so those may have read a mesh that was not finished. The cause was not
	// proven; the second build is what no passing test beside this one does, and it is gone.
	FCataclysmFloorShortcut Shortcut;
	int32 ShortcutsFound = 0;
	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls, [&Shortcut, &ShortcutsFound](FCataclysmFloorPlan& Plan)
	{
		FRandomStream Stream(3);
		const TArray<FCataclysmFloorShortcut> Found =
			FCataclysmFloorGenerator::FindShortcuts(Plan, Stream, 1, TSet<FIntPoint>());
		ShortcutsFound = Found.Num();
		if (ShortcutsFound == 1)
		{
			Shortcut = Found[0];
			FCataclysmFloorGenerator::CarveShortcut(Plan, Shortcut);
		}
	});
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady())
		|| !TestEqual(TEXT("set-up: a shortcut on this floor"), ShortcutsFound, 1))
	{
		TearDown(Setup);
		return false;
	}

	// THE GATE: two pillars, as `CloseTheGate` places them.
	TArray<ACataclysmFloorObstacle*> Pillars;
	for (const FIntPoint& Cell : Shortcut.Gate)
	{
		ACataclysmFloorObstacle* Pillar = ACataclysmFloorObstacle::Place(
			Setup.World, *Setup.Floor, {Cell}, ECataclysmObstacleKind::Pillar, NAME_None, NAME_None);
		if (TestNotNull(TEXT("a gate pillar was placed"), Pillar))
		{
			Pillar->Raise();
			Pillars.Add(Pillar);
		}
	}
	TestTrue(TEXT("the mesh rebuilt with the gate shut"), WaitForTheNavigationMesh(Setup));

	const FVector From = Setup.Floor->WorldOfCell(Shortcut.A);
	const FVector To = Setup.Floor->WorldOfCell(Shortcut.B);
	const FVector Gate = (Setup.Floor->WorldOfCell(Shortcut.Gate[0]) + Setup.Floor->WorldOfCell(Shortcut.Gate[1])) * 0.5;
	double Closest = 0.0;
	const double Shut = PathAround(Setup, From, To, Gate, Closest);
	TestTrue(TEXT("with the gate shut a path still joins the two ends, the long way"), Shut > 0.0);

	for (ACataclysmFloorObstacle* Pillar : Pillars)
	{
		Pillar->Destroy();
	}
	TestTrue(TEXT("the mesh rebuilt with the gate open"), WaitForTheNavigationMesh(Setup));
	const double Open = PathAround(Setup, From, To, Gate, Closest);
	TestTrue(TEXT("with the gate open a path joins them"), Open > 0.0);

	// AT LEAST HALF THE CELLS IT SAVES ON THE GRID, in centimetres: a navigation path cuts corners a cell walk cannot.
	const double Least = Shortcut.Saving * 0.5 * FCataclysmFloorGenerator::CellSizeCm;
	TestTrue(FString::Printf(TEXT("and it is shorter: %.0f cm against %.0f, by at least %.0f"), Open, Shut, Least),
			 Shut - Open >= Least);
	TearDown(Setup);
	return true;
}

// ---------------------------------------------------------------------------
// A clicked walk on a real navigation mesh. Issues #1174 and #793.
//
// THE ONE TEST THAT DRIVES CLICK-TO-MOVE. Issue #793 records that nothing did: a click goes through
// `UAIBlueprintHelperLibrary::SimpleMoveToLocation`, which needs a navigation mesh, and only this module can build one
// (see the comment at the top of this file). Issue #1174 is what the walk looked like once it worked: the character
// slid to the point playing its idle pose, because the path follower set its velocity and left its acceleration at
// zero, and `ABP_Unarmed` plays its run only while the acceleration is not zero.
//
// STEPPED BY HAND. A test world is never ticked, so each frame calls the path follower and then the movement
// component, the order a game frame runs them in (the controller, which owns the path follower, ticks before the pawn
// it possesses). A thirtieth of a second a frame.
// ---------------------------------------------------------------------------

namespace CataclysmDungeonNavTest
{
	/** What one clicked walk did. */
	struct FClickedWalkReading
	{
		/** Whether the order started a walk at all. */
		bool bOrdered = false;

		/**
		 * Frames the path follower drove -- it was still following the path after its own tick -- on which the
		 * character was on the ground at more than `MovingCmPerSecond`, flat.
		 *
		 * ONLY FRAMES THE FOLLOWER DROVE, AND THE FIRST WRITING MISSED IT. On the frame a walk driven by acceleration
		 * finishes, the follower gives no input (`OnPathFinished` does not stop a walk driven by acceleration:
		 * `ShouldStopMovementOnPathFinished` is false for it), so the movement component has no acceleration while
		 * the character, still braking from a walking pace, moves at well over `MovingCmPerSecond`. Counted, that
		 * frame alone failed the assertion with the fix in place. It is the brake a released key gives, not the
		 * slide, and the slide is what is asked about. Found by reading `UPathFollowingComponent::OnPathFinished`
		 * on 2026-11-02, before any run.
		 */
		int32 MovingFrames = 0;

		/** Of those, the frames on which the movement component's acceleration was zero: what plays the idle pose. */
		int32 MovingWithNoAcceleration = 0;

		/** The most the character's facing turned away from the way it was stood, in degrees, over the walk. */
		double MostTurnedDegrees = 0.0;

		/** Whether the path follower had finished when the stepping stopped. */
		bool bFinished = false;

		/** Where the character stood at the end. */
		FVector EndedAt = FVector::ZeroVector;
	};

	/** One frame of the walk, in seconds. */
	constexpr float ClickedWalkStepSeconds = 1.0f / 30.0f;

	/** Slower than this, flat, is not counted as moving: the first frame of a start and the last of a stop. */
	constexpr double MovingCmPerSecond = 50.0;

	/**
	 * How near the stairs the walk to them has to end, flat.
	 *
	 * WHERE IT IS EXPECTED TO END, READ AND NOT RUN: about half a metre short. The follower calls a walk finished
	 * within its acceptance radius, a tenth of the agent's radius, plus 1.1 times that radius
	 * (`UPathFollowingComponent::MinAgentRadiusPct`), about 50 cm for the player's 42 cm capsule; the last frame
	 * carries it a little nearer as it brakes. The stairs' cell middle is on the navigation mesh (the halls floor's
	 * cells are four metres wide), so the path ends on the stairs. A metre and a half leaves room for that and
	 * still fails a walk that stopped in the wrong room or never set off.
	 */
	constexpr double ArrivedWithinCm = 150.0;

	/** How far a clicked walk must turn the character, which was stood facing directly away from its first leg. */
	constexpr double TurnedAtLeastDegrees = 90.0;

	/**
	 * Stand the character at `Start` facing `Yaw`, order a walk to `Goal` the way a click does, and step it for at
	 * most `MostFrames` frames or until the walk finishes.
	 *
	 * THE ORDER IS THE GAME'S OWN CALL, `SimpleMoveToLocation`, which is what
	 * `ACataclysmPlayerController::Input_MoveToCursorReleased` calls for a click on the floor.
	 */
	FClickedWalkReading WalkAClickedPath(AAIController& Controller, ACataclysmPlayerCharacter& Character,
										 const FVector& Start, float Yaw, const FVector& Goal, int32 MostFrames)
	{
		FClickedWalkReading Reading;
		UCharacterMovementComponent* Movement = Character.GetCharacterMovement();
		UPathFollowingComponent* Follower = Controller.GetPathFollowingComponent();
		UCapsuleComponent* Capsule = Character.GetCapsuleComponent();
		UWorld* World = Character.GetWorld();
		if (!Movement || !Follower || !Capsule || !World)
		{
			return Reading;
		}

		// STOOD ON THE GROUND, whose top is the floor actor's height (`ACataclysmDungeonFloor::GroundThicknessCm`),
		// two centimetres up so the capsule starts clear of it.
		Controller.StopMovement();
		const FRotator Stood(0.0, Yaw, 0.0);
		Character.SetActorLocationAndRotation(
			Start + FVector(0.0, 0.0, Capsule->GetScaledCapsuleHalfHeight() + 2.0), Stood, /*bSweep=*/false, nullptr,
			ETeleportType::TeleportPhysics);
		Movement->StopMovementImmediately();
		const FVector StoodFacing = Stood.Vector().GetSafeNormal2D();

		UAIBlueprintHelperLibrary::SimpleMoveToLocation(&Controller, Goal);
		Reading.bOrdered = Follower->GetStatus() == EPathFollowingStatus::Moving;
		if (!Reading.bOrdered)
		{
			return Reading;
		}

		for (int32 Frame = 0; Frame < MostFrames; ++Frame)
		{
			// THE WORLD'S CLOCK TOO, because the path follower's block detection samples by it.
			World->TimeSeconds += ClickedWalkStepSeconds;
			Follower->TickComponent(ClickedWalkStepSeconds, LEVELTICK_All, nullptr);
			const bool bDriven = Follower->GetStatus() == EPathFollowingStatus::Moving;
			Movement->TickComponent(ClickedWalkStepSeconds, LEVELTICK_All, nullptr);

			const FVector Travel(Movement->Velocity.X, Movement->Velocity.Y, 0.0);
			if (bDriven && Movement->IsMovingOnGround() && Travel.Size() > MovingCmPerSecond)
			{
				++Reading.MovingFrames;
				if (Movement->GetCurrentAcceleration().IsNearlyZero())
				{
					++Reading.MovingWithNoAcceleration;
				}
			}

			const FVector Facing = Character.GetActorForwardVector().GetSafeNormal2D();
			const double Cosine = FMath::Clamp(FVector::DotProduct(Facing, StoodFacing), -1.0, 1.0);
			Reading.MostTurnedDegrees = FMath::Max(Reading.MostTurnedDegrees, FMath::RadiansToDegrees(FMath::Acos(Cosine)));

			if (Follower->GetStatus() == EPathFollowingStatus::Idle)
			{
				Reading.bFinished = true;
				break;
			}
		}

		Reading.EndedAt = Character.GetActorLocation();
		return Reading;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClickedWalkRunsTest,
	"Cataclysm.ClickToMove.AClickedWalkMovesTheCharacterByAccelerationSoItRunsAndStillTurnsAndArrives",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmClickedWalkRunsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	// THE FLOOR MOST TESTS IN THIS FILE STAND ON, seed 3 in halls. That a path joins its arrival point to its stairs
	// is asserted below as set-up: `ACharacterCanPathFromTheArrivalPointToTheStairs` walks seeds 21 onward, not this
	// one, which the first writing of this comment claimed.
	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady()))
	{
		TearDown(Setup);
		return false;
	}

	// THE WALK A CLICK ON THE STAIRS WOULD ORDER, asked first so the character can be stood facing directly away
	// from its first leg. Turning to face it is then a real turn, and a character that never turned would be caught.
	const FVector Start = Setup.Floor->EntranceWorld();
	const FVector Goal = Setup.Floor->ExitWorld();
	FPathFindingQuery Query(nullptr, *Setup.NavData, Start, Goal);
	Query.SetAllowPartialPaths(false);
	const FPathFindingResult Path = Setup.Navigation->FindPathSync(Query);
	if (!TestTrue(TEXT("set-up: a path joins the arrival point to the stairs"),
				  Path.IsSuccessful() && Path.Path.IsValid() && Path.Path->GetPathPoints().Num() >= 2))
	{
		TearDown(Setup);
		return false;
	}
	const TArray<FNavPathPoint>& Points = Path.Path->GetPathPoints();
	const FVector FirstLeg(Points[1].Location.X - Points[0].Location.X, Points[1].Location.Y - Points[0].Location.Y,
						   0.0);
	const float AwayYaw = static_cast<float>((-FirstLeg).Rotation().Yaw);
	const double PathCm = Path.Path->GetLength();

	// THE PLAYER CHARACTER, POSSESSED BY AN AI CONTROLLER AND NOT BY THE PLAYER'S OWN, AND THAT IS FORCED.
	// `APlayerController::IsLocalController` answers false in a world with no net driver to a controller with no
	// local player, which every test world's is, and `UCharacterMovementComponent::TickComponent` performs a move
	// only for a character that is locally controlled -- so under `ACataclysmPlayerController` the character would
	// stand still and every assertion below would be about nothing. `AController::IsLocalController` answers true in
	// a world with no network. Read in this engine's source on 2026-11-02, not run.
	//
	// IT CHANGES NOTHING ASKED HERE. The setting under test is on the player character's movement component, and the
	// path follower asks that component, whichever controller owns the follower. The controller's own frame,
	// `ACataclysmPlayerController::PostProcessInput`, is reached by no automation test either way.
	//
	// NO PLAYER STATE, so the character walks at the speed its constructor writes,
	// `ACataclysmPlayerCharacter::DefaultWalkSpeedCmPerSecond`: `InitAbilityActorInfo` returns at once without one.
	AAIController* Controller = Setup.World->SpawnActor<AAIController>();
	ACataclysmPlayerCharacter* Character = Setup.World->SpawnActor<ACataclysmPlayerCharacter>(
		Start + FVector(0.0, 0.0, 200.0), FRotator(0.0, AwayYaw, 0.0));
	if (!TestTrue(TEXT("set-up: a controller and the player character were spawned"), Controller && Character))
	{
		TearDown(Setup);
		return false;
	}
	Controller->Possess(Character);

	// AT MOST TWICE THE TIME THE PATH TAKES AT 200 CM A SECOND, half a walking pace, and three seconds more.
	const int32 MostFrames = FMath::Clamp(
		FMath::CeilToInt32((PathCm / 200.0 + 3.0) / ClickedWalkStepSeconds), 90, 9000);

	const FClickedWalkReading Clicked = WalkAClickedPath(*Controller, *Character, Start, AwayYaw, Goal, MostFrames);
	AddInfo(FString::Printf(
		TEXT("Clicked walk: path %.0f cm, %d moving frames, %d of them with no acceleration, turned at most %.0f "
			 "degrees, finished %d, ended %.0f cm from the stairs. Issue #1174."),
		PathCm, Clicked.MovingFrames, Clicked.MovingWithNoAcceleration, Clicked.MostTurnedDegrees,
		Clicked.bFinished ? 1 : 0, FVector::Dist2D(Clicked.EndedAt, Goal)));

	if (!TestTrue(TEXT("set-up: the click ordered a walk"), Clicked.bOrdered)
		|| !TestTrue(TEXT("set-up: the character walked, for at least a second of frames"), Clicked.MovingFrames >= 30))
	{
		TearDown(Setup);
		return false;
	}

	// THE FAULT, ASKED THE WAY THE ANIMATION ASKS IT. `ABP_Unarmed` plays its run only while the acceleration is not
	// zero, so every moving frame with none is a frame of sliding.
	TestEqual(TEXT("a clicked walk: frames moving with no acceleration, which play the idle pose"),
			  Clicked.MovingWithNoAcceleration, 0);

	// AND THE TURN, WHICH WAS NEVER THE FAULT AND IS KEPT. Issue #1174 guessed that a clicked walk also failed to turn,
	// because `bOrientRotationToMovement` turns toward the acceleration. It does not stop there:
	// `UCharacterMovementComponent::ComputeOrientToMovementRotation` falls back to the path follower's requested
	// velocity when the acceleration is zero, so the character turned all along. The CONTROL below measures that.
	// Asserted here so that driving the walk by acceleration is seen not to have lost the turn.
	TestTrue(TEXT("a clicked walk turns the character, stood facing away, toward its path"),
			 Clicked.MostTurnedDegrees >= TurnedAtLeastDegrees);

	// AND IT GETS THERE, which is issue #793's question: nothing tested that a click moves the character at all.
	TestTrue(TEXT("the clicked walk to the stairs finishes"), Clicked.bFinished);
	TestTrue(TEXT("and ends within a metre and a half of them"),
			 FVector::Dist2D(Clicked.EndedAt, Goal) <= ArrivedWithinCm);

	// THE CONTROL: THE SAME WALK DRIVEN BY VELOCITY, the engine's default and the game before issue #1174. It has to
	// move with no acceleration on every moving frame, or the assertions above could not have failed for the reason
	// they exist: this is the measurement of the fault, not a reading of the engine.
	Character->GetCharacterMovement()->GetNavMovementProperties()->bUseAccelerationForPaths = false;
	const FClickedWalkReading Slid = WalkAClickedPath(*Controller, *Character, Start, AwayYaw, Goal, /*MostFrames=*/45);
	AddInfo(FString::Printf(TEXT("Control walk: %d moving frames, %d of them with no acceleration, turned at most %.0f "
								 "degrees."),
							Slid.MovingFrames, Slid.MovingWithNoAcceleration, Slid.MostTurnedDegrees));
	if (TestTrue(TEXT("CONTROL: the same walk driven by velocity moves too"), Slid.bOrdered && Slid.MovingFrames > 0))
	{
		TestEqual(TEXT("CONTROL: and every frame it moves, it moves with no acceleration"),
				  Slid.MovingWithNoAcceleration, Slid.MovingFrames);
		TestTrue(TEXT("CONTROL: and it turns toward its path all the same, so the turn was never the fault"),
				 Slid.MostTurnedDegrees >= TurnedAtLeastDegrees);
	}

	TearDown(Setup);
	return true;
}

// ---------------------------------------------------------------------------
// The Detour crowd on a real navigation mesh. Issue #761: every creature walks as a crowd agent. The tests in
// `CataclysmCrowdTests.cpp`, group `Cataclysm.Crowd.`, check the configuration in worlds with no navigation mesh;
// this is the one place a crowd actually holds creatures.
// ---------------------------------------------------------------------------

namespace CataclysmDungeonNavTest
{
	/**
	 * How many Imps are put on the floor. MORE THAN THE ENGINE'S OWN CROWD OF 50 (`UCrowdManager`'s constructor), so
	 * a crowd left at the engine's size holds fifty of them and this test says so; the project sets 1024 in
	 * `game/Config/DefaultEngine.ini`.
	 */
	constexpr int32 CrowdImps = 60;

	/** The crowd size ruled for issue #761, as `Cataclysm.Crowd.` copies it. */
	constexpr int32 RuledCrowdSize = 1024;

	/** The crowd-following component that walks this pawn, or null when its brain walks it any other way. */
	UCrowdFollowingComponent* CrowdFollowingOf(const APawn* Pawn)
	{
		const AAIController* Brain = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
		return Brain ? Cast<UCrowdFollowingComponent>(Brain->GetPathFollowingComponent()) : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorCrowdHoldsSixtyImpsTest,
	"Cataclysm.FloorCrowd.SixtyImpsOnANavigableFloorAreEachHeldByTheCrowd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Sixty Imps put on a generated floor with a navigation mesh over it are each an agent the Detour crowd simulates,
 * each the radius of its own 30 cm body.
 *
 * WHAT THIS ADDS TO `Cataclysm.Crowd.` That a crowd manager on a real navigation mesh actually takes every creature
 * in: a slot in its Detour crowd is what `UCrowdManager::IsAgentValid` answers, and the manager moves only agents it
 * holds. It also shows `ACataclysmEnemyController`'s fallback, which takes a creature the crowd refused back out of
 * crowd mode, leaves alone every creature the crowd did take.
 *
 * WHAT IT DOES NOT DO: MOVE THEM. Nothing here ticks the world, so whether a pack rings the player is not measured.
 * See `docs/DECISIONS.md`.
 *
 * WHERE THEY STAND. An eight by eight grid, less four, 150 cm apart, inside an open square of two by two cells and the
 * ring of cells around it -- 16 metres of walkable floor -- which `OpenSquareCorner` finds on this seed for the pit
 * test above. 150 cm apart, each Imp's 60 cm body clears the next by 90.
 */
bool FCataclysmFloorCrowdHoldsSixtyImpsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady()))
	{
		TearDown(Setup);
		return false;
	}
	const FIntPoint Corner = OpenSquareCorner(Setup.Floor->GetPlan(), 2);
	UCrowdManager* Manager = UCrowdManager::GetCurrent(Setup.World);
	if (!TestTrue(TEXT("set-up: an open square for the Imps"), Corner.X >= 0)
		|| !TestNotNull(TEXT("set-up: the floor's navigation system has a crowd manager"), Manager))
	{
		TearDown(Setup);
		return false;
	}

	// THE LIVE MANAGER'S SIZE, read through reflection because the property is protected.
	const FIntProperty* Property = FindFProperty<FIntProperty>(UCrowdManager::StaticClass(), TEXT("MaxAgents"));
	if (TestNotNull(TEXT("set-up: the crowd manager has a whole-number property called MaxAgents"), Property))
	{
		TestEqual(TEXT("the crowd on the floor holds the ruled 1024 creatures"),
				  Property->GetPropertyValue_InContainer(Manager), RuledCrowdSize);
	}

	const FVector Origin = Setup.Floor->WorldOfCell(Corner);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	TArray<ACataclysmImpCharacter*> Imps;
	for (int32 Index = 0; Index < CrowdImps; ++Index)
	{
		const FVector Where = Origin + FVector(-300.0 + 150.0 * (Index % 8), -300.0 + 150.0 * (Index / 8),
											   ACataclysmImpCharacter::ImpCapsuleHalfHeight + 5.0);
		if (ACataclysmImpCharacter* Imp = Setup.World->SpawnActor<ACataclysmImpCharacter>(
				ACataclysmImpCharacter::StaticClass(), Where, FRotator::ZeroRotator, Params))
		{
			Imps.Add(Imp);
		}
	}
	if (!TestEqual(TEXT("set-up: sixty Imps spawned on the floor"), Imps.Num(), CrowdImps))
	{
		TearDown(Setup);
		return false;
	}

	int32 Held = 0;
	int32 RightSize = 0;
	for (const ACataclysmImpCharacter* Imp : Imps)
	{
		UCrowdFollowingComponent* Crowd = CrowdFollowingOf(Imp);
		if (!Crowd)
		{
			continue;
		}
		Held += Crowd->IsCrowdSimulationEnabled() && Manager->IsAgentValid(Crowd) ? 1 : 0;

		float Radius = 0.0f;
		float HalfHeight = 0.0f;
		Crowd->GetCrowdAgentCollisions(Radius, HalfHeight);
		RightSize += FMath::IsNearlyEqual(Radius, ACataclysmImpCharacter::ImpCapsuleRadius, 0.01f) ? 1 : 0;
	}

	TestEqual(TEXT("every one of sixty Imps is an agent the crowd simulates"), Held, CrowdImps);
	TestEqual(TEXT("and each one's crowd radius is its own 30 cm body"), RightSize, CrowdImps);
	TestNotNull(TEXT("and the crowd walks on the floor's navigation mesh"), Manager->GetNavData());

	TearDown(Setup);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCrowdDeadCreatureLeavesTest,
	"Cataclysm.Crowd.ACreatureThatDiesLeavesTheCrowdAndItsLivingNeighbourStays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A creature that dies is taken out of the Detour crowd at once, and a living creature beside it stays in. Ruled
 * 2026-11-02 by the coordinating session: a dead creature leaves the crowd at death.
 *
 * WHAT WAS WRONG. Since issue #761 every creature walks as a crowd agent, and a dead one stayed an agent until its
 * body was destroyed, which for a dressed creature is after its whole death clip. The living kept steering round a
 * corpse whose capsule no longer blocks anything.
 *
 * IN THE GROUP `Cataclysm.Crowd.` AND IN THIS FILE, BECAUSE ONLY HERE DOES THE CROWD HOLD ANYONE. The worlds in
 * `CataclysmCrowdTests.cpp` have either no navigation system, so no crowd manager, or one with no navigation mesh,
 * where `ACataclysmEnemyController::LeaveTheCrowdIfItWasNotTakenIn` takes every creature back out at possession. A
 * creature is an agent the crowd simulates only on a real mesh -- `UCrowdManager::IsAgentValid` -- and building one
 * needs the editor's bounds volume, which is this file's `Build`.
 *
 * IT DIES MID-WALK, ON PURPOSE. `UCrowdFollowingComponent::SetCrowdSimulationState` refuses while path following is
 * not idle, so a creature killed while walking -- the ordinary case -- is the one a careless way out would leave in.
 * The walk is real: the mesh is built, so `MoveToLocation` finds its path at once and the component reads `Moving`.
 *
 * THE CONTROL IS THE NEIGHBOUR, an Imp three metres away that nothing happens to: it is still held afterwards, so
 * the dead one did not leave by the crowd emptying.
 */
bool FCataclysmCrowdDeadCreatureLeavesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady()))
	{
		TearDown(Setup);
		return false;
	}
	const FIntPoint Corner = OpenSquareCorner(Setup.Floor->GetPlan(), 2);
	const UCrowdManager* Manager = UCrowdManager::GetCurrent(Setup.World);
	if (!TestTrue(TEXT("set-up: an open square for the Imps"), Corner.X >= 0)
		|| !TestNotNull(TEXT("set-up: the floor's navigation system has a crowd manager"), Manager))
	{
		TearDown(Setup);
		return false;
	}

	// TWO IMPS IN THE OPEN SQUARE `Cataclysm.FloorCrowd.` USES, three metres apart, at the height it spawns them.
	const FVector Origin = Setup.Floor->WorldOfCell(Corner);
	const double Up = ACataclysmImpCharacter::ImpCapsuleHalfHeight + 5.0;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmImpCharacter* Dying = Setup.World->SpawnActor<ACataclysmImpCharacter>(
		ACataclysmImpCharacter::StaticClass(), Origin + FVector(0.0, 0.0, Up), FRotator::ZeroRotator, Params);
	ACataclysmImpCharacter* Living = Setup.World->SpawnActor<ACataclysmImpCharacter>(
		ACataclysmImpCharacter::StaticClass(), Origin + FVector(300.0, 0.0, Up), FRotator::ZeroRotator, Params);
	AAIController* Brain = Dying ? Cast<AAIController>(Dying->GetController()) : nullptr;
	UCrowdFollowingComponent* DyingCrowd = CrowdFollowingOf(Dying);
	UCrowdFollowingComponent* LivingCrowd = CrowdFollowingOf(Living);
	if (!TestNotNull(TEXT("set-up: the Imp that will die spawned with its brain"), Brain)
		|| !TestNotNull(TEXT("set-up: and walks through a crowd-following component"), DyingCrowd)
		|| !TestNotNull(TEXT("set-up: its neighbour walks through one too"), LivingCrowd))
	{
		TearDown(Setup);
		return false;
	}

	// BOTH ARE IN THE CROWD WHILE BOTH LIVE: in crowd mode, and given a slot in the Detour crowd.
	TestTrue(TEXT("while it lives, the Imp is in crowd mode"), DyingCrowd->IsCrowdSimulationEnabled());
	TestTrue(TEXT("and the crowd holds it"), Manager->IsAgentValid(DyingCrowd));
	TestTrue(TEXT("set-up: its neighbour is in crowd mode"), LivingCrowd->IsCrowdSimulationEnabled());
	TestTrue(TEXT("set-up: and the crowd holds its neighbour"), Manager->IsAgentValid(LivingCrowd));

	// A WALK UNDER WAY WHEN IT DIES, four and a half metres across the square.
	Brain->MoveToLocation(Origin + FVector(0.0, 450.0, Up));
	TestTrue(TEXT("set-up: the Imp is walking when it dies"),
			 DyingCrowd->GetStatus() == EPathFollowingStatus::Moving);

	Dying->HandleDeath();
	if (!TestTrue(TEXT("set-up: the Imp is dead"), UCataclysmSkillEffects::IsDead(Dying)))
	{
		TearDown(Setup);
		return false;
	}

	TestFalse(TEXT("once dead, the crowd no longer holds it"), Manager->IsAgentValid(DyingCrowd));
	TestFalse(TEXT("and it is out of crowd mode"), DyingCrowd->IsCrowdSimulationEnabled());
	TestTrue(TEXT("and its walk is over"), DyingCrowd->GetStatus() == EPathFollowingStatus::Idle);

	TestTrue(TEXT("CONTROL: the crowd still holds its living neighbour"), Manager->IsAgentValid(LivingCrowd));
	TestTrue(TEXT("CONTROL: which is still in crowd mode"), LivingCrowd->IsCrowdSimulationEnabled());

	TearDown(Setup);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWideSentinelRoundACornerTest,
	"Cataclysm.SentinelBody.AHeraldWalksRoundTheCornerOfAWayTwoCellsWide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Corrupted Sentinel is 70 cm in radius since 2026-12-23, a Herald of it 121, and the narrowest ways of a floor are two
 * cells, 8 metres. It is sent from one end of an L of that width to the other, through the crowd as in play: the crowd, its path
 * follower and its movement ticked together. It arrives, on the floor, and never stood still for a second on the way.
 *
 * WHAT IT DOES NOT SHOW: two of them meeting in such a way, or a doorway narrower than a cell. Prints "WIDE SENTINEL".
 */
bool FCataclysmWideSentinelRoundACornerTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	// THE L: six cells along X, then six along Y, two wide, solid all round.
	const FIntPoint Begins(2, 2);
	constexpr int32 Long = 6;
	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls, [&Begins](FCataclysmFloorPlan& Plan)
	{
		for (ECataclysmFloorCell& Cell : Plan.Cells)
		{
			Cell = ECataclysmFloorCell::Solid;
		}
		for (int32 Along = 0; Along < Long; ++Along)
		{
			for (int32 Across = 0; Across < 2; ++Across)
			{
				Plan.Carve(Begins + FIntPoint(Along, Across));
				Plan.Carve(Begins + FIntPoint(Long - 2 + Across, Along));
			}
		}
		Plan.Entrance = Begins;
		Plan.Exit = Begins + FIntPoint(Long - 1, Long - 1);
	});
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady()))
	{
		TearDown(Setup);
		return false;
	}
	UCrowdManager* const Manager = UCrowdManager::GetCurrent(Setup.World);
	const FVector Between(0.5 * FCataclysmFloorGenerator::CellSizeCm, 0.5 * FCataclysmFloorGenerator::CellSizeCm, 0.0);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmCorruptedSentinelCharacter* const Wide = Setup.World->SpawnActor<ACataclysmCorruptedSentinelCharacter>(
		ACataclysmCorruptedSentinelCharacter::StaticClass(),
		Setup.Floor->WorldOfCell(Begins) + Between + FVector(0.0, 0.0, 180.0), FRotator::ZeroRotator, Params);
	AAIController* const Brain = Wide ? Cast<AAIController>(Wide->GetController()) : nullptr;
	UCrowdFollowingComponent* const Crowd = CrowdFollowingOf(Wide);
	if (!TestNotNull(TEXT("set-up: a crowd manager"), Manager) || !TestNotNull(TEXT("set-up: a Sentinel with its brain"), Brain)
		|| !TestNotNull(TEXT("set-up: walking through a crowd-following component"), Crowd))
	{
		TearDown(Setup);
		return false;
	}
	Wide->SetRarityStep(3);
	TestEqual(TEXT("set-up: a Herald's body is 121 cm in radius"), Wide->GetCapsuleComponent()->GetScaledCapsuleRadius(), 120.96f, 0.05f);

	const FVector Goal = Setup.Floor->WorldOfCell(Begins + FIntPoint(Long - 2, Long - 1)) + FVector(Between.X, 0.0, 0.0);
	TestTrue(TEXT("set-up: its way to the other end is found"),
			 Brain->MoveToLocation(Goal, /*AcceptanceRadius=*/50.0f) == EPathFollowingRequestResult::RequestSuccessful);

	UCharacterMovementComponent* const Movement = Wide->GetCharacterMovement();
	const FVector Began = Wide->GetActorLocation();
	FVector SecondAgo = Began;
	double LeastInASecond = 1.0e9;
	int32 Frame = 0;
	for (constexpr int32 Most = 30 * 25; Frame < Most && Crowd->GetStatus() == EPathFollowingStatus::Moving; ++Frame)
	{
		Setup.World->TimeSeconds += ClickedWalkStepSeconds;
		Manager->Tick(ClickedWalkStepSeconds);
		Crowd->TickComponent(ClickedWalkStepSeconds, LEVELTICK_All, nullptr);
		Movement->TickComponent(ClickedWalkStepSeconds, LEVELTICK_All, nullptr);
		if (Frame > 0 && Frame % 30 == 0)
		{
			LeastInASecond = FMath::Min(LeastInASecond, FVector::Dist2D(SecondAgo, Wide->GetActorLocation()));
			SecondAgo = Wide->GetActorLocation();
		}
	}
	const double Off = FVector::Dist2D(Wide->GetActorLocation(), Goal);
	AddInfo(FString::Printf(TEXT("WIDE SENTINEL: %.0f cm in radius; from %s to %s in %.1f s, %.0f cm short; its slowest whole second %.0f cm"),
							Wide->GetCapsuleComponent()->GetScaledCapsuleRadius(), *Began.ToCompactString(),
							*Wide->GetActorLocation().ToCompactString(), Frame * ClickedWalkStepSeconds, Off, LeastInASecond));
	TestTrue(TEXT("CONTROL: the other end is round the corner, more than 15 metres off"), FVector::Dist2D(Began, Goal) > 1500.0);
	TestTrue(FString::Printf(TEXT("**IT CAME ROUND THE CORNER: %.0f cm from where it was sent**"), Off), Off < 250.0);
	TestTrue(FString::Printf(TEXT("**AND NEVER STOOD STILL: at least %.0f cm in every second**"), LeastInASecond), LeastInASecond > 50.0);
	TestTrue(TEXT("on the floor"), FMath::Abs(Wide->GetActorLocation().Z - Wide->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) < 20.0);
	TearDown(Setup);
	return true;
}


// ---------------------------------------------------------------------------
// Demonic Guide's way to the exit on a real navigation mesh. Issue #3005
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGuideOffTheMeshTest,
	"Cataclysm.DungeonFloor.AGuideWhoseGoalMissesTheMeshWalksTheFloorsGridInsteadOfStanding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's play of 2026-12-02 (issue #3005): on floors 60 to 62 the guide's goal, the exit, did not land on the
 * navigation mesh, every move request to it was refused "with and without a path", and the guide stood at the entrance
 * for minutes. Here an Imp made the floor's guide at the entrance of a floor with a real mesh, its goal put two
 * metres under the exit where no mesh is, thinks once: its move is accepted, on the floor's grid, and nothing is
 * refused. Until the fix it was refused and stood. CONTROL: with its goal on the mesh it walks the mesh's path, not the
 * grid. Prints "GUIDE OFF THE MESH".
 */
bool FCataclysmGuideOffTheMeshTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady()))
	{
		TearDown(Setup);
		return false;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Start = Setup.Floor->EntranceWorld() + FVector(0.0, 0.0, ACataclysmImpCharacter::ImpCapsuleHalfHeight + 5.0);
	ACataclysmImpCharacter* Guide = Setup.World->SpawnActor<ACataclysmImpCharacter>(
		ACataclysmImpCharacter::StaticClass(), Start, FRotator::ZeroRotator, Params);
	ACataclysmEnemyController* Brain = Guide ? Cast<ACataclysmEnemyController>(Guide->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: an Imp at the entrance"), Guide) || !TestNotNull(TEXT("set-up: with its brain"), Brain))
	{
		TearDown(Setup);
		return false;
	}
	Guide->bGuidesThePlayerForTheFloorRule = true;

	// OFF THE MESH, AS PLAY FOUND IT: two metres under the exit, beyond the search's 2.5 m up and down.
	Guide->GuideDestination = Setup.Floor->ExitWorld() - FVector(0.0, 0.0, 2000.0);
	Brain->Think();
	const bool bOnTheGrid = Brain->IsGuideWalkingTheGrid();
	const int32 Refused = Brain->GuideMovesRefused;
	const UPathFollowingComponent* Following = Brain->GetPathFollowingComponent();
	const bool bMoving = Following && Following->GetStatus() == EPathFollowingStatus::Moving;

	// CONTROL: the same guide with its goal on the mesh.
	Brain->StopMovement();
	Guide->GuideDestination = Setup.Floor->ExitWorld();
	Brain->Think();
	const bool bControlOnTheGrid = Brain->IsGuideWalkingTheGrid();
	const int32 ControlRefused = Brain->GuideMovesRefused;

	AddInfo(FString::Printf(TEXT("GUIDE OFF THE MESH: on the grid %s, moving %s, refused %d; CONTROL, goal on the mesh: "
								 "on the grid %s, refused %d"),
							bOnTheGrid ? TEXT("yes") : TEXT("no"), bMoving ? TEXT("yes") : TEXT("no"), Refused,
							bControlOnTheGrid ? TEXT("yes") : TEXT("no"), ControlRefused - Refused));
	TestEqual(TEXT("**its move is not refused**"), Refused, 0);
	TestTrue(TEXT("**it walks the floor's grid**"), bOnTheGrid);
	TestTrue(TEXT("and is moving"), bMoving);
	TestFalse(TEXT("CONTROL: with its goal on the mesh it walks the mesh's path, not the grid"), bControlOnTheGrid);
	TestEqual(TEXT("CONTROL: and nothing is refused"), ControlRefused, Refused);
	TearDown(Setup);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGuideLeavesTheCrowdTest,
	"Cataclysm.Crowd.TheGuideLeavesTheCrowdAndWalksOutOfARingOfMinionsAndCreatures",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner, 2026-12-02: "It gets surrounded by my minions and can't move." On a floor with a real mesh, an Imp made the
 * floor's guide stands inside a ring of eight Imps a metre from it, four on the player's side (commanded bodies) and
 * four on the monsters' side (creatures), packed closer than the guide is wide. It thinks once, sent six metres across
 * the square: it has left the Detour crowd, so no agent near it steers it aside, and its walk is under way. Then its
 * path follower and its movement are ticked, as `ClickedWalk` ticks the player's, for four seconds: it ends more than
 * three metres from where it stood, out through the ring.
 *
 * IN THE GROUP `Cataclysm.Crowd.` AND IN THIS FILE, for `ACreatureThatDiesLeavesTheCrowd...`'s reason: only on a real
 * mesh does the crowd hold anyone. CONTROL: every Imp of the ring is still held by the crowd, so the guide did not leave
 * by the crowd emptying. Prints "GUIDE RING".
 */
bool FCataclysmGuideLeavesTheCrowdTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady()))
	{
		TearDown(Setup);
		return false;
	}
	const FIntPoint Corner = OpenSquareCorner(Setup.Floor->GetPlan(), 2);
	const UCrowdManager* Manager = UCrowdManager::GetCurrent(Setup.World);
	if (!TestTrue(TEXT("set-up: an open square"), Corner.X >= 0)
		|| !TestNotNull(TEXT("set-up: the floor's navigation system has a crowd manager"), Manager))
	{
		TearDown(Setup);
		return false;
	}

	const FVector Origin = Setup.Floor->WorldOfCell(Corner);
	const double Up = ACataclysmImpCharacter::ImpCapsuleHalfHeight + 5.0;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmImpCharacter* Guide = Setup.World->SpawnActor<ACataclysmImpCharacter>(
		ACataclysmImpCharacter::StaticClass(), Origin + FVector(0.0, 0.0, Up), FRotator::ZeroRotator, Params);
	ACataclysmEnemyController* Brain = Guide ? Cast<ACataclysmEnemyController>(Guide->GetController()) : nullptr;
	UCrowdFollowingComponent* GuideCrowd = CrowdFollowingOf(Guide);
	if (!TestNotNull(TEXT("set-up: an Imp to be the guide"), Guide) || !TestNotNull(TEXT("set-up: with its brain"), Brain)
		|| !TestNotNull(TEXT("set-up: walking through a crowd-following component"), GuideCrowd))
	{
		TearDown(Setup);
		return false;
	}

	// THE RING: EIGHT IMPS A METRE OUT, alternately the player's and the monsters'. 78 cm apart centre to centre, so
	// the gaps between their 30 cm bodies are narrower than the guide's own 60 cm.
	constexpr int32 RingImps = 8;
	constexpr double RingCm = 100.0;
	TArray<ACataclysmImpCharacter*> Ring;
	for (int32 Index = 0; Index < RingImps; ++Index)
	{
		const double Angle = 2.0 * UE_DOUBLE_PI * Index / RingImps;
		const FVector Where = Origin + FVector(RingCm * FMath::Cos(Angle), RingCm * FMath::Sin(Angle), Up);
		if (ACataclysmImpCharacter* Imp = Setup.World->SpawnActor<ACataclysmImpCharacter>(
				ACataclysmImpCharacter::StaticClass(), Where, FRotator::ZeroRotator, Params))
		{
			if (Index % 2 == 0)
			{
				Imp->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			}
			Ring.Add(Imp);
		}
	}
	if (!TestEqual(TEXT("set-up: the ring's eight Imps spawned"), Ring.Num(), RingImps)
		|| !TestTrue(TEXT("set-up: before it is the guide, the crowd holds it"), Manager->IsAgentValid(GuideCrowd)))
	{
		TearDown(Setup);
		return false;
	}

	// MADE THE GUIDE, as `ACataclysmDungeonGameMode::PlaceTheGuide` makes one: the flag, then its body.
	Guide->bGuidesThePlayerForTheFloorRule = true;
	Guide->RefreshPassThroughBody();
	Guide->GuideDestination = Origin + FVector(600.0, 0.0, Up);
	Brain->Think();
	const bool bLeft = Brain->HasGuideLeftTheCrowd();
	const bool bHeldAfter = Manager->IsAgentValid(GuideCrowd);
	const bool bCrowdMode = GuideCrowd->IsCrowdSimulationEnabled();
	const bool bWalking = GuideCrowd->GetStatus() == EPathFollowingStatus::Moving;
	int32 RingHeld = 0;
	for (const ACataclysmImpCharacter* Imp : Ring)
	{
		const UCrowdFollowingComponent* Crowd = CrowdFollowingOf(Imp);
		RingHeld += Crowd && Manager->IsAgentValid(Crowd) ? 1 : 0;
	}

	// FOUR SECONDS OF ITS WALK, its follower and its movement ticked and the world's clock moved with them.
	UCharacterMovementComponent* Movement = Guide->GetCharacterMovement();
	const FVector StoodAt = Guide->GetActorLocation();
	constexpr int32 Frames = 120;
	for (int32 Frame = 0; Frame < Frames && Movement; ++Frame)
	{
		Setup.World->TimeSeconds += ClickedWalkStepSeconds;
		GuideCrowd->TickComponent(ClickedWalkStepSeconds, LEVELTICK_All, nullptr);
		Movement->TickComponent(ClickedWalkStepSeconds, LEVELTICK_All, nullptr);
	}
	const double WalkedCm = FVector::Dist2D(StoodAt, Guide->GetActorLocation());

	AddInfo(FString::Printf(TEXT("GUIDE RING: left the crowd %s, held after %s, crowd mode %s, walking %s, walked %.0f cm "
								 "in %d frames; CONTROL: %d of %d of the ring held"),
							bLeft ? TEXT("yes") : TEXT("no"), bHeldAfter ? TEXT("yes") : TEXT("no"),
							bCrowdMode ? TEXT("yes") : TEXT("no"), bWalking ? TEXT("yes") : TEXT("no"), WalkedCm,
							Frames, RingHeld, Ring.Num()));
	TestTrue(TEXT("**the guide's brain took it out of the crowd**"), bLeft);
	TestFalse(TEXT("**the crowd no longer holds it**"), bHeldAfter);
	TestFalse(TEXT("and it is out of crowd mode"), bCrowdMode);
	TestTrue(TEXT("its walk is under way"), bWalking);
	TestTrue(FString::Printf(TEXT("**it walked out through the ring: %.0f cm, more than 300**"), WalkedCm),
			 WalkedCm > 300.0);
	TestEqual(TEXT("CONTROL: the crowd still holds every Imp of the ring"), RingHeld, RingImps);
	TearDown(Setup);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGuideGoalOnTheMeshTest,
	"Cataclysm.DungeonFloor.TheGuidesGoalIsTheMeshPointNearestTheExit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `ACataclysmDungeonGameMode::DemonicGuideGoalFor` (issue #3005): on a floor with a real mesh, the guide's goal lands
 * on the mesh and is within a cell of the exit. Prints "GUIDE GOAL".
 */
bool FCataclysmGuideGoalOnTheMeshTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;

	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady()))
	{
		TearDown(Setup);
		return false;
	}
	const FVector Exit = Setup.Floor->ExitWorld();
	const FVector Goal = ACataclysmDungeonGameMode::DemonicGuideGoalFor(Setup.World, *Setup.Floor);
	FNavLocation Landed;
	const bool bOnTheMesh = Setup.Navigation->ProjectPointToNavigation(Goal, Landed, FVector(10.0, 10.0, 50.0));
	const float Apart = static_cast<float>(FVector::Dist2D(Goal, Exit));
	AddInfo(FString::Printf(TEXT("GUIDE GOAL: %s, %.0f cm from the exit, on the mesh %s"), *Goal.ToCompactString(),
							Apart, bOnTheMesh ? TEXT("yes") : TEXT("no")));
	TestTrue(TEXT("**the goal lands on the mesh**"), bOnTheMesh);
	TestTrue(TEXT("**within a cell of the exit**"), Apart <= ACataclysmDungeonGameMode::DemonicGuideGoalSearchCm);
	TearDown(Setup);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPointBoundsWidenedTest,
	"Cataclysm.DungeonFloor.ABoundsVolumeThatCoversAPointIsWidenedOverTheFloorAndTheExitGetsAMesh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The cause of issue #3005, reproduced in the editor. In the owner's packaged game of 2026-12-02 the dungeon level's
 * bounds volume covered a point -- in a packaged game a volume's box comes from its brush's collision, which the saved
 * volume lacked -- so the engine sized the mesh for 3 tiles and the exit had none. Here a bounds volume with no brush,
 * whose box is likewise a point, stands over a built floor: the exit has no mesh. After
 * `ACataclysmDungeonGameMode::CoverTheFloorWithNavigationBounds` and a rebuild, the volume covers the floor and the
 * entrance and the exit both land on the mesh. Prints "POINT BOUNDS".
 */
bool FCataclysmPointBoundsWidenedTest::RunTest(const FString& Parameters)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmDungeonFloor* Floor = World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
	FCataclysmFloorRequest Request;
	Request.DungeonSeed = 3;
	Request.FloorNumber = 1;
	Request.Layout = ECataclysmFloorLayout::Halls;
	if (!TestNotNull(TEXT("set-up: the floor actor"), Floor)
		|| !TestTrue(TEXT("set-up: the floor built"), Floor->Build(FCataclysmFloorGenerator::Generate(Request))))
	{
		return false;
	}
	// A VOLUME WITH NO BRUSH: its box is a point at its own place, as the packaged game's was.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANavMeshBoundsVolume* Volume = World->SpawnActor<ANavMeshBoundsVolume>(
		FVector(0.0, 0.0, ACataclysmDungeonFloor::WallHeightCm * 0.5), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("set-up: a bounds volume"), Volume))
	{
		return false;
	}
	FNavigationSystem::AddNavigationSystemToWorld(*World, FNavigationSystemRunMode::GameMode, nullptr, true, true);
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!TestNotNull(TEXT("set-up: a navigation system"), Navigation))
	{
		return false;
	}
	UCataclysmLevelAuthoring::BuildNavigation(World);
	const FVector Size = Volume->GetComponentsBoundingBox(true).GetSize();
	FNavLocation Landed;
	const bool bExitBefore = Navigation->ProjectPointToNavigation(Floor->ExitWorld(), Landed, CataclysmDungeonNavTest::CloseEnough);

	// A MOVE TO A POINT, AS A ROAM IS: an Imp at the entrance asked to walk to the exit, with a path and without. Issue
	// #3005: the owner saw creatures stand where they spawned.
	ACataclysmImpCharacter* Walker = World->SpawnActor<ACataclysmImpCharacter>(
		ACataclysmImpCharacter::StaticClass(),
		Floor->EntranceWorld() + FVector(0.0, 0.0, ACataclysmImpCharacter::ImpCapsuleHalfHeight + 5.0), FRotator::ZeroRotator,
		Params);
	AAIController* WalkerBrain = Walker ? Cast<AAIController>(Walker->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: an Imp with a brain"), WalkerBrain))
	{
		return false;
	}
	const auto MoveIsAccepted = [WalkerBrain, Floor]()
	{
		FAIMoveRequest Request(Floor->ExitWorld());
		Request.SetUsePathfinding(true);
		bool bAccepted = WalkerBrain->MoveTo(Request) != EPathFollowingRequestResult::Failed;
		if (!bAccepted)
		{
			Request.SetUsePathfinding(false);
			bAccepted = WalkerBrain->MoveTo(Request) != EPathFollowingRequestResult::Failed;
		}
		WalkerBrain->StopMovement();
		return bAccepted;
	};
	const bool bMoveBefore = MoveIsAccepted();

	const int32 Changed = ACataclysmDungeonGameMode::CoverTheFloorWithNavigationBounds(World, *Floor, 1);
	Navigation->Tick(0.1f);
	UCataclysmLevelAuthoring::BuildNavigation(World);
	const FBox Covers = Volume->GetComponentsBoundingBox(true);
	const bool bEntranceAfter =
		Navigation->ProjectPointToNavigation(Floor->EntranceWorld(), Landed, CataclysmDungeonNavTest::CloseEnough);
	const bool bExitAfter = Navigation->ProjectPointToNavigation(Floor->ExitWorld(), Landed, CataclysmDungeonNavTest::CloseEnough);
	const bool bMoveAfter = MoveIsAccepted();

	AddInfo(FString::Printf(TEXT("POINT BOUNDS: the volume covered %s, the exit on the mesh %s; widened %d, it covers %s; "
								 "entrance %s, exit %s; a move to the exit accepted before %s, after %s"),
							*Size.ToCompactString(), bExitBefore ? TEXT("yes") : TEXT("no"), Changed,
							*Covers.GetSize().ToCompactString(), bEntranceAfter ? TEXT("yes") : TEXT("no"),
							bExitAfter ? TEXT("yes") : TEXT("no"), bMoveBefore ? TEXT("yes") : TEXT("no"),
							bMoveAfter ? TEXT("yes") : TEXT("no")));
	TestTrue(TEXT("CONTROL: the volume covered a point"), Size.X < 1.0 && Size.Y < 1.0);
	TestFalse(TEXT("CONTROL: and the exit had no mesh"), bExitBefore);
	TestEqual(TEXT("**the volume was widened**"), Changed, 1);
	TestTrue(TEXT("over the floor"), Covers.IsInsideOrOn(Floor->ExitWorld()) && Covers.IsInsideOrOn(Floor->EntranceWorld()));
	TestTrue(TEXT("**the entrance lands on the mesh**"), bEntranceAfter);
	TestTrue(TEXT("**and the exit**"), bExitAfter);
	TestFalse(TEXT("CONTROL: before, a move to the exit point was refused both ways, as a roam was in the packaged game"),
			  bMoveBefore);
	TestTrue(TEXT("**after, it is accepted**"), bMoveAfter);
	TestEqual(TEXT("a second call finds the floor covered and changes nothing"),
			  ACataclysmDungeonGameMode::CoverTheFloorWithNavigationBounds(World, *Floor, 1), 0);
	return true;
}
/**
 * FOLLOWERS BROUGHT TO A FLOOR'S ENTRANCE. Issue #3024, and the owner's report of 2026-12-02: "The minions that stop
 * moving when I enter a new floor are the ones in the corner, usually around 4-8 of them". Ruled by the coordinating
 * session on 2026-12-03: each follower gets a point of its own, on the floor, on the mesh and clear of every body.
 *
 * IN THIS FILE because only here does a floor have a navigation mesh over it. `ACataclysmDungeonGameMode::
 * PlaceFollowersAround` is what `BringFollowersTo` calls with the floor's entrance. Three of these tests call it
 * directly, saying explicitly whether the mesh is current; the fourth calls `BringFollowersTo` itself, on a floor
 * rebuilt in the same frame, which is what a floor change does. Each uses a floor whose entrance is moved to a room's
 * corner: the corner is where the owner's minions stopped.
 */
namespace CataclysmFollowerPlacementTest
{
	using namespace CataclysmDungeonNavTest;

	/** How many minions are brought down: the coordinating session's figure, more than the owner's usual army. */
	constexpr int32 Minions = 30;

	/** A floor cell with no floor to its -X and -Y side and floor to its +X, +Y and +X+Y: a room's corner. */
	FIntPoint RoomCorner(const FCataclysmFloorPlan& Plan)
	{
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (Plan.IsFloor(Cell) && Cell != Plan.Exit && !Plan.IsFloor(Cell - FIntPoint(1, 0))
				&& !Plan.IsFloor(Cell - FIntPoint(0, 1)) && Plan.IsFloor(Cell + FIntPoint(1, 0))
				&& Plan.IsFloor(Cell + FIntPoint(0, 1)) && Plan.IsFloor(Cell + FIntPoint(1, 1)))
			{
				return Cell;
			}
		}
		return FIntPoint(-1, -1);
	}

	/**
	 * What the floor's navigation mesh is when the followers are placed.
	 *
	 * `Built`: a mesh built over this floor, and `PlaceFollowersAround` is told it is current.
	 * `None`: no navigation system at all, and `PlaceFollowersAround` is told the mesh is not current.
	 * `StaleAfterARebuild`: a mesh built over a first floor, the floor actor then rebuilt from a second plan in the same
	 * frame, and the followers placed by `ACataclysmDungeonGameMode::BringFollowersTo`, as a floor change places them.
	 */
	enum class EMesh : uint8
	{
		Built,
		None,
		StaleAfterARebuild,
	};

	/**
	 * How many cells each way around the corner are rock on the first floor of `StaleAfterARebuild`. Four, so every
	 * point within `ACataclysmDungeonGameMode::FollowerSearchCm` (12 m, three cells) of the corner's middle lies where
	 * that floor had no ground and so its mesh has no polygon.
	 */
	constexpr int32 RockCellsAroundTheCorner = 4;

	/** How far off a point may be and still be on the mesh, for the stale-mesh set-up check: the game's own extent. */
	const FVector MeshExtent(40.0, 40.0, 250.0);

	/** A floor whose entrance is a room's corner, a player stood on it, and thirty Imps it summoned at the exit. */
	struct FBroughtDown
	{
		FNavigableFloor Setup;
		FIntPoint Corner = FIntPoint(-1, -1);
		ACataclysmPlayerCharacter* Player = nullptr;
		TArray<APawn*> Followers;
		int32 Moved = 0;

		/** `StaleAfterARebuild` only: the game mode whose `BringFollowersTo` placed them, its tick off. */
		ACataclysmDungeonGameMode* Mode = nullptr;

		/** `StaleAfterARebuild` only: what the navigation system answered straight after the floor was rebuilt. */
		bool bBuildInProgressAfterTheRebuild = false;
		bool bDirtyAreasQueuedAfterTheRebuild = false;
		int32 DirtyAreasAfterTheRebuild = 0;
		bool bMeshAtTheNewEntranceAfterTheRebuild = false;
	};

	/** The same floor with no navigation system at all, so nothing is asked of a mesh. */
	FNavigableFloor BuildWithNoMesh(TFunctionRef<void(FCataclysmFloorPlan&)> ChangeThePlan)
	{
		FNavigableFloor Out;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		Out.Floor = Out.World ? Out.World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator)
							  : nullptr;
		if (!Out.Floor)
		{
			Out.Trouble = TEXT("no test world or no floor actor");
			return Out;
		}
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = 3;
		Request.FloorNumber = 1;
		Request.Layout = ECataclysmFloorLayout::Halls;
		FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);
		ChangeThePlan(Plan);
		if (!Out.Floor->Build(Plan))
		{
			Out.Trouble = TEXT("the floor did not build");
		}
		return Out;
	}

	bool BringThirtyDown(FAutomationTestBase& Test, FBroughtDown& Out, const EMesh Mesh = EMesh::Built)
	{
		FIntPoint Corner(-1, -1);
		FCataclysmFloorPlan Rebuilt;
		const auto ToTheCorner = [&Corner, &Rebuilt, Mesh](FCataclysmFloorPlan& Plan)
		{
			Corner = RoomCorner(Plan);
			if (Corner.X < 0)
			{
				return;
			}
			Plan.Entrance = Corner;
			if (Mesh != EMesh::StaleAfterARebuild)
			{
				return;
			}
			// THE SECOND FLOOR IS THIS PLAN; THE FIRST IS IT WITH ROCK AROUND THE CORNER, so the mesh built over the first
			// has no polygon anywhere near the second's entrance.
			Rebuilt = Plan;
			for (int32 Y = -RockCellsAroundTheCorner; Y <= RockCellsAroundTheCorner; ++Y)
			{
				for (int32 X = -RockCellsAroundTheCorner; X <= RockCellsAroundTheCorner; ++X)
				{
					const int32 Index = Plan.IndexOf(Corner + FIntPoint(X, Y));
					if (Index != INDEX_NONE)
					{
						Plan.Cells[Index] = ECataclysmFloorCell::Solid;
					}
				}
			}
			// AND THE FIRST FLOOR'S OWN ENTRANCE AND EXIT ON FLOOR, the first and the last floor cell it has.
			for (int32 Index = 0; Index < Plan.Cells.Num() && !Plan.IsFloor(Plan.Entrance); ++Index)
			{
				Plan.Entrance = Plan.CellAt(Index);
			}
			for (int32 Index = Plan.Cells.Num() - 1; Index >= 0 && !Plan.IsFloor(Plan.Exit); --Index)
			{
				Plan.Exit = Plan.CellAt(Index);
			}
		};
		Out.Setup = Mesh == EMesh::None ? BuildWithNoMesh(ToTheCorner) : Build(3, ECataclysmFloorLayout::Halls, ToTheCorner);
		Out.Corner = Corner;
		const bool bReady = Mesh != EMesh::None ? Out.Setup.IsReady()
												: Out.Setup.World && Out.Setup.Floor && Out.Setup.Trouble.IsEmpty();
		if (!Test.TestTrue(*FString::Printf(TEXT("set-up: the floor: %s"), *Out.Setup.Trouble), bReady)
			|| !Test.TestTrue(TEXT("set-up: its entrance is a room's corner"), Corner.X >= 0)
			|| !Test.TestTrue(TEXT("set-up: a navigation system exactly when one was asked for"),
							  (FNavigationSystem::GetCurrent<UNavigationSystemV1>(Out.Setup.World) != nullptr)
								  == (Mesh != EMesh::None)))
		{
			return false;
		}

		if (Mesh == EMesh::StaleAfterARebuild)
		{
			UNavigationSystemV1* Navigation = Out.Setup.Navigation;
			const FVector NewEntrance = Out.Setup.Floor->WorldOfCell(Corner);
			FNavLocation Landed;
			// THE CHECK THAT MAKES THIS TEST ABLE TO TELL A STALE MESH FROM A CURRENT ONE.
			if (!Test.TestFalse(TEXT("set-up: the mesh built over the first floor does not reach the second's entrance"),
								Navigation->ProjectPointToNavigation(NewEntrance, Landed, MeshExtent))
				|| !Test.TestTrue(TEXT("set-up: the floor actor is rebuilt from the second plan"),
								  Out.Setup.Floor->Build(Rebuilt)))
			{
				return false;
			}
			// WHAT THE NAVIGATION SYSTEM ANSWERS IN THE FRAME OF THE REBUILD, before anything ticks. Printed, not asserted.
			Out.bBuildInProgressAfterTheRebuild = Navigation->IsNavigationBuildInProgress();
			Out.bDirtyAreasQueuedAfterTheRebuild = Navigation->HasDirtyAreasQueued();
			Out.DirtyAreasAfterTheRebuild = Navigation->GetNumDirtyAreas();
			Out.bMeshAtTheNewEntranceAfterTheRebuild = Navigation->ProjectPointToNavigation(NewEntrance, Landed, MeshExtent);
			// AND THE BUILD HELD until the followers stand, so no tick in between can bring the mesh up to date.
			Navigation->AddNavigationBuildLock(ENavigationBuildLock::Custom);
		}

		const FVector Entrance = Out.Setup.Floor->EntranceWorld();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Out.Player = Out.Setup.World->SpawnActor<ACataclysmPlayerCharacter>(
			ACataclysmPlayerCharacter::StaticClass(), Entrance, FRotator::ZeroRotator, Params);
		const UCapsuleComponent* PlayerCapsule = Out.Player ? Out.Player->GetCapsuleComponent() : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: a player"), PlayerCapsule))
		{
			return false;
		}
		// STOOD ON THE ENTRANCE AS `PlaceAtEntrance` STANDS IT: raised by its own half height.
		Out.Player->SetActorLocation(Entrance + FVector(0.0, 0.0, PlayerCapsule->GetScaledCapsuleHalfHeight() + 2.0));

		// SUMMONED AT THE EXIT, WHERE NOTHING ELSE STANDS, the way a floor change finds them wherever the last floor left
		// them. They are moved before anything ticks.
		const FVector Exit = Out.Setup.Floor->ExitWorld() + FVector(0.0, 0.0, 100.0);
		for (int32 Index = 0; Index < Minions; ++Index)
		{
			ACataclysmMinion::Spawn(Out.Player, Exit, /*Lifetime=*/600.0f, /*bBurns=*/false, TEXT("Imp"));
		}
		for (AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Out.Player))
		{
			if (APawn* Body = Cast<APawn>(Follower))
			{
				Out.Followers.Add(Body);
			}
		}
		if (!Test.TestEqual(TEXT("set-up: the player commands thirty Imps"), Out.Followers.Num(), Minions))
		{
			return false;
		}

		if (Mesh != EMesh::StaleAfterARebuild)
		{
			Out.Moved = ACataclysmDungeonGameMode::PlaceFollowersAround(Out.Setup.World, *Out.Setup.Floor, Entrance,
																		 Out.Player, Out.Followers,
																		 /*bMeshIsCurrent=*/Mesh == EMesh::Built);
			return true;
		}

		// THE GAME'S OWN CALL, so what `BringFollowersTo` tells `PlaceFollowersAround` is what this test reads. Its tick
		// is off: no wave, floor rule or clear time of a game mode with no dungeon runs here.
		Out.Mode = Out.Setup.World->SpawnActor<ACataclysmDungeonGameMode>();
		if (!Test.TestNotNull(TEXT("set-up: a dungeon game mode"), Out.Mode))
		{
			return false;
		}
		Out.Mode->SetActorTickEnabled(false);
		Out.Mode->CurrentFloor = Out.Setup.Floor;
		Out.Moved = Out.Mode->BringFollowersTo(Out.Player);
		return true;
	}

	/** A follower's capsule radius, or 0. */
	float RadiusOf(const APawn* Body)
	{
		const UCapsuleComponent* Capsule = Body ? Body->FindComponentByClass<UCapsuleComponent>() : nullptr;
		return Capsule ? Capsule->GetScaledCapsuleRadius() : 0.0f;
	}

	/**
	 * How many pairs of the followers and the player overlap, flat: two capsules overlap when their middles are nearer
	 * than their radii summed. Half a centimetre is allowed for the arithmetic. `NearestGapCm` is the smallest gap.
	 */
	int32 OverlappingPairs(const FBroughtDown& Down, double& NearestGapCm)
	{
		TArray<const APawn*> Bodies;
		for (const APawn* Body : Down.Followers)
		{
			Bodies.Add(Body);
		}
		Bodies.Add(Down.Player);
		int32 Overlapping = 0;
		NearestGapCm = 1.0e9;
		for (int32 A = 0; A < Bodies.Num(); ++A)
		{
			for (int32 B = A + 1; B < Bodies.Num(); ++B)
			{
				const double Gap = FVector::Dist2D(Bodies[A]->GetActorLocation(), Bodies[B]->GetActorLocation())
					- RadiusOf(Bodies[A]) - RadiusOf(Bodies[B]);
				NearestGapCm = FMath::Min(NearestGapCm, Gap);
				Overlapping += Gap < -0.5 ? 1 : 0;
			}
		}
		return Overlapping;
	}

	/** One frame of the world's whole tick, in seconds. */
	constexpr float FollowFrameSeconds = 1.0f / 30.0f;

	/** How far the player walks, how near every minion must come, and how soon after the player stops. */
	constexpr double WalkCm = 2500.0;
	constexpr double WithinCm = 1000.0;
	constexpr float CatchUpSeconds = 8.0f;

	/**
	 * How long the minions are given after the walk when the mesh was stale at the floor change. A generous cap, the
	 * coordinating session's word: the mesh is rebuilt while they follow and this test asserts nothing about when.
	 */
	constexpr float CatchUpOnAStaleMeshSeconds = 30.0f;

	/** One frame of the whole world. `GFrameCounter` first, as `Cataclysm.Pause.` ticks it: the timer manager does
	 *  nothing twice in a frame. */
	void TickTheWorld(UWorld* World)
	{
		++GFrameCounter;
		World->Tick(LEVELTICK_All, FollowFrameSeconds);
	}

	/**
	 * Moves the player along `Points` at its own walking speed, `WalkCm` at most, one world frame per step, and answers
	 * how far it walked. `Points[0]` is where it starts. `EachFrame` runs after every frame.
	 */
	double WalkThePlayer(const FBroughtDown& Down, const TArray<FVector>& Points, int32& Frames,
						 TFunctionRef<void()> EachFrame)
	{
		const UCharacterMovementComponent* PlayerMovement = Down.Player->GetCharacterMovement();
		const double StepCm = (PlayerMovement ? PlayerMovement->MaxWalkSpeed : 400.0f) * FollowFrameSeconds;
		double WalkedCm = 0.0;
		int32 Leg = 1;
		Frames = 0;
		while (WalkedCm < WalkCm && Leg < Points.Num())
		{
			double Left = FMath::Min(StepCm, WalkCm - WalkedCm);
			FVector At = Down.Player->GetActorLocation();
			while (Left > 0.0 && Leg < Points.Num())
			{
				const double ToCorner = FVector::Dist2D(At, Points[Leg]);
				if (ToCorner <= Left)
				{
					At = Points[Leg++];
					Left -= ToCorner;
					WalkedCm += ToCorner;
				}
				else
				{
					At += (Points[Leg] - At).GetSafeNormal2D() * Left;
					WalkedCm += Left;
					Left = 0.0;
				}
			}
			Down.Player->SetActorLocation(At);
			TickTheWorld(Down.Setup.World);
			EachFrame();
			++Frames;
		}
		return WalkedCm;
	}

	/** How many followers are within `WithinCm` of the player, flat. */
	int32 FollowersWithin(const FBroughtDown& Down)
	{
		int32 Within = 0;
		for (const APawn* Body : Down.Followers)
		{
			Within += IsValid(Body) && FVector::Dist2D(Body->GetActorLocation(), Down.Player->GetActorLocation())
				<= WithinCm ? 1 : 0;
		}
		return Within;
	}

	/**
	 * Ticks the world until every follower is within `WithinCm` or `MostSeconds` have gone, and answers how many are.
	 * `WaitFrames` is how many frames were ticked. `EachFrame` runs after every frame.
	 */
	int32 WaitForTheFollowers(const FBroughtDown& Down, const float MostSeconds, int32& WaitFrames,
							  TFunctionRef<void()> EachFrame)
	{
		const int32 MostFrames = FMath::CeilToInt(MostSeconds / FollowFrameSeconds);
		int32 Within = 0;
		for (WaitFrames = 0; WaitFrames <= MostFrames; ++WaitFrames)
		{
			Within = FollowersWithin(Down);
			if (Within == Minions)
			{
				break;
			}
			TickTheWorld(Down.Setup.World);
			EachFrame();
		}
		return Within;
	}

	/** Each follower further than `WithinCm` from the player: its name, where it is and how far. */
	FString Stragglers(const FBroughtDown& Down)
	{
		FString Out;
		for (const APawn* Body : Down.Followers)
		{
			const double Cm = IsValid(Body) ? FVector::Dist2D(Body->GetActorLocation(), Down.Player->GetActorLocation())
											: 0.0;
			if (IsValid(Body) && Cm > WithinCm)
			{
				Out += FString::Printf(TEXT(" %s at %s, %.1f m;"), *Body->GetName(),
									   *Body->GetActorLocation().ToCompactString(), Cm / 100.0);
			}
		}
		return Out.IsEmpty() ? FString(TEXT(" none behind")) : Out;
	}

	/**
	 * The floor cells from `From` to `To`, each step to a side neighbour, by breadth-first search; their middles at
	 * height `Z`. Empty when `To` cannot be reached. Asks nothing of a navigation mesh.
	 */
	TArray<FVector> CellRoute(const ACataclysmDungeonFloor& Floor, const FIntPoint From, const FIntPoint To, const double Z)
	{
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		TArray<int32> CameFrom;
		CameFrom.Init(INDEX_NONE, Plan.Cells.Num());
		TArray<FIntPoint> Queue;
		Queue.Add(From);
		CameFrom[Plan.IndexOf(From)] = Plan.IndexOf(From);
		for (int32 Head = 0; Head < Queue.Num() && Queue[Head] != To; ++Head)
		{
			for (const FIntPoint Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				const FIntPoint Next = Queue[Head] + Step;
				if (Plan.IsFloor(Next) && CameFrom[Plan.IndexOf(Next)] == INDEX_NONE)
				{
					CameFrom[Plan.IndexOf(Next)] = Plan.IndexOf(Queue[Head]);
					Queue.Add(Next);
				}
			}
		}
		TArray<FVector> Points;
		if (!Plan.IsFloor(To) || CameFrom[Plan.IndexOf(To)] == INDEX_NONE)
		{
			return Points;
		}
		for (int32 Index = Plan.IndexOf(To);; Index = CameFrom[Index])
		{
			const FVector Middle = Floor.WorldOfCell(Plan.CellAt(Index));
			Points.Insert(FVector(Middle.X, Middle.Y, Z), 0);
			if (Index == Plan.IndexOf(From))
			{
				break;
			}
		}
		return Points;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFollowersStandApartTest,
	"Cataclysm.FollowerPlacement.ThirtyMinionsBroughtToACornerEntranceEachStandApartOnTheMesh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Thirty Imps brought to an entrance in a room's corner each stand on a point of their own: no two capsules overlap,
 * none overlaps the player's, every one stands on a floor cell, and every one stands on the navigation mesh. Until
 * issue #3024 they went four to a point, eight points on a 1.5 m ring, their capsules' middles coincident. The mesh is
 * built over this floor and `PlaceFollowersAround` is told it is current. Prints "FOLLOWERS PLACED".
 */
bool FCataclysmFollowersStandApartTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFollowerPlacementTest;

	FBroughtDown Down;
	ON_SCOPE_EXIT { TearDown(Down.Setup); };
	if (!BringThirtyDown(*this, Down, EMesh::Built))
	{
		return false;
	}

	TestEqual(TEXT("every one of the thirty was moved"), Down.Moved, Minions);

	double NearestGapCm = 0.0;
	const int32 Overlapping = OverlappingPairs(Down, NearestGapCm);

	int32 OnFloor = 0;
	int32 OnMesh = 0;
	double FarthestCm = 0.0;
	const FVector Entrance = Down.Setup.Floor->EntranceWorld();
	for (const APawn* Body : Down.Followers)
	{
		const FVector At = Body->GetActorLocation();
		OnFloor += Down.Setup.Floor->GetPlan().IsFloor(Down.Setup.Floor->CellOfWorld(At)) ? 1 : 0;
		FNavLocation Landed;
		OnMesh += Down.Setup.Navigation->ProjectPointToNavigation(At, Landed, FVector(10.0, 10.0, 250.0)) ? 1 : 0;
		FarthestCm = FMath::Max(FarthestCm, FVector::Dist2D(At, Entrance));
	}

	AddInfo(FString::Printf(TEXT("FOLLOWERS PLACED: entrance cell %s; %d moved; %d overlapping pair(s), nearest gap "
								 "%.1f cm; %d on a floor cell, %d on the mesh; farthest %.1f m from the entrance"),
							*Down.Corner.ToString(), Down.Moved, Overlapping, NearestGapCm, OnFloor, OnMesh,
							FarthestCm / 100.0));
	TestEqual(TEXT("**no two capsules overlap, the player's included**"), Overlapping, 0);
	TestEqual(TEXT("**every follower stands on the navigation mesh**"), OnMesh, Minions);
	TestEqual(TEXT("every follower stands on a floor cell"), OnFloor, Minions);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFollowersStandApartWithNoMeshTest,
	"Cataclysm.FollowerPlacement.ThirtyMinionsBroughtToACornerEntranceWithNoMeshEachStandApartOnTheFloorClearOfWalls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The same corner entrance and thirty Imps as the test above, on a floor with no navigation system, and
 * `PlaceFollowersAround` told the mesh is not current: no two capsules overlap, the player's included; every Imp stands
 * on a floor cell; and no Imp's capsule touches world geometry, read with every pawn left out of the query. Asked for by
 * the coordinating session on 2026-12-03. Prints "FOLLOWERS PLACED, NO MESH".
 */
bool FCataclysmFollowersStandApartWithNoMeshTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFollowerPlacementTest;

	FBroughtDown Down;
	ON_SCOPE_EXIT { TearDown(Down.Setup); };
	if (!BringThirtyDown(*this, Down, EMesh::None))
	{
		return false;
	}

	TestEqual(TEXT("every one of the thirty was moved"), Down.Moved, Minions);

	double NearestGapCm = 0.0;
	const int32 Overlapping = OverlappingPairs(Down, NearestGapCm);

	// THE WALLS, AND NOTHING ELSE: a query for world-static objects only, with each Imp's own capsule.
	int32 OnFloor = 0;
	int32 ClearOfWalls = 0;
	for (const APawn* Body : Down.Followers)
	{
		const FVector At = Body->GetActorLocation();
		OnFloor += Down.Setup.Floor->GetPlan().IsFloor(Down.Setup.Floor->CellOfWorld(At)) ? 1 : 0;
		const UCapsuleComponent* Capsule = Body->FindComponentByClass<UCapsuleComponent>();
		const bool bTouches = Capsule
			&& Down.Setup.World->OverlapAnyTestByObjectType(
				At, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
				FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight()),
				FCollisionQueryParams(SCENE_QUERY_STAT(CataclysmFollowerWallTest), false, Body));
		ClearOfWalls += Capsule && !bTouches ? 1 : 0;
	}

	AddInfo(FString::Printf(TEXT("FOLLOWERS PLACED, NO MESH: entrance cell %s; %d moved; %d overlapping pair(s), "
								 "nearest gap %.1f cm; %d on a floor cell, %d clear of walls"),
							*Down.Corner.ToString(), Down.Moved, Overlapping, NearestGapCm, OnFloor, ClearOfWalls));
	TestEqual(TEXT("**no two capsules overlap, the player's included**"), Overlapping, 0);
	TestEqual(TEXT("**every follower stands on a floor cell**"), OnFloor, Minions);
	TestEqual(TEXT("**every follower's capsule is clear of the walls**"), ClearOfWalls, Minions);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFollowersCatchUpTest,
	"Cataclysm.FollowerPlacement.ThirtyMinionsFromACornerEntranceAreAllWithinTenMetresEightSecondsAfterA25MetreWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's minions stopped after a floor change. Thirty Imps are brought to an entrance in a room's corner, then the
 * world is ticked whole -- brains, path following, the crowd and movement together -- while the player walks 25 m
 * along the mesh's path towards the exit at its own walking speed. Within eight seconds of the player stopping, every
 * Imp is within 10 m of it. Prints "FOLLOWERS WALK", naming any Imp that was not.
 *
 * THE PLAYER IS MOVED, NOT DRIVEN: it is put along the path each frame at its own walking speed, so its walk does not
 * depend on a player controller the test world does not have. The minions are driven by their own brains.
 */
bool FCataclysmFollowersCatchUpTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFollowerPlacementTest;

	FBroughtDown Down;
	ON_SCOPE_EXIT { TearDown(Down.Setup); };
	if (!BringThirtyDown(*this, Down, EMesh::Built)
		|| !TestEqual(TEXT("set-up: all thirty were moved"), Down.Moved, Minions))
	{
		return false;
	}

	// THE WALK: THE MESH'S PATH FROM THE ENTRANCE TOWARDS THE EXIT, its first 25 m.
	const FVector Entrance = Down.Setup.Floor->EntranceWorld();
	FPathFindingQuery Query(nullptr, *Down.Setup.NavData, Entrance, Down.Setup.Floor->ExitWorld());
	const FPathFindingResult Path = Down.Setup.Navigation->FindPathSync(Query);
	if (!TestTrue(TEXT("set-up: a path from the entrance towards the exit at least 25 m long"),
				  Path.IsSuccessful() && Path.Path.IsValid() && Path.Path->GetLength() >= WalkCm))
	{
		return false;
	}
	TArray<FVector> Points;
	for (const FNavPathPoint& Point : Path.Path->GetPathPoints())
	{
		Points.Add(FVector(Point.Location.X, Point.Location.Y, Down.Player->GetActorLocation().Z));
	}

	int32 WalkFrames = 0;
	const double WalkedCm = WalkThePlayer(Down, Points, WalkFrames, [] {});

	// AND THEN THE WAIT, until every Imp is within 10 m or eight seconds have gone.
	int32 WaitFrames = 0;
	const int32 Within = WaitForTheFollowers(Down, CatchUpSeconds, WaitFrames, [] {});

	AddInfo(FString::Printf(TEXT("FOLLOWERS WALK: the player walked %.1f m in %d frames; %d of %d within %.0f m after "
								 "%.2f s of waiting;%s"),
							WalkedCm / 100.0, WalkFrames, Within, Minions, WithinCm / 100.0,
							WaitFrames * FollowFrameSeconds, *Stragglers(Down)));
	TestTrue(TEXT("set-up: the player walked the whole 25 m"), WalkedCm >= WalkCm - 1.0);
	TestEqual(TEXT("**every Imp is within 10 m of the player within eight seconds of its stopping**"), Within,
			  Minions);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFollowersOnAStaleMeshTest,
	"Cataclysm.FollowerPlacement.ThirtyMinionsBroughtDownByTheGameModeAsTheFloorIsRebuiltStandApartNearTheEntranceAndFollow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WHAT A FLOOR CHANGE DOES, as far as a test world can do it. A mesh is built over a first floor that is rock for four
 * cells each way around a room's corner. The floor actor is then rebuilt, in the same frame, from the plan with ground
 * there and its entrance in that corner, and `ACataclysmDungeonGameMode::BringFollowersTo` -- the game's own call --
 * brings thirty Imps to it, with the navigation build held by a lock until they stand. So the mesh at that moment still
 * answers for the first floor, and has no polygon within 12 m of the entrance.
 *
 * Asserted: every Imp is moved; no two capsules overlap, the player's included; none is stood on the entrance, which is
 * where a follower goes only when no free point was found; every one stands on a floor cell within
 * `ACataclysmDungeonGameMode::FollowerSearchCm` (12 m) of the entrance; and, once the lock is let go with a rebuild and
 * the player has walked 25 m along the floor's cells, every Imp is within 10 m of it within 30 s of its stopping.
 *
 * PRINTED, NOT ASSERTED: what the navigation system answered straight after the rebuild -- `IsNavigationBuildInProgress`,
 * `HasDirtyAreasQueued`, `GetNumDirtyAreas` and whether the mesh reached the new entrance -- and when, if at all, the
 * rebuild was seen finished. Ruled by the coordinating session on 2026-12-03, issue #3024. Prints "FOLLOWERS STALE MESH".
 *
 * MEANT TO GUARD `BringFollowersTo` telling `PlaceFollowersAround` the mesh is not current. Told it is, the mesh is
 * asked and should reject every point within 12 m, so the Imps would be placed further out. A prediction until a
 * guard proof has run.
 */
bool FCataclysmFollowersOnAStaleMeshTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFollowerPlacementTest;

	FBroughtDown Down;
	ON_SCOPE_EXIT { TearDown(Down.Setup); };
	if (!BringThirtyDown(*this, Down, EMesh::StaleAfterARebuild))
	{
		return false;
	}
	UNavigationSystemV1* Navigation = Down.Setup.Navigation;

	double NearestGapCm = 0.0;
	const int32 Overlapping = OverlappingPairs(Down, NearestGapCm);
	int32 OnTheEntrance = 0;
	int32 OnFloor = 0;
	int32 WithinTheSearch = 0;
	double FarthestCm = 0.0;
	const FVector Entrance = Down.Setup.Floor->EntranceWorld();
	for (const APawn* Body : Down.Followers)
	{
		const FVector At = Body->GetActorLocation();
		const double FromCm = FVector::Dist2D(At, Entrance);
		OnTheEntrance += FromCm < 1.0 ? 1 : 0;
		OnFloor += Down.Setup.Floor->GetPlan().IsFloor(Down.Setup.Floor->CellOfWorld(At)) ? 1 : 0;
		WithinTheSearch += FromCm <= ACataclysmDungeonGameMode::FollowerSearchCm ? 1 : 0;
		FarthestCm = FMath::Max(FarthestCm, FromCm);
	}

	// THE LOCK LET GO WITH A REBUILD, as the floor change's own build is never held: the mesh is rebuilt while they walk.
	Navigation->RemoveNavigationBuildLock(ENavigationBuildLock::Custom,
										  UNavigationSystemV1::ELockRemovalRebuildAction::Rebuild);

	// THE WALK: ALONG THE FLOOR'S CELLS FROM THE ENTRANCE TOWARDS THE EXIT, its first 25 m. Not the mesh's path, which
	// does not reach the entrance until the rebuild is done.
	const TArray<FVector> Points = CellRoute(*Down.Setup.Floor, Down.Setup.Floor->GetPlan().Entrance,
											 Down.Setup.Floor->GetPlan().Exit, Down.Player->GetActorLocation().Z);
	double RouteCm = 0.0;
	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		RouteCm += FVector::Dist2D(Points[Index - 1], Points[Index]);
	}

	// WHEN THE REBUILD IS SEEN FINISHED, for the print only.
	int32 Frames = 0;
	int32 FinishedOnFrame = INDEX_NONE;
	const auto Watch = [&Frames, &FinishedOnFrame, Navigation]()
	{
		++Frames;
		if (FinishedOnFrame == INDEX_NONE && !Navigation->IsNavigationBuildInProgress()
			&& !Navigation->HasDirtyAreasQueued())
		{
			FinishedOnFrame = Frames;
		}
	};
	int32 WalkFrames = 0;
	int32 WaitFrames = 0;
	double WalkedCm = 0.0;
	int32 Within = 0;
	const bool bRoute = RouteCm >= WalkCm;
	if (bRoute)
	{
		WalkedCm = WalkThePlayer(Down, Points, WalkFrames, Watch);
		Within = WaitForTheFollowers(Down, CatchUpOnAStaleMeshSeconds, WaitFrames, Watch);
	}

	FNavLocation Landed;
	const bool bMeshAtTheEntranceAtTheEnd = Navigation->ProjectPointToNavigation(Entrance, Landed, MeshExtent);
	const auto YesNo = [](const bool bYes) { return bYes ? TEXT("yes") : TEXT("no"); };
	AddInfo(FString::Printf(
		TEXT("FOLLOWERS STALE MESH: straight after the rebuild IsNavigationBuildInProgress %s, HasDirtyAreasQueued %s, "
			 "%d dirty area(s), the mesh reaches the new entrance %s; entrance cell %s; %d moved; %d overlapping pair(s), "
			 "nearest gap %.1f cm; %d on the entrance, %d on a floor cell, %d within %.0f m, farthest %.1f m; the player "
			 "walked %.1f m in %d frames; %d of %d within %.0f m after %.2f s of waiting;%s; the rebuild seen finished %s; "
			 "the mesh reaches the entrance at the end %s"),
		YesNo(Down.bBuildInProgressAfterTheRebuild), YesNo(Down.bDirtyAreasQueuedAfterTheRebuild),
		Down.DirtyAreasAfterTheRebuild, YesNo(Down.bMeshAtTheNewEntranceAfterTheRebuild), *Down.Corner.ToString(),
		Down.Moved, Overlapping, NearestGapCm, OnTheEntrance, OnFloor, WithinTheSearch,
		ACataclysmDungeonGameMode::FollowerSearchCm / 100.0f, FarthestCm / 100.0, WalkedCm / 100.0, WalkFrames, Within,
		Minions, WithinCm / 100.0, WaitFrames * FollowFrameSeconds, *Stragglers(Down),
		FinishedOnFrame == INDEX_NONE ? TEXT("never")
									  : *FString::Printf(TEXT("after %.2f s"), FinishedOnFrame * FollowFrameSeconds),
		YesNo(bMeshAtTheEntranceAtTheEnd)));

	TestEqual(TEXT("every one of the thirty was moved"), Down.Moved, Minions);
	TestEqual(TEXT("**no two capsules overlap, the player's included**"), Overlapping, 0);
	TestEqual(TEXT("**none is stood on the entrance, where only a follower with no free point goes**"), OnTheEntrance,
			  0);
	TestEqual(TEXT("every follower stands on a floor cell"), OnFloor, Minions);
	TestEqual(TEXT("**every follower stands within 12 m of the entrance**"), WithinTheSearch, Minions);
	if (TestTrue(TEXT("set-up: a route along the floor's cells from the entrance towards the exit at least 25 m long"),
				 bRoute))
	{
		TestTrue(TEXT("set-up: the player walked the whole 25 m"), WalkedCm >= WalkCm - 1.0);
		TestEqual(TEXT("**every Imp is within 10 m of the player within 30 s of its stopping**"), Within, Minions);
	}
	return true;
}

namespace CataclysmBoundsCollisionTest
{
	/** What a bounds volume's brush covers, and what its collision covers, both in the brush's own space. */
	struct FBrushAndCollision
	{
		FVector BrushExtent = FVector::ZeroVector;
		FVector CollisionExtent = FVector::ZeroVector;
		int32 CollisionElements = 0;
	};

	/**
	 * READ IN THE BRUSH'S OWN SPACE, NOT THE WORLD'S, so a volume in a level that was loaded and never initialised -- whose
	 * components are not registered and whose world bounds are not computed -- reads the same as one in a running world.
	 * The brush from its polygons, as the editor sizes it; the collision from `BrushBodySetup`, as a packaged game does
	 * (`UBrushComponent::CalcBounds`).
	 */
	FBrushAndCollision Read(const ANavMeshBoundsVolume& Volume)
	{
		FBrushAndCollision Out;
		if (Volume.Brush && Volume.Brush->Polys)
		{
			FBox Polygons(ForceInit);
			for (const FPoly& Poly : Volume.Brush->Polys->Element)
			{
				for (const FVector3f& Vertex : Poly.Vertices)
				{
					Polygons += FVector(Vertex);
				}
			}
			Out.BrushExtent = Polygons.IsValid ? Polygons.GetExtent() : FVector::ZeroVector;
		}
		const UBrushComponent* Brush = Volume.GetBrushComponent();
		const UBodySetup* Collision = Brush ? Brush->BrushBodySetup.Get() : nullptr;
		Out.CollisionElements = Collision ? Collision->AggGeom.GetElementCount() : 0;
		if (Out.CollisionElements > 0)
		{
			Out.CollisionExtent = Collision->AggGeom.CalcAABB(FTransform::Identity).GetExtent();
		}
		return Out;
	}

	bool Matches(const FVector& A, const FVector& B)
	{
		return A.Equals(B, /*Tolerance=*/1.0);
	}

	/**
	 * A SAVED LEVEL'S ONE BOUNDS VOLUME CARRIES COLLISION THE SIZE OF ITS BRUSH. The level is loaded, not opened or played.
	 * Shared by `L_Dungeon`'s test (issue #3053) and `L_Sandbox`'s (issue #3069), whose assertions are word for word the
	 * same, so a failure names the same line in either. Prints "<Label>: the brush ..., the collision ... in N element(s)".
	 */
	bool CheckSavedLevel(FAutomationTestBase& Test, const TCHAR* LevelObjectPath, const TCHAR* Label)
	{
		const UWorld* Level = LoadObject<UWorld>(nullptr, LevelObjectPath);
		if (!Test.TestNotNull(FString::Printf(TEXT("set-up: %s loads"), LevelObjectPath), Level)
			|| !Test.TestNotNull(TEXT("set-up: with a level"), Level->PersistentLevel.Get()))
		{
			return false;
		}
		TArray<const ANavMeshBoundsVolume*> Volumes;
		for (const AActor* Actor : Level->PersistentLevel->Actors)
		{
			if (const ANavMeshBoundsVolume* Volume = Cast<ANavMeshBoundsVolume>(Actor))
			{
				Volumes.Add(Volume);
			}
		}
		if (!Test.TestEqual(TEXT("set-up: the level holds one bounds volume"), Volumes.Num(), 1))
		{
			return false;
		}
		const FBrushAndCollision Measured = Read(*Volumes[0]);

		Test.AddInfo(FString::Printf(TEXT("%s: the brush %s, the collision %s in %d element(s)"), Label,
									 *Measured.BrushExtent.ToCompactString(), *Measured.CollisionExtent.ToCompactString(),
									 Measured.CollisionElements));
		Test.TestTrue(TEXT("CONTROL: the brush covers more than a point"),
					  Measured.BrushExtent.X > 1000.0 && Measured.BrushExtent.Y > 1000.0);
		Test.TestTrue(TEXT("**the volume has collision**"), Measured.CollisionElements > 0);
		Test.TestTrue(TEXT("**the collision is the brush's size, so a packaged game sizes the mesh as the editor does**"),
					  Matches(Measured.CollisionExtent, Measured.BrushExtent));
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuthoredBoundsCollisionTest,
	"Cataclysm.DungeonFloor.AnAuthoredBoundsVolumeCarriesCollisionTheSizeOfItsBrush",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #3053. `UCataclysmLevelAuthoring::AddNavMeshBounds` builds the volume's brush collision as well as its polygons,
 * so a packaged game, which sizes the volume by the collision, sizes it as the editor does. Prints "AUTHORED BOUNDS".
 */
bool FCataclysmAuthoredBoundsCollisionTest::RunTest(const FString& Parameters)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FVector Size(4000.0, 3000.0, 1600.0);
	ANavMeshBoundsVolume* Volume = UCataclysmLevelAuthoring::AddNavMeshBounds(World, FVector(500.0, -300.0, 200.0), Size);
	if (!TestNotNull(TEXT("set-up: the volume was built"), Volume))
	{
		return false;
	}
	const CataclysmBoundsCollisionTest::FBrushAndCollision Measured = CataclysmBoundsCollisionTest::Read(*Volume);
	const FVector Reported = UCataclysmLevelAuthoring::GetVolumeCollisionExtent(Volume);

	AddInfo(FString::Printf(TEXT("AUTHORED BOUNDS: the brush %s, the collision %s in %d element(s); reported %s"),
							*Measured.BrushExtent.ToCompactString(), *Measured.CollisionExtent.ToCompactString(),
							Measured.CollisionElements, *Reported.ToCompactString()));
	TestTrue(TEXT("CONTROL: the brush is the size asked for"), CataclysmBoundsCollisionTest::Matches(Measured.BrushExtent, Size * 0.5));
	TestTrue(TEXT("**the brush has collision**"), Measured.CollisionElements > 0);
	TestTrue(TEXT("**the collision is the brush's size**"),
			 CataclysmBoundsCollisionTest::Matches(Measured.CollisionExtent, Measured.BrushExtent));
	TestTrue(TEXT("and GetVolumeCollisionExtent, which the map's generator checks, reports it"),
			 CataclysmBoundsCollisionTest::Matches(Reported, Size * 0.5));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDungeonLevelBoundsCollisionTest,
	"Cataclysm.DungeonFloor.TheDungeonLevelsBoundsVolumeCarriesCollisionTheSizeOfItsBrush",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #3053, on the saved asset: `L_Dungeon`'s bounds volume carries collision the size of its brush. Before the level
 * was regenerated with collision this failed: the volume had none, and a packaged game sized its navigation mesh for 3
 * tiles. The level is loaded, not opened or played. Prints "DUNGEON LEVEL BOUNDS".
 */
bool FCataclysmDungeonLevelBoundsCollisionTest::RunTest(const FString& Parameters)
{
	return CataclysmBoundsCollisionTest::CheckSavedLevel(*this, TEXT("/Game/Maps/L_Dungeon.L_Dungeon"),
														 TEXT("DUNGEON LEVEL BOUNDS"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSandboxLevelBoundsCollisionTest,
	"Cataclysm.DungeonFloor.TheSandboxLevelsBoundsVolumeCarriesCollisionTheSizeOfItsBrush",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #3069, the same check on the saved `L_Sandbox`, which `tools/generate_input_assets.py` builds through the same
 * `AddNavMeshBounds`. The level is cooked, though nothing in a packaged game opens it since issue #2733 slice 2. Before
 * the level was regenerated with collision this failed: its volume had none. Prints "SANDBOX LEVEL BOUNDS".
 */
bool FCataclysmSandboxLevelBoundsCollisionTest::RunTest(const FString& Parameters)
{
	return CataclysmBoundsCollisionTest::CheckSavedLevel(*this, TEXT("/Game/Maps/L_Sandbox.L_Sandbox"),
														 TEXT("SANDBOX LEVEL BOUNDS"));
}

// ---------------------------------------------------------------------------
// Whether a creature the brain walks keeps its speed from frame to frame. Issue #3023.
// ---------------------------------------------------------------------------

namespace CataclysmSteadyWalkTest
{
	/** One frame, in seconds. */
	constexpr float StepSeconds = 1.0f / 30.0f;

	/** How long a walk has to have been under way, undisturbed, before its frames are read: a start is not a stutter. */
	constexpr float SettleSeconds = 0.75f;

	/** A frame slower than this share of the speed its movement component is told to walk at is a slow one. */
	constexpr double SlowShare = 0.5;

	struct FReading
	{
		/** Frames read: the walk settled and the brain still asking for it. */
		int32 Frames = 0;

		/** Of those, the slow ones, and how many separate times the walk went slow. */
		int32 SlowFrames = 0;
		int32 Dips = 0;

		/** The slowest frame's share of the walking speed. */
		double Slowest = 1.0;

		/** Of the frames read, those on which the movement component reports no acceleration. `ABP_Unarmed` stands on them. */
		int32 FramesWithNoAcceleration = 0;

		FString Text() const
		{
			return FString::Printf(TEXT("%d frames read, %d of them slow in %d dips, the slowest at %.2f of its walking speed"),
								   Frames, SlowFrames, Dips, Slowest);
		}
	};

	/**
	 * Gives the player a controller and a player state. NOTHING CHASES A PLAYER WITHOUT A PLAYER STATE: its ability system
	 * is the state's, and a creature's search passes over whatever has none (`UCataclysmTargeting::MatchesAttitude`).
	 * Without this the Brute stood still and no frame was read (2026-12-21).
	 */
	bool MakeItAPlayerToChase(UWorld& World, ACataclysmPlayerCharacter& Player)
	{
		APlayerController* Controller = World.SpawnActor<APlayerController>();
		ACataclysmPlayerState* State = World.SpawnActor<ACataclysmPlayerState>();
		if (!Controller || !State)
		{
			return false;
		}
		Controller->SetPlayerState(State);
		Controller->Possess(&Player);
		return Player.GetAbilitySystemComponent() != nullptr;
	}

	/**
	 * Runs the whole world for `Seconds` and reads the walker's speed on each settled frame. `BeforeEachFrame` moves
	 * whoever is walked to, and answers whether that disturbed the walk, which starts the settling again.
	 *
	 * `GFrameCounter` FIRST, as `CataclysmBossFloorTests.cpp` does: the timers, and the brain with them, run at most
	 * once in an engine frame.
	 */
	FReading RunAndRead(UWorld& World, const ACharacter& Walker, const ACataclysmEnemyController& Brain,
				 ECataclysmBrainAction WalkingAs, float Seconds, TFunctionRef<bool(int32)> BeforeEachFrame)
	{
		FReading Reading;
		const UCharacterMovementComponent* Movement = Walker.GetCharacterMovement();
		float Settled = 0.0f;
		bool bWasSlow = false;
		const int32 Steps = FMath::RoundToInt32(Seconds / StepSeconds);
		for (int32 Frame = 0; Frame < Steps; ++Frame)
		{
			const bool bDisturbed = BeforeEachFrame(Frame);
			++GFrameCounter;
			World.Tick(LEVELTICK_All, StepSeconds);
			Settled = bDisturbed || Brain.LastAction != WalkingAs ? 0.0f : Settled + StepSeconds;
			if (Settled <= SettleSeconds || Movement->MaxWalkSpeed <= 0.0f)
			{
				bWasSlow = false;
				continue;
			}
			const double Share = Movement->Velocity.Size2D() / Movement->MaxWalkSpeed;
			const bool bSlow = Share < SlowShare;
			++Reading.Frames;
			Reading.SlowFrames += bSlow ? 1 : 0;
			Reading.Dips += bSlow && !bWasSlow ? 1 : 0;
			Reading.Slowest = FMath::Min(Reading.Slowest, Share);
			Reading.FramesWithNoAcceleration += Movement->GetCurrentAcceleration().IsNearlyZero() ? 1 : 0;
			bWasSlow = bSlow;
		}
		return Reading;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSteadyWalkBruteTest,
	"Cataclysm.SteadyWalk.ABruteChasingAcrossAFloorKeepsItsSpeedFromFrameToFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #3023, the owner, 2026-12-02: "Brutes have stopped walking fluidly, instead they're kinda stutter stepping."
 *
 * THE BUILD THE OWNER PLAYED HAD NO USABLE NAVIGATION MESH (repaired the same day, #3055). A walk whose path is refused
 * is asked for a second time without one, on every one of the brain's four passes a second. Whether that is what was
 * seen is not settled here: the second run below, on a world with no navigation, PRINTS what such a walk does and
 * asserts nothing.
 *
 * WHAT IS ASSERTED: on a floor with a mesh, a Brute chasing a player from corner to corner of an open square for twenty
 * seconds has no settled frame under half its speed. CONTROL: the same chase stopped four times a second has some, so
 * the reading can see a stutter. Prints "STEADY WALK, BRUTE".
 */
bool FCataclysmSteadyWalkBruteTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;
	using namespace CataclysmSteadyWalkTest;

	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
	ON_SCOPE_EXIT { TearDown(Setup); };
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady()))
	{
		return false;
	}
	const FIntPoint Corner = OpenSquareCorner(Setup.Floor->GetPlan(), 2);
	if (!TestTrue(TEXT("set-up: an open square"), Corner.X >= 0))
	{
		return false;
	}

	// TWO CORNERS OF THE OPEN SIXTEEN METRES, fourteen metres apart. The player is moved to the other one when the Brute
	// comes within four metres, so it is always chasing and never arrives.
	const FVector Origin = Setup.Floor->WorldOfCell(Corner);
	const FVector Corners[] = {Origin + FVector(-300.0, -300.0, 0.0), Origin + FVector(700.0, 700.0, 0.0)};
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmPlayerCharacter* Player = Setup.World->SpawnActor<ACataclysmPlayerCharacter>(
		ACataclysmPlayerCharacter::StaticClass(), Corners[1] + FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator, Params);
	ACataclysmBruteCharacter* Brute = Setup.World->SpawnActor<ACataclysmBruteCharacter>(
		ACataclysmBruteCharacter::StaticClass(), Corners[0] + FVector(0.0, 0.0, 120.0), FRotator(0.0, 45.0, 0.0), Params);
	ACataclysmEnemyController* Brain = Brute ? Cast<ACataclysmEnemyController>(Brute->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a Brute with its brain"), Brain)
		|| !TestTrue(TEXT("set-up: the player can be chased"), MakeItAPlayerToChase(*Setup.World, *Player)))
	{
		return false;
	}
	// IT NOTICES THE WHOLE SQUARE: its own ten metres would lose the player each time it is moved.
	Brute->NoticeRadiusCm = 3000.0f;
	// AND ITS ROCK HURTS NOBODY, so the player it chases is alive at the end.
	Brute->SetAttackDamage(0.0f);

	int32 At = 1;
	const auto KeepAhead = [&](int32)
	{
		if (FVector::Dist2D(Brute->GetActorLocation(), Player->GetActorLocation()) > 400.0)
		{
			return false;
		}
		At = 1 - At;
		Player->SetActorLocation(Corners[At] + FVector(0.0, 0.0, 100.0), false, nullptr, ETeleportType::TeleportPhysics);
		return true;
	};
	const FReading Steady = RunAndRead(*Setup.World, *Brute, *Brain, ECataclysmBrainAction::Chasing, 20.0f, KeepAhead);

	const FReading Stopped = RunAndRead(*Setup.World, *Brute, *Brain, ECataclysmBrainAction::Chasing, 10.0f, [&](int32 Frame)
	{
		if (Frame % 8 == 0)
		{
			Brain->StopMovement();
			Brute->GetCharacterMovement()->StopMovementImmediately();
		}
		return KeepAhead(Frame);
	});

	// AND THE WALK WITH NO NAVIGATION, printed only: a flat piece of ground, no mesh, the same Brute's chase.
	FReading NoMesh;
	if (UWorld* Bare = CataclysmTestWorld::MakeWorldThatHasBegunPlay())
	{
		ON_SCOPE_EXIT { Bare->DestroyWorld(false); };
		ACataclysmDungeonFloor* Ground =
			Bare->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Ground && Ground->Build(Setup.Floor->GetPlan()))
		{
			ACataclysmPlayerCharacter* Goal = Bare->SpawnActor<ACataclysmPlayerCharacter>(
				ACataclysmPlayerCharacter::StaticClass(), Corners[1] + FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator,
				Params);
			ACataclysmBruteCharacter* Walker = Bare->SpawnActor<ACataclysmBruteCharacter>(
				ACataclysmBruteCharacter::StaticClass(), Corners[0] + FVector(0.0, 0.0, 120.0), FRotator(0.0, 45.0, 0.0),
				Params);
			ACataclysmEnemyController* Driver =
				Walker ? Cast<ACataclysmEnemyController>(Walker->GetController()) : nullptr;
			if (Goal && Driver && MakeItAPlayerToChase(*Bare, *Goal))
			{
				Walker->NoticeRadiusCm = 3000.0f;
				Walker->SetAttackDamage(0.0f);
				int32 GoalAt = 1;
				NoMesh = RunAndRead(*Bare, *Walker, *Driver, ECataclysmBrainAction::Chasing, 20.0f, [&](int32)
				{
					if (FVector::Dist2D(Walker->GetActorLocation(), Goal->GetActorLocation()) > 400.0)
					{
						return false;
					}
					GoalAt = 1 - GoalAt;
					Goal->SetActorLocation(Corners[GoalAt] + FVector(0.0, 0.0, 100.0), false, nullptr,
										   ETeleportType::TeleportPhysics);
					return true;
				});
			}
		}
	}

	AddInfo(FString::Printf(TEXT("STEADY WALK, BRUTE: with a mesh, %s; CONTROL, stopped four times a second, %s; MEASURED "
								 "ONLY, with no mesh, %s"),
							*Steady.Text(), *Stopped.Text(), *NoMesh.Text()));
	TestTrue(FString::Printf(TEXT("set-up: at least three seconds of settled chase were read: %d frames"), Steady.Frames),
			 Steady.Frames >= 90);
	TestEqual(TEXT("**a chasing Brute has no frame under half its speed**"), Steady.SlowFrames, 0);
	TestTrue(TEXT("CONTROL: and a Brute stopped four times a second has some"), Stopped.SlowFrames > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSteadyWalkMinionTest,
	"Cataclysm.SteadyWalk.AMinionFollowingAWalkingPlayerIsMeasuredFrameByFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The other half of issue #3023: "The skelly mages and risen minions appear to do the same". A Skeletal Mage follows its
 * player along a floor's path from the arrival point to the stairs, the player moved at its own walking speed, twice.
 *
 * CONTROL FIRST: the player's velocity is left at nought, so nothing tells the mage that it is walking. The mage is
 * faster, stops 3 m from it and sets off again, over and over, as every follower did until 2026-12-21 (this run read
 * 105 slow frames of 570, in 13 dips, on that day). THEN THE WALK: the same, with the velocity a walk has. Within 3 m of
 * the player the mage now walks on at the player's own speed, so at most a third of the control's dips and of its slow
 * frames are left. Prints "STEADY WALK, MINION".
 */
bool FCataclysmSteadyWalkMinionTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;
	using namespace CataclysmSteadyWalkTest;

	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
	ON_SCOPE_EXIT { TearDown(Setup); };
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady()))
	{
		return false;
	}
	FPathFindingQuery Query(nullptr, *Setup.NavData, Setup.Floor->EntranceWorld(), Setup.Floor->ExitWorld());
	Query.SetAllowPartialPaths(false);
	const FPathFindingResult Path = Setup.Navigation->FindPathSync(Query);
	if (!TestTrue(TEXT("set-up: a path joins the arrival point to the stairs"),
				  Path.IsSuccessful() && Path.Path.IsValid() && Path.Path->GetPathPoints().Num() >= 2))
	{
		return false;
	}

	// WHERE THE PLAYER IS, `Along` CENTIMETRES DOWN THE PATH.
	const TArray<FNavPathPoint>& Points = Path.Path->GetPathPoints();
	const auto PointAt = [&Points](double Along)
	{
		for (int32 Index = 1; Index < Points.Num(); ++Index)
		{
			const double Leg = FVector::Dist2D(Points[Index - 1].Location, Points[Index].Location);
			if (Along <= Leg && Leg > 0.0)
			{
				return FMath::Lerp(Points[Index - 1].Location, Points[Index].Location, Along / Leg);
			}
			Along -= Leg;
		}
		return Points.Last().Location;
	};

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Up(0.0, 0.0, 100.0);
	const double Length = Path.Path->GetLength();

	/** One run down the path: a fresh player and a fresh mage, so nothing of the first run reaches the second. */
	const auto Follow = [&](const TCHAR* Which, bool bWithTheVelocityOfAWalk, FReading& Reading)
	{
		ACataclysmPlayerCharacter* Player = Setup.World->SpawnActor<ACataclysmPlayerCharacter>(
			ACataclysmPlayerCharacter::StaticClass(), PointAt(500.0) + Up, FRotator::ZeroRotator, Params);
		ACataclysmMinion* Mage = Player ? ACataclysmMinion::Spawn(Player, PointAt(0.0) + Up, /*Lifetime=*/600.0f,
																  /*bBurns=*/false, TEXT("SkeletalMage"))
										: nullptr;
		ACataclysmEnemyController* Brain = Mage ? Cast<ACataclysmEnemyController>(Mage->GetController()) : nullptr;
		if (!TestNotNull(FString::Printf(TEXT("set-up, %s: a player"), Which), Player)
			|| !TestNotNull(FString::Printf(TEXT("set-up, %s: its mage with a brain"), Which), Brain))
		{
			return false;
		}
		UCharacterMovementComponent* PlayersMovement = Player->GetCharacterMovement();
		const double PlayerSpeed = PlayersMovement->MaxWalkSpeed;
		// THE PLAYER IS PUT WHERE IT IS EACH FRAME, so its movement component has nothing to do, and one that ticked would
		// write over the velocity this gives it.
		PlayersMovement->SetComponentTickEnabled(!bWithTheVelocityOfAWalk);
		const float Seconds = static_cast<float>(FMath::Min(20.0, (Length - 500.0) / FMath::Max(PlayerSpeed, 1.0)));
		const FVector Began = Mage->GetActorLocation();
		double Along = 500.0;
		double FurthestApart = 0.0;
		Reading = RunAndRead(*Setup.World, *Mage, *Brain, ECataclysmBrainAction::Following, Seconds, [&](int32)
		{
			const FVector Was = PointAt(Along);
			Along += PlayerSpeed * StepSeconds;
			const FVector Is = PointAt(Along);
			Player->SetActorLocation(Is + Up, false, nullptr, ETeleportType::TeleportPhysics);
			if (bWithTheVelocityOfAWalk)
			{
				PlayersMovement->Velocity = (Is - Was).GetSafeNormal2D() * PlayerSpeed;
			}
			FurthestApart =
				FMath::Max(FurthestApart, FVector::Dist2D(Mage->GetActorLocation(), Player->GetActorLocation()));
			return false;
		});
		const double Walked = FVector::Dist2D(Began, Mage->GetActorLocation());

		AddInfo(FString::Printf(
			TEXT("STEADY WALK, MINION, %s: a Skeletal Mage following a player at %.0f cm/s for %.1f s, %s; it ended %.0f cm "
				 "from where it began and was never more than %.0f cm from the player"),
			Which, PlayerSpeed, Seconds, *Reading.Text(), Walked, FurthestApart));
		TestTrue(FString::Printf(TEXT("set-up, %s: at least three seconds of settled following were read: %d frames"), Which,
								 Reading.Frames),
				 Reading.Frames >= 90);
		TestTrue(FString::Printf(TEXT("set-up, %s: it walked, five metres at least: %.0f cm"), Which, Walked),
				 Walked >= 500.0);
		Mage->Destroy();
		Player->Destroy();
		return true;
	};

	FReading Moved;
	FReading Walking;
	if (!Follow(TEXT("CONTROL, the player moved with no velocity"), false, Moved)
		|| !Follow(TEXT("the player walking"), true, Walking))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("CONTROL: a follower that is not told of the walk stops at least three times: %d"),
							 Moved.Dips),
			 Moved.Dips >= 3);
	TestTrue(FString::Printf(TEXT("**beside a walking player it stops at most a third as often: %d against %d**"),
							 Walking.Dips, Moved.Dips),
			 3 * Walking.Dips <= Moved.Dips);
	TestTrue(FString::Printf(TEXT("**and at most a third as many of its frames are slow: %d against %d**"),
							 Walking.SlowFrames, Moved.SlowFrames),
			 3 * Walking.SlowFrames <= Moved.SlowFrames);
	return true;
}

// ---------------------------------------------------------------------------
// Whether a player's copy that its brain walks plays the run. Issue #1174's cause, on the Corrupted Stalker. 2026-12-21.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStalkerWalksByAccelerationTest,
	"Cataclysm.StalkerWalk.AStalkerItsBrainWalksMovesByAccelerationSoItPlaysTheRun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Corrupted Stalker plays the player's `ABP_Unarmed` since issue #2806, and that plays its run only while the movement
 * component's acceleration is not nought. Its brain walks it along a path, and by the engine's default such a walk sets a
 * velocity and leaves the acceleration at nought, so it travelled in its standing pose. The player's own test of the same
 * cause is `Cataclysm.ClickToMove.AClickedWalkMovesTheCharacterByAccelerationSoItRunsAndStillTurnsAndArrives` above.
 *
 * WHAT IS ASSERTED: Morwen, chasing a player from corner to corner of an open square under its own brain, has an acceleration
 * on every settled frame of the chase, and no settled frame under half its walking speed, so walking by acceleration does not
 * make it stop and start. CONTROL: the same chase with the setting at the engine's default has an acceleration on none.
 * WHICH CLIP THE BLUEPRINT PLAYS IS NOT READ: that it asks for an acceleration was read from the asset for issue #1174.
 *
 * IT HAS NO MANA, so its brain chooses none of its skills and only chases. Prints "STALKER WALK".
 */
bool FCataclysmStalkerWalksByAccelerationTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;
	using namespace CataclysmSteadyWalkTest;

	FNavigableFloor Setup = Build(3, ECataclysmFloorLayout::Halls);
	ON_SCOPE_EXIT { TearDown(Setup); };
	if (!TestTrue(FString::Printf(TEXT("a navigable floor was set up: %s"), *Setup.Trouble), Setup.IsReady()))
	{
		return false;
	}
	const FIntPoint Corner = OpenSquareCorner(Setup.Floor->GetPlan(), 2);
	if (!TestTrue(TEXT("set-up: an open square"), Corner.X >= 0))
	{
		return false;
	}

	// THE BRUTE'S CHASE ABOVE, WITH ITS TWO CORNERS: the player is moved to the other one when the Stalker comes within four
	// metres, so it is always chasing and never strikes.
	const FVector Origin = Setup.Floor->WorldOfCell(Corner);
	const FVector Corners[] = {Origin + FVector(-300.0, -300.0, 0.0), Origin + FVector(700.0, 700.0, 0.0)};
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmPlayerCharacter* Player = Setup.World->SpawnActor<ACataclysmPlayerCharacter>(
		ACataclysmPlayerCharacter::StaticClass(), Corners[1] + FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator, Params);
	ACataclysmCorruptedStalkerCharacter* Stalker = Setup.World->SpawnActor<ACataclysmCorruptedStalkerCharacter>(
		ACataclysmCorruptedStalkerCharacter::StaticClass(), Corners[0] + FVector(0.0, 0.0, 100.0), FRotator(0.0, 45.0, 0.0),
		Params);
	ACataclysmEnemyController* Brain = Stalker ? Cast<ACataclysmEnemyController>(Stalker->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a Stalker with its brain"), Brain)
		|| !TestTrue(TEXT("set-up: the player can be chased"), MakeItAPlayerToChase(*Setup.World, *Player)))
	{
		return false;
	}
	const TArray<FCataclysmStalkerEntry> Entries = ACataclysmCorruptedStalkerCharacter::AuthoredEntries();
	const FCataclysmStalkerEntry* Morwen = Entries.FindByPredicate([](const FCataclysmStalkerEntry& Each)
	{
		return Each.DamageType == FName(TEXT("Death"));
	});
	FRandomStream Stream(2);
	if (!TestTrue(TEXT("set-up: it wears Morwen's build"),
				  Morwen && Stalker->WearTheBuild(*Morwen, /*DifficultyTier=*/4, Stream)))
	{
		return false;
	}
	UAbilitySystemComponent* Abilities = Stalker->GetAbilitySystemComponent();
	Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 0.0f);
	Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 0.0f);
	// IT NOTICES THE WHOLE SQUARE, as the Brute above does.
	Stalker->NoticeRadiusCm = 3000.0f;

	int32 At = 1;
	const auto KeepAhead = [&](int32)
	{
		if (FVector::Dist2D(Stalker->GetActorLocation(), Player->GetActorLocation()) > 400.0)
		{
			return false;
		}
		At = 1 - At;
		Player->SetActorLocation(Corners[At] + FVector(0.0, 0.0, 100.0), false, nullptr, ETeleportType::TeleportPhysics);
		return true;
	};
	const FReading Driven = RunAndRead(*Setup.World, *Stalker, *Brain, ECataclysmBrainAction::Chasing, 15.0f, KeepAhead);

	Stalker->GetCharacterMovement()->GetNavMovementProperties()->bUseAccelerationForPaths = false;
	const FReading ByVelocity =
		RunAndRead(*Setup.World, *Stalker, *Brain, ECataclysmBrainAction::Chasing, 10.0f, KeepAhead);

	AddInfo(FString::Printf(TEXT("STALKER WALK: Morwen chasing at %.0f cm/s, %s, %d of them with no acceleration; CONTROL, the "
								 "engine's default, %s, %d of them with no acceleration"),
							Stalker->GetCharacterMovement()->MaxWalkSpeed, *Driven.Text(), Driven.FramesWithNoAcceleration,
							*ByVelocity.Text(), ByVelocity.FramesWithNoAcceleration));
	TestTrue(FString::Printf(TEXT("set-up: at least two seconds of settled chase were read: %d frames"), Driven.Frames),
			 Driven.Frames >= 60);
	TestEqual(TEXT("**frames of the chase with no acceleration, on which it would stand while it travels**"),
			  Driven.FramesWithNoAcceleration, 0);
	TestEqual(TEXT("**and none under half its speed**"), Driven.SlowFrames, 0);
	if (TestTrue(FString::Printf(TEXT("CONTROL: the engine's default walks it too: %d frames"), ByVelocity.Frames),
				 ByVelocity.Frames >= 30))
	{
		TestEqual(TEXT("CONTROL: and every frame of that has no acceleration"), ByVelocity.FramesWithNoAcceleration,
				  ByVelocity.Frames);
	}
	return true;
}

namespace CataclysmTownNavTest
{
	/** Two cells of walked ground with a few cells of depth, or a trench, between them in a straight line. */
	struct FBreak
	{
		FIntPoint Near;
		FIntPoint Far;
	};

	/** The breaks of a floor with an open edge, each cell on either side with walked ground beside it too: two or three cells
	 *  of depth in a town and between islands, one cell in a War field, whose trenches are one cell wide. */
	TArray<FBreak> BreaksOf(const FCataclysmFloorPlan& Plan)
	{
		TArray<FBreak> Found;
		const bool bField = Plan.Layout == ECataclysmFloorLayout::WarField;
		const auto IsDepth = [&Plan](FIntPoint Cell)
		{
			return Plan.IndexOf(Cell) != INDEX_NONE && !Plan.IsFloor(Cell) && !Plan.HasASolidOn(Cell);
		};
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(0, 1)})
			{
				const FIntPoint Across(Step.Y, Step.X);
				int32 Deep = 0;
				while (Deep < 4 && IsDepth(Cell + Step * (Deep + 1)))
				{
					++Deep;
				}
				const FIntPoint Far = Cell + Step * (Deep + 1);
				const bool bWideEnough = bField ? Deep == 1 : Deep == 2 || Deep == 3;
				if (bWideEnough && Plan.IsFloor(Cell) && Plan.IsFloor(Cell + Across) && Plan.IsFloor(Cell - Across)
					&& Plan.IsFloor(Far) && Plan.IsFloor(Far + Across) && Plan.IsFloor(Far - Across))
				{
					Found.Add({Cell, Far});
				}
			}
		}
		return Found;
	}

	/** Whether the two sides of a break, and so many cells round each, have room for everybody: nobody is set down in what stands on a town's or a field's open ground. */
	bool IsFreeRound(const FCataclysmFloorPlan& Plan, const FBreak& Break, int32 Cells)
	{
		for (const FIntPoint& Side : {Break.Near, Break.Far})
		{
			for (const FIntPoint& Cell : Plan.BarredCells)
			{
				if (FMath::Abs(Cell.X - Side.X) <= Cells && FMath::Abs(Cell.Y - Side.Y) <= Cells)
				{
					return false;
				}
			}
		}
		return true;
	}

	/** The breaks with a cell free all round both sides. */
	TArray<FBreak> FreeBreaksOf(const FCataclysmFloorPlan& Plan)
	{
		TArray<FBreak> Free = BreaksOf(Plan);
		Free.RemoveAll([&Plan](const FBreak& One) { return !IsFreeRound(Plan, One, 1); });
		return Free;
	}

	/**
	 * Where a break's side is asked from: the cell itself, or where a group of the town stands in it (`TakenCells`), whose middle nobody can stand in, the nearest cell
	 * with room for everybody that is reached over walked ground without leaving that side. The cell itself when there is none, so that the break then counts as closed.
	 * `Away`: from the break to that side.
	 */
	FIntPoint StandsBeside(const FCataclysmFloorPlan& Plan, FIntPoint Cell, FIntPoint Away)
	{
		if (!Plan.TakenCells.Contains(Cell))
		{
			return Cell;
		}
		TArray<FIntPoint> Round = {Cell};
		for (int32 Next = 0; Next < Round.Num(); ++Next)
		{
			const FIntPoint Here = Round[Next];
			if (!Plan.IsBarredAt(Plan.IndexOf(Here)))
			{
				return Here;
			}
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				const FIntPoint To = Here + Step, Off = To - Cell;
				if (Plan.IsFloor(To) && Off.X * Away.X + Off.Y * Away.Y >= 0 && FMath::Abs(Off.X) + FMath::Abs(Off.Y) <= 4)
				{
					Round.AddUnique(To);
				}
			}
		}
		return Cell;
	}

	/** The length of the way from one place to another, below nought when there is none. `OutOff` counts the places on it,
	 *  one each half metre, with no ground under them. */
	double WayBetween(const CataclysmDungeonNavTest::FNavigableFloor& Setup, FIntPoint From, FIntPoint To, int32& OutOff)
	{
		FPathFindingQuery Query(nullptr, *Setup.NavData, Setup.Floor->WorldOfCell(From), Setup.Floor->WorldOfCell(To));
		Query.SetAllowPartialPaths(false);
		const FPathFindingResult Result = Setup.Navigation->FindPathSync(Query);
		if (!Result.IsSuccessful() || !Result.Path.IsValid() || Result.Path->IsPartial())
		{
			return -1.0;
		}
		const TArray<FNavPathPoint>& Points = Result.Path->GetPathPoints();
		for (int32 Leg = 1; Leg < Points.Num(); ++Leg)
		{
			const FVector Begins = Points[Leg - 1].Location;
			const FVector Along = Points[Leg].Location - Begins;
			const int32 Parts = FMath::Max(1, FMath::CeilToInt32(Along.Size2D() / 50.0));
			for (int32 Part = 0; Part <= Parts; ++Part)
			{
				OutOff += Setup.Floor->HasGroundUnder(Begins + Along * (static_cast<double>(Part) / Parts)) ? 0 : 1;
			}
		}
		return Result.Path->GetLength();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTownWayRoundTest,
	"Cataclysm.VoidTown.AWayLeadsRoundEveryBreakInTheGroundAndNeverOverIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * One town of each of the four outlines, with the navigation mesh every creature walks by. From each side of every break of
 * two or three cells to the other there is a whole way, and no place on it is over the depth. Where a group stands on a side, from beside it. Prints "TOWN WAYS".
 */
bool FCataclysmTownWayRoundTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;
	using namespace CataclysmTownNavTest;

	TSet<ECataclysmTownOutline> Seen;
	int32 Breaks = 0;
	int32 WithNoWay = 0;
	int32 Moved = 0;
	int32 Off = 0;
	double Longest = 0.0;
	for (int32 Seed = 1; Seed <= 40 && Seen.Num() < static_cast<int32>(ECataclysmTownOutline::Count); ++Seed)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = 1;
		Request.Layout = ECataclysmFloorLayout::VoidTown;
		if (Seen.Contains(FCataclysmFloorGenerator::Generate(Request).Town.Outline))
		{
			continue;
		}
		FNavigableFloor Setup = Build(Seed, ECataclysmFloorLayout::VoidTown);
		ON_SCOPE_EXIT { TearDown(Setup); };
		if (!TestTrue(FString::Printf(TEXT("a navigable town was set up: %s"), *Setup.Trouble), Setup.IsReady()))
		{
			return false;
		}
		Seen.Add(Setup.Floor->GetPlan().Town.Outline);
		for (const FBreak& One : BreaksOf(Setup.Floor->GetPlan()))
		{
			const FCataclysmFloorPlan& Plan = Setup.Floor->GetPlan();
			const FIntPoint Apart = One.Far - One.Near, Step(FMath::Sign(Apart.X), FMath::Sign(Apart.Y));
			const FIntPoint From = StandsBeside(Plan, One.Near, FIntPoint(-Step.X, -Step.Y)), To = StandsBeside(Plan, One.Far, Step);
			const double Way = WayBetween(Setup, From, To, Off);
			++Breaks;
			Moved += From != One.Near || To != One.Far ? 1 : 0;
			if (Way < 0.0)
			{
				++WithNoWay;
				AddInfo(FString::Printf(TEXT("seed %d: no way from (%d, %d) to (%d, %d)"), Seed, From.X, From.Y, To.X, To.Y));
			}
			Longest = FMath::Max(Longest, Way);
		}
	}
	AddInfo(FString::Printf(TEXT("TOWN WAYS: %d outlines, %d breaks, %d with no way round, the longest way %.0f m, %d places "
								 "over the depth; %d asked from beside a group"),
							Seen.Num(), Breaks, WithNoWay, Longest / 100.0, Off, Moved));
	TestEqual(TEXT("all four outlines were asked"), Seen.Num(), static_cast<int32>(ECataclysmTownOutline::Count));
	TestTrue(TEXT("set-up: at least twenty breaks were asked"), Breaks >= 20);
	TestEqual(TEXT("**breaks with no way round them**"), WithNoWay, 0);
	TestEqual(TEXT("**places on those ways with no ground under them**"), Off, 0);
	return true;
}

namespace CataclysmTownNavTest
{
	/**
	 * Creatures of each kind, one after another, see the player across a break and walk round it to them by their own brains.
	 * Each comes within five metres, and on no frame is it over the break. Prints "CHASE ROUND".
	 */
	void TheyComeRound(FAutomationTestBase& Test, ECataclysmFloorLayout Layout, TConstArrayView<UClass*> Kinds, int32 Rung = 0)
	{
		using namespace CataclysmDungeonNavTest;
		using namespace CataclysmSteadyWalkTest;

		for (UClass* Kind : Kinds)
		{
			// THE SAME FLOOR AND THE SAME BREAK FOR EACH, in a world of its own: the first break whose way round is 20 to 60 m.
			FNavigableFloor Setup;
			FBreak Chosen{FIntPoint(-1, -1), FIntPoint(-1, -1)};
			double Way = -1.0;
			for (int32 Seed = 1; Seed <= 20 && Way < 0.0; ++Seed)
			{
				TearDown(Setup);
				Setup = Build(Seed, Layout);
				if (!Setup.IsReady())
				{
					break;
				}
				for (const FBreak& One : BreaksOf(Setup.Floor->GetPlan()))
				{
					if (!IsFreeRound(Setup.Floor->GetPlan(), One, 0))
					{
						continue;
					}
					int32 Off = 0;
					const double Length = WayBetween(Setup, One.Near, One.Far, Off);
					if (Length >= 2000.0 && Length <= 6000.0)
					{
						Chosen = One;
						Way = Length;
						break;
					}
				}
			}
			ON_SCOPE_EXIT { TearDown(Setup); };
			if (!Test.TestTrue(FString::Printf(TEXT("set-up: a floor with a break one walks 20 to 60 m round: %s"), *Setup.Trouble),
						  Way > 0.0))
			{
				return;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ACataclysmPlayerCharacter* Player = Setup.World->SpawnActor<ACataclysmPlayerCharacter>(
				ACataclysmPlayerCharacter::StaticClass(), Setup.Floor->WorldOfCell(Chosen.Far) + FVector(0.0, 0.0, 100.0),
				FRotator::ZeroRotator, Params);
			ACataclysmEnemyCharacter* Creature = Setup.World->SpawnActor<ACataclysmEnemyCharacter>(
				Kind, Setup.Floor->WorldOfCell(Chosen.Near) + FVector(0.0, 0.0, Rung > 0 ? 220.0 : 120.0), FRotator::ZeroRotator, Params);
			if (!Test.TestTrue(TEXT("set-up: a player who can be chased and a creature with its brain"),
						  Player && Creature && Cast<ACataclysmEnemyController>(Creature->GetController())
							  && MakeItAPlayerToChase(*Setup.World, *Player)))
			{
				return;
			}
			// THROUGH THE MULTIPLIER, which every kind is asked through: an Imp's own ten metres are fixed, and `NoticeRadiusCm`
			// never reaches it. The way round leads farther off than ten metres.
			Creature->SightRadiusMultiplier = 6000.0f / FMath::Max(1.0f, Creature->SightRadiusCm());
			if (Rung > 0)
			{
				// A RARER ONE IS WIDER, and the widest of a kind is who would stick in a way.
				Creature->SetRarityStep(Rung);
			}
			Creature->SetAttackDamage(0.0f);

			// AT MOST THE WAY AT 100 CM A SECOND, and five seconds more.
			const int32 MostFrames = FMath::CeilToInt32((Way / 100.0 + 5.0) / StepSeconds);
			int32 Frames = 0;
			int32 OverTheDepth = 0;
			double Apart = FVector::Dist2D(Creature->GetActorLocation(), Player->GetActorLocation());
			const double ApartAtFirst = Apart;
			for (; Frames < MostFrames && Apart > 500.0; ++Frames)
			{
				++GFrameCounter;
				Setup.World->Tick(LEVELTICK_All, StepSeconds);
				OverTheDepth += Setup.Floor->HasGroundUnder(Creature->GetActorLocation()) ? 0 : 1;
				Apart = FVector::Dist2D(Creature->GetActorLocation(), Player->GetActorLocation());
			}
			Test.AddInfo(FString::Printf(TEXT("CHASE ROUND: %s, %.0f cm in radius, %.0f m apart, %.0f m round: %.0f m apart after %.1f s, "
										 "%d frames over the depth"),
									*Kind->GetName(), Creature->GetCapsuleComponent()->GetScaledCapsuleRadius(), ApartAtFirst / 100.0, Way / 100.0, Apart / 100.0, Frames * StepSeconds,
									OverTheDepth));
			Test.TestTrue(TEXT("set-up: it began on the other side"), ApartAtFirst > 700.0);
			Test.TestTrue(FString::Printf(TEXT("**%s came round to the player**"), *Kind->GetName()), Apart <= 500.0);
			Test.TestEqual(FString::Printf(TEXT("**frames on which %s was over the depth**"), *Kind->GetName()), OverTheDepth, 0);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTownChaseRoundTest,
	"Cataclysm.VoidTown.CreaturesWalkRoundABreakToThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** An Imp, a Brute and a Voidling in a town: everything `TheyComeRound` asks. */
bool FCataclysmTownChaseRoundTest::RunTest(const FString& Parameters)
{
	CataclysmTownNavTest::TheyComeRound(*this, ECataclysmFloorLayout::VoidTown,
										{ACataclysmImpCharacter::StaticClass(), ACataclysmBruteCharacter::StaticClass(),
										 ACataclysmVoidlingCharacter::StaticClass()});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmIslandsChaseRoundTest,
	"Cataclysm.LavaIslands.CreaturesWalkRoundTheLavaToThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** An Imp and a Brute on islands: everything `TheyComeRound` asks. */
bool FCataclysmIslandsChaseRoundTest::RunTest(const FString& Parameters)
{
	CataclysmTownNavTest::TheyComeRound(*this, ECataclysmFloorLayout::LavaIslands,
										{ACataclysmImpCharacter::StaticClass(), ACataclysmBruteCharacter::StaticClass()});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldWayRoundTest,
	"Cataclysm.WarField.AWayLeadsRoundEveryTrenchAndNeverOverIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two fields, with the navigation mesh every creature walks by. From before a trench to the ground straight behind it there is
 * a whole way at every place, at most 48 metres long and 4 more round a group that stands in the way, and no place on it is over the trench. Where something stands
 * on a side, from beside it. Prints "FIELD WAYS".
 */
bool FCataclysmFieldWayRoundTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;
	using namespace CataclysmTownNavTest;

	int32 Breaks = 0;
	int32 Moved = 0;
	int32 WithNoWay = 0;
	int32 Off = 0;
	double Longest = 0.0;
	for (const int32 Seed : {1, 2})
	{
		FNavigableFloor Setup = Build(Seed, ECataclysmFloorLayout::WarField);
		ON_SCOPE_EXIT { TearDown(Setup); };
		if (!TestTrue(FString::Printf(TEXT("a navigable field was set up: %s"), *Setup.Trouble), Setup.IsReady()))
		{
			return false;
		}
		for (const FBreak& One : BreaksOf(Setup.Floor->GetPlan()))
		{
			const FIntPoint Behind(FMath::Sign(One.Far.X - One.Near.X), FMath::Sign(One.Far.Y - One.Near.Y));
			const FIntPoint From = StandsBeside(Setup.Floor->GetPlan(), One.Near, FIntPoint(-Behind.X, -Behind.Y)), To = StandsBeside(Setup.Floor->GetPlan(), One.Far, Behind);
			const double Way = WayBetween(Setup, From, To, Off);
			++Breaks;
			Moved += From != One.Near || To != One.Far ? 1 : 0;
			if (Way < 0.0)
			{
				++WithNoWay;
				AddInfo(FString::Printf(TEXT("seed %d: no way from (%d, %d) to (%d, %d)"), Seed, From.X, From.Y, To.X, To.Y));
			}
			Longest = FMath::Max(Longest, Way);
		}
	}
	AddInfo(FString::Printf(TEXT("FIELD WAYS: %d places before a trench, %d with no way round, the longest way %.0f m, %d places "
								 "over a trench; %d asked from beside what stands there"),
							Breaks, WithNoWay, Longest / 100.0, Off, Moved));
	TestTrue(TEXT("set-up: at least fifty places were asked"), Breaks >= 50);
	TestEqual(TEXT("**places with no way round the trench**"), WithNoWay, 0);
	TestTrue(TEXT("**no way is longer than 52 m**"), Longest <= 5200.0);
	TestEqual(TEXT("**places on those ways with no ground under them**"), Off, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldChaseRoundTest,
	"Cataclysm.WarField.EveryCreatureOfWarThatStrikesCrossesATrenchToThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Each kind of a War squad that strikes, as large as a squad's leader can be, and War's floor boss at the Boss rung: everything
 * `TheyComeRound` asks, across a trench. The squad's two that shoot are asked below, `AnArcherAndAGunnerShootThePlayerAcrossATrench...`.
 */
bool FCataclysmFieldChaseRoundTest::RunTest(const FString& Parameters)
{
	using Mode = ACataclysmDungeonGameMode;

	// EVERY KIND A SQUAD OF ANY RUNG HAS, so that a kind added to War is asked as well.
	TArray<UClass*> Strike;
	int32 Shoot = 0;
	for (int32 Rung = 0; Rung <= FCataclysmFloorPopulator::HighestWarSquadRung(); ++Rung)
	{
		for (const ECataclysmDungeonCreature Kind : FCataclysmFloorPopulator::WarSquadMembers(Rung))
		{
			if (Kind == ECataclysmDungeonCreature::Archer || Kind == ECataclysmDungeonCreature::Gunner)
			{
				++Shoot;
				continue;
			}
			Strike.AddUnique(Mode::ClassFor(Kind).Get());
		}
	}
	TestTrue(TEXT("CONTROL: a squad has kinds that strike and kinds that shoot"), Strike.Num() >= 4 && Shoot > 0);
	CataclysmTownNavTest::TheyComeRound(*this, ECataclysmFloorLayout::WarField, Strike, FCataclysmFloorPopulator::HighestWarSquadRung());

	constexpr int32 Boss = ACataclysmEnemyCharacter::FirstBossRarityStep;
	const TArray<UClass*> OfTheFloor = {Mode::ClassAtRung(Mode::ClassFor(ECataclysmDungeonCreature::Centurion), Boss).Get()};
	CataclysmTownNavTest::TheyComeRound(*this, ECataclysmFloorLayout::WarField, OfTheFloor, Boss);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldSquadRoundTest,
	"Cataclysm.WarField.ASquadInFormationComesRoundATrenchToAPlayerAtItsEdge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Centurion, three Shieldbearers and two Archers of one squad, and the player half a metre from the far edge of the trench before
 * them, where the line's own place would be in the trench: within the time of the walk round a Shieldbearer stands within five
 * metres of the player on the player's side, and on no frame is anybody of the squad over the trench. Prints "FIELD SQUAD".
 */
bool FCataclysmFieldSquadRoundTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;
	using namespace CataclysmSteadyWalkTest;
	using namespace CataclysmTownNavTest;

	FNavigableFloor Setup = Build(1, ECataclysmFloorLayout::WarField);
	ON_SCOPE_EXIT { TearDown(Setup); };
	const TArray<FBreak> Breaks = Setup.IsReady() ? FreeBreaksOf(Setup.Floor->GetPlan()) : TArray<FBreak>();
	if (!TestTrue(FString::Printf(TEXT("set-up: a navigable field with a trench: %s"), *Setup.Trouble), Breaks.Num() > 0))
	{
		return false;
	}
	const FBreak& Chosen = Breaks[Breaks.Num() / 2];
	const FVector Towards = (Setup.Floor->WorldOfCell(Chosen.Far) - Setup.Floor->WorldOfCell(Chosen.Near)).GetSafeNormal2D();
	const FVector Stands = Setup.Floor->WorldOfCell(Chosen.Far) - Towards * 150.0;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmPlayerCharacter* Player = Setup.World->SpawnActor<ACataclysmPlayerCharacter>(
		ACataclysmPlayerCharacter::StaticClass(), Stands + FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator, Params);
	if (!TestTrue(TEXT("set-up: a player who can be chased"), Player && MakeItAPlayerToChase(*Setup.World, *Player)))
	{
		return false;
	}
	UClass* const Kinds[] = {ACataclysmShieldbearerCharacter::StaticClass(), ACataclysmShieldbearerCharacter::StaticClass(),
							 ACataclysmShieldbearerCharacter::StaticClass(), ACataclysmArcherCharacter::StaticClass(),
							 ACataclysmArcherCharacter::StaticClass(),
							 ACataclysmDungeonGameMode::ClassFor(ECataclysmDungeonCreature::Centurion).Get()};
	TArray<ACataclysmEnemyCharacter*> Squad;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Kinds); ++Index)
	{
		const FVector Wanted = Setup.Floor->WorldOfCell(Chosen.Near) + Towards * (Index < 3 ? 50.0 : -100.0)
			+ FVector(-Towards.Y, Towards.X, 0.0) * (Index % 3 - 1) * 150.0;
		ACataclysmEnemyCharacter* const Member = Setup.World->SpawnActor<ACataclysmEnemyCharacter>(
			Kinds[Index], Setup.Floor->NearestGroundTo(Wanted, 60.0f) + FVector(0.0, 0.0, 120.0), FRotator::ZeroRotator, Params);
		if (!TestTrue(TEXT("set-up: each of the squad with its brain"), Member && Cast<ACataclysmEnemyController>(Member->GetController())))
		{
			return false;
		}
		Member->PackGroup = 1;
		Member->SightRadiusMultiplier = 6000.0f / FMath::Max(1.0f, Member->SightRadiusCm());
		Member->SetAttackDamage(0.0f);
		Squad.Add(Member);
	}
	int32 Off = 0;
	const double Way = WayBetween(Setup, Chosen.Near, Chosen.Far, Off);
	const int32 TrenchX = Chosen.Near.X + 1;
	const int32 MostFrames = FMath::CeilToInt32((FMath::Max(Way, 0.0) / 100.0 + 10.0) / StepSeconds);
	int32 Frames = 0;
	int32 OverTheTrench = 0;
	double Nearest = 1.0e9;
	for (; Frames < MostFrames && Nearest > 500.0; ++Frames)
	{
		++GFrameCounter;
		Setup.World->Tick(LEVELTICK_All, StepSeconds);
		Nearest = 1.0e9;
		for (int32 Index = 0; Index < Squad.Num(); ++Index)
		{
			const FVector At = Squad[Index]->GetActorLocation();
			OverTheTrench += Setup.Floor->HasGroundUnder(At) ? 0 : 1;
			if (Index < 3 && Setup.Floor->CellOfWorld(At).X > TrenchX)
			{
				Nearest = FMath::Min(Nearest, FVector::Dist2D(At, Player->GetActorLocation()));
			}
		}
	}
	AddInfo(FString::Printf(TEXT("FIELD SQUAD: six of a squad, %.0f m round a trench: a Shieldbearer %.0f cm from the player after %.1f s of "
								 "%.1f, %d times somebody over the trench"),
							Way / 100.0, Nearest, Frames * StepSeconds, MostFrames * StepSeconds, OverTheTrench));
	TestTrue(TEXT("set-up: the trench lies between them and there is a way round"),
			 Chosen.Far.X == TrenchX + 1 && Way > 1000.0 && !Setup.Floor->GetPlan().IsFloor(FIntPoint(TrenchX, Chosen.Near.Y)));
	TestTrue(TEXT("**the shield line came round to the player**"), Nearest <= 500.0);
	TestEqual(TEXT("**frames on which one of them was over the trench**"), OverTheTrench, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldSquadGroupTest,
	"Cataclysm.WarField.ASquadInFormationComesRoundALargeGroupAndEachOfItsLineStrikes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The same squad before a group of two by two cells, and the player close behind it, where a place of the line would be under a cart
 * or a tent: within half a minute each Shieldbearer has struck, and a second later each stands within two metres of its place. Before
 * 2027-01-01 about three in ten of those places were ground nobody can stand on. Prints "FIELD SQUAD GROUP".
 */
bool FCataclysmFieldSquadGroupTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;
	using namespace CataclysmSteadyWalkTest;

	FNavigableFloor Setup;
	FIntPoint Before(0, 0);
	FIntPoint Behind(0, 0);
	FIntRect Group;
	for (int32 Seed = 1; Seed <= 12 && Group.Area() == 0; ++Seed)
	{
		TearDown(Setup);
		Setup = Build(Seed, ECataclysmFloorLayout::WarField);
		if (!Setup.IsReady())
		{
			break;
		}
		const FCataclysmFloorPlan& Plan = Setup.Floor->GetPlan();
		const auto IsFreeAt = [&Plan](int32 X, int32 Y) { return Plan.IsFloor(FIntPoint(X, Y)) && !Plan.BarredCells.Contains(FIntPoint(X, Y)); };
		for (const FCataclysmFieldPlaced& One : FCataclysmFieldStanding::For(Plan)->Groups)
		{
			bool bFree = FCataclysmFieldStanding::IsUpright(One.Kind) && One.Cells.Width() == 2 && One.Cells.Height() == 2;
			for (int32 Y = One.Cells.Min.Y - 1; Y <= One.Cells.Max.Y; ++Y)
			{
				bFree = bFree && IsFreeAt(One.Cells.Min.X - 2, Y) && IsFreeAt(One.Cells.Max.X + 1, Y);
			}
			if (bFree)
			{
				Group = One.Cells;
				Before = FIntPoint(Group.Min.X - 2, Group.Min.Y);
				Behind = FIntPoint(Group.Max.X, Group.Min.Y);
				break;
			}
		}
	}
	ON_SCOPE_EXIT { TearDown(Setup); };
	if (!TestTrue(FString::Printf(TEXT("set-up: a navigable field with a group of four cells: %s"), *Setup.Trouble), Setup.IsReady() && Group.Area() == 4))
	{
		return false;
	}
	const FVector HalfACell = 0.5 * (Setup.Floor->WorldOfCell(Before + FIntPoint(0, 1)) - Setup.Floor->WorldOfCell(Before));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmPlayerCharacter* Player = Setup.World->SpawnActor<ACataclysmPlayerCharacter>(ACataclysmPlayerCharacter::StaticClass(),
		Setup.Floor->WorldOfCell(Behind) + HalfACell + FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator, Params);
	if (!TestTrue(TEXT("set-up: a player who can be chased"), Player && MakeItAPlayerToChase(*Setup.World, *Player)))
	{
		return false;
	}
	UClass* const Kinds[] = {ACataclysmShieldbearerCharacter::StaticClass(), ACataclysmShieldbearerCharacter::StaticClass(),
							 ACataclysmShieldbearerCharacter::StaticClass(),
							 ACataclysmDungeonGameMode::ClassFor(ECataclysmDungeonCreature::Centurion).Get()};
	TArray<ACataclysmWarCreatureCharacter*> Squad;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Kinds); ++Index)
	{
		const FVector Wanted = Setup.Floor->WorldOfCell(Before) + HalfACell + FVector(Index < 3 ? 0.0 : -150.0, (Index % 3 - 1) * 150.0, 0.0);
		ACataclysmWarCreatureCharacter* const Member = Cast<ACataclysmWarCreatureCharacter>(Setup.World->SpawnActor<ACataclysmEnemyCharacter>(
			Kinds[Index], Setup.Floor->NearestGroundTo(Wanted, 60.0f) + FVector(0.0, 0.0, 120.0), FRotator::ZeroRotator, Params));
		if (!TestTrue(TEXT("set-up: each of the squad with its brain"), Member && Cast<ACataclysmEnemyController>(Member->GetController())))
		{
			return false;
		}
		Member->PackGroup = 1;
		Member->SightRadiusMultiplier = 6000.0f / FMath::Max(1.0f, Member->SightRadiusCm());
		Member->SetAttackDamage(0.0f);
		Squad.Add(Member);
	}
	const int32 MostFrames = FMath::CeilToInt32(30.0 / StepSeconds);
	const int32 FramesAfter = FMath::CeilToInt32(1.0 / StepSeconds);
	int32 Frames = 0;
	int32 Struck = 0;
	int32 Left = FramesAfter;
	for (; Frames < MostFrames && Left > 0; ++Frames)
	{
		++GFrameCounter;
		Setup.World->Tick(LEVELTICK_All, StepSeconds);
		Struck = 0;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Struck += Squad[Index]->LastAttackUsed != ACataclysmEnemyCharacter::NoAttackYet ? 1 : 0;
		}
		Left -= Struck == 3 ? 1 : 0;
	}
	double Farthest = 0.0;
	int32 WithAPlace = 0;
	int32 UnderTheGroup = 0;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FVector Place;
		if (Squad[Index]->FormationPlaceFor(Player, Place))
		{
			++WithAPlace;
			Farthest = FMath::Max(Farthest, FVector::Dist2D(Place, Squad[Index]->GetActorLocation()));
			UnderTheGroup += Group.Contains(Setup.Floor->CellOfWorld(Place)) ? 1 : 0;
		}
	}
	AddInfo(FString::Printf(TEXT("FIELD SQUAD GROUP: a player behind the group at %s: %d of 3 Shieldbearers struck within %.1f s; then the farthest stood %.0f cm "
								 "from its place, %d had one, %d of them under the group"),
							*Group.ToString(), Struck, Frames * StepSeconds, Farthest, WithAPlace, UnderTheGroup));
	TestEqual(TEXT("**Shieldbearers who struck**"), Struck, 3);
	TestEqual(TEXT("set-up: each has a place"), WithAPlace, 3);
	TestEqual(TEXT("**places under the group**"), UnderTheGroup, 0);
	TestTrue(TEXT("**each stands at its place or beside it**"), Farthest <= 200.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldShotsOverTest,
	"Cataclysm.WarField.AnArcherAndAGunnerShootThePlayerAcrossATrenchAndStayOnTheirSide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An Archer, and then a Gunner, with its own brain, its own sight and a trench between it and the player, 8 metres away: within ten
 * seconds its shot hurts the player, and until then it has stayed on its own side. Prints "FIELD SHOT" for each.
 */
bool FCataclysmFieldShotsOverTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonNavTest;
	using namespace CataclysmSteadyWalkTest;
	using namespace CataclysmTownNavTest;

	for (const ECataclysmDungeonCreature Kind : {ECataclysmDungeonCreature::Archer, ECataclysmDungeonCreature::Gunner})
	{
		FNavigableFloor Setup = Build(1, ECataclysmFloorLayout::WarField);
		ON_SCOPE_EXIT { TearDown(Setup); };
		const TArray<FBreak> Breaks = Setup.IsReady() ? FreeBreaksOf(Setup.Floor->GetPlan()) : TArray<FBreak>();
		if (!TestTrue(FString::Printf(TEXT("set-up: a navigable field with a trench: %s"), *Setup.Trouble), Breaks.Num() > 0))
		{
			return false;
		}
		const FBreak& Chosen = Breaks[Breaks.Num() / 2];
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmPlayerCharacter* Player = Setup.World->SpawnActor<ACataclysmPlayerCharacter>(
			ACataclysmPlayerCharacter::StaticClass(), Setup.Floor->WorldOfCell(Chosen.Far) + FVector(0.0, 0.0, 100.0),
			FRotator::ZeroRotator, Params);
		ACataclysmEnemyCharacter* Shooter = Setup.World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmDungeonGameMode::ClassFor(Kind), Setup.Floor->WorldOfCell(Chosen.Near) + FVector(0.0, 0.0, 100.0),
			FRotator::ZeroRotator, Params);
		if (!TestTrue(TEXT("set-up: a player who can be hurt and a creature that shoots, with its brain"),
					  Player && Shooter && Cast<ACataclysmEnemyController>(Shooter->GetController())
						  && MakeItAPlayerToChase(*Setup.World, *Player)))
		{
			return false;
		}
		Shooter->SetAttackDamage(20.0f);
		const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
		const float HealthWas = Player->GetAbilitySystemComponent()->GetNumericAttribute(Health);
		const FCataclysmFloorPlan& Plan = Setup.Floor->GetPlan();
		const int32 TrenchX = Chosen.Near.X + 1;
		int32 OnTheOtherSide = 0;
		int32 Frames = 0;
		float HealthIs = HealthWas;
		for (; Frames < FMath::CeilToInt32(10.0 / StepSeconds) && HealthIs >= HealthWas; ++Frames)
		{
			++GFrameCounter;
			Setup.World->Tick(LEVELTICK_All, StepSeconds);
			const FIntPoint Cell = Setup.Floor->CellOfWorld(Shooter->GetActorLocation());
			OnTheOtherSide += Cell.X >= TrenchX || !Plan.IsFloor(Cell) ? 1 : 0;
			HealthIs = Player->GetAbilitySystemComponent()->GetNumericAttribute(Health);
		}
		AddInfo(FString::Printf(TEXT("FIELD SHOT: %s from %s to %s over a trench: health %.1f, then %.1f after %.1f s"),
								*Shooter->GetClass()->GetName(), *Chosen.Near.ToString(), *Chosen.Far.ToString(), HealthWas, HealthIs, Frames * StepSeconds));
		TestTrue(TEXT("set-up: the player has health"), HealthWas > 0.0f);
		TestTrue(TEXT("set-up: the trench lies between them"),
				 Chosen.Far.X == TrenchX + 1 && !Plan.IsFloor(FIntPoint(TrenchX, Chosen.Near.Y)));
		TestTrue(TEXT("**its shot crosses the trench and hurts the player**"), HealthIs < HealthWas);
		TestEqual(TEXT("**frames on which it was in or past the trench**"), OnTheOtherSide, 0);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
