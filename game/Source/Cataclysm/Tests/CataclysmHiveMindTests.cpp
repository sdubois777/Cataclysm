// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Hive Mind's auras, `Ritualist_keystone_a_kB`, the owner's Ritualist tree edit of 2026-12-20: "All of your minions
 * reserve 10 more fervour than they normally would, but each one replicates your auras." The reserve half is
 * `Cataclysm.Passives.HiveMindMakesARealRitualistsMinionsReserveTenMoreFervour`; these are the auras.
 *
 * WHAT WAS RULED, by the coordinating session on 2026-12-20 from the owner's three messages that day ("the auras your
 * minions carry stack on enemies otherwise there's no point"; "it can't be based on the number of minions with the
 * aura, or else one aura would have the power of 20 ... We don't need to scale the effects like armor reduction and
 * stuff"; "if I want to give all of my minions conflagration, I expect all of those auras to be doing damage"): each
 * minion's copy is a separate aura source around that minion, with the aura's own radius, under exactly today's rules.
 * Every copy's damage pulse hits. A named effect is strongest-wins, so three rings lay one at its normal strength. The
 * player instigates every copy's blow. Pushes and pulls come once, from the player's ring, and allies are helped once,
 * from the player's ring, as today.
 *
 * THE USER IS A CREATURE'S BODY ON THE PLAYERS' SIDE, as `Cataclysm.WarDeathDeliveryTwo.` builds one, holding the flag
 * by hand: these read `UCataclysmAuraSkill::Pulse`, and the node's row is read by the real-character test.
 */
