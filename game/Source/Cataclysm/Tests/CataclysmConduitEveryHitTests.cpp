// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmLeech.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmShadowImages.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

#if WITH_AUTOMATION_TESTS

/**
 * CONDUIT REACHES EVERY HIT AND EVERY KILL. The project owner's rulings of 2026-12-20: "any on kill effects you have
 * should be triggered by conduit", and "what the player expects is what we should be building". A follower's blow that
 * Conduit credits to the wearer is the wearer's hit in full: its rows are matched by what the blow physically is, each
 * of its swings is an attack of its own, and a Master's Edge critical strike is reported as one.
 *
 * `tools/tests/test_conduit_reaches_every_hit_and_kill.py` holds the structural half: no raiser of a hit or kill event
 * casts its dealer to a minion.
 */
namespace CataclysmConduitEveryHitTest
{
	constexpr float M = 100.0f;

	/** The Necromancer army's pinned roll, which Master's Edge's critical strike reads. */
	struct FPinnedArmyRoll
	{
		explicit FPinnedArmyRoll(float Roll)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.NecromancerArmyRoll"));
			if (Variable)
			{
				Variable->Set(Roll, ECVF_SetByConsole);
			}
		}
		~FPinnedArmyRoll()
		{
			if (Variable)
			{
				Variable->Set(-1.0f, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
	};

	/** A player character on a player state, with a weapon, plenty of health and the critical strike it is given. */
	struct FWearer
	{
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;

		explicit FWearer(UWorld* World)
		{
			ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
			AbilitySystem = PlayerState ? PlayerState->GetCataclysmAbilitySystemComponent() : nullptr;
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (Character && PlayerState && AbilitySystem)
			{
				Character->SetPlayerState(PlayerState);
				Character->OnRep_PlayerState();
				AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
				AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
				AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			}
		}

		bool IsComplete() const { return Character && AbilitySystem; }

		int32 Count(FName Key) const { return AbilitySystem ? AbilitySystem->OwnStacksHeld(Key) : 0; }
	};

	/** Flat rows of these stats, as a keystone's would be recorded. */
	void HoldFlats(UCataclysmAbilitySystemComponent* System, const TMap<FName, float>& Flats)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FName, float>& Each : Flats)
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::PassiveKeystone;
			Flat.Value = Each.Value;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(Each.Key);
			Line.Base = 0.0f;
			Line.Modifiers.Add(Flat);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** A stack granted each time `Event` is heard with `Required` among its tags, so the stacks count the events. */
	FCataclysmPoolAction CountOn(const TCHAR* Event, FName Key, const FGameplayTag& Required = FGameplayTag())
	{
		FCataclysmPoolAction Grant;
		Grant.Event = FName(Event);
		Grant.StackKey = Key;
		Grant.StackSeconds = 60.0f;
		Grant.StackCap = 50;
		Grant.TriggerKey = Key;
		if (Required.IsValid())
		{
			Grant.RequiredTags.AddTag(Required);
		}
		return Grant;
	}

	/** A creature of the monsters' team with no armour and plenty of health, so a blow's health taken is its size. */
	ACataclysmEnemyCharacter* CreatureAt(UWorld* World, const FVector& At)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(At, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(1000000.0f);
			if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Made))
			{
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
			}
		}
		return Made;
	}

	float HealthOf(const AActor* Who)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConduitMastersEdgeCriticalTest,
	"Cataclysm.ConduitEveryHit.AMastersEdgeCriticalIsReportedOnceAndRaisesTheWearersCriticalStrike",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Master's Edge on an imp, at a share of 100 of a wearer with 50% chance and 200% multiplier, so the imp strikes at
 * 50% for 150 + 200 = 350%. Under Conduit, an imp's swing the army's pinned roll of 0 makes critical raises the
 * wearer's `critical_strike` once and takes 3.5 times what a swing the roll of 100 leaves plain takes: reported a
 * critical strike, and multiplied once, never again where it lands. CONTROL: the plain swing raises `hit_dealt` and no
 * `critical_strike`.
 *
 * WHY IT MATTERS WITHOUT CONDUIT TOO. Until 2026-12-20 the critical was priced into the blow and the blow reported as a
 * plain hit, so no on-critical effect heard it at all. Ruled by the coordinating session that day.
 */
