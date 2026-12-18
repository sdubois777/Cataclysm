// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

#include "Engine/World.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"

/**
 * A CRITICAL STRIKE CAP CAPS EVERY CRITICAL, ruled 2026-12-18 by the coordinating session under the owner's rule that
 * players must not find exceptions by testing. A "next hit is a critical strike" charge (Chain Execution, Slip, Brim,
 * Twice Answered) raises its hit's chance to the attacker's ceiling: certain with no cap, a roll at the cap under "Your
 * critical strike chance cannot exceed 30%-50%", and never under a cap of 0. The first blow able to crit that lands
 * spends the charge, critical or not; a tick or a blow that cannot crit (a minion's) never does. An echo of a critical
 * hit stays certain: its hit already rolled under the ceiling.
 *
 * The cap is a hand-built `max_crit_chance` line, the stat both cap rows write, so these tests do not wait for the
 * drawback "You never deal critical strikes" to be in the tables. The charge is a hand-built `next_hit_critical` row on
 * `resource_full` lasting until used, Brim's shape, granted through `ActOnEvent` as a real row is.
 */
namespace CataclysmCriticalCapTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;
	using CataclysmTestWorld::RunClock;

	/** More than a plain blow by this factor is a critical strike: the default multiplier is 150. */
	constexpr float CriticalAbovePlain = 1.2f;

	struct FCapScene
	{
		ACataclysmPlayerCharacter* Player = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		ACataclysmEnemyCharacter* Creature = nullptr;
	};

	/** A real player on a real player state with attack damage 100, and a creature with health to spare. */
	bool BuildCapScene(FAutomationTestBase& Test, UWorld* World, FCapScene& Out)
	{
		Out.State = World->SpawnActor<ACataclysmPlayerState>();
		Out.Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("set-up: a player state"), Out.State)
			|| !Test.TestNotNull(TEXT("set-up: a player"), Out.Player))
		{
			return false;
		}
		Out.Player->SetPlayerState(Out.State);
		Out.Player->OnRep_PlayerState();
		Out.System = Out.State->GetCataclysmAbilitySystemComponent();
		if (!Test.TestNotNull(TEXT("set-up: the player's ability system"), Out.System))
		{
			return false;
		}
		Out.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		Out.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);
		Out.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000.0f);
		Out.System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);

		Out.Creature = World->SpawnActor<ACataclysmEnemyCharacter>(FVector(300.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("set-up: a creature"), Out.Creature))
		{
			return false;
		}
		Out.Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Out.Creature->SetHealth(1000000.0f);
		return true;
	}

	FCataclysmStatModifier Row(ECataclysmStatBucket Bucket, float Value,
							   ECataclysmStatCondition Condition = ECataclysmStatCondition::Always)
	{
		FCataclysmStatModifier Made;
		Made.Bucket = Bucket;
		Made.Source = ECataclysmModifierSource::PassiveKeystone;
		Made.Value = Value;
		Made.Condition = Condition;
		return Made;
	}

	/**
	 * The scene's stat lines: the damage a blow needs, a critical strike cap lowering the ceiling of 100 by `CapCut`
	 * when it is not 0 (-100 is a cap of 0, -70 a cap of 30), and Brim's 5% under `next_hit_is_critical` when asked.
	 */
	void Wear(const FCapScene& Scene, float CapCut, bool bBrimsDamage = false)
	{
		TMap<FName, FCataclysmStatInputs> Lines;
		FCataclysmStatInputs& Attack = Lines.FindOrAdd(FName(TEXT("attack_damage")));
		Attack.Base = 100.0f;
		if (bBrimsDamage)
		{
			Attack.Modifiers.Add(Row(ECataclysmStatBucket::Increased, 5.0f, ECataclysmStatCondition::NextHitIsCritical));
		}
		Lines.FindOrAdd(FName(TEXT("spell_damage"))).Base = 100.0f;
		if (CapCut != 0.0f)
		{
			Lines.FindOrAdd(FName(UCataclysmCombatAttributeSet::MaxCritChanceStat)).Modifiers.Add(
				Row(ECataclysmStatBucket::Flat, CapCut));
		}
		Scene.System->SetStatInputs(MoveTemp(Lines));
	}

	/** A charge lasting until used, Brim's shape, granted by raising its event. */
	void GrantCharge(const FCapScene& Scene)
	{
		FCataclysmPoolAction Charge;
		Charge.Event = FName(TEXT("resource_full"));
		Charge.Percent = 0.0f;
		Charge.bNextHitCritical = true;
		Charge.TriggerKey = FName(TEXT("Test_CriticalCap:next_hit_critical:resource_full"));
		Scene.System->SetPoolActions({Charge});
		Scene.System->ActOnEvent(FName(TEXT("resource_full")));
	}

	float HealthOf(const AActor* Creature)
	{
		const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Creature);
		return Theirs ? Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** One blow of the player's at 100%, stating a critical strike chance of 0, with the delivery given; what it took. */
	float Blow(const FCapScene& Scene, FCataclysmHitDelivery Delivery = FCataclysmHitDelivery())
	{
		UCataclysmStrikeSkill* Swing = NewObject<UCataclysmStrikeSkill>(Scene.Player);
		Swing->SkillName = TEXT("Test Swing");
		Swing->SkillTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Strike"))));
		Delivery.CritChancePercent = 0.0f;
		Delivery.Skill = Swing;
		const float Before = HealthOf(Scene.Creature);
		UCataclysmSkillEffects::ApplyHit(Scene.Player, Scene.Creature, /*DamagePercent=*/100.0f, Swing->SkillTags,
										 Delivery);
		return Before - HealthOf(Scene.Creature);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCriticalCapNoughtTest,
	"Cataclysm.CriticalCap.AChargedHitUnderACapOfNoughtIsNotCriticalAndSpendsTheCharge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Under a cap of 0, with the roll pinned at 0 so that any chance above nothing would land: the charged blow takes what a
 * plain one takes, and the charge is gone after it. Until 2026-12-18 the charge made the blow certain, past the cap.
 */
bool FCataclysmCriticalCapNoughtTest::RunTest(const FString&)
{
	using namespace CataclysmCriticalCapTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll AnyChanceLands(0.0f);
	FCapScene Scene;
	if (!BuildCapScene(*this, World, Scene))
	{
		return false;
	}
	Wear(Scene, -100.0f);
	const float Plain = Blow(Scene);
	GrantCharge(Scene);
	if (!TestTrue(TEXT("set-up: a plain blow takes something"), Plain > 1.0f)
		|| !TestTrue(TEXT("set-up: the charge is held"), Scene.System->HoldsNextHitCritical()))
	{
		return false;
	}
	const float Charged = Blow(Scene);
	TestEqual(*FString::Printf(TEXT("the charged blow is not critical: %.2f against a plain %.2f"), Charged, Plain),
			  Charged, Plain, 0.01f);
	TestFalse(TEXT("and it spent the charge"), Scene.System->HoldsNextHitCritical());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCriticalCapThirtyTest,
	"Cataclysm.CriticalCap.AChargedHitUnderACapOfThirtyIsCriticalOnlyWhenItsRollIsUnderThirty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Under a cap of 30, the existing drawback's harsher end: a charged blow with the roll pinned at 25 is critical, and one
 * with the roll at 35 is not. Each spends its charge.
 */
bool FCataclysmCriticalCapThirtyTest::RunTest(const FString&)
{
	using namespace CataclysmCriticalCapTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCapScene Scene;
	if (!BuildCapScene(*this, World, Scene))
	{
		return false;
	}
	Wear(Scene, -70.0f);
	float Plain = 0.0f;
	{
		const CataclysmTestWorld::FScopedCritRoll Misses(100.0f);
		Plain = Blow(Scene);
	}
	if (!TestTrue(TEXT("set-up: a plain blow takes something"), Plain > 1.0f))
	{
		return false;
	}
	{
		const CataclysmTestWorld::FScopedCritRoll UnderTheCap(25.0f);
		GrantCharge(Scene);
		const float Charged = Blow(Scene);
		TestTrue(*FString::Printf(TEXT("a roll of 25 under a cap of 30 is critical: %.2f against a plain %.2f"), Charged,
								  Plain),
				 Charged > Plain * CriticalAbovePlain);
		TestFalse(TEXT("and it spent the charge"), Scene.System->HoldsNextHitCritical());
	}
	{
		const CataclysmTestWorld::FScopedCritRoll OverTheCap(35.0f);
		GrantCharge(Scene);
		const float Charged = Blow(Scene);
		TestEqual(*FString::Printf(TEXT("a roll of 35 under a cap of 30 is not critical: %.2f against a plain %.2f"),
								   Charged, Plain),
				  Charged, Plain, 0.01f);
		TestFalse(TEXT("and it spent the charge, though it was not critical"), Scene.System->HoldsNextHitCritical());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCriticalCapNoneTest,
	"Cataclysm.CriticalCap.AChargedHitWithNoCapIsStillCriticalAndSpendsTheCharge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE CONTROL: with no cap, and the roll pinned at 100 so that no chance lands, the charged blow is critical, as it was
 * before the rule, and spends the charge; the blow after it is plain.
 */
bool FCataclysmCriticalCapNoneTest::RunTest(const FString&)
{
	using namespace CataclysmCriticalCapTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NoChanceLands(100.0f);
	FCapScene Scene;
	if (!BuildCapScene(*this, World, Scene))
	{
		return false;
	}
	Wear(Scene, 0.0f);
	const float Plain = Blow(Scene);
	GrantCharge(Scene);
	if (!TestTrue(TEXT("set-up: a plain blow takes something"), Plain > 1.0f)
		|| !TestTrue(TEXT("set-up: the charge is held"), Scene.System->HoldsNextHitCritical()))
	{
		return false;
	}
	const float Charged = Blow(Scene);
	TestTrue(*FString::Printf(TEXT("the charged blow is critical: %.2f against a plain %.2f"), Charged, Plain),
			 Charged > Plain * CriticalAbovePlain);
	TestFalse(TEXT("and it spent the charge"), Scene.System->HoldsNextHitCritical());
	TestEqual(TEXT("the blow after it is plain"), Blow(Scene), Plain, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCriticalCapBrimTest,
	"Cataclysm.CriticalCap.BrimsDamageEndsWithItsChargeUnderACapOfNought",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Brim's 5% increased attack damage while a charge is held, under a cap of 0: attack damage reads 105 while the charge
 * is held, the charged blow is not critical, and after it attack damage reads 100 again because the blow spent the
 * charge. Had a blow that failed its roll kept the charge, Brim's charge, which lasts until used, would never be spent
 * under "You never deal critical strikes", and the 5% would hold for good.
 */
bool FCataclysmCriticalCapBrimTest::RunTest(const FString&)
{
	using namespace CataclysmCriticalCapTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll AnyChanceLands(0.0f);
	FCapScene Scene;
	if (!BuildCapScene(*this, World, Scene))
	{
		return false;
	}
	Wear(Scene, -100.0f, /*bBrimsDamage=*/true);
	const auto Attack = [&Scene]()
	{
		return Scene.System->StatForSkill(FName(TEXT("attack_damage")), FGameplayTagContainer(), 0.0f);
	};
	const float Plain = Blow(Scene);
	if (!TestTrue(TEXT("set-up: a plain blow takes something"), Plain > 1.0f)
		|| !TestEqual(TEXT("set-up: with no charge, attack damage 100"), Attack(), 100.0f, 0.001f))
	{
		return false;
	}
	GrantCharge(Scene);
	TestEqual(TEXT("while the charge is held, 105"), Attack(), 105.0f, 0.001f);
	const float Charged = Blow(Scene);
	TestTrue(*FString::Printf(TEXT("the charged blow is not critical: %.2f against a plain %.2f"), Charged, Plain),
			 Charged < Plain * CriticalAbovePlain);
	TestFalse(TEXT("the blow spent the charge"), Scene.System->HoldsNextHitCritical());
	TestEqual(TEXT("so Brim's 5% is gone: 100"), Attack(), 100.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCriticalCapEchoTest,
	"Cataclysm.CriticalCap.AnEchoOfACriticalHitStaysCriticalUnderACap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A blow certain by its own delivery, which is what the echo of a critical hit is (Flaying Lash's second crack, Shield
 * Bash's second strike), under a cap of 0 and with the roll pinned at 100: critical, because its hit already rolled under
 * the ceiling (ruled 2026-12-18). THE CONTROL: the same blow not marked certain is plain.
 */
bool FCataclysmCriticalCapEchoTest::RunTest(const FString&)
{
	using namespace CataclysmCriticalCapTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NoChanceLands(100.0f);
	FCapScene Scene;
	if (!BuildCapScene(*this, World, Scene))
	{
		return false;
	}
	Wear(Scene, -100.0f);
	const float Plain = Blow(Scene);
	if (!TestTrue(TEXT("set-up: a plain blow takes something"), Plain > 1.0f))
	{
		return false;
	}
	FCataclysmHitDelivery Echo;
	Echo.bCertainCritical = true;
	const float Certain = Blow(Scene, Echo);
	TestTrue(*FString::Printf(TEXT("the echo is critical under a cap of 0: %.2f against a plain %.2f"), Certain, Plain),
			 Certain > Plain * CriticalAbovePlain);
	TestFalse(TEXT("control: no charge was held, and none is"), Scene.System->HoldsNextHitCritical());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCriticalCapTickTest,
	"Cataclysm.CriticalCap.ATickLandingWhileAChargeIsHeldLeavesTheChargeInPlace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With no cap, so that play without a cap is what is guarded: while a charge is held, a poison tick of the player's
 * lands on the creature, and then a blow marked unable to critically strike lands (`bCannotCriticallyStrike`, the mark
 * `CataclysmMinion.cpp` gives a minion's blow). Both take health and the charge is still held. The next direct blow is
 * critical and spends it. Ruled 2026-12-18: only a blow able to crit spends a charge.
 */
bool FCataclysmCriticalCapTickTest::RunTest(const FString&)
{
	using namespace CataclysmCriticalCapTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NoChanceLands(100.0f);
	FCapScene Scene;
	if (!BuildCapScene(*this, World, Scene))
	{
		return false;
	}
	Wear(Scene, 0.0f);
	const float Plain = Blow(Scene);
	const FGameplayTag Poison =
		FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Poison")), /*ErrorIfNotFound=*/false);
	if (!TestTrue(TEXT("set-up: a plain blow takes something"), Plain > 1.0f)
		|| !TestTrue(TEXT("set-up: the poison tag exists"), Poison.IsValid()))
	{
		return false;
	}
	GrantCharge(Scene);
	if (!TestTrue(TEXT("set-up: the charge is held"), Scene.System->HoldsNextHitCritical()))
	{
		return false;
	}

	const float BeforeTicks = HealthOf(Scene.Creature);
	if (!TestTrue(TEXT("set-up: the poison is laid"),
			UCataclysmSkillEffects::ApplyDamageOverTime(Scene.Player, Scene.Creature, /*DamagePerTick=*/10.0f,
														/*DurationSeconds=*/10.0f, Poison,
														/*bScalesWithInstigator=*/false)))
	{
		return false;
	}
	RunClock(World, 1.5f);
	TestTrue(*FString::Printf(TEXT("set-up: a tick landed: %.2f taken"), BeforeTicks - HealthOf(Scene.Creature)),
			 HealthOf(Scene.Creature) < BeforeTicks);
	TestTrue(TEXT("the tick left the charge in place"), Scene.System->HoldsNextHitCritical());

	FCataclysmHitDelivery CannotCrit;
	CannotCrit.bCannotCriticallyStrike = true;
	TestTrue(TEXT("set-up: a blow that cannot crit takes something"), Blow(Scene, CannotCrit) > 1.0f);
	TestTrue(TEXT("and it left the charge in place"), Scene.System->HoldsNextHitCritical());

	const float Charged = Blow(Scene);
	TestTrue(*FString::Printf(TEXT("the next direct blow is critical: %.2f against a plain %.2f"), Charged, Plain),
			 Charged > Plain * CriticalAbovePlain);
	TestFalse(TEXT("and it spent the charge"), Scene.System->HoldsNextHitCritical());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCriticalCapMinionTest,
	"Cataclysm.CriticalCap.AMinionsBlowAloneLeavesAHeldChargeInPlace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With no cap, and no tick before it: while a charge is held, one blow marked unable to critically strike lands
 * (`bCannotCriticallyStrike`, the mark `CataclysmMinion.cpp` gives a minion's blow). It takes health and the charge is
 * still held; the next direct blow is critical and spends it. The tick test cannot show this half on its own: under a
 * break that lets either spend a charge, its tick spends the charge first (2026-12-18 window, P8).
 */
bool FCataclysmCriticalCapMinionTest::RunTest(const FString&)
{
	using namespace CataclysmCriticalCapTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NoChanceLands(100.0f);
	FCapScene Scene;
	if (!BuildCapScene(*this, World, Scene))
	{
		return false;
	}
	Wear(Scene, 0.0f);
	const float Plain = Blow(Scene);
	GrantCharge(Scene);
	if (!TestTrue(TEXT("set-up: a plain blow takes something"), Plain > 1.0f)
		|| !TestTrue(TEXT("set-up: the charge is held"), Scene.System->HoldsNextHitCritical()))
	{
		return false;
	}

	FCataclysmHitDelivery CannotCrit;
	CannotCrit.bCannotCriticallyStrike = true;
	const float Minions = Blow(Scene, CannotCrit);
	TestTrue(*FString::Printf(TEXT("set-up: the blow that cannot crit takes something: %.2f"), Minions), Minions > 1.0f);
	TestTrue(TEXT("the blow that cannot crit left the charge in place"), Scene.System->HoldsNextHitCritical());

	const float Charged = Blow(Scene);
	TestTrue(*FString::Printf(TEXT("the next direct blow is critical: %.2f against a plain %.2f"), Charged, Plain),
			 Charged > Plain * CriticalAbovePlain);
	TestFalse(TEXT("and it spent the charge"), Scene.System->HoldsNextHitCritical());
	return true;
}

#endif
