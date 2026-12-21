// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"

/**
 * The Soul Collector tree's slice 4 (2026-12-20): Tolling Count and Last Breath, from the owner's file of 2026-12-19.
 * Generous Count's percent is `Cataclysm.FervourThreshold.GenerousCountReachesEachThresholdSooner`.
 *
 * - TOLLING COUNT: "Every second while you have reached a Fervour threshold, you send a spirit to attack the nearest
 *   enemy for 30% of your weapon damage. This happens for each unique threshold." Each threshold reached keeps its own
 *   clock (`UCataclysmAbilitySystemComponent::SendFervourThresholdSpirits`), and a spirit strikes the nearest living
 *   enemy within 10 metres.
 * - LAST BREATH: "Each kill restores 0.5% of your current health per point." A share of the health held at the kill,
 *   in `UCataclysmFervour::RestoreHealthOnKillAtNoCost`, beside the Ravager's Long Hold.
 *
 * THE SPIRIT TESTS WEAR THE REAL ROW and pass once the slice's rows are in the workbook and the DataTable assets are
 * rebuilt. They do not wear the starting node, whose decay after a kill could take a threshold away mid-test.
 */

namespace CataclysmThresholdsAndKillsTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;
	using CataclysmTestWorld::RunClock;

	constexpr float Metre = 100.0f;
	constexpr float Allowance = 0.01f;

	/**
	 * A possessed Death player with a Dagger, level 30, wearing these nodes by their real rows and `PointsBesides` more
	 * passive points that grant nothing, which open the Fervour thresholds; no starting node. A Fervour bar of 150 and
	 * health of 10,000. Its regeneration step runs on the test clock.
	 */
	struct FTollingPlayer
	{
		FTollingPlayer(UWorld* World, const TArray<TPair<const TCHAR*, int32>>& Nodes, int32 PointsBesides)
		{
			ACataclysmPlayerState* SpawnedState = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!SpawnedState || !Controller || !Character)
			{
				return;
			}
			// DEATH CHOSEN BEFORE POSSESSION, so the starting weapon is given carrying Death and the Soul Collector's
			// tree is reached, as `Cataclysm.SoulCollectorRework.` builds its player.
			SpawnedState->SetCreationChoice(FName(TEXT("Dagger")), FName(TEXT("Death")));
			Controller->SetPlayerState(SpawnedState);
			Controller->Possess(Character);
			ACataclysmPlayerState* State = Character->GetPlayerState<ACataclysmPlayerState>();
			UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
			System = State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
			if (!State || !Equipment || !System)
			{
				System = nullptr;
				return;
			}
			State->SetLevelAndExperience(30, 0);
			FCataclysmPassiveAllocation Allocation;
			for (const TPair<const TCHAR*, int32>& Node : Nodes)
			{
				Allocation.Add(FName(Node.Key), Node.Value);
			}
			Allocation.Add(FName(TEXT("Test_PointsSpentAndNothingElse")), PointsBesides);
			State->SetPassiveAllocation(Allocation, TArray<FName>());
			Equipment->RefreshAttributes(System);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
		}

		bool IsReady() const { return System != nullptr; }

		void SetFervour(float Value) const
		{
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Value);
		}

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A hostile creature at `Where` with health of 100,000 and nothing that turns a blow aside. */
	ACataclysmEnemyCharacter* Creature(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (!Made)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(100000.0f);
		Made->SetArmour(0.0f);
		if (UAbilitySystemComponent* Its = Made->GetAbilitySystemComponent())
		{
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		}
		return Made;
	}

	float HealthOf(const ACataclysmEnemyCharacter* Made)
	{
		const UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** An actor with health of 1000 and the class resource set, which `RestoreHealthOnKillAtNoCost` asks for. */
	struct FKiller
	{
		explicit FKiller(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			// Raw pointers on purpose: AddAttributeSetSubobject is a template and a TObjectPtr deduces the wrapper.
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000.0f);
		}

		~FKiller()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		/** These stats given flat by hand, as their rows give them. Replaces every stat given before. */
		void GrantEach(const TArray<TPair<const TCHAR*, float>>& Stats) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const TPair<const TCHAR*, float>& Stat : Stats)
			{
				FCataclysmStatModifier Flat;
				Flat.Bucket = ECataclysmStatBucket::Flat;
				Flat.Source = ECataclysmModifierSource::PassiveKeystone;
				Flat.Value = Stat.Value;
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat.Key));
				Line.Base = 0.0f;
				Line.Modifiers = {Flat};
			}
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		void SetHealth(float Value) const
		{
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Value);
		}

		float Health() const
		{
			return AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** The real rows' modifiers this node grants at these points, by stat. */
	TMap<FName, TArray<FCataclysmStatModifier>> RealRows(const TCHAR* Node, int32 Points)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(Node), Points);
		return UCataclysmPassiveTree::ModifiersFor(Allocation, UCataclysmPassiveTree::LoadNodeTable(),
												   UCataclysmPassiveTree::LoadEffectTable(), {FName(TEXT("Death"))});
	}

	/** The total of one stat's modifiers in these rows, and how many there are. */
	float RealTotal(const TMap<FName, TArray<FCataclysmStatModifier>>& Rows, const TCHAR* Stat, int32* Count = nullptr)
	{
		float Total = 0.0f;
		int32 Found = 0;
		if (const TArray<FCataclysmStatModifier>* Each = Rows.Find(FName(Stat)))
		{
			for (const FCataclysmStatModifier& Row : *Each)
			{
				Total += Row.Value;
				++Found;
			}
		}
		if (Count)
		{
			*Count = Found;
		}
		return Total;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThresholdsAndKillsTollingPerThresholdTest,
	"Cataclysm.ThresholdsAndKills.TollingCountSendsOneSpiritASecondForEachThresholdHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Tolling Count by its real row, 60 points spent, so the thresholds at 20 and 40 are open; one creature 3 metres away.
 * The regeneration step runs every quarter second, so a threshold's first spirit goes between 1 and 1.25 seconds after
 * it is reached, and its second a second after that.
 *
 * - ONE THRESHOLD, 25 Fervour: nothing in the first 0.6 seconds (THE CONTROL: no spirit the moment it is reached); one
 *   spirit by 1.6 seconds. Its damage is one spirit's, D.
 * - Fervour dropped to 10 for half a second, which stops the clock, and nothing is struck.
 * - TWO THRESHOLDS, 45 Fervour: 2 D by 1.6 seconds and 4 D by 2.6, so each threshold sends its own.
 */
bool FCataclysmThresholdsAndKillsTollingPerThresholdTest::RunTest(const FString&)
{
	using namespace CataclysmThresholdsAndKillsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const FTollingPlayer Player(World, {{TEXT("SoulCollector_keystone_a_kC"), 1}}, /*PointsBesides=*/59);
	if (!TestTrue(TEXT("set-up: a possessed Death player"), Player.IsReady()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Target = Creature(World, FVector(3.0f * Metre, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a creature 3 metres away"), Target))
	{
		return false;
	}
	const float Full = HealthOf(Target);

	Player.SetFervour(25.0f);
	RunClock(World, 0.6f);
	TestEqual(TEXT("control: no spirit in the first 0.6 seconds"), HealthOf(Target), Full, Allowance);
	RunClock(World, 1.0f);
	const float One = Full - HealthOf(Target);
	if (!TestTrue(TEXT("one threshold held for 1.6 seconds sent a spirit"), One > 0.0f))
	{
		return false;
	}

	Player.SetFervour(10.0f);
	RunClock(World, 0.5f);
	TestEqual(TEXT("control: with no threshold held nothing is struck"), Full - HealthOf(Target), One, Allowance);

	const float Before = HealthOf(Target);
	Player.SetFervour(45.0f);
	RunClock(World, 1.6f);
	TestEqual(TEXT("two thresholds held for 1.6 seconds sent two spirits"), Before - HealthOf(Target), 2.0f * One,
			  Allowance);
	RunClock(World, 1.0f);
	TestEqual(TEXT("and four by 2.6 seconds"), Before - HealthOf(Target), 4.0f * One, Allowance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThresholdsAndKillsTollingReachTest,
	"Cataclysm.ThresholdsAndKills.TollingCountsSpiritStrikesTheNearestEnemyWithinTenMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Tolling Count by its real row, one threshold held, creatures at 4 and 6 metres: the spirit strikes the one at 4 and not
 * the one at 6. With the one at 4 gone, the one at 6 is struck. THE CONTROL: with only a creature 12 metres away, beyond
 * the 10-metre reach, nothing is struck.
 */
bool FCataclysmThresholdsAndKillsTollingReachTest::RunTest(const FString&)
{
	using namespace CataclysmThresholdsAndKillsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const FTollingPlayer Player(World, {{TEXT("SoulCollector_keystone_a_kC"), 1}}, /*PointsBesides=*/29);
	if (!TestTrue(TEXT("set-up: a possessed Death player"), Player.IsReady()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Nearer = Creature(World, FVector(4.0f * Metre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Farther = Creature(World, FVector(0.0f, 6.0f * Metre, 0.0f));
	ACataclysmEnemyCharacter* Beyond = Creature(World, FVector(-12.0f * Metre, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a creature at 4 metres"), Nearer)
		|| !TestNotNull(TEXT("set-up: a creature at 6 metres"), Farther)
		|| !TestNotNull(TEXT("set-up: a creature at 12 metres"), Beyond))
	{
		return false;
	}
	const float Full = HealthOf(Nearer);

	Player.SetFervour(25.0f);
	RunClock(World, 1.6f);
	TestTrue(TEXT("the spirit struck the creature at 4 metres"), HealthOf(Nearer) < Full);
	TestEqual(TEXT("control: and not the one at 6"), HealthOf(Farther), Full, Allowance);

	Nearer->Destroy();
	RunClock(World, 1.0f);
	TestTrue(TEXT("with it gone, the next spirit struck the one at 6"), HealthOf(Farther) < Full);

	Farther->Destroy();
	RunClock(World, 2.0f);
	TestEqual(TEXT("control: a creature 12 metres away is never struck"), HealthOf(Beyond), Full, Allowance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThresholdsAndKillsLastBreathTest,
	"Cataclysm.ThresholdsAndKills.LastBreathRestoresAShareOfTheHealthHeldAtTheKill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Last Breath at six points, 3%, on 1000 health:
 *
 * - at 500 a kill restores 15, 3% of the 500 held, NOT 30, 3% of the maximum;
 * - with the Ravager's Long Hold at 1% beside it, a kill at 500 restores 25: Long Hold's 10 of maximum and Last Breath's
 *   15 of the 500 held at the kill, not of the 510 after Long Hold;
 * - THE CONTROL: at full health a kill restores nothing.
 */
bool FCataclysmThresholdsAndKillsLastBreathTest::RunTest(const FString&)
{
	using namespace CataclysmThresholdsAndKillsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FKiller Killer(World);
	Killer.GrantEach({{UCataclysmFervour::HealthRestoredOnKillOfCurrentPercentStat, 3.0f}});

	Killer.SetHealth(500.0f);
	TestEqual(TEXT("at 500 of 1000 a kill restores 15"),
			  UCataclysmFervour::RestoreHealthOnKillAtNoCost(Killer.AbilitySystem), 15.0f, Allowance);
	TestEqual(TEXT("and health is 515"), Killer.Health(), 515.0f, Allowance);

	Killer.GrantEach({{UCataclysmFervour::HealthRestoredOnKillOfCurrentPercentStat, 3.0f},
					  {UCataclysmFervour::HealthRestoredOnKillAtNoCostStat, 1.0f}});
	Killer.SetHealth(500.0f);
	TestEqual(TEXT("with Long Hold at 1% beside it, a kill at 500 restores 25"),
			  UCataclysmFervour::RestoreHealthOnKillAtNoCost(Killer.AbilitySystem), 25.0f, Allowance);

	Killer.SetHealth(1000.0f);
	TestEqual(TEXT("control: at full health a kill restores nothing"),
			  UCataclysmFervour::RestoreHealthOnKillAtNoCost(Killer.AbilitySystem), 0.0f, Allowance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThresholdsAndKillsRealRowsTest,
	"Cataclysm.ThresholdsAndKills.TheRealRowsGiveEachNodeItsNewStat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The real rows, at full points and at one:
 *
 * - Generous Count, 6 points: `fervour_threshold_reduction_percent` 60, 10 at one point; no flat reduction row.
 * - Tolling Count, 1 point: `fervour_threshold_spirit_weapon_percent` 30.
 * - Last Breath, 6 points: `health_restored_on_kill_of_current_percent` 3, one row, so one point already gives 0.5 (the
 *   owner's rule of 2026-12-20, that a node pays from its first point); and no `health_restored_on_kill_at_no_cost`,
 *   which is the Ravager's Long Hold's alone.
 */
bool FCataclysmThresholdsAndKillsRealRowsTest::RunTest(const FString&)
{
	using namespace CataclysmThresholdsAndKillsTest;

	TestEqual(TEXT("Generous Count at 6 points: 60%"),
			  RealTotal(RealRows(TEXT("SoulCollector_basic_a_c0"), 6), TEXT("fervour_threshold_reduction_percent")),
			  60.0f, Allowance);
	TestEqual(TEXT("and at 1 point: 10%"),
			  RealTotal(RealRows(TEXT("SoulCollector_basic_a_c0"), 1), TEXT("fervour_threshold_reduction_percent")),
			  10.0f, Allowance);
	int32 FlatRows = 0;
	RealTotal(RealRows(TEXT("SoulCollector_basic_a_c0"), 6), TEXT("fervour_threshold_reduction"), &FlatRows);
	TestEqual(TEXT("control: no flat reduction row is left"), FlatRows, 0);

	TestEqual(TEXT("Tolling Count: 30% of weapon damage a spirit"),
			  RealTotal(RealRows(TEXT("SoulCollector_keystone_a_kC"), 1), TEXT("fervour_threshold_spirit_weapon_percent")),
			  30.0f, Allowance);

	int32 LastBreathRows = 0;
	TestEqual(TEXT("Last Breath at 6 points: 3% of current health"),
			  RealTotal(RealRows(TEXT("SoulCollector_basic_spine_002"), 6),
						TEXT("health_restored_on_kill_of_current_percent"), &LastBreathRows),
			  3.0f, Allowance);
	TestEqual(TEXT("in one row"), LastBreathRows, 1);
	TestEqual(TEXT("and at 1 point: 0.5%"),
			  RealTotal(RealRows(TEXT("SoulCollector_basic_spine_002"), 1),
						TEXT("health_restored_on_kill_of_current_percent")),
			  0.5f, Allowance);
	int32 MaximumRows = 0;
	RealTotal(RealRows(TEXT("SoulCollector_basic_spine_002"), 6), TEXT("health_restored_on_kill_at_no_cost"),
			  &MaximumRows);
	TestEqual(TEXT("control: no share-of-maximum row is left"), MaximumRows, 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
