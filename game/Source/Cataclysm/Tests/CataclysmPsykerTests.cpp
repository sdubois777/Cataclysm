// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmStacks.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Character/CataclysmWarlordCharacter.h"
#include "AbilitySystem/CataclysmDamageTakenMultiplier.h"
#include "Character/CataclysmPsychicConduitCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmPsykerBodyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmSoulAnchorCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmArenaBossStrength.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCreaturePanel.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for the Psyker on the ground: Mind Lash, Hurled Ruin, Psychic Echo and the Soul Anchors, and that it is the
 * Demonic Cataclysm's boss. Issue #3037, slice S4, pull request P1. And in the air (P2): Ascension and the Psychic
 * Conduits, the 31% floor, Dive, Mind Rain and The Fall. And its finale (P3): Mirror Split and Psychic Collapse. The
 * design is `docs/Proposal_Psyker_Boss_Fight.md`.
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
		TestEqual(TEXT("**each holds 30% of the Psyker's maximum health**"), HealthOf(Anchor.Get()), 30000.0f, 1.0f);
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
	if (!TestEqual(TEXT("set-up: it has its three ground attacks, its two in the air, Psychic Collapse, Psychic Bolt and "
						"Psychic Nova"),
		Abilities.Num(), 8))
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

	// A flat projectile with a speed, so what it meets on the way stops it, and never the arc of a lobbed one, which
	// flies over walls. Since 2026-12-05 its speed lands it 0.4 s after the throw wherever it is aimed (0.7 s until the
	// sixth fight), and the Psyker
	// draws its burst's circle itself (`Cataclysm.Psyker.HurledRuinDrawsItsBurstWhereItsTargetStands`).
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
	TestTrue(TEXT("**its brain draws no marker: the Psyker draws the burst's circle itself**"), Ruin.bDrawsNoMarker);
	TestFalse(TEXT("and does not arc onto its target"), Ruin.bArcsOntoItsTarget);
	TestTrue(TEXT("it is never thrown at its own feet"),
		Ruin.MinRangeCm > Psyker_t::HurledRuinRadiusCm + Psyker_t::PsykerCapsuleRadius);

	Boss->UseEnemyAbility(Psyker_t::HurledRuinAbility, nullptr, FVector(1000.0f, 0.0f, 0.0f));
	const ACataclysmProjectile* Block = Boss->LastRuinHurled.Get();
	if (!TestNotNull(TEXT("**it throws a block**"), Block))
	{
		return false;
	}
	TestEqual(TEXT("**flat, at the speed that carries it there in its flight time**"), Block->SpeedCmPerSecond,
		static_cast<float>(FVector::Dist(Boss->GetActorLocation(), FVector(1000.0f, 0.0f, 0.0f)))
			/ Psyker_t::HurledRuinFlightSeconds,
		0.01f);
	TestEqual(TEXT("**with no flight time, so it is not lobbed**"), Block->FlightSeconds, 0.0f);
	TestTrue(TEXT("as a quick cast, drawing no marker of its own"), Block->bQuickCast);
	TestEqual(TEXT("bursting 4.7 m"), Block->RadiusCm, 470.0f);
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
	// DEATH'S IS ITS OWN SINCE SLICE 3a OF THE DEATH BOSS: a Gatekeeper still, with Souls and the Harvest.
	TestEqual(TEXT("**Death's is the Gatekeeper of the graveyard**"),
		Mode::CataclysmBossClassFor(ECataclysmType::Death).Get(), ACataclysmGraveGatekeeperCharacter::StaticClass());
	TestTrue(TEXT("and that is a Gatekeeper"),
		Mode::CataclysmBossClassFor(ECataclysmType::Death)->IsChildOf(ACataclysmGatekeeperCharacter::StaticClass()));
	// WAR'S IS THE WARLORD SINCE SLICE L1a OF THE WAR BOSS (2026-12-11): a Gatekeeper too.
	TestEqual(TEXT("**War's is the Warlord**"), Mode::CataclysmBossClassFor(ECataclysmType::War).Get(),
		ACataclysmWarlordCharacter::StaticClass());
	TestTrue(TEXT("and that is a Gatekeeper"),
		Mode::CataclysmBossClassFor(ECataclysmType::War)->IsChildOf(ACataclysmGatekeeperCharacter::StaticClass()));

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
	TestNearlyEqual(TEXT("**Hurled Ruin starts 0.028 s into its wind-up**"), Psyker_t::HurledRuinDelaySeconds(),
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
	TestEqual(TEXT("**Dive's line is the design's 9.4 m wide**"), Abilities[Psyker_t::DiveAbility].MarkerRadiusCm,
		470.0f);
	TestEqual(TEXT("**warned for the design's 1.1 s**"), Abilities[Psyker_t::DiveAbility].WindUpSeconds, 1.1f);
	TestEqual(TEXT("**Mind Rain warned for the design's 1.1 s**"), Abilities[Psyker_t::MindRainAbility].WindUpSeconds,
		1.1f);
	// THE SIXTH FIGHT, 2026-12-05: from the air both reach across the room. At 14 m, with the player 18 to 20 m out,
	// Dive was never begun and Mind Rain only when the player came within 14 m.
	TestEqual(TEXT("**Dive reaches across the room**"), Abilities[Psyker_t::DiveAbility].MaxRangeCm,
		Psyker_t::PsykerAirReachCm);
	TestEqual(TEXT("**and Mind Rain**"), Abilities[Psyker_t::MindRainAbility].MaxRangeCm, Psyker_t::PsykerAirReachCm);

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
		TestEqual(TEXT("**each holds 30% of the Psyker's maximum health**"), HealthOf(Conduit.Get()), 30000.0f, 1.0f);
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

	// PHASES ARE NOT SAVED, so a fight loaded at 25% is in phase 3 without having fallen. A floor of 31% above its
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
	// AT 25%, ABOVE MIRROR SPLIT'S 20% (P3), so it is still one Psyker a killing blow can reach.
	WoundTo(Boss, 25000.0f);
	TestEqual(TEXT("**a load's write below the floor is kept**"), HealthOf(Boss), 25000.0f, 1.0f);
	Boss->RefreshPhase();
	if (!TestEqual(TEXT("set-up: loaded at 25%, it is in phase 3"), Boss->CurrentPhase(), 3))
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

	// "Flies across the room along a line and strikes everything on it, then hovers at the far end". With no round room,
	// as here, its line is `DiveLengthCm` long; `Cataclysm.Psyker.DiveDrawsItsLineToTheRoomsWall` has the wall.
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

	// "Marks three circles of 4.7 m, one every 0.7 s, each where the player stands as it is placed; each bursts" 1.1 s
	// after it is placed, so since the sixth fight (2026-12-05) the first bursts before the third is placed. Until
	// the owner's third fight (2026-12-05) its circles fell on the player's recent positions, which never struck a
	// player who kept moving.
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

	// ITS TARGET MOVES 15 M ALONG +Y BETWEEN PLACINGS. A bystander 2 m from the first circle's middle, and one between
	// the first two circles and in neither. The rain is stepped at the times the test chooses: the world's clock reads
	// the wind-up's start.
	ACataclysmEnemyCharacter* Target = SpawnOn(World, ECataclysmTeam::Players, FVector(800.0f, 0.0f, 0.0f), 1000.0f);
	ACataclysmEnemyCharacter* NearTheFirst =
		SpawnOn(World, ECataclysmTeam::Players, FVector(800.0f, 200.0f, 0.0f), 1000.0f);
	ACataclysmEnemyCharacter* Between = SpawnOn(World, ECataclysmTeam::Players, FVector(800.0f, 750.0f, 0.0f), 1000.0f);
	if (!Target || !NearTheFirst || !Between)
	{
		AddError(TEXT("could not spawn the three it could hit"));
		return false;
	}
	const float Start = static_cast<float>(World->GetTimeSeconds());
	Boss->BeginEnemyAbilityWindUp(Psyker_t::MindRainAbility, Target);
	if (!TestEqual(TEXT("**its wind-up places one circle**"), Boss->MindRainCircles.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("**where its target stands**"), Boss->MindRainCircles[0].Y, 0.0, 1.0);

	Target->SetActorLocation(FVector(800.0f, 1500.0f, 0.0f));
	Boss->StepTheRain(Start + Psyker_t::MindRainSpacingSeconds);
	if (!TestEqual(TEXT("**0.7 s on, a second circle**"), Boss->MindRainCircles.Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("**where its target stands then**"), Boss->MindRainCircles[1].Y, 1500.0, 1.0);
	TestEqual(TEXT("and nothing has burst yet"), HealthOf(NearTheFirst), 1000.0f);

	Boss->StepTheRain(Start + Psyker_t::MindRainWindUpSeconds);
	TestEqual(TEXT("**1.1 s on, the first has burst**"), Boss->MindRainCirclesBurst, 1);
	TestTrue(TEXT("**the one in the first circle is struck**"), HealthOf(NearTheFirst) < 1000.0f);
	TestEqual(TEXT("**and the third is not placed yet**"), Boss->MindRainCirclesPlaced, 2);
	TestEqual(TEXT("the target, in the second circle, is not struck yet"), HealthOf(Target), 1000.0f);

	Target->SetActorLocation(FVector(800.0f, 3000.0f, 0.0f));
	Boss->StepTheRain(Start + 2.0f * Psyker_t::MindRainSpacingSeconds);
	TestEqual(TEXT("**1.4 s on, the third is placed**"), Boss->MindRainCirclesPlaced, Psyker_t::MindRainCircleCount);
	TestEqual(TEXT("**where its target stands then**"), Boss->MindRainCircles.Last().Y, 3000.0, 1.0);
	TestEqual(TEXT("and the second has not burst"), Boss->MindRainCirclesBurst, 1);

	Boss->StepTheRain(Start + Psyker_t::MindRainSpacingSeconds + Psyker_t::MindRainWindUpSeconds);
	TestEqual(TEXT("the second bursts where nobody stands now"), Boss->MindRainCirclesBurst, 2);
	TestEqual(TEXT("so the target is still whole"), HealthOf(Target), 1000.0f);

	Boss->StepTheRain(Start + 2.0f * Psyker_t::MindRainSpacingSeconds + Psyker_t::MindRainWindUpSeconds);
	TestEqual(TEXT("**the third bursts**"), Boss->MindRainCirclesBurst, 3);
	TestTrue(TEXT("**on the target, which stood where it was placed**"), HealthOf(Target) < 1000.0f);
	TestEqual(TEXT("**the one between the first two circles was never struck**"), HealthOf(Between), 1000.0f);
	TestEqual(TEXT("and no circle is left"), Boss->MindRainCircles.Num(), 0);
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

// --------------------------------------------------------------------------
// The finale, pull request P3: Mirror Split and Psychic Collapse
// --------------------------------------------------------------------------

namespace CataclysmPsykerTest
{
	using Body_t = ACataclysmPsykerBodyCharacter;

	/** Where its split's stages end, in world seconds, for a split begun at the test world's time of 0. */
	constexpr float LandsAt = Psyker_t::MirrorSplitDodgeSeconds + Psyker_t::MirrorSplitJumpSeconds;
	constexpr float JoinBeginsAt = LandsAt + Psyker_t::MirrorSplitHoldSeconds;

	static float MaxHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Actor);
		return AbilitySystem ? AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
							 : -1.0f;
	}

	static float AttributeOf(const AActor* Actor, const FGameplayAttribute& Attribute)
	{
		const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Actor);
		return AbilitySystem ? AbilitySystem->GetNumericAttribute(Attribute) : -1.0f;
	}

	/**
	 * Takes `Boss`, at the middle of the room and at full health, through its first frame (where its fight's middle is
	 * taken), up into the air and down again, so it stands in phase 3 on the ground; then wounds it to `Fraction` of its
	 * maximum and gives it the frame on which it splits. Whether it split is the caller's to check.
	 */
	static void BringToTheSplit(AActor* Attacker, Psyker_t* Boss, float Fraction)
	{
		Boss->Tick(0.0f);
		const float Max = MaxHealthOf(Boss);
		WoundTo(Boss, Max * (Psyker_t::PsykerSecondPhaseHealthFraction - 0.01f));
		Boss->PhaseChangeEndsAtSeconds = -1.0f;
		BreakEveryConduit(Attacker, Boss);
		Boss->Tick(0.0f);
		WoundTo(Boss, Max * Fraction);
		Boss->Tick(0.0f);
	}

	static TArray<Body_t*> BodiesOf(const Psyker_t* Boss)
	{
		TArray<Body_t*> Bodies;
		for (const TWeakObjectPtr<Body_t>& Body : Boss->SplitBodies)
		{
			if (Body.IsValid())
			{
				Bodies.Add(Body.Get());
			}
		}
		return Bodies;
	}

	/** Steps the split and every body's jump to `Now`. */
	static void StepTo(Psyker_t* Boss, float Now)
	{
		for (Body_t* Body : BodiesOf(Boss))
		{
			if (!UCataclysmSkillEffects::IsDead(Body))
			{
				Body->StepTheJump(Now);
			}
		}
		Boss->StepMirrorSplit(Now);
	}

	static float SumOfTheBodies(const Psyker_t* Boss)
	{
		float Sum = 0.0f;
		for (const Body_t* Body : BodiesOf(Boss))
		{
			Sum += UCataclysmSkillEffects::IsDead(Body) ? 0.0f : HealthOf(Body);
		}
		return Sum;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerMirrorSplit,
	"Cataclysm.Psyker.AtTwentyPercentItSplitsIntoThreeBodiesThatEachHoldTwoAndAHalfTimesAThird",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerMirrorSplit::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// "Once, when the Psyker's health reaches 20%, in phase 3. It becomes three bodies, each holding a third of its
	// remaining health, which jump to three points ... around the room and hold them". Each holds 2.5 times its third
	// since the owner's sixth play, 2026-12-05, and the Psyker's own health while it is split is what they have left
	// divided by 2.5, so its bar stands where it split and a save made now stores no more than that.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-3000.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}

	// JUST ABOVE 20% IT HAS NOT SPLIT; AT 20% IT HAS.
	const float Max = MaxHealthOf(Boss);
	BringToTheSplit(Attacker, Boss, Psyker_t::MirrorSplitHealthFraction + 0.01f);
	if (!TestEqual(TEXT("set-up: it is in phase 3 on the ground"), Boss->CurrentPhase(), 3)
		|| !TestFalse(TEXT("set-up: not in the air"), Boss->bAirborne))
	{
		return false;
	}
	TestTrue(TEXT("**at 21% it has not split**"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::NotYet);
	const float AtTheSplit = Max * Psyker_t::MirrorSplitHealthFraction;
	WoundTo(Boss, AtTheSplit);
	Boss->Tick(0.0f);
	if (!TestTrue(TEXT("**at 20% it splits**"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::JumpingOut))
	{
		return false;
	}

	const TArray<Body_t*> Bodies = BodiesOf(Boss);
	if (!TestEqual(TEXT("**into three bodies**"), Bodies.Num(), Psyker_t::MirrorSplitBodyCount))
	{
		return false;
	}
	for (const Body_t* Body : Bodies)
	{
		TestEqual(TEXT("**each holds 2.5 times a third of its health**"), HealthOf(Body), AtTheSplit / 3.0f * 2.5f, 0.5f);
		TestEqual(TEXT("with its own bar full"), MaxHealthOf(Body), AtTheSplit / 3.0f * 2.5f, 0.5f);
		TestFalse(TEXT("a body pays nothing when it dies"), Body->PaysForItsDeath());
		TestTrue(TEXT("it is still in the air, jumping out"), Body->bJumping);
	}
	TestEqual(TEXT("**its bar stands at the health it split at**"), HealthOf(Boss), AtTheSplit, 0.5f);
	TestTrue(TEXT("**CONTROL: and not at 2.5 times it**"), HealthOf(Boss) < AtTheSplit * 2.0f);
	TestEqual(TEXT("**its health is its bodies' over 2.5**"), HealthOf(Boss), SumOfTheBodies(Boss) / 2.5f, 0.5f);
	TestTrue(TEXT("**a save made while it is split stores no more than the health it split at**"),
		FCataclysmSaveGather::CreatureFrom(*Boss).Health <= AtTheSplit + 0.5f);
	TestTrue(TEXT("**it is hidden while it is split**"), Boss->IsHidden());
	TestTrue(TEXT("**nothing can target it**"), Boss->IsNeverATarget());
	TestTrue(TEXT("**and it attacks nothing**"), Boss->TakesNoHostileAction());
	TestFalse(TEXT("it splits once"), Boss->BeginMirrorSplit());

	// THEY LAND ON THE 13 M CIRCLE AFTER THE DODGE AND THE JUMP, AND HOLD.
	StepTo(Boss, LandsAt - 0.05f);
	TestTrue(TEXT("**not landed before the dodge and the jump are over**"),
		Boss->MirrorSplit == Psyker_t::EMirrorSplit::JumpingOut);
	StepTo(Boss, LandsAt);
	TestTrue(TEXT("**landed at 3.25 s, they hold**"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::Holding);
	for (const Body_t* Body : Bodies)
	{
		TestFalse(TEXT("**a body has landed**"), Body->bJumping);
		TestEqual(TEXT("**on the 13 m circle**"), FVector::Dist2D(Body->GetActorLocation(), FVector::ZeroVector),
			static_cast<double>(Psyker_t::MirrorSplitCircleRadiusCm), 1.0);
	}

	// A BLOW ON A BODY IS A BLOW ON THE PSYKER'S HEALTH.
	const float Took = WhatABlowTakes(Attacker, Bodies[0], 500.0f);
	StepTo(Boss, LandsAt + 1.0f);
	TestTrue(TEXT("set-up: the blow took something"), Took > 0.0f);
	TestEqual(TEXT("**a blow on a body comes off its health over 2.5**"), HealthOf(Boss), AtTheSplit - Took / 2.5f,
		0.5f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerJoinedHealthIsTheBodiesOverTheMultiplier,
	"Cataclysm.Psyker.ItJoinsWithWhatItsBodiesHaveLeftOverTwoAndAHalfSoTheSplitAddsNoHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerJoinedHealthIsTheBodiesOverTheMultiplier::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// RULED BY THE COORDINATING SESSION AFTER THE OWNER'S SIXTH PLAY, 2026-12-05: each body holds 2.5 times its third,
	// and the joined Psyker holds what its living bodies have left divided by that multiplier, so the split adds no
	// health and takes none away. Three cases, each in a world of its own: nothing dealt; one body killed and the other
	// two untouched; one body wounded to half its health.
	enum class ECase : uint8 { NothingDealt, OneKilled, OneHalved };
	auto JoinedFraction = [this](ECase Case, float& OutAtTheSplit) -> float
	{
		OutAtTheSplit = -1.0f;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			AddError(TEXT("could not make a world"));
			return -1.0f;
		}
		ON_SCOPE_EXIT { TearDown(World); };
		CataclysmTestWorld::SilenceCriticalStrikes();
		ACataclysmEnemyCharacter* Attacker =
			SpawnOn(World, ECataclysmTeam::Players, FVector(-3000.0f, 0.0f, 0.0f), 1000.0f);
		Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
		if (!Attacker || !Boss)
		{
			AddError(TEXT("could not spawn the attacker and the Psyker"));
			return -1.0f;
		}
		BringToTheSplit(Attacker, Boss, Psyker_t::MirrorSplitHealthFraction);
		const TArray<Body_t*> Bodies = BodiesOf(Boss);
		if (!TestEqual(TEXT("set-up: it split into three"), Bodies.Num(), 3))
		{
			return -1.0f;
		}
		OutAtTheSplit = MaxHealthOf(Boss) * Psyker_t::MirrorSplitHealthFraction;
		StepTo(Boss, LandsAt);
		if (Case == ECase::OneKilled)
		{
			Kill(Attacker, Bodies[0]);
		}
		else if (Case == ECase::OneHalved)
		{
			WoundTo(Bodies[0], HealthOf(Bodies[0]) * 0.5f);
		}
		StepTo(Boss, JoinBeginsAt);
		StepTo(Boss, JoinBeginsAt + Psyker_t::MirrorSplitJumpSeconds);
		if (!TestTrue(TEXT("set-up: joined"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::Joined))
		{
			return -1.0f;
		}
		return HealthOf(Boss) / OutAtTheSplit;
	};

	float AtTheSplit = -1.0f;
	const float NothingDealt = JoinedFraction(ECase::NothingDealt, AtTheSplit);
	AddInfo(FString::Printf(TEXT("JOINED, NOTHING DEALT: %.4f of the %.1f it split at"), NothingDealt, AtTheSplit));
	TestEqual(TEXT("**nothing dealt: it joins with the health it split at**"), NothingDealt, 1.0f, 0.001f);
	TestTrue(TEXT("**CONTROL: and not with 2.5 times it**"),
		FMath::Abs(NothingDealt - Psyker_t::MirrorSplitBodyHealthMultiplier) > 0.5f);

	const float OneKilled = JoinedFraction(ECase::OneKilled, AtTheSplit);
	AddInfo(FString::Printf(TEXT("JOINED, ONE KILLED: %.4f of the %.1f it split at"), OneKilled, AtTheSplit));
	TestEqual(TEXT("**one killed and two untouched: two thirds of it**"), OneKilled, 2.0f / 3.0f, 0.001f);

	const float OneHalved = JoinedFraction(ECase::OneHalved, AtTheSplit);
	AddInfo(FString::Printf(TEXT("JOINED, ONE HALVED: %.4f of the %.1f it split at"), OneHalved, AtTheSplit));
	TestEqual(TEXT("**one wounded to half: a half of a third less**"), OneHalved, 1.0f - 0.5f / 3.0f, 0.001f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerMirrorSplitPoints,
	"Cataclysm.Psyker.ItsBodiesLandWithThePlayerHalfWayBetweenTwoOfThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerMirrorSplitPoints::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// "Three points on a circle of 13 m radius around the room's centre, 120 degrees apart"; the circle turned so the
	// player is half way between two of them, which keeps every point at least 11.3 m from a player on the circle.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	const Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Boss)
	{
		AddError(TEXT("could not spawn the Psyker"));
		return false;
	}
	for (const float Degrees : {0.0f, 37.0f, 90.0f, 200.0f})
	{
		const FVector Player = FVector(FMath::Cos(FMath::DegreesToRadians(Degrees)),
									   FMath::Sin(FMath::DegreesToRadians(Degrees)), 0.0f)
			* Psyker_t::MirrorSplitCircleRadiusCm;
		const TArray<FVector> Points = Boss->MirrorSplitLandingPoints(FVector::ZeroVector, Player);
		if (!TestEqual(TEXT("**three points**"), Points.Num(), 3))
		{
			return false;
		}
		TArray<double> FromThePlayer;
		for (const FVector& Point : Points)
		{
			TestEqual(TEXT("**each on the 13 m circle**"), FVector::Dist2D(Point, FVector::ZeroVector), 1300.0, 0.5);
			FromThePlayer.Add(FVector::Dist2D(Point, Player));
		}
		FromThePlayer.Sort();
		TestEqual(*FString::Printf(TEXT("**with the player at %.0f degrees, the two nearest are equally near**"), Degrees),
			FromThePlayer[0], FromThePlayer[1], 0.5);
		TestTrue(TEXT("**and none is within 11.2 m of the player**"), FromThePlayer[0] >= 1120.0);
		TestEqual(TEXT("**each pair 22.5 m apart**"), FVector::Dist2D(Points[0], Points[1]), 1300.0 * FMath::Sqrt(3.0),
			0.5);
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerBodiesCarryItsStats,
	"Cataclysm.Psyker.ItsBodiesCarryTheDamageAndArmourItHadAtTheSplit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerBodiesCarryItsStats::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;
	using Combat = UCataclysmCombatAttributeSet;

	// RULED 2026-12-04 BY THE COORDINATING SESSION: "Each body must take its stats from the Psyker as it stands at the
	// split, not from the archetype row ... a Psyker whose damage and armour were raised before the split gives its
	// bodies the same damage and armour."
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-3000.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}

	// RAISED WELL PAST WHAT A NEW PSYKER HAS, as a dungeon's contributions raise the Cataclysm Boss's.
	const float NewDamage = AttributeOf(Boss, Combat::GetAttackDamageAttribute());
	const float NewArmour = AttributeOf(Boss, Combat::GetArmorAttribute());
	Boss->SetAttackDamage(FMath::Max(5000.0f, NewDamage * 10.0f));
	Boss->SetArmour(FMath::Max(9000.0f, NewArmour * 10.0f));
	Boss->CritChancePercent = 37.0f;
	const float Damage = AttributeOf(Boss, Combat::GetAttackDamageAttribute());
	const float Armour = AttributeOf(Boss, Combat::GetArmorAttribute());
	if (!TestTrue(TEXT("set-up: its damage was raised"), Damage > NewDamage + 100.0f)
		|| !TestTrue(TEXT("set-up: its armour was raised"), Armour > NewArmour + 100.0f))
	{
		return false;
	}

	BringToTheSplit(Attacker, Boss, Psyker_t::MirrorSplitHealthFraction);
	const TArray<Body_t*> Bodies = BodiesOf(Boss);
	if (!TestEqual(TEXT("set-up: it split into three"), Bodies.Num(), 3))
	{
		return false;
	}
	for (const Body_t* Body : Bodies)
	{
		TestEqual(TEXT("**a body's attack damage is the Psyker's as it stood at the split**"),
			AttributeOf(Body, Combat::GetAttackDamageAttribute()), Damage, 0.01f);
		TestEqual(TEXT("**and its armour**"), AttributeOf(Body, Combat::GetArmorAttribute()), Armour, 0.01f);
		TestEqual(TEXT("**its rung**"), Body->RarityStep, Boss->RarityStep);
		TestTrue(TEXT("**the modifiers it carries**"), Body->ModifierRows == Boss->ModifierRows);
		TestEqual(TEXT("its critical strike chance"), Body->CritChancePercent, 37.0f);
		// ITS OWN 2 SECONDS, SCALED AS THE PSYKER'S IS (ruling C of 2026-12-05 replaced the copy for the interval only).
		TestEqual(TEXT("its attack interval"), Body->SecondsBetweenAttacks(),
			Boss->SecondsBetweenAttacks() * Body->DesignedSecondsBetweenAttacks() / Boss->DesignedSecondsBetweenAttacks(),
			0.0001f);
		TestEqual(TEXT("and its size"), Body->GetActorScale3D().X, Boss->GetActorScale3D().X, 0.0001);
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerJoinAfterTwentySeconds,
	"Cataclysm.Psyker.AfterTwentySecondsItsBodiesJoinAndPsychicCollapseIsAtFullStrength",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerJoinAfterTwentySeconds::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// "After 20 seconds (counted from the landing) ... the bodies still standing jump back to the middle of the room and
	// join. Their remaining health is added back into one Psyker". Psychic Collapse with none killed: 22 m, 2600% of a
	// hit, warned for 3.1 s (the coordinating session's ruling, 2026-12-05; a 6.72 m ring at 400% until then).
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-3000.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}
	BringToTheSplit(Attacker, Boss, Psyker_t::MirrorSplitHealthFraction);
	const TArray<Body_t*> Bodies = BodiesOf(Boss);
	if (!TestEqual(TEXT("set-up: it split into three"), Bodies.Num(), 3))
	{
		return false;
	}
	TestEqual(TEXT("**while split, Psychic Collapse is never chosen**"),
		Boss->EnemyAbilities()[Psyker_t::PsychicCollapseAbility].Phase, Psyker_t::PhaseNeverReached);

	StepTo(Boss, LandsAt);
	WhatABlowTakes(Attacker, Bodies[1], 700.0f);
	StepTo(Boss, JoinBeginsAt - 0.05f);
	TestTrue(TEXT("**they still hold just before 20 seconds**"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::Holding);
	StepTo(Boss, JoinBeginsAt);
	if (!TestTrue(TEXT("**at 20 seconds they jump back**"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::Joining))
	{
		return false;
	}
	for (const Body_t* Body : Bodies)
	{
		TestTrue(TEXT("each is in the air"), Body->bJumping);
	}
	const float Left = SumOfTheBodies(Boss);
	StepTo(Boss, JoinBeginsAt + Psyker_t::MirrorSplitJumpSeconds);
	if (!TestTrue(TEXT("**and join when they land**"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::Joined))
	{
		return false;
	}
	TestEqual(TEXT("**their health is added back into one Psyker, over 2.5**"), HealthOf(Boss), Left / 2.5f, 0.5f);
	TestFalse(TEXT("**it is shown again**"), Boss->IsHidden());
	TestFalse(TEXT("**and can be targeted again**"), Boss->IsNeverATarget());
	TestEqual(TEXT("**in the middle of its fight**"), FVector::Dist2D(Boss->GetActorLocation(), FVector::ZeroVector),
		0.0, 1.0);
	TestEqual(TEXT("**no body is left**"), CountOf<Body_t>(World), 0);
	TestEqual(TEXT("none was killed"), Boss->BodiesKilledAtTheJoin, 0);

	const FCataclysmEnemyAbility Collapse = Boss->EnemyAbilities()[Psyker_t::PsychicCollapseAbility];
	TestEqual(TEXT("Psychic Collapse is its Psychic Collapse"), Collapse.Name, FName(TEXT("Psychic Collapse")));
	TestEqual(TEXT("**joined, Psychic Collapse can be chosen**"), Collapse.Phase, 3);
	TestEqual(TEXT("**22 m with none killed**"), Collapse.MarkerRadiusCm, 2200.0f, 0.01f);
	TestEqual(TEXT("**warned for 3.1 s**"), Collapse.WindUpSeconds, 3.1f, 0.0001f);
	TestEqual(TEXT("**every 20 seconds**"), Collapse.CooldownSeconds, 20.0f);
	TestEqual(TEXT("**at 2600%**"), Psyker_t::PsychicCollapseDamagePercentFor(0), 2600.0f, 0.001f);
	TestEqual(TEXT("**cast as they join**"), Boss->NextPsychicCollapseAtSeconds,
		JoinBeginsAt + Psyker_t::MirrorSplitJumpSeconds, 0.001f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerKillsShrinkTheCollapse,
	"Cataclysm.Psyker.EachBodyKilledMakesPsychicCollapseWeakerAndSlowerButNotSmaller",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerKillsShrinkTheCollapse::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// THE COORDINATING SESSION'S TABLE, 2026-12-05: none killed 2600%, 3.1 s; one killed 1740%, 4.6 s; two killed 860%,
	// 9.3 s, the same whatever the size of its body. ITS RADIUS IS 22 m WHATEVER THE KILLS: the owner, 2026-12-06, "keep
	// it at it's full size regardless of how many of them you kill" (until then 14.7 m with one killed, 7.3 m with two).
	// With one body left they join at once.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	TestEqual(TEXT("**one killed: warned for 4.6 s**"), Psyker_t::PsychicCollapseWindUpFor(1), 4.6f, 0.0001f);
	TestEqual(TEXT("**at 1740%**"), Psyker_t::PsychicCollapseDamagePercentFor(1), 1740.0f, 0.001f);
	TestEqual(TEXT("**two killed: warned for 9.3 s**"), Psyker_t::PsychicCollapseWindUpFor(2), 9.3f, 0.0001f);
	TestEqual(TEXT("**at 860%**"), Psyker_t::PsychicCollapseDamagePercentFor(2), 860.0f, 0.001f);

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-3000.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}
	BringToTheSplit(Attacker, Boss, Psyker_t::MirrorSplitHealthFraction);
	const TArray<Body_t*> Bodies = BodiesOf(Boss);
	if (!TestEqual(TEXT("set-up: it split into three"), Bodies.Num(), 3))
	{
		return false;
	}
	StepTo(Boss, LandsAt);

	Kill(Attacker, Bodies[0]);
	StepTo(Boss, LandsAt + 1.0f);
	TestTrue(TEXT("**one killed, the other two hold**"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::Holding);
	TestEqual(TEXT("**its health is the two left, over 2.5**"), HealthOf(Boss), SumOfTheBodies(Boss) / 2.5f, 0.5f);
	Kill(Attacker, Bodies[1]);
	StepTo(Boss, LandsAt + 2.0f);
	if (!TestTrue(TEXT("**with one left, they join at once**"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::Joining))
	{
		return false;
	}
	StepTo(Boss, LandsAt + 2.0f + Psyker_t::MirrorSplitJumpSeconds);
	if (!TestTrue(TEXT("set-up: joined"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::Joined))
	{
		return false;
	}
	TestEqual(TEXT("**two were killed**"), Boss->BodiesKilledAtTheJoin, 2);
	const FCataclysmEnemyAbility Collapse = Boss->EnemyAbilities()[Psyker_t::PsychicCollapseAbility];
	TestEqual(TEXT("**its ring is still 22 m**"), Collapse.MarkerRadiusCm, 2200.0f, 0.001f);
	TestEqual(TEXT("**warned for 9.3 s**"), Collapse.WindUpSeconds, 9.3f, 0.0001f);

	// ITS RING STRIKES 2.5 M OUT AND 9 M OUT: with two killed it was 7.3 m until 2026-12-06, and 9 m out was not struck.
	Boss->SetAttackDamage(100.0f);
	ACataclysmEnemyCharacter* Near = SpawnOn(World, ECataclysmTeam::Players, FVector(250.0f, 0.0f, 0.0f), 100000.0f);
	ACataclysmEnemyCharacter* NineOut = SpawnOn(World, ECataclysmTeam::Players, FVector(0.0f, 900.0f, 0.0f), 100000.0f);
	if (!Near || !NineOut)
	{
		AddError(TEXT("could not spawn the two it could hit"));
		return false;
	}
	Boss->UseEnemyAbility(Psyker_t::PsychicCollapseAbility, Near, Near->GetActorLocation());
	TestTrue(TEXT("**the one 2.5 m out is struck**"), HealthOf(Near) < 100000.0f);
	TestTrue(TEXT("**and, at its full size, so is the one 9 m out**"), HealthOf(NineOut) < 100000.0f);
	TestEqual(TEXT("**and the next is 20 seconds away**"), Boss->NextPsychicCollapseAtSeconds,
		static_cast<float>(World->GetTimeSeconds()) + 20.0f, 0.001f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerAllThreeKilled,
	"Cataclysm.Psyker.KillingAllThreeBodiesKillsItWithNoFinale",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerAllThreeKilled::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// "All three killed: the Psyker dies and the finale is skipped".
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-3000.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}
	BringToTheSplit(Attacker, Boss, Psyker_t::MirrorSplitHealthFraction);
	const TArray<Body_t*> Bodies = BodiesOf(Boss);
	if (!TestEqual(TEXT("set-up: it split into three"), Bodies.Num(), 3))
	{
		return false;
	}
	StepTo(Boss, LandsAt);
	const FVector LastAt = Bodies[2]->GetActorLocation();
	for (Body_t* Body : Bodies)
	{
		Kill(Attacker, Body);
	}
	StepTo(Boss, LandsAt + 0.5f);
	TestTrue(TEXT("**every body killed, it is dead**"), UCataclysmSkillEffects::IsDead(Boss));
	TestTrue(TEXT("**with no finale**"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::AllKilled);
	TestFalse(TEXT("it is shown, so its death is seen"), Boss->IsHidden());
	TestEqual(TEXT("where its last body fell"), FVector::Dist2D(Boss->GetActorLocation(), LastAt), 0.0, 1.0);
	TestEqual(TEXT("**Psychic Collapse is never chosen**"),
		Boss->EnemyAbilities()[Psyker_t::PsychicCollapseAbility].Phase, Psyker_t::PhaseNeverReached);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerBodiesThrowOnTheirOwnTimers,
	"Cataclysm.Psyker.ItsBodiesEachThrowOnTheirOwnTimerFirstAtTheLandingThenThreeTenthsApart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerBodiesThrowOnTheirOwnTimers::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// THE COORDINATING SESSION, 2026-12-05, after the owner's fight: "each body keeps its OWN Hurled Ruin timer of 8 s,
	// replacing the shared timer. Stagger the first throws: body 1 at 1 s after the split, body 2 at 3.5 s, body 3 at
	// 6 s", and each casts Psychic Bolt from across the room with an attack interval of its own of 2 seconds. The
	// stagger is counted from the landing, when a body can first act. AFTER THE SIXTH FIGHT (the coordinating session,
	// 2026-12-05): "all three throw at landing, 0.3 s apart, with the 1.1 s warning", and Hurled Ruin's cooldown is 6 s.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-3000.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}
	const float SplitAt = static_cast<float>(World->GetTimeSeconds());
	BringToTheSplit(Attacker, Boss, Psyker_t::MirrorSplitHealthFraction);
	const TArray<Body_t*> Bodies = BodiesOf(Boss);
	if (!TestEqual(TEXT("set-up: it split into three"), Bodies.Num(), 3))
	{
		return false;
	}

	const float Landed = SplitAt + LandsAt;
	const float FirstAt[3] = {Landed, Landed + 0.3f, Landed + 0.6f};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		TestEqual(FString::Printf(TEXT("**body %d's first throw is due %.1f s after it lands**"), Index + 1,
								  FirstAt[Index] - Landed),
				  Bodies[Index]->FirstRuinAtSeconds, FirstAt[Index], 0.001f);
		TestFalse(TEXT("**none throws while jumping out**"), Bodies[Index]->MayThrowRuinAt(FirstAt[Index]));
		TestEqual(TEXT("**2 seconds between its attacks**"), Bodies[Index]->DesignedSecondsBetweenAttacks(), 2.0f);
	}
	StepTo(Boss, LandsAt);

	// LANDED: EACH MAY BOLT AND LASH, AND THROWS ONLY ONCE ITS OWN FIRST THROW IS DUE.
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const Body_t* Body = Bodies[Index];
		TestFalse(TEXT("**not a moment before its first throw is due**"), Body->MayThrowRuinAt(FirstAt[Index] - 0.05f));
		TestTrue(TEXT("**and from then on**"), Body->MayThrowRuinAt(FirstAt[Index]));
		TestTrue(TEXT("CONTROL: and long after"), Body->MayThrowRuinAt(FirstAt[Index] + 60.0f));
		for (int32 Other = 0; Other < 3; ++Other)
		{
			TestEqual(TEXT("**its timer is its own: when one may throw is not when another may**"),
					  Body->MayThrowRuinAt(FirstAt[Other]), Other >= Index);
		}
		const TArray<FCataclysmEnemyAbility> Abilities = Body->EnemyAbilities();
		TestEqual(TEXT("**Psychic Bolt from across the room**"), Abilities[Psyker_t::PsychicBoltAbility].MaxRangeCm,
				  Psyker_t::PsykerAirReachCm);
		TestTrue(TEXT("**every body may Bolt**"), Abilities[Psyker_t::PsychicBoltAbility].Phase != Psyker_t::PhaseNeverReached);
		TestTrue(TEXT("**and lash**"), Abilities[Psyker_t::MindLashAbility].Phase != Psyker_t::PhaseNeverReached);
		TestEqual(TEXT("**Hurled Ruin from across the room**"), Abilities[Psyker_t::HurledRuinAbility].MaxRangeCm,
				  Psyker_t::PsykerAirReachCm);
		TestEqual(TEXT("**on a 6-second cooldown of its own**"), Abilities[Psyker_t::HurledRuinAbility].CooldownSeconds,
				  6.0f);
		TestEqual(TEXT("**not offered before its first throw is due**"), Abilities[Psyker_t::HurledRuinAbility].Phase,
				  Psyker_t::PhaseNeverReached);
		for (const int32 Never : {static_cast<int32>(Psyker_t::PsychicEchoAbility),
								  static_cast<int32>(Psyker_t::MindRainAbility), static_cast<int32>(Psyker_t::DiveAbility),
								  static_cast<int32>(Psyker_t::PsychicCollapseAbility),
								  static_cast<int32>(Psyker_t::PsychicNovaAbility)})
		{
			TestEqual(TEXT("**and nothing else**"), Abilities[Never].Phase, Psyker_t::PhaseNeverReached);
		}
	}

	// ONCE ITS FIRST THROW IS DUE, OFFERED, whatever the others' timers say.
	World->TimeSeconds = FirstAt[1];
	TestTrue(TEXT("**0.3 s after the landing the second is offered Hurled Ruin**"),
			 Bodies[1]->EnemyAbilities()[Psyker_t::HurledRuinAbility].Phase != Psyker_t::PhaseNeverReached);
	TestTrue(TEXT("**and the first still is**"),
			 Bodies[0]->EnemyAbilities()[Psyker_t::HurledRuinAbility].Phase != Psyker_t::PhaseNeverReached);
	TestEqual(TEXT("**and the third is not yet**"), Bodies[2]->EnemyAbilities()[Psyker_t::HurledRuinAbility].Phase,
			  Psyker_t::PhaseNeverReached);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerBodiesBoltAndThrowFromAcrossTheRoom,
	"Cataclysm.Psyker.ItsBodiesBoltAndThrowAtAPlayerThirtyMetresAwayWithinTenSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerBodiesBoltAndThrowFromAcrossTheRoom::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// THE COORDINATING SESSION, 2026-12-05: "three bodies with the player 30 m away each begin Bolts, and at least two
	// Ruins between them, within 10 s". Their own brains choose, on their own thinking timers, as the clock runs from
	// the split; the player stands 30 m from the middle and does nothing but stand.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmEnemyCharacter* Player = SpawnOn(World, ECataclysmTeam::Players, FVector(-3000.0f, 0.0f, 0.0f), 1.0e8f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Player || !Boss)
	{
		AddError(TEXT("could not spawn the player and the Psyker"));
		return false;
	}
	// A FLOOR, 2 m under the Psyker's middle and 120 m across, so a body that has landed stands on it while its
	// movement component ticks. With none, each fell for the rest of the ten seconds and lost the player from sight
	// (the run of 2026-12-05 at 4c0acea10).
	if (!TestNotNull(TEXT("set-up: a floor"),
			SpawnWall(World, FVector(0.0f, 0.0f, -250.0f), FVector(6000.0f, 6000.0f, 50.0f))))
	{
		return false;
	}
	// IT ONLY STANDS: its own brain would otherwise fight back.
	if (AController* Its = Player->GetController())
	{
		Its->UnPossess();
		Its->Destroy();
	}
	const float SplitAt = static_cast<float>(World->GetTimeSeconds());
	BringToTheSplit(Player, Boss, Psyker_t::MirrorSplitHealthFraction);
	const TArray<Body_t*> Bodies = BodiesOf(Boss);
	if (!TestEqual(TEXT("set-up: it split into three"), Bodies.Num(), 3))
	{
		return false;
	}
	for (const Body_t* Body : Bodies)
	{
		if (!TestNotNull(TEXT("set-up: a body has a brain"), Cast<ACataclysmEnemyController>(Body->GetController())))
		{
			return false;
		}
	}

	// TEN SECONDS FROM THE SPLIT, IN TWENTIETHS OF A SECOND: the clock and the brains' timers, and the jump and the
	// split stepped as each body's and the Psyker's own frame would step them.
	const float Step = 0.05f;
	int32 Ruins = 0;
	while (static_cast<float>(World->GetTimeSeconds()) < SplitAt + 10.0f - 0.5f * Step)
	{
		CataclysmTestWorld::RunClock(World, Step, Step);
		const float Now = static_cast<float>(World->GetTimeSeconds());
		StepTo(Boss, Now);
		// EACH BODY'S OWN MOVEMENT COMPONENT TICKED FOR THE STEP, so the engine's own code makes its turn toward where its
		// brain faces it (`UCharacterMovementComponent::PhysicsRotation`). The clock here ticks no actor, and its brain
		// waits to face its target before a projectile's wind-up: without this every body read "Turning" for all ten
		// seconds (the diagnostic run of 2026-12-05). A landed body stands on the floor spawned before the split while it
		// turns, and nothing here stands in the way of a shot.
		for (Body_t* Body : Bodies)
		{
			if (UCharacterMovementComponent* Moves = Body->GetCharacterMovement();
				Moves && !UCataclysmSkillEffects::IsDead(Body))
			{
				Moves->TickComponent(Step, LEVELTICK_All, nullptr);
			}
		}
	}
	for (int32 Index = 0; Index < Bodies.Num(); ++Index)
	{
		const Body_t* Body = Bodies[Index];
		// WHAT ITS TURN NEEDS IN PLAY, which ticking its movement component here does not prove by itself: a component
		// the engine ticks, a turn rate, the brain's facing flag (`ACataclysmEnemyController::FaceTarget` sets
		// bUseControllerDesiredRotation and clears bOrientRotationToMovement), and a movement mode that turns.
		if (const UCharacterMovementComponent* Moves = Body->GetCharacterMovement();
			TestNotNull(FString::Printf(TEXT("body %d has a movement component"), Index + 1), Moves))
		{
			TestTrue(FString::Printf(TEXT("**body %d's movement component is active and ticks**"), Index + 1),
				Moves->IsActive() && Moves->IsComponentTickEnabled());
			TestTrue(FString::Printf(TEXT("**body %d turns: a yaw rate above 0**"), Index + 1), Moves->RotationRate.Yaw > 0.0);
			TestTrue(FString::Printf(TEXT("**body %d faces where its brain points it**"), Index + 1),
				Moves->bUseControllerDesiredRotation && !Moves->bOrientRotationToMovement);
			TestTrue(FString::Printf(TEXT("**body %d is in a movement mode that turns, not none**"), Index + 1),
				Moves->MovementMode != MOVE_None);
		}
		AddInfo(FString::Printf(TEXT("Body %d, %.0f m from the player: %d Psychic Bolt(s), %d Hurled Ruin(s) in 10 s."),
								Index + 1, FVector::Dist2D(Body->GetActorLocation(), Player->GetActorLocation()) / 100.0f,
								Body->BoltsCast, Body->RuinsThrown));
		TestTrue(FString::Printf(TEXT("**body %d casts Psychic Bolt within 10 s**"), Index + 1), Body->BoltsCast >= 1);
		Ruins += Body->RuinsThrown;
	}
	TestTrue(FString::Printf(TEXT("**at least two Hurled Ruins between them within 10 s; %d thrown**"), Ruins), Ruins >= 2);
	TestEqual(TEXT("set-up: still split"), static_cast<int32>(Boss->MirrorSplit), static_cast<int32>(Psyker_t::EMirrorSplit::Holding));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerDivesAtAPlayerTwentyMetresAway,
	"Cataclysm.Psyker.InTheAirItBeginsADiveAtAPlayerTwentyMetresAwayWithinItsCooldown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerDivesAtAPlayerTwentyMetresAway::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// THE OWNER'S SIXTH FIGHT, 2026-12-05: 33 s in the air, two attacks, and Dive never begun. Mind Rain and Dive reached
	// 14 m and the player stood 18 to 20 m out; the flying Psyker never walks, so it waited. THE COORDINATING SESSION'S
	// RULING: "with the player 20 m away in the air phase, Dive is begun within its cooldown". Its own brain chooses,
	// on its own thinking timer, as the clock runs; the player is a possessed one, since an arena boss takes the player
	// at any distance and a creature only within its 14 m notice. ALSO HERE: its pace, 1.5 s of its own while the
	// Gatekeeper's stays 3 s, and the line its brain says as it chooses.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	// ITS PACE: ITS OWN, AND THE GATEKEEPER'S UNCHANGED.
	ACataclysmGatekeeperCharacter* Gatekeeper =
		SpawnOn<ACataclysmGatekeeperCharacter>(World, ECataclysmTeam::Monsters, FVector(0.0f, -9000.0f, 0.0f), 1000.0f);
	if (TestNotNull(TEXT("set-up: a Gatekeeper"), Gatekeeper))
	{
		TestEqual(TEXT("CONTROL: the Gatekeeper's attack interval is still 3 s"),
				  Gatekeeper->DesignedSecondsBetweenAttacks(), ACataclysmGatekeeperCharacter::DesignedAttackIntervalSeconds);
		TestEqual(TEXT("CONTROL: which is 3"), ACataclysmGatekeeperCharacter::DesignedAttackIntervalSeconds, 3.0f);
		Gatekeeper->Destroy();
	}

	// ON THE GROUND, WHAT IS OUT OF REACH AT 20 M IS SAID AS SUCH: Mind Lash's 3 m and Psychic Bolt's 14 m.
	Psyker_t* Grounded = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector(0.0f, 9000.0f, 0.0f), 100000.0f);
	const ACataclysmEnemyController* GroundBrain =
		Grounded ? Cast<ACataclysmEnemyController>(Grounded->GetController()) : nullptr;
	if (TestNotNull(TEXT("set-up: a Psyker on the ground, with its brain"), GroundBrain))
	{
		TestEqual(TEXT("**the Psyker's attack interval is its own 1.5 s**"), Grounded->DesignedSecondsBetweenAttacks(), 1.5f);
		const FString Line = GroundBrain->AbilityChoiceLine(2000.0f, INDEX_NONE);
		AddInfo(Line);
		TestTrue(TEXT("**its choice line opens with the prefix**"),
				 Line.StartsWith(ACataclysmEnemyController::AbilityChoicePrefix));
		TestTrue(TEXT("**and says it chose nothing at 20 m**"), Line.Contains(TEXT(" chose nothing at 20.0 m from ")));
		TestTrue(TEXT("**and names Mind Lash out of range, with its reach**"),
				 Line.Contains(TEXT("Mind Lash (0.0 to 3.0 m)")));
		TestTrue(TEXT("**and Psychic Bolt**"), Line.Contains(TEXT("Psychic Bolt (3.0 to 14.0 m)")));
		TestFalse(TEXT("**and no air attack, which is not of its phase**"), Line.Contains(TEXT("Dive")));
		Grounded->Destroy();
	}

	Psyker_t* Boss = RisenPsyker(World, 100000.0f);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the Psyker, with its brain"), Brain) || !TestTrue(TEXT("set-up: it has risen"), Boss->bAirborne))
	{
		return false;
	}
	Boss->bIsACataclysmArenaBoss = true;
	Boss->SetAttackDamage(1.0f);
	Boss->SetActorRotation(FRotator::ZeroRotator);

	// THE PLAYER, POSSESSED, 20 M OUT ALONG ITS FACING. A floor under both, as the bodies' test has one, so the Psyker
	// stands on it while its movement component ticks.
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Hand = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector(30000.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player state"), State) || !TestNotNull(TEXT("set-up: a player controller"), Hand)
		|| !TestNotNull(TEXT("set-up: a player"), Player))
	{
		return false;
	}
	Hand->SetPlayerState(State);
	Hand->Possess(Player);
	Player->SetActorLocation(FVector(2000.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a floor"),
			SpawnWall(World, FVector(0.0f, 0.0f, -250.0f), FVector(6000.0f, 6000.0f, 50.0f))))
	{
		return false;
	}
	const float Distance = static_cast<float>(FVector::Dist2D(Player->GetActorLocation(), Boss->GetActorLocation()));
	TestEqual(TEXT("set-up: the player is 20 m out"), Distance, 2000.0f, 1.0f);
	TestTrue(TEXT("set-up: past the 14 m Dive and Mind Rain reached until the sixth fight"),
			 Distance > Psyker_t::DiveLengthCm && Distance > ACataclysmGatekeeperCharacter::GatekeeperNoticeRadiusCm);
	const FString Before = Brain->AbilityChoiceLine(Distance, Psyker_t::MindRainAbility);
	AddInfo(Before);
	TestTrue(TEXT("**in the air at 20 m, Mind Rain and Dive are both ready**"),
			 Before.Contains(TEXT("ready: Mind Rain, Dive;")));
	TestTrue(TEXT("**and nothing is out of range**"), Before.Contains(TEXT("out of range: none")));

	// ONE COOLDOWN OF DIVE'S, IN TWENTIETHS OF A SECOND: the clock and its brain's timer, and the Psyker and its
	// movement component ticked as its own frame would tick them.
	const float Step = 0.05f;
	const float Start = static_cast<float>(World->GetTimeSeconds());
	float RainBegunAfter = -1.0f;
	float DiveBegunAfter = -1.0f;
	FString AsItDived;
	while (static_cast<float>(World->GetTimeSeconds()) < Start + Psyker_t::DiveCooldownSeconds - 0.5f * Step)
	{
		CataclysmTestWorld::RunClock(World, Step, Step);
		const float Now = static_cast<float>(World->GetTimeSeconds());
		Boss->Tick(Step);
		if (UCharacterMovementComponent* Moves = Boss->GetCharacterMovement())
		{
			Moves->TickComponent(Step, LEVELTICK_All, nullptr);
		}
		if (RainBegunAfter < 0.0f && Brain->WindingUpAbility == Psyker_t::MindRainAbility)
		{
			RainBegunAfter = Now - Start;
		}
		if (DiveBegunAfter < 0.0f && Brain->WindingUpAbility == Psyker_t::DiveAbility)
		{
			DiveBegunAfter = Now - Start;
			AsItDived = Brain->AbilityChoiceLine(Distance, Psyker_t::DiveAbility);
		}
	}
	AddInfo(FString::Printf(TEXT("Mind Rain begun %.2f s in, Dive %.2f s in (-1: never); %d abilities landed."),
							RainBegunAfter, DiveBegunAfter, Brain->AbilitiesUsed));
	AddInfo(AsItDived);
	TestTrue(TEXT("**it begins Mind Rain at the player 20 m away**"), RainBegunAfter >= 0.0f);
	TestTrue(FString::Printf(TEXT("**it begins Dive at the player 20 m away within Dive's %.0f s cooldown**"),
							 Psyker_t::DiveCooldownSeconds),
			 DiveBegunAfter >= 0.0f && DiveBegunAfter <= Psyker_t::DiveCooldownSeconds);
	TestTrue(TEXT("**and as it dives, its line says Mind Rain is cooling down**"),
			 AsItDived.Contains(TEXT("cooling down: Mind Rain ")));
	TestFalse(TEXT("set-up: the player was never killed"), UCataclysmSkillEffects::IsDead(Player));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerLoadedBelowTwentyPercent,
	"Cataclysm.Psyker.AFightLoadedAtOrBelowTwentyPercentSplits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerLoadedBelowTwentyPercent::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// THE COORDINATING SESSION'S JUDGEMENT, 2026-12-04: its bodies are not saved, so a fight saved during the split comes
	// back as one Psyker holding their health, at or below 20%, and splits again on its first frame.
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
	// AS A LOAD WRITES IT: its health straight onto the attribute, then its phase from that health.
	const float Loaded = MaxHealthOf(Boss) * 0.15f;
	WoundTo(Boss, Loaded);
	Boss->RefreshPhase();
	Boss->PhaseChangeEndsAtSeconds = -1.0f;
	if (!TestEqual(TEXT("set-up: loaded in phase 3"), Boss->CurrentPhase(), 3))
	{
		return false;
	}
	TestFalse(TEXT("set-up: on the ground"), Boss->bAirborne);
	Boss->Tick(0.0f);
	if (!TestTrue(TEXT("**it splits on its first frame**"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::JumpingOut))
	{
		return false;
	}
	TestEqual(TEXT("**into three bodies**"), BodiesOf(Boss).Num(), 3);
	TestEqual(TEXT("**holding 2.5 times the health it was loaded with**"), SumOfTheBodies(Boss), Loaded * 2.5f, 1.0f);
	TestEqual(TEXT("**its own health is still what it was loaded with**"), HealthOf(Boss), Loaded, 1.0f);
	TestTrue(TEXT("**so a save made now stores no more than the split health, and a load splits again at once**"),
		FCataclysmSaveGather::CreatureFrom(*Boss).Health
			<= MaxHealthOf(Boss) * Psyker_t::MirrorSplitHealthFraction + 0.5f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerSplitInWarsRoundRoom,
	"Cataclysm.Psyker.InTheRoundBossRoomItsBodiesLandOnOpenFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerSplitInWarsRoundRoom::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// THE ROUND BOSS ROOM WAR IS BUILDING, as the coordinating session gave it on 2026-12-04: 44 m across inside, the
	// wall's inner face 22 m from the centre, the boss at the centre, four round pillars 4 m across centred 8 m out on
	// the axes. Every landing point is on open floor wherever the player stands; and "a point that falls on a pillar or
	// a wall moves to the nearest open floor", here a pillar set down on one.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	constexpr float PillarRadius = 200.0f;
	constexpr float PillarOut = 800.0f;
	constexpr float WallInside = 2200.0f;
	const TArray<FVector> Pillars = {FVector(PillarOut, 0.0f, 0.0f), FVector(-PillarOut, 0.0f, 0.0f),
									 FVector(0.0f, PillarOut, 0.0f), FVector(0.0f, -PillarOut, 0.0f)};
	for (const FVector& Pillar : Pillars)
	{
		// A SQUARE THAT HOLDS THE ROUND PILLAR, so a body clear of it is clear of the pillar.
		if (!SpawnWall(World, Pillar, FVector(PillarRadius, PillarRadius, 400.0f)))
		{
			AddError(TEXT("could not raise a pillar"));
			return false;
		}
	}

	const Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Boss)
	{
		AddError(TEXT("could not spawn the Psyker"));
		return false;
	}
	const float BodyRadius = Boss->GetCapsuleComponent()->GetScaledCapsuleRadius();
	for (int32 Degrees = 0; Degrees < 360; Degrees += 15)
	{
		const FVector Player = FVector(FMath::Cos(FMath::DegreesToRadians(static_cast<float>(Degrees))),
									   FMath::Sin(FMath::DegreesToRadians(static_cast<float>(Degrees))), 0.0f)
			* 1000.0f;
		for (const FVector& Point : Boss->MirrorSplitLandingPoints(FVector::ZeroVector, Player))
		{
			const double Out = FVector::Dist2D(Point, FVector::ZeroVector);
			TestEqual(TEXT("**every point is on the 13 m circle: no pillar is in the way**"), Out, 1300.0, 0.5);
			TestTrue(TEXT("**inside the room's wall**"), Out + BodyRadius < WallInside);
			for (const FVector& Pillar : Pillars)
			{
				TestTrue(TEXT("**clear of every pillar**"),
					FMath::Abs(Point.X - Pillar.X) > PillarRadius + BodyRadius
						|| FMath::Abs(Point.Y - Pillar.Y) > PillarRadius + BodyRadius);
			}
		}
	}

	// A PILLAR ON THE FIRST POINT FOR A PLAYER DUE EAST: it moves inward until a body fits, and the others do not.
	const FVector East(1000.0f, 0.0f, 0.0f);
	const TArray<FVector> Before = Boss->MirrorSplitLandingPoints(FVector::ZeroVector, East);
	if (!SpawnWall(World, Before[0], FVector(PillarRadius, PillarRadius, 400.0f)))
	{
		AddError(TEXT("could not raise the pillar on a point"));
		return false;
	}
	const TArray<FVector> After = Boss->MirrorSplitLandingPoints(FVector::ZeroVector, East);
	const double Moved = FVector::Dist2D(After[0], FVector::ZeroVector);
	TestTrue(TEXT("**the point under the pillar moves toward the middle**"), Moved < 1300.0 - PillarRadius);
	TestTrue(TEXT("**and stays out in the room, not pulled to the middle**"), Moved > 1300.0 - 2.0 * (PillarRadius + BodyRadius) - 50.0);
	TestEqual(TEXT("**along its own line out**"),
		FMath::Abs(FVector::DotProduct(After[0].GetSafeNormal2D(), Before[0].GetSafeNormal2D())), 1.0, 0.001);
	TestEqual(TEXT("the other two stay where they were"), FVector::Dist2D(After[1], Before[1]), 0.0, 0.5);
	TestEqual(TEXT("the other two stay where they were"), FVector::Dist2D(After[2], Before[2]), 0.0, 0.5);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerSplitTakesDownAWindUpsMarker,
	"Cataclysm.Psyker.TheSplitTakesDownTheMarkerOfTheWindUpItCancels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerSplitTakesDownAWindUpsMarker::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// RULED 2026-12-04 BY THE COORDINATING SESSION: a marker left up after the split cancels its wind-up warns of an
	// attack that never lands. The split cancels the wind-up through the brain, which takes its marker down.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-3000.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}
	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Boss->GetController());
	if (!TestNotNull(TEXT("set-up: it has a brain"), Brain))
	{
		return false;
	}

	// JUST ABOVE 20%, WINDING UP MIND LASH WITH ITS MARKER UP, AS ITS BRAIN LEAVES IT.
	BringToTheSplit(Attacker, Boss, Psyker_t::MirrorSplitHealthFraction + 0.01f);
	if (!TestTrue(TEXT("set-up: not split yet"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::NotYet))
	{
		return false;
	}
	Brain->WindingUpAbility = Psyker_t::MindLashAbility;
	ACataclysmTelegraphMarker* Marker =
		ACataclysmTelegraphMarker::ShowCircle(Boss, Boss->GetActorLocation(), Psyker_t::MindLashRadiusCm, 10.0f);
	Brain->WindUpMarker = Marker;
	if (!TestTrue(TEXT("set-up: its wind-up's marker is up"), IsValid(Marker)))
	{
		return false;
	}

	WoundTo(Boss, MaxHealthOf(Boss) * Psyker_t::MirrorSplitHealthFraction);
	Boss->Tick(0.0f);
	if (!TestTrue(TEXT("set-up: it split"), Boss->IsSplitApart()))
	{
		return false;
	}
	TestEqual(TEXT("**the split cancels its wind-up**"), Brain->WindingUpAbility, static_cast<int32>(INDEX_NONE));
	TestFalse(TEXT("**and no marker of it stands**"), IsValid(Marker));
	TestFalse(TEXT("and its brain holds none"), Brain->WindUpMarker.IsValid());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerLoadedPastPhaseOneRaisesNoAnchors,
	"Cataclysm.Psyker.AFightLoadedPastPhaseOneRaisesNoSoulAnchors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerLoadedPastPhaseOneRaisesNoAnchors::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// RULED 2026-12-04 BY THE COORDINATING SESSION: the anchors are phase 1's, so they rise only for a fight whose health
	// is above 65% when it first has one. A fight loaded at 50% raises none; its control, a fight loaded at 90%, raises
	// three. Each in a world of its own, since a Psyker takes up the anchors it finds standing.
	auto AnchorsForAFightLoadedAt = [this](float Fraction) -> int32
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			AddError(TEXT("could not make a world"));
			return -1;
		}
		ON_SCOPE_EXIT { TearDown(World); };
		Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
		if (!Boss)
		{
			AddError(TEXT("could not spawn the Psyker"));
			return -1;
		}
		// AS A LOAD WRITES IT: its health straight onto the attribute, then its phase from that health.
		WoundTo(Boss, MaxHealthOf(Boss) * Fraction);
		Boss->RefreshPhase();
		Boss->PhaseChangeEndsAtSeconds = -1.0f;
		Boss->Tick(0.0f);
		Boss->Tick(0.0f);
		return CountOf<ACataclysmSoulAnchorCharacter>(World);
	};

	TestEqual(TEXT("**a fight loaded at 50% raises no anchors**"), AnchorsForAFightLoadedAt(0.50f), 0);
	TestEqual(TEXT("**its control: a fight loaded at 90% raises three**"), AnchorsForAFightLoadedAt(0.90f),
		Psyker_t::SoulAnchorCount);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerBodiesCarryItsContributions,
	"Cataclysm.Psyker.AContributedPsykersBodiesCarryItsContributions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerBodiesCarryItsContributions::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;
	using Combat = UCataclysmCombatAttributeSet;
	using ESub = ECataclysmDungeonSubType;

	// THE COORDINATING SESSION'S JUDGEMENT OF 2026-12-04: a Mirror Split body carries every contribution of the Psyker
	// it splits from (slice S4, `FCataclysmArenaBossStrength`). Until then the bodies copied the health, damage, armour
	// and modifiers the contributions raise, because those are the Psyker's Starting figures and its rows, and lost the
	// Timed contributions' attack speed, which `SecondsBetweenAttacks` applies after the interval a body copies.
	//
	// THIS TEST REPEATS THE WRITES OF `ACataclysmDungeonGameMode::GiveTheArenaBossItsContributions` AND DOES NOT CALL
	// IT: the same three fields, then the same setters (health, damage, armour, the modifier draw), in the same order,
	// from `FCataclysmArenaBossStrength::For` on what one arena holds. It does not call that function because the
	// function needs a game mode, a run and an entered Cataclysm dungeon, which builds a floor that places its own
	// Psyker; the bodies would then land among that floor's walls, and the build could write a test save. Here the
	// bodies land in an empty world, as the other split tests' do. `Cataclysm.ArenaContributions.` checks that the
	// function makes these writes (the coordinating session's approval of this, 2026-12-04).
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-3000.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker"));
		return false;
	}
	// A DAMAGE AND AN ARMOUR AS A FLOOR'S SPAWNER SETS THEM, which a creature spawned bare does not hold: the
	// contributions multiply these.
	Boss->SetAttackDamage(500.0f);
	Boss->SetArmour(1000.0f);
	const float PlainInterval = Boss->SecondsBetweenAttacks();
	const float PlainDamage = Boss->GetStartingAttackDamage();
	const float PlainArmour = Boss->GetStartingArmour();

	// TEN TIMED, TEN ELITE, TEN SACRIFICIAL, FIVE SIEGE AND EIGHT VOLATILE, all in Demonic's one arena.
	TArray<FCataclysmContribution> Given;
	const TPair<ESub, int32> Counts[] = {
		{ESub::Timed, 10}, {ESub::Elite, 10}, {ESub::Sacrificial, 10}, {ESub::Siege, 5}, {ESub::Volatile, 8}};
	for (const TPair<ESub, int32>& Count : Counts)
	{
		for (int32 Index = 0; Index < Count.Value; ++Index)
		{
			FCataclysmContribution One;
			One.Sender = ECataclysmType::Demonic;
			One.SubType = Count.Key;
			Given.Add(One);
		}
	}
	const FCataclysmArenaContributions Held = UCataclysmEmpireRun::ContributionsToTheArenaOf(
		ECataclysmType::Demonic, TArray<ECataclysmType>{ECataclysmType::Demonic}, Given);
	const FCataclysmArenaBossStrength Strength = FCataclysmArenaBossStrength::For(Held, /*bTheBossCalls=*/false);

	Boss->ContributedAttackSpeedMultiplier = Strength.AttackSpeedMultiplier;
	Boss->ContributedCreaturesPerCall = Strength.ExtraCreaturesPerCall;
	Boss->ContributedModifiers = Strength.ExtraModifiers;
	Boss->SetHealth(Boss->GetStartingMaxHealth() * Strength.HealthMultiplier);
	Boss->SetAttackDamage(Boss->GetStartingAttackDamage() * Strength.DamageMultiplier);
	if (Boss->GetStartingArmour() > 0.0f)
	{
		Boss->SetArmour(Boss->GetStartingArmour() * Strength.ArmourMultiplier);
	}
	Boss->DrawModifiersForRarity(/*FromTheFloor=*/7);

	// SET-UP: every figure the contributions reach moved on the Psyker.
	if (!TestTrue(TEXT("set-up: the Timed contributions shortened its interval"),
			Boss->SecondsBetweenAttacks() < PlainInterval * 0.9f)
		|| !TestTrue(TEXT("set-up: the Sacrificial ones raised its damage"),
			Boss->GetStartingAttackDamage() > PlainDamage * 1.1f)
		|| !TestTrue(TEXT("set-up: the Siege ones raised its armour"), Boss->GetStartingArmour() > PlainArmour * 1.1f)
		|| !TestEqual(TEXT("set-up: eight Volatile are two more modifiers"), Boss->ContributedModifiers, 2))
	{
		return false;
	}
	const float Damage = AttributeOf(Boss, Combat::GetAttackDamageAttribute());
	const float Armour = AttributeOf(Boss, Combat::GetArmorAttribute());

	BringToTheSplit(Attacker, Boss, Psyker_t::MirrorSplitHealthFraction);
	const TArray<Body_t*> Bodies = BodiesOf(Boss);
	if (!TestEqual(TEXT("set-up: it split into three"), Bodies.Num(), 3))
	{
		return false;
	}
	for (const Body_t* Body : Bodies)
	{
		// ITS OWN 2 SECONDS, SCALED BY THE SAME CONTRIBUTIONS (ruling C of 2026-12-05 replaced the copy for the interval).
		TestEqual(TEXT("**a body's own interval is shortened as the contributed Psyker's is**"),
			Body->SecondsBetweenAttacks(),
			Boss->SecondsBetweenAttacks() * Body->DesignedSecondsBetweenAttacks() / Boss->DesignedSecondsBetweenAttacks(),
			0.0001f);
		TestEqual(TEXT("**it holds the Timed contributions' multiplier**"), Body->ContributedAttackSpeedMultiplier,
			Boss->ContributedAttackSpeedMultiplier);
		TestEqual(TEXT("**its attack damage is the contributed Psyker's**"),
			AttributeOf(Body, Combat::GetAttackDamageAttribute()), Damage, 0.01f);
		TestEqual(TEXT("**and its armour**"), AttributeOf(Body, Combat::GetArmorAttribute()), Armour, 0.01f);
		TestTrue(TEXT("**and the modifiers the Volatile ones drew**"), Body->ModifierRows == Boss->ModifierRows);
		TestEqual(TEXT("**and their count**"), Body->ContributedModifiers, Boss->ContributedModifiers);
		TestEqual(TEXT("and the creatures per call, none for a Psyker"), Body->ContributedCreaturesPerCall,
			Boss->ContributedCreaturesPerCall);
	}
	TestEqual(TEXT("**the three hold 2.5 times the contributed Psyker's health between them**"), SumOfTheBodies(Boss),
		MaxHealthOf(Boss) * Psyker_t::MirrorSplitHealthFraction * 2.5f, 2.5f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerDiesWithItsLastBodyEvenIfImmuneToItsKiller,
	"Cataclysm.Psyker.ItDiesWithItsLastBodyEvenWhenItIsImmuneToTheBodysKiller",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerDiesWithItsLastBodyEvenIfImmuneToItsKiller::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// A PLAYER WEARING "Enemies that have been alive for more than 15 seconds become immune to your damage until you
	// disengage for 3 seconds" who struck the Psyker more than 15 seconds ago in one unbroken combat: the Psyker is
	// immune to them. Killing its three bodies, which are new creatures and not immune, must still kill it, because the
	// death the split owes is not the wearer's damage. The coordinating session's judgement, 2026-12-05. Until then the
	// health loss in `DieWithItsLastBody` was refused, and the Psyker came back in phase 3 instead of dying.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-3000.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	UCataclysmAbilitySystemComponent* Wearer =
		Attacker ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Attacker)) : nullptr;
	const UCataclysmAbilitySystemComponent* Struck =
		Boss ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Boss)) : nullptr;
	if (!Attacker || !Boss || !Wearer || !Struck)
	{
		AddError(TEXT("could not spawn the attacker and the Psyker with their ability systems"));
		return false;
	}

	// THE ROW'S STAT LINE, 15 seconds flat, as a worn enchantment writes it.
	{
		FCataclysmStatModifier Flat;
		Flat.Bucket = ECataclysmStatBucket::Flat;
		Flat.Source = ECataclysmModifierSource::Enchantment;
		Flat.Value = 15.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line =
			Inputs.FindOrAdd(FName(UCataclysmAbilitySystemComponent::EnemiesImmuneAfterSecondsStat));
		Line.Base = 0.0f;
		Line.Modifiers = {Flat};
		Wearer->SetStatInputs(MoveTemp(Inputs));
	}

	// ITS FIRST BLOW ON THE PSYKER, at the world's time 0, then the split.
	if (!TestTrue(TEXT("set-up: the wearer's first blow on the Psyker takes health"),
			WhatABlowTakes(Attacker, Boss, 100.0f) > 0.0f))
	{
		return false;
	}
	BringToTheSplit(Attacker, Boss, Psyker_t::MirrorSplitHealthFraction);
	const TArray<Body_t*> Bodies = BodiesOf(Boss);
	if (!TestEqual(TEXT("set-up: it split into three"), Bodies.Num(), 3))
	{
		return false;
	}
	StepTo(Boss, LandsAt);

	// SIXTEEN SECONDS OF UNBROKEN COMBAT, a blow of the wearer's every second, as the fight on its bodies would be.
	for (int32 Second = 0; Second < 16; ++Second)
	{
		World->TimeSeconds += 1.0f;
		Wearer->NoteHitDealt();
	}
	if (!TestTrue(TEXT("set-up: the Psyker is now immune to the wearer"), Struck->IsImmuneToDamageOf(Wearer)))
	{
		return false;
	}

	for (Body_t* Body : Bodies)
	{
		Kill(Attacker, Body);
	}
	StepTo(Boss, LandsAt + 0.5f);
	TestTrue(TEXT("set-up: every body was killed by the wearer"),
		Bodies.Num() == 3 && UCataclysmSkillEffects::IsDead(Bodies[0]) && UCataclysmSkillEffects::IsDead(Bodies[1])
			&& UCataclysmSkillEffects::IsDead(Bodies[2]));
	TestTrue(TEXT("**every body killed, it is dead, though it is immune to their killer**"),
		UCataclysmSkillEffects::IsDead(Boss));
	TestTrue(TEXT("with no finale"), Boss->MirrorSplit == Psyker_t::EMirrorSplit::AllKilled);
	TestTrue(TEXT("CONTROL: and the wearer's ordinary blows are still refused by a creature immune to it"),
		Struck->IsImmuneToDamageOf(Wearer));
	return true;
}

// --------------------------------------------------------------------------
// Its steady damage and its cap, 2026-12-05
// --------------------------------------------------------------------------

/**
 * THE DAMAGE THAT LANDS, added on 2026-12-05 after the owner's play of the fight: "Also, make sure that boss actually
 * does damage. Not everything needs to be some slow wind up ability the player can dodge, it's ok if they get hit by
 * stuff. This is a gear check as well as a boss fight". Psychic Bolt, Psychic Pressure and the pillars' beams, ruled by
 * the coordinating session under the owner's delegation; their percentages are provisional. And Psychic Collapse at
 * the cap of the body it stands in, which a rung's scale makes larger.
 */
namespace CataclysmPsykerSteadyDamageTest
{
	/** A player character with its ability system on its player state, as `CataclysmHitLogTests.cpp` builds one. */
	static ACataclysmPlayerCharacter* SpawnPsykerTestPlayer(UWorld* World, const FVector& Where)
	{
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
		if (State == nullptr || Player == nullptr)
		{
			return nullptr;
		}
		Player->SetPlayerState(State);
		Player->OnRep_PlayerState();
		return Player;
	}

	/** Flies every shot of its last volley to where it stops, a frame at a time, as the world's ticks would. */
	static void FlyLastVolley(const ACataclysmPsykerCharacter* Boss)
	{
		for (const TWeakObjectPtr<ACataclysmProjectile>& Weak : Boss->LastPillarShots)
		{
			ACataclysmProjectile* Shot = Weak.Get();
			for (int32 Frame = 0; Frame < 600 && IsValid(Shot) && Shot->Step(1.0f / 60.0f); ++Frame)
			{
			}
		}
	}

	/** How many shots of its last volley have stopped. */
	static int32 ShotsStopped(const ACataclysmPsykerCharacter* Boss)
	{
		int32 Stopped = 0;
		for (const TWeakObjectPtr<ACataclysmProjectile>& Shot : Boss->LastPillarShots)
		{
			Stopped += Shot.IsValid() && Shot->bFinished ? 1 : 0;
		}
		return Stopped;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerPsychicBoltIsAQuickCast,
	"Cataclysm.Psyker.PsychicBoltIsAQuickCastFiredFlatBeyondMindLash",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerPsychicBoltIsAQuickCast::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// A RANGED ATTACK ON THE GROUND, so a player who keeps their distance is still struck: a quick cast with no marker,
	// in the Corrupted Sentinel's Siege Bolt shape, chosen only beyond Mind Lash's 3 m.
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

	const TArray<FCataclysmEnemyAbility> Abilities = Boss->EnemyAbilities();
	if (!TestTrue(TEXT("set-up: it has a Psychic Bolt entry"), Abilities.IsValidIndex(Psyker_t::PsychicBoltAbility)))
	{
		return false;
	}
	const FCataclysmEnemyAbility& Bolt = Abilities[Psyker_t::PsychicBoltAbility];
	TestEqual(TEXT("Psychic Bolt is its Psychic Bolt"), Bolt.Name, FName(TEXT("Psychic Bolt")));
	TestEqual(TEXT("**it is chosen on the ground**"), Bolt.Phase, 1);
	TestEqual(TEXT("**only beyond Mind Lash's 3 m**"), Bolt.MinRangeCm, Psyker_t::MindLashRadiusCm);
	TestEqual(TEXT("and out to where it notices a target"), Bolt.MaxRangeCm, Psyker_t::GatekeeperNoticeRadiusCm);
	TestEqual(TEXT("**with no cooldown: its attack interval spaces it**"), Bolt.CooldownSeconds, 0.0f);
	TestEqual(TEXT("**cast in the quick cast's 0.5 s**"), Bolt.WindUpSeconds, FCataclysmEnemyAbility::QuickCastSeconds);
	TestTrue(TEXT("**with no marker on the ground**"), Bolt.bDrawsNoMarker);
	TestFalse(TEXT("and not its basic attack, which Mind Lash stays"), Bolt.bIsBasicAttack);
	TestTrue(TEXT("a projectile"), Bolt.Shape == ECataclysmSkillShape::Projectile);
	TestFalse(TEXT("fired flat, never lobbed"), Bolt.bArcsOntoItsTarget);

	ACataclysmEnemyCharacter* Target = SpawnOn(World, ECataclysmTeam::Players, FVector(800.0f, 0.0f, 0.0f), 1000.0f);
	if (!Target)
	{
		AddError(TEXT("could not spawn its target"));
		return false;
	}
	Boss->UseEnemyAbility(Psyker_t::PsychicBoltAbility, Target, Target->GetActorLocation());
	const ACataclysmProjectile* Fired = Boss->LastBoltFired.Get();
	if (!TestNotNull(TEXT("**it fires a bolt**"), Fired))
	{
		return false;
	}
	TestEqual(TEXT("**flat, at its 14 m a second**"), Fired->SpeedCmPerSecond, 1400.0f);
	TestEqual(TEXT("**with no flight time, so it is not lobbed**"), Fired->FlightSeconds, 0.0f);
	TestEqual(TEXT("**half a metre across its radius**"), Fired->RadiusCm, 50.0f);
	TestTrue(TEXT("**as a quick cast**"), Fired->bQuickCast);
	TestEqual(TEXT("**at 60% of a hit, since the owner's sixth play**"), Fired->DamagePercentOfAHit(), 60.0f);

	// IN THE AIR IT IS NEVER CHOSEN, as none of its ground attacks is.
	WoundTo(Boss, 100000.0f * (Psyker_t::PsykerSecondPhaseHealthFraction - 0.01f));
	if (!TestTrue(TEXT("set-up: wounded past 65%, it rises"), Boss->bAirborne))
	{
		return false;
	}
	TestEqual(TEXT("**in the air Psychic Bolt is never chosen**"),
		Boss->EnemyAbilities()[Psyker_t::PsychicBoltAbility].Phase, Psyker_t::PhaseNeverReached);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerPsychicPressure,
	"Cataclysm.Psyker.PsychicPressureStrikesWithinSixMetresOnceASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerPsychicPressure::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// AN AURA HELD ON FOR AS LONG AS IT LIVES: whatever is hostile within 6 m of it is struck once a second, from a
	// second after its first frame, and whatever stands farther off is not.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	ACataclysmEnemyCharacter* Near = SpawnOn(World, ECataclysmTeam::Players, FVector(400.0f, 0.0f, 0.0f), 100000.0f);
	ACataclysmEnemyCharacter* Far = SpawnOn(World, ECataclysmTeam::Players, FVector(800.0f, 0.0f, 0.0f), 100000.0f);
	if (!Boss || !Near || !Far)
	{
		AddError(TEXT("could not spawn the Psyker and the two it could strike"));
		return false;
	}
	Boss->SetAttackDamage(1000.0f);
	TestEqual(TEXT("its radius is 6 m"), Psyker_t::PsychicPressureRadiusCm, 600.0f);
	TestEqual(TEXT("at 40% of a hit a second"), Psyker_t::PsychicPressurePercentPerSecond, 40.0f);

	TestFalse(TEXT("**its first frame starts the clock and strikes nothing**"), Boss->StepSteadyDamage(0.0f));
	TestFalse(TEXT("nor half a second later"), Boss->StepSteadyDamage(0.5f));
	TestEqual(TEXT("so the one within 6 m is untouched so far"), HealthOf(Near), 100000.0f);
	TestTrue(TEXT("**a second after its first frame, it pulses**"), Boss->StepSteadyDamage(1.0f));
	const float NearAfterOne = HealthOf(Near);
	TestTrue(TEXT("**the one 4 m away is struck**"), NearAfterOne < 100000.0f);
	TestEqual(TEXT("**the one 8 m away is not**"), HealthOf(Far), 100000.0f);
	TestFalse(TEXT("**not again half a second on**"), Boss->StepSteadyDamage(1.5f));
	TestTrue(TEXT("**and again a second on**"), Boss->StepSteadyDamage(2.0f));
	TestTrue(TEXT("striking the near one a second time"), HealthOf(Near) < NearAfterOne);
	TestEqual(TEXT("and still not the far one"), HealthOf(Far), 100000.0f);
	TestEqual(TEXT("CONTROL: a pulse is the near one's blow alone, the far one 8 m off untouched"),
		Boss->PulseSteadyDamage(), 1);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerPillarShots,
	"Cataclysm.Psyker.EachPillarStandingFiresADodgeableShotEverySixSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerPillarShots::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;
	using namespace CataclysmPsykerSteadyDamageTest;

	// THE OWNER, after a second loss on 2026-12-05: "Ok, the issue is the beams from the pillars are instant,
	// undodgeable, an have no projectile you can even see." Ruled that day: each pillar standing fires a shot, flat,
	// toward where the player stood; a shot that lands is a blow and one stepped aside from is nothing. A broken pillar
	// fires no more. After the owner's sixth play the same day: every 6 seconds at 30% of a hit (every 2 at 10% until
	// then), and applying the Psyker's on-hit modifiers.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-3000.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	// 20 M AWAY, past Psychic Pressure's 6 m, so every blow it takes is a shot's.
	ACataclysmPlayerCharacter* Player = SpawnPsykerTestPlayer(World, FVector(2000.0f, 0.0f, 0.0f));
	if (!Attacker || !Boss || !Player)
	{
		AddError(TEXT("could not spawn the attacker, the Psyker and the player"));
		return false;
	}
	Boss->SetAttackDamage(30.0f); // EACH SHOT 30% OF IT, 9 sent: the one volley that lands takes 27 of the player's 100.
	TestEqual(TEXT("**a volley every 6 seconds**"), Psyker_t::PillarShotIntervalSeconds, 6.0f);
	TestEqual(TEXT("**each shot at 30% of a hit**"), Psyker_t::PillarShotDamagePercent, 30.0f);
	TestTrue(TEXT("set-up: the player is whom a shot is aimed at"), Boss->PillarShotTarget() == Player);

	// THE CLOCK, BEFORE ANY PILLAR STANDS, so no volley it calls for fires anything.
	TestFalse(TEXT("**its first frame starts the clock and fires nothing**"), Boss->StepPillarShots(0.0f));
	TestFalse(TEXT("**nor five seconds later**"), Boss->StepPillarShots(5.0f));
	TestTrue(TEXT("**six seconds after its first frame, a volley**"), Boss->StepPillarShots(6.0f));
	TestFalse(TEXT("**not again three seconds on**"), Boss->StepPillarShots(9.0f));
	TestTrue(TEXT("**and again six seconds on**"), Boss->StepPillarShots(12.0f));
	TestEqual(TEXT("CONTROL: with no pillar standing, a volley is no shot"), Boss->FirePillarShots(), 0);

	if (!TestEqual(TEXT("set-up: its three anchors rise"), Boss->RaiseSoulAnchors(), Psyker_t::SoulAnchorCount))
	{
		return false;
	}
	const float Before = HealthOf(Player);
	if (!TestEqual(TEXT("**three anchors standing fire three shots**"), Boss->FirePillarShots(), 3))
	{
		return false;
	}
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const ACataclysmProjectile* Shot = Boss->LastPillarShots[Index].Get();
		const ACataclysmEnemyCharacter* Pillar = Boss->SoulAnchors[Index].Get();
		if (!TestTrue(TEXT("set-up: each shot and the anchor that fired it"), Shot && Pillar))
		{
			return false;
		}
		const FVector Out = Shot->StartedAt - Pillar->GetActorLocation();
		const FVector ToPlayer = Player->GetActorLocation() - Pillar->GetActorLocation();
		const float Clear = Pillar->GetCapsuleComponent()->GetScaledCapsuleRadius() + Shot->RadiusCm;
		TestTrue(*FString::Printf(TEXT("**shot %d starts outside its pillar: %.0f cm out, past %.0f**"), Index,
								  Out.Size2D(), Clear), Out.Size2D() > Clear);
		TestTrue(*FString::Printf(TEXT("**shot %d starts on the player's side of it**"), Index),
			FVector::DotProduct(Out.GetSafeNormal2D(), ToPlayer.GetSafeNormal2D()) > 0.99f);
		TestEqual(TEXT("**at 30% of a hit**"), Shot->DamagePercentOfAHit(), 30.0f);
		TestEqual(TEXT("**flat, at 10 m a second**"), Shot->SpeedCmPerSecond, 1000.0f);
		TestEqual(TEXT("**with no flight time, so it is not lobbed**"), Shot->FlightSeconds, 0.0f);
		TestTrue(TEXT("**drawn as a quick cast**"), Shot->bQuickCast);
		TestFalse(TEXT("**applying the Psyker's on-hit modifiers**"), Shot->bAppliesNoOnHitModifiers);
	}
	TestEqual(TEXT("**nothing lands as it is fired: the flight is what is stepped out of**"), HealthOf(Player), Before);
	FlyLastVolley(Boss);
	TestEqual(TEXT("set-up: every shot of the volley stopped"), ShotsStopped(Boss), 3);
	const float AfterLanding = HealthOf(Player);
	TestTrue(TEXT("**a volley at a player who stands still lands**"), AfterLanding < Before);

	// THE DODGE: a volley, then the player steps 4 m aside before it arrives. 4 m clears each of the three lines from
	// the anchors to where the player stood by 3.3 m or more, and the blast at the end of each is 0.5 m.
	if (!TestEqual(TEXT("set-up: a second volley"), Boss->FirePillarShots(), 3))
	{
		return false;
	}
	Player->SetActorLocation(FVector(2000.0f, 400.0f, Player->GetActorLocation().Z));
	FlyLastVolley(Boss);
	TestEqual(TEXT("set-up: every shot of it stopped"), ShotsStopped(Boss), 3);
	TestEqual(TEXT("**stepped aside from, the volley takes nothing**"), HealthOf(Player), AfterLanding);

	for (int32 Broken = 1; Broken <= 3; ++Broken)
	{
		Kill(Attacker, Boss->SoulAnchors[Broken - 1].Get());
		TestEqual(*FString::Printf(TEXT("**with %d broken, %d fire**"), Broken, 3 - Broken), Boss->FirePillarShots(),
			3 - Broken);
	}
	// A DEAD PLAYER IS NO TARGET, so the counts above would read 0 for that reason alone.
	TestFalse(TEXT("set-up: the player lived through every shot"), UCataclysmSkillEffects::IsDead(Player));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerPillarShotFliesOn,
	"Cataclysm.Psyker.APillarShotFliesOnPastWhereThePlayerStoodSoASidestepDodgesItAndAStepBackDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerPillarShotFliesOn::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;
	using namespace CataclysmPsykerSteadyDamageTest;

	// THE OWNER, after the seventh play on 2026-12-06: "I think we need to increase the range of the pillar fireballs".
	// Ruled that day: a shot is still aimed at where the player stood, and flies on past it to the round room's width.
	// One anchor standing and the player 10 m from it: a step of 3 m across the shot's line dodges it, and a step of
	// 3 m straight back along the line does not. Until the ruling the shot stopped where the player had stood, so the
	// step back dodged it too.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-3000.0f, 0.0f, 0.0f), 1000.0f);
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	ACataclysmPlayerCharacter* Player = SpawnPsykerTestPlayer(World, FVector(2000.0f, 0.0f, 0.0f));
	if (!Attacker || !Boss || !Player)
	{
		AddError(TEXT("could not spawn the attacker, the Psyker and the player"));
		return false;
	}
	Boss->SetAttackDamage(30.0f); // A SHOT 30% OF IT, 9 sent.
	TestEqual(TEXT("**a shot reaches 44 m, the round boss room's width**"), Psyker_t::SteadyShotReachCm(), 4400.0f);
	if (!TestEqual(TEXT("set-up: its three anchors rise"), Boss->RaiseSoulAnchors(), Psyker_t::SoulAnchorCount))
	{
		return false;
	}
	// ONE ANCHOR LEFT STANDING, so a volley is one shot along one line.
	Kill(Attacker, Boss->SoulAnchors[1].Get());
	Kill(Attacker, Boss->SoulAnchors[2].Get());
	const ACataclysmEnemyCharacter* Anchor = Boss->SoulAnchors[0].Get();
	if (!TestNotNull(TEXT("set-up: the anchor left standing"), Anchor))
	{
		return false;
	}

	// OUTWARD FROM THE PSYKER, so the player stands 22 m from it, beyond Psychic Pressure, and the attacker is put on
	// the far side, off every line a shot flies.
	const float Z = Player->GetActorLocation().Z;
	const FVector From = Anchor->GetActorLocation();
	const FVector Along = FVector(From.X, From.Y, 0.0f).GetSafeNormal();
	const FVector Across(-Along.Y, Along.X, 0.0f);
	const FVector Stood = FVector(From.X, From.Y, Z) + Along * 1000.0f;
	Attacker->SetActorLocation(-Along * 3000.0f);

	const auto VolleyThenStepTo = [Boss, Player, &Stood](const FVector& StepTo) -> const ACataclysmProjectile*
	{
		Player->SetActorLocation(Stood);
		if (Boss->FirePillarShots() != 1)
		{
			return nullptr;
		}
		Player->SetActorLocation(StepTo);
		FlyLastVolley(Boss);
		return Boss->LastPillarShots[0].Get();
	};

	const float Before = HealthOf(Player);
	const ACataclysmProjectile* Aside = VolleyThenStepTo(Stood + Across * 300.0f);
	if (!TestNotNull(TEXT("set-up: the anchor fired at the player"), Aside) ||
		!TestTrue(TEXT("set-up: the shot stepped across from stopped"), Aside->bFinished))
	{
		return false;
	}
	const float AsideFlew = FVector::Dist2D(Aside->StartedAt, Aside->FurthestReached);
	TestTrue(*FString::Printf(TEXT("**stepped across from, it flew on past where the player stood to its whole reach: "
								   "%.0f cm**"), AsideFlew),
			 AsideFlew >= Psyker_t::SteadyShotReachCm() - 1.0f);
	TestEqual(TEXT("**stepped across from, it takes nothing**"), HealthOf(Player), Before);

	const ACataclysmProjectile* Back = VolleyThenStepTo(Stood + Along * 300.0f);
	if (!TestNotNull(TEXT("set-up: the anchor fired again"), Back) ||
		!TestTrue(TEXT("set-up: the shot stepped back from stopped"), Back->bFinished))
	{
		return false;
	}
	const float BackFlew = FVector::Dist2D(Back->StartedAt, Back->FurthestReached);
	const float AfterBack = HealthOf(Player);
	TestTrue(*FString::Printf(TEXT("**stepped straight back from, it lands: health %.1f, from %.1f**"), AfterBack, Before),
			 AfterBack < Before);
	TestTrue(*FString::Printf(TEXT("and it stopped on the player, 13 m out and not at its reach: %.0f cm"), BackFlew),
			 BackFlew < 1400.0f);
	AddInfo(FString::Printf(TEXT("stepped across: flew %.0f cm and took nothing; stepped back: flew %.0f cm and took %.1f"),
							AsideFlew, BackFlew, Before - AfterBack));
	TestFalse(TEXT("set-up: the player lived through both shots"), UCataclysmSkillEffects::IsDead(Player));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerBoltAtItsRealSize,
	"Cataclysm.PsykerBoltHeight.AtTheSizeItIsFoughtAtItsBoltStrikesAPlayerWhoStands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerBoltAtItsRealSize::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;
	using namespace CataclysmPsykerSteadyDamageTest;

	// AS IT IS FOUGHT: a Cataclysm Boss, 2.48832 times its size, and a player 8 m from it, both with their feet on the same
	// floor. Until 2026-12-22 the bolt started at its middle, 3.55 m up, and passed over the player. The other tests of the
	// bolt stand it at its unscaled size with its middle level with the player's, so none of them saw it.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	ACataclysmPlayerCharacter* Player = SpawnPsykerTestPlayer(World, FVector(800.0f, 0.0f, 0.0f));
	if (!Boss || !Player)
	{
		AddError(TEXT("could not spawn the Psyker and the player"));
		return false;
	}
	Boss->SetRarityStep(5);
	Boss->SetAttackDamage(30.0f); // A BOLT 60% OF IT, 18 sent.
	const float BossHalf = Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float PlayerHalf = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Boss->SetActorLocation(FVector(0.0f, 0.0f, BossHalf));
	Player->SetActorLocation(FVector(800.0f, 0.0f, PlayerHalf));
	if (!TestTrue(*FString::Printf(TEXT("set-up: its middle, %.0f cm up, is well over the player's head, %.0f cm"), BossHalf,
								   2.0f * PlayerHalf),
				  BossHalf > 2.0f * PlayerHalf + 100.0f))
	{
		return false;
	}

	const float Before = HealthOf(Player);
	Boss->UseEnemyAbility(Psyker_t::PsychicBoltAbility, Player, Player->GetActorLocation());
	ACataclysmProjectile* Bolt = Boss->LastBoltFired.Get();
	if (!TestNotNull(TEXT("set-up: it fires a bolt"), Bolt))
	{
		return false;
	}
	TestEqual(TEXT("**the bolt starts a metre above the floor**"), static_cast<float>(Bolt->GetActorLocation().Z), 100.0f,
			  1.0f);
	for (int32 Frame = 0; Frame < 600 && IsValid(Bolt) && Bolt->Step(1.0f / 60.0f); ++Frame)
	{
	}
	const float After = HealthOf(Player);
	TestTrue(*FString::Printf(TEXT("**a player who stands still is struck: health %.1f, from %.1f**"), After, Before),
			 After < Before);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerBoltFliesOn,
	"Cataclysm.Psyker.APsychicBoltFliesOnPastWhereItsTargetStoodSoASidestepDodgesItAndAStepBackDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerBoltFliesOn::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;
	using namespace CataclysmPsykerSteadyDamageTest;

	// THE SAME RULING FOR PSYCHIC BOLT, 2026-12-06: in the seventh fight none of its 21 bolts struck the player, since
	// each stopped where the player had stood. Fired at a player 8 m away: a step of 3 m across its line dodges it, and a step
	// of 3 m straight back does not.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	ACataclysmPlayerCharacter* Player = SpawnPsykerTestPlayer(World, FVector(800.0f, 0.0f, 0.0f));
	if (!Boss || !Player)
	{
		AddError(TEXT("could not spawn the Psyker and the player"));
		return false;
	}
	Boss->SetAttackDamage(30.0f); // A BOLT 60% OF IT, 18 sent.
	const FVector Stood = Player->GetActorLocation();

	const auto BoltThenStepTo = [this, Boss, Player, &Stood](const FVector& StepTo) -> ACataclysmProjectile*
	{
		Player->SetActorLocation(Stood);
		Boss->UseEnemyAbility(Psyker_t::PsychicBoltAbility, Player, Stood);
		ACataclysmProjectile* Bolt = Boss->LastBoltFired.Get();
		if (!Bolt)
		{
			return nullptr;
		}
		TestEqual(TEXT("**it is sent the room's width, 44 m**"), Bolt->RemainingRangeCm, Psyker_t::SteadyShotReachCm(),
				  1.0f);
		Player->SetActorLocation(StepTo);
		for (int32 Frame = 0; Frame < 600 && IsValid(Bolt) && Bolt->Step(1.0f / 60.0f); ++Frame)
		{
		}
		return Bolt;
	};

	const float Before = HealthOf(Player);
	const ACataclysmProjectile* Aside = BoltThenStepTo(Stood + FVector(0.0f, 300.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: it fired a bolt"), Aside) ||
		!TestTrue(TEXT("set-up: the bolt stepped across from stopped"), Aside->bFinished))
	{
		return false;
	}
	const float AsideFlew = FVector::Dist2D(Aside->StartedAt, Aside->FurthestReached);
	TestTrue(*FString::Printf(TEXT("**stepped across from, it flew on to its whole reach: %.0f cm**"), AsideFlew),
			 AsideFlew >= Psyker_t::SteadyShotReachCm() - 1.0f);
	TestEqual(TEXT("**stepped across from, it takes nothing**"), HealthOf(Player), Before);

	const ACataclysmProjectile* Back = BoltThenStepTo(Stood + FVector(300.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: it fired a second bolt"), Back) ||
		!TestTrue(TEXT("set-up: the bolt stepped back from stopped"), Back->bFinished))
	{
		return false;
	}
	const float BackFlew = FVector::Dist2D(Back->StartedAt, Back->FurthestReached);
	const float AfterBack = HealthOf(Player);
	TestTrue(*FString::Printf(TEXT("**stepped straight back from, it lands: health %.1f, from %.1f**"), AfterBack, Before),
			 AfterBack < Before);
	TestTrue(*FString::Printf(TEXT("and it stopped on the player, 11 m out and not at its reach: %.0f cm"), BackFlew),
			 BackFlew < 1200.0f);
	AddInfo(FString::Printf(TEXT("stepped across: flew %.0f cm and took nothing; stepped back: flew %.0f cm and took %.1f"),
							AsideFlew, BackFlew, Before - AfterBack));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerPressureRing,
	"Cataclysm.Psyker.PsychicPressureIsMarkedByARingThatFollowsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerPressureRing::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// RULED BY THE COORDINATING SESSION ON 2026-12-05: Psychic Pressure drew nothing, so nothing showed where 6 m was.
	// A ring on the floor at its reach, in a colour of its own, that stays and follows the Psyker.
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
	TestFalse(TEXT("CONTROL: before it is spanned, no ring"), Boss->PressureRing.IsValid());
	Boss->SpanPressureRing();
	ACataclysmTelegraphMarker* Ring = Boss->PressureRing.Get();
	if (!TestNotNull(TEXT("**a ring is drawn**"), Ring))
	{
		return false;
	}
	TestTrue(TEXT("**as an aura's ring**"), Ring->bIsAuraRing);
	TestEqual(TEXT("**at Psychic Pressure's 6 m**"), Ring->RadiusCm, Psyker_t::PsychicPressureRadiusCm);
	TestEqual(TEXT("**in its own violet**"), Ring->AuraColourHex, FString(Psyker_t::PsychicPressureRingColourHex));
	TestEqual(TEXT("**that stays: no lifespan**"), Ring->GetLifeSpan(), 0.0f);
	TestTrue(TEXT("**its ring is shown**"), Ring->GetRing() != nullptr && Ring->GetRing()->IsVisible());
	TestTrue(TEXT("**and no fill**"), Ring->GetPatch() != nullptr && !Ring->GetPatch()->IsVisible());

	Boss->SetActorLocation(FVector(500.0f, 300.0f, Boss->GetActorLocation().Z));
	Boss->SpanPressureRing();
	TestTrue(TEXT("**spanned again, it is the same ring**"), Boss->PressureRing.Get() == Ring);
	TestEqual(TEXT("**which followed it along X**"), Ring->GetActorLocation().X, 500.0, 1.0);
	TestEqual(TEXT("**and along Y**"), Ring->GetActorLocation().Y, 300.0, 1.0);

	// REMOVED WITH IT, even before a frame of its own sees it dead: the ring has no lifespan of its own.
	TestTrue(TEXT("set-up: the ring stands before the Psyker goes"), IsValid(Ring));
	Boss->Destroy();
	TestFalse(TEXT("**the Psyker removed, its ring goes with it**"), IsValid(Ring));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerSteadyDamageBrandsNothing,
	"Cataclysm.Psyker.ItsPillarShotsBrandAndPressureDoesNotAndMindLashStillDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerSteadyDamageBrandsNothing::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;
	using namespace CataclysmPsykerSteadyDamageTest;

	// THE OWNER'S FIGHT OF 2026-12-05: a Psyker carrying Infernal Brand killed them with five explosions of 560 whose
	// stacks were its 2.2-health pillar beams, two or three a second. Ruled that day: its steady damage applies none of
	// its on-hit modifiers, as a tick applies none (#2874). AFTER THE OWNER'S SIXTH PLAY the same day, verbatim: "The
	// pillars' fireballs can probably contribute to infernal brand stacks now since they're projectiles you can see and
	// dodge"; ruled: a pillar shot that lands lays a stack, and Psychic Pressure, which cannot be stepped out of, still
	// lays none. So two pulses lay none (THE CONTROL), a volley of three that lands lays three, and one Mind Lash lays a
	// fourth. Four stacks, under the brand's five, so no explosion is set off.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	// 2 M IN FRONT OF IT, along +X: inside Psychic Pressure's 6 m and inside Mind Lash's 3 m cone.
	ACataclysmPlayerCharacter* Player = SpawnPsykerTestPlayer(World, FVector(200.0f, 0.0f, 0.0f));
	UCataclysmAbilitySystemComponent* Branded =
		Player ? Cast<UCataclysmAbilitySystemComponent>(Player->GetAbilitySystemComponent()) : nullptr;
	if (!Boss || !Branded)
	{
		AddError(TEXT("could not spawn the Psyker and the player with its ability system"));
		return false;
	}
	Boss->ModifierRows.Add(FName(UCataclysmEnemyModifiers::InfernalBrandRow));
	// 10: A PULSE IS PSYCHIC PRESSURE'S 40% AND A SHOT 30%, 4 and 3, and Mind Lash 150%, 15, so all of it takes 32 of
	// the player's 100. Low enough that an explosion, five times it, would not kill the player either.
	Boss->SetAttackDamage(10.0f);
	if (!TestEqual(TEXT("set-up: its three anchors rise"), Boss->RaiseSoulAnchors(), Psyker_t::SoulAnchorCount))
	{
		return false;
	}

	const float Before = HealthOf(Player);
	const uint32 StampBefore = Branded->GetResolvedHitStamp();
	TestEqual(TEXT("set-up: a pulse is Psychic Pressure's one blow"), Boss->PulseSteadyDamage(), 1);
	TestEqual(TEXT("set-up: and a second pulse one more"), Boss->PulseSteadyDamage(), 1);
	const int32 HeldAfterPulses = UCataclysmStacks::Held(Branded, ECataclysmStackKind::InfernalBrand);
	const float AfterPulses = HealthOf(Player);
	// THE PLAYER STANDS STILL, so every shot lands.
	TestEqual(TEXT("set-up: a volley is a shot from each of the three anchors"), Boss->FirePillarShots(), 3);
	FlyLastVolley(Boss);
	TestEqual(TEXT("set-up: and each of the three stopped"), ShotsStopped(Boss), 3);
	// EVERY BLOW THAT REACHES THE PLAYER MOVES THIS STAMP BY ONE, an explosion set off inside one of them included.
	const int32 Resolved = static_cast<int32>(Branded->GetResolvedHitStamp() - StampBefore);
	const int32 HeldAfterShots = UCataclysmStacks::Held(Branded, ECataclysmStackKind::InfernalBrand);
	const float AfterShots = HealthOf(Player);

	Boss->UseEnemyAbility(Psyker_t::MindLashAbility, Player, FVector(1000.0f, 0.0f, 0.0f));
	const int32 HeldAfterLash = UCataclysmStacks::Held(Branded, ECataclysmStackKind::InfernalBrand);

	AddInfo(FString::Printf(TEXT("STEADY DAMAGE AND THE BRAND: two pulses held %d stack(s), health %.1f to %.1f; with a "
								 "volley, %d blow(s) resolved, %d stack(s), health %.1f; after one Mind Lash held %d, health %.1f"),
							HeldAfterPulses, Before, AfterPulses, Resolved, HeldAfterShots, AfterShots, HeldAfterLash,
							HealthOf(Player)));

	// A BLOW THAT TOOK NO HEALTH BRANDS NOTHING ANYWAY, so the steady blows must have taken some for the check to mean
	// anything.
	TestTrue(TEXT("set-up: the pulses took health, the only blows a brand counts"), AfterPulses < Before);
	TestEqual(TEXT("**CONTROL: two pulses of Psychic Pressure lay no brand stack**"), HeldAfterPulses, 0);
	TestTrue(TEXT("set-up: the shots took health"), AfterShots < AfterPulses);
	TestEqual(TEXT("**each pillar shot that lands lays one stack: three shots, three stacks**"), HeldAfterShots, 3);
	TestEqual(TEXT("**and no explosion: five blows resolved and none more**"), Resolved, 5);
	TestEqual(TEXT("**and one Mind Lash lays a fourth**"), HeldAfterLash, 4);
	TestFalse(TEXT("set-up: the player lived through all of it"), UCataclysmSkillEffects::IsDead(Player));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerCollapseIsTheTableAtEverySize,
	"Cataclysm.Psyker.PsychicCollapseIsTheRuledTableWhateverTheSizeOfItsBody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerCollapseIsTheTableAtEverySize::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;

	// UNTIL 2026-12-05 PSYCHIC COLLAPSE WAS THE CAP ON A TELEGRAPH FOR THE BODY IT STOOD IN, so a larger body at a higher
	// rung was a larger ring. The coordinating session's table replaced it: 22 m, 14.7 m or 7.3 m by the bodies killed,
	// whatever the body. Since the owner's ruling of 2026-12-06 it is 22 m whatever the kills as well, and only its
	// wind-up and damage follow them. More than two killed cannot join, and is read as two.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	TestEqual(TEXT("**more than two killed is read as two**"), Psyker_t::PsychicCollapseWindUpFor(3), 9.3f, 0.0001f);
	TestEqual(TEXT("and fewer than none as none"), Psyker_t::PsychicCollapseWindUpFor(-1), 3.1f, 0.0001f);

	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Boss)
	{
		AddError(TEXT("could not spawn the Psyker"));
		return false;
	}
	Boss->MirrorSplit = Psyker_t::EMirrorSplit::Joined;
	TestEqual(TEXT("set-up: spawned, its body is the unscaled one"),
		Boss->EnemyAbilities()[Psyker_t::PsychicCollapseAbility].MarkerRadiusCm, 2200.0f, 0.01f);
	// SCALED AS `EnemyRarities.csv` SCALES THE CATACLYSM BOSS RUNG, 2.48832, without the table's other figures.
	Boss->SetActorScale3D(FVector(2.48832f));
	TestEqual(TEXT("**scaled as the Cataclysm Boss rung, its ring is still 22 m**"),
		Boss->EnemyAbilities()[Psyker_t::PsychicCollapseAbility].MarkerRadiusCm, 2200.0f, 0.01f);
	TestEqual(TEXT("**and warned for 3.1 s**"),
		Boss->EnemyAbilities()[Psyker_t::PsychicCollapseAbility].WindUpSeconds, 3.1f, 0.0001f);
	Boss->BodiesKilledAtTheJoin = 1;
	TestEqual(TEXT("**one killed, still 22 m**"),
		Boss->EnemyAbilities()[Psyker_t::PsychicCollapseAbility].MarkerRadiusCm, 2200.0f, 0.01f);
	TestEqual(TEXT("**warned for 4.6 s**"),
		Boss->EnemyAbilities()[Psyker_t::PsychicCollapseAbility].WindUpSeconds, 4.6f, 0.0001f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerWalksOutOfItsAttacks,
	"Cataclysm.Psyker.ItWalksOutOfMindLashAndHurledRuinInsteadOfSlidingInThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** About 1.1 seconds of Mind Lash's clip and 1.8 of Hurled Ruin's are left after the blow. */
bool FCataclysmPsykerWalksOutOfItsAttacks::RunTest(const FString&)
{
	using namespace CataclysmPsykerTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	Psyker_t* Boss = SpawnOn<Psyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("a Psyker with its brain"), Brain))
	{
		return false;
	}
	const auto EndsWhen = [&](float WalkCm, int32 WindingUp)
	{
		Boss->OneShotEndsAtSeconds = static_cast<float>(World->GetTimeSeconds()) + 5.0f;
		Boss->GetCharacterMovement()->Velocity = FVector(WalkCm, 0.0f, 0.0f);
		Brain->WindingUpAbility = WindingUp;
		Boss->UpdateLoopingAnimation();
		Brain->WindingUpAbility = INDEX_NONE;
		Boss->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		return Boss->OneShotEndsAtSeconds <= 0.0f;
	};
	for (const int32 Ability : {Psyker_t::MindLashAbility, Psyker_t::HurledRuinAbility})
	{
		const FString Which = FString::Printf(TEXT("ability %d: "), Ability);
		Boss->BeginEnemyAbilityWindUp(Ability, nullptr);
		Brain->WindingUpAbility = Ability;
		// JUST BEFORE THE BLOW, when its clip has begun, and the brain not yet asked to land it.
		World->TimeSeconds += (Ability == Psyker_t::MindLashAbility ? Psyker_t::MindLashWindUpSeconds
																   : Psyker_t::HurledRuinWindUpSeconds) - 0.01f;
		Brain->WindUpLandsAt = static_cast<float>(World->GetTimeSeconds()) + 1.0f;
		Boss->Tick(0.0f);
		TestTrue(*(Which + TEXT("set-up: its clip has begun")), Boss->bWindUpsClipPlays);
		TestFalse(*(Which + TEXT("CONTROL: pushed while it still winds up, the clip goes on")), EndsWhen(200.0f, Ability));
		TestFalse(*(Which + TEXT("CONTROL: standing still, it plays the clip to its end")), EndsWhen(0.0f, INDEX_NONE));
		TestTrue(*(Which + TEXT("WALKING AFTER THE BLOW, WHAT IS LEFT OF THE CLIP ENDS")), EndsWhen(200.0f, INDEX_NONE));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
