// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "AbilitySystem/CataclysmDamageTakenMultiplier.h"
#include "Character/CataclysmPsychicConduitCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmSoulAnchorCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Interface/CataclysmCreaturePanel.h"
#include "Misc/ScopeExit.h"
#include "Save/CataclysmSaveApply.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for the Psyker on the ground: Mind Lash, Hurled Ruin, Psychic Echo and the Soul Anchors, and that it is the
 * Demonic Cataclysm's boss. Issue #3037, slice S4, pull request P1. And in the air (P2): Ascension and the Psychic
 * Conduits, the 31% floor, Dive, Mind Rain and The Fall. The design is `docs/Proposal_Psyker_Boss_Fight.md`.
 *
 * A STAND-IN BODY IN A WORKTREE: the PsykerEpic pack is only in the main checkout, so every test here but the last
 * measures the fight with the placeholder body, and the last reports its art half as skipped there.
 */
namespace CataclysmPsykerTest
{
	using Psyker_t = ACataclysmPsykerCharacter;

	static void TearDown(UWorld* World)
	{
		if (World)
		{
			World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	}

	/** A creature on `Side`, spawned far off and moved, so two capsules never start inside each other. */
	template <typename T = ACataclysmEnemyCharacter>
	static T* SpawnOn(UWorld* World, ECataclysmTeam Side, const FVector& Where, float Health)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		T* Actor = World->SpawnActor<T>(T::StaticClass(), FVector(30000.0f, 30000.0f, 0.0f), FRotator::ZeroRotator,
										Params);
		if (!Actor)
		{
			return nullptr;
		}
		Actor->SetGenericTeamId(UCataclysmTeams::IdFor(Side));
		Actor->SetHealth(Health);
		Actor->SetActorLocation(Where);
		return Actor;
	}

