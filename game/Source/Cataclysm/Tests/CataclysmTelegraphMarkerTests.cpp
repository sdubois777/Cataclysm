// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"
#include "Tests/CataclysmMarkerMaterialTest.h"

#include <utility>

/**
 * Tests for the ground marker an enemy draws while it winds up.
 *
 * WHAT THESE GUARD. Issue #396. Nothing in the project drew a ground marker of
 * any kind, so the design's wind-up rule -- 0.4 seconds plus radius over 3.5
 * metres per second, which exists so the player can see an area and walk out of
 * it -- was being kept on the timing side and broken on the seeing side.
 *
 * THE ASSERTION THAT MATTERS MOST is that the drawn radius is the ability's own
 * radius. A marker showing a different circle from the one that hurts is worse
 * than no marker at all, because the player would have learnt to trust it. Every
 * size check below compares against the constant the ability's damage uses, not
 * against a number written here.
 */

namespace CataclysmTelegraphTest
{
	/** A world that has begun play, so spawned characters are initialised and
	 *  possessed. Same reason the behaviour and sandbox tests need one. */
	static UWorld* MakeWorldThatHasBegunPlay()
	{
		return CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	}

	/** Metres, so these read the way the design document does. */
	constexpr float M = 100.0f;

	/** Move the world clock without ticking anything. A world built by
	 *  UWorld::CreateWorld is never ticked, so nothing that waits can finish. */
	static void AdvanceWorldClock(UWorld* World, double Seconds)
	{
		World->TimeSeconds += Seconds;
	}

	/**
	 * Something on the player's side for a Brute to attack.
	 *
	 * AN ENEMY CHARACTER RE-TEAMED, NOT ACataclysmPlayerCharacter, and that is
	 * the stand-in CataclysmEnemyBehaviourTests already uses. The player pawn's
	 * ability system lives on its player state, which a synthetic world has no
	 * controller to create, so UCataclysmTargeting cannot see one at all -- a
	 * Brute spawned beside one finds nothing to attack and never winds up.
	 * An enemy character owns its own component and is visible immediately.
	 */
	static ACataclysmEnemyCharacter* SpawnTarget(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Target = World->SpawnActor<ACataclysmEnemyCharacter>(
			Where, FRotator::ZeroRotator);
		if (Target)
		{
			Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			Target->SetHealth(1000.0f);
			Target->SetAttackDamage(0.0f);
		}
		return Target;
	}

	/** How many telegraph markers exist in the world right now. */
	static int32 CountMarkers(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmTelegraphMarker> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				++Count;
			}
		}
		return Count;
	}

	/** The single marker in the world, or null when there is not exactly one. */
	static ACataclysmTelegraphMarker* OnlyMarker(UWorld* World)
	{
		ACataclysmTelegraphMarker* Found = nullptr;
		for (TActorIterator<ACataclysmTelegraphMarker> It(World); It; ++It)
		{
			if (!IsValid(*It))
			{
				continue;
			}
			if (Found)
			{
				return nullptr;
			}
			Found = *It;
		}
		return Found;
	}
}

// --------------------------------------------------------------------------
// The marker itself
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmTelegraphMarkerDrawsBothShapes,
	"Cataclysm.Telegraph.ItDrawsACircleAndALaneAtTheSizesItIsGiven",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTelegraphMarkerDrawsBothShapes::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	AActor* Caster = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("caster"), Caster))
	{
		return false;
	}

	ACataclysmTelegraphMarker* Circle = ACataclysmTelegraphMarker::ShowCircle(
		Caster, FVector::ZeroVector, /*RadiusCm=*/3.5f * M, /*Seconds=*/1.4f);
	if (!TestNotNull(TEXT("a three and a half metre circle is drawn"), Circle))
	{
		return false;
	}

	TestEqual(TEXT("at the radius it was asked for"), Circle->RadiusCm, 3.5f * M);
	TestFalse(TEXT("and it is a circle, not a lane"), Circle->IsLane());

	ACataclysmTelegraphMarker* Lane = ACataclysmTelegraphMarker::ShowLine(
		Caster, FVector::ZeroVector, FVector(10.0f * M, 0.0f, 0.0f),
		/*HalfWidthCm=*/2.1f * M, /*Seconds=*/1.0f);
	if (!TestNotNull(TEXT("a lane is drawn"), Lane))
	{
		return false;
	}

	TestEqual(TEXT("at the half width it was asked for"), Lane->RadiusCm, 2.1f * M);
	TestEqual(TEXT("and reaching exactly as far as it was aimed"),
		Lane->LengthCm, 10.0f * M);
	TestTrue(TEXT("and it is a lane, not a circle"), Lane->IsLane());

	// MEASURED IN THE PLANE. A caster's centre and the point it aimed at sit at
	// different heights, and an unflattened length would be the hypotenuse
	// rather than the ground the lane covers.
	ACataclysmTelegraphMarker* Sloped = ACataclysmTelegraphMarker::ShowLine(
		Caster, FVector(0.0f, 0.0f, 130.0f), FVector(10.0f * M, 0.0f, 0.0f),
		/*HalfWidthCm=*/2.1f * M, /*Seconds=*/1.0f);
	if (!TestNotNull(TEXT("a lane aimed at a different height is drawn"), Sloped))
	{
		return false;
	}
	TestEqual(TEXT("and is still exactly as long across the ground"),
		Sloped->LengthCm, 10.0f * M);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmTelegraphMarkerRefusesWhatIsNotATelegraph,
	"Cataclysm.Telegraph.NothingIsDrawnBelowTheOneMetreFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTelegraphMarkerRefusesWhatIsNotATelegraph::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	AActor* Caster = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("caster"), Caster))
	{
		return false;
	}

	// THE BRUTE'S ORDINARY SLAM IS THE CASE THIS EXISTS FOR. It reaches 0.90
	// metres, which is under the design's one metre floor: a marker smaller than
	// the creature standing in it is not a telegraph, because there is nowhere
	// to walk. So it draws nothing and is read off the creature instead.
	TestNull(TEXT("a slam-sized circle draws nothing"),
		ACataclysmTelegraphMarker::ShowCircle(
			Caster, FVector::ZeroVector,
			ACataclysmBruteCharacter::DesignedMeleeReachCm, 1.0f));

	TestNull(TEXT("and neither does a lane that narrow"),
		ACataclysmTelegraphMarker::ShowLine(
			Caster, FVector::ZeroVector, FVector(10.0f * M, 0.0f, 0.0f),
			ACataclysmBruteCharacter::DesignedMeleeReachCm, 1.0f));

	// UNLESS THE ATTACK SAYS THAT ITS LANE IS NARROW ON PURPOSE.
	TestNotNull(TEXT("a lane 80 cm wide is drawn for an attack that asks for a narrow one"),
		ACataclysmTelegraphMarker::ShowNarrowLine(
			Caster, FVector::ZeroVector, FVector(8.0f * M, 0.0f, 0.0f),
			ACataclysmTelegraphMarker::SmallestLaneHalfWidthCm, 1.0f));
	TestNull(TEXT("and a narrower one is not"),
		ACataclysmTelegraphMarker::ShowNarrowLine(
			Caster, FVector::ZeroVector, FVector(8.0f * M, 0.0f, 0.0f),
			ACataclysmTelegraphMarker::SmallestLaneHalfWidthCm - 1.0f, 1.0f));

	// ONE CENTIMETRE EITHER SIDE OF THE FLOOR, so the boundary itself is
	// checked rather than only a value far below it.
	TestNull(TEXT("a hair under the floor draws nothing"),
		ACataclysmTelegraphMarker::ShowCircle(
			Caster, FVector::ZeroVector,
			ACataclysmTelegraphMarker::SmallestUsefulRadiusCm - 1.0f, 1.0f));

	TestNotNull(TEXT("and exactly at the floor draws"),
		ACataclysmTelegraphMarker::ShowCircle(
			Caster, FVector::ZeroVector,
			ACataclysmTelegraphMarker::SmallestUsefulRadiusCm, 1.0f));

	// A wind-up of no length has nothing to warn about, and a lane of no length
	// is a square patch that says nothing about a direction.
	TestNull(TEXT("a wind-up of no length draws nothing"),
		ACataclysmTelegraphMarker::ShowCircle(
			Caster, FVector::ZeroVector, 3.5f * M, /*Seconds=*/0.0f));

	TestNull(TEXT("a lane aimed at its own feet draws nothing"),
		ACataclysmTelegraphMarker::ShowLine(
			Caster, FVector::ZeroVector, FVector::ZeroVector, 2.1f * M, 1.0f));

	return true;
}

