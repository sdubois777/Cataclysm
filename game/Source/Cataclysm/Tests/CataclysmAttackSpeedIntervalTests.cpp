// Copyright Stephen Dubois. All Rights Reserved.

/**
 * ATTACK SPEED MAKES A REPEATING SKILL HIT MORE OFTEN IN THE SAME LENGTH OF TIME. Ruled by the owner on 2026-12-13
 * ("More hits, same length"), with the coordinating session's rulings of 2026-12-13 and 2026-12-14 on the baseline and
 * on what does not scale (docs/DECISIONS.md).
 *
 * THE FIRST TEST WAS WRITTEN BEFORE ANY OF THAT, to pin what Butcher's Bill does today for a character with an axe
 * pair and nothing else, read from the generated table: an axe every 0.2664 seconds, thirty of them, a rack that runs
 * for 8 seconds. The rule changes how those figures are reached and the row is re-stated so they do not move.
 *
 * THE OTHERS TEST THE RULE. Two more in the group sit beside the fixtures they need: the chained step and the flicker
 * in `CataclysmCleaveCinderVeilstepTests.cpp`.
 */

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Components/SphereComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

namespace CataclysmAttackSpeedIntervalTest
{
	/** An axe's attack speed, `ItemBases.csv`'s `Weapon_Axe` row. A pair of axes averages to the same. */
	constexpr float AxeRate = 1.25f;

	/** An attack speed row: `Value` in `Bucket`, reaching only skills carrying every tag in `Tags` (none: every skill). */
	FCataclysmStatModifier SpeedRow(ECataclysmStatBucket Bucket, float Value, const TCHAR* Tags = TEXT(""))
	{
		FCataclysmStatModifier Row;
		Row.Bucket = Bucket;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Value;
		Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		return Row;
	}

	/** The rate a stat line of `Base` and these rows comes to, which a refresh would set the attribute to. */
	float RateOf(float Base, const TArray<FCataclysmStatModifier>& Rows)
	{
		float Increased = 0.0f;
		float More = 1.0f;
		for (const FCataclysmStatModifier& Row : Rows)
		{
			if (!Row.RequiredTags.IsEmpty())
			{
				continue;
			}
			if (Row.Bucket == ECataclysmStatBucket::Increased)
			{
				Increased += Row.Value / 100.0f;
			}
			else if (Row.Bucket == ECataclysmStatBucket::More)
			{
				More *= 1.0f + Row.Value / 100.0f;
			}
		}
		return Base * (1.0f + Increased) * More;
	}

	/** A row of the generated Weapon Skills table, or null. */
	const FCataclysmWeaponSkillRow* TableRow(const TCHAR* Name)
	{
		const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
		return Skills ? Skills->FindRow<FCataclysmWeaponSkillRow>(FName(Name), TEXT("AttackSpeedInterval"), false)
					  : nullptr;
	}

	/**
	 * A body an overlap finds, with mana, and an attack speed stat line whose base is `Base` and whose rows are
	 * `Rows`, as `UCataclysmEquipmentComponent::StatBasesFromWeapons` and the refresh record a player's. The attribute
	 * is set to what the untagged rows make of the base, as a refresh leaves it (`RateOf`).
	 */
	struct FBody
	{
		FBody(UWorld* World, const FVector& Where, float Base, const TArray<FCataclysmStatModifier>& Rows = {})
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
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(),
												   RateOf(Base, Rows));

			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Speed = Inputs.FindOrAdd(FName(TEXT("attack_speed")));
			Speed.Base = Base;
			Speed.Modifiers = Rows;
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		~FBody()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		/** The generated table's row, granted on the Special slot so that no fervour is needed to use it. */
		UCataclysmProjectileSkill* GrantRack(FName RowName, const FCataclysmWeaponSkillRow& Row) const
		{
			return Grant<UCataclysmProjectileSkill>(RowName, Row);
		}