	static float HealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Actor);
		return AbilitySystem ? AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
							 : -1.0f;
	}

	static void WoundTo(ACataclysmEnemyCharacter* Creature, float Health)
	{
		if (UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Creature))
		{
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
		}
	}

	static FCataclysmHitDelivery Plain(bool bCannotBeMitigated = false)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotBeMitigated = bCannotBeMitigated;
		return Delivery;
	}

	static float WhatABlowTakes(AActor* Attacker, AActor* Target, float Damage, bool bCannotBeMitigated = false)
	{
		const float Before = HealthOf(Target);
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Target, Damage, Plain(bCannotBeMitigated));
		return Before - HealthOf(Target);
	}

	/** Kills `Victim` outright with one blow nothing lowers. */
	static void Kill(AActor* Attacker, AActor* Victim)
	{
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Victim, 1.0e9f, Plain(/*bCannotBeMitigated=*/true));
	}

	template <typename T>
	static int32 CountOf(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<T> It(World); It; ++It)
		{
			Count += IsValid(*It) ? 1 : 0;
		}
		return Count;
	}
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerItsAnchorsLetThroughAShareOfABlow,
	"Cataclysm.Psyker.ItsAnchorsLetThroughAShareOfABlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerItsAnchorsLetThroughAShareOfABlow::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// "75% less with every anchor standing, and that share of 75% for fewer": three standing let a quarter through,
	// two a half, one three quarters, none the whole. Through the damage calculation, as a skill's blow arrives.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-300.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}

	constexpr float Blow = 100.0f;
	const float Whole = WhatABlowTakes(Attacker, Boss, Blow);
	if (!TestTrue(TEXT("set-up: before its anchors rise, a plain blow takes something"), Whole > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("before they rise, it lets the whole of a blow through"), Boss->SoulAnchorsDamageTakenShare(), 1.0f);

	TestEqual(TEXT("**it raises the design's three anchors**"), Boss->RaiseSoulAnchors(), Psyker_t::SoulAnchorCount);
	TestEqual(TEXT("and raising them again raises none"), Boss->RaiseSoulAnchors(), 0);
	TestEqual(TEXT("three anchors stand in the world"), CountOf<ACataclysmSoulAnchorCharacter>(World), 3);
	TestEqual(TEXT("and three tethers tie them to it"), Boss->SoulAnchorTethers.Num(), 3);
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Anchor : Boss->SoulAnchors)
	{
		if (!TestTrue(TEXT("each anchor is there"), Anchor.IsValid()))
		{
			return false;
		}
		TestEqual(TEXT("each holds 5% of the Psyker's maximum health"), HealthOf(Anchor.Get()), 5000.0f, 1.0f);
		TestEqual(TEXT("each is on the Psyker's side"), Anchor->GetGenericTeamId(), Boss->GetGenericTeamId());
		TestTrue(TEXT("each pays nothing when broken"), Anchor->bDiesUnpaid);
		TestEqual(TEXT("each stands the design's 12 m from it"),
			FVector::Dist2D(Anchor->GetActorLocation(), Boss->GetActorLocation()),
			static_cast<double>(Psyker_t::SoulAnchorRingRadiusCm), 1.0);
	}

	const float Expected[] = {0.25f, 0.5f, 0.75f, 1.0f};
	for (int32 Broken = 0; Broken <= 3; ++Broken)
	{
		if (Broken > 0)
		{
			Kill(Attacker, Boss->SoulAnchors[Broken - 1].Get());
		}
		const float Share = Expected[Broken];
		TestEqual(*FString::Printf(TEXT("%d standing"), 3 - Broken), Boss->SoulAnchorsStanding(), 3 - Broken);
		TestEqual(*FString::Printf(TEXT("**with %d standing it lets %.2f of a blow through**"), 3 - Broken, Share),
			Boss->SoulAnchorsDamageTakenShare(), Share, 0.0001f);
		TestEqual(*FString::Printf(TEXT("and a blow through the calculation takes %.2f of the whole"), Share),
			WhatABlowTakes(Attacker, Boss, Blow), Whole * Share, Whole * 0.01f);
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerAnchorsAndAPhaseChangeMultiply,
	"Cataclysm.Psyker.AnchorsAndAPhaseChangeMultiplyAndSkipABlowThatCannotBeMitigated",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerAnchorsAndAPhaseChangeMultiply::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// "Reductions multiply": three anchors standing during a phase change let 0.25 x 0.1 of a blow through, and the
	// conduits that rise with phase 2 halve that again, 0.25 x 0.5 x 0.1, and never an immunity. A blow that cannot be
	// mitigated skips them all (E5, 2026-12-04).
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-300.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}

	constexpr float Blow = 1000.0f;
	const float Whole = WhatABlowTakes(Attacker, Boss, Blow);
	// ONE THAT CANNOT BE MITIGATED SKIPS ARMOUR AND RESISTANCE TOO, so it is compared with itself before the anchors and
	// the change, never with a plain blow.
	const float WholeUnmitigated = WhatABlowTakes(Attacker, Boss, Blow, /*bCannotBeMitigated=*/true);
	if (!TestTrue(TEXT("set-up: a plain blow takes something"), Whole > 0.0f))
	{
		return false;
	}

	Boss->RaiseSoulAnchors();
	WoundTo(Boss, 100000.0f * (Psyker_t::PsykerSecondPhaseHealthFraction - 0.01f));
	TestTrue(TEXT("set-up: wounded past 65%, it moves to phase 2"), Boss->CurrentPhase() == 2);
	TestTrue(TEXT("set-up: and is changing phase"), Boss->IsChangingPhase());

	TestEqual(TEXT("set-up: and its three conduits stand"), Boss->PsychicConduitsStanding(), 3);

	TestEqual(TEXT("**three anchors, the conduits and a phase change let 0.0125 of a blow through, multiplied**"),
		Boss->DamageTakenShareFromItsOwnMechanics(), 0.0125f, 0.0001f);
	TestEqual(TEXT("and a blow through the calculation takes that share"), WhatABlowTakes(Attacker, Boss, Blow),
		Whole * 0.0125f, Whole * 0.005f);
	TestTrue(TEXT("never nothing: it stays killable"), WhatABlowTakes(Attacker, Boss, Blow) > 0.0f);

	TestEqual(TEXT("**a blow that cannot be mitigated takes the whole, anchors, conduits and change alike**"),
		WhatABlowTakes(Attacker, Boss, Blow, /*bCannotBeMitigated=*/true), WholeUnmitigated, WholeUnmitigated * 0.01f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerMindLashHitsOnlyInsideItsCone,
	"Cataclysm.Psyker.MindLashHitsOnlyInsideItsCone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerMindLashHitsOnlyInsideItsCone::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Boss)
	{
		AddError(TEXT("could not spawn the Psyker"));
		return false;
	}
	Boss->SetAttackDamage(100.0f);

	const TArray<FCataclysmEnemyAbility> Abilities = Boss->EnemyAbilities();
	if (!TestEqual(TEXT("set-up: it has its three ground attacks and its two in the air"), Abilities.Num(), 5))
	{
		return false;
	}
	const FCataclysmEnemyAbility& Lash = Abilities[Psyker_t::MindLashAbility];
	TestEqual(TEXT("Mind Lash is its Mind Lash"), Lash.Name, FName(TEXT("Mind Lash")));
	TestTrue(TEXT("**it is its basic attack**"), Lash.bIsBasicAttack);
	TestEqual(TEXT("**it is drawn as the design's 120 degree cone**"), Lash.ConeAngleDegrees, 120.0f);
	TestEqual(TEXT("3 m out"), Lash.MarkerRadiusCm, 300.0f);
	TestEqual(TEXT("warned for the rule's 1.26 s at 3 m"), Lash.WindUpSeconds, 0.4f + 3.0f / 3.5f, 0.001f);

	// AIMED ALONG +X. One in front, one behind, one square to its side, one in front but out of reach.
	ACataclysmEnemyCharacter* InFront = SpawnOn(World, ECataclysmTeam::Players, FVector(200.0f, 0.0f, 0.0f), 1000.0f);
	ACataclysmEnemyCharacter* Behind = SpawnOn(World, ECataclysmTeam::Players, FVector(-200.0f, 0.0f, 0.0f), 1000.0f);
	ACataclysmEnemyCharacter* Aside = SpawnOn(World, ECataclysmTeam::Players, FVector(0.0f, 250.0f, 0.0f), 1000.0f);
	ACataclysmEnemyCharacter* TooFar = SpawnOn(World, ECataclysmTeam::Players, FVector(500.0f, 0.0f, 0.0f), 1000.0f);
	if (!InFront || !Behind || !Aside || !TooFar)
	{
		AddError(TEXT("could not spawn the four it could hit"));
		return false;
	}

	Boss->UseEnemyAbility(Psyker_t::MindLashAbility, InFront, FVector(1000.0f, 0.0f, 0.0f));
	TestTrue(TEXT("**the one in front, inside the cone, is hit**"), HealthOf(InFront) < 1000.0f);
	TestEqual(TEXT("**the one behind is not**"), HealthOf(Behind), 1000.0f);
	TestEqual(TEXT("**nor the one square to its side, outside 60 degrees either way**"), HealthOf(Aside), 1000.0f);
	TestEqual(TEXT("nor the one past its 3 m"), HealthOf(TooFar), 1000.0f);

	// AND TURNED THE OTHER WAY, toward where the wind-up was aimed rather than where it faces.
	const float BehindBefore = HealthOf(Behind);
	Boss->UseEnemyAbility(Psyker_t::MindLashAbility, Behind, FVector(-1000.0f, 0.0f, 0.0f));
	TestTrue(TEXT("**aimed behind it, it hits the one behind, whichever way it faces**"),
		HealthOf(Behind) < BehindBefore);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerHurledRuinIsAQuickCastThrownFlat,
	"Cataclysm.Psyker.HurledRuinIsAQuickCastThrownFlat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerHurledRuinIsAQuickCastThrownFlat::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// "No ground marker: the block is seen lifting, then in flight": a flat projectile with a speed, so what it meets
	// on the way stops it, and never the arc of a lobbed one, which flies over walls.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Boss)
	{
		AddError(TEXT("could not spawn the Psyker"));
		return false;
	}

	const FCataclysmEnemyAbility Ruin = Boss->EnemyAbilities()[Psyker_t::HurledRuinAbility];
	TestEqual(TEXT("Hurled Ruin is its Hurled Ruin"), Ruin.Name, FName(TEXT("Hurled Ruin")));
	TestTrue(TEXT("**it draws no ground marker**"), Ruin.bDrawsNoMarker);
	TestFalse(TEXT("and does not arc onto its target"), Ruin.bArcsOntoItsTarget);
	TestTrue(TEXT("it is never thrown at its own feet"),
		Ruin.MinRangeCm > Psyker_t::HurledRuinRadiusCm + Psyker_t::PsykerCapsuleRadius);

	Boss->UseEnemyAbility(Psyker_t::HurledRuinAbility, nullptr, FVector(1000.0f, 0.0f, 0.0f));
	const ACataclysmProjectile* Block = Boss->LastRuinHurled.Get();
	if (!TestNotNull(TEXT("**it throws a block**"), Block))
	{
		return false;
	}
	TestEqual(TEXT("**flat, at its speed**"), Block->SpeedCmPerSecond, Psyker_t::HurledRuinSpeedCmPerSecond);
	TestEqual(TEXT("**with no flight time, so it is not lobbed**"), Block->FlightSeconds, 0.0f);
	TestTrue(TEXT("as a quick cast, drawing no marker of its own"), Block->bQuickCast);
	TestEqual(TEXT("bursting 1.5 m"), Block->RadiusCm, Psyker_t::HurledRuinRadiusCm);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerPsychicEchoErupts,
	"Cataclysm.Psyker.PsychicEchoMarksThePathItsTargetWalkedThenErupts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerPsychicEchoErupts::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector(0.0f, -800.0f, 0.0f), 100000.0f);
	if (!Boss)
	{
		AddError(TEXT("could not spawn the Psyker"));
		return false;
	}
	Boss->SetAttackDamage(100.0f);

	// A WALK ALONG +X: a point far out of the window first, then 3 seconds of walking from 0 to 1000 cm.
	Boss->RememberPathPoint(FVector(-5000.0f, 0.0f, 0.0f), 0.0f);
	for (int32 Step = 0; Step <= 30; ++Step)
	{
		Boss->RememberPathPoint(FVector(Step * 1000.0f / 30.0f, 0.0f, 0.0f), 2.0f + Step * 0.1f);
	}
	TestEqual(TEXT("**what it walked more than 3 seconds ago is forgotten**"), Boss->RememberedPath[0].X, 0.0, 0.01);

	const int32 MarkersBefore = CountOf<ACataclysmTelegraphMarker>(World);
	Boss->BeginEnemyAbilityWindUp(Psyker_t::PsychicEchoAbility, nullptr);
	if (!TestTrue(TEXT("**the glow freezes the path into lanes**"), Boss->EchoLanes.Num() >= 4))
	{
		return false;
	}
	TestEqual(TEXT("**and every lane is drawn**"), CountOf<ACataclysmTelegraphMarker>(World) - MarkersBefore,
		Boss->EchoLanes.Num());
	TestEqual(TEXT("the lanes begin where the remembered walk began"), Boss->EchoLanes[0].Key.X, 0.0, 0.01);
	TestEqual(TEXT("and end where it ended"), Boss->EchoLanes.Last().Value.X, 1000.0, 0.01);
	for (int32 Index = 1; Index < Boss->EchoLanes.Num(); ++Index)
	{
		TestEqual(TEXT("each lane starts where the last ended"),
			FVector::Dist(Boss->EchoLanes[Index].Key, Boss->EchoLanes[Index - 1].Value), 0.0, 0.01);
	}

	// ONE ON THE PATH, ACROSS TWO LANES' JOIN, AND ONE WELL OFF IT.
	const FVector Join = Boss->EchoLanes[0].Value;
	ACataclysmEnemyCharacter* OnThePath =
		SpawnOn(World, ECataclysmTeam::Players, FVector(Join.X, 40.0f, 0.0f), 1000.0f);
	ACataclysmEnemyCharacter* OffThePath = SpawnOn(World, ECataclysmTeam::Players, FVector(500.0f, 400.0f, 0.0f), 1000.0f);
	if (!OnThePath || !OffThePath)
	{
		AddError(TEXT("could not spawn the two it could hit"));
		return false;
	}

	Boss->UseEnemyAbility(Psyker_t::PsychicEchoAbility, nullptr, FVector::ZeroVector);
	const float Taken = 1000.0f - HealthOf(OnThePath);
	TestTrue(TEXT("**the one standing on the path is struck**"), Taken > 0.0f);
	TestEqual(TEXT("**the one off it is not**"), HealthOf(OffThePath), 1000.0f);

	// STRUCK ONCE, though it stands across two lanes: the same blow on a second creature standing on one lane only
	// takes the same.
	ACataclysmEnemyCharacter* OnOneLane =
		SpawnOn(World, ECataclysmTeam::Players, FVector(Boss->EchoLanes.Last().Value.X - 20.0f, -40.0f, 0.0f), 1000.0f);
	if (OnOneLane)
	{
		Boss->UseEnemyAbility(Psyker_t::PsychicEchoAbility, nullptr, FVector::ZeroVector);
		TestEqual(TEXT("**one across two lanes takes one blow, what one on one lane takes**"), Taken,
			1000.0f - HealthOf(OnOneLane), 1.0f);
	}

	TestEqual(TEXT("**every lane is left burning**"), Boss->EchoGroundLeftBurning.Num(), Boss->EchoLanes.Num());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerIsTheDemonicCataclysmsBoss,
	"Cataclysm.Psyker.ItIsTheDemonicCataclysmsBossAndEveryOtherIsTheGatekeeper",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerIsTheDemonicCataclysmsBoss::RunTest(const FString&)
{
	using Mode = ACataclysmDungeonGameMode;

	TestEqual(TEXT("**the Demonic Cataclysm's boss is the Psyker**"), Mode::CataclysmBossClassFor(ECataclysmType::Demonic).Get(),
		ACataclysmPsykerCharacter::StaticClass());
	TestEqual(TEXT("**a boss floor nobody sent keeps the Gatekeeper**"), Mode::CataclysmBossClassFor(ECataclysmType::None).Get(),
		ACataclysmGatekeeperCharacter::StaticClass());
	TestEqual(TEXT("Death's, not built yet, is the Gatekeeper"), Mode::CataclysmBossClassFor(ECataclysmType::Death).Get(),
		ACataclysmGatekeeperCharacter::StaticClass());
	TestEqual(TEXT("War's, not built yet, is the Gatekeeper"), Mode::CataclysmBossClassFor(ECataclysmType::War).Get(),
		ACataclysmGatekeeperCharacter::StaticClass());

	// IT READS THE GATEKEEPER'S ROW, so a saved Gatekeeper must still come back as a Gatekeeper: the Psyker is put
	// back by the dungeon (`ClassToRestore`), never by the row.
	TestEqual(TEXT("it reads the Gatekeeper's archetype row"), GetDefault<ACataclysmPsykerCharacter>()->ArchetypeRow,
		GetDefault<ACataclysmGatekeeperCharacter>()->ArchetypeRow);
	TestEqual(TEXT("**and that row still names the Gatekeeper's class for a save**"),
		FCataclysmSaveApply::ClassForArchetype(GetDefault<ACataclysmGatekeeperCharacter>()->ArchetypeRow).Get(),
		ACataclysmGatekeeperCharacter::StaticClass());

	TestEqual(TEXT("**it is called the Psyker on screen**"),
		UCataclysmCreaturePanel::NameOf(GetDefault<ACataclysmPsykerCharacter>(), nullptr), FString(TEXT("The Psyker")));
	TestEqual(TEXT("its phases begin at 65% and 30%"), GetDefault<ACataclysmPsykerCharacter>()->PhaseHealthFractions,
		TArray<float>{0.65f, 0.30f});
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerItsStrikesLandAsItsWindUpsEnd,
	"Cataclysm.Psyker.ItsStrikesLandAsItsWindUpsEndInItsOwnBody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerItsStrikesLandAsItsWindUpsEnd::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// THE STRIKE AT THE END OF THE WIND-UP, as Dread Cleave's (ruled 2026-12-04): each clip strikes early, so it plays
	// at its authored speed and starts late, by what its strike does not cover.
	TestEqual(TEXT("Mind Lash plays at its authored speed"), Psyker_t::MindLashPlayRate(), 1.0f);
	TestNearlyEqual(TEXT("**Mind Lash starts 0.739 s into its wind-up**"), Psyker_t::MindLashDelaySeconds(),
		Psyker_t::MindLashWindUpSeconds - Psyker_t::MindLashStrikeSeconds, 0.0001f);
	TestNearlyEqual(TEXT("so its strike lands as the wind-up ends"),
		Psyker_t::MindLashDelaySeconds() + Psyker_t::MindLashStrikeSeconds / Psyker_t::MindLashPlayRate(),
		Psyker_t::MindLashWindUpSeconds, 0.0001f);
	TestEqual(TEXT("Hurled Ruin plays at its authored speed"), Psyker_t::HurledRuinPlayRate(), 1.0f);
	TestNearlyEqual(TEXT("**Hurled Ruin starts 0.328 s into its wind-up**"), Psyker_t::HurledRuinDelaySeconds(),
		Psyker_t::HurledRuinWindUpSeconds - Psyker_t::HurledRuinStrikeSeconds, 0.0001f);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 1000.0f);
	if (!Boss)
	{
		AddError(TEXT("could not spawn the Psyker"));
		return false;
	}

	// ITS OWN BODY, from the mesh's measured height, not the Gatekeeper's.
	TestEqual(TEXT("**its capsule is its own half height**"),
		Boss->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), Psyker_t::PsykerCapsuleHalfHeight);
	TestEqual(TEXT("**and its own radius**"), Boss->GetCapsuleComponent()->GetUnscaledCapsuleRadius(),
		Psyker_t::PsykerCapsuleRadius);

	// A WIND-UP THAT STRIKES LATE WAITS TO START ITS CLIP; the echo's cast does not.
	Boss->BeginEnemyAbilityWindUp(Psyker_t::MindLashAbility, nullptr);
	TestEqual(TEXT("**Mind Lash's clip waits to start**"), Boss->PsykerPendingClip,
		static_cast<int32>(Psyker_t::MindLashAbility));
	Boss->BeginEnemyAbilityWindUp(Psyker_t::HurledRuinAbility, nullptr);
	TestEqual(TEXT("**so does Hurled Ruin's**"), Boss->PsykerPendingClip, static_cast<int32>(Psyker_t::HurledRuinAbility));
	Boss->BeginEnemyAbilityWindUp(Psyker_t::PsychicEchoAbility, nullptr);
	TestEqual(TEXT("**the echo's cast does not wait, and drops what was waiting**"), Boss->PsykerPendingClip,
		static_cast<int32>(INDEX_NONE));

	// NO BRAIN WINDING THE CLIP UP: what waits is dropped, never played late.
	Boss->BeginEnemyAbilityWindUp(Psyker_t::MindLashAbility, nullptr);
	Boss->Tick(0.0f);
	TestEqual(TEXT("**a wind-up its brain is not winding up drops its waiting clip**"), Boss->PsykerPendingClip,
		static_cast<int32>(INDEX_NONE));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerWearsThePsykerPack,
	"Cataclysm.Psyker.ItWearsThePsykerPack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerWearsThePsykerPack::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 1000.0f);
	if (!Boss)
	{
		AddError(TEXT("could not spawn the Psyker"));
		return false;
	}
	if (!Boss->ResolveBody())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the PsykerEpic pack is not here, so the Psyker's body and clips cannot be read"));
		return true;
	}
	TestNotNull(TEXT("**its idle is the pack's**"), Boss->IdleAnimation.Get());
	TestNotNull(TEXT("its walk"), Boss->JogAnimation.Get());
	TestNotNull(TEXT("**Mind Lash's clip**"), Boss->MindLashAnimation.Get());
	TestNotNull(TEXT("**Hurled Ruin's clip**"), Boss->HurledRuinAnimation.Get());
	TestNotNull(TEXT("**Psychic Echo's clip**"), Boss->PsychicEchoAnimation.Get());
	TestNotNull(TEXT("its phase change's clip"), Boss->PhaseChangeAnimation.Get());
	TestNotNull(TEXT("**Ascension's clip, FlyingUP**"), Boss->AscensionAnimation.Get());
	TestNotNull(TEXT("**The Fall's clip, FlyingDN**"), Boss->TheFallAnimation.Get());
	TestNotNull(TEXT("its hover"), Boss->HoverAnimation.Get());
	TestNotNull(TEXT("**Dive's clip**"), Boss->DiveAnimation.Get());
	TestNotNull(TEXT("**Mind Rain's clip**"), Boss->MindRainAnimation.Get());
	TestNull(TEXT("and none of the Gatekeeper's attacks"), Boss->CleaveAnimation.Get());
	// THE CLIPS THE STRIKES WERE MEASURED ON: a replaced clip of another length has another strike.
	TestNearlyEqual(TEXT("**Mind Lash's clip is as long as the one measured**"),
		Boss->MindLashAnimation->GetPlayLength(), Psyker_t::MindLashClipSeconds, 0.001f);
	TestNearlyEqual(TEXT("**Hurled Ruin's clip is as long as the one measured**"),
		Boss->HurledRuinAnimation->GetPlayLength(), Psyker_t::HurledRuinClipSeconds, 0.001f);

	// DIVE'S CLIP IS THE ONE MEASURED, so its lowest point is where it was measured.
	TestNearlyEqual(TEXT("**Dive's clip is as long as the one measured**"), Boss->DiveAnimation->GetPlayLength(),
		Psyker_t::DiveClipSeconds, 0.001f);

	WoundTo(Boss, 1000.0f * (Psyker_t::PsykerSecondPhaseHealthFraction - 0.01f));
	Boss->RefreshPhase();
	TestEqual(TEXT("**changing to phase 2, it plays Ascension's clip, FlyingUP**"), Boss->LastPlayedAnimation.Get(),
		Boss->AscensionAnimation.Get());
	return true;
}

