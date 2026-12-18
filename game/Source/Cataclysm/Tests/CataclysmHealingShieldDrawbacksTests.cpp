// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmLeech.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The new-code drawbacks' slice 4, 2026-12-18: three rows on healing and the energy shield, each held as a flag set
 * by hand on the stat line, with a control without it.
 *
 *  - "You recover health only through leech" (D1-3), `health_recovered_only_from_leech`.
 *  - "Healing you receive arrives over 4 seconds instead of at once" (D3-5), `healing_received_over_time`.
 *  - "Your energy shield protects your mana instead of your health" (D1-5), `energy_shield_protects_mana`. Its skill
 *    cost is tested in `CataclysmSkillTemplateTests.cpp`, beside Cast from Ward, where a real skill can be cast.
 *
 * A NAMED NAMESPACE, as every test file here needs under the unity build.
 */
namespace CataclysmHealingShieldDrawbacksTest
{
	using Vital = UCataclysmVitalAttributeSet;

	/** A bare actor with an ability system holding the vital and combat sets: 1,000 of each pool's maximum. */
	struct FHolder
	{
		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;

		explicit FHolder(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			UCataclysmVitalAttributeSet* Vitals = NewObject<UCataclysmVitalAttributeSet>(Actor);
			UCataclysmCombatAttributeSet* Combat = NewObject<UCataclysmCombatAttributeSet>(Actor);
			System->AddAttributeSetSubobject(Vitals);
			System->AddAttributeSetSubobject(Combat);
			System->InitAbilityActorInfo(Actor, Actor);
			for (const FGameplayAttribute& Maximum :
				 {Vital::GetMaxHealthAttribute(), Vital::GetMaxManaAttribute(), Vital::GetMaxEnergyShieldAttribute()})
			{
				System->SetNumericAttributeBase(Maximum, 1000.0f);
			}
			Set(Vital::GetHealthAttribute(), 100.0f);
			Set(Vital::GetManaAttribute(), 100.0f);
			Set(Vital::GetEnergyShieldAttribute(), 100.0f);
		}

		~FHolder()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) { System->SetNumericAttributeBase(Attribute, Value); }
		float Get(const FGameplayAttribute& Attribute) const { return System->GetNumericAttribute(Attribute); }
		float Health() const { return Get(Vital::GetHealthAttribute()); }

		/** Writes the stat line with each named flag at a flat 1, as a worn row would. Nothing named, nothing held. */
		void Hold(std::initializer_list<const TCHAR*> Flags)
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const TCHAR* Flag : Flags)
			{
				FCataclysmStatModifier Flat;
				Flat.Bucket = ECataclysmStatBucket::Flat;
				Flat.Source = ECataclysmModifierSource::GearAffix;
				Flat.Value = 1.0f;
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Flag));
				Line.Base = 0.0f;
				Line.Modifiers = {Flat};
			}
			System->SetStatInputs(MoveTemp(Inputs));
		}

		/** One heal of health through `TopUp`, with the arguments the named source passes. */
		void Heal(float Amount, const FGameplayTagContainer& Tags = FGameplayTagContainer(), bool bPotion = false)
		{
			UCataclysmRegeneration::TopUp(*System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
										  Amount, Tags, /*CeilingShare=*/1.0f, bPotion);
		}

		/** A leech payment of health, paid by the real step in one quarter second. */
		void Leech(float Amount)
		{
			FCataclysmLeechPayment Payment;
			Payment.Pool = ECataclysmLeechPool::Health;
			Payment.Remaining = Amount;
			Payment.SecondsLeft = UCataclysmRegeneration::StepSeconds;
			System->AddLeechPayment(Payment);
			UCataclysmLeech::PayOutStep(Actor, UCataclysmRegeneration::StepSeconds);
		}

		void Step() { UCataclysmRegeneration::PayDelayedHealsStep(Actor, UCataclysmRegeneration::StepSeconds); }
	};

	FGameplayTagContainer Tagged(const FGameplayTag& Tag)
	{
		FGameplayTagContainer Tags;
		Tags.AddTag(Tag);
		return Tags;
	}

	const TCHAR* OnlyLeech() { return UCataclysmRegeneration::HealthRecoveredOnlyFromLeechStat; }
	const TCHAR* OverTime() { return UCataclysmRegeneration::HealingReceivedOverTimeStat; }
	const TCHAR* ProtectsMana() { return UCataclysmRegeneration::EnergyShieldProtectsManaStat; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOnlyLeechHealsTest,
	"Cataclysm.HealingShieldDrawbacks.OnlyLeechRestoresHealthToAHolderOfTheLeechOnlyRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "You recover health only through leech". Five heals, each with the arguments its source passes to `TopUp`: a
 * potion's step, a regeneration step, and one with no tags (a kill heal, Undying's restore, a row's pool action, a
 * healing skill). Each gives a holder nothing, and a leech payment paid by the real step gives it its amount. THE
 * CONTROL: without the row every one of them heals.
 */