// --------------------------------------------------------------------------
// The Brute, through its controller
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBruteMarksItsStompAndClearsIt,
	"Cataclysm.Telegraph.TheBruteMarksItsStompRingAndTakesItAwayWhenItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBruteMarksItsStompAndClearsIt::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmBruteCharacter* Brute = World->SpawnActor<ACataclysmBruteCharacter>(
		FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("brute"), Brute))
	{
		return false;
	}

	// Well inside the stomp's ring, so the stomp is what it chooses. The rock
	// throw has a minimum range of the melee reach and so is not available here.
	ACataclysmEnemyCharacter* Target = SpawnTarget(World, FVector(1.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("something for it to attack"), Target))
	{
		return false;
	}

	ACataclysmEnemyController* Brain =
		Cast<ACataclysmEnemyController>(Brute->GetController());
	if (!TestNotNull(TEXT("the Brute has a controller"), Brain))
	{
		return false;
	}

	TestEqual(TEXT("nothing is drawn before it decides to do anything"),
		CountMarkers(World), 0);

	Brain->Think();

	if (!TestEqual(TEXT("it starts winding up the stomp"),
		Brain->WindingUpAbility,
		static_cast<int32>(ACataclysmBruteCharacter::StompAbility)))
	{
		return false;
	}

	ACataclysmTelegraphMarker* Marker = OnlyMarker(World);
	if (!TestNotNull(TEXT("and exactly one marker appears"), Marker))
	{
		return false;
	}

	// THE ASSERTION THIS FILE EXISTS FOR. Compared against the constant the
	// stomp's own damage sweep uses, not against a number written here, so the
	// two cannot drift into showing one circle and hurting another.
	TestEqual(TEXT("drawn at the stomp's own radius"),
		Marker->RadiusCm, ACataclysmBruteCharacter::StompRadiusCm);
	TestFalse(TEXT("and it is a circle"), Marker->IsLane());

	// ON THE GROUND, NOT AT THE CREATURE'S MIDDLE. An actor's location is its
	// capsule centre; a marker left there floats at chest height.
	const float HalfHeight = Brute->GetCapsuleComponent()
		? Brute->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	TestEqual(TEXT("and it sits at the creature's feet"),
		static_cast<float>(Marker->GetActorLocation().Z),
		static_cast<float>(Brute->GetActorLocation().Z) - HalfHeight);

	// A SECOND PASS MID-WIND-UP MUST NOT DRAW A SECOND ONE. Think runs four
	// times a second and the stomp winds up for 1.4, so this happens five times
	// in every real telegraph.
	Brain->Think();
	TestEqual(TEXT("a second pass part way through leaves one marker, not two"),
		CountMarkers(World), 1);

	// Past the moment it lands.
	AdvanceWorldClock(World, ACataclysmBruteCharacter::StompWindUpSeconds + 0.1);
	Brain->Think();

	TestEqual(TEXT("the stomp landed"), Brain->AbilitiesUsed, 1);
	TestEqual(TEXT("and its marker was taken away with it"),
		CountMarkers(World), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBruteMarksItsThrowWhereItLands,
	"Cataclysm.Telegraph.TheBruteMarksItsRockThrowAsACircleWhereItWillLand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBruteMarksItsThrowWhereItLands::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmBruteCharacter* Brute = World->SpawnActor<ACataclysmBruteCharacter>(
		FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("brute"), Brute))
	{
		return false;
	}

	// Outside the stomp's ring and inside the throw's range, so the throw is
	// the only ability available.
	const float Distance = 7.0f * M;
	ACataclysmEnemyCharacter* Target = SpawnTarget(World, FVector(Distance, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("something for it to attack"), Target))
	{
		return false;
	}

	ACataclysmEnemyController* Brain =
		Cast<ACataclysmEnemyController>(Brute->GetController());
	if (!TestNotNull(TEXT("the Brute has a controller"), Brain))
	{
		return false;
	}

	Brain->Think();

	if (!TestEqual(TEXT("it starts winding up the rock throw"),
		Brain->WindingUpAbility,
		static_cast<int32>(ACataclysmBruteCharacter::RockThrowAbility)))
	{
		return false;
	}

	ACataclysmTelegraphMarker* Marker = OnlyMarker(World);
	if (!TestNotNull(TEXT("a marker appears"), Marker))
	{
		return false;
	}

	// A CIRCLE, NOT A LANE, BECAUSE THE ROCK IS LOBBED. Issue #459. It was a
	// lane until 2026-08-08, when the throw became an arc. A lobbed rock rises
	// over everything between the creature and its target and endangers only
	// the ground it comes down on, so a lane marked floor on which nothing was
	// going to happen.
	TestFalse(TEXT("it is a circle rather than a lane"), Marker->IsLane());
	TestEqual(TEXT("as wide as the blast where the rock lands"),
		Marker->RadiusCm, ACataclysmBruteCharacter::RockThrowRadiusCm);

	// WHERE IT LANDS, NOT WHERE IT IS THROWN FROM, and this is the assertion
	// that makes the two above worth anything. A circle of exactly the right
	// size drawn at the creature's own feet satisfies both of them and warns
	// the player about entirely the wrong patch of floor.
	//
	// Within a capsule radius of the target, which is as exact as this can be:
	// both characters are pushed apart by their own capsules as they spawn.
	const float ToTarget = FVector::Dist2D(
		Marker->GetActorLocation(), Target->GetActorLocation());
	TestTrue(FString::Printf(
		TEXT("and it is centred on the target (%.0f cm from it)"), ToTarget),
		ToTarget < 100.0f);

	const float ToCreature = FVector::Dist2D(
		Marker->GetActorLocation(), Brute->GetActorLocation());
	TestTrue(FString::Printf(
		TEXT("and nowhere near the creature (%.0f cm of the %.0f cm gap)"),
		ToCreature, Distance),
		ToCreature > Distance * 0.5f);

	return true;
}

