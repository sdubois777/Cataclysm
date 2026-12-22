// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
// For the debuffs a scaling defence grows with. Issues #962 and #1022.
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "GameplayEffect.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for the damage calculation.
 *
 * These mirror the ones in `sim/tests/test_damage.py`. The two implementations
 * have to agree, and the Python one is where the numbers were argued out, so
 * the same cases are checked here on purpose.
 */

namespace CataclysmDamageTest
{
	struct FScopedDefender
	{
		explicit FScopedDefender(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();

			UCataclysmVitalAttributeSet* NewVitals = NewObject<UCataclysmVitalAttributeSet>(Actor);
			UCataclysmCombatAttributeSet* NewCombat = NewObject<UCataclysmCombatAttributeSet>(Actor);
			UCataclysmResistanceAttributeSet* NewResist = NewObject<UCataclysmResistanceAttributeSet>(Actor);

			AbilitySystem->AddAttributeSetSubobject(NewVitals);
			AbilitySystem->AddAttributeSetSubobject(NewCombat);
			AbilitySystem->AddAttributeSetSubobject(NewResist);

			Vitals = NewVitals;
			Combat = NewCombat;
			Resistances = NewResist;

			AbilitySystem->InitAbilityActorInfo(Actor, Actor);

			// A large health pool so the tests measure the calculation rather
			// than running into the floor at zero.
			//
			// A FLOAT NEAR 1,000,000 STEPS IN UNITS OF 0.0625, so a blow measured as the
			// difference of two readings of this pool is quantised to that: an expected
			// figure that is not a multiple of 0.0625 (a -40% blow of 220.5 is 132.3, read
			// as 132.3125) misses a 0.01 tolerance however correct the engine is. Pick
			// figures that land on the grid, or use a smaller pool the way
			// CataclysmMinionGearTests.cpp does. Issue #1728.
			Vitals->SetMaxHealth(1'000'000.0f);
			Vitals->SetHealth(1'000'000.0f);
		}

		~FScopedDefender()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		/** Resolve a hit with both random rolls pinned to "did not happen". */
		FCataclysmDamageResult Hit(float Damage, int32 Tier = 1) const
		{
			FCataclysmIncomingHit Incoming;
			Incoming.Damage = Damage;
			return UCataclysmDamageCalculation::Resolve(
				Incoming, AbilitySystem, Tier, /*EvasionRoll=*/100.0f, /*BlockRoll=*/100.0f);
		}

		FCataclysmDamageResult Resolve(const FCataclysmIncomingHit& Incoming,
									   int32 Tier = 1,
									   float EvasionRoll = 100.0f,
									   float BlockRoll = 100.0f) const
		{
			return UCataclysmDamageCalculation::Resolve(
				Incoming, AbilitySystem, Tier, EvasionRoll, BlockRoll);
		}

		/**
		 * Deal damage the way the game does: through a gameplay effect that
		 * adds to the Damage meta attribute.
		 *
		 * Calling the calculation directly does NOT exercise the wiring in
		 * UCataclysmVitalAttributeSet::PostGameplayEffectExecute, so a test that
		 * only did that could not tell whether the meta attribute was using the
		 * calculation or ignoring it.
		 */
		void ApplyDamageThroughMetaAttribute(float Amount) const
		{
			UGameplayEffect* Effect = NewObject<UGameplayEffect>(
				GetTransientPackage(), FName(TEXT("DamageEffect")));
			Effect->DurationPolicy = EGameplayEffectDurationType::Instant;

			Effect->Modifiers.SetNum(1);
			FGameplayModifierInfo& Info = Effect->Modifiers[0];
			Info.Attribute = UCataclysmVitalAttributeSet::GetDamageAttribute();
			Info.ModifierOp = EGameplayModOp::Additive;
			Info.ModifierMagnitude = FScalableFloat(Amount);

			AbilitySystem->ApplyGameplayEffectToSelf(
				Effect, 1.0f, AbilitySystem->MakeEffectContext());
		}