namespace CataclysmHiveMindTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 100.0f * M;

	/** A damage aura of 5 m, pulsing every second, dealing 100% of the holder's 100 attack damage a pulse. */
	constexpr const TCHAR* DamageAuraCell = TEXT("Radius=5; Interval=1");
	/** A Shred aura of 5 m dealing nothing, cutting 15 of the Demonic resistance. */
	constexpr const TCHAR* ShredAuraCell = TEXT("Radius=5; Interval=1; Effect=Shred; EffectMagnitude=15");
	constexpr const TCHAR* AuraTags = TEXT("Element.Demonic, Type.AOE.Aura, Slot.Aura");

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** A character on `Team`'s side at `Where`, with `Health`, and 100 attack damage on the players' side. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			}
			// THE USER'S OWN BRAIN STOPPED, as `Cataclysm.WarDeathDeliveryTwo.` stops it: it would strike the enemy beside
			// it while the clock runs, a blow no aura dealt. And every enemy's, so none walks out of its ring.
			if (AController* Brain = Made->GetController())
			{
				Brain->UnPossess();
			}
		}
		return Made;
	}

	/** What `Actor` has lost: its maximum health less its health. */
	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	/** The Hive Mind flag on `Who`, or nothing, since setting the inputs replaces what was set before. */
	void HoldHiveMind(const AActor* Who, bool bHeld)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		if (bHeld)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::PassiveKeystone;
			Row.Value = 1.0f;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmAuraSkill::MinionsReplicateYourAurasStat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** An aura on `Who` in the aura slot with this cell, switched on, or null. */
	UCataclysmAuraSkill* AuraOn(const AActor* Who, const TCHAR* Cell, float DamagePercent)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
			UCataclysmAuraSkill::StaticClass(), ECataclysmAbilitySlot::Aura, /*Level=*/1, const_cast<AActor*>(Who));
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmAuraSkill* Aura = Spec ? Cast<UCataclysmAuraSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Aura)
		{
			return nullptr;
		}
		Aura->SkillName = TEXT("Test Aura");
		Aura->Params = UCataclysmSkillShapes::ParseParams(Cell);
		Aura->SkillTags = UCataclysmSkillShapes::TagsFromCell(AuraTags);
		Aura->DamagePercentOverride = DamagePercent;
		Aura->FervourCostOverride = 0.0f;
		return System->TryActivateAbility(Handle) ? Aura : nullptr;
	}

	/** An imp of `Commander`'s at `Where`, lasting a minute. */
	ACataclysmMinion* MinionAt(AActor* Commander, const FVector& Where)
	{
		ACataclysmMinion* Minion =
			ACataclysmMinion::Spawn(Commander, Where, /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Imp"));
		if (Minion)
		{
			Minion->SetOwner(Commander);
		}
		return Minion;
	}

	/** Every minion's own brain stopped, so none walks or strikes while a test reads its ring. */
	void StillMinion(ACataclysmMinion* Minion)
	{
		if (Minion)
		{
			if (AController* Brain = Minion->GetController())
			{
				Brain->UnPossess();
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHiveMindDamageTest,
	"Cataclysm.HiveMind.AnEnemyInsideThreeRingsOfADamageAuraTakesThreePulseHits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A damage aura of 5 m. E stands 3 m from the user and 2 m from each of two minions, so inside three rings. F stands
 * 30 m from the user and 2 m from a third minion, outside the player's ring and inside that minion's. G stands 30 m
 * from the user and from every minion, inside no ring. One pulse.
 *
 * LANE 0, HIVE MIND: E loses three times what one pulse deals (the player's ring and two copies), F loses one pulse
 * though the player's ring does not reach it, and G loses nothing. LANE 1, CONTROL, no Hive Mind, the same bodies: E
 * loses one pulse, F and G nothing. ONE PULSE is what lane 1's E loses, so each lane is read against the other.
 */
bool FCataclysmHiveMindDamageTest::RunTest(const FString&)
{
	using namespace CataclysmHiveMindTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	float LostByE[2] = {0.0f, 0.0f};
	float LostByF[2] = {0.0f, 0.0f};
	float LostByG[2] = {0.0f, 0.0f};
	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = BodyAt(World, Origin, ECataclysmTeam::Players);
		ACataclysmEnemyCharacter* E = BodyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
		ACataclysmEnemyCharacter* F = BodyAt(World, Origin + FVector(30.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
		ACataclysmEnemyCharacter* G = BodyAt(World, Origin + FVector(-30.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
		if (!TestTrue(TEXT("set-up: a user and three enemies"), User && E && F && G))
		{
			return false;
		}
		ACataclysmMinion* M1 = MinionAt(User, Origin + FVector(3.0f * M, 2.0f * M, 0.0f));
		ACataclysmMinion* M2 = MinionAt(User, Origin + FVector(3.0f * M, -2.0f * M, 0.0f));
		ACataclysmMinion* M3 = MinionAt(User, Origin + FVector(30.0f * M, 2.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: three minions"), M1 && M2 && M3))
		{
			return false;
		}
		StillMinion(M1);
		StillMinion(M2);
		StillMinion(M3);

		HoldHiveMind(User, /*bHeld=*/Lane == 0);
		UCataclysmAuraSkill* Aura = AuraOn(User, DamageAuraCell, 100.0f);
		if (!TestNotNull(TEXT("set-up: the aura goes up"), Aura))
		{
			return false;
		}
		// THE PULSE THE SWITCHING ON MADE IS READ AS WELL, so the figures are taken after it and one more, and each
		// lane's are compared with each other's: the same number of pulses in both.
		Aura->Pulse();
		LostByE[Lane] = LostBy(E);
		LostByF[Lane] = LostBy(F);
		LostByG[Lane] = LostBy(G);
		AddInfo(FString::Printf(TEXT("HIVE MIND DAMAGE lane %d: E lost %.2f, F %.2f, G %.2f; pulses %d"), Lane,
								LostByE[Lane], LostByF[Lane], LostByG[Lane], Aura->Pulses));
		if (UCataclysmAbilitySystemComponent* System = SystemOf(User))
		{
			System->CancelAbilityHandle(Aura->GetCurrentAbilitySpecHandle());
		}
	}

	const float OnePulseWorth = LostByE[1];
	if (!TestTrue(FString::Printf(TEXT("control: the player's ring hurts E: %.2f"), OnePulseWorth),
				  OnePulseWorth > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: F, outside the player's ring, loses nothing"), LostByF[1], 0.0f, 0.01f);
	TestEqual(TEXT("WITH HIVE MIND E, INSIDE THREE RINGS, LOSES THREE TIMES WHAT ONE RING DEALS IT"),
			  LostByE[0], 3.0f * OnePulseWorth, 0.01f);
	TestEqual(TEXT("AND F, OUTSIDE THE PLAYER'S RING AND INSIDE ONE MINION'S, LOSES WHAT ONE RING DEALS"),
			  LostByF[0], OnePulseWorth, 0.01f);
	TestEqual(TEXT("and G, inside no ring, loses nothing either way"), LostByG[0] + LostByG[1], 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHiveMindBurnPassesTest,
	"Cataclysm.HiveMind.ABurningEnemyThatDiesInAMinionsRingPassesItsBurnOnOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An aura of 5 m that passes a dead enemy's burn to the nearest within 4 m, Conflagration's rule. A burning enemy dies 30 m from
 * the user, 2 m from each of two minions; another stands 3 m from it, 6 m from the minions. With Hive Mind the other burns,
 * and one burn has passed though the body lay in two rings. CONTROL, no Hive Mind: it does not.
 */
bool FCataclysmHiveMindBurnPassesTest::RunTest(const FString&)
{
	using namespace CataclysmHiveMindTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	for (const bool bHiveMind : {true, false})
	{
		const FVector Origin(0.0f, bHiveMind ? 0.0f : LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = BodyAt(World, Origin, ECataclysmTeam::Players);
		ACataclysmEnemyCharacter* Dying = BodyAt(World, Origin + FVector(30.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
		ACataclysmEnemyCharacter* Other = BodyAt(World, Origin + FVector(33.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && Dying && Other))
		{
			return false;
		}
		ACataclysmMinion* First = MinionAt(User, Origin + FVector(28.0f * M, 1.0f * M, 0.0f));
		ACataclysmMinion* Second = MinionAt(User, Origin + FVector(28.0f * M, -1.0f * M, 0.0f));
		StillMinion(First);
		StillMinion(Second);
		HoldHiveMind(User, bHiveMind);
		UCataclysmAuraSkill* Aura = AuraOn(User, TEXT("Radius=5; Interval=1; BurnPassesOnDeath=4"), 0.0f);
		if (!TestTrue(TEXT("set-up: two minions and the aura"), First && Second && Aura))
		{
			return false;
		}
		const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
		UCataclysmSkillEffects::ApplyBurn(User, Dying, 100.0f, /*bScalesWithInstigator=*/true, /*bBurnIsDesigned=*/true);
		TestTrue(TEXT("set-up: the one burns and the other does not"),
				 UCataclysmSkillEffects::HasTag(Dying, Burn) && !UCataclysmSkillEffects::HasTag(Other, Burn));
		TestTrue(TEXT("set-up: it dies"), UCataclysmSkillEffects::MarkDead(Dying));
		if (bHiveMind)
		{
			TestTrue(TEXT("ITS BURN PASSES ON THOUGH ONLY THE MINIONS' RINGS REACH IT"), UCataclysmSkillEffects::HasTag(Other, Burn));
			TestEqual(TEXT("once, though it lay in two rings"), Aura->BurnsPassedOn, 1);
		}
		else
		{
			TestFalse(TEXT("CONTROL: without Hive Mind it does not"), UCataclysmSkillEffects::HasTag(Other, Burn));
		}
		if (UCataclysmAbilitySystemComponent* System = SystemOf(User))
		{
			System->CancelAbilityHandle(Aura->GetCurrentAbilitySpecHandle());
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHiveMindShredTest,
	"Cataclysm.HiveMind.AnEnemyInsideThreeRingsOfAShredAuraCarriesOneShredAtItsOwnStrength",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Shred aura of 5 m cutting 15 Demonic resistance, dealing nothing. E, with 40 Demonic resistance, stands inside the
 * player's ring and two minions'; F, with 40, stands 30 m from the user and 2 m from a third minion. One pulse.
 *
 * LANE 0, HIVE MIND: E's resistance is 25, one Shred of 15 and not three (strongest-wins, as ruled: "We don't need to
 * scale the effects like armor reduction"), and F's is 25 too, though the player's ring does not reach it. LANE 1,
 * CONTROL, no Hive Mind: E's is 25 and F's stays 40.
 */
bool FCataclysmHiveMindShredTest::RunTest(const FString&)
{
	using namespace CataclysmHiveMindTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FGameplayAttribute Demonic = UCataclysmDamageCalculation::ResistanceAttributeFor(FName(TEXT("Demonic")));
	if (!TestTrue(TEXT("set-up: a Demonic resistance"), Demonic.IsValid()))
	{
		return false;
	}
	const auto Resistance = [&Demonic](const AActor* Who)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
		return System ? System->GetNumericAttribute(Demonic) : -1.0f;
	};

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = BodyAt(World, Origin, ECataclysmTeam::Players);
		ACataclysmEnemyCharacter* E = BodyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
		ACataclysmEnemyCharacter* F = BodyAt(World, Origin + FVector(30.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && E && F))
		{
			return false;
		}
		for (const AActor* Each : {static_cast<AActor*>(E), static_cast<AActor*>(F)})
		{
			if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Each))
			{
				// A CREATURE'S BODY HOLDS NO PER-ELEMENT RESISTANCE, only the all-resistance set, so it is given one here:
				// without it the write below raises an engine ensure and every resistance reads nought (the first window's
				// run of this test, 2026-12-21).
				if (!System->GetSet<UCataclysmResistanceAttributeSet>())
				{
					System->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(const_cast<AActor*>(Each)));
				}
				System->SetNumericAttributeBase(Demonic, 40.0f);
			}
		}
		ACataclysmMinion* M1 = MinionAt(User, Origin + FVector(3.0f * M, 2.0f * M, 0.0f));
		ACataclysmMinion* M2 = MinionAt(User, Origin + FVector(3.0f * M, -2.0f * M, 0.0f));
		ACataclysmMinion* M3 = MinionAt(User, Origin + FVector(30.0f * M, 2.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: three minions"), M1 && M2 && M3))
		{
			return false;
		}
		StillMinion(M1);
		StillMinion(M2);
		StillMinion(M3);

		HoldHiveMind(User, /*bHeld=*/Lane == 0);
		UCataclysmAuraSkill* Aura = AuraOn(User, ShredAuraCell, 0.0f);
		if (!TestNotNull(TEXT("set-up: the aura goes up"), Aura))
		{
			return false;
		}
		Aura->Pulse();
		AddInfo(FString::Printf(TEXT("HIVE MIND SHRED lane %d: E's resistance %.2f, F's %.2f"), Lane, Resistance(E),
								Resistance(F)));
		TestEqual(Lane == 0 ? TEXT("WITH HIVE MIND E, INSIDE THREE RINGS, CARRIES ONE SHRED OF 15: 25, NOT -5")
							: TEXT("control: E, inside the player's ring, carries one Shred of 15: 25"),
				  Resistance(E), 25.0f, 0.01f);
		TestEqual(Lane == 0 ? TEXT("AND F, OUTSIDE THE PLAYER'S RING AND INSIDE ONE MINION'S, IS SHREDDED: 25")
							: TEXT("control: F, outside the player's ring, keeps its 40"),
				  Resistance(F), Lane == 0 ? 25.0f : 40.0f, 0.01f);
		if (UCataclysmAbilitySystemComponent* System = SystemOf(User))
		{
			System->CancelAbilityHandle(Aura->GetCurrentAbilitySpecHandle());
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