/**
 * What the attack is aimed at is the point the marker is drawn at, height and all.
 *
 * WHAT THIS GUARDS. Issue #471. `WindUpAimedAt` is used twice: the marker is drawn
 * at it, and it is handed to the pawn as the point to aim at. It used to be the
 * target's `GetActorLocation()`, which for a character is the CAPSULE CENTRE --
 * 96 cm above the floor for the player. Each marker then flattened it to the
 * floor for its own drawing, and nothing flattened it for the attack. The Brute's
 * lobbed rock therefore ended its flight about a metre above the circle that had
 * been drawn for it, which breaks the rule `docs/DECISIONS.md` states: a
 * telegraphed attack that marks a place must arrive at that place.
 *
 * WHY THE HEIGHT IS CHECKED AGAINST THE CREATURE'S FEET AND NOT AGAINST ZERO.
 * Both characters are spawned at the world origin's height and pushed apart by
 * their own capsules, so the floor in this world is wherever the Brute's feet
 * are. Comparing against zero would pass for the wrong reason.
 *
 * AND WHY IT ALSO CHECKS WHAT IT IS NOT. A test that only asserted "the aim point
 * is at the feet" would pass on a version that aimed at the CREATURE rather than
 * the target. The second half asserts it is horizontally at the target, so both
 * halves have to hold.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmTheAimPointIsOnTheFloorItMarks,
	"Cataclysm.Telegraph.WhatIsAimedAtIsWhereTheMarkerIsDrawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTheAimPointIsOnTheFloorItMarks::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmBruteCharacter* Brute = World->SpawnActor<ACataclysmBruteCharacter>(
		FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("brute"), Brute))
	{
		return false;
	}

	// Outside the stomp's ring and inside the throw's range, so the lobbed rock
	// is the ability that gets chosen and the marker is a circle.
	const float Distance = 7.0f * M;
	ACataclysmEnemyCharacter* Target =
		SpawnTarget(World, FVector(Distance, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("something for it to attack"), Target))
	{
		return false;
	}

	ACataclysmEnemyController* Brain =
		Cast<ACataclysmEnemyController>(Brute->GetController());
	if (!TestNotNull(TEXT("the Brute has a controller"), Brain))
	{
		return false;
	}

	Brain->Think();

	if (!TestEqual(TEXT("it starts winding up the rock throw"),
		Brain->WindingUpAbility,
		static_cast<int32>(ACataclysmBruteCharacter::RockThrowAbility)))
	{
		return false;
	}

	const UCapsuleComponent* BruteCapsule = Brute->GetCapsuleComponent();
	const UCapsuleComponent* TargetCapsule = Target->GetCapsuleComponent();
	if (!TestNotNull(TEXT("the Brute has a capsule"), BruteCapsule)
		|| !TestNotNull(TEXT("the target has a capsule"), TargetCapsule))
	{
		return false;
	}

	// DOUBLE, NOT FLOAT. FVector components are double in Unreal 5 and mixing
	// the two makes TestEqual an ambiguous overload.
	const double FloorZ = Brute->GetActorLocation().Z
		- static_cast<double>(BruteCapsule->GetScaledCapsuleHalfHeight());
	const double TargetCentreZ = Target->GetActorLocation().Z;

	// THE CHECK IS ONLY WORTH ANYTHING IF THE TWO HEIGHTS DIFFER. A target whose
	// capsule centre happened to sit on the floor would satisfy everything below
	// without the flattening existing at all.
	if (!TestTrue(FString::Printf(
			TEXT("the target's centre is above the floor, so there is something "
				 "to get wrong (%.0f cm against %.0f)"), TargetCentreZ, FloorZ),
			TargetCentreZ - FloorZ > 10.0))
	{
		return false;
	}

	TestTrue(FString::Printf(
		TEXT("what it aims at is on the floor (%.1f cm against %.1f)"),
		Brain->WindUpAimedAt.Z, FloorZ),
		FMath::Abs(Brain->WindUpAimedAt.Z - FloorZ) < 1.0);

	TestTrue(FString::Printf(
		TEXT("and not at the target's capsule centre (%.1f cm against %.1f)"),
		Brain->WindUpAimedAt.Z, TargetCentreZ),
		FMath::Abs(Brain->WindUpAimedAt.Z - TargetCentreZ) > 10.0);

	// AND IT IS STILL THE TARGET'S PLACE. Flattening the height must not have
	// moved the point sideways onto the creature.
	const float ToTarget = FVector::Dist2D(
		Brain->WindUpAimedAt, Target->GetActorLocation());
	TestTrue(FString::Printf(
		TEXT("and it is still where the target is standing (%.0f cm from it)"),
		ToTarget),
		ToTarget < 100.0f);

	// THE MARKER AGREES, WHICH IS THE WHOLE POINT. The rock is aimed at
	// WindUpAimedAt and the circle is drawn at it, so if the two ever differ
	// again the attack stops arriving where it was advertised.
	ACataclysmTelegraphMarker* Marker = OnlyMarker(World);
	if (!TestNotNull(TEXT("a marker appears"), Marker))
	{
		return false;
	}

	const double MarkerToAim =
		FVector::Dist(Marker->GetActorLocation(), Brain->WindUpAimedAt);
	TestTrue(FString::Printf(
		TEXT("the marker is drawn at the point the attack is aimed at "
			 "(%.1f cm apart, in all three axes)"), MarkerToAim),
		MarkerToAim < 1.0);

	return true;
}

// --------------------------------------------------------------------------
// The aim point over raised ground -- issue #2878
// --------------------------------------------------------------------------

namespace CataclysmTelegraphTest
{
	/**
	 * The walking surface's height in the tests that lay a floor.
	 *
	 * NOT ZERO, so nothing that assumes the floor is at the world origin can pass
	 * by accident. The figure `CataclysmEffectPlacementTests.cpp` builds at.
	 */
	constexpr float TelegraphTestFloorTopZ = 500.0f;

	/**
	 * How far above the surface it stands on a player's capsule centre is: half
	 * its 192 cm capsule and the 2 cm the engine's character movement keeps under
	 * a capsule.
	 */
	constexpr float TelegraphTestCentreAboveSurfaceCm = 98.0f;

	/**
	 * Where the exit stairs stand along X: seven metres from the creature at the
	 * origin, outside the Brute's stomp ring and inside its throw's range, as in
	 * `WhatIsAimedAtIsWhereTheMarkerIsDrawn`.
	 */
	constexpr float TelegraphTestStairsX = 7.0f * M;

	/** The top of the stairs' highest tier: three tiers, each 20 cm above the one outside it. */
	constexpr float TelegraphTestTopTierZ = TelegraphTestFloorTopZ
		+ ACataclysmDungeonStairs::TierCount * ACataclysmDungeonStairs::TierRiseCm;

	/** Out past the edge of the floor below, which is 40 metres square. */
	constexpr float TelegraphTestPastTheEdgeX = 5000.0f;

	/**
	 * A solid floor 40 metres square and 40 cm thick with its top at
	 * `TelegraphTestFloorTopZ`, world-static and blocking, as the dungeon's ground
	 * is and as `CataclysmAbyssalWardenTests.cpp` builds its own.
	 */
	static AActor* LayTheTelegraphTestFloor(UWorld* World)
	{
		const FVector Middle(0.0f, 0.0f, TelegraphTestFloorTopZ - 20.0f);
		AActor* Floor = World->SpawnActor<AActor>(Middle, FRotator::ZeroRotator);
		if (!Floor)
		{
			return nullptr;
		}

		UBoxComponent* Body = NewObject<UBoxComponent>(Floor);
		Body->InitBoxExtent(FVector(2000.0f, 2000.0f, 20.0f));
		Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Body->SetCollisionObjectType(ECC_WorldStatic);
		Body->SetCollisionResponseToAllChannels(ECR_Block);
		Floor->SetRootComponent(Body);
		Body->RegisterComponent();
		Floor->SetActorLocationAndRotation(Middle, FRotator::ZeroRotator);
		return Floor;
	}

	/**
	 * The game's own exit stairs, standing on that floor at `TelegraphTestStairsX`:
	 * the one raised walking surface a dungeon floor has, 60 cm at its top tier.
	 */
	static ACataclysmDungeonStairs* RaiseTheTelegraphTestStairs(UWorld* World)
	{
		ACataclysmDungeonStairs* Stairs = World->SpawnActor<ACataclysmDungeonStairs>();
		if (Stairs)
		{
			Stairs->PlaceAt(FVector(TelegraphTestStairsX, 0.0f, TelegraphTestFloorTopZ));
		}
		return Stairs;
	}

	/** Stand a character on that floor, or on the stairs, at X: its capsule bottom 2 cm above `SurfaceZ`. */
	static void TelegraphTestStandOn(ACharacter* Body, float X, float SurfaceZ)
	{
		const UCapsuleComponent* Capsule = Body ? Body->GetCapsuleComponent() : nullptr;
		if (Capsule)
		{
			Body->SetActorLocation(FVector(X, 0.0f, SurfaceZ + Capsule->GetScaledCapsuleHalfHeight() + 2.0f));
		}
	}
}