		/** The generated table's row as a skill of class `T`, in `Slot`: the Special slot needs no fervour. */
		template <typename T>
		T* Grant(FName RowName, const FCataclysmWeaponSkillRow& Row,
				 ECataclysmAbilitySlot Slot = ECataclysmAbilitySlot::Special) const
		{
			const FGameplayAbilitySpecHandle Handle =
				AbilitySystem->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = Row.SkillName;
				Granted->SkillRow = RowName;
				Granted->Params = UCataclysmSkillShapes::ParseParams(Row.ShapeParams);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Row.Tags);
				Granted->DamagePercentOverride = 100.0f;
			}
			return Granted;
		}

		/** A skill of class `T` in `Slot` carrying `Tags` and nothing else, for the tests that ask what its tags reach. */
		template <typename T>
		T* GrantTagged(ECataclysmAbilitySlot Slot, const TCHAR* Tags) const
		{
			const FGameplayAbilitySpecHandle Handle =
				AbilitySystem->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			}
			return Granted;
		}

		bool Use(UGameplayAbility* Skill) const
		{
			return Skill && AbilitySystem->TryActivateAbility(
				Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmButchersBillUnbuffedTest,
	"Cataclysm.AttackSpeedInterval.ButchersBillWithAnAxePairAndNoAttackSpeedThrowsThirtyAxesInEightSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Butcher's Bill from the generated table, used by a character with an axe pair (1.25 swings a second) and no attack
 * speed row, with an enemy 4 m away. Its first axe goes at the press; the rack's interval, its count and the time its
 * ceiling gives it are read at once, in a world that never ticks.
 *
 * TODAY'S FIGURES, WRITTEN BEFORE THE RULE CHANGED THEM: the row's 0.333 s divided by the absolute rate, 1.25, is
 * 0.2664 s; the ceiling, `Duration × Interval ÷ the row's Interval`, is 10 × 0.2664 ÷ 0.333 = 8 s; and the count is
 * the row's thirty. Under the ratio baseline the row is re-stated to `Interval=0.2664; Duration=8; Count=30`, so the
 * same character gets the same three figures and this test does not move.
 */
bool FCataclysmButchersBillUnbuffedTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedIntervalTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const FCataclysmWeaponSkillRow* Row =
		Skills ? Skills->FindRow<FCataclysmWeaponSkillRow>(FName(TEXT("Demonic_Axe_Ultimate")), TEXT("AttackSpeedInterval"), false)
			   : nullptr;
	if (!TestNotNull(TEXT("Butcher's Bill's row in the generated table"), Row))
	{
		return false;
	}

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody User(World, FVector::ZeroVector, AxeRate);
	FBody Enemy(World, FVector(400.0f, 0.0f, 0.0f), AxeRate);
	UCataclysmProjectileSkill* Rack = User.GrantRack(FName(TEXT("Demonic_Axe_Ultimate")), *Row);
	if (!TestNotNull(TEXT("Butcher's Bill is granted"), Rack) || !TestTrue(TEXT("and is a rack"), Rack->ThrowsRepeatedly()))
	{
		return false;
	}
	if (!TestTrue(TEXT("Butcher's Bill is used"), User.Use(Rack)))
	{
		return false;
	}

	TestEqual(TEXT("an axe every 0.2664 seconds"), Rack->SecondsBetweenThrows(), 0.2664f, 0.0005f);
	TestEqual(TEXT("thirty axes in the rack"), Rack->ThrowsInThisRack(), 30);
	TestEqual(TEXT("and a rack that runs for 8 seconds"), Rack->SecondsLeftOnTheRack(), 8.0f, 0.01f);
	TestEqual(TEXT("the first axe went at the press"), Rack->ThrowsMade, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAttackSpeedRatioTest,
	"Cataclysm.AttackSpeedInterval.TheRatioIsTheRateNowOverTheWeaponsRateWithEveryBucketCounted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmBasicAttack::AttackSpeedRatioFor` on an axe's 1.25: one with no row; 1.5 with +50% increased; 1.5 with a
 * 50% "more", which `AttackSpeedIncreasesFor` (a cooldown's, branch 1) leaves out; 0.8 with a 20% "less"; and a row
 * scoped to melee reaching a melee skill's tags and not a ranged one's. ONE WITH NOTHING ON THE STAT LINE whatever the
 * attribute, which is every enemy's case, and one with no ability system.
 */
bool FCataclysmAttackSpeedRatioTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedIntervalTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FGameplayTagContainer None;
	const FGameplayTagContainer Melee = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Strike, Type.Melee"));
	const FGameplayTagContainer Ranged = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Projectile, Type.Ranged"));

	FBody Plain(World, FVector(0.0f, 0.0f, 0.0f), AxeRate);
	FBody Increased(World, FVector(0.0f, 1000.0f, 0.0f), AxeRate, {SpeedRow(ECataclysmStatBucket::Increased, 50.0f)});
	FBody More(World, FVector(0.0f, 2000.0f, 0.0f), AxeRate, {SpeedRow(ECataclysmStatBucket::More, 50.0f)});
	FBody Less(World, FVector(0.0f, 3000.0f, 0.0f), AxeRate, {SpeedRow(ECataclysmStatBucket::More, -20.0f)});
	FBody Scoped(World, FVector(0.0f, 4000.0f, 0.0f), AxeRate,
				 {SpeedRow(ECataclysmStatBucket::Increased, 100.0f, TEXT("Type.Melee"))});
	FBody NoLine(World, FVector(0.0f, 5000.0f, 0.0f), AxeRate);
	NoLine.AbilitySystem->SetStatInputs(TMap<FName, FCataclysmStatInputs>());
	NoLine.AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 3.0f);

	TestEqual(TEXT("CONTROL: an axe with no row attacks at its weapon's rate: one"),
			  UCataclysmBasicAttack::AttackSpeedRatioFor(Plain.AbilitySystem, None, Plain.Actor), 1.0f, 0.0001f);
	TestEqual(TEXT("+50% increased is half again"),
			  UCataclysmBasicAttack::AttackSpeedRatioFor(Increased.AbilitySystem, None, Increased.Actor), 1.5f, 0.0001f);
	TestEqual(TEXT("a 50% more is half again too: every bucket counts"),
			  UCataclysmBasicAttack::AttackSpeedRatioFor(More.AbilitySystem, None, More.Actor), 1.5f, 0.0001f);
	TestEqual(TEXT("CONTROL: and the increase a cooldown reads leaves that more out"),
			  UCataclysmBasicAttack::AttackSpeedIncreasesFor(More.AbilitySystem, None), 0.0f, 0.0001f);
	TestEqual(TEXT("a 20% less is four fifths"),
			  UCataclysmBasicAttack::AttackSpeedRatioFor(Less.AbilitySystem, None, Less.Actor), 0.8f, 0.0001f);
	TestEqual(TEXT("a row scoped to melee doubles a melee skill's"),
			  UCataclysmBasicAttack::AttackSpeedRatioFor(Scoped.AbilitySystem, Melee, Scoped.Actor), 2.0f, 0.0001f);
	TestEqual(TEXT("and leaves a ranged skill's at one"),
			  UCataclysmBasicAttack::AttackSpeedRatioFor(Scoped.AbilitySystem, Ranged, Scoped.Actor), 1.0f, 0.0001f);
	TestEqual(TEXT("NOTHING ON THE STAT LINE IS ONE, whatever the attribute: every enemy's case"),
			  UCataclysmBasicAttack::AttackSpeedRatioFor(NoLine.AbilitySystem, None, NoLine.Actor), 1.0f, 0.0001f);
	TestEqual(TEXT("and no ability system is one"),
			  UCataclysmBasicAttack::AttackSpeedRatioFor(nullptr, None, nullptr), 1.0f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmScaledIntervalTest,
	"Cataclysm.AttackSpeedInterval.AnIntervalIsDividedByTheRatioAndNeverFallsBelowFiveHundredthsOfASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `UCataclysmBasicAttack::ScaledInterval`: the stated interval over the ratio, with the swing's own 0.05 s floor. */
bool FCataclysmScaledIntervalTest::RunTest(const FString&)
{
	TestEqual(TEXT("half a second at a ratio of two is a quarter"), UCataclysmBasicAttack::ScaledInterval(0.5f, 2.0f),
			  0.25f, 0.0001f);
	TestEqual(TEXT("at four fifths it is longer: 0.625"), UCataclysmBasicAttack::ScaledInterval(0.5f, 0.8f), 0.625f,
			  0.0001f);
	TestEqual(TEXT("0.125 at a ratio of two is 0.0625, above the floor"),
			  UCataclysmBasicAttack::ScaledInterval(0.125f, 2.0f), 0.0625f, 0.0001f);
	TestEqual(TEXT("and at four it would be 0.03125: the floor holds it at 0.05"),
			  UCataclysmBasicAttack::ScaledInterval(0.125f, 4.0f), UCataclysmBasicAttack::FastestSwingSeconds, 0.0001f);
	TestEqual(TEXT("the floor is the swing's own, 0.05 s"), UCataclysmBasicAttack::FastestSwingSeconds, 0.05f, 0.0001f);
	TestEqual(TEXT("no interval stays none"), UCataclysmBasicAttack::ScaledInterval(0.0f, 2.0f), 0.0f, 0.0001f);
	TestEqual(TEXT("a ratio of nought leaves the interval as stated"), UCataclysmBasicAttack::ScaledInterval(0.5f, 0.0f),
			  0.5f, 0.0001f);
	return true;
}

namespace CataclysmAttackSpeedIntervalTest
{
	/** What a rack read as it started: its ratio, its interval, its count and its ceiling. */
	struct FRackRead
	{
		bool bUsed = false;
		float Ratio = 0.0f;
		float Interval = 0.0f;
		int32 Count = 0;
		float Ceiling = 0.0f;
	};

	/** `RowName` from the table used by a body on `WeaponRate` carrying `Rows`, with an enemy 4 m away. */
	FRackRead UseTheRack(const TCHAR* RowName, float WeaponRate, const TArray<FCataclysmStatModifier>& Rows)
	{
		FRackRead Read;
		const FCataclysmWeaponSkillRow* Row = TableRow(RowName);
		UWorld* World = Row ? CataclysmTestWorld::MakeWorldThatHasBegunPlay() : nullptr;
		if (!World)
		{
			return Read;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FBody User(World, FVector::ZeroVector, WeaponRate, Rows);
		FBody Enemy(World, FVector(400.0f, 0.0f, 0.0f), WeaponRate);
		UCataclysmProjectileSkill* Rack = User.GrantRack(FName(RowName), *Row);
		Read.bUsed = Rack && User.Use(Rack);
		if (Read.bUsed)
		{
			Read.Ratio = Rack->RackAttackSpeedRatio();
			Read.Interval = Rack->SecondsBetweenThrows();
			Read.Count = Rack->ThrowsInThisRack();
			Read.Ceiling = Rack->SecondsLeftOnTheRack();
		}
		return Read;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmButchersBillHastedTest,
	"Cataclysm.AttackSpeedInterval.ButchersBillAtHalfAgainItsWeaponsRateThrowsFortyFiveAxesInTheSameEightSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Butcher's Bill from the table, by an axe pair with +50% increased attack speed: a ratio of 1.5, so an axe every
 * 0.2664 / 1.5 = 0.1776 s, 30 × 1.5 = 45 of them, and the row's 8 s ceiling unscaled. Under the rule before 2026-12-14
 * the same character threw the old row's thirty every 0.333 / 1.875 = 0.1776 s and was done in 5.3 s.
 */
bool FCataclysmButchersBillHastedTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedIntervalTest;

	const FRackRead Read =
		UseTheRack(TEXT("Demonic_Axe_Ultimate"), AxeRate, {SpeedRow(ECataclysmStatBucket::Increased, 50.0f)});
	if (!TestTrue(TEXT("set-up: Butcher's Bill was used. If not, its row may be missing from DT_WeaponSkills"),
				  Read.bUsed))
	{
		return false;
	}
	TestEqual(TEXT("a ratio of half again"), Read.Ratio, 1.5f, 0.0001f);
	TestEqual(TEXT("an axe every 0.1776 seconds"), Read.Interval, 0.1776f, 0.0005f);
	TestEqual(TEXT("forty-five axes in the rack"), Read.Count, 45);
	TestEqual(TEXT("in the same 8 seconds"), Read.Ceiling, 8.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmButchersBillSlowedTest,
	"Cataclysm.AttackSpeedInterval.ButchersBillAtFourFifthsItsWeaponsRateThrowsTwentyFourAxesInTheSameEightSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The count follows the ratio down as well as up (ruled 2026-12-14): a 20% "less" attack speed gives a ratio of 0.8,
 * an axe every 0.333 s, 24 of them, and the same 8 s.
 */
bool FCataclysmButchersBillSlowedTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedIntervalTest;

	const FRackRead Read =
		UseTheRack(TEXT("Demonic_Axe_Ultimate"), AxeRate, {SpeedRow(ECataclysmStatBucket::More, -20.0f)});
	if (!TestTrue(TEXT("set-up: Butcher's Bill was used"), Read.bUsed))
	{
		return false;
	}
	TestEqual(TEXT("a ratio of four fifths"), Read.Ratio, 0.8f, 0.0001f);
	TestEqual(TEXT("an axe every 0.333 seconds"), Read.Interval, 0.333f, 0.0005f);
	TestEqual(TEXT("twenty-four axes in the rack"), Read.Count, 24);
	TestEqual(TEXT("in the same 8 seconds"), Read.Ceiling, 8.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEveryRackScalesTest,
	"Cataclysm.AttackSpeedInterval.RestlessSpiritsAndNoneSparedScaleThoughTheirRowsSayNothingOfAttackSpeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Every rack scales unless its row says `ScalesWithAttackSpeed=0` (ruled 2026-12-14). Restless Spirits' and None
 * Spared's rows do not mention it; at twice the weapon's rate they loose 12 spirits every 0.165 s in 2 s, and 24 bolts
 * every 0.0625 s in 1.5 s. The control is each at its weapon's own rate: the row's figures.
 */
bool FCataclysmEveryRackScalesTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedIntervalTest;

	const TArray<FCataclysmStatModifier> Doubled = {SpeedRow(ECataclysmStatBucket::Increased, 100.0f)};
	const FRackRead Spirits = UseTheRack(TEXT("Death_Wand_Special"), 1.0f, {});
	const FRackRead SpiritsDoubled = UseTheRack(TEXT("Death_Wand_Special"), 1.0f, Doubled);
	const FRackRead Bolts = UseTheRack(TEXT("Death_Crossbow_Ultimate"), 1.0f, {});
	const FRackRead BoltsDoubled = UseTheRack(TEXT("Death_Crossbow_Ultimate"), 1.0f, Doubled);
	if (!TestTrue(TEXT("set-up: Restless Spirits was used, both times"), Spirits.bUsed && SpiritsDoubled.bUsed)
		|| !TestTrue(TEXT("set-up: None Spared was used, both times"), Bolts.bUsed && BoltsDoubled.bUsed))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: Restless Spirits at its weapon's rate looses six"), Spirits.Count, 6);
	TestEqual(TEXT("CONTROL: every 0.33 s"), Spirits.Interval, 0.33f, 0.0005f);
	TestEqual(TEXT("at twice its weapon's rate, twelve"), SpiritsDoubled.Count, 12);
	TestEqual(TEXT("every 0.165 s"), SpiritsDoubled.Interval, 0.165f, 0.0005f);
	TestEqual(TEXT("in the same 2 seconds"), SpiritsDoubled.Ceiling, 2.0f, 0.01f);
	TestEqual(TEXT("CONTROL: None Spared at its weapon's rate looses twelve"), Bolts.Count, 12);
	TestEqual(TEXT("CONTROL: every 0.125 s"), Bolts.Interval, 0.125f, 0.0005f);
	TestEqual(TEXT("at twice its weapon's rate, twenty-four"), BoltsDoubled.Count, 24);
	TestEqual(TEXT("every 0.0625 s"), BoltsDoubled.Interval, 0.0625f, 0.0005f);
	TestEqual(TEXT("in the same 1.5 seconds"), BoltsDoubled.Ceiling, 1.5f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSpinAttackSpeedTest,
	"Cataclysm.AttackSpeedInterval.BladestormAtHalfAgainItsWeaponsRateSwingsNineTimesAfterItsFirstInTheSameThreeSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Bladestorm from the table (3 s, a swing every 0.5 s), spun twice in worlds of their own by a sword's 1.0 with an
 * enemy 2 m away, the clock run past its end: at its weapon's own rate six swings after its first, seven in all; with
 * +50% increased attack speed a swing every 0.333 s, nine after its first, ten in all. Both end within the row's 3 s.
 */
bool FCataclysmSpinAttackSpeedTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedIntervalTest;

	struct FSpun
	{
		bool bUsed = false;
		float Interval = 0.0f;
		int32 Repeats = 0;
		int32 RepeatsMade = 0;
		int32 Swings = 0;
		bool bRunningJustBeforeThree = false;
		bool bEnded = false;
	};
	const auto Spin = [](float IncreasedPercent) -> FSpun
	{
		FSpun Read;
		const FCataclysmWeaponSkillRow* Row = TableRow(TEXT("War_Sword_Ultimate"));
		UWorld* World = Row ? CataclysmTestWorld::MakeWorldThatHasBegunPlay() : nullptr;
		if (!World)
		{
			return Read;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		TArray<FCataclysmStatModifier> Rows;
		if (IncreasedPercent != 0.0f)
		{
			Rows.Add(SpeedRow(ECataclysmStatBucket::Increased, IncreasedPercent));
		}
		FBody User(World, FVector::ZeroVector, 1.0f, Rows);
		FBody Enemy(World, FVector(200.0f, 0.0f, 0.0f), 1.0f);
		UCataclysmStrikeSkill* Bladestorm = User.Grant<UCataclysmStrikeSkill>(FName(TEXT("War_Sword_Ultimate")), *Row);
		Read.bUsed = Bladestorm && User.Use(Bladestorm);
		if (!Read.bUsed)
		{
			return Read;
		}
		Read.Interval = Bladestorm->SpinInterval;
		Read.Repeats = Bladestorm->RepeatsInTheSpin();
		CataclysmTestWorld::RunClock(World, 2.9f);
		Read.bRunningJustBeforeThree = Bladestorm->IsActive();
		CataclysmTestWorld::RunClock(World, 0.5f);
		Read.RepeatsMade = Bladestorm->SpinRepeatsMade;
		Read.Swings = Bladestorm->SwingsMade;
		Read.bEnded = !Bladestorm->IsActive();
		return Read;
	};

	const FSpun Plain = Spin(0.0f);
	const FSpun Hasted = Spin(50.0f);
	if (!TestTrue(TEXT("set-up: Bladestorm was spun, both times. If not, its row may be missing from DT_WeaponSkills"),
				  Plain.bUsed && Hasted.bUsed))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: at its weapon's own rate a swing every half second"), Plain.Interval, 0.5f, 0.0001f);
	TestEqual(TEXT("CONTROL: six after its first"), Plain.Repeats, 6);
	TestEqual(TEXT("CONTROL: and it made all six"), Plain.RepeatsMade, 6);
	TestEqual(TEXT("CONTROL: seven swings in all"), Plain.Swings, 7);
	TestEqual(TEXT("at half again its weapon's rate a swing every third of a second"), Hasted.Interval, 0.3333f,
			  0.0005f);
	TestEqual(TEXT("nine after its first"), Hasted.Repeats, 9);
	TestEqual(TEXT("and it made all nine"), Hasted.RepeatsMade, 9);
	TestEqual(TEXT("ten swings in all"), Hasted.Swings, 10);
	TestTrue(TEXT("CONTROL: the unbuffed spin is still going 2.9 s in"), Plain.bRunningJustBeforeThree);
	TestTrue(TEXT("and so is the hastened one: the same length"), Hasted.bRunningJustBeforeThree);
	TestTrue(TEXT("CONTROL: the unbuffed spin has ended 3.4 s in"), Plain.bEnded);
	TestTrue(TEXT("and so has the hastened one"), Hasted.bEnded);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBasicAttackTagsTest,
	"Cataclysm.AttackSpeedInterval.TheBasicAttackIsAskedWithItsOwnSkillsTags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A row of +100% attack speed scoped to melee, worn by three axe wielders: one whose basic attack is a melee strike,
 * one whose basic attack is a ranged throw, and one with no basic attack. Until 2026-12-14 the basic attack was asked
 * with no tags and the row reached none of them; now the melee one swings every 0.4 s and the others every 0.8 s.
 */
bool FCataclysmBasicAttackTagsTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedIntervalTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const TArray<FCataclysmStatModifier> MeleeHaste = {
		SpeedRow(ECataclysmStatBucket::Increased, 100.0f, TEXT("Type.Melee"))};
	FBody Melee(World, FVector(0.0f, 0.0f, 0.0f), AxeRate, MeleeHaste);
	FBody Ranged(World, FVector(0.0f, 1000.0f, 0.0f), AxeRate, MeleeHaste);
	FBody Bare(World, FVector(0.0f, 2000.0f, 0.0f), AxeRate, MeleeHaste);
	const bool bMelee = Melee.GrantTagged<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::BasicAttack,
																	TEXT("Type.Strike, Type.Melee")) != nullptr;
	const bool bRanged = Ranged.GrantTagged<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::BasicAttack,
																		  TEXT("Type.Projectile, Type.Ranged")) != nullptr;
	if (!TestTrue(TEXT("set-up: both basic attacks are granted"), bMelee && bRanged))
	{
		return false;
	}

	TestTrue(TEXT("the melee basic attack's tags are read"),
			 UCataclysmBasicAttack::BasicAttackTagsOf(Melee.AbilitySystem).HasTagExact(
				 FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Melee")))));
	TestEqual(TEXT("A MELEE BASIC ATTACK IS REACHED by the melee row: 2.5 a second, a swing every 0.4 s"),
			  UCataclysmBasicAttack::SecondsBetweenSwingsFor(Melee.AbilitySystem), 0.4f, 0.0005f);
	TestEqual(TEXT("a ranged one is not: the axe's 1.25, every 0.8 s"),
			  UCataclysmBasicAttack::SecondsBetweenSwingsFor(Ranged.AbilitySystem), 0.8f, 0.0005f);
	TestEqual(TEXT("CONTROL: with no basic attack the tags are none and the row does not reach it either"),
			  UCataclysmBasicAttack::SecondsBetweenSwingsFor(Bare.AbilitySystem), 0.8f, 0.0005f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWholeSwingTagsTest,
	"Cataclysm.AttackSpeedInterval.ASkillsWholeSwingIsAskedWithThatSkillsTags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmSkillTemplate::SecondsOfTheWholeSwing`, which times the skill-use slow and one skill at a time, for a
 * melee skill and a ranged one held by one axe wielder wearing +100% attack speed scoped to melee: swings of 0.4 s and
 * 0.8 s. Until 2026-12-14 both were asked with no tags and were 0.8 s.
 *
 * THE MELEE SKILL IS A HEAVY, whose use since 2026-12-16 takes its slot's Use Time in swings (1.5, read from the slot
 * table): 0.6 s of 0.4 s swings. The ranged skill, a Special, takes one swing.
 */
bool FCataclysmWholeSwingTagsTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedIntervalTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody User(World, FVector::ZeroVector, AxeRate,
			   {SpeedRow(ECataclysmStatBucket::Increased, 100.0f, TEXT("Type.Melee"))});
	const UCataclysmStrikeSkill* Strike =
		User.GrantTagged<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, TEXT("Type.Strike, Type.Melee"));
	const UCataclysmProjectileSkill* Throw =
		User.GrantTagged<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Special, TEXT("Type.Projectile, Type.Ranged"));
	if (!TestTrue(TEXT("set-up: both skills are granted"), Strike && Throw))
	{
		return false;
	}
	const float HeavyUseTime =
		UCataclysmSkillSlots::NumbersFor(UCataclysmSkillSlots::LoadGeneratedTable(), ECataclysmAbilitySlot::Heavy).UseTime;
	TestEqual(*FString::Printf(TEXT("the melee Heavy's use takes %.2f swings of 0.4 s"), HeavyUseTime),
			  Strike->SecondsOfTheWholeSwing(), 0.4f * HeavyUseTime, 0.0005f);
	TestEqual(TEXT("CONTROL: the ranged skill's takes the axe's 0.8 s"), Throw->SecondsOfTheWholeSwing(), 0.8f, 0.0005f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
