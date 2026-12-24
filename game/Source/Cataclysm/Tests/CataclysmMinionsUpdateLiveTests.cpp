// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSkillLevels.h"
#include "Components/SphereComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Dungeon/CataclysmEnemyStrength.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * MINIONS UPDATE LIVE: the owner's ruling of 2026-09-13 that minions follow their summoner "anytime gear/passives/skills
 * change", built by the minion gear slice's step 3 (2026-12-20). Until it, a minion's health, the level part of its
 * blow, its reach, its lifetime and its skill level factor were taken once at the summoning, and a thrall's figures once
 * at its take. `UCataclysmNecromancerArmy::Step` now re-reads them, with the player's own rule for a maximum that moves:
 * a rise heals nothing and a fall takes what no longer fits (the coordinating session's ruling (a), 2026-12-20). It
 * re-reads a follower at the step after its commander's count or level moved, and once a second anyway (the
 * coordinating session's cache ruling, 2026-12-20).
 *
 * THE LEVEL A BARE SUMMONER SUMMONS AT IS `Cataclysm.PlayerLevel` (`UCataclysmPlayerClassStats::ChosenLevel`), set
 * through the console variable and put back, as `Cataclysm.Command.ATakenHeraldIsItsKindsMultipleOfAnImpAtItsCommandersLevel`
 * sets it.
 */
namespace CataclysmMinionsUpdateLiveTest
{
	using Vital = UCataclysmVitalAttributeSet;

	constexpr float M = 100.0f;
	constexpr float CasterPool = 150.0f;
	constexpr float StepSeconds = 0.25f;

	/** A bare summoner with an ability system and a Fervour pool large enough to take a thrall. */
	struct FScopedSummoner
	{
		FScopedSummoner(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();
			Actor->SetActorLocation(Where);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 100000.0f);
			AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 100000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			AbilitySystem->SetNumericAttributeBase(
				UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), CasterPool);
			AbilitySystem->SetNumericAttributeBase(
				UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), CasterPool);
		}

		~FScopedSummoner()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** `Cataclysm.PlayerLevel` set for the scope and put back after. */
	struct FScopedLevel
	{
		explicit FScopedLevel(int32 Level)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.PlayerLevel"));
			if (Variable)
			{
				Restore = Variable->GetInt();
				Variable->Set(Level, ECVF_SetByConsole);
			}
		}

		~FScopedLevel()
		{
			if (Variable)
			{
				Variable->Set(Restore, ECVF_SetByConsole);
			}
		}

		void Set(int32 Level) const
		{
			if (Variable)
			{
				Variable->Set(Level, ECVF_SetByConsole);
			}
		}

		IConsoleVariable* Variable = nullptr;
		int32 Restore = 0;
	};

	/** The summoner's stat inputs: an "increased" of `Percent` on each named stat, and nothing else. */
	void SetIncreases(UCataclysmAbilitySystemComponent* System, const TArray<TPair<FName, float>>& Rows)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FName, float>& Row : Rows)
		{
			FCataclysmStatModifier Increase;
			Increase.Bucket = ECataclysmStatBucket::Increased;
			Increase.Source = ECataclysmModifierSource::GearAffix;
			Increase.Value = Row.Value;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(Row.Key);
			Line.Base = 0.0f;
			Line.Modifiers = {Increase};
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	float Read(const AActor* Actor, const FGameplayAttribute& Attribute)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(Attribute) : -1.0f;
	}

	void WriteHealth(const AActor* Actor, float Health)
	{
		if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor))
		{
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), Health);
		}
	}

	/** A type row's health and blow at `Level`, as `ACataclysmMinion::Spawn` raises them. False when there is no row. */
	bool RowFigures(const TCHAR* TypeName, int32 Level, float& OutHealth, float& OutBlow)
	{
		const FCataclysmMinionTypeRow* Type = ACataclysmMinion::FindType(ACataclysmMinion::LoadTypeTable(), TypeName);
		if (!Type)
		{
			return false;
		}
		ACataclysmMinion::TypeFiguresAtLevel(*Type, Level, OutHealth, OutBlow);
		return true;
	}

	ACataclysmMinion* SpawnOf(AActor* Summoner, const TCHAR* TypeName, const FVector& Where, float Lifetime = 60.0f)
	{
		return ACataclysmMinion::Spawn(Summoner, Where, Lifetime, /*bBurns=*/false, TypeName);
	}
}

// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionsUpdateLiveImpHealthTest,
	"Cataclysm.MinionsUpdateLive.AnImpsMaximumFollowsMinionHealthBothWaysAndItsHealthFollowsThePlayersRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Test 1. An Imp's maximum health follows its summoner's `minion_health` up and down, through the army's quarter-second
 * step every follower takes. A rise heals nothing: its health stays where it stood. A fall takes what no longer fits:
 * its health is held at the new maximum. CONTROL: nothing changes until the step runs, so the change is the step's.
 */
bool FCataclysmMinionsUpdateLiveImpHealthTest::RunTest(const FString&)
{
	using namespace CataclysmMinionsUpdateLiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FScopedLevel Level(10);
	FScopedSummoner Summoner(World, FVector::ZeroVector);
	ACataclysmMinion* Imp = SpawnOf(Summoner.Actor, TEXT("Imp"), FVector(3.0f * M, 0.0f, 0.0f));
	float RowHealth = 0.0f;
	float RowBlow = 0.0f;
	if (!TestNotNull(TEXT("set-up: an Imp"), Imp)
		|| !TestTrue(TEXT("set-up: the Imp's type row"), RowFigures(TEXT("Imp"), 10, RowHealth, RowBlow)))
	{
		return false;
	}
	TestEqual(TEXT("set-up: it is summoned with its row's health at level 10"),
			  Read(Imp, Vital::GetMaxHealthAttribute()), RowHealth, 0.01f);

	// WOUNDED TO HALF, THEN HALF AGAIN OF MINION HEALTH.
	WriteHealth(Imp, RowHealth * 0.5f);
	SetIncreases(Summoner.AbilitySystem, {{FName(TEXT("minion_health")), 50.0f}});
	TestEqual(TEXT("CONTROL: the maximum has not moved before the step"), Read(Imp, Vital::GetMaxHealthAttribute()),
			  RowHealth, 0.01f);
	UCataclysmNecromancerArmy::Step(Imp, StepSeconds);
	TestEqual(TEXT("the step raises its maximum by the summoner's minion health"),
			  Read(Imp, Vital::GetMaxHealthAttribute()), RowHealth * 1.5f, 0.05f);
	TestEqual(TEXT("and a rise heals nothing: its health stays at half its old maximum"),
			  Read(Imp, Vital::GetHealthAttribute()), RowHealth * 0.5f, 0.05f);

	// NEARLY FULL AT THE RAISED MAXIMUM, AND THE GEAR COMES OFF.
	WriteHealth(Imp, RowHealth * 1.4f);
	SetIncreases(Summoner.AbilitySystem, {});
	UCataclysmNecromancerArmy::Step(Imp, StepSeconds);
	TestEqual(TEXT("taking the gear off lowers its maximum back to its row's"),
			  Read(Imp, Vital::GetMaxHealthAttribute()), RowHealth, 0.05f);
	TestEqual(TEXT("and a fall takes what no longer fits: its health is held at the new maximum"),
			  Read(Imp, Vital::GetHealthAttribute()), RowHealth, 0.05f);

	// AND ON AGAIN: an item taken off and put back on does not heal it.
	SetIncreases(Summoner.AbilitySystem, {{FName(TEXT("minion_health")), 50.0f}});
	UCataclysmNecromancerArmy::Step(Imp, StepSeconds);
	TestEqual(TEXT("putting it back on raises the maximum again"), Read(Imp, Vital::GetMaxHealthAttribute()),
			  RowHealth * 1.5f, 0.05f);
	TestEqual(TEXT("and does not heal it: off and on again heals nothing"), Read(Imp, Vital::GetHealthAttribute()),
			  RowHealth, 0.05f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionsUpdateLiveLevelUpTest,
	"Cataclysm.MinionsUpdateLive.ASummonersLevelUpRaisesAStandingImpsHealthAndBlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Test 2. An Imp summoned at level 10 whose summoner reaches level 30 has its type row's health and blow at level 30
 * after the next step, read from the row, and its health where it stood. CONTROL: at level 10 they are the row's
 * level 10 figures, and the two levels' figures differ.
 */
bool FCataclysmMinionsUpdateLiveLevelUpTest::RunTest(const FString&)
{
	using namespace CataclysmMinionsUpdateLiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FScopedLevel Level(10);
	FScopedSummoner Summoner(World, FVector::ZeroVector);
	ACataclysmMinion* Imp = SpawnOf(Summoner.Actor, TEXT("Imp"), FVector(3.0f * M, 0.0f, 0.0f));
	float Health10 = 0.0f;
	float Blow10 = 0.0f;
	float Health30 = 0.0f;
	float Blow30 = 0.0f;
	if (!TestNotNull(TEXT("set-up: an Imp"), Imp)
		|| !TestTrue(TEXT("set-up: the Imp's row at level 10"), RowFigures(TEXT("Imp"), 10, Health10, Blow10))
		|| !TestTrue(TEXT("set-up: and at level 30"), RowFigures(TEXT("Imp"), 30, Health30, Blow30))
		|| !TestTrue(TEXT("CONTROL: the two levels' figures differ"), Health30 > Health10 && Blow30 > Blow10))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: summoned with the level 10 health"), Read(Imp, Vital::GetMaxHealthAttribute()), Health10,
			  0.01f);
	TestEqual(TEXT("CONTROL: and the level 10 blow"), Imp->OwnDamagePerHit, Blow10, 0.01f);

	Level.Set(30);
	UCataclysmNecromancerArmy::Step(Imp, StepSeconds);
	TestEqual(TEXT("its maximum health is its row's at level 30"), Read(Imp, Vital::GetMaxHealthAttribute()), Health30,
			  0.05f);
	TestEqual(TEXT("its blow is its row's at level 30"), Imp->OwnDamagePerHit, Blow30, 0.01f);
	TestEqual(TEXT("and its health stayed where it stood"), Read(Imp, Vital::GetHealthAttribute()), Health10, 0.05f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionsUpdateLiveBallistaTest,
	"Cataclysm.MinionsUpdateLive.APlacedBallistaFollowsItsSummonersMinionHealthAndLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Test 3. A placed machine follows as a creature does: a Ballista's maximum health follows `minion_health` and its blow
 * its summoner's level. Until step 3 the army's step left a machine's figures alone.
 */
bool FCataclysmMinionsUpdateLiveBallistaTest::RunTest(const FString&)
{
	using namespace CataclysmMinionsUpdateLiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FScopedLevel Level(10);
	FScopedSummoner Summoner(World, FVector::ZeroVector);
	ACataclysmMinion* Ballista = SpawnOf(Summoner.Actor, TEXT("Ballista"), FVector(3.0f * M, 0.0f, 0.0f));
	float Health10 = 0.0f;
	float Blow10 = 0.0f;
	float Health20 = 0.0f;
	float Blow20 = 0.0f;
	if (!TestNotNull(TEXT("set-up: a Ballista"), Ballista)
		|| !TestTrue(TEXT("set-up: it is a machine"), Ballista->bIsMachine)
		|| !TestTrue(TEXT("set-up: its row at level 10"), RowFigures(TEXT("Ballista"), 10, Health10, Blow10))
		|| !TestTrue(TEXT("set-up: and at level 20"), RowFigures(TEXT("Ballista"), 20, Health20, Blow20)))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: placed with its row's level 10 health"), Read(Ballista, Vital::GetMaxHealthAttribute()),
			  Health10, 0.01f);

	SetIncreases(Summoner.AbilitySystem, {{FName(TEXT("minion_health")), 40.0f}});
	UCataclysmNecromancerArmy::Step(Ballista, StepSeconds);
	TestEqual(TEXT("its maximum follows the summoner's minion health"), Read(Ballista, Vital::GetMaxHealthAttribute()),
			  Health10 * 1.4f, 0.05f);

	Level.Set(20);
	UCataclysmNecromancerArmy::Step(Ballista, StepSeconds);
	TestEqual(TEXT("and its summoner's level: its row's level 20 health, times the same minion health"),
			  Read(Ballista, Vital::GetMaxHealthAttribute()), Health20 * 1.4f, 0.05f);
	TestEqual(TEXT("its blow is its row's at level 20"), Ballista->OwnDamagePerHit, Blow20, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionsUpdateLiveThrallTest,
	"Cataclysm.MinionsUpdateLive.AThrallFollowsItsCommandersLevelWithoutARefill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Test 4. A Herald Brute taken at level 10 whose commander reaches level 30: after the army's step its starting
 * figures are the take's at level 30, its maximum health rose, and its health stayed where it stood -- no refill, as the
 * take's own write would have given. Through `UCataclysmNecromancerArmy::Step`, so it shows a thrall reaches the step.
 * CONTROL: a step with nothing moved changes nothing.
 */
bool FCataclysmMinionsUpdateLiveThrallTest::RunTest(const FString&)
{
	using namespace CataclysmMinionsUpdateLiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FScopedLevel Level(10);
	FScopedSummoner Commander(World, FVector::ZeroVector);
	FActorSpawnParameters Anywhere;
	Anywhere.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmBruteCharacter* Brute =
		World->SpawnActor<ACataclysmBruteCharacter>(FVector(5.0f * M, 0.0f, 0.0f), FRotator::ZeroRotator, Anywhere);
	if (!TestNotNull(TEXT("set-up: a Brute"), Brute))
	{
		return false;
	}
	ON_SCOPE_EXIT { if (IsValid(Brute)) { Brute->Destroy(); } };
	Brute->SetRarityStep(3);
	if (!TestTrue(TEXT("set-up: the commander takes it"), UCataclysmCommand::Subjugate(Commander.Actor, Brute))
		|| !TestTrue(TEXT("set-up: it is of a designed kind"), !Brute->ArchetypeRow.IsNone()))
	{
		return false;
	}
	FCataclysmStartingFigures At10;
	FCataclysmStartingFigures At30;
	const auto FiguresAt = [&Brute](int32 AtLevel, FCataclysmStartingFigures& Out)
	{
		return UCataclysmEnemyStrength::ThrallFiguresFor(
			UCataclysmEnemyRarity::LoadEnemyRarityTable(), UCataclysmEnemyStrength::LoadEnemyArchetypeTable(),
			ACataclysmMinion::LoadTypeTable(), Brute->ArchetypeRow, AtLevel, Out);
	};
	if (!TestTrue(TEXT("set-up: the take's figures at level 10"), FiguresAt(10, At10))
		|| !TestTrue(TEXT("set-up: and at level 30"), FiguresAt(30, At30)))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: taken with the level 10 health"), Brute->GetStartingMaxHealth(), At10.Health, 0.01f);
	const float Maximum10 = Read(Brute, Vital::GetMaxHealthAttribute());
	const float Wounded = Maximum10 * 0.5f;
	WriteHealth(Brute, Wounded);

	UCataclysmNecromancerArmy::Step(Brute, StepSeconds);
	TestEqual(TEXT("CONTROL: a step with nothing moved leaves its maximum"), Read(Brute, Vital::GetMaxHealthAttribute()),
			  Maximum10, 0.05f);
	TestEqual(TEXT("CONTROL: and its health"), Read(Brute, Vital::GetHealthAttribute()), Wounded, 0.05f);

	Level.Set(30);
	UCataclysmNecromancerArmy::Step(Brute, StepSeconds);
	TestEqual(TEXT("its starting health is the take's at level 30"), Brute->GetStartingMaxHealth(), At30.Health, 0.01f);
	TestEqual(TEXT("its starting attack damage is the take's at level 30"), Brute->GetStartingAttackDamage(),
			  At30.AttackDamage, 0.01f);
	TestEqual(TEXT("its starting armour is the take's at level 30"), Brute->GetStartingArmour(), At30.Armour, 0.01f);
	TestTrue(TEXT("its maximum health rose"), Read(Brute, Vital::GetMaxHealthAttribute()) > Maximum10 + 1.0f);
	TestEqual(TEXT("and it was not refilled: its health stayed where it stood"), Read(Brute, Vital::GetHealthAttribute()),
			  Wounded, 0.05f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionsUpdateLiveLifetimeTest,
	"Cataclysm.MinionsUpdateLive.TheLifetimeLeftRescalesAndALifespanOfNoughtStaysNought",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Test 5. A minion summoned for 60 seconds whose summoner gains half again of `minion_duration` has 90 left, and what
 * Rekindled gives again is 90; taken off, 60 again. One made to stand until destroyed -- a lifespan of nought -- stays
 * at nought rather than being given a lifetime. `ACataclysmMinion::Spawn` refuses a lifetime of nought, so that one is
 * summoned for 60 seconds and then set to nought, as the bone giants' rise sets theirs.
 */
bool FCataclysmMinionsUpdateLiveLifetimeTest::RunTest(const FString&)
{
	using namespace CataclysmMinionsUpdateLiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FScopedSummoner Summoner(World, FVector::ZeroVector);
	ACataclysmMinion* Timed = SpawnOf(Summoner.Actor, TEXT("Imp"), FVector(3.0f * M, 0.0f, 0.0f), 60.0f);
	ACataclysmMinion* Standing = SpawnOf(Summoner.Actor, TEXT("Imp"), FVector(-3.0f * M, 0.0f, 0.0f), 60.0f);
	if (!TestNotNull(TEXT("set-up: a timed Imp"), Timed) || !TestNotNull(TEXT("set-up: a second Imp"), Standing))
	{
		return false;
	}
	Standing->SetLifeSpan(0.0f);
	Timed->StandsReady();
	TestEqual(TEXT("CONTROL: the timed one has its 60 seconds"), Timed->GetLifeSpan(), 60.0f, 0.1f);
	TestEqual(TEXT("CONTROL: the standing one never runs out"), Standing->GetLifeSpan(), 0.0f, 0.001f);

	SetIncreases(Summoner.AbilitySystem, {{FName(TEXT("minion_duration")), 50.0f}});
	UCataclysmNecromancerArmy::FiguresStep(Timed);
	UCataclysmNecromancerArmy::FiguresStep(Standing);
	TestEqual(TEXT("the time left is scaled by the new multiplier"), Timed->GetLifeSpan(), 90.0f, 0.1f);
	TestEqual(TEXT("and so is what Rekindled gives again"), Timed->GrantedLifetimeSeconds, 90.0f, 0.1f);
	TestEqual(TEXT("a lifespan of nought stays nought"), Standing->GetLifeSpan(), 0.0f, 0.001f);

	SetIncreases(Summoner.AbilitySystem, {});
	UCataclysmNecromancerArmy::FiguresStep(Timed);
	TestEqual(TEXT("taken off, the time left falls back"), Timed->GetLifeSpan(), 60.0f, 0.1f);
	TestEqual(TEXT("and what Rekindled gives again with it"), Timed->GrantedLifetimeSeconds, 60.0f, 0.1f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionsUpdateLiveReachTest,
	"Cataclysm.MinionsUpdateLive.ReachAndNoticeRadiusFollowMinionRange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Test 6. A Ballista's reach and notice radius follow its summoner's `minion_range` both ways. */
bool FCataclysmMinionsUpdateLiveReachTest::RunTest(const FString&)
{
	using namespace CataclysmMinionsUpdateLiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FScopedSummoner Summoner(World, FVector::ZeroVector);
	ACataclysmMinion* Ballista = SpawnOf(Summoner.Actor, TEXT("Ballista"), FVector(3.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a Ballista"), Ballista))
	{
		return false;
	}
	const float Reach = Ballista->ReachCm;
	const float Notice = Ballista->NoticeRadiusCm;
	if (!TestTrue(TEXT("set-up: it has a reach and a notice radius"), Reach > 0.0f && Notice > 0.0f))
	{
		return false;
	}

	SetIncreases(Summoner.AbilitySystem, {{FName(TEXT("minion_range")), 40.0f}});
	TestEqual(TEXT("CONTROL: nothing moves before the step"), Ballista->ReachCm, Reach, 0.01f);
	UCataclysmNecromancerArmy::FiguresStep(Ballista);
	TestEqual(TEXT("its reach follows the summoner's minion range"), Ballista->ReachCm, Reach * 1.4f, 0.05f);
	TestEqual(TEXT("and its notice radius"), Ballista->NoticeRadiusCm, Notice * 1.4f, 0.05f);

	SetIncreases(Summoner.AbilitySystem, {});
	UCataclysmNecromancerArmy::FiguresStep(Ballista);
	TestEqual(TEXT("taken off, its reach falls back"), Ballista->ReachCm, Reach, 0.05f);
	TestEqual(TEXT("and its notice radius"), Ballista->NoticeRadiusCm, Notice, 0.05f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionsUpdateLiveSkillLevelTest,
	"Cataclysm.MinionsUpdateLive.TheBlowFollowsTheSummoningSkillsLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Test 7. A minion's level factor on creatures, which its blows on creatures carry, follows the level of the skill that
 * summoned it: a player's minion whose summoning skill reaches level 3 has that level's factor after the next step.
 * CONTROL: at no experience it has the factor of the skill's level then, and the two differ.
 */
bool FCataclysmMinionsUpdateLiveSkillLevelTest::RunTest(const FString&)
{
	using namespace CataclysmMinionsUpdateLiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FScopedLevel Level(10);
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player state"), State) || !TestNotNull(TEXT("set-up: a controller"), Controller)
		|| !TestNotNull(TEXT("set-up: a player"), Player))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Player);

	// THE STARTING GREATAXE'S HEAVY, A DESIGNED SKILL ROW, as `Cataclysm.SkillLevels` uses.
	const FName Row(TEXT("Demonic_Greataxe_Heavy"));
	ACataclysmMinion* Imp = SpawnOf(Player, TEXT("Imp"), FVector(3.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: an Imp"), Imp)
		|| !TestTrue(TEXT("set-up: the player's state is found from its summoner"),
					 UCataclysmSkillLevels::PlayerOf(Player) == State))
	{
		return false;
	}
	Imp->SummoningSkillRow = Row;
	State->SetSkillExperience(Row, 0.0);
	UCataclysmNecromancerArmy::FiguresStep(Imp);
	const int32 LevelThen = State->SkillLevelOf(Row);
	const float FactorThen = Imp->LevelFactorOnCreatures;
	TestEqual(TEXT("CONTROL: the factor of the skill's level with no experience"), FactorThen,
			  static_cast<float>(UCataclysmSkillLevels::DamageFactor(LevelThen)), 0.0001f);

	State->SetSkillExperience(Row, UCataclysmSkillLevels::ExperienceToReach(3));
	const int32 LevelNow = State->SkillLevelOf(Row);
	if (!TestTrue(TEXT("set-up: the skill's level rose"), LevelNow > LevelThen))
	{
		return false;
	}
	UCataclysmNecromancerArmy::FiguresStep(Imp);
	TestEqual(TEXT("its level factor is the skill's level now"), Imp->LevelFactorOnCreatures,
			  static_cast<float>(UCataclysmSkillLevels::DamageFactor(LevelNow)), 0.0001f);
	TestTrue(TEXT("and larger than at the summoning"), Imp->LevelFactorOnCreatures > FactorThen + 0.001f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionsUpdateLiveNextStepTest,
	"Cataclysm.MinionsUpdateLive.AGearChangeReachesAStandingMinionAtTheVeryNextStep",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Test 8. A gear change reaches a standing Imp at the army's very next step, through its commander's count: the steps
 * here pass no time, so the once-a-second re-read cannot be what carries it. CONTROL: with nothing changed a step
 * changes nothing and no re-read is due, and the gear change alone moves nothing before the step.
 */
bool FCataclysmMinionsUpdateLiveNextStepTest::RunTest(const FString&)
{
	using namespace CataclysmMinionsUpdateLiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FScopedLevel Level(10);
	FScopedSummoner Summoner(World, FVector::ZeroVector);
	ACataclysmMinion* Imp = SpawnOf(Summoner.Actor, TEXT("Imp"), FVector(3.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: an Imp"), Imp))
	{
		return false;
	}

	// ITS FIRST STEP, the read every follower takes, then nothing moved and no time passed.
	UCataclysmNecromancerArmy::Step(Imp, 0.0f);
	const float Before = Read(Imp, Vital::GetMaxHealthAttribute());
	TestTrue(TEXT("set-up: it has a maximum"), Before > 0.0f);
	UCataclysmNecromancerArmy::Step(Imp, 0.0f);
	TestEqual(TEXT("CONTROL: a step with nothing changed leaves its maximum"), Read(Imp, Vital::GetMaxHealthAttribute()),
			  Before, 0.01f);
	TestFalse(TEXT("CONTROL: and no re-read is due with nothing changed and no time passed"),
			  UCataclysmNecromancerArmy::ReReadIsDue(Imp, Summoner.Actor, 0.0f));

	// THE GEAR CHANGE: half again of minion health.
	SetIncreases(Summoner.AbilitySystem, {{FName(TEXT("minion_health")), 50.0f}});
	TestEqual(TEXT("CONTROL: the gear change alone moves nothing before the step"),
			  Read(Imp, Vital::GetMaxHealthAttribute()), Before, 0.01f);
	UCataclysmNecromancerArmy::Step(Imp, 0.0f);
	TestEqual(TEXT("the very next step, with no time passed, raises its maximum by the new minion health"),
			  Read(Imp, Vital::GetMaxHealthAttribute()), Before * 1.5f, 0.05f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionsUpdateLiveOnceASecondTest,
	"Cataclysm.MinionsUpdateLive.AChangeTheCountDoesNotSeeReachesAStandingMinionWithinTwoSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Test 9. The once-a-second re-read, the guarantee the coordinating session ruled for (2026-12-20): a change its
 * commander's count does not show still reaches a standing Imp. The change is half again of `minion_health`, and the
 * Imp's mark is then told it has seen the new count, which is what a source of change that raises no count leaves.
 * Its once-a-second re-read falls between one second and one and three quarters after its first step, so eight steps
 * of a quarter second -- two seconds -- reach it. CONTROL: a step of no time does not show the change.
 */
bool FCataclysmMinionsUpdateLiveOnceASecondTest::RunTest(const FString&)
{
	using namespace CataclysmMinionsUpdateLiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FScopedLevel Level(10);
	FScopedSummoner Summoner(World, FVector::ZeroVector);
	ACataclysmMinion* Imp = SpawnOf(Summoner.Actor, TEXT("Imp"), FVector(3.0f * M, 0.0f, 0.0f));
	UCataclysmArmyMark* Mark = Imp ? UCataclysmArmyMark::On(Imp) : nullptr;
	if (!TestNotNull(TEXT("set-up: an Imp"), Imp) || !TestNotNull(TEXT("set-up: its army mark"), Mark))
	{
		return false;
	}

	// ITS FIRST STEP, the read every follower takes.
	UCataclysmNecromancerArmy::Step(Imp, 0.0f);
	const float Before = Read(Imp, Vital::GetMaxHealthAttribute());
	TestTrue(TEXT("set-up: it has a maximum"), Before > 0.0f);

	// THE CHANGE THE COUNT DOES NOT SHOW: the mark is told it has seen the count the change raised.
	SetIncreases(Summoner.AbilitySystem, {{FName(TEXT("minion_health")), 50.0f}});
	Mark->SeenMinionFiguresCount = Summoner.AbilitySystem->GetMinionFiguresCount();
	UCataclysmNecromancerArmy::Step(Imp, 0.0f);
	TestEqual(TEXT("CONTROL: a step of no time does not show a change the count does not show"),
			  Read(Imp, Vital::GetMaxHealthAttribute()), Before, 0.01f);

	// TWO SECONDS OF STEPS.
	for (int32 Quarter = 0; Quarter < 8; ++Quarter)
	{
		UCataclysmNecromancerArmy::Step(Imp, StepSeconds);
	}
	TestEqual(TEXT("within two seconds of steps its once-a-second re-read raises its maximum by the new minion health"),
			  Read(Imp, Vital::GetMaxHealthAttribute()), Before * 1.5f, 0.05f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionsUpdateLiveTimingTest,
	"Cataclysm.MinionsUpdateLive.TimingTheArmyStepForThirtyMinionsWithAndWithoutTheLiveReRead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A MEASUREMENT, NOT A CHECK: the coordinating session's conditions on step 3 (2026-12-20). It fails only when it cannot
 * measure. Two figures:
 *
 * (A) THE ROUND WITH NOTHING CHANGED, which must add no more than 50 microseconds. The world's clock moves a quarter
 * second a round, as the army's step does in play, so each minion's once-a-second re-read and the commander's shared
 * conditions being built again fall in the rounds they would. Off and on are measured in turn, `Trials` times each,
 * `RoundsPerTrial` rounds a trial; the line gives the median and the mean round in each mode and what the re-read adds
 * to each, since the once-a-second work falls in some rounds and not others.
 *
 * (B) ONE ROUND STRAIGHT AFTER A GEAR CHANGE, reported and not limited: `minion_health` is changed between two figures
 * and one round timed, `Trials` times.
 *
 * Thirty minions of six kinds -- Imp, Warhound, Shade, Ballista, Bolt Turret, Barrow Guard -- under one summoner with
 * a `minion_health` row held, so the stat pipeline has a row to read. A ROUND is `UCataclysmNecromancerArmy::Step` for
 * all thirty.
 */
bool FCataclysmMinionsUpdateLiveTimingTest::RunTest(const FString&)
{
	using namespace CataclysmMinionsUpdateLiveTest;
	constexpr int32 Trials = 9;
	constexpr int32 RoundsPerTrial = 200;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ON_SCOPE_EXIT { UCataclysmNecromancerArmy::bLiveReReadSwitchedOffForTiming = false; };
	FScopedSummoner Summoner(World, FVector::ZeroVector);
	SetIncreases(Summoner.AbilitySystem, {{FName(TEXT("minion_health")), 30.0f}});

	const TCHAR* Kinds[] = {TEXT("Imp"), TEXT("Warhound"), TEXT("Shade"), TEXT("Ballista"), TEXT("BoltTurret"),
							TEXT("BarrowGuard")};
	TArray<ACataclysmMinion*> Army;
	for (int32 Index = 0; Index < 30; ++Index)
	{
		ACataclysmMinion* Made = SpawnOf(Summoner.Actor, Kinds[Index % UE_ARRAY_COUNT(Kinds)],
										 FVector(3.0f * M * (Index % 6), 3.0f * M * (Index / 6 + 1), 0.0f));
		if (!TestNotNull(FString::Printf(TEXT("set-up: minion %d"), Index), Made))
		{
			return false;
		}
		Army.Add(Made);
	}

	// ONE ROUND OF THE ARMY'S STEP, the world's clock moved on a quarter second first, as in play. Microseconds.
	const auto TimeARound = [World, &Army]()
	{
		World->TimeSeconds += StepSeconds;
		const double Start = FPlatformTime::Seconds();
		for (ACataclysmMinion* Each : Army)
		{
			UCataclysmNecromancerArmy::Step(Each, StepSeconds);
		}
		return (FPlatformTime::Seconds() - Start) * 1.0e6;
	};

	// EVERY MINION'S FIRST STEP AND THEIR ONCE-A-SECOND RE-READS UNDER WAY, before anything is timed.
	for (int32 Round = 0; Round < 8; ++Round)
	{
		TimeARound();
	}

	// (A) NOTHING CHANGED.
	TArray<double> Off;
	TArray<double> On;
	for (int32 Trial = 0; Trial < Trials; ++Trial)
	{
		for (int32 Mode = 0; Mode < 2; ++Mode)
		{
			UCataclysmNecromancerArmy::bLiveReReadSwitchedOffForTiming = Mode == 0;
			TArray<double>& Into = Mode == 0 ? Off : On;
			for (int32 Round = 0; Round < RoundsPerTrial; ++Round)
			{
				Into.Add(TimeARound());
			}
		}
	}
	UCataclysmNecromancerArmy::bLiveReReadSwitchedOffForTiming = false;

	// (B) ONE ROUND STRAIGHT AFTER A GEAR CHANGE, minion health moved between two figures each time.
	TArray<double> AfterAChange;
	for (int32 Trial = 0; Trial < Trials; ++Trial)
	{
		SetIncreases(Summoner.AbilitySystem, {{FName(TEXT("minion_health")), Trial % 2 == 0 ? 45.0f : 30.0f}});
		AfterAChange.Add(TimeARound());
		for (int32 Round = 0; Round < 4; ++Round)
		{
			TimeARound();
		}
	}

	const auto Median = [](TArray<double> Values)
	{
		Values.Sort();
		return Values.Num() == 0 ? 0.0 : Values[Values.Num() / 2];
	};
	const auto Mean = [](const TArray<double>& Values)
	{
		double Sum = 0.0;
		for (const double Each : Values)
		{
			Sum += Each;
		}
		return Values.Num() == 0 ? 0.0 : Sum / Values.Num();
	};
	const auto Largest = [](const TArray<double>& Values)
	{
		double Most = 0.0;
		for (const double Each : Values)
		{
			Most = FMath::Max(Most, Each);
		}
		return Most;
	};
	const double OffMedian = Median(Off);
	const double OnMedian = Median(On);
	const double OffMean = Mean(Off);
	const double OnMean = Mean(On);
	const FString Line = FString::Printf(
		TEXT("LIVE RE-READ TIMING: the army step for 30 minions. (A) nothing changed: median round %.1f us without the "
			 "live re-read and %.1f us with it, %.1f us added; mean round %.1f us without and %.1f us with, %.1f us added; "
			 "%d rounds each (%d trials of %d, off and on in turn, the clock moved a quarter second a round). (B) one round "
			 "straight after a gear change: median %.1f us, largest %.1f us, of %d changes."),
		OffMedian, OnMedian, OnMedian - OffMedian, OffMean, OnMean, OnMean - OffMean, Off.Num(), Trials, RoundsPerTrial,
		Median(AfterAChange), Largest(AfterAChange), AfterAChange.Num());
	AddInfo(Line);
	UE_LOG(LogTemp, Display, TEXT("%s"), *Line);
	return TestTrue(TEXT("it measured"), Off.Num() == Trials * RoundsPerTrial && On.Num() == Trials * RoundsPerTrial
										 && AfterAChange.Num() == Trials);
}

#endif // WITH_AUTOMATION_TESTS