		TObjectPtr<AActor> Actor = nullptr;
		TObjectPtr<UCataclysmAbilitySystemComponent> AbilitySystem = nullptr;
		TObjectPtr<UCataclysmVitalAttributeSet> Vitals = nullptr;
		TObjectPtr<UCataclysmCombatAttributeSet> Combat = nullptr;
		TObjectPtr<UCataclysmResistanceAttributeSet> Resistances = nullptr;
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
// Armor and resistance, which are pure arithmetic
// --------------------------------------------------------------------------

CATACLYSM_TEST(FCataclysmArmorCurveTest, "Cataclysm.Damage.ArmorUsesACurveNotASubtraction")
{
	using FCalc = UCataclysmDamageCalculation;

	// Never immunity, however much armor.
	for (const float Armor : { 1'000.0f, 100'000.0f, 10'000'000.0f })
	{
		TestTrue(TEXT("Armor never reaches full immunity"),
			FCalc::ArmorReduction(Armor, 1) <= FCalc::ArmorReductionCap);
	}

	// Diminishing returns: doubling armor must not double the reduction.
	const float First = FCalc::ArmorReduction(500.0f, 1);
	const float Second = FCalc::ArmorReduction(1000.0f, 1);
	TestTrue(TEXT("More armor reduces more"), Second > First);
	TestTrue(TEXT("Doubling armor does not double the reduction"), Second < 2.0f * First);

	// The same armor is worth less at a higher tier, or gear stops mattering.
	TestTrue(TEXT("Armor is worth less at tier 8 than at tier 1"),
		FCalc::ArmorReduction(371.0f, 1) > 4.0f * FCalc::ArmorReduction(371.0f, 8));

	TestEqual(TEXT("No armor reduces nothing"), FCalc::ArmorReduction(0.0f, 1), 0.0f);
	return true;
}

CATACLYSM_TEST(FCataclysmPenetrationOrderTest,
	"Cataclysm.Damage.PenetrationIsAppliedBeforeTheCap")
{
	using FCalc = UCataclysmDamageCalculation;

	// The single most load-bearing rule. A defender at exactly the cap and one
	// over-capped must NOT end up identical after penetration, or every point
	// above 70 is wasted and over-capping means nothing.
	const float AtCap = FCalc::EffectiveResistance(70.0f, 30.0f);
	const float OverCapped = FCalc::EffectiveResistance(100.0f, 30.0f);

	TestEqual(TEXT("At the cap, penetration bites"), AtCap, 40.0f);
	TestEqual(TEXT("Over-capped, penetration is absorbed"), OverCapped, 70.0f);
	TestTrue(TEXT("Over-capping is worth something"), OverCapped > AtCap);

	TestEqual(TEXT("Resistance is capped without penetration"),
		FCalc::EffectiveResistance(200.0f, 0.0f), 70.0f);
	TestEqual(TEXT("Negative resistance is bounded"),
		FCalc::EffectiveResistance(-9999.0f, 0.0f), FCalc::ResistanceFloor);
	return true;
}

CATACLYSM_TEST(FCataclysmPenetrationOvershootTest,
	"Cataclysm.Damage.PenetrationPastATargetsResistanceGrantsNothing")
{
	using FCalc = UCataclysmDamageCalculation;

	// ISSUE #482. The design document forbids over-stacked penetration turning
	// into a damage multiplier. 35% is the Abyssal Warden's resistance, the
	// worked example the document uses and the highest in the vertical slice.
	// Before the fix, 50 penetration gave -15% and 115% of a hit landed.
	for (const float Penetration : { 35.0f, 50.0f, 80.0f, 200.0f })
	{
		TestEqual(TEXT("Penetration stops at zero resistance"),
			FCalc::EffectiveResistance(35.0f, Penetration), 0.0f);
	}

	// Every point up to the target's resistance is worth the same, and every
	// point past it is worth nothing. That is what makes it a defence-stripping
	// stat rather than a scaling one.
	TestEqual(TEXT("A point below the target's resistance still bites"),
		FCalc::EffectiveResistance(35.0f, 20.0f), 15.0f);

	// A natively negative resistance is left where it is. Enchantments inflict
	// that state on purpose; penetration must not manufacture it.
	TestEqual(TEXT("Penetration does not deepen a native negative"),
		FCalc::EffectiveResistance(-25.0f, 60.0f), -25.0f);
	TestEqual(TEXT("A native negative still takes extra damage"),
		FCalc::EffectiveResistance(-25.0f, 0.0f), -25.0f);
	return true;
}

// --------------------------------------------------------------------------
// The order, against a real set of attributes
// --------------------------------------------------------------------------

CATACLYSM_TEST(FCataclysmEvasionTest, "Cataclysm.Damage.EvasionAvoidsDirectAttacksOnly")
{
	UWorld* World = CataclysmDamageTest::MakeWorld();
	{
		const CataclysmDamageTest::FScopedDefender D(World);
		D.Combat->SetEvasion(100.0f);

		FCataclysmIncomingHit Direct;
		Direct.Damage = 1000.0f;
		const FCataclysmDamageResult Evaded = D.Resolve(Direct, 1, /*EvasionRoll=*/0.0f);
		TestTrue(TEXT("A direct attack is evaded"), Evaded.bEvaded);
		TestEqual(TEXT("An evaded hit deals nothing"), Evaded.DealtToHealth, 0.0f);

		// Area damage lands regardless. This is why evasion's cap can be soft.
		FCataclysmIncomingHit Area = Direct;
		Area.bIsArea = true;
		const FCataclysmDamageResult Landed = D.Resolve(Area, 1, /*EvasionRoll=*/0.0f);
		TestFalse(TEXT("Area damage is not evaded"), Landed.bEvaded);
		TestEqual(TEXT("Area damage lands in full"), Landed.DealtToHealth, 1000.0f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmTickEvasionTest,
	"Cataclysm.Damage.ATickOfDamageOverTimeIsNeverEvaded")
{
	// ISSUE #1584. Evasion is for direct attacks, which the design's damage
	// table says in those words, and a tick of damage over time is not one.
	// Until this, a defender's evasion was rolled against every tick, so an
	// Imp's 25% stopped about a quarter of the bleed on it.
	UWorld* World = CataclysmDamageTest::MakeWorld();
	{
		const CataclysmDamageTest::FScopedDefender D(World);
		D.Combat->SetEvasion(100.0f);

		FCataclysmIncomingHit Direct;
		Direct.Damage = 1000.0f;

		// THE CONTROL, AND WITHOUT IT THIS TEST WOULD PASS AGAINST A BUILD THAT
		// HAD SWITCHED EVASION OFF ALTOGETHER. The same defender at the same
		// roll evades a direct blow.
		TestTrue(TEXT("a direct blow at this roll is evaded"),
			D.Resolve(Direct, 1, /*EvasionRoll=*/0.0f).bEvaded);

		FCataclysmIncomingHit Tick = Direct;
		Tick.bIsDamageOverTime = true;
		const FCataclysmDamageResult Landed =
			D.Resolve(Tick, 1, /*EvasionRoll=*/0.0f);
		TestFalse(TEXT("a tick of damage over time is not evaded"),
			Landed.bEvaded);
		TestEqual(TEXT("and it lands in full"), Landed.DealtToHealth, 1000.0f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmBlockTest, "Cataclysm.Damage.BlockRemovesHalfAndAppliesToArea")
{
	UWorld* World = CataclysmDamageTest::MakeWorld();
	{
		const CataclysmDamageTest::FScopedDefender D(World);
		D.Combat->SetBlockChance(100.0f);

		FCataclysmIncomingHit Incoming;
		Incoming.Damage = 1000.0f;
		const FCataclysmDamageResult Blocked =
			D.Resolve(Incoming, 1, /*EvasionRoll=*/100.0f, /*BlockRoll=*/0.0f);
		TestTrue(TEXT("The hit is blocked"), Blocked.bBlocked);
		TestEqual(TEXT("A block removes exactly half"), Blocked.DealtToHealth, 500.0f);

		// Unlike evasion, block works against area damage.
		Incoming.bIsArea = true;
		const FCataclysmDamageResult Area =
			D.Resolve(Incoming, 1, /*EvasionRoll=*/100.0f, /*BlockRoll=*/0.0f);
		TestEqual(TEXT("Block applies to area damage"), Area.DealtToHealth, 500.0f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmEnergyShieldTest,
	"Cataclysm.Damage.EnergyShieldAbsorbsBeforeHealthAndEveryTickAndHoldsABleedOff")
{
	UWorld* World = CataclysmDamageTest::MakeWorld();
	{
		const CataclysmDamageTest::FScopedDefender D(World);
		D.Vitals->SetMaxEnergyShield(400.0f);
		D.Vitals->SetEnergyShield(400.0f);

		const FCataclysmDamageResult Ordinary = D.Hit(1000.0f);
		TestEqual(TEXT("The shield absorbs what it can"), Ordinary.AbsorbedByShield, 400.0f);
		TestEqual(TEXT("Health takes the rest"), Ordinary.DealtToHealth, 600.0f);

		// A TICK THAT IS NOT A BLEED IS ABSORBED LIKE A HIT. The project owner,
		// 2026-09-18: "every DoT except bleed reaches ES." Issue #2014. Until
		// then every tick passed straight through, and this case asserted it.
		FCataclysmIncomingHit Dot;
		Dot.Damage = 1000.0f;
		Dot.bIsDamageOverTime = true;
		const FCataclysmDamageResult OverTime = D.Resolve(Dot);
		TestEqual(TEXT("The shield absorbs what it can of a tick that is not a bleed"),
			OverTime.AbsorbedByShield, 400.0f);
		TestEqual(TEXT("and health takes the rest of it"),
			OverTime.DealtToHealth, 600.0f);

		// A BLEED DEALS NOTHING WHILE THE SHIELD HOLDS. The owner, 2026-11-26:
		// "Bleed deals no damage while the target has energy shield." Until then
		// it passed straight through to health, and this case asserted that.
		D.Vitals->SetEnergyShield(400.0f);
		FCataclysmIncomingHit Bleed = Dot;
		Bleed.bIsBleed = true;
		const FCataclysmDamageResult Bled = D.Resolve(Bleed);
		TestEqual(TEXT("The shield absorbs none of a bleed"),
			Bled.AbsorbedByShield, 0.0f);
		TestEqual(TEXT("and a bleed takes nothing from health while the shield holds"),
			Bled.DealtToHealth, 0.0f);

		// THE CONTROL: with the shield gone, the same bleed reaches health in full.
		D.Vitals->SetEnergyShield(0.0f);
		const FCataclysmDamageResult BledUnshielded = D.Resolve(Bleed);
		TestEqual(TEXT("CONTROL: with no shield the bleed reaches health in full"),
			BledUnshielded.DealtToHealth, 1000.0f);

		// AND A TICK THAT IGNORES THE SHIELD -- Void Splinter's, since 2026-11-26 -- goes to health past a full one.
		D.Vitals->SetEnergyShield(400.0f);
		FCataclysmIncomingHit PastTheShield = Dot;
		PastTheShield.bIgnoresEnergyShield = true;
		const FCataclysmDamageResult Past = D.Resolve(PastTheShield);
		TestEqual(TEXT("a tick that ignores the shield leaves it whole"), Past.AbsorbedByShield, 0.0f);
		TestEqual(TEXT("and reaches health in full"), Past.DealtToHealth, 1000.0f);

		// AND THE MASOCHIST'S CONVERTED DAMAGE, laid as a bleed by The Breaking Point, still reaches health past a full
		// shield: it is damage already taken and deferred, and met every defence when it was converted. Ruled by the
		// coordinating session on 2026-11-26. Its control is the bleed above, which deals nothing on the same shield.
		D.Vitals->SetEnergyShield(400.0f);
		FCataclysmIncomingHit Converted = Bleed;
		Converted.bIsConvertedDamage = true;
		const FCataclysmDamageResult Deferred = D.Resolve(Converted);
		TestEqual(TEXT("converted damage arriving as a bleed takes nothing from the shield"), Deferred.AbsorbedByShield, 0.0f);
		TestEqual(TEXT("and reaches health in full past it"), Deferred.DealtToHealth, 1000.0f);
	}
	World->DestroyWorld(false);
	return true;
}

// THIS CLASS NAME MUST NOT GO BACK TO FCataclysmWeaponSubtypeTest. Unreal
// registers a test under its CLASS name and compares those without regard to
// case, so that name and FCataclysmWeaponSubTypeTest in
// CataclysmWeaponSlotsTests.cpp were one key. The second to register was
// refused with a log warning and did not run for a month. Issue #1666.
CATACLYSM_TEST(FCataclysmSlashingAndMagicPoolsTest,
	"Cataclysm.Damage.SlashingAndMagicTargetDifferentPools")
{
	UWorld* World = CataclysmDamageTest::MakeWorld();
	{
		const CataclysmDamageTest::FScopedDefender D(World);

		FCataclysmIncomingHit Slashing;
		Slashing.Damage = 1000.0f;
		Slashing.bIsSlashing = true;
		TestEqual(TEXT("Slashing adds ten per cent against health"),
			D.Resolve(Slashing).DealtToHealth, 1100.0f);

		D.Vitals->SetMaxEnergyShield(10'000.0f);
		D.Vitals->SetEnergyShield(10'000.0f);

		FCataclysmIncomingHit Magic;
		Magic.Damage = 1000.0f;
		Magic.bIsMagic = true;
		const FCataclysmDamageResult MagicHit = D.Resolve(Magic);
		TestEqual(TEXT("Magic strips ten per cent more shield"),
			MagicHit.AbsorbedByShield, 1100.0f);

		// And it must not destroy more raw damage than the hit contained.
		TestEqual(TEXT("Magic still deals nothing to health through a full shield"),
			MagicHit.DealtToHealth, 0.0f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmNoImmunityTest,
	"Cataclysm.Damage.StackingEveryLayerStillLetsDamageThrough")
{
	UWorld* World = CataclysmDamageTest::MakeWorld();
	{
		const CataclysmDamageTest::FScopedDefender D(World);
		D.Combat->SetArmor(1'000'000.0f);
		D.Resistances->SetDemonicResistance(300.0f);

		FCataclysmIncomingHit Incoming;
		Incoming.Damage = 1'000'000.0f;
		Incoming.DamageType = TEXT("Demonic");

		// IT ASKS AT AND ABOVE 100 FLAT REDUCTION, WHICH IT DID NOT UNTIL ISSUE
		// #644. This test set damage reduction to 90 and passed, one step below
		// the value that broke it: at exactly 100 that layer removed the whole
		// hit and this assertion was false. So the one guard aimed at immunity
		// was passing because of the number it happened to pick rather than
		// because anything stopped the layer.
		const float Reductions[] = { 90.0f, 100.0f, 1'000.0f };
		for (const float Reduction : Reductions)
		{
			D.Combat->SetDamageReduction(Reduction);

			// If any combination reached immunity, a character at the caps would
			// be unkillable and the difficulty system would stop meaning
			// anything.
			TestTrue(*FString::Printf(
				TEXT("damage gets through at %.0f%% flat reduction"), Reduction),
				D.Resolve(Incoming).DealtToHealth > 0.0f);
		}
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmDamageReductionCapTest,
	"Cataclysm.Damage.FlatDamageReductionStopsRisingAtItsCap")
{
	// A HARD CAP, WHICH IS WHAT SEPARATES IT FROM RESISTANCE'S SOFT ONE. Over-
	// capped resistance is worth having because penetration is subtracted before
	// the cap; nothing in the game penetrates this layer, so everything past the
	// cap is worth exactly nothing.
	TestEqual(TEXT("below the cap it is worth what it says"),
		UCataclysmDamageCalculation::EffectiveDamageReduction(20.0f), 20.0f);
	TestEqual(TEXT("at the cap it is worth the cap"),
		UCataclysmDamageCalculation::EffectiveDamageReduction(
			UCataclysmDamageCalculation::DamageReductionCap),
		UCataclysmDamageCalculation::DamageReductionCap);
	TestEqual(TEXT("past the cap it is still worth only the cap"),
		UCataclysmDamageCalculation::EffectiveDamageReduction(99.0f),
		UCataclysmDamageCalculation::DamageReductionCap);
	TestEqual(TEXT("and far past it, the same"),
		UCataclysmDamageCalculation::EffectiveDamageReduction(100'000.0f),
		UCataclysmDamageCalculation::DamageReductionCap);

	// A NEGATIVE IS FLOORED RATHER THAN ALLOWED TO ADD DAMAGE. That is the one
	// place this differs from EffectiveResistance, which floors at -100 because
	// a negative resistance is a real state several enchantments inflict.
	TestEqual(TEXT("a negative is worth nothing rather than extra damage"),
		UCataclysmDamageCalculation::EffectiveDamageReduction(-40.0f), 0.0f);

	// AND THE CAP IS THE ARMOUR CAP, on purpose, so the design has one figure
	// for the most a single unconditional mitigation layer may remove.
	TestEqual(TEXT("the cap is the same figure as the armour cap"),
		UCataclysmDamageCalculation::DamageReductionCap,
		UCataclysmDamageCalculation::ArmorReductionCap);

	return true;
}

// --------------------------------------------------------------------------
// The multiplicative damage reduction bucket. Issue #665.
//
// WHY THERE ARE TWO BUCKETS. Twelve passive tree nodes -- eleven in the Bulwark
// tree and one in the Saboteur tree -- grant damage reduction and call it
// "(multiplicative)". The project owner confirmed on 2026-08-17 that the word
// means "more", which is what Path of Exile and Last Epoch both call it, so each
// such source removes a share of what the ones before it left rather than adding
// into the pool the 75% cap bounds.
//
// NOTHING GRANTS ONE YET. No code in game/Source loads a passive tree, so every
// character sits at zero and no existing behaviour changes. What is built and
// tested here is the arithmetic that consumes it.
// --------------------------------------------------------------------------

CATACLYSM_TEST(FCataclysmMoreDamageReductionDoesNotAddTest,
	"Cataclysm.Damage.TwoMultiplicativeReductionsDoNotAddTogether")
{
	using FCalc = UCataclysmDamageCalculation;

	// THE ENTIRE DIFFERENCE BETWEEN THE TWO BUCKETS, and the reason the second
	// one exists. Twenty and twenty remove 36%, because the second removes a
	// fifth of the 80% the first left.
	TestEqual(TEXT("two sources of 20% remove 36% and not 40%"),
		FCalc::CombinedMoreDamageReduction({ 20.0f, 20.0f }), 36.0f, 0.001f);

	TestEqual(TEXT("one source is worth what it says"),
		FCalc::CombinedMoreDamageReduction({ 20.0f }), 20.0f, 0.001f);

	TestEqual(TEXT("no sources remove nothing"),
		FCalc::CombinedMoreDamageReduction({}), 0.0f, 0.001f);

	// THE 75% CAP DOES NOT REACH THIS BUCKET, by the owner's ruling. Four
	// sources of 30% pass it without any source doing so.
	TestTrue(TEXT("four sources of 30% pass the additive pool's cap"),
		FCalc::CombinedMoreDamageReduction({ 30.0f, 30.0f, 30.0f, 30.0f })
			> FCalc::DamageReductionCap);

	// A NEGATIVE IS FLOORED, the same way the additive pool's is: nothing in the
	// design grants a source that increases damage taken.
	TestEqual(TEXT("a negative source removes nothing rather than adding damage"),
		FCalc::CombinedMoreDamageReduction({ -40.0f }), 0.0f, 0.001f);

	return true;
}

CATACLYSM_TEST(FCataclysmMoreDamageReductionCannotReachImmunityTest,
	"Cataclysm.Damage.StackingMultiplicativeReductionNeverReachesImmunity")
{
	using FCalc = UCataclysmDamageCalculation;

	// THIS IS WHAT STANDS IN FOR A CAP. The design says "No combination of these
	// layers reaches immunity. Each has either a cap or a curve that cannot reach
	// zero damage." This bucket is the curve kind, so the property that has to
	// hold is that the product never reaches one.
	// FORTY SOURCES OF 50% IS THE CASE THAT CAUGHT A REAL DEFECT. Exact
	// arithmetic leaves 9.1e-13 of the damage, but a float carries about seven
	// decimal digits, so `100 * (1 - 9.1e-13)` rounded to exactly 100.0f and this
	// assertion failed the first time it was run. Multiplicative stacking cannot
	// reach immunity in mathematics and could reach it here, so the combination
	// is bounded as well as each source.
	TArray<float> Many;
	for (int32 Index = 0; Index < 40; ++Index)
	{
		Many.Add(50.0f);
	}
	TestTrue(TEXT("forty sources of 50% still leave something"),
		FCalc::CombinedMoreDamageReduction(Many) < 100.0f);

	// AND THE ARITHMETIC THAT MATTERS, ASKED DIRECTLY: a hit still lands.
	TestTrue(TEXT("and a hit against them still deals damage"),
		1'000'000.0f
			* (1.0f - FCalc::CombinedMoreDamageReduction(Many) / 100.0f) > 0.0f);

	// A SINGLE SOURCE OF 100 WOULD BE EXACT IMMUNITY, which stacking cannot
	// prevent on its own, so one source is separately bounded. That is the
	// failure the 75% cap was added for under issue #644.
	TestEqual(TEXT("one source of 100% is held below immunity"),
		FCalc::CombinedMoreDamageReduction({ 100.0f }),
		FCalc::MoreDamageReductionCap, 0.001f);

	TestTrue(TEXT("and that bound is not the additive pool's cap"),
		FCalc::MoreDamageReductionCap > FCalc::DamageReductionCap);

	return true;
}

CATACLYSM_TEST(FCataclysmBothReductionBucketsApplyTest,
	"Cataclysm.Damage.BothDamageReductionBucketsApplyOneAfterTheOther")
{
	UWorld* World = CataclysmDamageTest::MakeWorld();
	{
		const CataclysmDamageTest::FScopedDefender D(World);

		FCataclysmIncomingHit Incoming;
		Incoming.Damage = 1'000.0f;

		// The pool at its cap and one multiplicative source of 20%. If the two
		// were summed this would read 50; if the multiplicative source joined the
		// pool before capping it would read 250.
		D.Combat->SetDamageReduction(75.0f);
		D.Combat->SetDamageReductionMore(20.0f);

		TestEqual(TEXT("75% then 20% leaves a fifth of the hit"),
			D.Resolve(Incoming).DealtToHealth, 200.0f, 0.1f);

		// AND A CHARACTER WITH NEITHER IS UNCHANGED, which is every character in
		// the game today, because nothing grants either from a passive tree yet.
		D.Combat->SetDamageReduction(0.0f);
		D.Combat->SetDamageReductionMore(0.0f);
		TestEqual(TEXT("a character with neither takes the whole hit"),
			D.Resolve(Incoming).DealtToHealth, 1'000.0f, 0.1f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmDamageReductionCapAppliesToAHitTest,
	"Cataclysm.Damage.TheFlatReductionCapReachesARealHit")
{
	// The check above is arithmetic on a static function. This one proves the
	// mitigation order actually calls it, which is the half that a cap declared
	// and never applied would still pass.
	UWorld* World = CataclysmDamageTest::MakeWorld();
	{
		const CataclysmDamageTest::FScopedDefender D(World);

		FCataclysmIncomingHit Incoming;
		Incoming.Damage = 1'000.0f;

		D.Combat->SetDamageReduction(35.95f);
		TestEqual(TEXT("the most gear and a class can reach still applies in full"),
			D.Resolve(Incoming).DealtToHealth, 640.5f, 0.01f);

		D.Combat->SetDamageReduction(
			UCataclysmDamageCalculation::DamageReductionCap);
		const float AtCap = D.Resolve(Incoming).DealtToHealth;
		TestEqual(TEXT("at the cap a quarter of the hit lands"), AtCap, 250.0f,
			0.01f);

		D.Combat->SetDamageReduction(100.0f);
		TestEqual(TEXT("and at 100, which used to be immunity, the same quarter"),
			D.Resolve(Incoming).DealtToHealth, AtCap, 0.01f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmDamageAppliesThroughTheMetaAttributeTest,
	"Cataclysm.Damage.TheMetaAttributeUsesTheCalculation")
{
	UWorld* World = CataclysmDamageTest::MakeWorld();
	{
		const CataclysmDamageTest::FScopedDefender D(World);
		D.Vitals->SetMaxHealth(1000.0f);
		D.Vitals->SetHealth(1000.0f);
		D.Vitals->SetMaxEnergyShield(300.0f);
		D.Vitals->SetEnergyShield(300.0f);
		D.Combat->SetArmor(800.0f);

		// Dealt through a real gameplay effect, not by calling the calculation
		// directly, so this covers the wiring in PostGameplayEffectExecute.
		//
		// Armor at 800 against K of 800 removes exactly half, so 400 becomes
		// 200. The shield then absorbs all 200 and health is untouched. Before
		// this calculation existed, damage went straight to health and both
		// armor and the shield were ignored, so health would have dropped to
		// 600 and the shield would still be full.
		D.ApplyDamageThroughMetaAttribute(400.0f);

		TestEqual(TEXT("Health is untouched"), D.Vitals->GetHealth(), 1000.0f);
		TestEqual(TEXT("The shield absorbed the half that armor left"),
			D.Vitals->GetEnergyShield(), 100.0f);
		TestEqual(TEXT("The damage meta attribute is consumed"),
			D.Vitals->GetDamage(), 0.0f);
	}
	World->DestroyWorld(false);
	return true;
}

// ---------------------------------------------------------------------------
// A defence that depends on the state the defender is in
// ---------------------------------------------------------------------------

CATACLYSM_TEST(FCataclysmDefenceReadsScaledBonusesTest,
	"Cataclysm.Damage.ArmourAndDamageReductionSeeABonusThatGrowsWithTheDefendersState")
{
	using namespace CataclysmDamageTest;

	// WHAT THIS PINS AND WHY IT IS NOT TIDINESS. Issue #1022. `Resolve` used to
	// read both of these straight off their gameplay attributes, and a modifier
	// carrying a condition or a scale is NEVER folded into an attribute -- the
	// character sheet evaluates the pipeline with every reading unknown, so a
	// scaling row answers nothing there on purpose. The consequence was that
	// such a row on armour or on damage reduction was worth nothing and nothing
	// reported it: the arithmetic ran and the number was simply the unmodified
	// one.
	//
	// TWO MASOCHIST NODES ARE EXACTLY THIS SHAPE. Battle-Scarred grants "+2%
	// increased Armor per point for each unique debuff on you" and Endurance in
	// Suffering grants damage reduction the same way.
	//
	// THE TEST BREAKS IN BOTH DIRECTIONS. A defender carrying no debuff must take
	// the same damage it always did, and one carrying debuffs must take less. The
	// first half is what would fail against a build that granted the bonus
	// unconditionally; the second is what would fail against a plain attribute
	// read.

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}

	// ONE STAT PER DEFENDER, AND THAT IS THE POINT OF THE SHAPE. A single
	// defender carrying a scaling row on BOTH stats would still take less damage
	// when only one of the two reads were fixed, so the test would pass against
	// half a fix and say nothing. Each stat gets its own defender and its own
	// assertion, so breaking either read fails on its own line.
	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	const FGameplayTag Stunned = UCataclysmSkillEffects::StunnedTag();
	if (!TestTrue(TEXT("the vocabulary has both tags"),
				  Bleed.IsValid() && Stunned.IsValid()))
	{
		World->DestroyWorld(false);
		return false;
	}

	// A scaling row, shared by the two cases below. Its VALUE differs; nothing
	// else about it does.
	FCataclysmStatModifier PerDebuff;
	PerDebuff.Bucket = ECataclysmStatBucket::Increased;
	PerDebuff.Source = ECataclysmModifierSource::PassiveKeystone;
	PerDebuff.Scale = ECataclysmStatScale::PerDebuffCarried;
	PerDebuff.ScaleStep = 1.0f;

	// ---- Armour on its own -------------------------------------------------
	{
		const FScopedDefender D(World);

		// A BASE ON THE ATTRIBUTE, WHICH IS WHERE AN UNCONDITIONAL ANSWER LIVES.
		// Damage reduction is left at nothing so this case can only move if the
		// ARMOUR step reads the stat line.
		D.Combat->SetArmor(800.0f);

		const float Unmodified = D.Hit(400.0f).DealtToHealth;
		TestTrue(TEXT("an unmodified hit lands for something"), Unmodified > 0.0f);

		// AND A STAT LINE SAYING WHERE THAT CAME FROM, which is what
		// `UCataclysmPlayerClassStats::ApplyTo` records for a real player and
		// what `StatForSkill` re-evaluates.
		FCataclysmStatModifier ArmourPerDebuff = PerDebuff;
		ArmourPerDebuff.Value = 100.0f;

		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Armour = Inputs.FindOrAdd(FName(TEXT("armor")));
		Armour.Base = 800.0f;
		Armour.Modifiers = { ArmourPerDebuff };
		D.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

		// CARRYING NOTHING CHANGES NOTHING. This is the half that catches a bonus
		// granted unconditionally, and it also says the attribute and the
		// re-evaluated stat line agree when there is nothing to add.
		TestEqual(TEXT("armour: with no debuff the hit is what it was"),
			D.Hit(400.0f).DealtToHealth, Unmodified, 0.01f);

		UCataclysmSkillEffects::ApplyTagForDuration(D.Actor, D.Actor, Bleed, 30.0f);
		UCataclysmSkillEffects::ApplyTagForDuration(D.Actor, D.Actor, Stunned, 30.0f);
		TestEqual(TEXT("armour: the defender carries two debuffs"),
			UCataclysmDebuffs::CountOn(D.AbilitySystem), 2);

		TestTrue(TEXT("armour: two debuffs is +200% armour and the hit shrinks"),
			D.Hit(400.0f).DealtToHealth < Unmodified);
	}

	// ---- Flat damage reduction on its own ----------------------------------
	{
		const FScopedDefender D(World);

		// ARMOUR AT NOTHING, so this case can only move if the DAMAGE REDUCTION
		// step reads the stat line.
		D.Combat->SetDamageReduction(10.0f);

		const float Unmodified = D.Hit(400.0f).DealtToHealth;
		TestTrue(TEXT("an unmodified hit lands for something"), Unmodified > 0.0f);

		FCataclysmStatModifier ReductionPerDebuff = PerDebuff;
		ReductionPerDebuff.Value = 100.0f;

		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Reduction =
			Inputs.FindOrAdd(FName(TEXT("damage_reduction")));
		Reduction.Base = 10.0f;
		Reduction.Modifiers = { ReductionPerDebuff };
		D.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

		TestEqual(TEXT("reduction: with no debuff the hit is what it was"),
			D.Hit(400.0f).DealtToHealth, Unmodified, 0.01f);

		UCataclysmSkillEffects::ApplyTagForDuration(D.Actor, D.Actor, Bleed, 30.0f);
		UCataclysmSkillEffects::ApplyTagForDuration(D.Actor, D.Actor, Stunned, 30.0f);
		TestEqual(TEXT("reduction: the defender carries two debuffs"),
			UCataclysmDebuffs::CountOn(D.AbilitySystem), 2);

		const float WhileDebuffed = D.Hit(400.0f).DealtToHealth;
		TestTrue(TEXT("reduction: two debuffs is +200 points and the hit shrinks"),
			WhileDebuffed < Unmodified);

		// AND THE CAP STILL BINDS. Ten plus two hundred percentage points would be
		// outright immunity without `EffectiveDamageReduction`, so a hit still has
		// to land for something. Issue #644 is the incident behind that rule.
		TestTrue(TEXT("reduction: and still lands, because the cap binds"),
			WhileDebuffed > 0.0f);
	}

	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmDamageTakenStepTest,
	"Cataclysm.Damage.HowMuchDamageACharacterTakesIsItsOwnStep")
{
	using namespace CataclysmDamageTest;
	using FCalc = UCataclysmDamageCalculation;

	// THE NINTH STEP. Issue #1026. `damage_taken` is a percentage where 100 is
	// normal, so 120 is a fifth more of whatever the layers above it left and 75
	// is a quarter less. Three Masochist nodes move it.
	//
	// A SECOND STAT FOR A DAMAGE OVER TIME TICK, AND A TICK MEETS BOTH. A
	// modifier cannot be scoped to the kind of blow arriving, so the hit's own
	// nature picks which stats are read. Echoes of Agony is the only source of
	// the second one.
	//
	// NEARLY EVERY CASE HERE MOVES ONE STAT ONLY, and that is deliberate. A
	// defender carrying both at once would still take less damage if only one of
	// the two reads were built, so such a test would pass against half a fix and
	// say nothing. The fifth case is the one that checks the two multiply.

	UWorld* World = MakeWorld();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}

	FCataclysmIncomingHit Tick;
	Tick.Damage = 400.0f;
	Tick.bIsDamageOverTime = true;

	// ---- A hundred changes nothing, which is what makes it the identity ----
	{
		const FScopedDefender D(World);
		TestEqual(TEXT("both attributes start at a hundred"),
			D.Combat->GetDamageTaken(), FCalc::NormalDamageTaken);
		TestEqual(TEXT("including the damage over time one"),
			D.Combat->GetDamageOverTimeTaken(), FCalc::NormalDamageTaken);

		// A DEFENDER WITH NOTHING ELSE ON IT TAKES THE WHOLE HIT. No armour, no
		// resistance, no reduction, so the arithmetic is this step alone, and a
		// build dividing by 100 in the wrong direction would be obvious.
		TestEqual(TEXT("so a bare defender takes the hit in full"),
			D.Hit(400.0f).DealtToHealth, 400.0f, 0.01f);
		TestEqual(TEXT("and so does a damage over time tick"),
			D.Resolve(Tick).DealtToHealth, 400.0f, 0.01f);
	}

	// ---- Taking more, which no existing stat could express -----------------
	{
		const FScopedDefender D(World);
		D.Combat->SetDamageTaken(120.0f);

		// A FIFTH MORE. `DamageReductionMore` is clamped to zero and above, so
		// nothing before this could make a character take MORE damage at all.
		// A drawback that says "take 20% more damage" is such a row.
		TestEqual(TEXT("120 means a fifth more of the hit"),
			D.Hit(400.0f).DealtToHealth, 480.0f, 0.01f);
	}

	// ---- Taking less -------------------------------------------------------
	{
		const FScopedDefender D(World);
		D.Combat->SetDamageTaken(75.0f);
		TestEqual(TEXT("75 means a quarter less"),
			D.Hit(400.0f).DealtToHealth, 300.0f, 0.01f);

		// AND IT APPLIES TO A DAMAGE OVER TIME TICK TOO, because it is every
		// hit. A build that read it only for a direct hit would pass every case
		// above and fail here.
		TestEqual(TEXT("and it applies to a damage over time tick as well"),
			D.Resolve(Tick).DealtToHealth, 300.0f, 0.01f);
	}

	// ---- The damage over time stat, which a direct hit must NOT meet --------
	{
		const FScopedDefender D(World);
		D.Combat->SetDamageOverTimeTaken(90.0f);

		// THIS HALF CATCHES A BUILD THAT READ IT UNCONDITIONALLY, and it is the
		// direction a test of the reduction alone cannot see. Echoes of Agony
		// says "damage taken from damage over time effects", so a direct hit has
		// to be untouched.
		TestEqual(TEXT("a direct hit does not meet the damage over time stat"),
			D.Hit(400.0f).DealtToHealth, 400.0f, 0.01f);
		TestEqual(TEXT("and a tick takes a tenth less"),
			D.Resolve(Tick).DealtToHealth, 360.0f, 0.01f);
	}

	// ---- Both at once, on a tick, multiplying ------------------------------
	{
		const FScopedDefender D(World);
		D.Combat->SetDamageTaken(75.0f);
		D.Combat->SetDamageOverTimeTaken(90.0f);

		// 0.75 x 0.90 AND NOT 0.65. Two separate stats each with a bucket of
		// their own cannot flatten into one sum, and a build that added the two
		// reductions together would answer 260 here.
		TestEqual(TEXT("a tick meets both, and they multiply"),
			D.Resolve(Tick).DealtToHealth, 270.0f, 0.01f);
		TestEqual(TEXT("while a direct hit meets only the first"),
			D.Hit(400.0f).DealtToHealth, 300.0f, 0.01f);
	}

	// ---- A negative never turns a hit into healing -------------------------
	{
		const FScopedDefender D(World);
		D.Combat->SetDamageTaken(-50.0f);

		// FLOORED AT NOTHING. No node writes a negative today; the floor is here
		// so that a future set of reductions summing past a hundred takes a hit
		// to zero rather than healing the character it landed on.
		TestEqual(TEXT("a negative damage taken removes the hit rather than "
					   "reversing it"),
			D.Hit(400.0f).DealtToHealth, 0.0f, 0.01f);
	}

	// ---- It sits before the energy shield, which is the one placement that
	//      changes a number -------------------------------------------------
	{
		const FScopedDefender D(World);
		D.Vitals->SetMaxEnergyShield(1'000.0f);
		D.Vitals->SetEnergyShield(1'000.0f);
		D.Combat->SetDamageTaken(200.0f);

		// A DOUBLED BLOW SPENDS DOUBLE THE SHIELD. That is the whole reason the
		// step sits where it does: every layer above it is a multiplication, so
		// its position among those cannot be measured, and the shield is a
		// minimum, so this can. A build applying the stat AFTER the shield would
		// absorb 400 here and deal nothing to health.
		const FCataclysmDamageResult Absorbed = D.Hit(400.0f);
		TestEqual(TEXT("the shield absorbs the amplified blow, not the raw one"),
			Absorbed.AbsorbedByShield, 800.0f, 0.01f);
		TestEqual(TEXT("and nothing reaches health"),
			Absorbed.DealtToHealth, 0.0f, 0.01f);
	}

	World->DestroyWorld(false);
	return true;
}

// --------------------------------------------------------------------------
// The difficulty tier takes resistance off the player. Issue #1229.
// --------------------------------------------------------------------------

namespace CataclysmResistancePenaltyTest
{
	/** The console variable, so a test can set the tier and put it back. */
	static IConsoleVariable* TierVariable()
	{
		return IConsoleManager::Get().FindConsoleVariable(
			TEXT("Cataclysm.DifficultyTier"));
	}
}

/**
 * The penalty is nothing before difficulty tier 4 and one step per tier after.
 *
 * WHY A PENALTY EXISTS. The resistance cap is 70 and never moved, so a player
 * needed exactly 70 at every tier from one to eight. That fixed target is what
 * forced every resistance affix to be small, and the worst roll of the
 * all-resistances affix was 0.60. Moving the target is what buys the room.
 *
 * PURE ARITHMETIC, SO NO WORLD IS BUILT. Whether it reaches a hit is the next
 * test's subject; this one is only about the shape of the ramp.
 */
CATACLYSM_TEST(FCataclysmResistancePenaltyRampTest,
	"Cataclysm.Damage.TheResistancePenaltyStartsAtTierFourAndSteps")
{
	using Damage = UCataclysmDamageCalculation;

	// NOTHING BEFORE THE FIRST PENALISED TIER, which is what keeps the early
	// game exactly as it was. A character at tiers 1 to 3 has almost no
	// resistance gear and a penalty there would punish the one group least
	// able to answer it.
	for (int32 Tier = 1; Tier < Damage::FirstPenalisedDifficultyTier; ++Tier)
	{
		TestEqual(FString::Printf(
			TEXT("difficulty tier %d takes nothing off"), Tier),
			Damage::ResistancePenaltyAt(Tier), 0.0f, 0.001f);
	}

	// AND IT NEVER HANDS RESISTANCE OUT. The arithmetic subtracts before it
	// floors, so an unfloored version answers a negative number here and
	// nowhere else. Neither tier is reachable in play, which is why the
	// floor could rot unnoticed without this.
	TestEqual(TEXT("tier zero takes nothing off rather than adding"),
		Damage::ResistancePenaltyAt(0), 0.0f, 0.001f);
	TestEqual(TEXT("and neither does a negative tier"),
		Damage::ResistancePenaltyAt(-5), 0.0f, 0.001f);

	// ONE STEP PER TIER FROM THE FIRST PENALISED ONE, so tier 8 takes 75 and a
	// player needs 145 to sit at the 70 cap.
	for (int32 Tier = Damage::FirstPenalisedDifficultyTier; Tier <= 8; ++Tier)
	{
		const float Expected =
			(Tier - Damage::FirstPenalisedDifficultyTier + 1)
			* Damage::ResistancePenaltyPerTier;
		TestEqual(FString::Printf(
			TEXT("difficulty tier %d takes %.0f off"), Tier, Expected),
			Damage::ResistancePenaltyAt(Tier), Expected, 0.001f);
	}

	// THE FIGURE THE DESIGN DOCUMENT'S TABLE STATES, written out rather than
	// derived, so a change to either constant fails here by number as well as
	// by shape.
	TestEqual(TEXT("difficulty tier 8 takes exactly 75 off"),
		Damage::ResistancePenaltyAt(8), 75.0f, 0.001f);

	return true;
}

/**
 * It reaches a player and never an enemy.
 *
 * WHY THE DISTINCTION IS LOAD-BEARING. An enemy carries its own resistance,
 * and a penalty taken from both sides would cancel out and change nothing at
 * all -- so a version that forgot the check would look like it worked.
 */
CATACLYSM_TEST(FCataclysmResistancePenaltyReachesThePlayerTest,
	"Cataclysm.Damage.TheResistancePenaltyReachesAPlayerAndNotAnEnemy")
{
	using namespace CataclysmDamageTest;
	using namespace CataclysmResistancePenaltyTest;

	IConsoleVariable* Tier = TierVariable();
	if (!TestNotNull(TEXT("the Cataclysm.DifficultyTier console variable"),
					 Tier))
	{
		return false;
	}

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}

	const int32 Was = Tier->GetInt();
	ON_SCOPE_EXIT
	{
		// PUT BACK WHATEVER IT WAS, because the console variable is global and
		// every other test in the run reads it through
		// ACataclysmGameMode::DifficultyTierFor.
		Tier->Set(Was, ECVF_SetByConsole);
		World->DestroyWorld(/*bInformEngineOfWorld=*/false);
	};

	// AN ENEMY FIRST, so the player figure below is evidence of the rule
	// rather than of the tier being set at all.
	Tier->Set(8, ECVF_SetByConsole);

	AActor* Enemy = World->SpawnActor<AActor>();
	UCataclysmAbilitySystemComponent* EnemyAbilities =
		NewObject<UCataclysmAbilitySystemComponent>(Enemy);
	EnemyAbilities->RegisterComponent();
	EnemyAbilities->InitAbilityActorInfo(Enemy, Enemy);

	TestEqual(TEXT("an enemy at difficulty tier 8 is penalised nothing"),
		UCataclysmDamageCalculation::ResistancePenaltyFor(EnemyAbilities),
		0.0f, 0.001f);

	// A NULL DEFENDER TOO, which is the branch a caller with no ability system
	// reaches rather than a fault.
	TestEqual(TEXT("and nothing is penalised for no defender at all"),
		UCataclysmDamageCalculation::ResistancePenaltyFor(nullptr),
		0.0f, 0.001f);

	// AND NOW A PLAYER, in the same world at the same tier.
	ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(
			FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a player character"), Player))
	{
		return false;
	}

	UCataclysmAbilitySystemComponent* PlayerAbilities =
		NewObject<UCataclysmAbilitySystemComponent>(Player);
	PlayerAbilities->RegisterComponent();
	PlayerAbilities->InitAbilityActorInfo(Player, Player);

	TestEqual(TEXT("a player at difficulty tier 8 is penalised 75"),
		UCataclysmDamageCalculation::ResistancePenaltyFor(PlayerAbilities),
		75.0f, 0.001f);

	// AND THE TIER IS WHAT DECIDES IT, not the fact of being a player. Without
	// this a penalty hard-coded to 75 would pass every line above.
	Tier->Set(1, ECVF_SetByConsole);
	TestEqual(TEXT("the same player at difficulty tier 1 is penalised nothing"),
		UCataclysmDamageCalculation::ResistancePenaltyFor(PlayerAbilities),
		0.0f, 0.001f);

	Tier->Set(5, ECVF_SetByConsole);
	TestEqual(TEXT("and 30 at difficulty tier 5"),
		UCataclysmDamageCalculation::ResistancePenaltyFor(PlayerAbilities),
		30.0f, 0.001f);

	return true;
}

/**
 * The penalty reaches a hit, and the difficulty tier decides how much.
 *
 * WHY THIS EXISTS SEPARATELY FROM THE TWO ABOVE. Those call
 * `ResistancePenaltyAt` and `ResistancePenaltyFor` directly, so neither would
 * notice if the subtraction inside `ResistanceFor` were deleted. Between them
 * they check a number; this checks that the number reaches a player.
 *
 * A PLAYER CHARACTER RATHER THAN THE SHARED FIXTURE, because the fixture
 * spawns a bare actor and the penalty deliberately never touches one.
 *
 * NO CONSOLE VARIABLE AND NO GAME MODE. `Resolve` is given the difficulty
 * tier and the penalty uses that one, which is the same tier the armour curve
 * already uses.
 */
CATACLYSM_TEST(FCataclysmResistancePenaltyReachesAHitTest,
	"Cataclysm.Damage.TheResistancePenaltyReachesAHitAndScalesWithTheTier")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(
			FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a player character"), Player))
	{
		return false;
	}

	UCataclysmAbilitySystemComponent* Abilities =
		NewObject<UCataclysmAbilitySystemComponent>(Player);
	Abilities->RegisterComponent();

	UCataclysmVitalAttributeSet* Vitals =
		NewObject<UCataclysmVitalAttributeSet>(Player);
	UCataclysmCombatAttributeSet* Combat =
		NewObject<UCataclysmCombatAttributeSet>(Player);
	UCataclysmResistanceAttributeSet* Resistances =
		NewObject<UCataclysmResistanceAttributeSet>(Player);
	Abilities->AddAttributeSetSubobject(Vitals);
	Abilities->AddAttributeSetSubobject(Combat);
	Abilities->AddAttributeSetSubobject(Resistances);
	Abilities->InitAbilityActorInfo(Player, Player);

	// NOTHING IS SET HERE, AND THAT IS DELIBERATE. Every write to these
	// attributes is made inside the lambda below, as a BASE value, because
	// this character applies a class stat line and the aggregator recomputes
	// each attribute from its base afterwards. Armour and damage reduction are
	// left at the level 1 line s zero, so resistance is the only mitigation
	// layer with anything to do.

	const auto LandedAt = [&](int32 Tier) -> float
	{
		// FILLED AGAIN BEFORE EVERY BLOW, AND THAT IS NOT TIDINESS. What a
		// hit REPORTS is capped at the health the target had, so a character
		// with 100 left reports 100 whatever was thrown at it. This world has
		// begun play, so the player character ran its own start-up and applied
		// the level 1 class stat line, whose maximum health is exactly 100.
		// Every figure below read 100 until this was added.
		//
		// AND THE BASE VALUE RATHER THAN THE ATTRIBUTE SET S SETTER. Writing
		// the current value did not work: the class stat line is a set of
		// modifiers, so the aggregator recomputes the attribute from its base
		// and puts 100 straight back. The figures stayed at 100 through a
		// whole build cycle before that was measured rather than assumed.
		Abilities->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1'000'000.0f);
		Abilities->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetHealthAttribute(), 1'000'000.0f);

		// SIXTY-FIVE OF ONE TYPE, SET THE SAME WAY AND FOR THE SAME REASON.
		// The class stat line writes every resistance to zero, so the attribute
		// set s own setter was overwritten here too. Chosen so the answer
		// differs at every tier below: 65 at tier 1, 50 at tier 4, and -10 at
		// tier 8, which is the character taking MORE than the blow was worth.
		Abilities->SetNumericAttributeBase(
			UCataclysmResistanceAttributeSet::GetWarResistanceAttribute(), 65.0f);

		FCataclysmIncomingHit Incoming;
		Incoming.Damage = 1'000.0f;
		Incoming.DamageType = FName(TEXT("War"));
		return UCataclysmDamageCalculation::Resolve(
			Incoming, Abilities, Tier, /*EvasionRoll=*/100.0f,
			/*BlockRoll=*/100.0f).DealtToHealth;
	};

	// TIER 1 TAKES NOTHING OFF, so this is the figure every test written before
	// the penalty existed would have seen.
	TestEqual(TEXT("at difficulty tier 1 a 1,000 blow lands for 350"),
		LandedAt(1), 350.0f, 0.5f);

	// TIER 4 IS THE FIRST PENALISED ONE. 65 less 15 is 50, so half the blow.
	TestEqual(TEXT("at difficulty tier 4 the same blow lands for 500"),
		LandedAt(4), 500.0f, 0.5f);

	// AND AT TIER 8 THE CHARACTER IS UNDER ZERO AND TAKES MORE THAN THE BLOW.
	// 65 less 75 is -10, so 110% of it. That is the whole point of the lever:
	// gear that was enough at tier 1 is a liability at tier 8.
	TestEqual(TEXT("at difficulty tier 8 it lands for 1,100, more than it was "
				   "worth"), LandedAt(8), 1'100.0f, 0.5f);

	// AND AN ENEMY IN THE SAME WORLD AT THE SAME TIER IS UNTOUCHED, which is
	// what says the three figures above are the penalty and not the tier
	// changing something else about a hit.
	CataclysmDamageTest::FScopedDefender Enemy(World);
	Enemy.Resistances->SetWarResistance(65.0f);

	FCataclysmIncomingHit AtTheEnemy;
	AtTheEnemy.Damage = 1'000.0f;
	AtTheEnemy.DamageType = FName(TEXT("War"));
	TestEqual(TEXT("an enemy with the same 65 resistance still stops 65% at "
				   "difficulty tier 8"),
		UCataclysmDamageCalculation::Resolve(
			AtTheEnemy, Enemy.AbilitySystem, 8, /*EvasionRoll=*/100.0f,
			/*BlockRoll=*/100.0f).DealtToHealth,
		350.0f, 0.5f);

	return true;
}

CATACLYSM_TEST(FCataclysmArmorFollowsTheIncomingBlowTest,
	"Cataclysm.Damage.ArmorCanBeConditionedOnWhatKindOfBlowIsArriving")
{
	// THE TWO AUTHORED ENCHANTMENTS THIS IS FOR: "Armor is halved against ranged
	// attacks" and "Your armor is doubled against melee attacks", surveyed on
	// #1642. Neither could be written before this change.
	//
	// WHAT WAS MISSING WAS NOT THE ASK. `DefenderStat` already resolved armour
	// through the stat pipeline, so a modifier conditioned on the DEFENDER's own
	// state already reached it. What it passed was an EMPTY blow, so a modifier
	// conditioned on the arriving hit was judged against a record in which
	// nothing is true, and refused every time. Issue #947.
	//
	// WHY A DIFFERENCE IN DAMAGE RATHER THAN A READING OF THE STAT. The armour
	// figure is a local inside `Resolve` and nothing returns it, so the only
	// place the change is visible is what a hit comes out as.
	UWorld* World = CataclysmDamageTest::MakeWorld();
	{
		const CataclysmDamageTest::FScopedDefender D(World);

		// 800 IS THE CURVE'S OWN CONSTANT, so a character holding exactly that
		// much armour takes half a hit at tier one, and one holding twice it
		// takes two thirds off. Both figures come out of
		// `UCataclysmDamageCalculation::ArmorReduction` rather than being chosen
		// to be round.
		constexpr float Base = UCataclysmDamageCalculation::ArmorConstantPerTier;

		FCataclysmStatInputs Inputs;
		Inputs.Base = Base;

		FCataclysmStatModifier AgainstMelee;
		AgainstMelee.Bucket = ECataclysmStatBucket::Flat;
		AgainstMelee.Source = ECataclysmModifierSource::Enchantment;
		AgainstMelee.Value = Base;
		AgainstMelee.Condition = ECataclysmStatCondition::HitIsMeleeAttack;
		Inputs.Modifiers.Add(AgainstMelee);

		TMap<FName, FCataclysmStatInputs> Stats;
		Stats.Add(FName(TEXT("armor")), Inputs);
		D.AbilitySystem->SetStatInputs(MoveTemp(Stats));

		FCataclysmIncomingHit Spell;
		Spell.Damage = 1'000.0f;
		Spell.bIsSpell = true;
		const FCataclysmDamageResult NotMelee = D.Resolve(Spell);

		FCataclysmIncomingHit Melee = Spell;
		Melee.bIsSpell = false;
		Melee.bIsMelee = true;
		const FCataclysmDamageResult FromMelee = D.Resolve(Melee);

		// BOTH ASSERTED AS NUMBERS, NOT ONLY AS AN INEQUALITY. 800 of armour at
		// tier one removes half, so a blow that is not melee lands for 500. A
		// ratio alone would be satisfied by both figures being wrong in the same
		// proportion, and an inequality would be satisfied by the condition
		// holding for every blow rather than only for melee.
		TestEqual(TEXT("a blow that is not melee meets the base armour alone"),
				  NotMelee.DealtToHealth, 500.0f, 1.0f);

		// 1,600 of armour removes two thirds, so the same blow arriving as melee
		// lands for a third of itself.
		TestEqual(TEXT("and a melee blow meets twice it, so it lands for a third"),
				  FromMelee.DealtToHealth, 1'000.0f / 3.0f, 1.0f);
	}
	World->DestroyWorld(false);
	return true;
}

#undef CATACLYSM_TEST

#endif // WITH_AUTOMATION_TESTS
