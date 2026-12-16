// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmPrimaryAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "Items/CataclysmItem.h"
#include "GameplayEffect.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

/**
 * Tests for the five attribute sets.
 *
 * The rules being checked are design decisions, not implementation details, and
 * several of them are easy to get backwards. The most important is that a SOFT
 * cap must not be enforced as a clamp: clamping resistance at 70 would silently
 * delete over-capping, which the design relies on against enemy penetration.
 */

namespace CataclysmAttributeTest
{
	/** An actor carrying all five attribute sets. */
	struct FScopedFullCharacter
	{
		explicit FScopedFullCharacter(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();

			// Raw pointers, not TObjectPtr: AddAttributeSetSubobject is a
			// template and deduces T from the argument, so a TObjectPtr would
			// deduce the wrapper rather than the attribute set.
			UCataclysmVitalAttributeSet* NewVitals = NewObject<UCataclysmVitalAttributeSet>(Actor);
			UCataclysmPrimaryAttributeSet* NewPrimary = NewObject<UCataclysmPrimaryAttributeSet>(Actor);
			UCataclysmCombatAttributeSet* NewCombat = NewObject<UCataclysmCombatAttributeSet>(Actor);
			UCataclysmResistanceAttributeSet* NewResist = NewObject<UCataclysmResistanceAttributeSet>(Actor);
			UCataclysmClassResourceAttributeSet* NewResource = NewObject<UCataclysmClassResourceAttributeSet>(Actor);

			AbilitySystem->AddAttributeSetSubobject(NewVitals);
			AbilitySystem->AddAttributeSetSubobject(NewPrimary);
			AbilitySystem->AddAttributeSetSubobject(NewCombat);
			AbilitySystem->AddAttributeSetSubobject(NewResist);
			AbilitySystem->AddAttributeSetSubobject(NewResource);

			Vitals = NewVitals;
			Primary = NewPrimary;
			Combat = NewCombat;
			Resistances = NewResist;
			ClassResource = NewResource;

			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
		}

		~FScopedFullCharacter()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		void Add(const FGameplayAttribute& Attribute, float Magnitude) const
		{
			UGameplayEffect* Effect = NewObject<UGameplayEffect>(
				GetTransientPackage(), FName(TEXT("TestEffect")));
			Effect->DurationPolicy = EGameplayEffectDurationType::Instant;

			const int32 Index = Effect->Modifiers.Num();
			Effect->Modifiers.SetNum(Index + 1);
			FGameplayModifierInfo& Info = Effect->Modifiers[Index];
			Info.Attribute = Attribute;
			Info.ModifierOp = EGameplayModOp::Additive;
			Info.ModifierMagnitude = FScalableFloat(Magnitude);

			AbilitySystem->ApplyGameplayEffectToSelf(
				Effect, 1.0f, AbilitySystem->MakeEffectContext());
		}

		TObjectPtr<AActor> Actor = nullptr;
		TObjectPtr<UCataclysmAbilitySystemComponent> AbilitySystem = nullptr;
		TObjectPtr<UCataclysmVitalAttributeSet> Vitals = nullptr;
		TObjectPtr<UCataclysmPrimaryAttributeSet> Primary = nullptr;
		TObjectPtr<UCataclysmCombatAttributeSet> Combat = nullptr;
		TObjectPtr<UCataclysmResistanceAttributeSet> Resistances = nullptr;
		TObjectPtr<UCataclysmClassResourceAttributeSet> ClassResource = nullptr;
	};

	static UWorld* MakeWorld()
	{
		return UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	}
}

#define CATACLYSM_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// --------------------------------------------------------------------------
// The sheet is complete
// --------------------------------------------------------------------------