// --------------------------------------------------------------------------
// The air phase, pull request P2
// --------------------------------------------------------------------------

namespace CataclysmPsykerTest
{
	/** A Psyker of `Health`, raised into the air by a wound past 65%, with its phase change waited out. */
	static Psyker_t* RisenPsyker(UWorld* World, float Health)
	{
		Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, Health);
		if (!Boss)
		{
			return nullptr;
		}
		WoundTo(Boss, Health * (Psyker_t::PsykerSecondPhaseHealthFraction - 0.01f));
		Boss->PhaseChangeEndsAtSeconds = -1.0f;
		return Boss;
	}

	static void BreakEveryConduit(AActor* Attacker, Psyker_t* Boss)
	{
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Conduit : Boss->PsychicConduits)
		{
			if (Conduit.IsValid())
			{
				Kill(Attacker, Conduit.Get());
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerItRisesAtSixtyFivePercent,
	"Cataclysm.Psyker.ItRisesAtSixtyFivePercentAndItsConduitsHalveWhatItTakes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerItRisesAtSixtyFivePercent::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// "It rises and hovers ... Three Psychic Conduits rise around the room. While any conduit stands, it takes 50% less
	// damage: 50% with one conduit or with all of them, not 50% for each". "Ground attacks stop; air attacks begin".
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-300.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}

	// ON THE GROUND: its ground attacks, its 3 m reach, no conduits.
	const float MeshZOnTheGround = Boss->GetMesh()->GetRelativeLocation().Z;
	TestFalse(TEXT("it starts on the ground"), Boss->bAirborne);
	TestEqual(TEXT("its reach on the ground is Mind Lash's"), Boss->AttackReachCm(), Psyker_t::MindLashRadiusCm);
	TestEqual(TEXT("**on the ground its air attacks are never chosen**"),
		Boss->EnemyAbilities()[Psyker_t::DiveAbility].Phase, Psyker_t::PhaseNeverReached);

	WoundTo(Boss, 100000.0f * (Psyker_t::PsykerSecondPhaseHealthFraction - 0.01f));
	if (!TestTrue(TEXT("**wounded past 65%, it rises**"), Boss->bAirborne))
	{
		return false;
	}
	TestEqual(TEXT("in phase 2"), Boss->CurrentPhase(), 2);
	TestEqual(TEXT("**its mesh is raised by the hover height**"), Boss->GetMesh()->GetRelativeLocation().Z,
		static_cast<double>(MeshZOnTheGround + Psyker_t::PsykerHoverHeightCm), 0.01);
	TestEqual(TEXT("**its reach is the room's, so its brain never walks it**"), Boss->AttackReachCm(),
		Psyker_t::PsykerAirReachCm);

	const TArray<FCataclysmEnemyAbility> Abilities = Boss->EnemyAbilities();
	for (const int32 Ground : {static_cast<int32>(Psyker_t::PsychicEchoAbility),
							   static_cast<int32>(Psyker_t::HurledRuinAbility),
							   static_cast<int32>(Psyker_t::MindLashAbility)})
	{
		TestEqual(*FString::Printf(TEXT("**in the air %s is never chosen**"), *Abilities[Ground].Name.ToString()),
			Abilities[Ground].Phase, Psyker_t::PhaseNeverReached);
	}
	TestEqual(TEXT("**in the air Mind Rain can be chosen**"), Abilities[Psyker_t::MindRainAbility].Phase, 2);
	TestEqual(TEXT("**and Dive**"), Abilities[Psyker_t::DiveAbility].Phase, 2);
	TestTrue(TEXT("Dive is a Movement lane"), Abilities[Psyker_t::DiveAbility].Shape == ECataclysmSkillShape::Movement);
	TestEqual(TEXT("**Dive's line is the design's 4 m wide**"), Abilities[Psyker_t::DiveAbility].MarkerRadiusCm, 200.0f);
	TestEqual(TEXT("**warned for the design's 1.5 s**"), Abilities[Psyker_t::DiveAbility].WindUpSeconds, 1.5f);
	TestEqual(TEXT("**Mind Rain warned for the design's 1.4 s**"), Abilities[Psyker_t::MindRainAbility].WindUpSeconds,
		1.4f);

	TestEqual(TEXT("**three conduits rise**"), CountOf<ACataclysmPsychicConduitCharacter>(World),
		Psyker_t::PsychicConduitCount);
	TestEqual(TEXT("and none of them is taken for an anchor"), CountOf<ACataclysmSoulAnchorCharacter>(World),
		Boss->SoulAnchorsRaised > 0 ? Psyker_t::SoulAnchorCount : 0);
	TestEqual(TEXT("three tethers tie them to it"), Boss->PsychicConduitTethers.Num(), 3);
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Conduit : Boss->PsychicConduits)
	{
		if (!TestTrue(TEXT("each conduit is there"), Conduit.IsValid()))
		{
			return false;
		}
		TestEqual(TEXT("each holds 5% of the Psyker's maximum health"), HealthOf(Conduit.Get()), 5000.0f, 1.0f);
		TestTrue(TEXT("each pays nothing when broken"), Conduit->bDiesUnpaid);
		TestEqual(TEXT("each stands 12 m from it"),
			FVector::Dist2D(Conduit->GetActorLocation(), Boss->GetActorLocation()),
			static_cast<double>(Psyker_t::PsychicConduitRingRadiusCm), 1.0);
	}

	// "50% WITH ONE CONDUIT OR WITH ALL OF THEM": the same half with three, two and one standing.
	for (int32 Broken = 0; Broken < 3; ++Broken)
	{
		if (Broken > 0)
		{
			Kill(Attacker, Boss->PsychicConduits[Broken - 1].Get());
		}
		TestEqual(*FString::Printf(TEXT("**with %d standing it lets half of a blow through**"), 3 - Broken),
			Boss->PsychicConduitsDamageTakenShare(), 0.5f, 0.0001f);
	}
	TestTrue(TEXT("with one still standing it is still in the air"), Boss->bAirborne);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerItsFloorHoldsUntilItFalls,
	"Cataclysm.Psyker.ItsHealthCannotFallBelowThirtyOnePercentUntilItFalls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerItsFloorHoldsUntilItFalls::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// "While it is in the air its health cannot fall below 31%; damage past that is lost. So the third phase always
	// begins on the ground, after The Fall, and a player cannot skip the conduits by dealing damage."
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-300.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}

	// ONE BLOW FROM FULL HEALTH THAT WOULD KILL IT TEN THOUSAND TIMES OVER, which nothing lowers.
	Kill(Attacker, Boss);
	TestFalse(TEXT("**a killing blow from full health does not kill it**"), UCataclysmSkillEffects::IsDead(Boss));
	TestEqual(TEXT("**it is held at 31% of its maximum**"), HealthOf(Boss), 31000.0f, 1.0f);
	TestEqual(TEXT("**so it is in phase 2, not phase 3: the conduits cannot be skipped**"), Boss->CurrentPhase(), 2);
	TestTrue(TEXT("and it has risen"), Boss->bAirborne);

	// AT THE FLOOR, A BLOW TAKES NOTHING: "damage past that is lost".
	Kill(Attacker, Boss);
	TestEqual(TEXT("**at the floor, another killing blow takes nothing**"), HealthOf(Boss), 31000.0f, 1.0f);
	TestFalse(TEXT("and it is still alive"), UCataclysmSkillEffects::IsDead(Boss));

	// AFTER THE FALL THE FLOOR IS GONE.
	BreakEveryConduit(Attacker, Boss);
	Boss->Tick(0.0f);
	if (!TestTrue(TEXT("set-up: the last conduit broken, it has fallen"), Boss->bHasFallen))
	{
		return false;
	}
	TestEqual(TEXT("**after the fall it holds no floor**"), Boss->HealthItCannotFallBelow(), 0.0f);
	Kill(Attacker, Boss);
	TestTrue(TEXT("**and a killing blow kills it**"), UCataclysmSkillEffects::IsDead(Boss));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerAFightLoadedInPhaseThreeCanBeKilled,
	"Cataclysm.Psyker.AFightLoadedBelowThirtyPercentHoldsNoFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerAFightLoadedInPhaseThreeCanBeKilled::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// PHASES ARE NOT SAVED, so a fight loaded at 20% is in phase 3 without having fallen. A floor of 31% above its
	// health would keep it from losing any more, and it could never be killed.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-300.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}

	// A LOAD WRITES ITS SAVED HEALTH STRAIGHT TO THE ATTRIBUTE, which the floor does not hold.
	WoundTo(Boss, 20000.0f);
	TestEqual(TEXT("**a load's write below the floor is kept**"), HealthOf(Boss), 20000.0f, 1.0f);
	Boss->RefreshPhase();
	if (!TestEqual(TEXT("set-up: loaded at 20%, it is in phase 3"), Boss->CurrentPhase(), 3))
	{
		return false;
	}
	TestFalse(TEXT("set-up: without having fallen"), Boss->bHasFallen);
	TestEqual(TEXT("**in phase 3 it holds no floor, however it got there**"), Boss->HealthItCannotFallBelow(), 0.0f);
	Boss->Tick(0.0f);
	TestFalse(TEXT("**and it does not rise: phase 3 is fought on the ground**"), Boss->bAirborne);
	Kill(Attacker, Boss);
	TestTrue(TEXT("**so a killing blow kills it**"), UCataclysmSkillEffects::IsDead(Boss));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerTheFall,
	"Cataclysm.Psyker.TheLastConduitBreakingBringsItDownOpenToMoreDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerTheFall::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// "The last conduit breaks; it falls, lands and takes 50% more damage for 6 seconds", "FlyingDN, then a ring at its
	// feet showing the window". The third phase begins then, on the ground, with its ground attacks.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-300.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}

	// THE ANCHORS BROKEN FIRST AND THE BLOW MEASURED ON THE GROUND, so what is compared below is The Fall alone.
	Boss->RaiseSoulAnchors();
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Anchor : Boss->SoulAnchors)
	{
		Kill(Attacker, Anchor.Get());
	}
	constexpr float Blow = 1000.0f;
	const float Whole = WhatABlowTakes(Attacker, Boss, Blow);
	const float MeshZOnTheGround = Boss->GetMesh()->GetRelativeLocation().Z;

	WoundTo(Boss, 100000.0f * (Psyker_t::PsykerSecondPhaseHealthFraction - 0.01f));
	Boss->PhaseChangeEndsAtSeconds = -1.0f;
	if (!TestTrue(TEXT("set-up: it has risen"), Boss->bAirborne))
	{
		return false;
	}
	const int32 ChangesBeforeTheFall = Boss->PhaseChangesBegun;

	BreakEveryConduit(Attacker, Boss);
	Boss->Tick(0.0f);
	if (!TestTrue(TEXT("**the last conduit broken, it falls**"), Boss->bHasFallen))
	{
		return false;
	}
	TestFalse(TEXT("it is no longer in the air"), Boss->bAirborne);
	TestEqual(TEXT("**its third phase begins, on the conduits and not on health**"), Boss->CurrentPhase(), 3);
	TestEqual(TEXT("**the fall begins no phase change, so nothing lowers the window**"), Boss->PhaseChangesBegun,
		ChangesBeforeTheFall);
	TestEqual(TEXT("its mesh is back on the ground"), Boss->GetMesh()->GetRelativeLocation().Z,
		static_cast<double>(MeshZOnTheGround), 0.01);
	TestEqual(TEXT("**it is open for the design's 6 seconds**"), UCataclysmDamageTakenMultiplier::SecondsLeftOn(Boss),
		Psyker_t::TheFallSeconds, 0.01f);
	TestEqual(TEXT("**and a blow takes 50% more than on the ground**"), WhatABlowTakes(Attacker, Boss, Blow),
		Whole * Psyker_t::TheFallDamageTakenMultiplier, Whole * 0.01f);

	const TArray<FCataclysmEnemyAbility> Abilities = Boss->EnemyAbilities();
	TestTrue(TEXT("**its ground attacks are back**"), Abilities[Psyker_t::MindLashAbility].Phase <= 3);
	TestEqual(TEXT("**and its air attacks are never chosen again**"), Abilities[Psyker_t::DiveAbility].Phase,
		Psyker_t::PhaseNeverReached);
	TestEqual(TEXT("its reach is Mind Lash's again"), Boss->AttackReachCm(), Psyker_t::MindLashRadiusCm);

	TestFalse(TEXT("it falls once"), Boss->BeginTheFall());
	TestFalse(TEXT("and never rises again"), Boss->Ascend());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerDive,
	"Cataclysm.Psyker.DiveRunsTheLineItDrewAndStrikesWhatIsOnIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerDive::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// "Flies across the room along a line and strikes everything on it, then hovers at the far end", on "The line
	// marker, 4 m wide (radius 2 m)".
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	Psyker_t* Boss = RisenPsyker(World, 100000.0f);
	if (!Boss || !TestTrue(TEXT("set-up: it has risen"), Boss->bAirborne))
	{
		AddError(TEXT("could not raise the Psyker"));
		return false;
	}
	Boss->SetAttackDamage(100.0f);

	// HALF WAY DOWN THE LINE, AND JUST OUTSIDE IT.
	const float HalfWay = Psyker_t::DiveLengthCm / 2.0f;
	ACataclysmEnemyCharacter* OnTheLine = SpawnOn(World, ECataclysmTeam::Players, FVector(HalfWay, 0.0f, 0.0f), 1000.0f);
	ACataclysmEnemyCharacter* BesideIt =
		SpawnOn(World, ECataclysmTeam::Players, FVector(HalfWay, Psyker_t::DiveHalfWidthCm + 150.0f, 0.0f), 1000.0f);
	if (!OnTheLine || !BesideIt)
	{
		AddError(TEXT("could not spawn the two it could hit"));
		return false;
	}

	const FVector LineEnd(Psyker_t::DiveLengthCm, 0.0f, 0.0f);
	Boss->UseEnemyAbility(Psyker_t::DiveAbility, OnTheLine, LineEnd);
	if (!TestTrue(TEXT("**it dives**"), Boss->IsCharging()))
	{
		return false;
	}
	for (int32 Frame = 0; Frame < 120 && Boss->IsCharging(); ++Frame)
	{
		Boss->AdvanceCharge(1.0f / 60.0f);
	}
	TestTrue(TEXT("**the one on the line is struck**"), HealthOf(OnTheLine) < 1000.0f);
	TestEqual(TEXT("**the one beside it is not**"), HealthOf(BesideIt), 1000.0f);
	TestEqual(TEXT("**it ran the whole line**"), Boss->ChargeTravelledCm, Psyker_t::DiveLengthCm, 1.0f);
	TestTrue(TEXT("and hovers at the far end, still in the air"), Boss->bAirborne);

	// ITS CLIP'S LOWEST POINT IN THE MIDDLE OF THE DIVE.
	TestNearlyEqual(TEXT("**Dive's clip reaches its lowest point half way along the line**"),
		Psyker_t::DiveDelaySeconds() + Psyker_t::DiveLowestPointSeconds,
		Psyker_t::DiveWindUpSeconds + 0.5f * Psyker_t::DiveLengthCm / Psyker_t::DiveSpeedCmPerSecond, 0.0001f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerMindRain,
	"Cataclysm.Psyker.MindRainBurstsUnderWhereItsTargetStood",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerMindRain::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// "Marks three circles of 2.5 m under the player's recent positions; each bursts".
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	Psyker_t* Boss = RisenPsyker(World, 100000.0f);
	if (!Boss)
	{
		AddError(TEXT("could not spawn the Psyker"));
		return false;
	}
	Boss->SetAttackDamage(100.0f);

	// ITS TARGET WALKED ALONG +Y, ONE METRE EACH TENTH OF A SECOND, FOR THREE SECONDS.
	Boss->RememberedPath.Reset();
	Boss->RememberedPathTimes.Reset();
	for (int32 Step = 0; Step <= 30; ++Step)
	{
		Boss->RememberPathPoint(FVector(800.0f, 100.0f * Step, 0.0f), 10.0f + 0.1f * Step);
	}
	const TArray<FVector> Centres = Boss->MindRainCentres(FVector::ZeroVector);
	if (!TestEqual(TEXT("**three circles**"), Centres.Num(), Psyker_t::MindRainCircleCount))
	{
		return false;
	}
	TestEqual(TEXT("**the first where it stands now**"), Centres[0].Y, 3000.0, 1.0);
	TestEqual(TEXT("**the second where it stood a second ago**"), Centres[1].Y, 2000.0, 1.0);
	TestEqual(TEXT("**the third where it stood two seconds ago**"), Centres[2].Y, 1000.0, 1.0);
	TestEqual(TEXT("remembering nothing, one circle where its target is"),
		GetDefault<Psyker_t>()->MindRainCentres(FVector(5.0f, 6.0f, 0.0f)).Num(), 1);

	// ONE IN THE MIDDLE CIRCLE, ONE BETWEEN TWO CIRCLES AND IN NEITHER.
	ACataclysmEnemyCharacter* InACircle =
		SpawnOn(World, ECataclysmTeam::Players, FVector(800.0f, 2000.0f, 0.0f), 1000.0f);
	ACataclysmEnemyCharacter* Between = SpawnOn(World, ECataclysmTeam::Players, FVector(800.0f, 2500.0f, 0.0f), 1000.0f);
	if (!InACircle || !Between)
	{
		AddError(TEXT("could not spawn the two it could hit"));
		return false;
	}
	Boss->BeginEnemyAbilityWindUp(Psyker_t::MindRainAbility, InACircle);
	TestEqual(TEXT("**its wind-up marks the three circles**"), Boss->MindRainCircles.Num(), 3);
	Boss->UseEnemyAbility(Psyker_t::MindRainAbility, InACircle, InACircle->GetActorLocation());
	TestTrue(TEXT("**the one in a circle is struck**"), HealthOf(InACircle) < 1000.0f);
	TestEqual(TEXT("**the one between the circles is not**"), HealthOf(Between), 1000.0f);
	return true;
}

