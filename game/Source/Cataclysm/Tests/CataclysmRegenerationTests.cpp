// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmRegeneration.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Player/CataclysmPlayerState.h"

/**
 * Health, mana and energy shield coming back over time. Issue #653.
 *
 * WHAT WENT WRONG. HealthRegen, ManaRegen and EnergyShieldRegen were declared on
 * UCataclysmVitalAttributeSet, initialised, clamped and replicated, and no code
 * anywhere read them. Every ability subtracts its mana cost and refuses to
 * activate without it, so mana only ever went down and a play session ended with
 * every ability permanently refused. The only thing that restored mana was
 * dying. It was reported from play as "sometimes all of my abilities just
 * become disabled".
 *
 * THE DESIGN SETTLES THE SHAPE AND THESE TESTS GUARD IT. A flat amount per
 * second for all three pools, and one delay that applies to the energy shield
 * alone: it "refills 3 seconds after the character last took damage", taking
 * damage again inside that window restarts the wait, and damage over time
 * restarts it as well. Health and mana have no delay, and nothing in the design
 * gives them one.
 *
 * HOW THE CLOCK IS COVERED. A world built by UWorld::CreateWorld is never ticked,
 * so no timer in it fires by itself. Every test of an amount calls
 * UCataclysmRegeneration::ApplyStep directly, which is what the repeating timer
 * on ACataclysmCharacterBase calls. That the timer is started at all is checked
 * by reading it back from the timer manager. One test moves the world's clock by
 * hand and watches the timer fire: the one of the steps' length and amount.
 */

namespace CataclysmRegenerationTest
{
	static UWorld* MakeWorldThatHasBegunPlay()
	{
		return CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	}

	static ACataclysmEnemyCharacter* SpawnEnemy(UWorld* World, float Health)
	{
		ACataclysmEnemyCharacter* Spawned =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector::ZeroVector,
														FRotator::ZeroRotator);
		if (Spawned)
		{
			Spawned->SetGenericTeamId(
				UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Spawned->SetHealth(Health);
		}
		return Spawned;
	}

	static ACataclysmPlayerCharacter* SpawnPlayer(UWorld* World)
	{
		ACataclysmPlayerCharacter* Pawn =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector,
														 FRotator::ZeroRotator);
		ACataclysmPlayerState* State =
			World->SpawnActor<ACataclysmPlayerState>();
		if (Pawn && State)
		{
			Pawn->SetPlayerState(State);
			Pawn->OnRep_PlayerState();
		}
		return Pawn;
	}

	static UAbilitySystemComponent* SystemOf(AActor* Actor)
	{
		// Through the interface, so this answers for a player, whose ability
		// system lives on its player state, and for a creature, whose lives on
		// its pawn, without knowing which it is holding.
		return UCataclysmTargeting::AbilitySystemOf(Actor);
	}

	static float Read(AActor* Actor, const FGameplayAttribute& Attribute)
	{
		const UAbilitySystemComponent* System = SystemOf(Actor);
		return System ? System->GetNumericAttribute(Attribute) : -1.0f;
	}

	static void Write(AActor* Actor, const FGameplayAttribute& Attribute,
					  float Value)
	{
		if (UAbilitySystemComponent* System = SystemOf(Actor))
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}
	}

	/** Long enough that the energy shield's three second wait has passed. */
	static constexpr float LongSinceHurt = 60.0f;
}