/**
 * A point over raised ground is brought to that ground's surface, not to the
 * creature's own feet inside it.
 *
 * WHAT THIS GUARDS. Issue #2878. `ACataclysmEnemyController::FloorUnder` was the
 * creature's capsule bottom moved under the point's X and Y. With the creature on
 * the floor and its target on the exit stairs' top tier, that put the point 58 cm
 * inside the stairs, and the point is what a lobbed shot lands on and what a
 * creature's burning ground is laid at. It now answers the walking surface under
 * the point, and the creature's feet only where there is none.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorUnderAnswersTheSurfaceUnderThePoint,
	"Cataclysm.Telegraph.APointOverRaisedGroundIsBroughtToItsSurfaceNotToTheCreaturesFeet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorUnderAnswersTheSurfaceUnderThePoint::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	if (!TestNotNull(TEXT("set-up: a floor"), LayTheTelegraphTestFloor(World))
		|| !TestNotNull(TEXT("set-up: the exit stairs on it"), RaiseTheTelegraphTestStairs(World)))
	{
		return false;
	}

	// THE STAIRS ARE WHERE THE TEST PUT THEM, measured by the search itself, so
	// the figures below are about `FloorUnder` and not about the stairs.
	float MeasuredTopZ = 0.0f;
	if (!TestTrue(TEXT("set-up: the search for the floor finds the stairs' top tier"),
				  CataclysmEffectPlacement::FloorSurfaceUnder(
					  World,
					  FVector(TelegraphTestStairsX, 0.0f, TelegraphTestTopTierZ + TelegraphTestCentreAboveSurfaceCm),
					  MeasuredTopZ)))
	{
		return false;
	}
	TestEqual(TEXT("set-up: 60 cm above the floor"), MeasuredTopZ, TelegraphTestTopTierZ, 0.5f);

	// THE CREATURE STANDS ON THE FLOOR.
	ACataclysmEnemyCharacter* Creature = World->SpawnActor<ACataclysmEnemyCharacter>(
		FVector(0.0f, 0.0f, TelegraphTestFloorTopZ + 200.0f), FRotator::ZeroRotator);
	const UCapsuleComponent* CreatureCapsule = Creature ? Creature->GetCapsuleComponent() : nullptr;
	if (!TestNotNull(TEXT("set-up: a creature"), Creature)
		|| !TestNotNull(TEXT("set-up: with a capsule"), CreatureCapsule))
	{
		return false;
	}
	TelegraphTestStandOn(Creature, 0.0f, TelegraphTestFloorTopZ);
	const double CreatureFeetZ =
		Creature->GetActorLocation().Z - CreatureCapsule->GetScaledCapsuleHalfHeight();

	// A TARGET'S CAPSULE CENTRE ON THE TOP TIER: the case the issue names.
	const FVector OverTheStairs(TelegraphTestStairsX, 0.0f,
								TelegraphTestTopTierZ + TelegraphTestCentreAboveSurfaceCm);
	const FVector OnTheStairs = ACataclysmEnemyController::FloorUnder(Creature, OverTheStairs);
	AddInfo(FString::Printf(
		TEXT("FLOORUNDER OVER THE STAIRS: %.1f cm; the top tier is at %.1f and the creature's feet at %.1f"),
		OnTheStairs.Z, TelegraphTestTopTierZ, CreatureFeetZ));

	TestTrue(FString::Printf(
		TEXT("a point over the stairs' top tier is on its surface: %.1f cm against %.1f"),
		OnTheStairs.Z, TelegraphTestTopTierZ),
		FMath::Abs(OnTheStairs.Z - TelegraphTestTopTierZ) <= 0.5);
	TestTrue(FString::Printf(
		TEXT("and not at the creature's own feet inside the stairs: %.1f cm above them"),
		OnTheStairs.Z - CreatureFeetZ),
		OnTheStairs.Z - CreatureFeetZ > 50.0);
	TestTrue(TEXT("and only its height moved"), FVector::Dist2D(OnTheStairs, OverTheStairs) < 0.01);

	// OVER THE OPEN FLOOR, THE FLOOR, which is where the creature's feet nearly
	// were before: the two differ by the 2 cm a capsule stands clear.
	const FVector OverTheFloor(-TelegraphTestStairsX, 0.0f,
							   TelegraphTestFloorTopZ + TelegraphTestCentreAboveSurfaceCm);
	const double OnTheFloorZ = ACataclysmEnemyController::FloorUnder(Creature, OverTheFloor).Z;
	TestTrue(FString::Printf(
		TEXT("a point over the open floor is on its surface: %.1f cm against %.1f"),
		OnTheFloorZ, TelegraphTestFloorTopZ),
		FMath::Abs(OnTheFloorZ - TelegraphTestFloorTopZ) <= 0.5);

	// THE CONTROL: no floor under it, so the creature's own feet, as always. Every
	// test world that builds no geometry lands here, which is why no other test
	// of an aim point moved.
	const FVector OverTheVoid(TelegraphTestPastTheEdgeX, 0.0f,
							  TelegraphTestFloorTopZ + TelegraphTestCentreAboveSurfaceCm);
	const double OverTheVoidZ = ACataclysmEnemyController::FloorUnder(Creature, OverTheVoid).Z;
	TestTrue(FString::Printf(
		TEXT("CONTROL: a point with no floor under it is at the creature's feet: %.2f cm against %.2f"),
		OverTheVoidZ, CreatureFeetZ),
		FMath::Abs(OverTheVoidZ - CreatureFeetZ) <= 0.01);

	return true;
}

/**
 * The Brute's rock, thrown at a target on the exit stairs, is aimed at the top of
 * them and marked there.
 *
 * WHAT THIS ADDS TO THE TEST ABOVE. That one calls `FloorUnder` directly; this
 * says the brain reaches it. `WindUpAimedAt` is what the rock is handed as the
 * point it lands on (`ACataclysmProjectile::Fire` keeps its height as the lob's
 * landing height), so a rock aimed at the creature's own floor height came down
 * 58 cm inside the stairs. Issue #2878.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmARockAimedUpTheStairsIsAimedAtTheirTop,
	"Cataclysm.Telegraph.ARockThrownAtATargetOnTheStairsIsAimedAtTheirTopNotInsideThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmARockAimedUpTheStairsIsAimedAtTheirTop::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	if (!TestNotNull(TEXT("set-up: a floor"), LayTheTelegraphTestFloor(World))
		|| !TestNotNull(TEXT("set-up: the exit stairs on it"), RaiseTheTelegraphTestStairs(World)))
	{
		return false;
	}

	// THE BRUTE ON THE FLOOR AND ITS TARGET ON THE TOP TIER, seven metres apart.
	ACataclysmBruteCharacter* Brute = World->SpawnActor<ACataclysmBruteCharacter>(
		FVector(0.0f, 0.0f, TelegraphTestFloorTopZ + 300.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a Brute"), Brute))
	{
		return false;
	}
	TelegraphTestStandOn(Brute, 0.0f, TelegraphTestFloorTopZ);

	ACataclysmEnemyCharacter* Target = SpawnTarget(
		World, FVector(TelegraphTestStairsX, 0.0f, TelegraphTestTopTierZ + 300.0f));
	if (!TestNotNull(TEXT("set-up: something on the stairs for it to attack"), Target))
	{
		return false;
	}
	TelegraphTestStandOn(Target, TelegraphTestStairsX, TelegraphTestTopTierZ);

	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Brute->GetController());
	if (!TestNotNull(TEXT("set-up: the Brute has a controller"), Brain))
	{
		return false;
	}

	Brain->Think();
	if (!TestEqual(TEXT("set-up: it starts winding up the rock throw"),
				   Brain->WindingUpAbility,
				   static_cast<int32>(ACataclysmBruteCharacter::RockThrowAbility)))
	{
		return false;
	}

	AddInfo(FString::Printf(
		TEXT("THE ROCK UP THE STAIRS: aimed at %.1f cm; the top tier is at %.1f and the Brute's floor at %.1f"),
		Brain->WindUpAimedAt.Z, TelegraphTestTopTierZ, TelegraphTestFloorTopZ));

	TestTrue(FString::Printf(
		TEXT("the rock is aimed at the top of the stairs the target stands on: %.1f cm against %.1f"),
		Brain->WindUpAimedAt.Z, TelegraphTestTopTierZ),
		FMath::Abs(Brain->WindUpAimedAt.Z - TelegraphTestTopTierZ) <= 0.5);
	TestTrue(TEXT("and still at the target's place"),
		FVector::Dist2D(Brain->WindUpAimedAt, Target->GetActorLocation()) < 1.0);

	// AND THE CIRCLE IS DRAWN THERE, just above it, so the place marked and the
	// place the rock comes down agree in height as well as on the map.
	ACataclysmTelegraphMarker* Marker = OnlyMarker(World);
	if (TestNotNull(TEXT("a marker appears"), Marker))
	{
		const double MarkerAboveAim = Marker->GetActorLocation().Z - Brain->WindUpAimedAt.Z;
		TestTrue(FString::Printf(
			TEXT("and the circle is drawn %.0f cm above the point the rock is aimed at: %.2f cm"),
			CataclysmEffectPlacement::LiftCm, MarkerAboveAim),
			FMath::Abs(MarkerAboveAim - CataclysmEffectPlacement::LiftCm) <= 0.5);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmAnInterruptedWindUpTakesItsMarkerWithIt,
	"Cataclysm.Telegraph.AnInterruptedWindUpTakesItsMarkerWithIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAnInterruptedWindUpTakesItsMarkerWithIt::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmBruteCharacter* Brute = World->SpawnActor<ACataclysmBruteCharacter>(
		FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Target = SpawnTarget(World, FVector(1.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("brute"), Brute)
		|| !TestNotNull(TEXT("something for it to attack"), Target))
	{
		return false;
	}

	ACataclysmEnemyController* Brain =
		Cast<ACataclysmEnemyController>(Brute->GetController());
	if (!TestNotNull(TEXT("the Brute has a controller"), Brain))
	{
		return false;
	}

	Brain->Think();
	if (!TestEqual(TEXT("a marker is drawn for the wind-up"),
		CountMarkers(World), 1))
	{
		return false;
	}

	// STUNNING IT IS THE ONE THING THAT ABANDONS A COMMITTED WIND-UP. The
	// attack did not happen, so its warning must not stay on the floor telling
	// the player to leave ground where nothing is going to land. Do that a few
	// times and they stop reading the next one.
	UCataclysmSkillEffects::ApplyStun(Target, Brute, /*Seconds=*/1.0f,
									  /*DamageDealt=*/0.0f,
									  /*bStunIsDesigned=*/true);

	Brain->Think();

	TestEqual(TEXT("the wind-up was abandoned"), Brain->WindingUpAbility, -1);
	TestEqual(TEXT("and its marker went with it"), CountMarkers(World), 0);
	TestEqual(TEXT("and no ability landed"), Brain->AbilitiesUsed, 0);

	return true;
}

// --------------------------------------------------------------------------
// What it is drawn with
//
// WHAT THESE GUARD. Issue #539. Until it, neither mesh had a material at all,
// so both took the engine default, which is lit. A warning that takes the
// room's lighting gets darker exactly when the world does, and section XIII of
// docs/Cataclysm_GDD_v2.md states the telegraph's contrast against each of the
// eight Cataclysm themes on the assumption that it does not.
//
// THE ASSERTION THAT MATTERS MOST is that the material is unlit. The colour
// checks below are worth having, but a lit marker with exactly the right colour
// is still the defect #539 describes.
// --------------------------------------------------------------------------

namespace CataclysmTelegraphTest
{
	/** The colour a component's material was actually given, or black with a
	 *  failed flag when there is no dynamic instance to ask. */
	static bool ColourOf(UMeshComponent* Component, FLinearColor& OutColour)
	{
		if (!Component)
		{
			return false;
		}
		UMaterialInstanceDynamic* Instance =
			Cast<UMaterialInstanceDynamic>(Component->GetMaterial(0));
		if (!Instance)
		{
			return false;
		}
		return Instance->GetVectorParameterValue(
			FMaterialParameterInfo(TEXT("Colour")), OutColour);
	}

	/** How opaque a component's material was actually told to be. */
	static bool OpacityOf(UStaticMeshComponent* Component, float& OutOpacity)
	{
		if (!Component)
		{
			return false;
		}
		UMaterialInstanceDynamic* Instance =
			Cast<UMaterialInstanceDynamic>(Component->GetMaterial(0));
		if (!Instance)
		{
			return false;
		}
		return Instance->GetScalarParameterValue(
			FMaterialParameterInfo(TEXT("Opacity")), OutOpacity);
	}

