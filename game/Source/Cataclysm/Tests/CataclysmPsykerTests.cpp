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
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmSoulAnchorCharacter.h"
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
 * Demonic Cataclysm's boss. Issue #3037, slice S4, pull request P1. The design is
 * `docs/Proposal_Psyker_Boss_Fight.md`.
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

	// "Reductions multiply": three anchors standing during a phase change let 0.25 x 0.1 of a blow through, 97.5%
	// less, and never an immunity. A blow that cannot be mitigated skips both (E5, 2026-12-04).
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

	TestEqual(TEXT("**three anchors and a phase change let 0.025 of a blow through, multiplied**"),
		Boss->DamageTakenShareFromItsOwnMechanics(), 0.025f, 0.0001f);
	TestEqual(TEXT("and a blow through the calculation takes that share"), WhatABlowTakes(Attacker, Boss, Blow),
		Whole * 0.025f, Whole * 0.005f);
	TestTrue(TEXT("never nothing: it stays killable"), WhatABlowTakes(Attacker, Boss, Blow) > 0.0f);

	TestEqual(TEXT("**a blow that cannot be mitigated takes the whole, anchors and change alike**"),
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
	if (!TestEqual(TEXT("set-up: it has its three ground attacks"), Abilities.Num(), 3))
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
	TestNull(TEXT("and none of the Gatekeeper's attacks"), Boss->CleaveAnimation.Get());
	// THE CLIPS THE STRIKES WERE MEASURED ON: a replaced clip of another length has another strike.
	TestNearlyEqual(TEXT("**Mind Lash's clip is as long as the one measured**"),
		Boss->MindLashAnimation->GetPlayLength(), Psyker_t::MindLashClipSeconds, 0.001f);
	TestNearlyEqual(TEXT("**Hurled Ruin's clip is as long as the one measured**"),
		Boss->HurledRuinAnimation->GetPlayLength(), Psyker_t::HurledRuinClipSeconds, 0.001f);

	WoundTo(Boss, 1000.0f * (Psyker_t::PsykerSecondPhaseHealthFraction - 0.01f));
	Boss->RefreshPhase();
	TestEqual(TEXT("**changing phase, it plays its phase change's clip**"), Boss->LastPlayedAnimation.Get(),
		Boss->PhaseChangeAnimation.Get());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
