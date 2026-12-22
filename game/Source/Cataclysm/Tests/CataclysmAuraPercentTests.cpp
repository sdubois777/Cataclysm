// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmClassStats.h"
#include "Character/CataclysmPlayerClassStats.h"
#include "Components/SphereComponent.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameplayTagsManager.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * AN AURA RESERVES A PERCENTAGE OF MAXIMUM MANA, 25% AT SKILL LEVEL 1. Issue #3021. The owner, 2026-12-02: "Aura
 * abilities should change to be a % of your maximum mana I think". The figure, the enchantment's percentage points and
 * the same percentage of maximum HEALTH under Water to Blood are the coordinating session's rulings of 2026-12-21. Until
 * then an aura reserved a flat 50.
 *
 * WHAT ELSE A RESERVATION DOES -- room, the skill's level, the 75% limit, which aura is let go -- is
 * `Cataclysm.AuraReservation.`'s. That a Corrupted Stalker reserves of its own maximum is
 * `Cataclysm.StalkerEntries.AStalkerOfEachTypeCastsEachOfItsSixSlots`'s.
 *
 * THE CASTER IS A BARE ACTOR WITH THIS PROJECT'S ABILITY SYSTEM, as that group's is, so every skill is at level 1.
 */
namespace CataclysmAuraPercentTest
{
	using Vital = UCataclysmVitalAttributeSet;

	struct FAuraPercentCaster
	{
		explicit FAuraPercentCaster(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();

			System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			System->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			System->InitAbilityActorInfo(Actor, Actor);
			Pool(Vital::GetMaxHealthAttribute(), Vital::GetHealthAttribute(), 1000.0f);
			Pool(Vital::GetMaxManaAttribute(), Vital::GetManaAttribute(), 1000.0f);
		}

		~FAuraPercentCaster()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		/** The maximum first, so what is held is not cut to a maximum about to rise. */
		void Pool(const FGameplayAttribute& Maximum, const FGameplayAttribute& Current, float Value)
		{
			System->SetNumericAttributeBase(Maximum, Value);
			System->SetNumericAttributeBase(Current, Value);
		}

		float Read(const FGameplayAttribute& Attribute) const { return System->GetNumericAttribute(Attribute); }

		/** A toggled aura on `Key`, made for the Aura slot whatever the key. */
		UCataclysmAuraSkill* Grant(ECataclysmAbilitySlot Key)
		{
			const FGameplayAbilitySpecHandle Handle =
				System->GiveAbilityInSlot(UCataclysmAuraSkill::StaticClass(), Key, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmAuraSkill* Aura = Spec ? Cast<UCataclysmAuraSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Aura)
			{
				Aura->DesignedSlot = ECataclysmAbilitySlot::Aura;
				Aura->SkillName = TEXT("An aura percentage test aura");
				Aura->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=10; Interval=1"));
				Aura->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Slot.Aura"));
			}
			return Aura;
		}

		bool SwitchOn(UCataclysmAuraSkill* Aura)
		{
			return Aura && System->TryActivateAbility(Aura->GetCurrentAbilitySpecHandle(),
													  /*bAllowRemoteActivation=*/false);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	FCataclysmStatModifier FlatRow(float Value)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::PassiveKeystone;
		Row.Value = Value;
		return Row;
	}

	FCataclysmStatInputs LineOf(const FCataclysmStatModifier& Row)
	{
		FCataclysmStatInputs Line;
		Line.Base = 0.0f;
		Line.Modifiers = {Row};
		return Line;
	}

