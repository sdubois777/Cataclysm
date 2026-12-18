// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE APPROVED DRAWBACKS THAT NEED NEW CODE. The owner approved all 22 proposed drawback rows on 2026-12-18 ("They all
 * seem good to me"); fourteen need code the game did not have, and the coordinating session ruled the plan for them the
 * same day (Q1-Q14 of `.claude/windows/drawbacks_new_code/plan.md`, all as recommended). These are its tests, a slice
 * at a time.
 *
 * HAND-BUILT ROWS, ON PURPOSE. The coordinator ruled that each code slice adds no design workbook rows, because the
 * workbook can be edited by one branch at a time; all fourteen rows land in one workbook slice later. So each test
 * gives its character the stat directly (`Hold`), with the value the approved row states or one chosen to make the
 * geometry plain.
 *
 * SLICE 1, THE USE RECORD. Three rows that need state kept for one use of a skill:
 *   D1-1 "Each of your skills hits at most one enemy per use"        `one_enemy_per_use`
 *   D1-2 "You cannot use the same skill twice in a row"              `same_skill_twice_refused`
 *   D3-4 "Your skills fire up to 15-30 degrees away from where you aim, at random"   `aim_offset_degrees`
 *
 * THE WORLD IS NEVER TICKED, as in `CataclysmSkillTemplateTests.cpp`, whose fighter these copy: a strike deals its
 * blows inside its activation, so what a use struck is read straight after it.
 */
namespace CataclysmNewCodeDrawbacksTest
{
	constexpr float M = 100.0f;

	/** What the test caster's weapon deals, so a blow's damage is never zero. */
	constexpr float WeaponDamage = 100.0f;

	UWorld* MakeWorld()
	{
		return UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	}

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

		/** Whether this fighter has lost health since `Before`. */
		bool WasStruck(float Before) const { return Health() < Before - 0.01f; }

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/**
	 * Give `Who` one flat row of `Stat`, as an item's drawback row would be recorded. Its whole stat line: each test
	 * here holds one stat at a time.
	 */
	void Hold(FFighter& Who, const TCHAR* Stat, float Value)
	{
		FCataclysmStatModifier Flat;
		Flat.Bucket = ECataclysmStatBucket::Flat;
		Flat.Source = ECataclysmModifierSource::GearAffix;
		Flat.Value = Value;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
		Line.Base = 0.0f;
		Line.Modifiers = {Flat};
		Who.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	}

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

	/** Whether `Skill` may be used now, asked as a press is: the ability's own check, with its own handle. */
	bool MayUse(const UGameplayAbility* Skill)
	{
		return Skill && Skill->CanActivateAbility(Skill->GetCurrentAbilitySpecHandle(), Skill->GetCurrentActorInfo());
	}
}

