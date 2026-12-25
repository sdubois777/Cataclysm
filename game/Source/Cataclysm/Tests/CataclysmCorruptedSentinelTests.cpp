// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCorruptedSentinelCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Components/BoxComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/UObjectIterator.h"

/**
 * Tests for the Corrupted Sentinel, the fifth of the seven Demonic vertical
 * slice creatures and the only one that cannot move.
 *
 * WHAT THESE GUARD, and each is something the creature can fail at silently:
 *
 * 1. **NOT DEALING A FREE MELEE HIT AT FOURTEEN METRES.** This creature's reach
 *    is its SHOT's range, because that is the distance at which the brain stops
 *    walking and starts attacking. `ACataclysmEnemyCharacter::AttackTarget`
 *    applies direct damage at that reach, so a creature that did not override it
 *    would hit for a full weapon's worth at fourteen metres, through walls,
 *    every two seconds, on top of the bolt it already fired -- and nothing on
 *    screen would say where the damage came from.
 *    `ItsBasicAttackDealsNothingByItself` is that check.
 *
 * 2. THE MORTAR BEING REACHABLE AT ALL. Siege Bolt has a cooldown of zero and
 *    the same fourteen metre range, so if the array put it first the brain would
 *    choose it every time and the mortar would never fire. That is issue #491 on
 *    the Abyssal Warden with the numbers changed.
 *
 * 3. THE CREATURE STAYING PUT. Its designed speed is zero and
 *    `ACataclysmEnemyCharacter` never sets one, so a creature that stopped
 *    setting it would move at Unreal's default 600 and stop being a turret.
 *
 * 4. THE TWO SHOTS BEING DIFFERENT SHAPES. A flat bolt marks a lane and a lobbed
 *    shell marks a circle where it lands, and getting that backwards marks
 *    ground nothing will happen on. Issue #459.
 *
 * WHAT IT IS SEEN TO DO, its body, its movements and the warning of its mortar, is `Cataclysm.SentinelBody.`.
 */

namespace CataclysmSentinelTest
{
	using Sentinel_t = ACataclysmCorruptedSentinelCharacter;

	static UWorld* MakeWorldThatHasBegunPlay()
	{
		return CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	}

	static void TearDown(UWorld* World)
	{
		if (World)
		{
			World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	}

	static ACataclysmCorruptedSentinelCharacter* SpawnSentinel(
		UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<ACataclysmCorruptedSentinelCharacter>(
			ACataclysmCorruptedSentinelCharacter::StaticClass(), Where,
			FRotator::ZeroRotator, Params);
	}

	/** Something on the players' side with health to lose. Spawned far away and
	 *  then moved, because two capsules created at contact distance push each
	 *  other apart. */
	static ACataclysmEnemyCharacter* SpawnTarget(UWorld* World,
												 const FVector& Where)
	{
		ACataclysmEnemyCharacter* Target =
			World->SpawnActor<ACataclysmEnemyCharacter>(
				ACataclysmEnemyCharacter::StaticClass(),
				FVector(30000.0f, 30000.0f, 0.0f), FRotator::ZeroRotator);
		if (!Target)
		{
			return nullptr;
		}
		Target->SetGenericTeamId(
			UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		Target->SetHealth(100000.0f);
		Target->SetActorLocation(Where);
		return Target;
	}

	static float HealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* AbilitySystem =
			UCataclysmTargeting::AbilitySystemOf(Actor);
		if (!AbilitySystem)
		{
			return -1.0f;
		}
		return AbilitySystem->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetHealthAttribute());
	}
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmSentinelCarriesItsDesignedProfile,
	"Cataclysm.Sentinel.ItCarriesItsDesignedProfile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSentinelCarriesItsDesignedProfile::RunTest(const FString&)
{
	using namespace CataclysmSentinelTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmCorruptedSentinelCharacter* Sentinel =
		SpawnSentinel(World, FVector::ZeroVector);
	if (!Sentinel)
	{
		AddError(TEXT("could not spawn a Corrupted Sentinel"));
		return false;
	}

	TestEqual(TEXT("it reaches as far as it shoots"),
		Sentinel->AttackReachCm(), Sentinel_t::SiegeBoltRangeCm);
	TestEqual(TEXT("it shoots on its designed interval"),
		Sentinel->SecondsBetweenAttacks(),
		Sentinel_t::DesignedAttackIntervalSeconds);
	// TWO METRES BEYOND WHAT IT CAN SHOOT, the Succubus's margin, since it began to walk (2026-11-27); it noticed only
	// as far as it shoots while it could not walk.
	TestEqual(TEXT("it notices two metres beyond what it can shoot"),
		Sentinel->SightRadiusCm(), Sentinel_t::SiegeBoltRangeCm + 200.0f);

	// **IT DOES NOT ROAM, AND EVERY OTHER CREATURE DOES.** It walks only toward a
	// player it has noticed (the owner's "Walk everywhere", 2026-11-27).
	TestEqual(TEXT("it does not wander"),
		Sentinel->RoamRadiusCm(), 0.0f);

	TestNotEqual(TEXT("its reach is not the base enemy's"),
		Sentinel->AttackReachCm(), 200.0f);
	TestNotEqual(TEXT("its interval is not the base enemy's"),
		Sentinel->SecondsBetweenAttacks(), 1.5f);

	const UCapsuleComponent* Capsule = Sentinel->GetCapsuleComponent();
	TestEqual(TEXT("its capsule is its designed radius"),
		Capsule->GetScaledCapsuleRadius(), Sentinel_t::SentinelCapsuleRadius);
	TestEqual(TEXT("its capsule is its designed half-height"),
		Capsule->GetScaledCapsuleHalfHeight(),
		Sentinel_t::SentinelCapsuleHalfHeight);

	const UCharacterMovementComponent* Movement =
		Sentinel->GetCharacterMovement();

	// **THE ONE THAT MAKES IT THIS CREATURE.** `ACataclysmEnemyCharacter` never
	// sets MaxWalkSpeed, so a creature that stopped setting it would move at
	// Unreal's default 600 cm/s -- faster than two of the three player classes
	// -- and a turret would quietly become a melee enemy.
	// IT WALKS AT 2.5 M/S SINCE THE OWNER'S "Walk everywhere" OF 2026-11-27; until then this was nought.
	TestEqual(TEXT("it walks at its designed 250 cm/s"), Movement->MaxWalkSpeed, 250.0f);
	TestNotEqual(TEXT("and that is not Unreal's default, which is what a "
					  "creature that forgot to set one would have"),
		Movement->MaxWalkSpeed, 600.0f);

	// BUT IT CAN STILL TURN, which is what lets a rooted creature track a
	// player who circles it.
	TestEqual(TEXT("it turns at its designed rate"),
		Movement->RotationRate.Yaw,
		static_cast<double>(Sentinel_t::DesignedTurnRateDegreesPerSecond));
	TestTrue(TEXT("and that rate is not zero"),
		Movement->RotationRate.Yaw > 0.0);

	// AND IT CARRIES AN ENERGY SHIELD, which no creature built before it does.
	// Read off the live attribute rather than off the constant, because the
	// constant reaching the attribute is the half a header cannot show.
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Sentinel);
	if (!AbilitySystem)
	{
		AddError(TEXT("the creature has no ability system"));
		return false;
	}