	/** The designed colour for a hex string, the same conversion the marker
	 *  does. Written out here rather than shared, so a change to the marker's
	 *  conversion is caught rather than followed. */
	static FLinearColor Designed(const TCHAR* Hex)
	{
		return FLinearColor::FromSRGBColor(FColor::FromHex(Hex));
	}

	static bool NearlyEqual(const FLinearColor& A, const FLinearColor& B)
	{
		return A.Equals(B, /*Tolerance=*/1.0f / 255.0f);
	}

	/**
	 * A vector parameter's value on a component's material.
	 *
	 * IT RESOLVES THROUGH THE PARENT MATERIAL when the instance does not
	 * override the parameter, so a parameter the marker never set reads as the
	 * material's own default.
	 */
	static bool VectorOf(UStaticMeshComponent* Component, const TCHAR* Name,
						 FLinearColor& OutValue)
	{
		if (!Component)
		{
			return false;
		}
		UMaterialInstanceDynamic* Instance =
			Cast<UMaterialInstanceDynamic>(Component->GetMaterial(0));
		if (!Instance)
		{
			return false;
		}
		return Instance->GetVectorParameterValue(
			FMaterialParameterInfo(Name), OutValue);
	}

	/** The same for a scalar parameter. */
	static bool ScalarOf(UStaticMeshComponent* Component, const TCHAR* Name,
						 float& OutValue)
	{
		if (!Component)
		{
			return false;
		}
		UMaterialInstanceDynamic* Instance =
			Cast<UMaterialInstanceDynamic>(Component->GetMaterial(0));
		if (!Instance)
		{
			return false;
		}
		return Instance->GetScalarParameterValue(
			FMaterialParameterInfo(Name), OutValue);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmTelegraphMarkerIsDrawnUnlit,
	"Cataclysm.Telegraph.ItIsDrawnWithAnUnlitMaterialSoTheRoomCannotDimIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTelegraphMarkerIsDrawnUnlit::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	AActor* Caster = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("caster"), Caster))
	{
		return false;
	}

	ACataclysmTelegraphMarker* Circle = ACataclysmTelegraphMarker::ShowCircle(
		Caster, FVector::ZeroVector, /*RadiusCm=*/3.5f * M, /*Seconds=*/1.4f);
	if (!TestNotNull(TEXT("a circle is drawn"), Circle))
	{
		return false;
	}

	UStaticMeshComponent* Fill = Circle->GetPatch();
	if (!TestNotNull(TEXT("it has a fill"), Fill))
	{
		return false;
	}

	UMaterialInterface* Material = Fill->GetMaterial(0);
	if (!TestNotNull(TEXT("and the fill has a material at all"), Material))
	{
		return false;
	}

	// THE WHOLE POINT OF ISSUE #539. A lit material would make every contrast
	// figure in section XIII a statement about a swatch rather than about the
	// game.
	TestTrue(TEXT("and that material is unlit, so the room's lighting cannot "
				  "change how bright the warning is"),
		Material->GetShadingModels().HasShadingModel(MSM_Unlit));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmTelegraphMarkerHasARimAroundItsFill,
	"Cataclysm.Telegraph.ItHasANearBlackRimWiderThanItsFill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTelegraphMarkerHasARimAroundItsFill::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	AActor* Caster = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("caster"), Caster))
	{
		return false;
	}

	ACataclysmTelegraphMarker* Circle = ACataclysmTelegraphMarker::ShowCircle(
		Caster, FVector::ZeroVector, /*RadiusCm=*/3.5f * M, /*Seconds=*/1.4f);
	if (!TestNotNull(TEXT("a circle is drawn"), Circle))
	{
		return false;
	}

	UStaticMeshComponent* Fill = Circle->GetPatch();
	UStaticMeshComponent* Rim = Circle->GetEdge();
	if (!TestNotNull(TEXT("it has a fill"), Fill)
		|| !TestNotNull(TEXT("and a rim"), Rim))
	{
		return false;
	}

	TestNotNull(TEXT("the rim has a mesh, so it is actually drawn"),
		Rim->GetStaticMesh().Get());

	// WIDER BY EXACTLY THE DESIGNED RIM, on both axes. Measured in world scale
	// because the rim is deliberately not a child of the fill: a child would
	// inherit the fill's scale and the rim would grow with the marker instead
	// of staying a constant edge.
	// DOUBLES, because a component's scale is an FVector and UE5's FVector is
	// double precision. Mixing the two makes TestEqual ambiguous rather than
	// wrong, which is a compile error and not a silent problem.
	const double ShapeSize = ACataclysmCharacterBase::BasicShapeSize;
	const double ExpectedFill = (3.5 * M * 2.0) / ShapeSize;
	const double ExpectedRim =
		((3.5 * M + ACataclysmTelegraphMarker::OutlineThicknessCm) * 2.0) / ShapeSize;

	TestEqual(TEXT("the fill is the ability's own radius across"),
		Fill->GetComponentScale().X, ExpectedFill, /*Tolerance=*/0.001);
	TestEqual(TEXT("and the rim is one rim thickness wider"),
		Rim->GetComponentScale().X, ExpectedRim, /*Tolerance=*/0.001);
	TestTrue(TEXT("so the rim shows all the way around the fill"),
		Rim->GetComponentScale().X > Fill->GetComponentScale().X);

	// UNDERNEATH, so the fill wins where they overlap rather than the two
	// fighting over the same depth.
	TestTrue(TEXT("and it sits below the fill"),
		Rim->GetRelativeLocation().Z < 0.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmTelegraphMarkerUsesTheDesignedColours,
	"Cataclysm.Telegraph.ItsFillAndRimAreTheColoursTheDesignDocumentStates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTelegraphMarkerUsesTheDesignedColours::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	AActor* Caster = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("caster"), Caster))
	{
		return false;
	}

	// BOTH SHAPES, because each sets its own meshes and scales and could just
	// as easily forget to colour them.
	ACataclysmTelegraphMarker* Circle = ACataclysmTelegraphMarker::ShowCircle(
		Caster, FVector::ZeroVector, /*RadiusCm=*/3.5f * M, /*Seconds=*/1.4f);
	ACataclysmTelegraphMarker* Lane = ACataclysmTelegraphMarker::ShowLine(
		Caster, FVector::ZeroVector, FVector(10.0f * M, 0.0f, 0.0f),
		/*HalfWidthCm=*/2.1f * M, /*Seconds=*/1.0f);
	if (!TestNotNull(TEXT("a circle is drawn"), Circle)
		|| !TestNotNull(TEXT("and a lane"), Lane))
	{
		return false;
	}

	const FLinearColor ExpectedRing =
		Designed(ACataclysmTelegraphMarker::DesignedRingHex);
	const FLinearColor ExpectedRim =
		Designed(ACataclysmTelegraphMarker::DesignedOutlineHex);
	const FLinearColor ExpectedInner =
		Designed(ACataclysmTelegraphMarker::DesignedInnerHex);

	for (ACataclysmTelegraphMarker* Marker : {Circle, Lane})
	{
		const TCHAR* Which = Marker->IsLane() ? TEXT("lane") : TEXT("circle");

		const TArray<UMeshComponent*> Bands = Marker->GetOutlineBands();
		if (!TestEqual(FString::Printf(TEXT("the %s has three outline bands"), Which), Bands.Num(), 3))
		{
			return false;
		}
		FLinearColor Rim;
		FLinearColor Ring;
		FLinearColor Inner;
		if (!TestTrue(FString::Printf(TEXT("the %s's outer ring has a colour"), Which),
					  ColourOf(Bands[0], Rim))
			|| !TestTrue(FString::Printf(TEXT("and the %s's bright ring does"), Which),
						 ColourOf(Bands[1], Ring))
			|| !TestTrue(FString::Printf(TEXT("and the %s's inner line does"), Which),
						 ColourOf(Bands[2], Inner)))
		{
			return false;
		}

		TestTrue(FString::Printf(TEXT("the %s's outer ring is the designed %s"),
			Which, ACataclysmTelegraphMarker::DesignedOutlineHex),
			NearlyEqual(Rim, ExpectedRim));

		TestTrue(FString::Printf(TEXT("the %s's bright ring is the designed %s"),
			Which, ACataclysmTelegraphMarker::DesignedRingHex),
			NearlyEqual(Ring, ExpectedRing));

		TestTrue(FString::Printf(TEXT("the %s's inner line is the designed %s"),
			Which, ACataclysmTelegraphMarker::DesignedInnerHex),
			NearlyEqual(Inner, ExpectedInner));

		// ALL THREE ARE DIFFERENT COLOURS. If the material's parameter were
		// renamed on one side only, every band would silently fall back to the
		// material's default and the rings would stop being rings. Three bands
		// the same colour is a solid disc with extra draw calls.
		TestFalse(FString::Printf(
			TEXT("and the %s's rings are not all the same colour"), Which),
			NearlyEqual(Rim, Ring) || NearlyEqual(Ring, Inner));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmTelegraphMarkerColourCanBeOverriddenLive,
	"Cataclysm.Telegraph.TheFillColourCanBeChangedWithoutARebuild",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTelegraphMarkerColourCanBeOverriddenLive::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	// WHY THIS IS TESTED. The colour was argued twice and settled by looking at
	// it in the sandbox rather than by measurement -- cyan first, then FF3020 on
	// 2026-08-13 once the project owner had seen both. The override is what made
	// that possible, so it is a feature rather than a debugging leftover and is
	// worth holding.
	IConsoleVariable* Variable =
		IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.Telegraph.RingColour"));
	if (!TestNotNull(TEXT("the ring colour console variable exists"), Variable))
	{
		return false;
	}

	const FString Original = Variable->GetString();
	ON_SCOPE_EXIT { Variable->Set(*Original, ECVF_SetByConsole); };

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	AActor* Caster = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("caster"), Caster))
	{
		return false;
	}

	Variable->Set(TEXT("22C9D6"), ECVF_SetByConsole);

	ACataclysmTelegraphMarker* Overridden = ACataclysmTelegraphMarker::ShowCircle(
		Caster, FVector::ZeroVector, /*RadiusCm=*/3.5f * M, /*Seconds=*/1.4f);
	if (!TestNotNull(TEXT("a circle is drawn with the override set"), Overridden))
	{
		return false;
	}

	FLinearColor Ring;
	if (!TestTrue(TEXT("and its bright ring has a colour"),
				  ColourOf(Overridden->GetRing(), Ring)))
	{
		return false;
	}
	TestTrue(TEXT("which is the cyan that was asked for"),
		NearlyEqual(Ring, Designed(TEXT("22C9D6"))));

	// A TYPO PUTS THE DESIGN BACK rather than leaving a marker black or
	// refusing to draw the warning at all. This reads a value a person typed.
	Variable->Set(TEXT("nonsense"), ECVF_SetByConsole);

	ACataclysmTelegraphMarker* Fallback = ACataclysmTelegraphMarker::ShowCircle(
		Caster, FVector(1000.0f, 0.0f, 0.0f), /*RadiusCm=*/3.5f * M, /*Seconds=*/1.4f);
	if (!TestNotNull(TEXT("a circle is still drawn after a bad override"), Fallback))
	{
		return false;
	}

	FLinearColor FallbackRing;
	if (!TestTrue(TEXT("and its bright ring has a colour"),
				  ColourOf(Fallback->GetRing(), FallbackRing)))
	{
		return false;
	}
	TestTrue(TEXT("which is the designed colour, not the typo"),
		NearlyEqual(FallbackRing, Designed(ACataclysmTelegraphMarker::DesignedRingHex)));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmTelegraphMarkerFillIsSeeThroughAndRingsAreNot,
	"Cataclysm.Telegraph.OnlyTheInnermostBandIsSeeThrough",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTelegraphMarkerFillIsSeeThroughAndRingsAreNot::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	// WHAT THIS GUARDS. The project owner asked on 2026-08-13 for the marker to
	// stop reading as a solid plate. The answer was to make only the innermost
	// band see-through and leave the three rings opaque, because a translucent
	// band's contrast against the ground beneath it falls toward 1:1 as it
	// fades. If the rings ever became translucent too, every contrast figure in
	// section XIII of the design document would stop being true and nothing
	// else would notice.
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	AActor* Caster = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("caster"), Caster))
	{
		return false;
	}

	ACataclysmTelegraphMarker* Circle = ACataclysmTelegraphMarker::ShowCircle(
		Caster, FVector::ZeroVector, /*RadiusCm=*/3.5f * M, /*Seconds=*/1.4f);
	if (!TestNotNull(TEXT("a circle is drawn"), Circle))
	{
		return false;
	}

	float FillOpacity = -1.0f;
	if (!TestTrue(TEXT("the innermost band has an opacity set"),
				  OpacityOf(Circle->GetPatch(), FillOpacity)))
	{
		return false;
	}
	TestEqual(TEXT("and it is the designed 0.35, so the ground reads through it"),
		FillOpacity, ACataclysmTelegraphMarker::DesignedFillOpacity, 0.001f);
	TestTrue(TEXT("which is less than fully opaque"), FillOpacity < 1.0f);

	for (auto Band : {std::make_pair(Circle->GetEdge(), TEXT("outer ring")),
					  std::make_pair(Circle->GetRing(), TEXT("bright ring")),
					  std::make_pair(Circle->GetInner(), TEXT("inner line"))})
	{
		float Opacity = -1.0f;
		if (!TestTrue(FString::Printf(TEXT("the %s has an opacity set"), Band.second),
					  OpacityOf(Band.first, Opacity)))
		{
			return false;
		}
		TestEqual(FString::Printf(
			TEXT("and the %s is fully opaque, because it carries the contrast"),
			Band.second), Opacity, 1.0f, 0.001f);
	}

	return true;
}