// --------------------------------------------------------------------------------------------------------------------
// D1-1 "Each of your skills hits at most one enemy per use"
// --------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneEnemyPerUseNearestTest,
	"Cataclysm.NewCodeDrawbacks.AUseWithTheOneEnemyRowStrikesOnlyTheNearestEnemyInReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmOneEnemyPerUseNearestTest::RunTest(const FString&)
{
	using namespace CataclysmNewCodeDrawbacksTest;

	UWorld* World = MakeWorld();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// A RING STRIKE WITH THREE ENEMIES IN REACH, at three distances, so "the nearest" (Q4) has one answer. The nearest
	// is listed last, so a strike that took the first one the search found would not pass by luck of the order.
	struct FStruck
	{
		bool bNear = false;
		bool bMiddle = false;
		bool bFar = false;
	};
	const auto Strike = [this, World](bool bHeld)
	{
		FStruck Out;
		FFighter Caster(World, FVector::ZeroVector);
		FFighter Far(World, FVector(0, 4 * M, 0));
		FFighter Middle(World, FVector(-3 * M, 0, 0));
		FFighter Near(World, FVector(2 * M, 0, 0));
		if (bHeld)
		{
			Hold(Caster, UCataclysmAbilitySystemComponent::OneEnemyPerUseStat, 1.0f);
		}
		UCataclysmStrikeSkill* Ring =
			GrantSkill<UCataclysmStrikeSkill>(Caster, ECataclysmAbilitySlot::Heavy, TEXT("Radius=5; Angle=360"));
		const float NearBefore = Near.Health();
		const float MiddleBefore = Middle.Health();
		const float FarBefore = Far.Health();
		TestTrue(TEXT("the ring strike is used"), Activate(Caster, Ring));
		Out.bNear = Near.WasStruck(NearBefore);
		Out.bMiddle = Middle.WasStruck(MiddleBefore);
		Out.bFar = Far.WasStruck(FarBefore);
		return Out;
	};

	// CONTROL FIRST: without the row the ring reaches all three, so the row's answer is the row's doing.
	const FStruck Plain = Strike(false);
	TestTrue(TEXT("without the row the ring strikes the nearest enemy"), Plain.bNear);
	TestTrue(TEXT("and the middle one"), Plain.bMiddle);
	TestTrue(TEXT("and the far one"), Plain.bFar);

	const FStruck One = Strike(true);
	TestTrue(TEXT("with the row the ring strikes the nearest enemy"), One.bNear);
	TestFalse(TEXT("and not the middle one"), One.bMiddle);
	TestFalse(TEXT("and not the far one"), One.bFar);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneEnemyPerUseBlowsTest,
	"Cataclysm.NewCodeDrawbacks.ABlowOfAUseThatStruckAnotherEnemyIsNotDealtAndANewUseOrATickIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmOneEnemyPerUseBlowsTest::RunTest(const FString&)
{
	using namespace CataclysmNewCodeDrawbacksTest;

	UWorld* World = MakeWorld();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// `ApplyHit` IS WHERE EVERY BLOW IS DEALT, a projectile's contact included, so its gate is driven directly here with
	// blows numbered as a use numbers them. What the blow reports is read too: a refused blow must read as one that
	// landed on nothing (`bEvaded`), which is what keeps its caller from laying a stated ailment or a burn.
	FFighter Caster(World, FVector::ZeroVector);
	FFighter First(World, FVector(2 * M, 0, 0));
	FFighter Second(World, FVector(-2 * M, 0, 0));
	Hold(Caster, UCataclysmAbilitySystemComponent::OneEnemyPerUseStat, 1.0f);

	const auto Blow = [&Caster](const FFighter& On, int32 Use, bool bTick, FCataclysmDamageResult& Resolved)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.UseNumber = Use;
		Delivery.bIsDamageOverTime = bTick;
		return UCataclysmSkillEffects::ApplyHit(Caster.Actor, On.Actor, 100.0f, FGameplayTagContainer(), Delivery,
												&Resolved);
	};

	FCataclysmDamageResult Resolved;
	const int32 UseOne = Caster.AbilitySystem->BeginAUse();
	TestTrue(TEXT("the use's first blow is dealt"), Blow(First, UseOne, false, Resolved) > 0.0f);
	TestTrue(TEXT("and names that enemy as the use's one"),
			 Caster.AbilitySystem->EnemyStruckInUse(UseOne) == First.Actor);

	TestEqual(TEXT("a blow of the same use on a second enemy deals nothing"), Blow(Second, UseOne, false, Resolved),
			  0.0f);
	TestTrue(TEXT("and reads as a blow that landed on nothing"), Resolved.bEvaded);

	TestTrue(TEXT("a second blow of the use on its one enemy is dealt"), Blow(First, UseOne, false, Resolved) > 0.0f);
	TestTrue(TEXT("a tick of damage over time on the second enemy is dealt: it is not a hit"),
			 Blow(Second, UseOne, true, Resolved) > 0.0f);

	const int32 UseTwo = Caster.AbilitySystem->BeginAUse();
	TestTrue(TEXT("a new use is numbered apart"), UseTwo != UseOne);
	TestTrue(TEXT("and its blow on the second enemy is dealt"), Blow(Second, UseTwo, false, Resolved) > 0.0f);
	TestTrue(TEXT("a blow of no use is never refused"), Blow(First, 0, false, Resolved) > 0.0f
		&& Blow(Second, 0, false, Resolved) > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneEnemyPerUseProjectileTest,
	"Cataclysm.NewCodeDrawbacks.AFiredProjectileCarriesTheNumberOfTheUseThatFiredIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmOneEnemyPerUseProjectileTest::RunTest(const FString&)
{
	using namespace CataclysmNewCodeDrawbacksTest;

	UWorld* World = MakeWorld();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// A PROJECTILE LANDS AFTER ITS USE, often after the next use has renumbered the skill, so it copies the number when
	// it is fired and every blow it deals carries that copy. This world is never ticked, so the shot is read in flight.
	FFighter Caster(World, FVector::ZeroVector);
	UCataclysmProjectileSkill* Shot = GrantSkill<UCataclysmProjectileSkill>(
		Caster, ECataclysmAbilitySlot::Special, TEXT("Range=12; Radius=1; Speed=1800; Pierce=99"),
		TEXT("Type.Projectile"));
	if (!TestTrue(TEXT("the projectile skill is used"), Activate(Caster, Shot)))
	{
		return false;
	}
	TestTrue(TEXT("the use was numbered"), Shot->UseNumber > 0);

	int32 Flying = 0;
	int32 Carried = -1;
	for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
	{
		++Flying;
		Carried = It->UseNumberItCarries();
	}
	TestEqual(TEXT("one shot is in flight"), Flying, 1);
	TestEqual(TEXT("and it carries the number of the use that fired it"), Carried, Shot->UseNumber);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOneEnemyPerUseLeftBehindTest,
	"Cataclysm.NewCodeDrawbacks.ATrapsTriggerAndAZonesPulseEachStrikeOnlyTheEnemyNearestThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmOneEnemyPerUseLeftBehindTest::RunTest(const FString&)
{
	using namespace CataclysmNewCodeDrawbacksTest;

	UWorld* World = MakeWorld();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// WHAT A USE LEAVES BEHIND, ruled by the coordinating session on 2026-12-18 as aura pulses were (Q4): each strike
	// event of it is its own use and strikes only the enemy nearest IT. Two of them, driven as the game drives them:
	//   A TRAP'S TRIGGER casts a copy of its skill from the trap's place (`ACataclysmMinion` calls
	//   `UCataclysmTriggeredSkill::Trigger` with the trap's location), so it is cast here the same way, from 10 m out.
	//   A ZONE'S PULSE is its `Sweep`, called here once, on the zone the same cast left.
	// Two enemies stand within reach of both, one 1 m beyond the place and one 2 m short of it. The one 2 m short is the
	// nearer TO THE PLAYER, so a choice measured from the player would pick the wrong one.
	const FVector Place(10 * M, 0, 0);
	struct FStruck
	{
		bool bByTheTrigger[2] = {false, false};
		bool bByThePulse[2] = {false, false};
		int32 NearerTheZone = -1;
		int32 Zones = 0;
	};
	const auto CastFromThePlace = [World, &Place](bool bHeld)
	{
		FStruck Out;
		FFighter Caster(World, FVector::ZeroVector);
		FFighter Beyond(World, Place + FVector(1 * M, 0, 0));
		FFighter Short(World, Place - FVector(2 * M, 0, 0));
		const FFighter* const Enemies[2] = {&Beyond, &Short};
		if (bHeld)
		{
			Hold(Caster, UCataclysmAbilitySystemComponent::OneEnemyPerUseStat, 1.0f);
		}

		FCataclysmWeaponSkill Nova;
		Nova.Slot = ECataclysmAbilitySlot::Heavy;
		Nova.Name = TEXT("A nova left behind");
		Nova.Shape = ECataclysmSkillShape::Strike;
		Nova.Params = UCataclysmSkillShapes::ParseParams(
			TEXT("Radius=4; Angle=360; GroundRadius=4; GroundDuration=6; GroundPercent=20"));

		const float Before[2] = {Beyond.Health(), Short.Health()};
		UCataclysmTriggeredSkill::Trigger(Caster.Actor, Nova, Place, /*DamageShare=*/1.0f, /*bPaysCost=*/false, &Place);
		for (int32 Each = 0; Each < 2; ++Each)
		{
			Out.bByTheTrigger[Each] = Enemies[Each]->WasStruck(Before[Each]);
		}

		ACataclysmGroundZone* Zone = nullptr;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			Zone = *It;
			++Out.Zones;
		}
		if (!Zone)
		{
			return Out;
		}
		const FVector ZoneAt = Zone->GetActorLocation();
		Out.NearerTheZone = FVector::DistSquared(ZoneAt, Beyond.Actor->GetActorLocation())
			< FVector::DistSquared(ZoneAt, Short.Actor->GetActorLocation()) ? 0 : 1;
		const float BeforePulse[2] = {Beyond.Health(), Short.Health()};
		Zone->Sweep();
		for (int32 Each = 0; Each < 2; ++Each)
		{
			Out.bByThePulse[Each] = Enemies[Each]->WasStruck(BeforePulse[Each]);
		}
		Zone->Destroy();
		return Out;
	};

	// CONTROL: without the row the cast and the pulse each strike both enemies.
	const FStruck Plain = CastFromThePlace(false);
	if (!TestEqual(TEXT("set-up: the cast left one zone"), Plain.Zones, 1))
	{
		return false;
	}
	TestTrue(TEXT("without the row the trigger strikes the enemy beyond the place"), Plain.bByTheTrigger[0]);
	TestTrue(TEXT("and the one short of it"), Plain.bByTheTrigger[1]);
	TestTrue(TEXT("and the pulse strikes the enemy beyond the place"), Plain.bByThePulse[0]);
	TestTrue(TEXT("and the one short of it"), Plain.bByThePulse[1]);

	const FStruck One = CastFromThePlace(true);
	TestTrue(TEXT("with the row the trigger strikes the enemy nearest the place it is cast from"), One.bByTheTrigger[0]);
	TestFalse(TEXT("and not the one nearer the player"), One.bByTheTrigger[1]);
	if (TestTrue(TEXT("set-up: the zone was found again"), One.NearerTheZone >= 0))
	{
		TestTrue(TEXT("the pulse strikes the enemy nearest the zone"), One.bByThePulse[One.NearerTheZone]);
		TestFalse(TEXT("and not the other"), One.bByThePulse[1 - One.NearerTheZone]);
	}
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// D1-2 "You cannot use the same skill twice in a row"
// --------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSameSkillTwiceTest,
	"Cataclysm.NewCodeDrawbacks.TheSameSkillIsRefusedUntilAnotherIsUsedAndABasicAttackBetweenDoesNotCount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSameSkillTwiceTest::RunTest(const FString&)
{
	using namespace CataclysmNewCodeDrawbacksTest;

	UWorld* World = MakeWorld();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// THREE SKILLS: a Heavy, which has no cooldown, so nothing but this row can refuse a second use of it; a Support to
	// use between; and a basic attack, which is not a skill use (Q1, ruled 2026-09-14) and must neither count nor clear.
	const auto UseHeavyThen = [this, World](bool bHeld, const TCHAR* Between, bool& bMayUseAgain, FString& Line)
	{
		FFighter Caster(World, FVector::ZeroVector);
		if (bHeld)
		{
			Hold(Caster, UCataclysmAbilitySystemComponent::SameSkillTwiceRefusedStat, 1.0f);
		}
		UCataclysmStrikeSkill* Heavy =
			GrantSkill<UCataclysmStrikeSkill>(Caster, ECataclysmAbilitySlot::Heavy, TEXT("Radius=2; Angle=90"));
		UCataclysmStrikeSkill* Support =
			GrantSkill<UCataclysmStrikeSkill>(Caster, ECataclysmAbilitySlot::Support, TEXT("Radius=2; Angle=90"));
		UCataclysmStrikeSkill* Basic =
			GrantSkill<UCataclysmStrikeSkill>(Caster, ECataclysmAbilitySlot::BasicAttack, TEXT("Radius=2; Angle=90"));
		TestTrue(TEXT("the Heavy may be used at first"), MayUse(Heavy));
		TestTrue(TEXT("and is used"), Activate(Caster, Heavy));
		if (FCString::Strcmp(Between, TEXT("support")) == 0)
		{
			TestTrue(TEXT("the Support is used between"), Activate(Caster, Support));
		}
		else if (FCString::Strcmp(Between, TEXT("basic")) == 0)
		{
			TestTrue(TEXT("the basic attack is used between"), Activate(Caster, Basic));
		}
		bMayUseAgain = MayUse(Heavy);
		Line = Heavy->PressRefusalLine(Caster.AbilitySystem);
	};

	bool bAgain = false;
	FString Line;
	const FString Said = TEXT("refused as the same skill twice in a row");

	// CONTROL: without the row the Heavy may be used again at once.
	UseHeavyThen(false, TEXT("nothing"), bAgain, Line);
	TestTrue(TEXT("without the row the Heavy may be used twice in a row"), bAgain);
	TestFalse(TEXT("and its refusal line says nothing of it"), Line.Contains(Said));

	UseHeavyThen(true, TEXT("nothing"), bAgain, Line);
	TestFalse(TEXT("with the row the Heavy is refused straight after its use"), bAgain);
	TestTrue(TEXT("and its refusal line says why"), Line.Contains(Said));

	UseHeavyThen(true, TEXT("basic"), bAgain, Line);
	TestFalse(TEXT("a basic attack between does not lift the refusal"), bAgain);

	UseHeavyThen(true, TEXT("support"), bAgain, Line);
	TestTrue(TEXT("another skill used between lifts it"), bAgain);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// D3-4 "Your skills fire up to 15-30 degrees away from where you aim, at random"
// --------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAimOffsetTest,
	"Cataclysm.NewCodeDrawbacks.AUsesAimIsTurnedByItsDrawnAngleAndABasicAttacksIsNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAimOffsetTest::RunTest(const FString&)
{
	using namespace CataclysmNewCodeDrawbacksTest;

	UWorld* World = MakeWorld();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// A NARROW STRIKE AIMED AT AN ENEMY IN FRONT, with a second enemy a quarter turn to the side. The aim is set with
	// the skill's clicked target, which `AimPoint` reads first, because a fighter with no controller has no cursor. A
	// 90 degree angle, not the row's 15-30, so the turned strike plainly misses the one and strikes the other; the
	// figure itself is the stat's, which the hand-built row supplies.
	struct FStruck
	{
		bool bFront = false;
		bool bSide = false;
	};
	const auto Strike = [this, World](ECataclysmAbilitySlot Slot, float Degrees, float Pin)
	{
		FStruck Out;
		const CataclysmTestWorld::FScopedAimOffsetRoll Pinned(Pin);
		FFighter Caster(World, FVector::ZeroVector);
		FFighter Front(World, FVector(2 * M, 0, 0));
		FFighter Side(World, FVector(0, 2 * M, 0));
		if (Degrees > 0.0f)
		{
			Hold(Caster, UCataclysmAbilitySystemComponent::AimOffsetDegreesStat, Degrees);
		}
		UCataclysmStrikeSkill* Narrow =
			GrantSkill<UCataclysmStrikeSkill>(Caster, Slot, TEXT("Radius=3; Angle=30"));
		if (!Narrow)
		{
			return Out;
		}
		Narrow->ClickedTarget = Front.Actor;
		const float FrontBefore = Front.Health();
		const float SideBefore = Side.Health();
		TestTrue(TEXT("the narrow strike is used"), Activate(Caster, Narrow));
		Out.bFront = Front.WasStruck(FrontBefore);
		Out.bSide = Side.WasStruck(SideBefore);
		return Out;
	};

	// CONTROL: without the row the strike goes where it is aimed, whatever the draw.
	const FStruck Plain = Strike(ECataclysmAbilitySlot::Special, 0.0f, 100.0f);
	TestTrue(TEXT("without the row the strike hits the enemy it is aimed at"), Plain.bFront);
	TestFalse(TEXT("and not the one to the side"), Plain.bSide);

	const FStruck Turned = Strike(ECataclysmAbilitySlot::Special, 90.0f, 100.0f);
	TestFalse(TEXT("with the row drawn at its most, the strike misses the enemy it is aimed at"), Turned.bFront);
	TestTrue(TEXT("and strikes the one a quarter turn to the side"), Turned.bSide);

	const FStruck Middle = Strike(ECataclysmAbilitySlot::Special, 90.0f, 50.0f);
	TestTrue(TEXT("drawn at the middle of its range it is not turned"), Middle.bFront);

	// THE BASIC ATTACK IS NOT ONE OF "YOUR SKILLS" (Q1), so it is never turned.
	const FStruck Basic = Strike(ECataclysmAbilitySlot::BasicAttack, 90.0f, 100.0f);
	TestTrue(TEXT("a basic attack with the row goes where it is aimed"), Basic.bFront);
	TestFalse(TEXT("and not to the side"), Basic.bSide);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