	const float Shield = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetEnergyShieldAttribute());

	// AGAINST MAXIMUM HEALTH, WHICH IS WHAT THE SHIELD IS A FRACTION OF.
	// `ApplyStartingAttributes` reads MaxHealth, not the current value, so
	// comparing against the current one would agree at spawn and stop agreeing
	// the moment anything hurt the creature.
	const float MaxHealth = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetMaxHealthAttribute());

	TestTrue(FString::Printf(
			TEXT("it carries an energy shield of %.1f against %.1f maximum "
				 "health"),
			Shield, MaxHealth),
		Shield > 0.0f);
	TestTrue(FString::Printf(
			TEXT("and the shield is its designed fraction of that health: "
				 "%.4f against a designed %.4f"),
			MaxHealth > 0.0f ? Shield / MaxHealth : -1.0f,
			Sentinel_t::DesignedEnergyShieldFraction),
		MaxHealth > 0.0f
		&& FMath::Abs(Shield / MaxHealth
					  - Sentinel_t::DesignedEnergyShieldFraction) < 0.01f);

	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmSentinelOffersItsMortarThenItsBolt,
	"Cataclysm.Sentinel.ItOffersItsMortarThenItsBolt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSentinelOffersItsMortarThenItsBolt::RunTest(const FString&)
{
	using namespace CataclysmSentinelTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmCorruptedSentinelCharacter* Sentinel =
		SpawnSentinel(World, FVector::ZeroVector);
	if (!Sentinel)
	{
		AddError(TEXT("could not spawn a Corrupted Sentinel"));
		return false;
	}

	const TArray<FCataclysmEnemyAbility> Abilities = Sentinel->EnemyAbilities();
	if (Abilities.Num() != 2)
	{
		AddError(FString::Printf(
			TEXT("the Corrupted Sentinel offers %d abilities and its design "
				 "gives it two, Siege Bolt and Brimstone Mortar."),
			Abilities.Num()));
		return false;
	}

	const FCataclysmEnemyAbility& Mortar =
		Abilities[Sentinel_t::BrimstoneMortarAbility];
	const FCataclysmEnemyAbility& Bolt = Abilities[Sentinel_t::SiegeBoltAbility];

	// **THE ORDER, WHICH IS THE WHOLE OF ISSUE #491 APPLIED HERE.**
	// `ChooseAbility` takes the first entry whose range and cooldown fit. Siege
	// Bolt has a cooldown of zero and the same fourteen metre range, so a bolt
	// listed first is the only thing this creature would ever do.
	TestEqual(TEXT("the mortar comes first"),
		Mortar.Name, FName(TEXT("Brimstone Mortar")));
	TestEqual(TEXT("the bolt comes second"),
		Bolt.Name, FName(TEXT("Siege Bolt")));
	TestTrue(TEXT("and the one that comes second is the one with no cooldown, "
				  "which is what makes it the basic attack rather than what "
				  "crowds the other out"),
		Bolt.CooldownSeconds <= 0.0f && Mortar.CooldownSeconds > 0.0f);

	// BOTH ARE PROJECTILES, AND ONE LOBS. A flat shot marks a lane along the
	// way; a lobbed one marks a circle where it lands, because it flies over
	// everything between. Issue #459.
	TestTrue(TEXT("the bolt is a projectile"),
		Bolt.Shape == ECataclysmSkillShape::Projectile);
	TestTrue(TEXT("the mortar is a projectile too"),
		Mortar.Shape == ECataclysmSkillShape::Projectile);
	TestFalse(TEXT("the bolt travels flat, so its marker is a lane"),
		Bolt.bArcsOntoItsTarget);
	TestTrue(TEXT("the mortar lobs, so its marker is a circle where it lands"),
		Mortar.bArcsOntoItsTarget);

	TestEqual(TEXT("the bolt reaches its designed range"),
		Bolt.MaxRangeCm, Sentinel_t::SiegeBoltRangeCm);
	TestEqual(TEXT("and carries its designed radius"),
		Bolt.MarkerRadiusCm, Sentinel_t::SiegeBoltRadiusCm);
	TestEqual(TEXT("and winds up for its designed time"),
		Bolt.WindUpSeconds, Sentinel_t::SiegeBoltWindUpSeconds);

	// A QUICK CAST SINCE ISSUE #2808: half a second and no lane. It was exactly
	// half the 2.0 second attack interval, 1.0 second, with a 2.1 metre lane.
	TestEqual(TEXT("the bolt's wind-up is the quick cast's half second"),
		Bolt.WindUpSeconds, FCataclysmEnemyAbility::QuickCastSeconds);
	TestTrue(TEXT("and it draws no marker"), Bolt.bDrawsNoMarker);
	TestFalse(TEXT("while the mortar, an area, keeps its marker"), Mortar.bDrawsNoMarker);

	// AND IT STILL LEAVES ROOM: the cast is shorter than the interval.
	TestTrue(TEXT("and it is shorter than the interval"),
		Bolt.WindUpSeconds < Sentinel_t::DesignedAttackIntervalSeconds);

	TestEqual(TEXT("the mortar reaches its designed range"),
		Mortar.MaxRangeCm, Sentinel_t::BrimstoneMortarRangeCm);
	TestEqual(TEXT("and marks a circle of its designed radius"),
		Mortar.MarkerRadiusCm, Sentinel_t::BrimstoneMortarRadiusCm);
	TestEqual(TEXT("and warns for its designed telegraph"),
		Mortar.WindUpSeconds, Sentinel_t::BrimstoneMortarWindUpSeconds);
	TestEqual(TEXT("its cooldown is the one really in use, so a console "
				   "override reaches the brain without a rebuild"),
		Mortar.CooldownSeconds,
		Sentinel_t::BrimstoneMortarCooldownSecondsInUse());

	// AND THE MORTAR REFUSES A TARGET STANDING ON TOP OF IT, because below
	// `radius + own body` the circle it marks covers its own feet. Issue #475.
	TestEqual(TEXT("the mortar refuses anything closer than its own blast"),
		Mortar.MinRangeCm, Sentinel_t::BrimstoneMortarMinimumRangeCm);
	TestTrue(TEXT("and that distance is still inside its range, so the ability "
				  "can be used at all"),
		Mortar.MinRangeCm < Mortar.MaxRangeCm);

	// THE BOLT HAS NO MINIMUM, and that is not an oversight: a lane starts at
	// the creature whatever the distance, so there is no circle covering its
	// own feet to avoid.
	TestEqual(TEXT("the bolt has no minimum range, because a lane starts at the "
				   "creature however far it goes"),
		Bolt.MinRangeCm, 0.0f);

	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmSentinelBasicAttackDealsNothingByItself,
	"Cataclysm.Sentinel.ItsBasicAttackDealsNothingByItself",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSentinelBasicAttackDealsNothingByItself::RunTest(const FString&)
{
	using namespace CataclysmSentinelTest;

	// **WHAT THIS EXISTS FOR.** `ACataclysmEnemyCharacter::AttackTarget` applies
	// direct damage, and `ACataclysmEnemyController::Think` calls it whenever a
	// target is inside `AttackReachCm`. This creature's reach is its SHOT's
	// range of fourteen metres, because that is where the brain has to stop
	// walking and start attacking for a creature that cannot walk.
	//
	// So a Corrupted Sentinel that did not override AttackTarget would deal a
	// full weapon's worth of melee damage at fourteen metres, through walls,
	// every two seconds, ON TOP of the bolt it already fired -- and nothing on
	// screen would say where it came from. Its basic attack is Siege Bolt, which
	// is an entry in EnemyAbilities because it is telegraphed.
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmCorruptedSentinelCharacter* Sentinel =
		SpawnSentinel(World, FVector::ZeroVector);
	if (!Sentinel)
	{
		AddError(TEXT("could not spawn a Corrupted Sentinel"));
		return false;
	}
	Sentinel->SetAttackDamage(100.0f);

	// STANDING WELL INSIDE ITS REACH, which is the whole point: at this distance
	// the base class's melee hit would land.
	ACataclysmEnemyCharacter* Target =
		SpawnTarget(World, FVector(500.0f, 0.0f, 0.0f));
	if (!Target)
	{
		AddError(TEXT("could not spawn something to shoot at"));
		return false;
	}

	const float Before = HealthOf(Target);
	if (Before <= 0.0f)
	{
		AddError(TEXT("the target has no health to lose, so this test would "
					  "pass by doing nothing"));
		return false;
	}

	// AND THE CREATURE REALLY WOULD REACH IT, checked rather than assumed. If
	// the reach ever shrank below this distance the assertion after it would
	// pass for the wrong reason.
	TestTrue(FString::Printf(
			TEXT("the target stands %.0f cm away, inside the creature's %.0f cm "
				 "reach"),
			500.0f, Sentinel->AttackReachCm()),
		Sentinel->AttackReachCm() > 500.0f);

	Sentinel->AttackTarget(Target);

	TestEqual(TEXT("the basic attack path deals nothing at all"),
		HealthOf(Target), Before);

	// AND NOTHING WAS FIRED EITHER. AttackTarget is not where the bolt comes
	// from; the ability is.
	TestNull(TEXT("and it fires nothing either, because the bolt is an ability"),
		Sentinel->LastShotFired.Get());

	// THE CONTROL. A plain enemy at the same distance with the same damage DOES
	// hurt the target, which is what says the check above is about this
	// creature's override rather than about the damage pipeline being asleep.
	ACataclysmEnemyCharacter* Ordinary =
		World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(),
			FVector(-500.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!Ordinary)
	{
		AddError(TEXT("could not spawn an ordinary enemy for the control"));
		return false;
	}
	Ordinary->SetAttackDamage(100.0f);
	Ordinary->AttackTarget(Target);

	TestTrue(FString::Printf(
			TEXT("but an ordinary enemy's basic attack does hurt it: %.1f to "
				 "%.1f"),
			Before, HealthOf(Target)),
		HealthOf(Target) < Before);

	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmSentinelFiresTheRightShotForEachAbility,
	"Cataclysm.Sentinel.EachAbilityFiresTheShapeOfShotItMarked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSentinelFiresTheRightShotForEachAbility::RunTest(const FString&)
{
	using namespace CataclysmSentinelTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmCorruptedSentinelCharacter* Sentinel =
		SpawnSentinel(World, FVector::ZeroVector);
	if (!Sentinel)
	{
		AddError(TEXT("could not spawn a Corrupted Sentinel"));
		return false;
	}
	Sentinel->SetAttackDamage(100.0f);

	const FVector Aim =
		Sentinel->GetActorLocation() + FVector(1000.0f, 0.0f, 0.0f);

	// THE BOLT FIRST.
	Sentinel->UseEnemyAbility(Sentinel_t::SiegeBoltAbility, nullptr, Aim);

	ACataclysmProjectile* Bolt = Sentinel->LastShotFired.Get();
	if (!IsValid(Bolt))
	{
		AddError(TEXT("Siege Bolt fired nothing at all"));
		return false;
	}

	// **RadiusCm, NOT BodyRadiusCm, AND THE TWO ARE DIFFERENT THINGS.**
	// `RadiusCm` is what the skill's Radius parameter means -- the half-width it
	// hits along for a piercing shot, or the blast where it stops for one that
	// does not. `BodyRadiusCm` is how wide the flying object itself is, and it
	// stays at the projectile's own 40 cm default unless the shot pierces. An
	// earlier draft of this test asserted the marked radius against
	// `BodyRadiusCm` and failed, reading 40 against 210.
	TestEqual(TEXT("the bolt hits across the lane that was marked"),
		Bolt->RadiusCm, Sentinel_t::SiegeBoltRadiusCm);
	TestEqual(TEXT("and the thing in the air is the ordinary width, because it "
				   "does not pierce"),
		Bolt->BodyRadiusCm, ACataclysmProjectile::DefaultBodyRadiusCm);

	// FLAT, WHICH IS A SPEED AND NO FLIGHT TIME. A projectile given a flight
	// time follows a parabola onto its target and ignores the speed entirely.
	TestEqual(TEXT("it travels flat at its designed speed"),
		Bolt->SpeedCmPerSecond, Sentinel_t::SiegeBoltSpeedCmPerSecond);
	TestEqual(TEXT("and it is not lobbed"), Bolt->FlightSeconds, 0.0f);

	// THEN THE MORTAR.
	Sentinel->UseEnemyAbility(Sentinel_t::BrimstoneMortarAbility, nullptr, Aim);

	ACataclysmProjectile* Shell = Sentinel->LastShotFired.Get();
	if (!IsValid(Shell) || Shell == Bolt)
	{
		AddError(TEXT("Brimstone Mortar fired nothing, or fired the same "
					  "projectile the bolt did"));
		return false;
	}

	TestEqual(TEXT("the shell bursts as wide as the circle that was marked"),
		Shell->RadiusCm, Sentinel_t::BrimstoneMortarRadiusCm);
	TestEqual(TEXT("and the shell in the air is the ordinary width, because it "
				   "does not pierce either"),
		Shell->BodyRadiusCm, ACataclysmProjectile::DefaultBodyRadiusCm);

	// LOBBED, WHICH IS A FLIGHT TIME AND NO SPEED. Issue #465: a ballistic shot
	// has no single speed, so it is given a time and works the rest out.
	TestTrue(FString::Printf(
			TEXT("it is lobbed, spending %.3f s in the air"),
			Shell->FlightSeconds),
		Shell->FlightSeconds > 0.0f);

	// AND THE FLIGHT TIME IS THE ARC, RECOMPUTED. A parabola sags g t^2 / 8
	// below its chord, so a sag of `Arc x range` is in the air for
	// sqrt(8 x Arc x range / g).
	const float RangeCm =
		static_cast<float>(FVector::Dist2D(Sentinel->GetActorLocation(), Aim));
	const float Expected = FMath::Sqrt(
		8.0f * Sentinel_t::BrimstoneMortarApexFraction * RangeCm
		/ ACataclysmProjectile::LobGravityCmPerSecondSquared);

	TestTrue(FString::Printf(
			TEXT("its flight time is the designed arc over %.0f cm: %.4f s "
				 "against %.4f"),
			RangeCm, Shell->FlightSeconds, Expected),
		FMath::Abs(Shell->FlightSeconds - Expected) < 0.01f);

	// AND A SHORTER LOB IS IN THE AIR FOR LESS TIME, which is the whole reason
	// the design states a fraction rather than a time. Issue #474: a stated time
	// made every short throw a near-vertical mortar.
	const FVector Nearer =
		Sentinel->GetActorLocation() + FVector(400.0f, 0.0f, 0.0f);
	TestTrue(TEXT("a shorter lob spends less time in the air than a longer one"),
		Sentinel->BrimstoneMortarFlightSecondsFor(Nearer)
			< Sentinel->BrimstoneMortarFlightSecondsFor(Aim));

	return true;
}

// --------------------------------------------------------------------------
// It walks, and plants to fire. The owner, 2026-11-27: "same thing with corrupted sentinels. I thought we decided they
// should be able to move", and asked to choose, "Walk everywhere".
// --------------------------------------------------------------------------

namespace CataclysmSentinelWalksTest
{
	/** A wall across the X axis at `X`, blocking the visibility channel, the way the projectile tests build one. */
	AActor* SentinelTestWall(UWorld* World, float X)
	{
		AActor* Wall = World->SpawnActor<AActor>(FVector(X, 0.0f, 0.0f), FRotator::ZeroRotator);
		if (!Wall)
		{
			return nullptr;
		}
		UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
		Solid->InitBoxExtent(FVector(20.0f, 500.0f, 500.0f));
		Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Solid->SetCollisionObjectType(ECC_WorldStatic);
		Solid->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Solid);
		Solid->RegisterComponent();
		Wall->SetActorLocation(FVector(X, 0.0f, 0.0f));
		return Wall;
	}

	ACataclysmEnemyController* SentinelBrain(ACataclysmCharacterBase* Sentinel)
	{
		return Sentinel ? Cast<ACataclysmEnemyController>(Sentinel->GetController()) : nullptr;
	}

	int32 SentinelThinks(ACataclysmEnemyController* Brain)
	{
		return Brain ? static_cast<int32>(Brain->Think()) : -1;
	}

	constexpr int32 SentinelChasing = static_cast<int32>(ECataclysmBrainAction::Chasing);
	constexpr int32 SentinelWindingUp = static_cast<int32>(ECataclysmBrainAction::WindingUp);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelClosesAndPlantsTest,
	"Cataclysm.Sentinel.ItClosesFromBeyondItsRangeAndPlantsToFire",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A player it has noticed beyond its 14 metres is walked toward, with no ability begun; the same player within its
 * range, with nothing between them, is fired at: the brain begins a wind-up. CONTROL: the second half is the creature's
 * old behaviour and holds; the first is new. It notices from further than it shoots only on a floor that makes every
 * creature see further, which a Horde dungeon does, so the test raises its sight the same way.
 */
bool FCataclysmSentinelClosesAndPlantsTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelTest;
	using namespace CataclysmSentinelWalksTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmCorruptedSentinelCharacter* Sentinel = SpawnSentinel(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = SpawnTarget(World, FVector(2000.0f, 0.0f, 0.0f));
	ACataclysmEnemyController* Brain = SentinelBrain(Sentinel);
	if (!TestNotNull(TEXT("set-up: a Sentinel"), Sentinel) || !TestNotNull(TEXT("set-up: a target"), Target)
		|| !TestNotNull(TEXT("set-up: the Sentinel has a brain"), Brain))
	{
		return false;
	}
	Sentinel->SightRadiusMultiplier = 2.0f;
	TestTrue(TEXT("set-up: it notices from further than twenty metres"), Sentinel->NoticesFromCm() > 2000.0f);
	TestEqual(TEXT("it walks at 250 cm/s"), Sentinel->GetCharacterMovement()->MaxWalkSpeed, 250.0f);

	// BEYOND ITS RANGE: IT WALKS, AND BEGINS NOTHING.
	TestEqual(TEXT("twenty metres off, it walks toward the player"), SentinelThinks(Brain), SentinelChasing);
	TestEqual(TEXT("and has begun no ability"), Brain->WindingUpAbility, static_cast<int32>(INDEX_NONE));
	TestNull(TEXT("and fired nothing"), Sentinel->LastShotFired.Get());

	// WITHIN ITS RANGE, A CLEAR SHOT: IT PLANTS AND BEGINS TO FIRE.
	Target->SetActorLocation(FVector(1000.0f, 0.0f, 0.0f));
	TestEqual(TEXT("ten metres off with a clear shot, it begins a wind-up"), SentinelThinks(Brain), SentinelWindingUp);
	TestNotEqual(TEXT("of one of its two abilities"), Brain->WindingUpAbility, static_cast<int32>(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelDoesNotFireWalkingTest,
	"Cataclysm.Sentinel.ItDoesNotFireWhileItWalks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * While it walks it is moving and has begun nothing; once it has begun a wind-up it has stopped. The brain stops it
 * before any wind-up (`UseAbilitiesOn`), so a Sentinel is never moving and casting at once. CONTROL: the walking pass
 * shows it really was moving, so "stopped" is a change and not how it always was.
 */
bool FCataclysmSentinelDoesNotFireWalkingTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelTest;
	using namespace CataclysmSentinelWalksTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmCorruptedSentinelCharacter* Sentinel = SpawnSentinel(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = SpawnTarget(World, FVector(2000.0f, 0.0f, 0.0f));
	ACataclysmEnemyController* Brain = SentinelBrain(Sentinel);
	if (!TestNotNull(TEXT("set-up: a Sentinel"), Sentinel) || !TestNotNull(TEXT("set-up: a target"), Target)
		|| !TestNotNull(TEXT("set-up: the Sentinel has a brain"), Brain))
	{
		return false;
	}
	Sentinel->SightRadiusMultiplier = 2.0f;

	if (!TestEqual(TEXT("set-up: twenty metres off, it walks"), SentinelThinks(Brain), SentinelChasing))
	{
		return false;
	}
	// WHAT THE BRAIN DID, NOT A WALK'S STATUS: a world built for a test has no navigation system, so a walk's status is
	// never "moving" there (window cs-w1 measured 0, idle). The brain's own record is read instead, as the coordinating
	// session ruled: a walk ordered and no ability begun.
	const int32 MovesWhileWalking = Brain->MovesOrdered;
	TestTrue(TEXT("CONTROL: walking, it has ordered a walk"), MovesWhileWalking > 0);
	TestEqual(TEXT("and has begun no ability"), Brain->WindingUpAbility, static_cast<int32>(INDEX_NONE));
	TestNull(TEXT("and fired nothing"), Sentinel->LastShotFired.Get());

	Target->SetActorLocation(FVector(1000.0f, 0.0f, 0.0f));
	if (!TestEqual(TEXT("set-up: in range with a clear shot, it begins a wind-up"), SentinelThinks(Brain),
				   SentinelWindingUp))
	{
		return false;
	}
	TestEqual(TEXT("and winding up, it ordered no further walk"), Brain->MovesOrdered, MovesWhileWalking);
	TestNotEqual(TEXT("and stood still: no walk is in progress"), static_cast<int32>(Brain->GetMoveStatus()),
				 static_cast<int32>(EPathFollowingStatus::Moving));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelWalksWhenSightBreaksTest,
	"Cataclysm.Sentinel.ItWalksAgainWhenItsLineOfSightBreaksAndTheGatekeepersMortarDoesNotAsk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A player within its range behind a wall is walked toward, and no ability begins; the wall gone, it plants and fires.
 * CONTROL: the Gatekeeper, whose mortar is "exactly as the Sentinel's", does not ask for a clear shot, so a wall between
 * it and the same player changes nothing for it.
 */
bool FCataclysmSentinelWalksWhenSightBreaksTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelTest;
	using namespace CataclysmSentinelWalksTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmCorruptedSentinelCharacter* Sentinel = SpawnSentinel(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = SpawnTarget(World, FVector(1000.0f, 0.0f, 0.0f));
	ACataclysmEnemyController* Brain = SentinelBrain(Sentinel);
	AActor* Wall = SentinelTestWall(World, 500.0f);
	if (!TestNotNull(TEXT("set-up: a Sentinel"), Sentinel) || !TestNotNull(TEXT("set-up: a target"), Target)
		|| !TestNotNull(TEXT("set-up: the Sentinel has a brain"), Brain) || !TestNotNull(TEXT("set-up: a wall"), Wall))
	{
		return false;
	}

	// THE PLAYER HAS STRUCK IT, so it knows of one it cannot see (issue #3188).
	ACataclysmEnemyController::NoteDamage(Sentinel, Target);
	TestFalse(TEXT("ten metres off behind a wall, it has no clear shot"), Sentinel->HasAClearShotAt(Target));
	TestEqual(TEXT("so it walks toward the player"), SentinelThinks(Brain), SentinelChasing);
	TestEqual(TEXT("and begins no ability"), Brain->WindingUpAbility, static_cast<int32>(INDEX_NONE));

	Wall->Destroy();
	TestTrue(TEXT("the wall gone, it has a clear shot"), Sentinel->HasAClearShotAt(Target));
	TestEqual(TEXT("and plants and begins to fire"), SentinelThinks(Brain), SentinelWindingUp);

	// CONTROL: THE GATEKEEPER DOES NOT ASK.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmGatekeeperCharacter* Gatekeeper = World->SpawnActor<ACataclysmGatekeeperCharacter>(
		ACataclysmGatekeeperCharacter::StaticClass(), FVector(0.0f, 3000.0f, 0.0f), FRotator::ZeroRotator, Params);
	ACataclysmEnemyCharacter* KeepersTarget = SpawnTarget(World, FVector(1000.0f, 3000.0f, 0.0f));
	AActor* KeepersWall = World->SpawnActor<AActor>(FVector(500.0f, 3000.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a Gatekeeper"), Gatekeeper) || !TestNotNull(TEXT("set-up: its target"), KeepersTarget)
		|| !TestNotNull(TEXT("set-up: its wall"), KeepersWall))
	{
		return false;
	}
	UBoxComponent* Solid = NewObject<UBoxComponent>(KeepersWall);
	Solid->InitBoxExtent(FVector(20.0f, 500.0f, 500.0f));
	Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Solid->SetCollisionObjectType(ECC_WorldStatic);
	Solid->SetCollisionResponseToAllChannels(ECR_Block);
	KeepersWall->SetRootComponent(Solid);
	Solid->RegisterComponent();
	KeepersWall->SetActorLocation(FVector(500.0f, 3000.0f, 0.0f));
	TestTrue(TEXT("CONTROL: behind the same wall, the Gatekeeper is not held to a clear shot"),
			 Gatekeeper->HasAClearShotAt(KeepersTarget));
	return true;
}


// --------------------------------------------------------------------------
// It needs room behind it for its own body. The coordinating session's ruling of 2026-12-24.
// --------------------------------------------------------------------------

namespace CataclysmSentinelRoomTest
{
	/** A wall across the X axis whose side towards the creature at X = 0 is at `X`, up to `TopZ`; the creature's middle is at Z = 0. */
	AActor* WallWithItsSideAt(UWorld* World, float X, float TopZ = 500.0f)
	{
		AActor* Wall = CataclysmSentinelWalksTest::SentinelTestWall(World, X + (X < 0.0f ? -20.0f : 20.0f));
		if (Wall)
		{
			const FVector At = Wall->GetActorLocation();
			Wall->SetActorLocation(FVector(At.X, At.Y, TopZ - 500.0f));
		}
		return Wall;
	}

	/** A creature of this kind at the middle, a target ten metres in front of it, and its brain. */
	template <typename Creature_t>
	struct TStage
	{
		Creature_t* Creature = nullptr;
		ACataclysmEnemyCharacter* Target = nullptr;
		ACataclysmEnemyController* Brain = nullptr;

		TStage(UWorld* World, float TargetX)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Creature = World->SpawnActor<Creature_t>(Creature_t::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
			Target = CataclysmSentinelTest::SpawnTarget(World, FVector(TargetX, 0.0f, 0.0f));
			Brain = CataclysmSentinelWalksTest::SentinelBrain(Creature);
		}

		bool IsReady() const { return Creature && Target && Brain; }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelRoomBehindTest,
	"Cataclysm.Sentinel.WithAWallBehindItItWalksUntilItsBodyHasRoomAndThenFires",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** THE BRAIN'S ORDERS ARE READ and the creature is put where they lead: a world built for a test has no navigation to walk on. */
bool FCataclysmSentinelRoomBehindTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelTest;
	using namespace CataclysmSentinelWalksTest;
	using namespace CataclysmSentinelRoomTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	const TStage<ACataclysmCorruptedSentinelCharacter> On(World, 1000.0f);
	if (!TestTrue(TEXT("set-up: a Sentinel, its brain and a target"), On.IsReady())
		|| !TestNotNull(TEXT("set-up: a wall one metre behind its middle"), WallWithItsSideAt(World, -100.0f)))
	{
		return false;
	}
	const FVector Ahead = FVector::ForwardVector;
	TestEqual(TEXT("it needs 165 cm"), On.Creature->NeedsRoomBehindCm, 165.0f);
	TestEqual(TEXT("and 65 are missing"), On.Creature->RoomMissingBehindCm(Ahead), 65.0f, 1.0f);

	const int32 MovesBefore = On.Brain->MovesOrdered;
	TestEqual(TEXT("**IT WALKS TOWARDS ITS TARGET INSTEAD OF FIRING**"), SentinelThinks(On.Brain), SentinelChasing);
	TestTrue(TEXT("a walk was ordered"), On.Brain->MovesOrdered > MovesBefore);
	TestEqual(TEXT("and no ability begun"), On.Brain->WindingUpAbility, static_cast<int32>(INDEX_NONE));
	TestTrue(TEXT("it faces the way it walks"), On.Creature->GetCharacterMovement()->bOrientRotationToMovement);

	On.Creature->SetActorLocation(FVector(55.0f, 0.0f, 0.0f));
	TestEqual(TEXT("with 155 cm behind it, it walks on"), SentinelThinks(On.Brain), SentinelChasing);
	On.Creature->SetActorLocation(FVector(66.0f, 0.0f, 0.0f));
	TestEqual(TEXT("**WITH 166 IT STANDS AND BEGINS TO FIRE**"), SentinelThinks(On.Brain), SentinelWindingUp);

	// DURING A WIND-UP IT DOES NOT MOVE, whatever stands behind it by then.
	const int32 MovesByThen = On.Brain->MovesOrdered;
	On.Creature->SetActorLocation(FVector::ZeroVector);
	TestTrue(TEXT("set-up: its room is missing again"), On.Creature->RoomMissingBehindCm(Ahead) > 60.0f);
	TestEqual(TEXT("**A WIND-UP THAT RUNS GOES ON WHERE IT STANDS**"), SentinelThinks(On.Brain), SentinelWindingUp);
	TestEqual(TEXT("and no walk was ordered"), On.Brain->MovesOrdered, MovesByThen);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelRoomAheadTest,
	"Cataclysm.Sentinel.WhereLessFloorLiesAheadThanIsMissingBehindItStandsAndFires",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Three reasons to stay, one after the other: a low wall ahead which it can see over, a player close in front, and a pin. */
bool FCataclysmSentinelRoomAheadTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelTest;
	using namespace CataclysmSentinelWalksTest;
	using namespace CataclysmSentinelRoomTest;

	for (int32 Reason = 0; Reason < 3; ++Reason)
	{
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { TearDown(World); };
		const TStage<ACataclysmCorruptedSentinelCharacter> On(World, Reason == 1 ? 170.0f : 1000.0f);
		if (!TestTrue(TEXT("set-up: a Sentinel, its brain and a target"), On.IsReady())
			|| !TestNotNull(TEXT("set-up: a wall one metre behind its middle"), WallWithItsSideAt(World, -100.0f)))
		{
			return false;
		}
		if (Reason == 0)
		{
			WallWithItsSideAt(World, 110.0f, /*TopZ=*/-20.0f);
			TestTrue(TEXT("set-up: it sees over the low wall"), On.Creature->HasAClearShotAt(On.Target));
			TestTrue(TEXT("set-up: which it cannot pass"), On.Creature->RoomToward(FVector::ForwardVector, 300.0f) < 115.0f);
		}
		if (Reason == 2 && !TestTrue(TEXT("set-up: it is pinned"), UCataclysmSkillEffects::ApplyPin(On.Target, On.Creature, 5.0f)))
		{
			return false;
		}
		TestTrue(TEXT("set-up: room is missing behind it"), On.Creature->RoomMissingBehindCm(FVector::ForwardVector) > 60.0f);
		const int32 MovesBefore = On.Brain->MovesOrdered;
		const TCHAR* const Why = Reason == 0 ? TEXT("a wall ahead") : Reason == 1 ? TEXT("its target close in front") : TEXT("a pin");
		TestEqual(FString::Printf(TEXT("**IT STANDS AND FIRES**: %s"), Why), SentinelThinks(On.Brain), SentinelWindingUp);
		TestEqual(FString::Printf(TEXT("and no walk was ordered: %s"), Why), On.Brain->MovesOrdered, MovesBefore);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelRoomOthersTest,
	"Cataclysm.Sentinel.NoOtherCreatureAsksForRoomBehindIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The Gatekeeper, which is far larger, before the same wall: it attacks from where it stands, as it did. */
bool FCataclysmSentinelRoomOthersTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelTest;
	using namespace CataclysmSentinelWalksTest;
	using namespace CataclysmSentinelRoomTest;

	for (TObjectIterator<UClass> Kind; Kind; ++Kind)
	{
		if (Kind->IsChildOf(ACataclysmEnemyCharacter::StaticClass()) && !Kind->HasAnyClassFlags(CLASS_Abstract | CLASS_NewerVersionExists))
		{
			TestEqual(FString::Printf(TEXT("what %s needs"), *Kind->GetName()),
					  Kind->GetDefaultObject<ACataclysmEnemyCharacter>()->NeedsRoomBehindCm,
					  Kind->IsChildOf(ACataclysmCorruptedSentinelCharacter::StaticClass()) ? 165.0f : 0.0f);
		}
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	const TStage<ACataclysmGatekeeperCharacter> On(World, 1000.0f);
	if (!TestTrue(TEXT("set-up: a Gatekeeper, its brain and a target"), On.IsReady())
		|| !TestNotNull(TEXT("set-up: a wall one metre behind its middle"), WallWithItsSideAt(World, -100.0f)))
	{
		return false;
	}
	TestEqual(TEXT("nothing is missing behind it"), On.Creature->RoomMissingBehindCm(FVector::ForwardVector), 0.0f);
	TestFalse(TEXT("**IT IS NOT SENT TO WALK**"), On.Brain->WalksOnForRoomBehind(On.Creature, On.Target));
	TestEqual(TEXT("and it is set down as it was wished"), On.Creature->FacingWithRoomBehind(FRotator(0.0f, 30.0f, 0.0f)).Yaw, 30.0, 0.01);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelRoomFacingTest,
	"Cataclysm.Sentinel.ItIsSetDownWithItsBackToTheMostRoom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSentinelRoomFacingTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelTest;
	using namespace CataclysmSentinelRoomTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	const TStage<ACataclysmCorruptedSentinelCharacter> On(World, 1000.0f);
	if (!TestTrue(TEXT("set-up: a Sentinel"), On.IsReady()))
	{
		return false;
	}
	const FRotator Wished = FRotator::ZeroRotator;
	TestEqual(TEXT("CONTROL: with nothing behind it, it faces as wished"), On.Creature->FacingWithRoomBehind(Wished).Yaw, 0.0, 0.01);
	if (!TestNotNull(TEXT("set-up: a wall one metre behind its middle"), WallWithItsSideAt(World, -100.0f)))
	{
		return false;
	}
	const FRotator Facing = On.Creature->FacingWithRoomBehind(Wished);
	TestEqual(TEXT("**TURNED UNTIL ITS BODY HAS ROOM**"), On.Creature->RoomMissingBehindCm(Facing.Vector()), 0.0f, 1.0f);
	TestTrue(TEXT("and no further than it must"), FMath::Abs(FRotator::NormalizeAxis(Facing.Yaw)) < 91.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelNoticesAtSixteenTest,
	"Cataclysm.Sentinel.ItNoticesAPlayerAtSixteenMetresAndWalksInToFireButNotAtEighteen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * It notices a player two metres beyond its 14 metre range, the Succubus's margin, so on an ordinary floor it walks in
 * from 15.9 metres and plants to fire once in range. CONTROL: at 18 metres it notices nobody and walks nowhere. The
 * coordinating session's ruling of 2026-11-27: 16 metres, which keeps groups further apart than it notices.
 */
bool FCataclysmSentinelNoticesAtSixteenTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelTest;
	using namespace CataclysmSentinelWalksTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmCorruptedSentinelCharacter* Sentinel = SpawnSentinel(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = SpawnTarget(World, FVector(1800.0f, 0.0f, 0.0f));
	ACataclysmEnemyController* Brain = SentinelBrain(Sentinel);
	if (!TestNotNull(TEXT("set-up: a Sentinel"), Sentinel) || !TestNotNull(TEXT("set-up: a target"), Target)
		|| !TestNotNull(TEXT("set-up: the Sentinel has a brain"), Brain))
	{
		return false;
	}
	TestEqual(TEXT("it notices at 16 metres on an ordinary floor"), Sentinel->NoticesFromCm(), 1600.0f);

	// CONTROL: EIGHTEEN METRES OFF, IT NOTICES NOBODY.
	TestNotEqual(TEXT("CONTROL: eighteen metres off, it does not walk toward the player"), SentinelThinks(Brain),
				 SentinelChasing);
	TestNull(TEXT("CONTROL: and has no target"), Brain->CurrentTarget.Get());

	// 15.9 METRES OFF: IT NOTICES, AND WALKS IN.
	Target->SetActorLocation(FVector(1590.0f, 0.0f, 0.0f));
	TestEqual(TEXT("15.9 metres off, it walks toward the player"), SentinelThinks(Brain), SentinelChasing);
	TestTrue(TEXT("whom it has noticed"), Brain->CurrentTarget.Get() == Target);
	TestEqual(TEXT("and has begun no ability yet"), Brain->WindingUpAbility, static_cast<int32>(INDEX_NONE));

	// IN ITS RANGE, IT PLANTS AND FIRES.
	Target->SetActorLocation(FVector(1300.0f, 0.0f, 0.0f));
	TestEqual(TEXT("thirteen metres off, it plants and begins to fire"), SentinelThinks(Brain), SentinelWindingUp);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