// --------------------------------------------------------------------------
// The arithmetic, with no world at all
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRegenerationIsPerSecond,
	"Cataclysm.Regeneration.ARateIsAnAmountPerSecondAndAStepIsAShareOfIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRegenerationIsPerSecond::RunTest(const FString&)
{
	// THE DESIGN'S OWN SHAPE. "The base regeneration rate is a small flat value
	// per second, supplied the same way base health is. This applies to health,
	// mana and energy shield regeneration alike." Not a percentage of the
	// maximum: the same passage says reading it that way would have 50 points
	// of Vitality returning half a character's health every second.
	TestEqual(TEXT("a whole second of a rate of 4 is 4"),
		UCataclysmRegeneration::GainPerStep(4.0f, 1.0f), 4.0f);
	TestEqual(TEXT("a quarter second of a rate of 4 is 1"),
		UCataclysmRegeneration::GainPerStep(4.0f, 0.25f), 1.0f);
	TestEqual(TEXT("two seconds of a rate of 4 is 8"),
		UCataclysmRegeneration::GainPerStep(4.0f, 2.0f), 8.0f);

	// A rate of zero is a real design position -- an enemy has no regeneration
	// at all -- and a negative rate is not a drain, because nothing in the
	// design states one.
	TestEqual(TEXT("no rate gains nothing"),
		UCataclysmRegeneration::GainPerStep(0.0f, 1.0f), 0.0f);
	TestEqual(TEXT("a negative rate is not a drain"),
		UCataclysmRegeneration::GainPerStep(-5.0f, 1.0f), 0.0f);
	TestEqual(TEXT("no time gains nothing"),
		UCataclysmRegeneration::GainPerStep(4.0f, 0.0f), 0.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRegenerationShieldWaitsThreeSeconds,
	"Cataclysm.Regeneration.AnEnergyShieldWaitsThreeSecondsAfterBeingHurt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRegenerationShieldWaitsThreeSeconds::RunTest(const FString&)
{
	// THE NUMBER IS THE DESIGN'S. The Energy Shield section of
	// docs/Cataclysm_GDD_v2.md: "It refills 3 seconds after the character last
	// took damage. Taking damage again inside that window restarts the wait."
	TestEqual(TEXT("the wait is the design's three seconds"),
		UCataclysmRegeneration::ShieldRefillDelaySeconds, 3.0f);

	TestFalse(TEXT("hurt this instant, the shield does not refill"),
		UCataclysmRegeneration::ShieldMayRefill(0.0f));
	TestFalse(TEXT("nor a second later"),
		UCataclysmRegeneration::ShieldMayRefill(1.0f));
	TestFalse(TEXT("nor just short of three seconds"),
		UCataclysmRegeneration::ShieldMayRefill(2.99f));
	TestTrue(TEXT("at three seconds it may"),
		UCataclysmRegeneration::ShieldMayRefill(3.0f));
	TestTrue(TEXT("and long after, it may"),
		UCataclysmRegeneration::ShieldMayRefill(60.0f));

	return true;
}

// --------------------------------------------------------------------------
// What one step does to a character
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRegenerationRefillsSpentMana,
	"Cataclysm.Regeneration.SpentManaComesBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRegenerationRefillsSpentMana::RunTest(const FString&)
{
	// THIS IS THE REPORTED BUG. Before this, the only thing in the whole
	// project that added mana was ACataclysmPlayerCharacter::Revive, so a player
	// who spent their pool and did not die could never cast again.
	UWorld* World = CataclysmRegenerationTest::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Player =
		CataclysmRegenerationTest::SpawnPlayer(World);
	if (!TestNotNull(TEXT("a player pawn"), Player))
	{
		return false;
	}

	const FGameplayAttribute Mana =
		UCataclysmVitalAttributeSet::GetManaAttribute();
	const FGameplayAttribute Rate =
		UCataclysmVitalAttributeSet::GetManaRegenAttribute();

	CataclysmRegenerationTest::Write(Player, Mana, 0.0f);
	CataclysmRegenerationTest::Write(Player, Rate, 4.0f);

	TestEqual(TEXT("the pool starts empty"),
		CataclysmRegenerationTest::Read(Player, Mana), 0.0f);

	UCataclysmRegeneration::ApplyStep(Player, /*SecondsInStep=*/1.0f,
									  CataclysmRegenerationTest::LongSinceHurt);

	TestEqual(TEXT("one second at a rate of 4 returns 4"),
		CataclysmRegenerationTest::Read(Player, Mana), 4.0f);

	UCataclysmRegeneration::ApplyStep(Player, 1.0f,
									  CataclysmRegenerationTest::LongSinceHurt);

	TestEqual(TEXT("and it keeps coming back"),
		CataclysmRegenerationTest::Read(Player, Mana), 8.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRegenerationStopsAtTheMaximum,
	"Cataclysm.Regeneration.APoolStopsAtItsMaximumRatherThanOverflowing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRegenerationStopsAtTheMaximum::RunTest(const FString&)
{
	UWorld* World = CataclysmRegenerationTest::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Player =
		CataclysmRegenerationTest::SpawnPlayer(World);
	if (!TestNotNull(TEXT("a player pawn"), Player))
	{
		return false;
	}

	const FGameplayAttribute Mana =
		UCataclysmVitalAttributeSet::GetManaAttribute();
	const float Maximum = CataclysmRegenerationTest::Read(
		Player, UCataclysmVitalAttributeSet::GetMaxManaAttribute());

	CataclysmRegenerationTest::Write(Player, Mana, Maximum - 1.0f);
	CataclysmRegenerationTest::Write(
		Player, UCataclysmVitalAttributeSet::GetManaRegenAttribute(), 1000.0f);

	// A HUGE RATE AGAINST ONE POINT OF ROOM. The clamp in PreAttributeChange
	// would catch this anyway; what is checked here is that the step itself
	// stops, so it does not write the maximum over itself every quarter second
	// and fire an attribute change for a value that did not change.
	UCataclysmRegeneration::ApplyStep(Player, 1.0f,
									  CataclysmRegenerationTest::LongSinceHurt);

	TestEqual(TEXT("it fills to the maximum and no further"),
		CataclysmRegenerationTest::Read(Player, Mana), Maximum);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRegenerationShieldObeysTheDelay,
	"Cataclysm.Regeneration.AnEnergyShieldDoesNotRefillWhileTheWaitIsRunning",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRegenerationShieldObeysTheDelay::RunTest(const FString&)
{
	UWorld* World = CataclysmRegenerationTest::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Player =
		CataclysmRegenerationTest::SpawnPlayer(World);
	if (!TestNotNull(TEXT("a player pawn"), Player))
	{
		return false;
	}

	// The player has no energy shield by default, so give it one to have
	// something to refill.
	CataclysmRegenerationTest::Write(
		Player, UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(),
		100.0f);
	const FGameplayAttribute Shield =
		UCataclysmVitalAttributeSet::GetEnergyShieldAttribute();
	CataclysmRegenerationTest::Write(Player, Shield, 0.0f);
	CataclysmRegenerationTest::Write(
		Player, UCataclysmVitalAttributeSet::GetEnergyShieldRegenAttribute(),
		10.0f);

	// Hurt one second ago. The design gives the shield three.
	UCataclysmRegeneration::ApplyStep(Player, 1.0f,
									  /*SecondsSinceLastDamage=*/1.0f);
	TestEqual(TEXT("one second after being hurt, nothing comes back"),
		CataclysmRegenerationTest::Read(Player, Shield), 0.0f);

	UCataclysmRegeneration::ApplyStep(Player, 1.0f, 2.99f);
	TestEqual(TEXT("nor just short of the three"),
		CataclysmRegenerationTest::Read(Player, Shield), 0.0f);

	UCataclysmRegeneration::ApplyStep(Player, 1.0f, 3.0f);
	TestEqual(TEXT("at three seconds it begins"),
		CataclysmRegenerationTest::Read(Player, Shield), 10.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRegenerationWornShieldComesBack,
	"Cataclysm.Regeneration.AWornEnergyShieldRefillsInFiveSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRegenerationWornShieldComesBack::RunTest(const FString& Parameters)
{
	using namespace CataclysmRegenerationTest;

	/**
	 * THE TEST THE OTHER ONE COULD NOT BE. The shield delay test above writes
	 * both the maximum energy shield and the rate by hand, saying so: "The
	 * player has no energy shield by default, so give it one to have something
	 * to refill." That proves the three second wait and cannot notice that no
	 * character in the game had both a shield and a rate.
	 *
	 * They did not. Only the Ritualist had any energy shield regeneration, the
	 * only gear source was an INCREASED affix which multiplies zero, and no item
	 * base granted it. A Ravager wearing a Vestment held 120 maximum energy
	 * shield and a refill rate of nothing, so the shield never came back at all.
	 * Issue #1237.
	 *
	 * SO THIS WEARS A REAL ITEM AND WRITES NOTHING. Every number below is read
	 * off the character after the equipment has been applied.
	 */
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	if (!TestNotNull(TEXT("a player pawn"), Player))
	{
		return false;
	}

	UCataclysmEquipmentComponent* Equipment = Player->GetEquipment();
	UAbilitySystemComponent* AbilitySystem = SystemOf(Player);
	if (!TestNotNull(TEXT("an equipment component"), Equipment)
		|| !TestNotNull(TEXT("an ability system"), AbilitySystem))
	{
		return false;
	}

	// A Vestment is the chest base whose implicit is an energy shield. The
	// player's own class supplies none, which is the case that was broken.
	FCataclysmItem Vestment;
	Vestment.Base = FName(TEXT("Chest_Vestment"));

	FCataclysmItem Removed;
	FCataclysmItem AlsoRemoved;
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	Equipment->Equip(Vestment, Removed, AlsoRemoved, Went);
	Equipment->RefreshAttributes(AbilitySystem);

	const float Maximum =
		Read(Player, UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute());
	const float Rate =
		Read(Player, UCataclysmVitalAttributeSet::GetEnergyShieldRegenAttribute());

	if (!TestTrue(FString::Printf(
			TEXT("wearing a Vestment gives a shield, got %.1f"), Maximum),
		Maximum > 0.0f))
	{
		return false;
	}
	if (!TestTrue(FString::Printf(
			TEXT("and a rate to refill it, got %.1f a second"), Rate),
		Rate > 0.0f))
	{
		return false;
	}

	// ABOUT FIVE SECONDS, 4.8 TO 5.5, AND IT DOES NOT DEPEND ON THE SIZE. Every
	// source of maximum energy shield grants about a fifth of what it gave. It
	// was exactly a fifth until issue #2883 made each implicit a whole number at
	// +0, rounded on its own: the Vestment's 48 shield and 10 a second refill in
	// 4.8 seconds. Ruled by the coordinating session on 2026-11-25: about five
	// seconds, no data changed. tools/tests/test_an_energy_shield_refills_in_five_seconds.py
	// holds the data side of the same rule.
	TestTrue(FString::Printf(
			TEXT("%.1f shield at %.1f a second refills in %.1f seconds, about five"),
			Maximum, Rate, Maximum / Rate),
		FMath::IsNearlyEqual(Maximum / Rate, 5.0f, 0.6f));

	// AND IT ACTUALLY COMES BACK, walked one step at a time rather than
	// asserted from the two numbers above.
	Write(Player, UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);

	const float Step = UCataclysmRegeneration::StepSeconds;
	const int32 StepsInFiveSeconds = FMath::RoundToInt(5.0f / Step);
	for (int32 Taken = 0; Taken < StepsInFiveSeconds; ++Taken)
	{
		UCataclysmRegeneration::ApplyStep(Player, Step, LongSinceHurt);
	}

	const float Filled =
		Read(Player, UCataclysmVitalAttributeSet::GetEnergyShieldAttribute());
	TestTrue(FString::Printf(
			TEXT("five seconds of steps fill the shield: %.1f of %.1f"),
			Filled, Maximum),
		FMath::IsNearlyEqual(Filled, Maximum, 0.5f));

	// HALF THE STEPS FILL HALF OF FIVE SECONDS' WORTH, so the figure above is a
	// rate and not a single write that happened to land on the maximum. Read
	// against the rate rather than half the maximum, since the two are no
	// longer exactly a fifth apart (issue #2883).
	Write(Player, UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
	for (int32 Taken = 0; Taken < StepsInFiveSeconds / 2; ++Taken)
	{
		UCataclysmRegeneration::ApplyStep(Player, Step, LongSinceHurt);
	}

	const float Half =
		Read(Player, UCataclysmVitalAttributeSet::GetEnergyShieldAttribute());
	const float HalfOfFiveSeconds = Rate * Step * static_cast<float>(StepsInFiveSeconds / 2);
	TestTrue(FString::Printf(
			TEXT("and half the steps refill %.1f of %.1f, the rate for that long: %.1f"),
			Half, Maximum, HalfOfFiveSeconds),
		FMath::IsNearlyEqual(Half, FMath::Min(HalfOfFiveSeconds, Maximum), 0.5f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRegenerationHealthIgnoresTheDelay,
	"Cataclysm.Regeneration.HealthAndManaComeBackWithoutWaiting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRegenerationHealthIgnoresTheDelay::RunTest(const FString&)
{
	// THE DELAY IS THE SHIELD'S ALONE. Nothing in the design gives health or
	// mana one, and the enchantment that proves the shield has a delay --
	// "regeneration begins immediately after taking damage with no delay" --
	// names only the shield. A player who could not regain mana during a fight
	// would be back in the reported bug for as long as the fight lasted.
	UWorld* World = CataclysmRegenerationTest::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Player =
		CataclysmRegenerationTest::SpawnPlayer(World);
	if (!TestNotNull(TEXT("a player pawn"), Player))
	{
		return false;
	}

	const FGameplayAttribute Mana =
		UCataclysmVitalAttributeSet::GetManaAttribute();
	const FGameplayAttribute Health =
		UCataclysmVitalAttributeSet::GetHealthAttribute();

	CataclysmRegenerationTest::Write(Player, Mana, 0.0f);
	CataclysmRegenerationTest::Write(
		Player, UCataclysmVitalAttributeSet::GetManaRegenAttribute(), 4.0f);
	CataclysmRegenerationTest::Write(Player, Health, 1.0f);
	CataclysmRegenerationTest::Write(
		Player, UCataclysmVitalAttributeSet::GetHealthRegenAttribute(), 4.0f);

	// Hurt this very instant, which stops the shield and must stop neither of
	// these.
	UCataclysmRegeneration::ApplyStep(Player, 1.0f,
									  /*SecondsSinceLastDamage=*/0.0f);

	TestEqual(TEXT("mana comes back while being hit"),
		CataclysmRegenerationTest::Read(Player, Mana), 4.0f);
	TestEqual(TEXT("and so does health"),
		CataclysmRegenerationTest::Read(Player, Health), 5.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRegenerationSkipsTheDead,
	"Cataclysm.Regeneration.NothingComesBackToSomethingAlreadyDead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRegenerationSkipsTheDead::RunTest(const FString&)
{
	// AN ENEMY IS DESTROYED ON THE TICK AFTER IT DIES, because HandleDeath runs
	// inside the gameplay effect callback that dealt the killing blow. So there
	// is a real window in which a dead creature is still standing there with an
	// ability system, and without this check a step landing in that window would
	// pull it back off zero health and undo its own death.
	UWorld* World = CataclysmRegenerationTest::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Player =
		CataclysmRegenerationTest::SpawnPlayer(World);
	if (!TestNotNull(TEXT("a player pawn"), Player))
	{
		return false;
	}

	// A PLAYER RATHER THAN A CREATURE, because a creature has no regeneration
	// at all and would sit still for the wrong reason. This one has a rate and
	// is refused only because it is dead.
	const FGameplayAttribute Health =
		UCataclysmVitalAttributeSet::GetHealthAttribute();
	CataclysmRegenerationTest::Write(Player, Health, 0.0f);
	CataclysmRegenerationTest::Write(
		Player, UCataclysmVitalAttributeSet::GetHealthRegenAttribute(), 50.0f);

	// WRITING HEALTH TO ZERO NOW KILLS, AND IT DID NOT WHEN THIS TEST WAS
	// WRITTEN. Issue #971. `UCataclysmVitalAttributeSet::PostAttributeBaseChange`
	// runs the death check on every direct write, so the line above is a death
	// rather than a number. Said out loud rather than worked around, because a
	// reader arriving at the control below needs to know why it takes two steps
	// to reach a state that used to take one.
	TestTrue(TEXT("writing health to zero killed it"),
		UCataclysmSkillEffects::IsDead(Player));

	// AND STANDING IT BACK UP IS WHAT MAKES THE CONTROL BELOW POSSIBLE. Alive at
	// zero health is a state the game no longer produces by itself, and it is
	// still exactly the state this test needs: it is what makes the refusal
	// further down about being DEAD rather than about being at zero.
	//
	// `ClearDead` AND NOT `Revive`, which would refill all three vitals and hand
	// the control the answer it is meant to measure.
	UCataclysmSkillEffects::ClearDead(Player);

	UCataclysmRegeneration::ApplyStep(Player, 1.0f,
									  CataclysmRegenerationTest::LongSinceHurt);
	if (!TestEqual(TEXT("alive at zero health, it does come back"),
			CataclysmRegenerationTest::Read(Player, Health), 50.0f))
	{
		return false;
	}

	// THE WRITE IS THE DEATH, AND `MarkDead` IS NOW THE SECOND ASK. It refuses,
	// because the tag is already there, and it stays because this test is about
	// a character being refused for being dead however it got that way.
	CataclysmRegenerationTest::Write(Player, Health, 0.0f);
	UCataclysmSkillEffects::MarkDead(Player);
	TestTrue(TEXT("and it is dead again"),
		UCataclysmSkillEffects::IsDead(Player));

	UCataclysmRegeneration::ApplyStep(Player, 1.0f,
									  CataclysmRegenerationTest::LongSinceHurt);

	TestEqual(TEXT("once dead, nothing comes back"),
		CataclysmRegenerationTest::Read(Player, Health), 0.0f);

	return true;
}

// --------------------------------------------------------------------------
// The clock that drives it
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRegenerationClockIsRunning,
	"Cataclysm.Regeneration.TheClockThatDrivesItStartsWhenACharacterDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRegenerationClockIsRunning::RunTest(const FString&)
{
	// WITHOUT THIS, EVERY OTHER TEST IN THIS FILE COULD PASS WHILE NOTHING
	// REGENERATED IN THE RUNNING GAME. All of them call ApplyStep directly,
	// which is what the timer calls; none of them would notice if the timer were
	// never started. That is exactly the shape of the bug this feature fixes --
	// an attribute that exists, is initialised, and that nothing ever reads --
	// so it gets its own guard.
	//
	// WHAT IT CANNOT DO IS WATCH THE TIMER FIRE. A world built by
	// UWorld::CreateWorld is never ticked.
	UWorld* World = CataclysmRegenerationTest::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Player =
		CataclysmRegenerationTest::SpawnPlayer(World);
	ACataclysmEnemyCharacter* Enemy =
		CataclysmRegenerationTest::SpawnEnemy(World, 549.0f);
	if (!TestNotNull(TEXT("a player pawn"), Player)
		|| !TestNotNull(TEXT("an enemy"), Enemy))
	{
		return false;
	}

	// BEGINPLAY USED TO HAVE TO BE DISPATCHED BY HAND HERE, and this test is why
	// issue #654 was filed. The helper twenty test files copied was called
	// MakeWorldThatHasBegunPlay and actors spawned in its world never received
	// BeginPlay, because UWorld::BeginPlay does nothing without a game mode and a
	// world built by UWorld::CreateWorld has none. Two lines calling
	// DispatchBeginPlay stood here as the workaround.
	//
	// The world begins play for real now, so a spawned actor starts its own
	// clock, which is what the running game does. Nothing is called by hand.

	TestTrue(TEXT("the player's regeneration clock is running"),
		Player->IsRegenerating());

	// A creature's rates are all zero, so its clock does nothing -- but it must
	// still be running, because a modifier or an archetype property could give
	// a creature a rate later and nothing would start the clock for it.
	TestTrue(TEXT("and so is a creature's, even though its rates are zero"),
		Enemy->IsRegenerating());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRegenerationFirstStepsAreSpread,
	"Cataclysm.Regeneration.CreaturesMadeInOneFrameTakeTheirStepsInDifferentFrames",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRegenerationFirstStepsAreSpread::RunTest(const FString&)
{
	UWorld* World = CataclysmRegenerationTest::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// AS IN THE GAME, where a test world keeps every first step together.
	CataclysmTestWorld::KeepFirstStepsTogether(World, false);

	// FORTY-FIVE, ALL MADE IN THIS ONE FRAME, as a floor's creatures are: the clock never moves in this test. At 60 frames
	// a second one step is 15 frames long, so spread evenly they are 3 to a frame. With one first delay for all, as it was
	// until 2026-12-21, all 45 take every step in the same frame.
	constexpr int32 HowMany = 45;
	constexpr float Frame = 1.0f / 60.0f;
	constexpr float Step = UCataclysmRegeneration::StepSeconds;
	TMap<int32, int32> PerFrame;
	int32 PerQuarter[4] = { 0, 0, 0, 0 };
	for (int32 Index = 0; Index < HowMany; ++Index)
	{
		const ACataclysmEnemyCharacter* Creature = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(300.0f * static_cast<float>(Index), 0.0f, 0.0f), FRotator::ZeroRotator);
		if (!TestNotNull(FString::Printf(TEXT("creature %d"), Index), Creature))
		{
			return false;
		}
		const float First = Creature->SecondsUntilNextStep();
		if (!TestTrue(FString::Printf(TEXT("creature %d takes its first step after %.4f s, later than now and within one step"),
									  Index, First),
					  First > 0.0f && First <= Step + UE_KINDA_SMALL_NUMBER))
		{
			return false;
		}
		++PerFrame.FindOrAdd(FMath::CeilToInt(First / Frame));
		++PerQuarter[FMath::Clamp(FMath::CeilToInt(First / (Step / 4.0f)) - 1, 0, 3)];
	}

	int32 Busiest = 0;
	for (const TPair<int32, int32>& Entry : PerFrame)
	{
		Busiest = FMath::Max(Busiest, Entry.Value);
	}
	TestTrue(FString::Printf(TEXT("the busiest frame holds %d of the %d first steps, and no more than 5 is allowed"), Busiest,
							 HowMany),
			 Busiest <= 5);
	for (int32 Quarter = 0; Quarter < 4; ++Quarter)
	{
		TestTrue(FString::Printf(TEXT("quarter %d of the step holds %d of the %d, and between 8 and 15 is allowed"), Quarter + 1,
								 PerQuarter[Quarter], HowMany),
				 PerQuarter[Quarter] >= 8 && PerQuarter[Quarter] <= 15);
	}

	// CONTROL: a test world keeps them together, one whole step after a character was made.
	CataclysmTestWorld::KeepFirstStepsTogether(World);
	const ACataclysmEnemyCharacter* Together = World->SpawnActor<ACataclysmEnemyCharacter>(
		FVector(0.0f, 3000.0f, 0.0f), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("a creature in a world that keeps the steps together"), Together))
	{
		TestEqual(TEXT("its first step comes after one whole step"), Together->SecondsUntilNextStep(), Step);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRegenerationStepsKeepTheirLength,
	"Cataclysm.Regeneration.WhateverItsFirstDelayACharacterStepsEveryQuarterSecondForTheSameAmount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRegenerationStepsKeepTheirLength::RunTest(const FString&)
{
	UWorld* World = CataclysmRegenerationTest::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	CataclysmTestWorld::KeepFirstStepsTogether(World, false);

	const FGameplayAttribute Mana = UCataclysmVitalAttributeSet::GetManaAttribute();
	const FGameplayAttribute Rate = UCataclysmVitalAttributeSet::GetManaRegenAttribute();
	constexpr float Step = UCataclysmRegeneration::StepSeconds;
	constexpr float PerSecond = 4.0f;

	struct FWatched
	{
		ACataclysmPlayerCharacter* Player = nullptr;
		float First = 0.0f;
		float Held = 0.0f;
		TArray<float> SteppedAt;
	};
	TArray<FWatched> All;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FWatched One;
		One.Player = CataclysmRegenerationTest::SpawnPlayer(World);
		if (!TestNotNull(FString::Printf(TEXT("player %d"), Index), One.Player))
		{
			return false;
		}
		// OUT OF THE NEXT ONE'S WAY, since the helper makes every player in the same place.
		One.Player->SetActorLocation(FVector(1000.0 * (Index + 1), 0.0, 0.0));
		CataclysmRegenerationTest::Write(One.Player, Mana, 0.0f);
		CataclysmRegenerationTest::Write(One.Player, Rate, PerSecond);
		One.First = One.Player->SecondsUntilNextStep();
		All.Add(One);
	}
	TestTrue(TEXT("CONTROL: the three have three different first delays"),
			 !FMath::IsNearlyEqual(All[0].First, All[1].First, 0.02f) && !FMath::IsNearlyEqual(All[1].First, All[2].First, 0.02f)
				 && !FMath::IsNearlyEqual(All[0].First, All[2].First, 0.02f));

	// THE CLOCK MOVES A HUNDREDTH OF A SECOND AT A TIME, so a step is seen at most that much late. The first one is seen up to
	// two such moves late: a timer set before a world's first move starts to count at the end of that move.
	constexpr float Move = 0.01f;
	for (int32 Moved = 1; Moved <= 130; ++Moved)
	{
		CataclysmTestWorld::RunClock(World, Move, Move);
		for (FWatched& One : All)
		{
			const float Now = CataclysmRegenerationTest::Read(One.Player, Mana);
			if (Now != One.Held)
			{
				TestEqual(TEXT("one step gives a quarter of the rate"), Now - One.Held, PerSecond * Step, 0.001f);
				One.SteppedAt.Add(static_cast<float>(Moved) * Move);
				One.Held = Now;
			}
		}
	}
	for (int32 Index = 0; Index < All.Num(); ++Index)
	{
		const TArray<float>& At = All[Index].SteppedAt;
		if (!TestTrue(FString::Printf(TEXT("player %d stepped %d times in 1.3 s, and at least 4 is expected"), Index, At.Num()),
					  At.Num() >= 4))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("player %d took its first step after its own delay"), Index), At[0], All[Index].First, 0.025f);
		for (int32 Later = 1; Later < At.Num(); ++Later)
		{
			TestEqual(FString::Printf(TEXT("player %d took step %d a quarter of a second after the one before"), Index, Later + 1),
					  At[Later] - At[Later - 1], Step, 0.0125f);
		}
	}
	return true;
}

// --------------------------------------------------------------------------
// A creature has no regeneration, and that is a stated position
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRegenerationEnemiesDoNotRegenerate,
	"Cataclysm.Regeneration.ACreatureDoesNotRegenerateAtAll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRegenerationEnemiesDoNotRegenerate::RunTest(const FString&)
{
	// THE DESIGN GIVES REGENERATION TO CLASSES, NOT TO CREATURES. Each of the
	// three Demonic class stat lines states a health and a mana regeneration
	// figure; EnemyArchetypes.csv has no column for either. Without this the
	// attribute set's own placeholder of 1.0 would have handed every creature a
	// heal nobody designed, and a Brute would recover while the player backs
	// away from it.
	UWorld* World = CataclysmRegenerationTest::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world to spawn in"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmEnemyCharacter* Enemy =
		CataclysmRegenerationTest::SpawnEnemy(World, 549.0f);
	if (!TestNotNull(TEXT("an enemy"), Enemy))
	{
		return false;
	}

	TestEqual(TEXT("a creature has no health regeneration"),
		CataclysmRegenerationTest::Read(
			Enemy, UCataclysmVitalAttributeSet::GetHealthRegenAttribute()),
		0.0f);
	TestEqual(TEXT("nor any mana regeneration"),
		CataclysmRegenerationTest::Read(
			Enemy, UCataclysmVitalAttributeSet::GetManaRegenAttribute()),
		0.0f);
	TestEqual(TEXT("nor any energy shield regeneration"),
		CataclysmRegenerationTest::Read(
			Enemy, UCataclysmVitalAttributeSet::GetEnergyShieldRegenAttribute()),
		0.0f);

	// And a step really does nothing to it, rather than only the rate being
	// zero somewhere it might not be read.
	const FGameplayAttribute Health =
		UCataclysmVitalAttributeSet::GetHealthAttribute();
	CataclysmRegenerationTest::Write(Enemy, Health, 100.0f);
	UCataclysmRegeneration::ApplyStep(Enemy, 10.0f,
									  CataclysmRegenerationTest::LongSinceHurt);

	TestEqual(TEXT("ten seconds later it has healed nothing"),
		CataclysmRegenerationTest::Read(Enemy, Health), 100.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHealingCeilingTest,
	"Cataclysm.Regeneration.HealingStopsAtAReducedCeilingAndAnUncappedOneDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHealingCeilingTest::RunTest(const FString&)
{
	using namespace CataclysmRegenerationTest;
	using Vital = UCataclysmVitalAttributeSet;

	// THE MASOCHIST'S POINT OF NO RETURN KEYSTONE: "You cannot be healed above
	// 50% of your maximum health, but you deal 25% more damage." Issue #988.
	//
	// THE STAT IS A REDUCTION OF THE CEILING RATHER THAN THE CEILING ITSELF, so
	// zero means no cap with no sentinel, and two sources would stack in the
	// restrictive direction. The attribute's own declaration says why.
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	UAbilitySystemComponent* System = Player ? SystemOf(Player) : nullptr;
	if (!TestNotNull(TEXT("a player with an ability system"), System))
	{
		return false;
	}

	Write(Player, Vital::GetMaxHealthAttribute(), 1'000.0f);

	// A CHARACTER WITHOUT THE NODE IS HEALED ALL THE WAY UP, asserted first so
	// every figure below is evidence of the cap rather than of anything else.
	Write(Player, Vital::GetHealthAttribute(), 100.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
		/*Gain=*/5'000.0f, FGameplayTagContainer());
	TestEqual(TEXT("with no cap, healing reaches full health"),
			  Read(Player, Vital::GetHealthAttribute()), 1'000.0f, 0.01f);

	// AND WITH THE NODE IT STOPS HALF WAY. A reduction of 50 puts the ceiling at
	// 500 of 1000, and the healing offered is ten times what fits.
	Write(Player, Vital::GetHealingCeilingReductionAttribute(), 50.0f);
	Write(Player, Vital::GetHealthAttribute(), 100.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
		/*Gain=*/5'000.0f, FGameplayTagContainer());
	TestEqual(TEXT("a reduction of fifty stops healing at half of maximum"),
			  Read(Player, Vital::GetHealthAttribute()), 500.0f, 0.01f);

	// A CHARACTER ALREADY ABOVE THE CEILING IS NOT PULLED DOWN TO IT. The node
	// says "cannot be healed above", not "is reduced to". Somebody who takes the
	// node at full health keeps the health they have and stops gaining.
	Write(Player, Vital::GetHealthAttribute(), 900.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
		/*Gain=*/5'000.0f, FGameplayTagContainer());
	TestEqual(TEXT("a character above the ceiling keeps its health"),
			  Read(Player, Vital::GetHealthAttribute()), 900.0f, 0.01f);

	// AND BELOW THE CEILING HEALING STILL LANDS IN FULL, so the cap is a ceiling
	// rather than a refusal. Fifty offered to a character on 100 all lands,
	// because 150 is well under the ceiling of 500.
	Write(Player, Vital::GetHealthAttribute(), 100.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
		/*Gain=*/50.0f, FGameplayTagContainer());
	TestEqual(TEXT("healing that fits under the ceiling lands in full"),
			  Read(Player, Vital::GetHealthAttribute()), 150.0f, 0.01f);

	// MANA IS NOT CAPPED BY IT. The node says health, and mana comes through
	// this same function, so this is the assertion that keeps the two apart.
	Write(Player, Vital::GetMaxManaAttribute(), 1'000.0f);
	Write(Player, Vital::GetManaAttribute(), 100.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetManaAttribute(), Vital::GetMaxManaAttribute(),
		/*Gain=*/5'000.0f, FGameplayTagContainer());
	TestEqual(TEXT("mana fills to its own maximum despite the health cap"),
			  Read(Player, Vital::GetManaAttribute()), 1'000.0f, 0.01f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHealingReceivedTest,
	"Cataclysm.Regeneration.AHealingReductionCutsTheAmountAndIsNotTheCeiling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHealingReceivedTest::RunTest(const FString&)
{
	using namespace CataclysmRegenerationTest;
	using Vital = UCataclysmVitalAttributeSet;

	// THE DUNGEON MODIFIER DEATH'S EMBRACE: "Players periodically gain stacks of
	// a debuff called Embrace of Death, which reduces healing received." Issue
	// #41, slice 5. The project owner ruled that healing received covers
	// everything that restores health, so it applies to regeneration and life
	// leech here as well as to direct healing.
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	UAbilitySystemComponent* System = Player ? SystemOf(Player) : nullptr;
	if (!TestNotNull(TEXT("a player with an ability system"), System))
	{
		return false;
	}

	Write(Player, Vital::GetMaxHealthAttribute(), 1'000.0f);

	// A CHARACTER WITHOUT THE CURSE IS HEALED IN FULL, asserted first so every
	// figure below is evidence of the reduction and not of anything else.
	Write(Player, Vital::GetHealthAttribute(), 100.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
		/*Gain=*/100.0f, FGameplayTagContainer());
	TestEqual(TEXT("with no reduction, all of the healing lands"),
			  Read(Player, Vital::GetHealthAttribute()), 200.0f, 0.01f);

	// AND HALF OF IT ARRIVES UNDER A REDUCTION OF FIFTY.
	Write(Player, Vital::GetHealingReceivedReductionAttribute(), 50.0f);
	Write(Player, Vital::GetHealthAttribute(), 100.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
		/*Gain=*/100.0f, FGameplayTagContainer());
	TestEqual(TEXT("a reduction of fifty halves what arrives"),
			  Read(Player, Vital::GetHealthAttribute()), 150.0f, 0.01f);

	// THIS IS THE ASSERTION THAT TELLS THE TWO STATS APART, AND THE REASON THIS
	// TEST EXISTS. A reduction of fifty is NOT a ceiling of fifty per cent: a
	// character offered enough healing still reaches FULL health, only more
	// slowly. An implementation that lowered the ceiling instead would stop this
	// at 500, and every other figure in this test would still be right.
	Write(Player, Vital::GetHealthAttribute(), 100.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
		/*Gain=*/5'000.0f, FGameplayTagContainer());
	TestEqual(TEXT("a halved amount still reaches full health when offered "
				   "enough"),
			  Read(Player, Vital::GetHealthAttribute()), 1'000.0f, 0.01f);

	// MANA IS NOT TOUCHED BY IT. The stat is named for healing and health only,
	// and mana comes through this same function, so this keeps the two apart --
	// the same argument the healing ceiling's own test makes.
	Write(Player, Vital::GetMaxManaAttribute(), 1'000.0f);
	Write(Player, Vital::GetManaAttribute(), 100.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetManaAttribute(), Vital::GetMaxManaAttribute(),
		/*Gain=*/100.0f, FGameplayTagContainer());
	TestEqual(TEXT("mana is restored in full despite the healing reduction"),
			  Read(Player, Vital::GetManaAttribute()), 200.0f, 0.01f);

	// A FULL HUNDRED RESTORES NOTHING AT ALL, which is legitimate rather than a
	// data error: no row states it today and one may.
	Write(Player, Vital::GetHealingReceivedReductionAttribute(), 100.0f);
	Write(Player, Vital::GetHealthAttribute(), 100.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
		/*Gain=*/5'000.0f, FGameplayTagContainer());
	TestEqual(TEXT("a reduction of a hundred restores nothing"),
			  Read(Player, Vital::GetHealthAttribute()), 100.0f, 0.01f);

	// AND A VALUE PAST A HUNDRED STILL RESTORES NOTHING RATHER THAN DEALING
	// DAMAGE.
	//
	// IT IS THE ATTRIBUTE SET'S CLAMP THAT DOES THIS, NOT THE READING SITE'S,
	// and this comment said the opposite until a guard proof disproved it. Issue
	// #41, slice 5. A write to the BASE value does reach `PreAttributeChange`:
	// `SetAttributeBaseValue` sets the base unclamped, then -- with no
	// aggregator on the attribute -- calls `InternalUpdateNumericalAttribute`,
	// which reaches `FGameplayAttribute::SetNumericValueChecked`, which calls
	// `PreAttributeChange` before setting the CURRENT value. `GetNumericAttribute`
	// reads the current value, so the site is handed 100 here and never 150.
	//
	// WHICH MEANS THE SITE'S OWN CLAMP CANNOT BE TESTED FROM HERE, and breaking
	// it changes nothing: two guard cases were spent proving exactly that. It is
	// kept because replication writes the current value through
	// GAMEPLAYATTRIBUTE_REPNOTIFY, which does NOT pass through
	// `PreAttributeChange`, so a client can hold an out-of-range figure. That is
	// a real reason to keep it and not a reason to call it proven.
	Write(Player, Vital::GetHealingReceivedReductionAttribute(), 150.0f);
	Write(Player, Vital::GetHealthAttribute(), 500.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
		/*Gain=*/100.0f, FGameplayTagContainer());
	TestEqual(TEXT("a reduction past a hundred restores nothing and takes "
				   "nothing"),
			  Read(Player, Vital::GetHealthAttribute()), 500.0f, 0.01f);

	// AND A NEGATIVE VALUE RESTORES THE PLAIN AMOUNT RATHER THAN MORE THAN IT,
	// because without a floor at zero a curse on healing would HEAL its victim
	// harder than no curse at all.
	//
	// THE SAME CORRECTION APPLIES HERE: it is the attribute set's clamp that
	// holds this, not the site's, for the reason given above. The negative never
	// reaches the site either.
	Write(Player, Vital::GetHealingReceivedReductionAttribute(), -50.0f);
	Write(Player, Vital::GetHealthAttribute(), 100.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
		/*Gain=*/100.0f, FGameplayTagContainer());
	TestEqual(TEXT("a negative reduction restores the plain amount, not more"),
			  Read(Player, Vital::GetHealthAttribute()), 200.0f, 0.01f);

	// AND THE TWO STATS COMPOSE. A reduction of fifty and a ceiling reduction of
	// fifty: the ceiling is 500, the amount offered is halved, and a character
	// on 100 offered 5000 stops at the ceiling rather than anywhere else.
	Write(Player, Vital::GetHealingReceivedReductionAttribute(), 50.0f);
	Write(Player, Vital::GetHealingCeilingReductionAttribute(), 50.0f);
	Write(Player, Vital::GetHealthAttribute(), 100.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
		/*Gain=*/5'000.0f, FGameplayTagContainer());
	TestEqual(TEXT("a halved amount still stops at a halved ceiling"),
			  Read(Player, Vital::GetHealthAttribute()), 500.0f, 0.01f);

	// AND A SMALL AMOUNT UNDER BOTH LANDS HALVED, so the ceiling above is a
	// ceiling rather than the thing doing the halving.
	Write(Player, Vital::GetHealthAttribute(), 100.0f);
	UCataclysmRegeneration::TopUp(
		*System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
		/*Gain=*/100.0f, FGameplayTagContainer());
	TestEqual(TEXT("and an amount that fits under the ceiling lands halved"),
			  Read(Player, Vital::GetHealthAttribute()), 150.0f, 0.01f);

	return true;
}

#endif // WITH_AUTOMATION_TESTS