// --------------------------------------------------------------------------
// The sweeping fill
//
// WHAT THESE GUARD. Issue #544. The design calls a telegraph "a hard-edged
// geometric shape ... with a fill that sweeps as the wind-up runs out", and
// until #544 the fill was a plate at full size for the whole wind-up. It hid
// the floor for longer than it needed to, and it threw away the one thing the
// interior is for, which is saying how much time is left.
//
// The sweep is computed in the material from four parameters the marker sets
// once. Nothing ticks. So what can be checked here is that the four parameters
// carry the right figures, and that the three rings are left out of it -- which
// is what these do. What they cannot check is what the shader draws; that needs
// an eye, and it is step 4 of the issue.
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmTelegraphFillSweeps,
	"Cataclysm.Telegraph.TheFillSweepsOverTheWindUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTelegraphFillSweeps::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	AActor* Caster = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("caster"), Caster))
	{
		return false;
	}

	// The Brute's designed wind-up for a 3.5 metre slam, from the rule in the
	// marker's own header: 0.4 + Radius / 3.5.
	const float WindUp = 1.4f;
	const float Whole = ACataclysmCharacterBase::BasicShapeSize;
	const float Half = Whole * 0.5f;

	// --- a circle sweeps outward from its middle ---------------------------
	ACataclysmTelegraphMarker* Circle = ACataclysmTelegraphMarker::ShowCircle(
		Caster, FVector::ZeroVector, /*RadiusCm=*/3.5f * M, WindUp);
	if (!TestNotNull(TEXT("a circle is drawn"), Circle))
	{
		return false;
	}

	TestEqual(TEXT("the marker kept the wind-up it was drawn for"),
		Circle->WindUpSeconds, WindUp, 0.001f);

	float Duration = -1.0f;
	if (!TestTrue(TEXT("the fill was told how long the wind-up is"),
				  ScalarOf(Circle->GetPatch(), TEXT("SweepDuration"), Duration)))
	{
		return false;
	}
	TestEqual(TEXT("and it is the ability's wind-up, so the fill reaches the "
				   "edge as the attack lands"), Duration, WindUp, 0.001f);

	float StartTime = -1.0f;
	if (!TestTrue(TEXT("the fill was told when the wind-up began"),
				  ScalarOf(Circle->GetPatch(), TEXT("SweepStartTime"), StartTime)))
	{
		return false;
	}
	// Cast because the world's clock is a double and a material parameter is a
	// float. Comparing them without it is an ambiguous overload rather than a
	// precision problem.
	TestEqual(TEXT("and it is the world clock the material's Time node reads"),
		StartTime, static_cast<float>(World->GetTimeSeconds()), 0.05f);

	FLinearColor Origin = FLinearColor::White;
	if (!TestTrue(TEXT("the circle's fill was told where its sweep starts"),
				  VectorOf(Circle->GetPatch(), TEXT("SweepOrigin"), Origin)))
	{
		return false;
	}
	TestEqual(TEXT("a circle sweeps from the middle of the mesh, X"), Origin.R, 0.0f, 0.001f);
	TestEqual(TEXT("a circle sweeps from the middle of the mesh, Y"), Origin.G, 0.0f, 0.001f);

	FLinearColor Reach = FLinearColor::White;
	if (!TestTrue(TEXT("the circle's fill was told how far the sweep goes"),
				  VectorOf(Circle->GetPatch(), TEXT("SweepScale"), Reach)))
	{
		return false;
	}
	// One over the mesh's own half-width on both axes, so the sweep reaches
	// exactly the rim rather than stopping short or running past it.
	TestEqual(TEXT("a circle's sweep reaches the rim across X"),
		Reach.R, 1.0f / Half, 0.0001f);
	TestEqual(TEXT("a circle's sweep reaches the rim across Y"),
		Reach.G, 1.0f / Half, 0.0001f);
	TestEqual(TEXT("and does not sweep through the marker's thickness"),
		Reach.B, 0.0f, 0.0001f);

	// --- a lane sweeps from the caster's end toward the target -------------
	ACataclysmTelegraphMarker* Lane = ACataclysmTelegraphMarker::ShowLine(
		Caster, FVector::ZeroVector, FVector(10.0f * M, 0.0f, 0.0f),
		/*HalfWidthCm=*/1.0f * M, WindUp);
	if (!TestNotNull(TEXT("a lane is drawn"), Lane))
	{
		return false;
	}

	FLinearColor LaneOrigin = FLinearColor::White;
	if (!TestTrue(TEXT("the lane's fill was told where its sweep starts"),
				  VectorOf(Lane->GetPatch(), TEXT("SweepOrigin"), LaneOrigin)))
	{
		return false;
	}
	// NEGATIVE, AND THAT IS THE WHOLE POINT. ShowLine rotates the marker so
	// local +X runs from the caster toward the point aimed at, so the caster's
	// end is at minus half the mesh. A positive value here would sweep the fill
	// backwards, from the target toward the creature.
	TestEqual(TEXT("a lane sweeps from the caster's end of the mesh"),
		LaneOrigin.R, -Half, 0.001f);

	FLinearColor LaneReach = FLinearColor::White;
	if (!TestTrue(TEXT("the lane's fill was told how far the sweep goes"),
				  VectorOf(Lane->GetPatch(), TEXT("SweepScale"), LaneReach)))
	{
		return false;
	}
	TestEqual(TEXT("a lane's sweep reaches the far end over the whole mesh"),
		LaneReach.R, 1.0f / Whole, 0.0001f);
	TestEqual(TEXT("and a lane's width does not decide when a pixel is drawn"),
		LaneReach.G, 0.0f, 0.0001f);

	// --- the fill is a growing disc, not a travelling band -----------------
	//
	// The project owner compared the two on 2026-08-14 and chose the disc: it
	// says how much ground is already committed, where a band says only where
	// its edge is. In the material that is the whole area behind the leading
	// edge, which is a band width of 1.
	for (auto Shape : {std::make_pair(Circle->GetPatch(), TEXT("circle")),
					   std::make_pair(Lane->GetPatch(), TEXT("lane"))})
	{
		float Covered = -1.0f;
		if (!TestTrue(FString::Printf(
				TEXT("the %s's fill was told how much it covers"), Shape.second),
				ScalarOf(Shape.first, TEXT("SweepBand"), Covered)))
		{
			return false;
		}
		TestEqual(FString::Printf(
			TEXT("a %s's fill covers everything behind its leading edge"),
			Shape.second),
			Covered,
			ACataclysmTelegraphMarker::FillCoversEverythingBehindTheEdge,
			0.0001f);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmTelegraphOnlyTheFillSweeps,
	"Cataclysm.Telegraph.OnlyTheFillSweeps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTelegraphOnlyTheFillSweeps::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	// TWO THINGS ABOUT THE THREE BOUNDARY BANDS, AND BOTH MATTER.
	//
	// THEY ARE THERE FROM THE FIRST FRAME. A band that swept in with the fill
	// would mean the player cannot see the edge of the danger until it is
	// nearly too late to leave it, and every contrast figure in section XIII of
	// the design document is about those bands. So their progress is pinned
	// past 1 rather than following the wind-up.
	//
	// AND THEY ARE RINGS, NOT DISCS. This is the one that was wrong for months.
	// The four bands are concentric solid discs stacked smallest-on-top, and
	// each reads as a ring only because the disc above covers its middle -- but
	// the disc above is the see-through fill, so an opaque near-white disc
	// covered every marked area in the game. That is what hid the floor's
	// texture, not the fill's opacity. A band width below 1 is what makes each
	// one hollow.
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	AActor* Caster = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("caster"), Caster))
	{
		return false;
	}

	ACataclysmTelegraphMarker* Circle = ACataclysmTelegraphMarker::ShowCircle(
		Caster, FVector::ZeroVector, /*RadiusCm=*/3.5f * M, /*Seconds=*/1.4f);
	if (!TestNotNull(TEXT("a circle is drawn"), Circle))
	{
		return false;
	}

	const float Radius = 3.5f * M;
	struct FBand { UStaticMeshComponent* Component; const TCHAR* Name;
				   float OwnRadiusCm; float WidthCm; };

	const FBand Bands[] = {
		{ Circle->GetEdge(), TEXT("outer ring"),
		  Radius + ACataclysmTelegraphMarker::OutlineThicknessCm,
		  ACataclysmTelegraphMarker::RimDarkCm },
		{ Circle->GetRing(), TEXT("bright ring"),
		  Radius + ACataclysmTelegraphMarker::RimBrightCm
				 + ACataclysmTelegraphMarker::RimLightCm,
		  ACataclysmTelegraphMarker::RimBrightCm },
		{ Circle->GetInner(), TEXT("inner line"),
		  Radius + ACataclysmTelegraphMarker::RimLightCm,
		  ACataclysmTelegraphMarker::RimLightCm },
	};

	for (const FBand& Band : Bands)
	{
		// Fully drawn from the first frame: the wind-up must not decide when
		// the edge of the danger becomes visible.
		float StartTime = 0.0f;
		float Duration = 0.0f;
		if (!TestTrue(FString::Printf(
				TEXT("the %s's material answers about its progress"), Band.Name),
				ScalarOf(Band.Component, TEXT("SweepStartTime"), StartTime)
					&& ScalarOf(Band.Component, TEXT("SweepDuration"), Duration)))
		{
			continue;
		}
		TestTrue(FString::Printf(
			TEXT("the %s is finished before the wind-up starts, so it is there "
				 "from the first frame. Its start is %.4f and its duration "
				 "%.6f, which must divide to well past 1."),
			Band.Name, StartTime, Duration),
			Duration > 0.0f && (-StartTime) / Duration >= 1.0f);

		// AND HOLLOW. A width of 1 is a solid disc, which is what covered the
		// floor before #544 and is the failure this whole test exists for.
		float Covered = -1.0f;
		if (!TestTrue(FString::Printf(
				TEXT("the %s's material answers about its width"), Band.Name),
				ScalarOf(Band.Component, TEXT("SweepBand"), Covered)))
		{
			continue;
		}
		TestEqual(FString::Printf(
			TEXT("the %s shows only its own %.0f cm of its own %.0f cm radius, "
				 "so the ground inside it is left alone"),
			Band.Name, Band.WidthCm, Band.OwnRadiusCm),
			Covered, Band.WidthCm / Band.OwnRadiusCm, 0.0001f);
		TestTrue(FString::Printf(
			TEXT("which is less than the whole disc, or the %s would be one"),
			Band.Name), Covered < 1.0f);
	}

	// The fill DOES sweep, so this test cannot pass by the sweep being switched
	// off everywhere.
	FLinearColor FillReach = FLinearColor::Black;
	if (!TestTrue(TEXT("the fill's material answers about SweepScale"),
				  VectorOf(Circle->GetPatch(), TEXT("SweepScale"), FillReach)))
	{
		return false;
	}
	TestFalse(TEXT("the fill DOES sweep, so this test is comparing two "
				   "different things rather than zero with zero"),
		FMath::IsNearlyZero(FillReach.R) && FMath::IsNearlyZero(FillReach.G));

	float FillDuration = -1.0f;
	if (!TestTrue(TEXT("the fill's material answers about its duration"),
				  ScalarOf(Circle->GetPatch(), TEXT("SweepDuration"),
						   FillDuration)))
	{
		return false;
	}
	TestEqual(TEXT("and the fill's progress follows the wind-up, unlike the "
				   "three bands above"), FillDuration, 1.4f, 0.001f);

	return true;
}

