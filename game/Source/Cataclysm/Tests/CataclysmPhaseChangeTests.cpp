// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for a phase change: "A transition is brief and partial, never a stop. At each threshold the creature channels
 * its soul-siphon animation for about 2 seconds and takes 90% reduced damage while it plays. It stays killable" (the
 * Gatekeeper's section of `docs/Cataclysm_GDD_v2.md`). Issue #3037, slice S4.
 *
 * WHAT THESE GUARD: that the change lasts its 2 seconds and ends; that a blow during it takes a tenth, as one "less"
 * multiplier and never an immunity; that a blow that cannot be mitigated is not lowered (ruled 2026-10-12); that one
 * blow past two thresholds begins one change; that the creature starts nothing new while it changes; and that an
 * attack it had already begun still lands, so crossing a threshold never cancels a telegraphed attack.
 */
namespace CataclysmPhaseChangeTest
{
	using Gatekeeper_t = ACataclysmGatekeeperCharacter;

	static void TearDown(UWorld* World)
	{
		if (World)
		{
			World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	}

	/** A plain creature on `Side`, spawned far off and moved, so two capsules never start inside each other. */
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

	/** Health set without dealing damage; `SetHealth` would set the maximum too and keep it in phase 1. */
	static void WoundTo(ACataclysmEnemyCharacter* Creature, float Health)
	{
		if (UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Creature))
		{
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
		}
	}

	static void AdvanceWorldClock(UWorld* World, double Seconds)
	{
		World->TimeSeconds += Seconds;
	}