CATACLYSM_TEST(FCataclysmSheetIsCompleteTest,
	"Cataclysm.Attributes.CharacterSheetIsComplete")
{
	// THE SETS THE DESIGN FIXES BY NUMBER, AND NOTHING ELSE. Issue #2928.
	//
	// UNTIL 2026-11-27 THIS TEST ALSO PINNED EVERY SET'S TOTAL, as "on the sheet" plus a hand-kept count of attributes
	// held off the sheet (46 combat, 2 vital, 31 class resource). Each attribute a system added for itself moved one of
	// those counts, and the test failed until somebody raised it: its own comment recorded more than thirty such raises,
	// five of them found only by a whole Unreal run ("73 against 74" on 2026-11-26). The owner asked for the suites to
	// stop failing on changes like that, and the totals are gone. What they stood for is still checked:
	// `Cataclysm.CharacterSheet.TheSheetIsTheModelsFortySixStats` checks that every stat on the sheet has an attribute
	// behind it and is listed once, and `tools/tests/test_the_character_sheet_shows_the_model_stats.py` that the sheet
	// lists the simulation's stats.
	const int32 Primary = UCataclysmPrimaryAttributeSet::GetAllAttributes().Num();
	const int32 Resist = UCataclysmResistanceAttributeSet::GetAllAttributes().Num();
	const int32 DamageTypes = UCataclysmItemModifiers::DamageTypeNames().Num();

	// EIGHT PRIMARY ATTRIBUTES, a figure the design fixes (`docs/Cataclysm_GDD_v2.md`, Character Stats and Attributes).
	TestEqual(TEXT("Eight primary attributes (the design's figure)"), Primary, 8);

	// ONE RESISTANCE PER DAMAGE TYPE, read from the damage type list, and eight damage types, the design's figure.
	TestEqual(TEXT("One resistance per damage type"), Resist, DamageTypes);
	TestEqual(TEXT("Eight damage types (the design's figure)"), DamageTypes, 8);

	// AND NO NINTH RESISTANCE ON A PLAYER: an enemy's single all-damage resistance is a set of its own, so no player
	// carries a resistance no player can raise.
	TestEqual(TEXT("and one all-damage resistance, in a set of its own"),
		UCataclysmAllResistanceAttributeSet::GetAllAttributes().Num(), 1);
	return true;
}

CATACLYSM_TEST(FCataclysmNoDuplicateAttributesTest,
	"Cataclysm.Attributes.NoAttributeIsDeclaredTwice")
{
	TArray<FGameplayAttribute> All;
	All.Append(UCataclysmVitalAttributeSet::GetAllAttributes());
	All.Append(UCataclysmPrimaryAttributeSet::GetAllAttributes());
	All.Append(UCataclysmCombatAttributeSet::GetAllAttributes());
	All.Append(UCataclysmResistanceAttributeSet::GetAllAttributes());
	All.Append(UCataclysmClassResourceAttributeSet::GetAllAttributes());

	TSet<FString> Names;
	for (const FGameplayAttribute& Attribute : All)
	{
		Names.Add(Attribute.GetName());
	}
	TestEqual(TEXT("Every attribute name is unique"), Names.Num(), All.Num());
	return true;
}

// --------------------------------------------------------------------------
// Critical strike chance is clamped on the attribute; evasion and resistance
// are capped where a hit meets them, so the attribute keeps what is above
// --------------------------------------------------------------------------

