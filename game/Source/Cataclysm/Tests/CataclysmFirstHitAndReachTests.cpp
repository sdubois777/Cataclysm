// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE NEW-CODE DRAWBACKS' SLICE 6: THE FIRST HIT AND THE REACH. Two of the drawbacks the owner approved on 2026-12-18,
 * planned in `.claude/windows/drawbacks_new_code/plan.md` (Q5, Q6, Q13) and ruled by the coordinating session the same
 * day (F1-F6 of the slice's own plan, all as recommended):
 *   D2-2 "Your first hit against each enemy deals no damage"     `first_hit_deals_no_damage`, a flag
 *   D3-2 "Your melee skills reach 50-100 centimetres less far"   `melee_reach_centimetres` at -50 to -100
 *
 * HAND-BUILT ROWS, ON PURPOSE, as in every new-code drawbacks slice: no design workbook row is written until all
 * fourteen land in one workbook slice, so each test gives its character the stat directly.
 *
 * THE FIRST-HIT TESTS USE A REAL PLAYER CHARACTER ON A REAL PLAYER STATE and real creatures, so the blow's instigator
 * is the character, its ability system the player state's, and the key the enemy is marked under is the one play
 * writes (`UCataclysmCombatEvents::AttackerOf`). Critical strikes and evasion are pinned off, so one blow's figure can
 * be compared with another's.
 */
namespace CataclysmFirstHitAndReachTest
{
	constexpr float M = 100.0f;

	/** What the test characters' weapons deal, so a dealt blow is never zero. */
	constexpr float WeaponDamage = 100.0f;

	/** One flat row of a stat, scoped to melee skills when `bMelee`, as the reach rows are. */
	struct FRow
	{
		const TCHAR* Stat = nullptr;
		float Value = 0.0f;
		bool bMelee = false;
	};

	/** Give `System` these rows, as worn items' rows would be recorded. Two rows on one stat are two modifiers. */
	void Hold(UCataclysmAbilitySystemComponent* System, std::initializer_list<FRow> Rows)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const FRow& Row : Rows)
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::Enchantment;
			Flat.Value = Row.Value;
			if (Row.bMelee)
			{
				Flat.RequiredTags.AddTag(UCataclysmDamageCalculation::MeleeTag());
			}
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Row.Stat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Flat);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** A player character on a player state, with a weapon and plenty of health. The burn tests' wearer. */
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
				AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(),
													   WeaponDamage);
				AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(),
													   100000.0f);
				AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			}
		}

		bool IsComplete() const { return Character && AbilitySystem; }

		float Health() const
		{
			return AbilitySystem ? AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
								 : 0.0f;
		}

		/** The wearer's blow on `On`, as a skill's hit is dealt, and what it reported. */
		float Hit(AActor* On, FCataclysmDamageResult& Resolved,
				  const FCataclysmHitDelivery& Delivery = FCataclysmHitDelivery()) const
		{
			return UCataclysmSkillEffects::ApplyHit(Character, On, 100.0f, FGameplayTagContainer(), Delivery,
													&Resolved);
		}
	};

	/** A creature of the monsters' team standing here, with plenty of health. */
	ACataclysmEnemyCharacter* CreatureAt(UWorld* World, const FVector& At)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(At, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(10000.0f);
		}
		return Made;
	}

	float HealthOf(const AActor* Who)
	{
		const UAbilitySystemComponent* System = IsValid(Who) ? UCataclysmTargeting::AbilitySystemOf(Who) : nullptr;
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
	}

	/** Whether `Struck` holds a hit of `Wearer`'s as having got through to it: the first hit on it is used up. */
	bool Marked(const AActor* Struck, const FWearer& Wearer)
	{
		const UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Struck));
		return System && System->WasHitBy(Wearer.AbilitySystem);
	}

	/** A world with begun play and an announcer, critical strikes and evasion pinned off for the caller's scope. */
	UWorld* MakeWorld() { return CataclysmTestWorld::MakeWorldThatHasBegunPlay(); }

	/** An actor a sphere overlap can find, carrying health, mana and a weapon. The skill tests' fighter. */
	struct FFighter
	{
		FFighter(UWorld* World, const FVector& Where)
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
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);

			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), WeaponDamage);
		}

		~FFighter()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value)
		{
			AbilitySystem->SetNumericAttributeBase(Attribute, Value);
		}

		float Health() const
		{
			return AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** Grant a template into a slot at level 100 and return its live instance, as the skill tests do. */
	template <typename T>
	T* GrantSkill(FFighter& Caster, ECataclysmAbilitySlot Slot, const FString& ParamText,
				  const FString& TagCell = FString())
	{
		const FGameplayAbilitySpecHandle Handle =
			Caster.AbilitySystem->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Caster.Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Instance)
		{
			Instance->SkillName = TEXT("Test Skill");
			Instance->Params = UCataclysmSkillShapes::ParseParams(ParamText);
			Instance->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagCell);
		}
		return Instance;
	}

	bool Activate(FFighter& Caster, UGameplayAbility* Ability)
	{
		return Ability && Caster.AbilitySystem->TryActivateAbility(
			Ability->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	}

	const TCHAR* const FirstHit = UCataclysmSkillEffects::FirstHitDealsNoDamageStat;
	const TCHAR* const ReachCm = UCataclysmSkillTemplate::MeleeReachCentimetresStat;
	const TCHAR* const ReachMetres = UCataclysmSkillTemplate::MeleeReachMetresStat;
}