	/** A blow with nothing random in it: no critical strike, no evasion. */
	static FCataclysmHitDelivery Plain(bool bCannotBeMitigated = false)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotBeMitigated = bCannotBeMitigated;
		return Delivery;
	}

	/** What one plain blow of `Damage` takes from `Target`, read off its health. */
	static float WhatABlowTakes(AActor* Attacker, AActor* Target, float Damage, bool bCannotBeMitigated = false)
	{
		const float Before = HealthOf(Target);
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Target, Damage, Plain(bCannotBeMitigated));
		return Before - HealthOf(Target);
	}

	static TArray<float> GatekeeperThresholds()
	{
		return {Gatekeeper_t::SecondPhaseHealthFraction, Gatekeeper_t::ThirdPhaseHealthFraction};
	}
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPhaseChangeLastsTwoSecondsAndThenEnds,
	"Cataclysm.PhaseChange.ItLastsTwoSecondsAndThenEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPhaseChangeLastsTwoSecondsAndThenEnds::RunTest(const FString&)
{
	using namespace CataclysmPhaseChangeTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmEnemyCharacter* Boss = SpawnOn(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 1000.0f);
	if (!Boss)
	{
		AddError(TEXT("could not spawn a creature to give phases to"));
		return false;
	}
	Boss->PhaseHealthFractions = GatekeeperThresholds();

	TestFalse(TEXT("at full health it is not changing phase"), Boss->IsChangingPhase());
	TestEqual(TEXT("and takes the whole of a blow"), Boss->DamageTakenShareFromItsOwnMechanics(), 1.0f);

	WoundTo(Boss, 600.0f);
	TestTrue(TEXT("set-up: wounded to its first threshold, it moves to phase 2"), Boss->CurrentPhase() == 2);

	TestTrue(TEXT("**on reaching phase 2 it is changing phase**"), Boss->IsChangingPhase());
	TestEqual(TEXT("and takes a tenth of a blow, the design's 90% reduced damage"),
		Boss->DamageTakenShareFromItsOwnMechanics(), 0.1f);
	TestEqual(TEXT("and the change lasts the design's 2 seconds"),
		static_cast<float>(Boss->PhaseChangeEndsAtSeconds - World->GetTimeSeconds()), 2.0f, 0.001f);

	AdvanceWorldClock(World, 1.9);
	TestTrue(TEXT("1.9 seconds in, it is still changing phase"), Boss->IsChangingPhase());

	AdvanceWorldClock(World, 0.15);
	TestFalse(TEXT("**2.05 seconds in, the change has ended**"), Boss->IsChangingPhase());
	TestEqual(TEXT("and it takes the whole of a blow again"), Boss->DamageTakenShareFromItsOwnMechanics(), 1.0f);

	// AND A CREATURE WITH NO PHASES NEVER CHANGES PHASE.
	ACataclysmEnemyCharacter* Plain = SpawnOn(World, ECataclysmTeam::Monsters, FVector(500.0f, 0.0f, 0.0f), 1000.0f);
	if (Plain)
	{
		WoundTo(Plain, 1.0f);
		Plain->RefreshPhase();
		TestFalse(TEXT("a creature with no thresholds, nearly dead, is not changing phase"), Plain->IsChangingPhase());
		TestEqual(TEXT("and has begun no change"), Plain->PhaseChangesBegun, 0);
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPhaseChangeABlowDuringItTakesATenth,
	"Cataclysm.PhaseChange.ABlowDuringItTakesATenthAndAfterItTheWhole",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPhaseChangeABlowDuringItTakesATenth::RunTest(const FString&)
{
	using namespace CataclysmPhaseChangeTest;

	// THROUGH THE DAMAGE CALCULATION, the way a skill's blow arrives, so this measures step 6a5 and not the
	// character's answer alone. The same blow, measured outside the change, during it and after it.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-300.0f, 0.0f, 0.0f), 1000.0f);
	ACataclysmEnemyCharacter* Boss = SpawnOn(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the boss"));
		return false;
	}
	Boss->PhaseHealthFractions = {0.95f, 0.30f};

	constexpr float Blow = 100.0f;
	const float Whole = WhatABlowTakes(Attacker, Boss, Blow);
	if (!TestTrue(TEXT("set-up: a plain blow takes something outside a phase change"), Whole > 0.0f))
	{
		return false;
	}
	TestFalse(TEXT("set-up: one blow did not reach the first threshold"), Boss->IsChangingPhase());

	WoundTo(Boss, 95000.0f);
	if (!TestTrue(TEXT("set-up: wounded to its first threshold, it moves to phase 2"), Boss->CurrentPhase() == 2))
	{
		return false;
	}

	const float During = WhatABlowTakes(Attacker, Boss, Blow);
	TestEqual(TEXT("**the same blow during the phase change takes a tenth of what it took before**"),
		During, Whole * 0.1f, Whole * 0.002f);
	TestTrue(TEXT("**and it takes something: the creature stays killable**"), During > 0.0f);

	AdvanceWorldClock(World, Gatekeeper_t::PhaseChangeSeconds + 0.05);
	const float After = WhatABlowTakes(Attacker, Boss, Blow);
	TestEqual(TEXT("and after the change it takes the whole blow again"), After, Whole, Whole * 0.002f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPhaseChangeDoesNotLowerABlowThatCannotBeMitigated,
	"Cataclysm.PhaseChange.ItDoesNotLowerABlowThatCannotBeMitigated",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPhaseChangeDoesNotLowerABlowThatCannotBeMitigated::RunTest(const FString&)
{
	using namespace CataclysmPhaseChangeTest;

	// RULED 2026-10-12: A BLOW THAT CANNOT BE MITIGATED IS NEVER LOWERED, by any "less" (steps 6a3 and 6a4 keep the
	// same rule). Retaliation from a character holding `retaliation_cannot_be_mitigated` and Blood for Blood's
	// reflection are such blows.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmEnemyCharacter* Attacker = SpawnOn(World, ECataclysmTeam::Players, FVector(-300.0f, 0.0f, 0.0f), 1000.0f);
	ACataclysmEnemyCharacter* Boss = SpawnOn(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	if (!Attacker || !Boss)
	{
		AddError(TEXT("could not spawn the attacker and the boss"));
		return false;
	}
	Boss->PhaseHealthFractions = {0.95f, 0.30f};

	constexpr float Blow = 100.0f;
	const float Outside = WhatABlowTakes(Attacker, Boss, Blow, /*bCannotBeMitigated=*/true);
	WoundTo(Boss, 95000.0f);
	if (!TestTrue(TEXT("set-up: it moves to phase 2"), Boss->CurrentPhase() == 2))
	{
		return false;
	}
	const float During = WhatABlowTakes(Attacker, Boss, Blow, /*bCannotBeMitigated=*/true);
	TestTrue(TEXT("set-up: such a blow takes something"), Outside > 0.0f);
	TestEqual(TEXT("**a blow that cannot be mitigated takes as much during the change as outside it**"),
		During, Outside, Outside * 0.002f);

	// AND THE CONTROL: an ordinary blow during the same change is lowered, so the equality above is the flag's doing.
	const float Ordinary = WhatABlowTakes(Attacker, Boss, Blow);
	TestTrue(TEXT("while an ordinary blow during the same change takes less than a quarter of it"),
		Ordinary < Outside * 0.25f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPhaseChangeOneBlowPastTwoThresholdsBeginsOneChange,
	"Cataclysm.PhaseChange.OneBlowPastTwoThresholdsBeginsOneChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPhaseChangeOneBlowPastTwoThresholdsBeginsOneChange::RunTest(const FString&)
{
	using namespace CataclysmPhaseChangeTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	ACataclysmEnemyCharacter* Boss = SpawnOn(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 1000.0f);
	if (!Boss)
	{
		AddError(TEXT("could not spawn a creature"));
		return false;
	}
	Boss->PhaseHealthFractions = GatekeeperThresholds();

	WoundTo(Boss, 100.0f);
	Boss->RefreshPhase();
	TestEqual(TEXT("set-up: one move from full health to 10% reaches phase 3"), Boss->CurrentPhase(), 3);
	TestEqual(TEXT("**and begins one phase change, not two**"), Boss->PhaseChangesBegun, 1);
	TestEqual(TEXT("which lasts 2 seconds, not 4"),
		static_cast<float>(Boss->PhaseChangeEndsAtSeconds - World->GetTimeSeconds()), 2.0f, 0.001f);

	// AND HEALING BACK DOES NOT BEGIN ANOTHER, because a phase only goes forward.
	WoundTo(Boss, 1000.0f);
	Boss->RefreshPhase();
	TestEqual(TEXT("healing it back to full begins no change"), Boss->PhaseChangesBegun, 1);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPhaseChangeStartsNothingNewUntilItEnds,
	"Cataclysm.PhaseChange.TheGatekeeperStartsNothingNewUntilItEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPhaseChangeStartsNothingNewUntilItEnds::RunTest(const FString&)
{
	using namespace CataclysmPhaseChangeTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	Gatekeeper_t* Boss = SpawnOn<Gatekeeper_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 1000.0f);
	ACataclysmEnemyCharacter* Player =
		SpawnOn(World, ECataclysmTeam::Players, FVector(100.0f, 0.0f, 0.0f), 100000.0f);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!Boss || !Player || !Brain)
	{
		AddError(TEXT("could not spawn a Gatekeeper with its controller and something for it to fight"));
		return false;
	}

	WoundTo(Boss, 1000.0f * Gatekeeper_t::SecondPhaseHealthFraction);
	if (!TestTrue(TEXT("set-up: it moves to phase 2"), Boss->CurrentPhase() == 2))
	{
		return false;
	}
	TestEqual(TEXT("set-up: in phase 2, close up, the summon is what it would choose"),
		Brain->ChooseAbility(100.0f), (int32)Gatekeeper_t::CallTheDamnedAbility);

	Brain->Think();
	TestTrue(TEXT("**changing phase, it casts nothing: the summon is still ready**"),
		Brain->IsAbilityReady(Gatekeeper_t::CallTheDamnedAbility));
	TestEqual(TEXT("and it winds nothing up"), Brain->WindingUpAbility, (int32)INDEX_NONE);

	AdvanceWorldClock(World, Gatekeeper_t::PhaseChangeSeconds + 0.05);
	Brain->Think();
	TestFalse(TEXT("**once the change has ended, it casts the summon**"),
		Brain->IsAbilityReady(Gatekeeper_t::CallTheDamnedAbility));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPhaseChangeAWindUpBegunBeforeItStillLands,
	"Cataclysm.PhaseChange.AWindUpBegunBeforeItStillLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPhaseChangeAWindUpBegunBeforeItStillLands::RunTest(const FString&)
{
	using namespace CataclysmPhaseChangeTest;

	// CROSSING A THRESHOLD MUST NEVER CANCEL A TELEGRAPHED ATTACK: a player could otherwise hold damage until the
	// lethal ring began and then push the boss past a threshold to make it vanish.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	Gatekeeper_t* Boss = SpawnOn<Gatekeeper_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 1000.0f);
	ACataclysmEnemyCharacter* Player =
		SpawnOn(World, ECataclysmTeam::Players, FVector(100.0f, 0.0f, 0.0f), 100000.0f);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!Boss || !Player || !Brain)
	{
		AddError(TEXT("could not spawn a Gatekeeper with its controller and something for it to fight"));
		return false;
	}
	// A CLEAVE THAT DEALS SOMETHING, as `Cataclysm.Gatekeeper.` sets it: a creature spawned bare has no attack damage,
	// so its cleave would land and take nothing, and this test could not tell that from a cleave that never landed.
	Boss->SetAttackDamage(100.0f);

	Brain->Think();
	if (!TestEqual(TEXT("set-up: in phase 1, close up, it winds up Dread Cleave"),
			Brain->WindingUpAbility, (int32)Gatekeeper_t::DreadCleaveAbility))
	{
		return false;
	}
	const float PlayerBefore = HealthOf(Player);

	WoundTo(Boss, 1000.0f * Gatekeeper_t::SecondPhaseHealthFraction);
	if (!TestTrue(TEXT("set-up: mid wind-up, it moves to phase 2"), Boss->CurrentPhase() == 2))
	{
		return false;
	}
	TestTrue(TEXT("set-up: and is changing phase"), Boss->IsChangingPhase());
	TestEqual(TEXT("**the wind-up is not abandoned by the change**"),
		Brain->WindingUpAbility, (int32)Gatekeeper_t::DreadCleaveAbility);

	AdvanceWorldClock(World, Gatekeeper_t::DreadCleaveWindUpSeconds + 0.05);
	TestTrue(TEXT("set-up: the cleave lands inside the 2 second change"), Boss->IsChangingPhase());
	Brain->Think();
	TestEqual(TEXT("**the cleave it had begun lands**: the wind-up is over"), Brain->WindingUpAbility,
		(int32)INDEX_NONE);
	TestTrue(TEXT("**and the player standing in it lost health**"), HealthOf(Player) < PlayerBefore);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPhaseChangeTheGatekeeperChannelsItsSoulSiphon,
	"Cataclysm.PhaseChange.TheGatekeeperChannelsItsSoulSiphon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPhaseChangeTheGatekeeperChannelsItsSoulSiphon::RunTest(const FString&)
{
	using namespace CataclysmPhaseChangeTest;

	// "channels its soul-siphon animation": the Sevarog pack's Soul_Siphon, which is also Soulfall's clip.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	Gatekeeper_t* Boss = SpawnOn<Gatekeeper_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 1000.0f);
	if (!Boss)
	{
		AddError(TEXT("could not spawn a Gatekeeper"));
		return false;
	}
	if (!Boss->ResolveBody())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Paragon Sevarog pack is not here, so the clip a phase change plays cannot be read"));
		return true;
	}
	if (!TestNotNull(TEXT("set-up: the pack gives it Soul_Siphon"), Boss->SoulfallAnimation.Get()))
	{
		return false;
	}

	WoundTo(Boss, 1000.0f * Gatekeeper_t::SecondPhaseHealthFraction);
	Boss->RefreshPhase();
	TestEqual(TEXT("**changing phase, it plays Soul_Siphon**"), Boss->LastPlayedAnimation.Get(),
		Boss->SoulfallAnimation.Get());
	TestTrue(TEXT("and it is playing a one-shot"), Boss->IsPlayingAOneShot());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