namespace CataclysmTelegraphTest
{
	/** Whether a mesh built by hand covers `Point`, looking straight down: any of its triangles, in the world's plane. */
	static bool BuiltMeshCovers(UMeshComponent* Component, const FVector& Point)
	{
		UProceduralMeshComponent* Built = Cast<UProceduralMeshComponent>(Component);
		const FProcMeshSection* Section = Built ? Built->GetProcMeshSection(0) : nullptr;
		if (!Section)
		{
			return false;
		}
		const FTransform ToWorld = Built->GetComponentTransform();
		auto Corner = [&](int32 Index)
		{
			const FVector World = ToWorld.TransformPosition(Section->ProcVertexBuffer[Section->ProcIndexBuffer[Index]].Position);
			return FVector2D(World.X - Point.X, World.Y - Point.Y);
		};
		for (int32 First = 0; First + 2 < Section->ProcIndexBuffer.Num(); First += 3)
		{
			const FVector2D A = Corner(First);
			const FVector2D B = Corner(First + 1);
			const FVector2D C = Corner(First + 2);
			const double AB = FVector2D::CrossProduct(A, B);
			const double BC = FVector2D::CrossProduct(B, C);
			const double CA = FVector2D::CrossProduct(C, A);
			// A TRIANGLE WITH NO AREA COVERS NOTHING, and a point on the side two triangles share is covered: in square
			// centimetres, so rounding cannot put it outside both.
			constexpr double Slack = 0.01;
			if (FMath::Abs(AB + BC + CA) > Slack
				&& ((AB >= -Slack && BC >= -Slack && CA >= -Slack) || (AB <= Slack && BC <= Slack && CA <= Slack)))
			{
				return true;
			}
		}
		return false;
	}
}