bool FCataclysmOnlyLeechHealsTest::RunTest(const FString&)
{
	using namespace CataclysmHealingShieldDrawbacksTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (const bool bHeld : {false, true})
	{
		FHolder Holder(World);
		if (bHeld)
		{
			Holder.Hold({OnlyLeech()});
		}
		const TCHAR* Who = bHeld ? TEXT("with the row") : TEXT("control, without the row");
		const float Healed = bHeld ? 0.0f : 30.0f;

		float Before = Holder.Health();
		Holder.Heal(30.0f, FGameplayTagContainer(), /*bPotion=*/true);
		TestEqual(FString::Printf(TEXT("%s: a potion's step of 30 restores %.0f"), Who, Healed),
				  Holder.Health() - Before, Healed, 0.01f);

		Before = Holder.Health();
		Holder.Heal(30.0f, Tagged(UCataclysmFervour::RegenerationTag()));
		TestEqual(FString::Printf(TEXT("%s: a regeneration step of 30 restores %.0f"), Who, Healed),
				  Holder.Health() - Before, Healed, 0.01f);

		Before = Holder.Health();
		Holder.Heal(30.0f);
		TestEqual(FString::Printf(TEXT("%s: an untagged heal of 30 (a kill heal, a restore) restores %.0f"), Who,
								  Healed),
				  Holder.Health() - Before, Healed, 0.01f);

		Before = Holder.Health();
		Holder.Leech(30.0f);
		TestEqual(FString::Printf(TEXT("%s: a leech payment of 30 restores 30"), Who), Holder.Health() - Before,
				  30.0f, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOnlyLeechLeavesManaAndShieldTest,
	"Cataclysm.HealingShieldDrawbacks.TheLeechOnlyRowLeavesManaAndTheShieldRecovering",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The leech-only row is about health. A holder's mana and energy shield still come back through `TopUp`. */
bool FCataclysmOnlyLeechLeavesManaAndShieldTest::RunTest(const FString&)
{
	using namespace CataclysmHealingShieldDrawbacksTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FHolder Holder(World);
	Holder.Hold({OnlyLeech()});
	UCataclysmRegeneration::TopUp(*Holder.System, Vital::GetManaAttribute(), Vital::GetMaxManaAttribute(), 40.0f);
	UCataclysmRegeneration::TopUp(*Holder.System, Vital::GetEnergyShieldAttribute(),
								  Vital::GetMaxEnergyShieldAttribute(), 40.0f);
	TestEqual(TEXT("mana still recovers 40"), Holder.Get(Vital::GetManaAttribute()), 140.0f, 0.01f);
	TestEqual(TEXT("and so does the energy shield"), Holder.Get(Vital::GetEnergyShieldAttribute()), 140.0f, 0.01f);

	// AND THE ROW DOES BITE HERE, so the two lines above are not passing on a holder the row never reached.
	const float Before = Holder.Health();
	Holder.Heal(40.0f);
	TestEqual(TEXT("while a heal of health gives it nothing"), Holder.Health() - Before, 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHealOverFourSecondsTest,
	"Cataclysm.HealingShieldDrawbacks.AHealArrivesInSixteenEqualStepsOverFourSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Healing you receive arrives over 4 seconds instead of at once". A heal of 100 gives nothing when it is offered,
 * then 6.25 on each of the 16 quarter-second steps, 100 in all, and nothing is left owed. THE CONTROL: without the
 * row it arrives whole at once, and nothing is held back.
 */
bool FCataclysmHealOverFourSecondsTest::RunTest(const FString&)
{
	using namespace CataclysmHealingShieldDrawbacksTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	{
		FHolder Control(World);
		Control.Heal(100.0f);
		TestEqual(TEXT("control: without the row a heal of 100 arrives at once"), Control.Health(), 200.0f, 0.01f);
		TestEqual(TEXT("control: and nothing is held back"), Control.System->GetDelayedHeals().Num(), 0);
	}

	FHolder Holder(World);
	Holder.Hold({OverTime()});
	Holder.Heal(100.0f);
	TestEqual(TEXT("with the row a heal of 100 gives nothing when offered"), Holder.Health(), 100.0f, 0.01f);
	TestEqual(TEXT("and is held back as one heal"), Holder.System->GetDelayedHeals().Num(), 1);

	const int32 Steps = FMath::RoundToInt(UCataclysmRegeneration::DelayedHealSeconds / UCataclysmRegeneration::StepSeconds);
	TestEqual(TEXT("four seconds is sixteen steps"), Steps, 16);
	for (int32 Index = 1; Index <= Steps; ++Index)
	{
		const float Before = Holder.Health();
		Holder.Step();
		TestEqual(FString::Printf(TEXT("step %d pays 6.25"), Index), Holder.Health() - Before, 6.25f, 0.01f);
	}
	TestEqual(TEXT("100 in all"), Holder.Health(), 200.0f, 0.01f);
	TestEqual(TEXT("and nothing is left owed"), Holder.System->GetDelayedHeals().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOverTimeLeavesSlowHealsTest,
	"Cataclysm.HealingShieldDrawbacks.TheOverTimeRowLeavesLeechPotionsAndRegenerationAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Arrives at once" is everything but three (Q9): a leech payment, a potion's step and a regeneration step already
 * arrive over time and are paid as before. And two held-back heals overlap, each paid on its own clock.
 */
bool FCataclysmOverTimeLeavesSlowHealsTest::RunTest(const FString&)
{
	using namespace CataclysmHealingShieldDrawbacksTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FHolder Holder(World);
	Holder.Hold({OverTime()});

	float Before = Holder.Health();
	Holder.Leech(20.0f);
	TestEqual(TEXT("a leech payment of 20 arrives as it is paid"), Holder.Health() - Before, 20.0f, 0.01f);
	Before = Holder.Health();
	Holder.Heal(20.0f, FGameplayTagContainer(), /*bPotion=*/true);
	TestEqual(TEXT("a potion's step of 20 arrives as it is paid"), Holder.Health() - Before, 20.0f, 0.01f);
	Before = Holder.Health();
	Holder.Heal(20.0f, Tagged(UCataclysmFervour::RegenerationTag()));
	TestEqual(TEXT("a regeneration step of 20 arrives as it is paid"), Holder.Health() - Before, 20.0f, 0.01f);
	TestEqual(TEXT("and none of the three was held back"), Holder.System->GetDelayedHeals().Num(), 0);

	// TWO HELD-BACK HEALS OVERLAP: 100, eight steps (50 paid), then 40, then eight steps more. The first is done
	// (100) and the second half paid (20): 120 above the start. Eight more steps pay the second's last 20.
	const float Start = Holder.Health();
	Holder.Heal(100.0f);
	for (int32 Index = 0; Index < 8; ++Index)
	{
		Holder.Step();
	}
	Holder.Heal(40.0f);
	for (int32 Index = 0; Index < 8; ++Index)
	{
		Holder.Step();
	}
	TestEqual(TEXT("two overlapping heals: the first whole and the second half paid"), Holder.Health() - Start,
			  120.0f, 0.01f);
	TestEqual(TEXT("with only the second still owed"), Holder.System->GetDelayedHeals().Num(), 1);
	for (int32 Index = 0; Index < 8; ++Index)
	{
		Holder.Step();
	}
	TestEqual(TEXT("and then both whole"), Holder.Health() - Start, 140.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOverTimeDeathAndLeechOnlyTest,
	"Cataclysm.HealingShieldDrawbacks.HeldBackHealsEndAtDeathAndTheLeechOnlyRowComesFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A heal still held back is dropped at death (H5), as unpaid leech and a potion's unpaid heal are. And with both
 * healing rows held the leech-only row comes first: an untagged heal is not held back to be paid later, it is
 * refused.
 */
bool FCataclysmOverTimeDeathAndLeechOnlyTest::RunTest(const FString&)
{
	using namespace CataclysmHealingShieldDrawbacksTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	{
		FHolder Holder(World);
		Holder.Hold({OverTime()});
		Holder.Heal(100.0f);
		TestEqual(TEXT("set-up: a heal is held back"), Holder.System->GetDelayedHeals().Num(), 1);
		Holder.System->ClearWhatDeathEnds();
		TestEqual(TEXT("and a death drops it"), Holder.System->GetDelayedHeals().Num(), 0);
	}

	FHolder Both(World);
	Both.Hold({OverTime(), OnlyLeech()});
	Both.Heal(100.0f);
	TestEqual(TEXT("with both rows an untagged heal is not held back"), Both.System->GetDelayedHeals().Num(), 0);
	TestEqual(TEXT("and restores nothing"), Both.Health(), 100.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShieldSkipsHitsTest,
	"Cataclysm.HealingShieldDrawbacks.AShieldThatProtectsManaTakesNoShareOfABlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your energy shield protects your mana instead of your health". A blow of 50 on a holder with 100 shield reaches
 * health in full and leaves the shield whole. THE CONTROL: without the row the shield takes the blow.
 */
bool FCataclysmShieldSkipsHitsTest::RunTest(const FString&)
{
	using namespace CataclysmHealingShieldDrawbacksTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (const bool bHeld : {false, true})
	{
		FHolder Holder(World);
		if (bHeld)
		{
			Holder.Hold({ProtectsMana()});
		}
		FCataclysmIncomingHit Hit;
		Hit.Damage = 50.0f;
		const FCataclysmDamageResult Result = UCataclysmDamageCalculation::Resolve(
			Hit, Holder.System, /*Tier=*/1, /*EvasionRoll=*/100.0f, /*BlockRoll=*/100.0f);
		if (bHeld)
		{
			TestEqual(TEXT("with the row the shield takes none of a blow of 50"), Result.AbsorbedByShield, 0.0f, 0.01f);
			TestEqual(TEXT("and health takes all of it"), Result.DealtToHealth, 50.0f, 0.01f);
		}
		else
		{
			TestEqual(TEXT("control: without the row the shield takes the blow of 50"), Result.AbsorbedByShield,
					  50.0f, 0.01f);
			TestEqual(TEXT("control: and health takes none of it"), Result.DealtToHealth, 0.0f, 0.01f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShieldPaysDrainsFirstTest,
	"Cataclysm.HealingShieldDrawbacks.AShieldThatProtectsManaPaysAManaDrainFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A drain of mana takes from a holder's shield first, and mana the rest (H2). Through `LoseMana`, the helper the
 * Suffering Aura's step calls, and through a worn row's pool action, which calls it in `ApplyPoolAction`. A row
 * draining 5% of a 1,000 mana maximum on a hit is a drain of 50: with 30 shield, the shield goes to nought and mana
 * loses 20. THE CONTROL: without the row mana loses the whole 50 and the shield is untouched.
 */
bool FCataclysmShieldPaysDrainsFirstTest::RunTest(const FString&)
{
	using namespace CataclysmHealingShieldDrawbacksTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (const bool bHeld : {false, true})
	{
		const TCHAR* Who = bHeld ? TEXT("with the row") : TEXT("control, without the row");
		const float ShieldAfter = bHeld ? 0.0f : 30.0f;
		const float ManaAfter = bHeld ? 80.0f : 50.0f;

		// THE HELPER.
		{
			FHolder Holder(World);
			if (bHeld)
			{
				Holder.Hold({ProtectsMana()});
			}
			Holder.Set(Vital::GetEnergyShieldAttribute(), 30.0f);
			float FromShield = -1.0f;
			const float FromMana = UCataclysmRegeneration::LoseMana(*Holder.System, 50.0f, &FromShield);
			TestEqual(FString::Printf(TEXT("%s: LoseMana of 50 leaves the shield at %.0f"), Who, ShieldAfter),
					  Holder.Get(Vital::GetEnergyShieldAttribute()), ShieldAfter, 0.01f);
			TestEqual(FString::Printf(TEXT("%s: and mana at %.0f"), Who, ManaAfter),
					  Holder.Get(Vital::GetManaAttribute()), ManaAfter, 0.01f);
			TestEqual(FString::Printf(TEXT("%s: and says so"), Who), FromMana + FromShield, 50.0f, 0.01f);
		}

		// A WORN ROW'S POOL ACTION.
		{
			FHolder Holder(World);
			if (bHeld)
			{
				Holder.Hold({ProtectsMana()});
			}
			Holder.Set(Vital::GetEnergyShieldAttribute(), 30.0f);
			FCataclysmPoolAction Drain;
			Drain.Event = FName(TEXT("hit_dealt"));
			Drain.Pool = FName(TEXT("mana"));
			Drain.Percent = -5.0f;
			Drain.Base = ECataclysmPoolActionBase::Maximum;
			Drain.TriggerKey = FName(TEXT("Test:healing-shield:drain"));
			Holder.System->SetPoolActions({Drain});
			Holder.System->ActOnEvent(FName(TEXT("hit_dealt")));
			TestEqual(FString::Printf(TEXT("%s: a row draining 50 mana leaves the shield at %.0f"), Who, ShieldAfter),
					  Holder.Get(Vital::GetEnergyShieldAttribute()), ShieldAfter, 0.01f);
			TestEqual(FString::Printf(TEXT("%s: and mana at %.0f"), Who, ManaAfter),
					  Holder.Get(Vital::GetManaAttribute()), ManaAfter, 0.01f);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
