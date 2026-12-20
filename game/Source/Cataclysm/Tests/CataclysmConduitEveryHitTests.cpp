// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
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

#endif // WITH_AUTOMATION_TESTS