// --------------------------------------------------------------------------

namespace CataclysmPsykerTest
{
	/** A wall: a box blocking as WorldStatic, as the effect placement tests' floor is. */
	static AActor* SpawnWall(UWorld* World, const FVector& Centre, const FVector& Extent)
	{
		AActor* Wall = World->SpawnActor<AActor>(Centre, FRotator::ZeroRotator);
		if (!Wall)
		{
			return nullptr;
		}
		UBoxComponent* Body = NewObject<UBoxComponent>(Wall);
		Body->InitBoxExtent(Extent);
		Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Body->SetCollisionObjectType(ECC_WorldStatic);
		Body->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Body);
		Body->RegisterComponent();
		Wall->SetActorLocationAndRotation(Centre, FRotator::ZeroRotator);
		return Wall;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerConduitsStayInsideASmallRoom,
	"Cataclysm.Psyker.InARoomSmallerThanItsRingEachConduitRisesInsideTheRoom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerConduitsStayInsideASmallRoom::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// RULED 2026-12-04 BY THE COORDINATING SESSION: a conduit whose spot 12 m out is not in the room is placed at the
	// nearest point in the room. A room 10 m across, walled on all four sides, around a Psyker at its middle.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	constexpr float HalfRoom = 500.0f;
	constexpr float Thick = 20.0f;
	const bool bWalled = SpawnWall(World, FVector(HalfRoom + Thick, 0.0f, 0.0f), FVector(Thick, 700.0f, 400.0f))
		&& SpawnWall(World, FVector(-HalfRoom - Thick, 0.0f, 0.0f), FVector(Thick, 700.0f, 400.0f))
		&& SpawnWall(World, FVector(0.0f, HalfRoom + Thick, 0.0f), FVector(700.0f, Thick, 400.0f))
		&& SpawnWall(World, FVector(0.0f, -HalfRoom - Thick, 0.0f), FVector(700.0f, Thick, 400.0f));
	if (!TestTrue(TEXT("set-up: four walls"), bWalled))
	{
		return false;
	}

	Psyker_t* Boss = RisenPsyker(World, 100000.0f);
	if (!Boss || !TestTrue(TEXT("set-up: it has risen"), Boss->bAirborne))
	{
		AddError(TEXT("could not raise the Psyker"));
		return false;
	}
	if (!TestEqual(TEXT("**all three conduits rise, though the room is smaller than their ring**"),
		Boss->PsychicConduitsStanding(), Psyker_t::PsychicConduitCount))
	{
		return false;
	}
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Conduit : Boss->PsychicConduits)
	{
		const FVector At = Conduit->GetActorLocation();
		const float Radius = Conduit->GetCapsuleComponent()->GetScaledCapsuleRadius();
		TestTrue(*FString::Printf(TEXT("**a conduit at (%.0f, %.0f) is inside the room's walls**"), At.X, At.Y),
			FMath::Abs(At.X) + Radius <= HalfRoom + 1.0f && FMath::Abs(At.Y) + Radius <= HalfRoom + 1.0f);
		TestTrue(*FString::Printf(TEXT("**and was moved out toward its spot, not left at the Psyker (%.0f cm out)**"),
				FVector::Dist2D(At, Boss->GetActorLocation())),
			FVector::Dist2D(At, Boss->GetActorLocation()) > 200.0f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