	/** A stat this file alone gives rows on, to ask whether a condition holds. Any name may carry a line. */
	const TCHAR* AtOrBelowHalf = TEXT("aura_percent_at_or_below_half");
	const TCHAR* StrictlyBelowHalf = TEXT("aura_percent_strictly_below_half");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraPercentShareTest,
	"Cataclysm.AuraPercent.AnAuraReservesAQuarterOfWhateverTheMaximumIsAndNeverLessThanOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** At skill level 1: 50 of 200, 250 of 1,000, and of a maximum of 2, whose quarter is a half, the floor of 1. */
bool FCataclysmAuraPercentShareTest::RunTest(const FString&)
{
	using namespace CataclysmAuraPercentTest;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FAuraPercentCaster Caster(World);
	UCataclysmAuraSkill* Aura = Caster.Grant(ECataclysmAbilitySlot::Aura);
	if (!TestNotNull(TEXT("set-up: an aura"), Aura))
	{
		return false;
	}
	const auto ReservesOf = [&](float Maximum)
	{
		Caster.Pool(Vital::GetMaxManaAttribute(), Vital::GetManaAttribute(), Maximum);
		return Aura->ManaReservationFor(Caster.System);
	};
	TestEqual(TEXT("50 of 200"), ReservesOf(200.0f), 50.0f, 0.001f);
	TestEqual(TEXT("250 of 1,000"), ReservesOf(1000.0f), 250.0f, 0.001f);
	TestEqual(TEXT("and 1 of 2, the floor"), ReservesOf(2.0f), UCataclysmCommand::SmallestManaReserve, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraPercentFollowsTest,
	"Cataclysm.AuraPercent.ARunningAuraFollowsAChangedMaximumAtTheNextRegenerationStep",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * On at a maximum of 1,000 it holds 250. The maximum rises to 2,000 with nothing else told: CONTROL, it still holds 250;
 * one regeneration step later it holds 500. The maximum falls to 400: one step later it holds 100, the mana is held to
 * the 300 left, and it is still on.
 */
bool FCataclysmAuraPercentFollowsTest::RunTest(const FString&)
{
	using namespace CataclysmAuraPercentTest;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FAuraPercentCaster Caster(World);
	UCataclysmAuraSkill* Aura = Caster.Grant(ECataclysmAbilitySlot::Aura);
	if (!TestTrue(TEXT("set-up: an aura, switched on"), Caster.SwitchOn(Aura)))
	{
		return false;
	}
	const auto Step = [&Caster]()
	{
		UCataclysmRegeneration::ApplyStep(Caster.Actor, UCataclysmRegeneration::StepSeconds,
										  /*SecondsSinceLastDamage=*/100.0f);
	};
	TestEqual(TEXT("set-up: it holds 250"), Aura->ReservedNow(), 250.0f, 0.001f);

	Caster.System->SetNumericAttributeBase(Vital::GetMaxManaAttribute(), 2000.0f);
	TestEqual(TEXT("CONTROL: before the step it holds 250 still"), Aura->ReservedNow(), 250.0f, 0.001f);
	Step();
	TestEqual(TEXT("one step after the maximum doubled it holds 500"), Aura->ReservedNow(), 500.0f, 0.001f);

	Caster.System->SetNumericAttributeBase(Vital::GetMaxManaAttribute(), 400.0f);
	Step();
	TestEqual(TEXT("one step after the maximum fell to 400 it holds 100"), Aura->ReservedNow(), 100.0f, 0.001f);
	TestEqual(TEXT("and the mana is held to the 300 left"), Caster.Read(Vital::GetManaAttribute()), 300.0f, 0.01f);
	TestTrue(TEXT("and the aura is still on"), Aura->IsHeld());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraPercentHealthTest,
	"Cataclysm.AuraPercent.UnderWaterToBloodTwoAurasHoldHalfTheHealthWhichCountsAsAtHalfHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Under Water to Blood an aura reserves the same percentage of maximum HEALTH, and every condition reads health against
 * the whole maximum (issue #1833), so reserved health counts as missing. Of 1,000 health one aura holds 250: CONTROL,
 * health stands at 75% and a row for "at or below 50% health" is off. Two hold 500: health can stand no higher than
 * 50%, and that row is always on. A row for "below 50%" is not, because 50 is not below 50.
 */
bool FCataclysmAuraPercentHealthTest::RunTest(const FString&)
{
	using namespace CataclysmAuraPercentTest;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FAuraPercentCaster Caster(World);
	UCataclysmAuraSkill* First = Caster.Grant(ECataclysmAbilitySlot::Aura);
	UCataclysmAuraSkill* Second = Caster.Grant(ECataclysmAbilitySlot::Heavy);

	FCataclysmStatModifier AtOrBelow = FlatRow(10.0f);
	AtOrBelow.Condition = ECataclysmStatCondition::HealthAtOrBelowPercent;
	AtOrBelow.ConditionValue = 50.0f;
	FCataclysmStatModifier Below = FlatRow(10.0f);
	Below.Condition = ECataclysmStatCondition::HealthBelowPercent;
	Below.ConditionValue = 50.0f;
	TMap<FName, FCataclysmStatInputs> Lines;
	Lines.Add(FName(UCataclysmSkillTemplate::ManaPoolBecomesHealthStat), LineOf(FlatRow(1.0f)));
	Lines.Add(FName(AtOrBelowHalf), LineOf(AtOrBelow));
	Lines.Add(FName(StrictlyBelowHalf), LineOf(Below));
	Caster.System->SetStatInputs(MoveTemp(Lines));
	Caster.Pool(Vital::GetMaxManaAttribute(), Vital::GetManaAttribute(), 0.0f);

	const auto Asks = [&Caster](const TCHAR* Stat)
	{
		return Caster.System->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f);
	};
	if (!TestTrue(TEXT("set-up: the first aura is on"), Caster.SwitchOn(First)))
	{
		return false;
	}
	TestEqual(TEXT("one aura holds 250 of 1,000 health"), Caster.System->HealthReservedByAuras(), 250.0f, 0.001f);
	TestEqual(TEXT("CONTROL: health stands at 75%"), Caster.System->CurrentConditions().HealthPercent, 75.0f, 0.01f);
	TestEqual(TEXT("CONTROL: a row for at or below 50% is off"), Asks(AtOrBelowHalf), 0.0f, 0.001f);

	TestTrue(TEXT("the second switches on"), Caster.SwitchOn(Second));
	TestEqual(TEXT("two hold 500"), Caster.System->HealthReservedByAuras(), 500.0f, 0.001f);
	TestEqual(TEXT("so health stands at 50%"), Caster.System->CurrentConditions().HealthPercent, 50.0f, 0.01f);
	TestEqual(TEXT("and a row for at or below 50% is on"), Asks(AtOrBelowHalf), 10.0f, 0.001f);
	TestEqual(TEXT("and one for below 50% is not"), Asks(StrictlyBelowHalf), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraPercentRefreshTest,
	"Cataclysm.AuraPercent.AStatRefreshDoesNotCutTheHealthOfAWaterToBloodAuraHolder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmPlayerClassStats::ApplyTo` writes maximum health first, then the stat line, and only then adds the mana Water
 * to Blood converts. A held aura asked again in between read a quarter of the smaller maximum, and health above what
 * that left was cut on every refresh, gear swap or point spent.
 *
 * THE CHARACTER HOLDS AN AURA AND STANDS AT 90% OF ITS HEALTH WITHOUT THE CONVERTED MANA, which is more than 75% of that
 * smaller figure and less than 75% of its real maximum. The same line is applied again, the pools left as they are: its
 * health has not moved, and the aura holds a quarter of the real maximum.
 */
bool FCataclysmAuraPercentRefreshTest::RunTest(const FString&)
{
	using namespace CataclysmAuraPercentTest;
	const UDataTable* Table = UCataclysmPlayerClassStats::LoadTable();
	if (!TestNotNull(TEXT("set-up: DT_ClassStats"), Table))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FAuraPercentCaster Caster(World);
	UCataclysmAuraSkill* Aura = Caster.Grant(ECataclysmAbilitySlot::Aura);
	const FString Class = UCataclysmClassStats::DefaultClassName;
	UCataclysmPlayerClassStats::ApplyTo(Caster.System, Table, Class, /*Level=*/20);
	const float Plain = Caster.Read(Vital::GetMaxHealthAttribute());

	TMap<FName, TArray<FCataclysmStatModifier>> Rows;
	Rows.Add(FName(UCataclysmSkillTemplate::ManaPoolBecomesHealthStat), {FlatRow(1.0f)});
	UCataclysmPlayerClassStats::ApplyTo(Caster.System, Table, Class, /*Level=*/20, &Rows);
	const float Whole = Caster.Read(Vital::GetMaxHealthAttribute());
	const float Standing = 0.9f * Plain;
	if (!TestTrue(TEXT("set-up: the aura switches on"), Caster.SwitchOn(Aura))
		|| !TestTrue(FString::Printf(TEXT("set-up: %.1f is above 75%% of %.1f and below 75%% of %.1f"), Standing, Plain, Whole),
					 Standing > 0.75f * Plain + 1.0f && Standing < 0.75f * Whole - 1.0f))
	{
		return false;
	}
	Caster.System->SetNumericAttributeBase(Vital::GetHealthAttribute(), Standing);

	UCataclysmPlayerClassStats::ApplyTo(Caster.System, Table, Class, /*Level=*/20, &Rows,
										ECataclysmPoolFill::LeaveAsTheyAre);
	TestEqual(TEXT("the refresh leaves its health where it stood"), Caster.Read(Vital::GetHealthAttribute()), Standing,
			  0.01f);
	TestEqual(TEXT("and the aura holds a quarter of the real maximum"), Caster.System->HealthReservedByAuras(),
			  0.25f * Whole, 0.01f);
	TestTrue(TEXT("and is still on"), Aura->IsHeld());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraPercentEnchantmentTest,
	"Cataclysm.AuraPercent.TheEnchantmentTakesPercentagePointsOffEachAura",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Each aura you hold reserves 2.5%-7.5% less of your maximum mana" is `mana_reserve_reduction`, in points of percentage:
 * 5 makes an aura's 25% of 1,000 20%, and two auras hold 400 rather than 500. CONTROL: with no row they hold 500.
 */
bool FCataclysmAuraPercentEnchantmentTest::RunTest(const FString&)
{
	using namespace CataclysmAuraPercentTest;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FAuraPercentCaster Caster(World);
	UCataclysmAuraSkill* First = Caster.Grant(ECataclysmAbilitySlot::Aura);
	UCataclysmAuraSkill* Second = Caster.Grant(ECataclysmAbilitySlot::Heavy);
	if (!TestTrue(TEXT("set-up: two auras are on"), Caster.SwitchOn(First) && Caster.SwitchOn(Second)))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: with no row they hold 500"), Caster.System->ManaReserved(), 500.0f, 0.001f);

	FCataclysmStatModifier Worn = FlatRow(5.0f);
	Worn.RequiredTags.AddTag(
		UGameplayTagsManager::Get().RequestGameplayTag(FName(TEXT("Slot.Aura")), /*ErrorIfNotFound=*/false));
	TMap<FName, FCataclysmStatInputs> Lines;
	Lines.Add(FName(UCataclysmCommand::ManaReserveReductionStat), LineOf(Worn));
	Caster.System->SetStatInputs(MoveTemp(Lines));
	TestEqual(TEXT("with 5 points off each they hold 400"), Caster.System->ManaReserved(), 400.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraPercentReservedHealthRowTest,
	"Cataclysm.AuraPercent.UnderWaterToBloodAnAuraAndARowReservingHealthEndTheSameInEitherOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Of 1,000 health an aura holds 250 and one point always stays unreserved, so rows may reserve 749 beside it. Rows that
 * reserve 800 -- 80% of it, or 800 points, which is what "each minion reserves 100-500 hp" adds up to -- leave no room:
 * worn first, they refuse the aura; put on with the aura already on, they let it go. Either way the health they leave
 * is 200. CONTROL: 70% leaves room, and the aura stays on in both orders with 50 health unreserved.
 */
bool FCataclysmAuraPercentReservedHealthRowTest::RunTest(const FString&)
{
	using namespace CataclysmAuraPercentTest;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	struct FCase
	{
		const TCHAR* Stat;
		float Value;
		bool bFits;
	};
	const FCase Cases[] = {
		{UCataclysmAbilitySystemComponent::HealthReservedPercentStat, 80.0f, false},
		{UCataclysmAbilitySystemComponent::HealthReservedStat, 800.0f, false},
		{UCataclysmAbilitySystemComponent::HealthReservedPercentStat, 70.0f, true},
	};
	for (const FCase& Case : Cases)
	{
		for (const bool bRowFirst : {true, false})
		{
			const FString Which = FString::Printf(TEXT("%s %.0f, %s first: "), Case.Stat, Case.Value,
												  bRowFirst ? TEXT("the row") : TEXT("the aura"));
			FAuraPercentCaster Caster(World);
			UCataclysmAuraSkill* Aura = Caster.Grant(ECataclysmAbilitySlot::Aura);
			if (!TestNotNull(Which + TEXT("set-up: an aura"), Aura))
			{
				return false;
			}
			const auto Wear = [&Caster, &Case](bool bRow)
			{
				TMap<FName, FCataclysmStatInputs> Lines;
				Lines.Add(FName(UCataclysmSkillTemplate::ManaPoolBecomesHealthStat), LineOf(FlatRow(1.0f)));
				if (bRow)
				{
					Lines.Add(FName(Case.Stat), LineOf(FlatRow(Case.Value)));
				}
				Caster.System->SetStatInputs(MoveTemp(Lines));
			};
			Wear(bRowFirst);
			Caster.Pool(Vital::GetMaxManaAttribute(), Vital::GetManaAttribute(), 0.0f);

			const bool bSwitchedOn = Caster.SwitchOn(Aura);
			TestEqual(Which + TEXT("the aura switches on when there is room"), bSwitchedOn, !bRowFirst || Case.bFits);
			if (!bRowFirst)
			{
				TestEqual(Which + TEXT("set-up: it holds 250"), Aura->ReservedNow(), 250.0f, 0.001f);
				Wear(true);
			}
			TestEqual(Which + TEXT("whether the aura is on"), Aura->IsHeld(), Case.bFits);
			TestEqual(Which + TEXT("the health left unreserved"), Caster.System->UnreservedMaximumHealth(),
					  Case.bFits ? 50.0f : 200.0f, 0.01f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraPercentFullHealthRefreshTest,
	"Cataclysm.AuraPercent.AStatRefreshLeavesAWaterToBloodCharacterAtFullHealthAtFullHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmPlayerClassStats::ApplyTo` writes a maximum health without the converted mana first, and health is lowered to
 * any lowered maximum (issue #2190), so a refresh cut a Water to Blood character's health to that smaller maximum.
 *
 * AT FULL HEALTH, WHICH IS ABOVE THAT SMALLER MAXIMUM, the same line is applied again, the pools left as they are: with no
 * aura its health is still the whole maximum, and with one on it is still the three quarters the aura leaves. CONTROL:
 * Water to Blood given up really lowers the maximum, and the health comes down to it.
 */
bool FCataclysmAuraPercentFullHealthRefreshTest::RunTest(const FString&)
{
	using namespace CataclysmAuraPercentTest;
	const UDataTable* Table = UCataclysmPlayerClassStats::LoadTable();
	if (!TestNotNull(TEXT("set-up: DT_ClassStats"), Table))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FAuraPercentCaster Caster(World);
	UCataclysmAuraSkill* Aura = Caster.Grant(ECataclysmAbilitySlot::Aura);
	const FString Class = UCataclysmClassStats::DefaultClassName;
	UCataclysmPlayerClassStats::ApplyTo(Caster.System, Table, Class, /*Level=*/20);
	const float Plain = Caster.Read(Vital::GetMaxHealthAttribute());

	TMap<FName, TArray<FCataclysmStatModifier>> Rows;
	Rows.Add(FName(UCataclysmSkillTemplate::ManaPoolBecomesHealthStat), {FlatRow(1.0f)});
	UCataclysmPlayerClassStats::ApplyTo(Caster.System, Table, Class, /*Level=*/20, &Rows);
	const float Whole = Caster.Read(Vital::GetMaxHealthAttribute());
	if (!TestTrue(FString::Printf(TEXT("set-up: three quarters of %.1f is above %.1f"), Whole, Plain),
				  0.75f * Whole > Plain + 1.0f)
		|| !TestEqual(TEXT("set-up: it arrives at full health"), Caster.Read(Vital::GetHealthAttribute()), Whole, 0.01f))
	{
		return false;
	}
	const auto Refresh = [&](const TMap<FName, TArray<FCataclysmStatModifier>>* Worn)
	{
		UCataclysmPlayerClassStats::ApplyTo(Caster.System, Table, Class, /*Level=*/20, Worn,
											ECataclysmPoolFill::LeaveAsTheyAre);
		return Caster.Read(Vital::GetHealthAttribute());
	};

	TestEqual(TEXT("a refresh leaves it at full health"), Refresh(&Rows), Whole, 0.01f);
	if (!TestTrue(TEXT("set-up: the aura switches on"), Caster.SwitchOn(Aura)))
	{
		return false;
	}
	TestEqual(TEXT("with an aura on, a refresh leaves it at the three quarters the aura leaves"), Refresh(&Rows),
			  0.75f * Whole, 0.01f);
	TestEqual(TEXT("CONTROL: with Water to Blood given up, its health comes down to the smaller maximum"),
			  Refresh(nullptr), Plain, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