/**
 * EVERY SHAPE BUT A CIRCLE HAS ITS OUTLINE DRAWN ROUND ITS EDGE, WHERE THE PLAYER CAN SEE IT. Issue #553.
 *
 * A lane's and a cone's three outline bands were given a colour and an opacity and nothing else, and the marker's
 * material draws a mesh told no more than that fully transparent once the world clock runs. So a charge lane and a
 * sweep's cone were a growing see-through fill with no edge. A reach area's bands were drawn, but its dark one lay
 * 2.4 cm below a marker placed 2 cm above the floor.
 *
 * READ AT A CLOCK OF 100 SECONDS, because a test world's own clock reads nought, at which the old bands showed.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmTelegraphOutlineIsDrawnRoundEveryShape,
	"Cataclysm.Telegraph.ALanesAConesAndAReachAreasOutlineIsDrawnRoundItsEdge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTelegraphOutlineIsDrawnRoundEveryShape::RunTest(const FString&)
{
	using namespace CataclysmTelegraphTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	AActor* Caster = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("caster"), Caster))
	{
		return false;
	}

	// ALONG +Y, so an outline that ignored the marker's facing would be found in the wrong place.
	const FVector From(300.0f, 400.0f, 0.0f);
	ACataclysmTelegraphMarker* Lane = ACataclysmTelegraphMarker::ShowLine(
		Caster, From, From + FVector(0.0f, 10.0f * M, 0.0f), /*HalfWidthCm=*/1.0f * M, /*Seconds=*/1.0f);
	ACataclysmTelegraphMarker* Cone = ACataclysmTelegraphMarker::ShowCone(
		Caster, From, FVector(0.0f, 1.0f, 0.0f), /*RadiusCm=*/3.0f * M, /*AngleDegrees=*/120.0f, /*Seconds=*/1.0f);
	// 36 RAYS, ALL 4 M, ROUND AN UNMARKED MIDDLE OF 1.5 M, as the Warlord's volley leaves one round its stone.
	TArray<float> Rays;
	Rays.Init(4.0f * M, 36);
	ACataclysmTelegraphMarker* Reach = ACataclysmTelegraphMarker::ShowReach(Caster, From, Rays, /*Seconds=*/1.0f,
																			 /*InnerRadiusCm=*/1.5f * M);
	if (!TestNotNull(TEXT("a lane is drawn"), Lane) || !TestNotNull(TEXT("a cone is drawn"), Cone)
		|| !TestNotNull(TEXT("a reach area is drawn"), Reach))
	{
		return false;
	}

	// POINTS ON EACH SHAPE'S EDGE AND THE WAY OUT OF IT, in the marker's own axes: +X is the way it faces. The cone's
	// two sides are met half way along, 1.5 m out at 60 degrees either side.
	struct FEdgePoint
	{
		FVector2D On;
		FVector2D Out;
	};
	const double Sine = FMath::Sin(FMath::DegreesToRadians(60.0));
	struct FShape
	{
		const TCHAR* Name;
		ACataclysmTelegraphMarker* Marker;
		TArray<FEdgePoint> Edge;
	};
	const TArray<FShape> Shapes = {
		{TEXT("lane"), Lane,
		 {{FVector2D(500.0, 0.0), FVector2D(1.0, 0.0)}, {FVector2D(-500.0, 0.0), FVector2D(-1.0, 0.0)},
		  {FVector2D(0.0, 100.0), FVector2D(0.0, 1.0)}, {FVector2D(0.0, -100.0), FVector2D(0.0, -1.0)}}},
		{TEXT("cone"), Cone,
		 {{FVector2D(300.0, 0.0), FVector2D(1.0, 0.0)}, {FVector2D(75.0, 150.0 * Sine), FVector2D(-Sine, 0.5)},
		  {FVector2D(75.0, -150.0 * Sine), FVector2D(-Sine, -0.5)}}},
		{TEXT("reach area"), Reach,
		 {{FVector2D(400.0, 0.0), FVector2D(1.0, 0.0)}, {FVector2D(0.0, -400.0), FVector2D(0.0, -1.0)},
		  {FVector2D(150.0, 0.0), FVector2D(-1.0, 0.0)}}},
	};

	// THE MIDDLE OF EACH BAND, OUTWARDS FROM THE EDGE: the light line, the bright ring, the dark rim.
	using Marking = ACataclysmTelegraphMarker;
	const TCHAR* BandNames[] = {TEXT("dark rim"), TEXT("bright ring"), TEXT("light line")};
	const double BandMiddleCm[] = {Marking::RimLightCm + Marking::RimBrightCm + Marking::RimDarkCm * 0.5,
								   Marking::RimLightCm + Marking::RimBrightCm * 0.5, Marking::RimLightCm * 0.5};

	for (const FShape& Shape : Shapes)
	{
		const TArray<UMeshComponent*> Bands = Shape.Marker->GetOutlineBands();
		if (!TestEqual(FString::Printf(TEXT("the %s has three outline bands"), Shape.Name), Bands.Num(), 3))
		{
			return false;
		}
		const FTransform Placed(Shape.Marker->GetActorRotation(), Shape.Marker->GetActorLocation());
		for (int32 Band = 0; Band < 3; ++Band)
		{
			UProceduralMeshComponent* Strip = Cast<UProceduralMeshComponent>(Bands[Band]);
			const FProcMeshSection* Section = Strip ? Strip->GetProcMeshSection(0) : nullptr;
			if (!TestTrue(FString::Printf(TEXT("the %s's %s has a mesh"), Shape.Name, BandNames[Band]),
						  Section != nullptr && Section->ProcVertexBuffer.Num() > 0))
			{
				return false;
			}
			TestTrue(FString::Printf(TEXT("the %s's %s is shown"), Shape.Name, BandNames[Band]), Strip->IsVisible());

			const UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Strip->GetMaterial(0));
			float LeastShown = 1.0f;
			double Lowest = TNumericLimits<double>::Max();
			for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
			{
				LeastShown = FMath::Min(LeastShown, CataclysmMarkerMaterialTest::MarkerMaterialShows(
					Paint, Vertex.Position, CataclysmMarkerMaterialTest::WellIntoAFloorSeconds));
				Lowest = FMath::Min(Lowest, Strip->GetComponentTransform().TransformPosition(Vertex.Position).Z);
			}
			TestEqual(FString::Printf(TEXT("**the %s's %s is drawn opaque once the clock runs**"), Shape.Name,
				BandNames[Band]), LeastShown, 1.0f, 0.0001f);

			// A MARKER IS PLACED `LiftCm` ABOVE THE FLOOR, so a corner that far below it is on the floor or under it.
			TestTrue(FString::Printf(TEXT("**the %s's %s lies above the floor**: its lowest corner is %.2f cm from the "
				"marker, and the floor %.2f cm below it"), Shape.Name, BandNames[Band],
				Lowest - Shape.Marker->GetActorLocation().Z, CataclysmEffectPlacement::LiftCm),
				Lowest > Shape.Marker->GetActorLocation().Z - CataclysmEffectPlacement::LiftCm);

			for (const FEdgePoint& Edge : Shape.Edge)
			{
				// EACH BAND COVERS ITS OWN MIDDLE AND NEITHER OF THE OTHERS', and none covers the ground that hurts.
				for (int32 Other = 0; Other < 3; ++Other)
				{
					const FVector There = Placed.TransformPosition(FVector(Edge.On + Edge.Out * BandMiddleCm[Other], 0.0));
					TestTrue(FString::Printf(TEXT("the %s's %s, and it alone, covers its own width: at %.0f, %.0f, %.0f cm "
						"out"), Shape.Name, BandNames[Band], Edge.On.X, Edge.On.Y, BandMiddleCm[Other]),
						BuiltMeshCovers(Strip, There) == (Other == Band));
				}
				const FVector Within = Placed.TransformPosition(FVector(Edge.On - Edge.Out * 20.0, 0.0));
				TestFalse(FString::Printf(TEXT("**the %s's %s leaves the marked ground alone**, 20 cm inside %.0f, %.0f"),
					Shape.Name, BandNames[Band], Edge.On.X, Edge.On.Y), BuiltMeshCovers(Strip, Within));
			}
		}
	}

	// GROUND THAT HURTS KEEPS NO OUTLINE, as the owner asked on 2026-12-12: a long zone drawn with its own material
	// hides its strips as a round one hides its rings.
	ACataclysmTelegraphMarker* Hurting = ACataclysmTelegraphMarker::ShowGroundHazard(
		Caster, From, From + FVector(0.0f, 8.0f * M, 0.0f), /*RadiusCm=*/1.0f * M, FLinearColor::Red);
	if (!TestNotNull(TEXT("a long hurting zone is marked"), Hurting)
		|| !TestTrue(TEXT("with its own material"), Hurting->bHazardDrawnWithItsOwnMaterial))
	{
		return false;
	}
	for (const UMeshComponent* Band : Hurting->GetOutlineBands())
	{
		TestFalse(TEXT("**a long hurting zone's outline band is hidden**"), Band->IsVisible());
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