// --------------------------------------------------------------------------------------------------------------------
// D2-2 "Your first hit against each enemy deals no damage"
// --------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstHitRefusedTest,
	"Cataclysm.FirstHitAndReach.TheFirstHitOnEachEnemyDealsNothingAndMarksItAndTheNextIsDealtInFull",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFirstHitRefusedTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHitAndReachTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);

	// CONTROL: A PLAIN PLAYER'S FIRST BLOW, the figure the wearer's second blow must match.
	float PlainFirst = 0.0f;
	{
		UWorld* World = MakeWorld();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FWearer Plain(World);
		ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(2 * M, 0, 0));
		if (!TestTrue(TEXT("set-up: a plain player and a creature"), Plain.IsComplete() && Enemy))
		{
			return false;
		}
		FCataclysmDamageResult Resolved;
		const float Before = HealthOf(Enemy);
		Plain.Hit(Enemy, Resolved);
		PlainFirst = Before - HealthOf(Enemy);
		TestTrue(TEXT("a plain player's first blow takes health"), PlainFirst > 0.0f);
	}

	UWorld* World = MakeWorld();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FWearer Wearer(World);
	ACataclysmEnemyCharacter* First = CreatureAt(World, FVector(2 * M, 0, 0));
	ACataclysmEnemyCharacter* Second = CreatureAt(World, FVector(-2 * M, 0, 0));
	if (!TestTrue(TEXT("set-up: the wearer and two creatures"), Wearer.IsComplete() && First && Second))
	{
		return false;
	}
	Hold(Wearer.AbilitySystem, {{FirstHit, 1.0f}});

	FCataclysmDamageResult Resolved;
	const float FirstBefore = HealthOf(First);
	TestEqual(TEXT("the wearer's first blow on an enemy deals nothing"), Wearer.Hit(First, Resolved), 0.0f);
	TestTrue(TEXT("and reads as a blow that landed on nothing"), Resolved.bEvaded);
	TestEqual(TEXT("and takes no health"), HealthOf(First), FirstBefore, 0.01f);
	TestTrue(TEXT("and the enemy is marked as struck by the wearer"), Marked(First, Wearer));

	Wearer.Hit(First, Resolved);
	TestFalse(TEXT("the second blow is not refused"), Resolved.bEvaded);
	TestEqual(TEXT("and takes what a plain player's first blow takes"), FirstBefore - HealthOf(First), PlainFirst,
			  0.5f);

	const float SecondBefore = HealthOf(Second);
	TestEqual(TEXT("a second enemy's first blow deals nothing too"), Wearer.Hit(Second, Resolved), 0.0f);
	TestEqual(TEXT("and takes no health from it"), HealthOf(Second), SecondBefore, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstHitStrikeTest,
	"Cataclysm.FirstHitAndReach.AStrikesFirstUseOnAnEnemyTakesNothingAndTheNextUseTakesHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFirstHitStrikeTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHitAndReachTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);

	// THROUGH A REAL SKILL'S USE, so the blow goes the way play deals it: the strike's sweep, `HitEveryTarget`, then
	// `ApplyHit`. Two strikes in two slots, so neither waits on the other's cooldown. CONTROL: without the row the
	// first use takes health.
	const auto TakenByEachUse = [this](bool bHeld, float& FirstUse, float& SecondUse)
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FFighter Caster(World, FVector::ZeroVector);
		FFighter Enemy(World, FVector(2 * M, 0, 0));
		if (bHeld)
		{
			Hold(Caster.AbilitySystem, {{FirstHit, 1.0f}});
		}
		UCataclysmStrikeSkill* One =
			GrantSkill<UCataclysmStrikeSkill>(Caster, ECataclysmAbilitySlot::Heavy, TEXT("Radius=3; Angle=360"));
		UCataclysmStrikeSkill* Two =
			GrantSkill<UCataclysmStrikeSkill>(Caster, ECataclysmAbilitySlot::Special, TEXT("Radius=3; Angle=360"));
		const float Before = Enemy.Health();
		TestTrue(TEXT("set-up: the first strike is used"), Activate(Caster, One));
		const float AfterOne = Enemy.Health();
		TestTrue(TEXT("set-up: the second strike is used"), Activate(Caster, Two));
		FirstUse = Before - AfterOne;
		SecondUse = AfterOne - Enemy.Health();
	};

	float PlainFirst = 0.0f;
	float PlainSecond = 0.0f;
	TakenByEachUse(false, PlainFirst, PlainSecond);
	TestTrue(TEXT("without the row the first use takes health"), PlainFirst > 0.0f);

	float WornFirst = 0.0f;
	float WornSecond = 0.0f;
	TakenByEachUse(true, WornFirst, WornSecond);
	TestEqual(TEXT("with the row the first use takes no health"), WornFirst, 0.0f, 0.01f);
	TestTrue(TEXT("and the second use takes health"), WornSecond > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstHitMarkedByTickTest,
	"Cataclysm.FirstHitAndReach.ATickAndABlowReturnedLeaveTheFirstHitUnusedAndADirectBlowUsesItUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFirstHitMarkedByTickTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHitAndReachTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);

	UWorld* World = MakeWorld();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FWearer Wearer(World);
	ACataclysmEnemyCharacter* Ticked = CreatureAt(World, FVector(2 * M, 0, 0));
	ACataclysmEnemyCharacter* Pulsed = CreatureAt(World, FVector(-2 * M, 0, 0));
	ACataclysmEnemyCharacter* Answered = CreatureAt(World, FVector(0, 2 * M, 0));
	if (!TestTrue(TEXT("set-up: the wearer and three creatures"), Wearer.IsComplete() && Ticked && Pulsed && Answered))
	{
		return false;
	}
	Hold(Wearer.AbilitySystem, {{FirstHit, 1.0f}});

	// A TICK IS NOT A HIT (Q6), so it is dealt, and since 2026-12-23 it leaves the first hit unused.
	FCataclysmDamageResult Resolved;
	FCataclysmHitDelivery Tick;
	Tick.bIsDamageOverTime = true;
	TestTrue(TEXT("a tick of the wearer's is dealt"), Wearer.Hit(Ticked, Resolved, Tick) > 0.0f);
	TestFalse(TEXT("**and does not use the first hit up**"), Marked(Ticked, Wearer));
	TestEqual(TEXT("**so the wearer's first hit on it is the one refused**"), Wearer.Hit(Ticked, Resolved), 0.0f, 0.001f);
	TestTrue(TEXT("and the next is dealt"), Wearer.Hit(Ticked, Resolved) > 0.0f);

	// NOR IS A BLOW RETURNED FOR A BLOW TAKEN, unless Reciprocity makes it strike as a hit, which leaves it able to crit.
	FCataclysmHitDelivery Returned;
	Returned.bIsRetaliation = true;
	Returned.bCannotCriticallyStrike = true;
	TestTrue(TEXT("a blow returned is dealt"), Wearer.Hit(Answered, Resolved, Returned) > 0.0f);
	TestFalse(TEXT("**and does not use the first hit up**"), Marked(Answered, Wearer));
	Returned.bCannotCriticallyStrike = false;
	TestEqual(TEXT("**one that strikes as a hit is a first hit, and is refused**"), Wearer.Hit(Answered, Resolved, Returned),
			  0.0f, 0.001f);
	TestTrue(TEXT("and uses it up"), Marked(Answered, Wearer));

	// A DIRECT BLOW (`ApplyDirectDamage`), as a minion's is under Conduit, never reaches `ApplyHit`.
	const float PulsedBefore = HealthOf(Pulsed);
	UCataclysmSkillEffects::ApplyDirectDamage(Wearer.Character, Pulsed, 50.0f);
	TestTrue(TEXT("a direct blow of the wearer's takes health"), HealthOf(Pulsed) < PulsedBefore - 0.01f);
	TestTrue(TEXT("and marks the enemy"), Marked(Pulsed, Wearer));
	TestTrue(TEXT("so the wearer's first hit on it is dealt"), Wearer.Hit(Pulsed, Resolved) > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstHitBonusIsAHitsTest,
	"Cataclysm.FirstHitAndReach.NoTickAndNoBlowReturnedHasTheFirstHitsBonusAndTheHitAfterThemHasIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your first hit against each enemy in a combat ignores all resistances", as its row is written: 100 penetration while the
 * target is not yet struck. The creature resists half of everything.
 */
bool FCataclysmFirstHitBonusIsAHitsTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHitAndReachTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	UWorld* World = MakeWorld();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FWearer Wearer(World);
	ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(2 * M, 0, 0));
	if (!TestTrue(TEXT("set-up: the wearer and a creature"), Wearer.IsComplete() && Enemy))
	{
		return false;
	}
	Enemy->GetAbilitySystemComponent()->SetNumericAttributeBase(
		UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 50.0f);

	FCataclysmHitDelivery Hit;
	FCataclysmHitDelivery Tick;
	Tick.bIsDamageOverTime = true;
	FCataclysmHitDelivery Returned;
	Returned.bIsRetaliation = true;
	Returned.bCannotCriticallyStrike = true;
	const auto Takes = [&Wearer, Enemy](const FCataclysmHitDelivery& Delivery)
	{
		const float Before = HealthOf(Enemy);
		UCataclysmSkillEffects::ApplyDirectDamage(Wearer.Character, Enemy, 100.0f, Delivery);
		return Before - HealthOf(Enemy);
	};
	const float PlainTick = Takes(Tick);
	const float PlainReturned = Takes(Returned);
	if (!TestTrue(TEXT("set-up: each is resisted, and neither used the first hit up"),
				  PlainTick > 0.0f && PlainTick < 90.0f && PlainReturned > 0.0f && !Marked(Enemy, Wearer)))
	{
		return false;
	}

	FCataclysmStatModifier Row;
	Row.Bucket = ECataclysmStatBucket::Flat;
	Row.Source = ECataclysmModifierSource::Enchantment;
	Row.Value = 100.0f;
	Row.Condition = ECataclysmStatCondition::TargetNotYetStruckByYou;
	TMap<FName, FCataclysmStatInputs> Inputs;
	Inputs.FindOrAdd(FName(TEXT("penetration"))).Modifiers = {Row};
	Wearer.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

	TestEqual(TEXT("**a tick on an enemy never hit takes no more with the row**"), Takes(Tick), PlainTick, 0.01f);
	TestEqual(TEXT("**nor does a blow returned**"), Takes(Returned), PlainReturned, 0.01f);
	const float First = Takes(Hit);
	const float Second = Takes(Hit);
	TestTrue(*FString::Printf(TEXT("**the first hit after them has the bonus** (%.1f, the second %.1f)"), First, Second),
			 First > Second + 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstHitMinionTest,
	"Cataclysm.FirstHitAndReach.AMinionsBlowMarksTheEnemyForTheWearerOnlyUnderConduit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFirstHitMinionTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHitAndReachTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);

	// A MINION'S BLOW IS THE MINION'S OWN unless its summoner holds Conduit (`UCataclysmCombatEvents::AttackerOf`), and
	// it is dealt by `ApplyDirectDamage`, as `ACataclysmMinion` deals its swing. So it is never refused (Q6), and it uses
	// the wearer's first hit up only under Conduit, when it counts as the wearer's.
	const auto WearersHitAfterTheMinions = [this](bool bConduit, float& MinionTook, float& WearerDealt)
	{
		MinionTook = 0.0f;
		WearerDealt = -1.0f;
		UWorld* World = MakeWorld();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FWearer Wearer(World);
		ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(2 * M, 0, 0));
		if (!TestTrue(TEXT("set-up: the wearer and a creature"), Wearer.IsComplete() && Enemy))
		{
			return;
		}
		if (bConduit)
		{
			Hold(Wearer.AbilitySystem, {{FirstHit, 1.0f}, {TEXT("minion_hits_count_as_yours"), 1.0f}});
		}
		else
		{
			Hold(Wearer.AbilitySystem, {{FirstHit, 1.0f}});
		}
		ACataclysmMinion* Minion = ACataclysmMinion::Spawn(Wearer.Character, FVector(0, 2 * M, 0),
														   /*Lifetime=*/60.0f, /*bBurns=*/false);
		ON_SCOPE_EXIT
		{
			if (IsValid(Minion))
			{
				Minion->Destroy();
			}
		};
		if (!TestNotNull(TEXT("set-up: the wearer's minion"), Minion)
			|| !TestTrue(TEXT("set-up: its blows count as the wearer's only with Conduit"),
						 ACataclysmMinion::HitsCountAsTheSummoners(Minion) == bConduit))
		{
			return;
		}
		const float Before = HealthOf(Enemy);
		UCataclysmSkillEffects::ApplyDirectDamage(Minion, Enemy, 50.0f);
		MinionTook = Before - HealthOf(Enemy);
		FCataclysmDamageResult Resolved;
		WearerDealt = Wearer.Hit(Enemy, Resolved);
	};

	float MinionTook = 0.0f;
	float WearerDealt = 0.0f;
	WearersHitAfterTheMinions(false, MinionTook, WearerDealt);
	TestTrue(TEXT("without Conduit the minion's blow takes health"), MinionTook > 0.0f);
	TestEqual(TEXT("and the wearer's first hit after it still deals nothing"), WearerDealt, 0.0f);

	WearersHitAfterTheMinions(true, MinionTook, WearerDealt);
	TestTrue(TEXT("with Conduit the minion's blow takes health"), MinionTook > 0.0f);
	TestTrue(TEXT("and the wearer's first hit after it is dealt, because the minion's blow was the wearer's"),
			 WearerDealt > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstHitRowsAnswerTest,
	"Cataclysm.FirstHitAndReach.ARowsAnswerToAnEventIsDealtAndDoesNotUseTheFirstHitUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFirstHitRowsAnswerTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHitAndReachTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);

	// ONE OF THE BLOWS THE VITAL ATTRIBUTE SET DOES NOT RECORD AS A FIRST BLOW (ruled 2026-10-07): a worn row's answer to
	// an event. The check must treat it as that set does, so it is neither refused nor marks the enemy
	// (`FCataclysmHitDelivery::MayMarkItsTarget`).
	UWorld* World = MakeWorld();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FWearer Wearer(World);
	ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(2 * M, 0, 0));
	if (!TestTrue(TEXT("set-up: the wearer and a creature"), Wearer.IsComplete() && Enemy))
	{
		return false;
	}
	Hold(Wearer.AbilitySystem, {{FirstHit, 1.0f}});

	FCataclysmDamageResult Resolved;
	FCataclysmHitDelivery Answer;
	Answer.bIsARowsAnswerToAnEvent = true;
	TestTrue(TEXT("a row's answer to an event is dealt"), Wearer.Hit(Enemy, Resolved, Answer) > 0.0f);
	TestFalse(TEXT("and does not mark the enemy"), Marked(Enemy, Wearer));
	TestEqual(TEXT("so the wearer's first hit after it deals nothing"), Wearer.Hit(Enemy, Resolved), 0.0f);
	TestTrue(TEXT("and the hit after that is dealt"), Wearer.Hit(Enemy, Resolved) > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstHitHeldFastTest,
	"Cataclysm.FirstHitAndReach.PressingHeldFastWithItsRowLeavesTheFirstHitForTheBasicAttack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The way play goes: "Using Held Fast strikes every enemy within 5 meters" and "Your first hit against each enemy ignores all
 * resistances" are worn, Held Fast is pressed, and then the basic attack is. Until 2026-12-23 the row's blow used the first hit
 * up on every enemy in the circle. The creature resists half of everything.
 */
bool FCataclysmFirstHitHeldFastTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHitAndReachTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);

	// What the basic attack takes from the enemy after Held Fast has been pressed, with the first hit's bonus worn or not.
	const auto TakenByTheBasicAttack = [this](bool bBonus) -> float
	{
		UWorld* World = MakeWorld();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return 0.0f;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FWearer Wearer(World);
		ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(1.5f * M, 0, 0));
		if (!TestTrue(TEXT("set-up: the wearer and a creature"), Wearer.IsComplete() && Enemy))
		{
			return 0.0f;
		}
		// NO CLIP, so the basic attack lands where its use starts.
		Wearer.Character->GetMesh()->SetAnimInstanceClass(nullptr);
		Wearer.AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
		Wearer.AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		Enemy->GetAbilitySystemComponent()->SetNumericAttributeBase(
			UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 50.0f);

		const auto Grant = [&Wearer](UClass* Class, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags)
		{
			const FGameplayAbilitySpecHandle Handle =
				Wearer.AbilitySystem->GiveAbilityInSlot(Class, Slot, /*Level=*/1, Wearer.Character);
			const FGameplayAbilitySpec* Spec = Wearer.AbilitySystem->FindAbilitySpecFromHandle(Handle);
			UCataclysmSkillTemplate* Made = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
			if (Made)
			{
				Made->Params = UCataclysmSkillShapes::ParseParams(Cell);
				Made->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			}
			return Made;
		};
		UCataclysmSkillTemplate* HeldFast = Grant(UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support,
			TEXT("Duration=10; Interval=1; Radius=12; Burn=1; MoreDamagePer=10; ScalingSource=Pinned"),
			TEXT("Item.Weapon.Spear, Element.Demonic, Type.Buff, Slot.Support"));
		UCataclysmSkillTemplate* Basic = Grant(UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::BasicAttack,
			TEXT("Radius=2.5; Angle=120; MaxTargets=1"), TEXT("Type.Melee"));
		if (!TestTrue(TEXT("set-up: Held Fast and a basic attack"), HeldFast && Basic))
		{
			return 0.0f;
		}

		// "Using Held Fast strikes every enemy within 5 meters for 60%-100% weapon damage", at its top, as its row is written.
		FCataclysmPoolAction Nova;
		Nova.Event = FName(TEXT("skill_use"));
		Nova.Pool = FName(UCataclysmAbilitySystemComponent::SmiteNearbyAction);
		Nova.Nearby = ECataclysmNearbyAction::Smite;
		Nova.Percent = 100.0f;
		Nova.TriggerKey = FName(TEXT("First_hit_test:Held_Fast"));
		Nova.RequiredTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Item.Weapon.Spear, Element.Demonic, Slot.Support"));
		Wearer.AbilitySystem->SetPoolActions({Nova});
		if (bBonus)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = 100.0f;
			Row.Condition = ECataclysmStatCondition::TargetNotYetStruckByYou;
			TMap<FName, FCataclysmStatInputs> Inputs;
			Inputs.FindOrAdd(FName(TEXT("penetration"))).Modifiers = {Row};
			Wearer.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}
		int32 FirstHits = 0;
		Wearer.AbilitySystem->OnActionEvent.AddLambda([&FirstHits](FName Raised)
		{
			FirstHits += Raised == FName(TEXT("first_hit_dealt")) ? 1 : 0;
		});

		const auto TakenBy = [&Wearer, Enemy, this](const UCataclysmSkillTemplate* Skill)
		{
			const float Before = HealthOf(Enemy);
			TestTrue(TEXT("set-up: the skill is used"), Wearer.AbilitySystem->TryActivateAbility(
				Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false));
			return Before - HealthOf(Enemy);
		};
		TestTrue(TEXT("set-up: Held Fast's row strikes the enemy"), TakenBy(HeldFast) > 0.0f);
		TestFalse(TEXT("**which leaves the first hit on it unused**"), Marked(Enemy, Wearer));
		TestEqual(TEXT("and announces no first hit"), FirstHits, 0);
		const UCataclysmAbilitySystemComponent* Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Enemy));
		TestTrue(TEXT("though the wearer has damaged it a moment ago"),
				 Theirs && Theirs->SecondsSinceStruckBy(Wearer.AbilitySystem) >= 0.0f);

		const float Taken = TakenBy(Basic);
		TestEqual(TEXT("**the basic attack after it is announced as the first hit**"), FirstHits, 1);
		TestTrue(TEXT("and uses it up"), Marked(Enemy, Wearer));
		return Taken;
	};

	const float Plain = TakenByTheBasicAttack(/*bBonus=*/false);
	const float WithTheBonus = TakenByTheBasicAttack(/*bBonus=*/true);
	TestTrue(*FString::Printf(TEXT("**and it has the bonus** (%.1f, without the row %.1f)"), WithTheBonus, Plain),
			 Plain > 0.0f && WithTheBonus > Plain * 1.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstHitRetaliationTest,
	"Cataclysm.FirstHitAndReach.ARefusedFirstHitDrawsNoRetaliationAndTheSecondHitDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFirstHitRetaliationTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHitAndReachTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);

	// THE REFUSED HIT SETS NOTHING OFF (Q5, F1), the defender's side included: thorns answer a blow that got through.
	UWorld* World = MakeWorld();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FWearer Wearer(World);
	ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(2 * M, 0, 0));
	UAbilitySystemComponent* EnemySystem = Enemy ? UCataclysmTargeting::AbilitySystemOf(Enemy) : nullptr;
	if (!TestTrue(TEXT("set-up: the wearer and a creature"), Wearer.IsComplete() && EnemySystem))
	{
		return false;
	}
	EnemySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetRetaliationAttribute(), 100.0f);
	Hold(Wearer.AbilitySystem, {{FirstHit, 1.0f}});

	FCataclysmDamageResult Resolved;
	const float BeforeFirst = Wearer.Health();
	Wearer.Hit(Enemy, Resolved);
	TestEqual(TEXT("the refused first hit costs the wearer no health"), Wearer.Health(), BeforeFirst, 0.01f);
	const float BeforeSecond = Wearer.Health();
	Wearer.Hit(Enemy, Resolved);
	TestTrue(TEXT("and the second hit draws the creature's retaliation"), Wearer.Health() < BeforeSecond - 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstHitAnnouncedTest,
	"Cataclysm.FirstHitAndReach.ARefusedFirstHitIsAnnouncedToNobodyAndTheNextHitIsNotAFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFirstHitAnnouncedTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHitAndReachTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);

	// WHY NO "FIRST HIT" ROW EVER ACTS FOR THE WEARER (F1): the refused blow is not announced, so no `first_hit_dealt`
	// is raised for it, and the next blow's announcement says it is not the wearer's first on that enemy. A row on
	// `target_not_yet_struck_by_you` reads the same record (`WasHitBy`), which the first test shows is written.
	// CONTROL: a plain player's first blow is announced as its first.
	struct FHeard
	{
		int32 Notices = 0;
		bool bLastWasFirst = false;
	};
	const auto Listen = [](UWorld* World, const AActor* Attacker, const AActor* Target, FHeard& Heard)
	{
		UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
		return Events ? Events->OnHit.AddLambda([Attacker, Target, &Heard](const FCataclysmHitNotice& Notice)
		{
			if (Notice.Attacker == Attacker && Notice.Target == Target)
			{
				++Heard.Notices;
				Heard.bLastWasFirst = Notice.bFirstFromAttacker;
			}
		}) : FDelegateHandle();
	};

	{
		UWorld* World = MakeWorld();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FWearer Plain(World);
		ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(2 * M, 0, 0));
		FHeard Heard;
		if (!TestTrue(TEXT("set-up: a plain player and a creature"), Plain.IsComplete() && Enemy)
			|| !TestTrue(TEXT("set-up: listening"), Listen(World, Plain.Character, Enemy, Heard).IsValid()))
		{
			return false;
		}
		FCataclysmDamageResult Resolved;
		Plain.Hit(Enemy, Resolved);
		TestEqual(TEXT("a plain player's first blow is announced"), Heard.Notices, 1);
		TestTrue(TEXT("as its first on that enemy"), Heard.bLastWasFirst);
	}

	UWorld* World = MakeWorld();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FWearer Wearer(World);
	ACataclysmEnemyCharacter* Enemy = CreatureAt(World, FVector(2 * M, 0, 0));
	FHeard Heard;
	if (!TestTrue(TEXT("set-up: the wearer and a creature"), Wearer.IsComplete() && Enemy)
		|| !TestTrue(TEXT("set-up: listening"), Listen(World, Wearer.Character, Enemy, Heard).IsValid()))
	{
		return false;
	}
	Hold(Wearer.AbilitySystem, {{FirstHit, 1.0f}});

	FCataclysmDamageResult Resolved;
	Wearer.Hit(Enemy, Resolved);
	TestEqual(TEXT("the wearer's refused first hit is not announced"), Heard.Notices, 0);
	Wearer.Hit(Enemy, Resolved);
	TestEqual(TEXT("the second hit is announced"), Heard.Notices, 1);
	TestFalse(TEXT("and not as the wearer's first on that enemy"), Heard.bLastWasFirst);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// D3-2 "Your melee skills reach 50-100 centimetres less far"