bool FCataclysmConduitMastersEdgeCriticalTest::RunTest(const FString&)
{
	using namespace CataclysmConduitEveryHitTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWearer Wearer(World);
	ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(2 * M, 0, 0));
	if (!TestTrue(TEXT("set-up: the wearer and a creature"), Wearer.IsComplete() && Enemy))
	{
		return false;
	}
	Wearer.AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 50.0f);
	Wearer.AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritMultiplierAttribute(), 200.0f);
	HoldFlats(Wearer.AbilitySystem, {{FName(TEXT("minion_hits_count_as_yours")), 1.0f},
									 {FName(UCataclysmNecromancerArmy::CritShareOfYoursPercentStat), 100.0f}});
	const FName Hits(TEXT("Test:hits"));
	const FName Crits(TEXT("Test:crits"));
	Wearer.AbilitySystem->SetPoolActions({CountOn(TEXT("hit_dealt"), Hits), CountOn(TEXT("critical_strike"), Crits)});
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Wearer.Character, FVector(0, 2 * M, 0), 60.0f, false, TEXT("Imp"));
	if (!TestNotNull(TEXT("set-up: the wearer's imp"), Imp)
		|| !TestTrue(TEXT("set-up: its blows count as the wearer's"), ACataclysmMinion::HitsCountAsTheSummoners(Imp)))
	{
		return false;
	}
	float Chance = 0.0f;
	float Multiplier = 0.0f;
	UCataclysmNecromancerArmy::CriticalFiguresFor(Imp, Chance, Multiplier);
	TestEqual(TEXT("set-up: the imp strikes at 50%"), Chance, 50.0f, 0.001f);
	TestEqual(TEXT("set-up: for 350%"), Multiplier, 350.0f, 0.001f);

	float Before = HealthOf(Enemy);
	{
		FPinnedArmyRoll Plain(100.0f);
		Imp->AttackTarget(Enemy);
	}
	const float PlainTaken = Before - HealthOf(Enemy);
	TestEqual(TEXT("CONTROL: the plain swing raised the wearer's hit_dealt once"), Wearer.Count(Hits), 1);
	TestEqual(TEXT("CONTROL: and no critical_strike"), Wearer.Count(Crits), 0);
	if (!TestTrue(*FString::Printf(TEXT("set-up: the plain swing takes health: %.2f"), PlainTaken), PlainTaken > 1.0f))
	{
		return false;
	}

	Before = HealthOf(Enemy);
	{
		FPinnedArmyRoll Critical(0.0f);
		Imp->AttackTarget(Enemy);
	}
	const float CriticalTaken = Before - HealthOf(Enemy);
	AddInfo(FString::Printf(TEXT("MASTER'S EDGE UNDER CONDUIT: plain %.2f, critical %.2f, ratio %.3f"), PlainTaken,
							CriticalTaken, CriticalTaken / PlainTaken));
	TestEqual(TEXT("the critical swing raised the wearer's critical_strike once"), Wearer.Count(Crits), 1);
	TestEqual(TEXT("and hit_dealt once more"), Wearer.Count(Hits), 2);
	TestEqual(TEXT("and took 3.5 times the plain swing: multiplied once, where it was priced"),
			  CriticalTaken / PlainTaken, 3.5f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConduitFollowerTagsTest,
	"Cataclysm.ConduitEveryHit.AFollowersBlowIsMatchedByWhatItPhysicallyIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmCombatEvents::FollowerBlowTags`, ruled by the coordinating session 2026-12-20: an imp's swing is melee,
 * a bolt turret's bolt ranged, an area blow AOE whoever dealt it, a blow saying it is ranged ranged, and a spike trap's
 * spikes nothing. And at the wearer's rows: under Conduit an imp's swing raises a `hit_dealt` row requiring
 * `Type.Melee` and not one requiring `Type.Ranged`. CONTROL: without Conduit it raises neither, being the imp's own.
 */
bool FCataclysmConduitFollowerTagsTest::RunTest(const FString&)
{
	using namespace CataclysmConduitEveryHitTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	const FGameplayTag Melee = UCataclysmDamageCalculation::MeleeTag();
	const FGameplayTag Ranged = UCataclysmDamageCalculation::RangedTag();
	const FGameplayTag Area = UCataclysmDamageCalculation::AreaDamageTag();
	const auto Run = [&](bool bConduit, int32& MeleeHeard, int32& RangedHeard) -> bool
	{
		MeleeHeard = -1;
		RangedHeard = -1;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FWearer Wearer(World);
		ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(2 * M, 0, 0));
		if (!TestTrue(TEXT("set-up: the wearer and a creature"), Wearer.IsComplete() && Enemy))
		{
			return false;
		}
		HoldFlats(Wearer.AbilitySystem, {{FName(TEXT("minion_hits_count_as_yours")), bConduit ? 1.0f : 0.0f}});
		const FName MeleeKey(TEXT("Test:melee"));
		const FName RangedKey(TEXT("Test:ranged"));
		Wearer.AbilitySystem->SetPoolActions(
			{CountOn(TEXT("hit_dealt"), MeleeKey, Melee), CountOn(TEXT("hit_dealt"), RangedKey, Ranged)});
		ACataclysmMinion* Imp =
			ACataclysmMinion::Spawn(Wearer.Character, FVector(0, 2 * M, 0), 60.0f, false, TEXT("Imp"));
		ACataclysmMinion* Turret =
			ACataclysmMinion::Spawn(Wearer.Character, FVector(0, -2 * M, 0), 60.0f, false, TEXT("BoltTurret"));
		ACataclysmMinion* Spikes =
			ACataclysmMinion::Spawn(Wearer.Character, FVector(-2 * M, 0, 0), 60.0f, false, TEXT("SpikeTrap"));
		if (!TestTrue(TEXT("set-up: an imp, a bolt turret and a spike trap"), Imp && Turret && Spikes))
		{
			return false;
		}
		if (bConduit)
		{
			const FGameplayTagContainer ImpTags = UCataclysmCombatEvents::FollowerBlowTags(Imp, false, false, false);
			TestTrue(TEXT("an imp's swing is melee"), ImpTags.HasTagExact(Melee) && ImpTags.Num() == 1);
			const FGameplayTagContainer TurretTags =
				UCataclysmCombatEvents::FollowerBlowTags(Turret, false, false, false);
			TestTrue(TEXT("a bolt turret's bolt is ranged"), TurretTags.HasTagExact(Ranged) && TurretTags.Num() == 1);
			const FGameplayTagContainer AreaTags = UCataclysmCombatEvents::FollowerBlowTags(Imp, true, false, false);
			TestTrue(TEXT("an area blow is AOE, whoever dealt it"), AreaTags.HasTagExact(Area) && AreaTags.Num() == 1);
			const FGameplayTagContainer SaidTags = UCataclysmCombatEvents::FollowerBlowTags(Spikes, false, false, true);
			TestTrue(TEXT("a blow that says it is ranged is ranged"), SaidTags.HasTagExact(Ranged));
			TestEqual(TEXT("a spike trap's spikes are neither"),
					  UCataclysmCombatEvents::FollowerBlowTags(Spikes, false, false, false).Num(), 0);
		}
		Imp->AttackTarget(Enemy);
		MeleeHeard = Wearer.Count(MeleeKey);
		RangedHeard = Wearer.Count(RangedKey);
		return true;
	};

	int32 MeleeHeard = 0;
	int32 RangedHeard = 0;
	if (Run(/*bConduit=*/true, MeleeHeard, RangedHeard))
	{
		TestEqual(TEXT("under Conduit an imp's swing raises the wearer's melee hit_dealt row"), MeleeHeard, 1);
		TestEqual(TEXT("and not the ranged one"), RangedHeard, 0);
	}
	if (Run(/*bConduit=*/false, MeleeHeard, RangedHeard))
	{
		TestEqual(TEXT("CONTROL: without Conduit it raises neither"), MeleeHeard + RangedHeard, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConduitFirstHitOfAnAttackTest,
	"Cataclysm.ConduitEveryHit.EachSwingOfAMinionIsAnAttackOfItsOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `first_hit_of_an_attack` under Conduit, ruled by the coordinating session 2026-12-20: each of an imp's swings is an
 * attack, so two swings raise the wearer's row twice, and neither uses up the wearer's own attack, whose first hit is
 * still pending after them. CONTROL: without Conduit the swings raise nothing.
 */
bool FCataclysmConduitFirstHitOfAnAttackTest::RunTest(const FString&)
{
	using namespace CataclysmConduitEveryHitTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	const auto Run = [&](bool bConduit, int32& Heard, bool& bWearersStillPending) -> bool
	{
		Heard = -1;
		bWearersStillPending = false;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FWearer Wearer(World);
		ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(2 * M, 0, 0));
		ACataclysmMinion* Imp = Wearer.IsComplete()
			? ACataclysmMinion::Spawn(Wearer.Character, FVector(0, 2 * M, 0), 60.0f, false, TEXT("Imp"))
			: nullptr;
		if (!TestTrue(TEXT("set-up: the wearer, a creature and an imp"), Wearer.IsComplete() && Enemy && Imp))
		{
			return false;
		}
		HoldFlats(Wearer.AbilitySystem, {{FName(TEXT("minion_hits_count_as_yours")), bConduit ? 1.0f : 0.0f}});
		const FName Key(TEXT("Test:first"));
		Wearer.AbilitySystem->SetPoolActions({CountOn(TEXT("first_hit_of_an_attack"), Key)});
		Wearer.AbilitySystem->SetAttacksFirstHitPending(true);
		Imp->AttackTarget(Enemy);
		Imp->AttackTarget(Enemy);
		Heard = Wearer.Count(Key);
		bWearersStillPending = Wearer.AbilitySystem->TakeAttacksFirstHit();
		return true;
	};

	int32 Heard = 0;
	bool bPending = false;
	if (Run(/*bConduit=*/true, Heard, bPending))
	{
		TestEqual(TEXT("under Conduit each of the imp's two swings is an attack's first hit"), Heard, 2);
		TestTrue(TEXT("and neither used up the wearer's own attack"), bPending);
	}
	if (Run(/*bConduit=*/false, Heard, bPending))
	{
		TestEqual(TEXT("CONTROL: without Conduit the swings raise nothing of the wearer's"), Heard, 0);
		TestTrue(TEXT("CONTROL: and the wearer's attack is still its own"), bPending);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConduitStrikeAgainTest,
	"Cataclysm.ConduitEveryHit.UnderConduitAMinionsBlowStrikesAgainAsTheWearersDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `hits_strike_again` (Flurry of the Dead, Final Cut's third option) under Conduit, ruled by the coordinating session
 * 2026-12-20: an imp's swing is struck again, whole, as many times as the wearer's rows say, so one swing with the row
 * at 1 takes twice what it takes with the row at 0. CONTROL: without Conduit the row does nothing for the imp.
 */
bool FCataclysmConduitStrikeAgainTest::RunTest(const FString&)
{
	using namespace CataclysmConduitEveryHitTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	const auto Taken = [&](bool bConduit, float Again) -> float
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return -1.0f;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FWearer Wearer(World);
		ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(2 * M, 0, 0));
		ACataclysmMinion* Imp = Wearer.IsComplete()
			? ACataclysmMinion::Spawn(Wearer.Character, FVector(0, 2 * M, 0), 60.0f, false, TEXT("Imp"))
			: nullptr;
		if (!TestTrue(TEXT("set-up: the wearer, a creature and an imp"), Wearer.IsComplete() && Enemy && Imp))
		{
			return -1.0f;
		}
		HoldFlats(Wearer.AbilitySystem, {{FName(TEXT("minion_hits_count_as_yours")), bConduit ? 1.0f : 0.0f},
										 {FName(UCataclysmShadowImages::ExtraStrikesStat), Again}});
		const float Before = HealthOf(Enemy);
		Imp->AttackTarget(Enemy);
		return Before - HealthOf(Enemy);
	};

	const float Once = Taken(/*bConduit=*/true, 0.0f);
	const float Twice = Taken(/*bConduit=*/true, 1.0f);
	const float NotYours = Taken(/*bConduit=*/false, 1.0f);
	AddInfo(FString::Printf(TEXT("STRIKE AGAIN: row 0 %.2f, row 1 %.2f, row 1 without Conduit %.2f"), Once, Twice,
							NotYours));
	if (!TestTrue(TEXT("set-up: the plain swing takes health"), Once > 1.0f))
	{
		return false;
	}
	TestEqual(TEXT("under Conduit, with the row at 1, the swing is struck again: twice the health"), Twice / Once, 2.0f,
			  0.01f);
	TestEqual(TEXT("CONTROL: without Conduit the wearer's row does nothing for the imp"), NotYours / Once, 1.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConduitTakenEnemyTest,
	"Cataclysm.ConduitEveryHit.UnderConduitATakenEnemysHitCallsTheCrowsChainsAndStrikesAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The three on-hit effects a summoned minion's blow sets off under Conduit, for AN ENEMY THE WEARER HAS TAKEN: ruled by
 * the coordinating session 2026-12-21; until then a taken enemy's hits did none of them. The taken creature swings its
 * own swing at one enemy; another stands 3 m from that one.
 *
 * - STRIKES AGAIN (`hits_strike_again` at 1, Flurry of the Dead's stat): the enemy struck loses twice one swing.
 * - CHAINS (Unchained Fury's row, 4 m, read by a running buff of the wearer's): the other enemy loses half a swing, and
 *   with the extra strike as well still half of one, because an extra strike chains nothing.
 * - CALLS THE CROWS (a running buff stating `StrikesOnCritical`, Carrion Crows', at 40%): a swing that critically strikes
 *   sends one strike of the wearer's at the enemy struck, worth what a 40% blow of the wearer's takes from an enemy far
 *   away, and a plain swing none.
 * CONTROL: without Conduit the same swings take one swing from the enemy struck, nothing from the other, and send nothing.
 */
bool FCataclysmConduitTakenEnemyTest::RunTest(const FString&)
{
	using namespace CataclysmConduitEveryHitTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	struct FSeen
	{
		float Struck = -1.0f;
		float Other = -1.0f;
		int32 Crows = -1;
		int32 Chained = -1;
		/** What a 40% blow of the wearer's takes from an enemy 50 m away, dealt after the swing. */
		float Forty = -1.0f;
	};
	const auto Swing = [&](const TCHAR* What, bool bConduit, float Again, bool bBuff, bool bCritical) -> FSeen
	{
		FSeen Seen;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return Seen;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		// PINNED ONCE THE WORLD IS MADE, because making one pins the roll at never. At 50 a chance of 100 always critically
		// strikes and the buff's own ordinary chance never does.
		const CataclysmTestWorld::FScopedCritRoll Roll(50.0f);
		FWearer Wearer(World);
		ACataclysmEnemyCharacter* Taken = CreatureAt(World, FVector(0, 2 * M, 0));
		ACataclysmEnemyCharacter* Struck = CreatureAt(World, FVector(2 * M, 2 * M, 0));
		ACataclysmEnemyCharacter* Other = CreatureAt(World, FVector(2 * M, 5 * M, 0));
		ACataclysmEnemyCharacter* Far = CreatureAt(World, FVector(0, -50 * M, 0));
		UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Taken);
		if (!TestTrue(TEXT("set-up: the wearer and four creatures"), Wearer.IsComplete() && Its && Struck && Other && Far)
			|| !TestTrue(TEXT("set-up: the wearer takes one"), UCataclysmCommand::Subjugate(Wearer.Character, Taken)))
		{
			return Seen;
		}
		Taken->SetAttackDamage(100.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), bCritical ? 100.0f : 0.0f);
		HoldFlats(Wearer.AbilitySystem, {{FName(TEXT("minion_hits_count_as_yours")), bConduit ? 1.0f : 0.0f},
										 {FName(UCataclysmShadowImages::ExtraStrikesStat), Again},
										 {FName(UCataclysmSelfBuffSkill::BuffMeleeHitsChainMetresStat), 4.0f}});
		TestEqual(TEXT("set-up: whether its blows count as the wearer's"),
				  UCataclysmCommand::BlowsCountAsTheCommanders(Taken), bConduit);

		UCataclysmSelfBuffSkill* Buff = nullptr;
		if (bBuff)
		{
			const FGameplayAbilitySpecHandle Handle = Wearer.AbilitySystem->GiveAbilityInSlot(
				UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support, /*Level=*/1, Wearer.Character);
			FGameplayAbilitySpec* Spec =
				Handle.IsValid() ? Wearer.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			Buff = Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (!TestNotNull(TEXT("set-up: a buff is granted"), Buff))
			{
				return Seen;
			}
			Buff->SkillName = TEXT("Crows and a chain");
			Buff->Params = UCataclysmSkillShapes::ParseParams(TEXT("Duration=8; Radius=10; StrikesOnCritical=1"));
			Buff->DamagePercentOverride = 40.0f;
			if (!TestTrue(TEXT("set-up: and goes up"),
						  Wearer.AbilitySystem->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false)
							  && Buff->IsActive()))
			{
				return Seen;
			}
		}

		const float StruckBefore = HealthOf(Struck);
		const float OtherBefore = HealthOf(Other);
		Taken->AttackTarget(Struck);
		Seen.Struck = StruckBefore - HealthOf(Struck);
		Seen.Other = OtherBefore - HealthOf(Other);
		Seen.Crows = Buff ? Buff->CrowsSent : 0;
		Seen.Chained = Buff ? Buff->HitsChained : 0;
		const float FarBefore = HealthOf(Far);
		UCataclysmSkillEffects::ApplyHit(Wearer.Character, Far, 40.0f, FGameplayTagContainer(), FCataclysmHitDelivery());
		Seen.Forty = FarBefore - HealthOf(Far);
		AddInfo(FString::Printf(TEXT("A TAKEN ENEMY'S SWING, %s, Conduit %d: struck lost %.2f, other %.2f, crows %d, "
									 "chained %d; a 40%% blow of the wearer's %.2f"),
								What, bConduit ? 1 : 0, Seen.Struck, Seen.Other, Seen.Crows, Seen.Chained, Seen.Forty));
		return Seen;
	};

	const float One = Swing(TEXT("plain"), true, 0.0f, false, false).Struck;
	if (!TestTrue(TEXT("set-up: the plain swing takes health"), One > 1.0f))
	{
		return false;
	}
	const FSeen Again = Swing(TEXT("the row at 1"), true, 1.0f, false, false);
	TestEqual(TEXT("STRUCK AGAIN: twice one swing"), Again.Struck / One, 2.0f, 0.01f);
	TestEqual(TEXT("and with no buff running nothing chains"), Again.Other, 0.0f);

	const FSeen Chain = Swing(TEXT("the chain"), true, 0.0f, true, false);
	TestEqual(TEXT("CHAINED ONCE"), Chain.Chained, 1);
	TestEqual(TEXT("for half a swing, on the enemy 3 m from the one struck"), Chain.Other / One, 0.5f, 0.01f);
	TestEqual(TEXT("a plain swing calls no crow"), Chain.Crows, 0);

	const FSeen Both = Swing(TEXT("the row at 1 and the chain"), true, 1.0f, true, false);
	TestEqual(TEXT("with both the enemy struck loses two swings"), Both.Struck / One, 2.0f, 0.01f);
	TestEqual(TEXT("and the other half of one: AN EXTRA STRIKE CHAINS NOTHING"), Both.Other / One, 0.5f, 0.01f);

	const FSeen NoConduit = Swing(TEXT("everything, a critical strike"), false, 1.0f, true, true);
	TestTrue(TEXT("CONTROL: without Conduit the critical swing takes more than a plain one"), NoConduit.Struck > One * 1.1f);
	TestEqual(TEXT("CONTROL: nothing chains"), NoConduit.Other, 0.0f);
	TestEqual(TEXT("CONTROL: and no crow is called"), NoConduit.Crows, 0);

	const FSeen Crows = Swing(TEXT("a critical strike"), true, 0.0f, true, true);
	TestEqual(TEXT("A CRITICAL STRIKE CALLS ONE CROW"), Crows.Crows, 1);
	TestTrue(TEXT("set-up: a 40% blow of the wearer's takes health"), Crows.Forty > 1.0f);
	TestEqual(TEXT("which strikes the enemy struck for what a 40% blow of the wearer's takes"),
			  Crows.Struck - NoConduit.Struck, Crows.Forty, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConduitLeechTest,
	"Cataclysm.ConduitEveryHit.UnderConduitTheWearersLeechHealsTheMinionAndNeverTheWearer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The project owner's ruling of 2026-12-20: "Leech is also an on hit effect, but it shouldn't heal you, it should heal
 * your minions." A wearer holding 10% life, energy shield and mana leech, under Conduit: the imp's swing pays the imp
 * one health payment and one energy shield payment of 10% of what it took (the imp is given an energy shield), nothing
 * for mana, and the wearer is paid nothing. CONTROL: without Conduit the imp is paid nothing from the wearer's leech.
 */
bool FCataclysmConduitLeechTest::RunTest(const FString&)
{
	using namespace CataclysmConduitEveryHitTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	const auto Run = [&](bool bConduit)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FWearer Wearer(World);
		ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(2 * M, 0, 0));
		ACataclysmMinion* Imp = Wearer.IsComplete()
			? ACataclysmMinion::Spawn(Wearer.Character, FVector(0, 2 * M, 0), 60.0f, false, TEXT("Imp"))
			: nullptr;
		UCataclysmAbilitySystemComponent* ImpSystem =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Imp));
		if (!TestTrue(TEXT("set-up: the wearer, a creature and an imp"), Wearer.IsComplete() && Enemy && ImpSystem))
		{
			return;
		}
		ImpSystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), 100.0f);
		HoldFlats(Wearer.AbilitySystem, {{FName(TEXT("minion_hits_count_as_yours")), bConduit ? 1.0f : 0.0f},
										 {FName(TEXT("life_leech")), 10.0f},
										 {FName(TEXT("energy_shield_leech")), 10.0f},
										 {FName(TEXT("mana_leech")), 10.0f}});
		const float Before = HealthOf(Enemy);
		Imp->AttackTarget(Enemy);
		const float Took = Before - HealthOf(Enemy);
		const TArray<FCataclysmLeechPayment>& Paid = ImpSystem->GetLeechPayments();
		const FCataclysmLeechPayment* Health =
			Paid.FindByPredicate([](const FCataclysmLeechPayment& P) { return P.Pool == ECataclysmLeechPool::Health; });
		const FCataclysmLeechPayment* Shield = Paid.FindByPredicate(
			[](const FCataclysmLeechPayment& P) { return P.Pool == ECataclysmLeechPool::EnergyShield; });
		const FCataclysmLeechPayment* Mana =
			Paid.FindByPredicate([](const FCataclysmLeechPayment& P) { return P.Pool == ECataclysmLeechPool::Mana; });
		AddInfo(FString::Printf(TEXT("LEECH (Conduit %d): took %.2f; imp paid %d, health %.2f, shield %.2f; wearer paid %d"),
								bConduit, Took, Paid.Num(), Health ? Health->Remaining : -1.0f,
								Shield ? Shield->Remaining : -1.0f, Wearer.AbilitySystem->GetLeechPayments().Num()));
		TestTrue(TEXT("set-up: the swing takes health"), Took > 1.0f);
		TestEqual(TEXT("the wearer is never paid by its imp's blow"), Wearer.AbilitySystem->GetLeechPayments().Num(), 0);
		TestNull(TEXT("and the imp is paid no mana"), Mana);
		if (!bConduit)
		{
			TestEqual(TEXT("CONTROL: without Conduit the imp is paid nothing from the wearer's leech"), Paid.Num(), 0);
			return;
		}
		if (TestNotNull(TEXT("under Conduit the imp is paid the wearer's life leech"), Health))
		{
			TestEqual(TEXT("10% of what the swing took"), Health->Remaining, Took * 0.1f, 0.01f);
		}
		if (TestNotNull(TEXT("and the wearer's energy shield leech into its own energy shield"), Shield))
		{
			TestEqual(TEXT("10% of what the swing took"), Shield->Remaining, Took * 0.1f, 0.01f);
		}
	};
	Run(/*bConduit=*/true);
	Run(/*bConduit=*/false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConduitChainedHalfTest,
	"Cataclysm.ConduitEveryHit.TheChainedHalfOfAFollowersHitIsABlowOfItsOwnAndHealsItAndTheWearersOwnKeepsAll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The half of a follower's melee hit that Unchained Fury carries to a second enemy does what the follower's own blow does,
 * ruled by the coordinating session 2026-12-21; and its leech heals the follower, by the project owner's ruling of
 * 2026-12-20: "Leech is also an on hit effect, but it shouldn't heal you, it should heal your minions."
 *
 * The wearer always critically strikes, for twice the damage, ignores all armour, leeches 10% as life and holds the weapon
 * a player starts with, a Greataxe, which deals 10% more to health. The enemy struck has no armour. The second enemy, 3 m
 * from it, has 800, which takes half of a hit at tier 1.
 *
 * - AN IMP'S SWING AND A TAKEN ENEMY'S: the second enemy loses half of the half, so no critical strike, no penetration and
 *   no weapon bonus reached it. The follower is paid a tenth of what its half took, beside a tenth for its own swing. The
 *   wearer is paid nothing.
 * - CONTROL, THE WEARER'S OWN PUNCH: the second enemy loses 2.2 times the half: twice for the critical strike, a tenth more
 *   for the weapon, and all of it past the armour. The wearer is paid a tenth of it.
 */
bool FCataclysmConduitChainedHalfTest::RunTest(const FString&)
{
	using namespace CataclysmConduitEveryHitTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	enum class EStriker { Imp, TakenEnemy, Wearer };
	for (const EStriker By : {EStriker::Imp, EStriker::TakenEnemy, EStriker::Wearer})
	{
		const TCHAR* const Who = By == EStriker::Imp ? TEXT("AN IMP'S SWING")
			: By == EStriker::TakenEnemy ? TEXT("A TAKEN ENEMY'S SWING") : TEXT("CONTROL, THE WEARER'S OWN PUNCH");
		const auto Say = [Who](const TCHAR* What) { return FString::Printf(TEXT("%s: %s"), Who, What); };
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		// PINNED ONCE THE WORLD IS MADE, because making one pins the roll at never. A chance of 100 always strikes critically.
		const CataclysmTestWorld::FScopedCritRoll Roll(50.0f);
		FWearer Wearer(World);
		ACataclysmEnemyCharacter* Struck = CreatureAt(World, FVector(2 * M, 2 * M, 0));
		ACataclysmEnemyCharacter* Second = CreatureAt(World, FVector(2 * M, 5 * M, 0));
		if (!TestTrue(Say(TEXT("set-up: the wearer and two enemies")), Wearer.IsComplete() && Struck && Second))
		{
			return false;
		}
		// TEN THOUSAND, NOT THE MILLION OF THE OTHER TESTS: a float near a million moves in steps of a sixteenth.
		Second->SetHealth(10000.0f);
		UCataclysmTargeting::AbilitySystemOf(Second)->SetNumericAttributeBase(
			UCataclysmCombatAttributeSet::GetArmorAttribute(), 800.0f);
		Wearer.AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 100.0f);
		Wearer.AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritMultiplierAttribute(), 200.0f);
		Wearer.AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorPenetrationAttribute(),
													  100.0f);
		HoldFlats(Wearer.AbilitySystem, {{FName(TEXT("minion_hits_count_as_yours")), 1.0f},
										 {FName(TEXT("life_leech")), 10.0f},
										 {FName(UCataclysmSelfBuffSkill::BuffMeleeHitsChainMetresStat), 4.0f}});

		AActor* Follower = nullptr;
		if (By == EStriker::Imp)
		{
			Follower = ACataclysmMinion::Spawn(Wearer.Character, FVector(0, 2 * M, 0), 60.0f, false, TEXT("Imp"));
		}
		else if (By == EStriker::TakenEnemy)
		{
			ACataclysmEnemyCharacter* Taken = CreatureAt(World, FVector(0, 2 * M, 0));
			if (Taken && UCataclysmCommand::Subjugate(Wearer.Character, Taken))
			{
				Taken->SetAttackDamage(100.0f);
				UCataclysmTargeting::AbilitySystemOf(Taken)->SetNumericAttributeBase(
					UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
				Follower = Taken;
			}
		}
		const FGameplayAbilitySpecHandle Handle = Wearer.AbilitySystem->GiveAbilityInSlot(
			UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support, /*Level=*/1, Wearer.Character);
		FGameplayAbilitySpec* Spec =
			Handle.IsValid() ? Wearer.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSelfBuffSkill* Buff = Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!TestTrue(Say(TEXT("set-up: whoever strikes stands, and a buff is granted")),
					  Buff && (Follower != nullptr) == (By != EStriker::Wearer)))
		{
			return false;
		}
		Buff->SkillName = TEXT("A chain");
		Buff->Params = UCataclysmSkillShapes::ParseParams(TEXT("Duration=8; Radius=10"));
		if (!TestTrue(Say(TEXT("set-up: and goes up")),
					  Wearer.AbilitySystem->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false)
						  && Buff->IsActive()))
		{
			return false;
		}

		const float SecondBefore = HealthOf(Second);
		if (By == EStriker::Wearer)
		{
			const FGameplayTag Melee = UCataclysmDamageCalculation::MeleeTag();
			FCataclysmHitDelivery Punch;
			Punch.bIsMelee = true;
			UCataclysmSkillEffects::ApplyHit(Wearer.Character, Struck, 100.0f, FGameplayTagContainer(Melee), Punch);
		}
		else if (By == EStriker::Imp)
		{
			Cast<ACataclysmMinion>(Follower)->AttackTarget(Struck);
		}
		else
		{
			Cast<ACataclysmEnemyCharacter>(Follower)->AttackTarget(Struck);
		}

		const float Half = Buff->LastChainedAmount;
		const float Took = SecondBefore - HealthOf(Second);
		// EACH HEALTH PAYMENT WHOSE FIGURE IS A TENTH OF WHAT THE HALF TOOK. No clock runs, so nothing is paid out yet.
		const auto TenthsPaid = [Took](const AActor* To)
		{
			const UCataclysmAbilitySystemComponent* Paid =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(To));
			int32 Found = 0;
			for (const FCataclysmLeechPayment& Each : Paid ? Paid->GetLeechPayments() : TArray<FCataclysmLeechPayment>())
			{
				Found += Each.Pool == ECataclysmLeechPool::Health
					&& FMath::IsNearlyEqual(Each.Remaining, Took * 0.1f, 0.01f) ? 1 : 0;
			}
			return Found;
		};
		AddInfo(FString::Printf(TEXT("%s: chained %d, half %.2f, the second enemy lost %.2f; the wearer has %d payments"),
								Who, Buff->HitsChained, Half, Took, Wearer.AbilitySystem->GetLeechPayments().Num()));
		if (!TestEqual(Say(TEXT("set-up: the hit chained once")), Buff->HitsChained, 1)
			|| !TestTrue(Say(TEXT("set-up: for a figure above nought")), Half > 1.0f))
		{
			continue;
		}
		if (By == EStriker::Wearer)
		{
			TestEqual(Say(TEXT("the half is a critical strike with the weapon's tenth, and the armour takes none")),
					  Took / Half, 2.2f, 0.01f);
			TestEqual(Say(TEXT("and it pays the wearer a tenth of what it took")), TenthsPaid(Wearer.Character), 1);
			continue;
		}
		TestEqual(Say(TEXT("the armour takes half of the half, and nothing of the wearer's is added")), Took / Half, 0.5f,
				  0.01f);
		TestEqual(Say(TEXT("it pays the follower a tenth of what it took")), TenthsPaid(Follower), 1);
		TestEqual(Say(TEXT("and the wearer nothing")), Wearer.AbilitySystem->GetLeechPayments().Num(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConduitKillRowTest,
	"Cataclysm.ConduitEveryHit.UnderConduitAMinionsKillRaisesTheWearersKillRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Any on kill effects you have should be triggered by conduit" (the project owner, 2026-12-20). An imp's swing kills a
 * creature at 1 health: under Conduit the wearer's `kill` row, which Final Cut's first option is, is heard once.
 * CONTROL: without Conduit it is not heard.
 */
bool FCataclysmConduitKillRowTest::RunTest(const FString&)
{
	using namespace CataclysmConduitEveryHitTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	const auto Heard = [&](bool bConduit) -> int32
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return -1;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FWearer Wearer(World);
		ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(2 * M, 0, 0));
		ACataclysmMinion* Imp = Wearer.IsComplete()
			? ACataclysmMinion::Spawn(Wearer.Character, FVector(0, 2 * M, 0), 60.0f, false, TEXT("Imp"))
			: nullptr;
		if (!TestTrue(TEXT("set-up: the wearer, a creature and an imp"), Wearer.IsComplete() && Enemy && Imp))
		{
			return -1;
		}
		Enemy->SetHealth(1.0f);
		HoldFlats(Wearer.AbilitySystem, {{FName(TEXT("minion_hits_count_as_yours")), bConduit ? 1.0f : 0.0f}});
		const FName Key(TEXT("Test:kills"));
		Wearer.AbilitySystem->SetPoolActions({CountOn(TEXT("kill"), Key)});
		Imp->AttackTarget(Enemy);
		TestTrue(TEXT("set-up: the swing killed the creature"), UCataclysmSkillEffects::IsDead(Enemy));
		return Wearer.Count(Key);
	};
	TestEqual(TEXT("under Conduit the imp's kill raises the wearer's kill row once"), Heard(/*bConduit=*/true), 1);
	TestEqual(TEXT("CONTROL: without Conduit it is not heard"), Heard(/*bConduit=*/false), 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