CATACLYSM_TEST(FCataclysmCritChanceHardCapTest,
	"Cataclysm.Attributes.CritChanceIsHardCappedAtOneHundred")
{
	UWorld* World = CataclysmAttributeTest::MakeWorld();
	{
		const CataclysmAttributeTest::FScopedFullCharacter Fixture(World);
		Fixture.Add(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 500.0f);

		TestEqual(TEXT("Crit chance clamps at 100"),
			Fixture.Combat->GetCritChance(), 100.0f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmEvasionAboveItsCapIsKeptTest,
	"Cataclysm.Attributes.EvasionAboveItsCapIsKeptOnTheAttribute")
{
	UWorld* World = CataclysmAttributeTest::MakeWorld();
	{
		const CataclysmAttributeTest::FScopedFullCharacter Fixture(World);

		// EVASION'S CAP IS HARD, AND IT IS NOT A CLAMP ON THE ATTRIBUTE. Ruled on
		// 2026-12-16: no blow meets a chance above 60, and the cap is applied
		// where the hit is rolled, after Overwhelm, as resistance's is after
		// penetration. So evasion held above 60 is kept here, because it is what
		// absorbs Overwhelm. `Cataclysm.EvasionCap.*` tests the cap itself.
		// This test was `EvasionSoftCapIsNotEnforced` until then.
		Fixture.Add(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 85.0f);

		TestTrue(TEXT("Evasion is kept above its cap on the attribute"),
			Fixture.Combat->GetEvasion() > UCataclysmCombatAttributeSet::EvasionCap);
		TestEqual(TEXT("Evasion keeps the value it was given"),
			Fixture.Combat->GetEvasion(), 85.0f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmResistanceOverCapTest,
	"Cataclysm.Attributes.ResistanceCanExceedSeventyPercent")
{
	UWorld* World = CataclysmAttributeTest::MakeWorld();
	{
		const CataclysmAttributeTest::FScopedFullCharacter Fixture(World);

		// Over-capping is the point: enemy penetration reduces effective
		// resistance, so headroom above the cap is what keeps a character at the
		// cap in practice. Clamping the attribute would remove that entirely.
		Fixture.Add(UCataclysmResistanceAttributeSet::GetDemonicResistanceAttribute(), 150.0f);

		TestEqual(TEXT("Raw resistance keeps its over-capped value"),
			Fixture.Resistances->GetDemonicResistance(), 150.0f);

		// The 70% figure caps what resistance is WORTH, not what it may be, and
		// it lives in the damage calculation. This used to call a second copy
		// of it on the attribute set, which took no penetration argument and so
		// could not show the property the over-capping is FOR. Issue #232.
		TestEqual(TEXT("Effective resistance is capped at seventy"),
			UCataclysmDamageCalculation::EffectiveResistance(150.0f, 0.0f), 70.0f);
		TestEqual(TEXT("Effective resistance below the cap is unchanged"),
			UCataclysmDamageCalculation::EffectiveResistance(45.0f, 0.0f), 45.0f);

		// What the headroom buys, which is the reason to over-cap at all.
		// Penetration is subtracted before the cap, so 150 resistance still
		// sits at the cap against 30 penetration where exactly 70 would drop
		// to 40.
		TestEqual(TEXT("Over-capped resistance holds the cap against penetration"),
			UCataclysmDamageCalculation::EffectiveResistance(150.0f, 30.0f), 70.0f);
		TestEqual(TEXT("Resistance at exactly the cap does not"),
			UCataclysmDamageCalculation::EffectiveResistance(70.0f, 30.0f), 40.0f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmNegativeResistanceTest,
	"Cataclysm.Attributes.ResistanceCanGoNegative")
{
	UWorld* World = CataclysmAttributeTest::MakeWorld();
	{
		const CataclysmAttributeTest::FScopedFullCharacter Fixture(World);

		// Several enchantments reduce resistance. Taking extra damage from a
		// damage type is a real drawback, not an error state.
		Fixture.Add(UCataclysmResistanceAttributeSet::GetVoidResistanceAttribute(), -40.0f);

		TestEqual(TEXT("Resistance is allowed below zero"),
			Fixture.Resistances->GetVoidResistance(), -40.0f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmBlockChanceUncappedTest,
	"Cataclysm.Attributes.BlockChanceHasNoCap")
{
	UWorld* World = CataclysmAttributeTest::MakeWorld();
	{
		const CataclysmAttributeTest::FScopedFullCharacter Fixture(World);

		// A block removes 50% of a hit rather than preventing it, so 100% block
		// chance is 50% damage reduction, not immunity. There is nothing to cap.
		Fixture.Add(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 100.0f);

		TestEqual(TEXT("Block chance reaches one hundred"),
			Fixture.Combat->GetBlockChance(), 100.0f);
		TestEqual(TEXT("A block removes half a hit, not all of it"),
			UCataclysmCombatAttributeSet::BlockDamageReduction, 50.0f);
	}
	World->DestroyWorld(false);
	return true;
}

// --------------------------------------------------------------------------
// Vitals
// --------------------------------------------------------------------------

CATACLYSM_TEST(FCataclysmManaClampTest,
	"Cataclysm.Attributes.ManaClampsToItsMaximum")
{
	UWorld* World = CataclysmAttributeTest::MakeWorld();
	{
		const CataclysmAttributeTest::FScopedFullCharacter Fixture(World);

		Fixture.Add(UCataclysmVitalAttributeSet::GetManaAttribute(), 5000.0f);
		TestEqual(TEXT("Mana caps at its maximum"),
			Fixture.Vitals->GetMana(), Fixture.Vitals->GetMaxMana());

		Fixture.Add(UCataclysmVitalAttributeSet::GetManaAttribute(), -5000.0f);
		TestEqual(TEXT("Mana floors at zero"), Fixture.Vitals->GetMana(), 0.0f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmZeroEnergyShieldTest,
	"Cataclysm.Attributes.AClassMayHaveNoEnergyShield")
{
	UWorld* World = CataclysmAttributeTest::MakeWorld();
	{
		const CataclysmAttributeTest::FScopedFullCharacter Fixture(World);

		// Two of the three Demonic classes have no energy shield at all, so a
		// maximum of zero is a design position rather than an error. If this
		// floored at one the way MaxHealth does, those classes would gain a
		// phantom point of shield.
		TestEqual(TEXT("Maximum energy shield starts at zero"),
			Fixture.Vitals->GetMaxEnergyShield(), 0.0f);

		// The starting value alone does not test the floor: the constructor's
		// Init call writes the attribute directly and never passes through
		// PreAttributeChange. Only a gameplay effect exercises the clamp, so the
		// maximum is driven up and back down to zero here.
		Fixture.Add(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), 500.0f);
		TestEqual(TEXT("Maximum energy shield can be raised"),
			Fixture.Vitals->GetMaxEnergyShield(), 500.0f);

		Fixture.Add(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), -500.0f);
		TestEqual(TEXT("Maximum energy shield returns to exactly zero, not one"),
			Fixture.Vitals->GetMaxEnergyShield(), 0.0f);

		Fixture.Add(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 500.0f);
		TestEqual(TEXT("Energy shield cannot rise above a maximum of zero"),
			Fixture.Vitals->GetEnergyShield(), 0.0f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmMaxHealthFloorsAtOneTest,
	"Cataclysm.Attributes.MaxHealthFloorsAtOneNotZero")
{
	UWorld* World = CataclysmAttributeTest::MakeWorld();
	{
		const CataclysmAttributeTest::FScopedFullCharacter Fixture(World);

		Fixture.Add(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), -9999.0f);

		// Unlike every other maximum, this one cannot be zero: it would collapse
		// the health clamp to a single point and make every
		// percentage-of-maximum calculation divide by zero.
		TestTrue(TEXT("Maximum health stays at or above one"),
			Fixture.Vitals->GetMaxHealth() >= 1.0f);
	}
	World->DestroyWorld(false);
	return true;
}

// --------------------------------------------------------------------------
// Cooldown reduction divides rather than subtracting
// --------------------------------------------------------------------------

CATACLYSM_TEST(FCataclysmCooldownDivisionTest,
	"Cataclysm.Attributes.CooldownReductionDividesAndNeverReachesZero")
{
	using FCombat = UCataclysmCombatAttributeSet;

	// The design document's worked example: a character shown at 25% reduction
	// turns a four second skill into a three second one.
	TestEqual(TEXT("A third of increases shows as 25 percent"),
		FMath::RoundToInt(FCombat::DisplayedCooldownReduction(1.0f / 3.0f)), 25);
	TestTrue(TEXT("Four seconds becomes three"),
		FMath::IsNearlyEqual(FCombat::FinalCooldown(4.0f, 1.0f / 3.0f), 3.0f, 0.001f));

	// One hundred points of Efficacy at one per cent each halves every cooldown.
	TestTrue(TEXT("One hundred Efficacy halves a cooldown"),
		FMath::IsNearlyEqual(FCombat::FinalCooldown(4.0f, 1.0f), 2.0f, 0.001f));

	// A More multiplier divides as well, so a cooldown reduction gem shortens
	// the cooldown rather than lengthening it: four seconds at a third of
	// increases and a 1.2 More is 2.5 seconds, shown as 37.5%. Issue #2004 moved
	// these two here from the stat pipeline's rate test, deleted with the
	// function it tested.
	TestTrue(TEXT("A 1.2 More on top of a third of increases makes four seconds 2.5"),
		FMath::IsNearlyEqual(FCombat::FinalCooldown(4.0f, 1.0f / 3.0f, 1.2f), 2.5f, 0.001f));
	TestTrue(TEXT("And the same character is shown 37.5 percent"),
		FMath::IsNearlyEqual(FCombat::DisplayedCooldownReduction(1.0f / 3.0f, 1.2f),
							 37.5f, 0.01f));

	// And it can never reach zero, which is why no cap is needed.
	for (const float Increases : { 1.0f, 10.0f, 1000.0f, 100000.0f })
	{
		TestTrue(TEXT("Cooldown stays above zero"),
			FCombat::FinalCooldown(4.0f, Increases) > 0.0f);
		TestTrue(TEXT("Displayed reduction stays below one hundred"),
			FCombat::DisplayedCooldownReduction(Increases) < 100.0f);
	}
	return true;
}

// --------------------------------------------------------------------------
// Class resource
// --------------------------------------------------------------------------

CATACLYSM_TEST(FCataclysmClassResourceClampTest,
	"Cataclysm.Attributes.ClassResourceClampsToItsPool")
{
	UWorld* World = CataclysmAttributeTest::MakeWorld();
	{
		const CataclysmAttributeTest::FScopedFullCharacter Fixture(World);

		// Most class resources build from nothing during a fight.
		TestEqual(TEXT("Class resource starts empty"),
			Fixture.ClassResource->GetClassResource(), 0.0f);

		Fixture.Add(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 500.0f);
		TestEqual(TEXT("Class resource caps at its pool"),
			Fixture.ClassResource->GetClassResource(),
			Fixture.ClassResource->GetMaxClassResource());
	}
	World->DestroyWorld(false);
	return true;
}

// --------------------------------------------------------------------------
// Attributes that scale a skill or a weapon start empty
// --------------------------------------------------------------------------

CATACLYSM_TEST(FCataclysmExternallyBasedStatsTest,
	"Cataclysm.Attributes.SkillAndWeaponBasedStatsStartAtZero")
{
	UWorld* World = CataclysmAttributeTest::MakeWorld();
	{
		const CataclysmAttributeTest::FScopedFullCharacter Fixture(World);

		// A character has no critical strike chance in the abstract: the base
		// comes from the skill being used. Attack speed's comes from the weapon.
		TestEqual(TEXT("Crit chance starts at zero, supplied by the skill"),
			Fixture.Combat->GetCritChance(), 0.0f);
		TestEqual(TEXT("Attack speed starts at zero, supplied by the weapon"),
			Fixture.Combat->GetAttackSpeed(), 0.0f);

		// Area of effect and the three damage over time levers are percentages
		// of what the skill or the effect does, so their baseline is 100 rather
		// than zero. A zero here would leave Efficacy nothing to scale.
		TestEqual(TEXT("Area of effect baselines at one hundred per cent"),
			Fixture.Combat->GetAreaOfEffect(), 100.0f);

		// The three levers multiply each other, so a zero on any one of them
		// takes a damage over time build's whole output to zero rather than
		// only its own third of it. Issue #205.
		TestEqual(TEXT("Damage over time damage baselines at one hundred"),
			Fixture.Combat->GetDotDamage(), 100.0f);
		TestEqual(TEXT("Damage over time frequency baselines at one hundred"),
			Fixture.Combat->GetDotFrequency(), 100.0f);
		TestEqual(TEXT("Damage over time duration baselines at one hundred"),
			Fixture.Combat->GetDotDuration(), 100.0f);

		// Loot quantity is a percentage of what the dungeon would otherwise
		// drop, so it is the same shape and needs the same baseline. Issue
		// #243: it started at zero, and because every source of loot quantity
		// is an increase rather than a flat grant, it stayed at zero however
		// much a player spent on it. Nothing errored, which is why it survived.
		TestEqual(TEXT("Loot quantity baselines at one hundred per cent"),
			Fixture.Combat->GetLootQuantity(), 100.0f);

		// Magic find is deliberately NOT the same shape. It is an added
		// percentage rather than a percentage of something, and it has a flat
		// source in the Flat Magic Find affix, so zero is correct here.
		TestEqual(TEXT("Magic find starts at zero, supplied flat by an affix"),
			Fixture.Combat->GetMagicFind(), 0.0f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmPrimaryAttributesStartEmptyTest,
	"Cataclysm.Attributes.PrimaryAttributesStartAtZeroAndCannotGoNegative")
{
	UWorld* World = CataclysmAttributeTest::MakeWorld();
	{
		const CataclysmAttributeTest::FScopedFullCharacter Fixture(World);

		for (const FGameplayAttribute& Attribute :
			 UCataclysmPrimaryAttributeSet::GetAllAttributes())
		{
			TestEqual(*FString::Printf(TEXT("%s starts at zero"), *Attribute.GetName()),
				Attribute.GetNumericValue(Fixture.Primary), 0.0f);
		}

		Fixture.Add(UCataclysmPrimaryAttributeSet::GetVitalityAttribute(), -50.0f);
		TestEqual(TEXT("An attribute cannot be spent below zero"),
			Fixture.Primary->GetVitality(), 0.0f);
	}
	World->DestroyWorld(false);
	return true;
}

// --------------------------------------------------------------------------
// An attribute is a whole number of points
// --------------------------------------------------------------------------
//
// Each of the eight attributes has one affix and it is a percentage increase, so
// 33 Spirit with a top-tier +12% affix reaches 36.96. The project owner decided
// on 2026-08-05 that the value rounds to the nearest whole number, and that it
// rounds in the maths rather than only on the character screen: a screen reading
// 37 while the calculation keeps 36.96 is what makes a player report a bug.
// Issue #225. `attribute_points` in `sim/cataclysm_sim/character.py` is the
// matching function in the simulation.

CATACLYSM_TEST(FCataclysmAttributeRoundingTest,
	"Cataclysm.Attributes.AnAttributeIsAWholeNumberOfPoints")
{
	// Pure arithmetic first, so a failure here says the rule is wrong rather
	// than that the ability system did not call it.
	TestEqual(TEXT("36.96 points round to 37"),
		UCataclysmPrimaryAttributeSet::RoundedPoints(36.96f), 37.0f);
	TestEqual(TEXT("36.4 points round to 36"),
		UCataclysmPrimaryAttributeSet::RoundedPoints(36.4f), 36.0f);
	TestEqual(TEXT("A half rounds up, so 36.5 points become 37"),
		UCataclysmPrimaryAttributeSet::RoundedPoints(36.5f), 37.0f);
	TestEqual(TEXT("4.48 points round to 4"),
		UCataclysmPrimaryAttributeSet::RoundedPoints(4.48f), 4.0f);
	TestEqual(TEXT("A whole number is left alone"),
		UCataclysmPrimaryAttributeSet::RoundedPoints(33.0f), 33.0f);

	UWorld* World = CataclysmAttributeTest::MakeWorld();
	{
		const CataclysmAttributeTest::FScopedFullCharacter Fixture(World);

		// Then through the ability system, because a rule nothing calls is not a
		// rule. 36.96 is the worked example from the issue: 33 Spirit raised 12%.
		Fixture.Add(UCataclysmPrimaryAttributeSet::GetSpiritAttribute(), 36.96f);
		TestEqual(TEXT("A fractional Spirit becomes a whole Spirit"),
			Fixture.Primary->GetSpirit(), 37.0f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmLoweredMaximumLowersHealthTest,
	"Cataclysm.Attributes.LoweringMaximumHealthLowersHealthAboveIt")
{
	// Issue #2190, ruled 2026-10-01: health above its maximum is a fault, so a lowered maximum lowers health above it,
	// by a write to the base and by an effect alike; raising the maximum raises nothing; health below a lowered maximum
	// stays where it is.
	UWorld* World = CataclysmAttributeTest::MakeWorld();
	{
		const CataclysmAttributeTest::FScopedFullCharacter Fixture(World);
		const FGameplayAttribute MaxHealth = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
		const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
		Fixture.AbilitySystem->SetNumericAttributeBase(MaxHealth, 1000.0f);
		Fixture.AbilitySystem->SetNumericAttributeBase(Health, 1000.0f);
		if (!TestEqual(TEXT("set-up: full at 1000"), Fixture.Vitals->GetHealth(), 1000.0f, 0.01f))
		{
			World->DestroyWorld(false);
			return false;
		}

		Fixture.AbilitySystem->SetNumericAttributeBase(MaxHealth, 500.0f);
		TestEqual(TEXT("a maximum written down to 500 takes health down to it"), Fixture.Vitals->GetHealth(),
				  500.0f, 0.01f);

		Fixture.AbilitySystem->SetNumericAttributeBase(MaxHealth, 2000.0f);
		TestEqual(TEXT("a maximum raised to 2000 raises nothing"), Fixture.Vitals->GetHealth(), 500.0f, 0.01f);

		Fixture.Add(MaxHealth, -1700.0f);
		TestEqual(TEXT("set-up: an effect takes the maximum to 300"), Fixture.Vitals->GetMaxHealth(), 300.0f, 0.01f);
		TestEqual(TEXT("and health comes down to it the same way"), Fixture.Vitals->GetHealth(), 300.0f, 0.01f);

		Fixture.AbilitySystem->SetNumericAttributeBase(Health, 100.0f);
		Fixture.AbilitySystem->SetNumericAttributeBase(MaxHealth, 200.0f);
		TestEqual(TEXT("health below a lowered maximum stays where it is"), Fixture.Vitals->GetHealth(), 100.0f, 0.01f);
	}
	World->DestroyWorld(false);
	return true;
}

#undef CATACLYSM_TEST

#endif // WITH_AUTOMATION_TESTS