// --------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShortReachStrikeTest,
	"Cataclysm.FirstHitAndReach.AShortenedReachIsTakenOffAMeleeStrikeDownToHalfItsStatedReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShortReachStrikeTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHitAndReachTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// THE SHORTEST MELEE REACH IN THE DATA, 1.5 m (the dagger's and fist's basic attacks, the dagger's and spear's
	// Heavies), and the commonest, 2.5 m. Each fighter holds its own rows, so each reach is read on its own.
	const auto Reach = [this, World](const TCHAR* Radius, std::initializer_list<FRow> Rows)
	{
		FFighter Caster(World, FVector::ZeroVector);
		Hold(Caster.AbilitySystem, Rows);
		UCataclysmStrikeSkill* Strike =
			GrantSkill<UCataclysmStrikeSkill>(Caster, ECataclysmAbilitySlot::Special, Radius, TEXT("Type.Melee"));
		return TestNotNull(TEXT("set-up: a melee strike"), Strike) ? Strike->ScaledRadiusCm() : -1.0f;
	};

	TestEqual(TEXT("CONTROL: with no row a 1.5 m strike reaches 150 cm"), Reach(TEXT("Radius=1.5"), {}), 150.0f,
			  0.01f);
	TestEqual(TEXT("at -50 cm it reaches 100 cm"), Reach(TEXT("Radius=1.5"), {{ReachCm, -50.0f, true}}), 100.0f, 0.01f);
	TestEqual(TEXT("at -100 cm it reaches 75 cm, half its stated reach, not 50"),
			  Reach(TEXT("Radius=1.5"), {{ReachCm, -100.0f, true}}), 75.0f, 0.01f);
	TestEqual(TEXT("two rows of -100 cm on a 2.5 m strike leave 125 cm, half its stated reach, not 50"),
			  Reach(TEXT("Radius=2.5"), {{ReachCm, -100.0f, true}, {ReachCm, -100.0f, true}}), 125.0f, 0.01f);
	TestEqual(TEXT("one row of -100 cm on a 2.5 m strike is above the floor: 150 cm"),
			  Reach(TEXT("Radius=2.5"), {{ReachCm, -100.0f, true}}), 150.0f, 0.01f);
	TestEqual(TEXT("Overreach's 2 m with -100 cm: a 1.5 m strike reaches 250 cm"),
			  Reach(TEXT("Radius=1.5"), {{ReachMetres, 2.0f, true}, {ReachCm, -100.0f, true}}), 250.0f, 0.01f);
	TestEqual(TEXT("the reach benefit's +100 cm with -100 cm cancel: 150 cm"),
			  Reach(TEXT("Radius=1.5"), {{ReachCm, 100.0f, true}, {ReachCm, -100.0f, true}}), 150.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShortReachBasicTest,
	"Cataclysm.FirstHitAndReach.AShortenedReachShortensTheBasicAttackAndItsWalkTheSameWay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShortReachBasicTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHitAndReachTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// F4: THE ROW SHORTENS THE BASIC ATTACK, as its mirrored benefit lengthens it. Read both ways: the swing
	// (`ScaledRadiusCm`) and the reach the click's walk stops at (`UCataclysmBasicAttack::ReachCmOf`), which must agree.
	struct FRead
	{
		float Swing = -1.0f;
		float Walk = -1.0f;
	};
	const auto Read = [this, World](float Centimetres)
	{
		FRead Out;
		FFighter Caster(World, FVector::ZeroVector);
		if (Centimetres != 0.0f)
		{
			Hold(Caster.AbilitySystem, {{ReachCm, Centimetres, true}});
		}
		UCataclysmStrikeSkill* Basic = GrantSkill<UCataclysmStrikeSkill>(
			Caster, ECataclysmAbilitySlot::BasicAttack, TEXT("Radius=1.5; Angle=120; MaxTargets=1"),
			TEXT("Type.Melee"));
		if (TestNotNull(TEXT("set-up: a dagger's basic attack"), Basic))
		{
			Out.Swing = Basic->ScaledRadiusCm();
			Out.Walk = UCataclysmBasicAttack::ReachCmOf(Caster.AbilitySystem);
		}
		return Out;
	};

	const FRead Plain = Read(0.0f);
	TestEqual(TEXT("CONTROL: the dagger's basic attack reaches 150 cm"), Plain.Walk, 150.0f, 0.01f);
	const FRead Fifty = Read(-50.0f);
	TestEqual(TEXT("at -50 cm the walk stops at 100 cm"), Fifty.Walk, 100.0f, 0.01f);
	TestEqual(TEXT("and the swing reaches 100 cm"), Fifty.Swing, 100.0f, 0.01f);
	const FRead Hundred = Read(-100.0f);
	TestEqual(TEXT("at -100 cm the walk stops at 75 cm, the floor"), Hundred.Walk, 75.0f, 0.01f);
	TestEqual(TEXT("and the swing reaches 75 cm"), Hundred.Swing, 75.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShortReachLeavesOthersTest,
	"Cataclysm.FirstHitAndReach.AShortenedReachLeavesOtherStrikesAndAnAreaReductionAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShortReachLeavesOthersTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHitAndReachTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FFighter Caster(World, FVector::ZeroVector);
	Hold(Caster.AbilitySystem, {{ReachCm, -100.0f, true}});
	UCataclysmStrikeSkill* Plain =
		GrantSkill<UCataclysmStrikeSkill>(Caster, ECataclysmAbilitySlot::Heavy, TEXT("Radius=1.5"));
	UCataclysmStrikeSkill* MeleeArea = GrantSkill<UCataclysmStrikeSkill>(
		Caster, ECataclysmAbilitySlot::Special, TEXT("Radius=2.5"), TEXT("Type.Melee, Type.AOE"));
	if (!TestNotNull(TEXT("set-up: a strike without the melee tag"), Plain)
		|| !TestNotNull(TEXT("set-up: a melee area strike"), MeleeArea))
	{
		return false;
	}
	TestEqual(TEXT("a strike without the melee tag keeps its 150 cm: the row is scoped to melee skills"),
			  Plain->ScaledRadiusCm(), 150.0f, 0.01f);

	// A MELEE AREA STRIKE (Backswing's shape) AT 40% AREA: 2.5 m becomes 100 cm, below the floor's 125 cm. The floor
	// never raises a reach something else set lower, so -100 cm leaves 100 cm, not 125 cm and not nothing.
	Caster.Set(UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(), 40.0f);
	TestEqual(TEXT("a 2.5 m melee area strike at 40% area with -100 cm keeps the 100 cm the area left it"),
			  MeleeArea->ScaledRadiusCm(), 100.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShortReachStillMeetsContactTest,
	"Cataclysm.FirstHitAndReach.TheShortestReachAtItsFloorStillStrikesAnEnemyStandingAgainstThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShortReachStillMeetsContactTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHitAndReachTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// F5'S CLAIM, MEASURED: a strike from the player's own body reaches the enemy's near edge
	// (`UCataclysmTargeting::IsBodyInCone` given `bToTheBodyEdge`, the owner's ruling of 2026-12-09). The player's body
	// is 42 cm and an ordinary creature's 48, so a creature standing against the player has its centre 90 cm away and
	// its near edge 42 cm away. The reach is read from a real 1.5 m melee strike with -100 cm.
	FFighter Caster(World, FVector::ZeroVector);
	Hold(Caster.AbilitySystem, {{ReachCm, -100.0f, true}});
	UCataclysmStrikeSkill* Dagger =
		GrantSkill<UCataclysmStrikeSkill>(Caster, ECataclysmAbilitySlot::Heavy, TEXT("Radius=1.5"), TEXT("Type.Melee"));
	if (!TestNotNull(TEXT("set-up: a 1.5 m melee strike"), Dagger))
	{
		return false;
	}
	const float Reach = Dagger->ScaledRadiusCm();
	constexpr float CreatureBody = 48.0f;
	const FVector Forward(1, 0, 0);
	TestTrue(TEXT("the shortened strike reaches a creature standing against the player"),
			 UCataclysmTargeting::IsBodyInCone(FVector::ZeroVector, Forward, FVector(42.0f + CreatureBody, 0, 0),
											   CreatureBody, Reach, 120.0f, /*bToTheBodyEdge=*/true));
	TestFalse(TEXT("and not one whose near edge is 1 m away"),
			  UCataclysmTargeting::IsBodyInCone(FVector::ZeroVector, Forward, FVector(100.0f + CreatureBody, 0, 0),
												CreatureBody, Reach, 120.0f, /*bToTheBodyEdge=*/true));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
