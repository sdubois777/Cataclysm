// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmPrimaryAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerClassStats.h"
#include "Data/CataclysmDataRows.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"

/**
 * The Soul Collector tree's slice 5 (2026-12-20): the First Vow's first and third options, from the owner's file of
 * 2026-12-19.
 *
 * - FULL LANTERN, option 1 (was Soul Tide): "+10 to all attributes when at maximum Fervour. Fervour reserved counts as
 *   Fervour held." The +10 is added to each attribute where the stat line is built (`UCataclysmPlayerClassStats::
 *   ApplyTo`), and `ACataclysmPlayerCharacter::OnClassResourceChanged` builds the line again when the bar fills or
 *   stops being full. The reserve clause is `reserved_fervour_counts_as_held_percent` at 100, and the share of the
 *   reserve counted as held is capped at the whole of it.
 * - REAP AGAIN, option 3 (was Swift Reaper): "When you use an Ultimate, spend 50 Fervour, if able, to reset the
 *   cooldown." `UCataclysmSkillTemplate::SpendReapAgain`, in `CommitAndBegin` after the cost and the cooldown. Owner
 *   answer 6: most Ultimates cost 50, so a second cast needs 100 held.
 *
 * THE REAL-ROW TESTS PASS once the slice's rows are in the workbook and the DataTable assets are rebuilt.
 */

namespace CataclysmFirstVowTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	constexpr float Allowance = 0.01f;

	const TCHAR* const FirstVow = TEXT("SoulCollector_capstone_25");

	/** The eight primary attributes, in the order the character sheet lists them. */
	TArray<FGameplayAttribute> EightAttributes()
	{
		using FPrimary = UCataclysmPrimaryAttributeSet;
		return {FPrimary::GetAgilityAttribute(),	  FPrimary::GetFerocityAttribute(), FPrimary::GetConstitutionAttribute(),
				FPrimary::GetVitalityAttribute(),	  FPrimary::GetMindAttribute(),		FPrimary::GetSpiritAttribute(),
				FPrimary::GetEfficacyAttribute(),	  FPrimary::GetLuckAttribute()};
	}

	/** A flat modifier of `Value`, as a passive row gives one. */
	FCataclysmStatModifier Flat(float Value)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::PassiveKeystone;
		Row.Value = Value;
		return Row;
	}

	/** A bare fighter with health, mana, the combat set, resistances and a Fervour bar of 150. */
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
			// Raw pointers on purpose: AddAttributeSetSubobject is a template and a TObjectPtr deduces the wrapper.
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FFighter()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			AbilitySystem->SetNumericAttributeBase(Attribute, Value);
		}

		float Fervour() const
		{
			return AbilitySystem->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
		}

		/** One flat stat given by hand at `Value`, as its row gives it; nought gives nothing. */
		void Wear(const TCHAR* Stat, float Value) const
		{
			TMap<FName, FCataclysmStatInputs> Lines;
			Lines.Add(FName(TEXT("attack_damage"))).Base = 100.0f;
			Lines.Add(FName(TEXT("spell_damage"))).Base = 100.0f;
			if (Value > 0.0f)
			{
				Lines.FindOrAdd(FName(Stat)).Modifiers.Add(Flat(Value));
			}
			AbilitySystem->SetStatInputs(MoveTemp(Lines));
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/**
	 * A projectile skill granted in `Slot` at level 1, costing exactly `FervourCost` and cooling down for 20 seconds, so
	 * neither the level's factor nor the slot table moves the figures the tests count.
	 */
	UCataclysmProjectileSkill* Grant(const FFighter& Fighter, ECataclysmAbilitySlot Slot, float FervourCost)
	{
		const FGameplayAbilitySpecHandle Handle =
			Fighter.AbilitySystem->GiveAbilityInSlot(UCataclysmProjectileSkill::StaticClass(), Slot, /*Level=*/1,
													 Fighter.Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Fighter.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmProjectileSkill* Instance = Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Instance)
		{
			Instance->SkillName = TEXT("A test skill");
			Instance->Params = UCataclysmSkillShapes::ParseParams(TEXT("Range=12; Radius=1; Speed=2400"));
			Instance->FervourCostOverride = FervourCost;
			Instance->CooldownOverride = 20.0f;
		}
		return Instance;
	}

	/** What one press left behind, read while its fighter still stands. */
	struct FPressed
	{
		bool bPressed = false;
		float Left = -1.0f;
		float ReapAgain = -1.0f;
		bool bCooling = false;
		bool bMarked = false;
	};

	/** Press a skill in `Slot` holding `Held` Fervour, wearing Reap Again at `Cost`, and read what it left. */
	FPressed Press(UWorld* World, ECataclysmAbilitySlot Slot, float Held, float Cost)
	{
		FPressed Out;
		const FFighter Fighter(World, FVector::ZeroVector);
		Fighter.Wear(UCataclysmSkillTemplate::UltimateCooldownResetFervourCostStat, Cost);
		UCataclysmProjectileSkill* Skill =
			Grant(Fighter, Slot, /*FervourCost=*/Slot == ECataclysmAbilitySlot::Ultimate ? 50.0f : 0.0f);
		if (!Skill)
		{
			return Out;
		}
		Fighter.Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Held);
		Out.bPressed =
			Fighter.AbilitySystem->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		Out.Left = Fighter.Fervour();
		Out.ReapAgain = Skill->ReapAgainSpentThisUse;
		Out.bCooling = Fighter.AbilitySystem->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(Slot));
		const FGameplayTag Mark = UCataclysmSkillTemplate::SpentFervourTag();
		Out.bMarked = Mark.IsValid() && Skill->SkillTags.HasTagExact(Mark);
		return Out;
	}

	/** An ability system with the vital, primary attribute and class resource sets, its Fervour bar at `Held` of 100. */
	UCataclysmAbilitySystemComponent* Lantern(UWorld* World, float Held)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		check(Actor);
		UCataclysmAbilitySystemComponent* System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
		System->RegisterComponent();
		System->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
		System->AddAttributeSetSubobject(NewObject<UCataclysmPrimaryAttributeSet>(Actor));
		System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
		System->InitAbilityActorInfo(Actor, Actor);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Held);
		return System;
	}

	/** The real rows the First Vow's `Option` grants at its one point. */
	TArray<const FCataclysmPassiveEffectRow*> RealRowsOf(int32 Option)
	{
		TArray<const FCataclysmPassiveEffectRow*> Rows;
		for (const FCataclysmPassiveEffectRow* Row :
			 UCataclysmPassiveTree::EffectsFor(UCataclysmPassiveTree::LoadEffectTable(), FName(FirstVow)))
		{
			if (Row && Row->Option == Option)
			{
				Rows.Add(Row);
			}
		}
		return Rows;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstVowLanternAttributesTest,
	"Cataclysm.FirstVow.FullLanternAddsTenToEachAttributeWhileTheBarIsFull",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The stat line built for three characters on the shared Default line at level 1: one holding Full Lantern's 10 with
 * its bar full, one holding it with its bar at 99 of 100, and one without it with its bar full. Each of the eight
 * attributes of the first is 10 above the third's. THE CONTROL: the second's are the third's, a bar short of full
 * by one gives nothing.
 */
bool FCataclysmFirstVowLanternAttributesTest::RunTest(const FString&)
{
	using namespace CataclysmFirstVowTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	UCataclysmAbilitySystemComponent* Full = Lantern(World, 100.0f);
	UCataclysmAbilitySystemComponent* Short = Lantern(World, 99.0f);
	UCataclysmAbilitySystemComponent* Plain = Lantern(World, 100.0f);
	TestTrue(TEXT("set-up: a bar at 100 of 100 is full"), Full->FervourBarIsFull());
	TestFalse(TEXT("set-up: a bar at 99 of 100 is not"), Short->FervourBarIsFull());

	TMap<FName, TArray<FCataclysmStatModifier>> WithLantern;
	WithLantern.Add(FName(UCataclysmAbilitySystemComponent::AttributesAtFullFervourStat), {Flat(10.0f)});
	const TMap<FName, TArray<FCataclysmStatModifier>> Without;
	const UDataTable* Lines = UCataclysmPlayerClassStats::LoadTable();
	constexpr ECataclysmPoolFill Leave = ECataclysmPoolFill::LeaveAsTheyAre;
	UCataclysmPlayerClassStats::ApplyTo(Full, Lines, TEXT("Default"), /*Level=*/1, &WithLantern, Leave);
	UCataclysmPlayerClassStats::ApplyTo(Short, Lines, TEXT("Default"), /*Level=*/1, &WithLantern, Leave);
	UCataclysmPlayerClassStats::ApplyTo(Plain, Lines, TEXT("Default"), /*Level=*/1, &Without, Leave);

	for (const FGameplayAttribute& Attribute : EightAttributes())
	{
		const float Base = Plain->GetNumericAttribute(Attribute);
		TestEqual(*FString::Printf(TEXT("%s: 10 more at a full bar"), *Attribute.GetName()),
				  Full->GetNumericAttribute(Attribute) - Base, 10.0f, Allowance);
		TestEqual(*FString::Printf(TEXT("%s: control, nothing more at 99 of 100"), *Attribute.GetName()),
				  Short->GetNumericAttribute(Attribute) - Base, 0.0f, Allowance);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstVowLanternInPlayTest,
	"Cataclysm.FirstVow.FullLanternComesAndGoesAsAPlayersBarFillsAndEmpties",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A possessed Death player wearing the First Vow's first option by its real rows, with 30 more passive points that
 * grant nothing. Filling the bar raises its agility by 10 with nothing else asked; lowering the bar by one puts it
 * back. THE CONTROL is the agility before the bar was filled. Passes once the slice's rows are in the DataTable assets.
 */
bool FCataclysmFirstVowLanternInPlayTest::RunTest(const FString&)
{
	using namespace CataclysmFirstVowTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerState* SpawnedState = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Character =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: a player state, a controller and a character"), SpawnedState && Controller && Character))
	{
		return false;
	}
	// DEATH CHOSEN BEFORE POSSESSION, so the Soul Collector's tree is reached, as `Cataclysm.SoulCollectorRework.`
	// builds its player.
	SpawnedState->SetCreationChoice(FName(TEXT("Dagger")), FName(TEXT("Death")));
	Controller->SetPlayerState(SpawnedState);
	Controller->Possess(Character);
	ACataclysmPlayerState* State = Character->GetPlayerState<ACataclysmPlayerState>();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmAbilitySystemComponent* System = State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!TestTrue(TEXT("set-up: the player's state, equipment and ability system"), State && Equipment && System))
	{
		return false;
	}
	State->SetLevelAndExperience(30, 0);
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(FirstVow), 1);
	Allocation.SetChosenOption(FName(FirstVow), 1);
	Allocation.Add(FName(TEXT("Test_PointsSpentAndNothingElse")), 30);
	State->SetPassiveAllocation(Allocation, TArray<FName>());
	Equipment->RefreshAttributes(System);

	using FResource = UCataclysmClassResourceAttributeSet;
	const FGameplayAttribute Agility = UCataclysmPrimaryAttributeSet::GetAgilityAttribute();
	const float Maximum = System->GetNumericAttribute(FResource::GetMaxClassResourceAttribute());
	if (!TestTrue(*FString::Printf(TEXT("set-up: the player holds Full Lantern's stat and a bar of %.0f"), Maximum),
				  System->StatWithNoReading(FName(UCataclysmAbilitySystemComponent::AttributesAtFullFervourStat)) > 0.0f
					  && Maximum > 1.0f))
	{
		return false;
	}
	System->SetNumericAttributeBase(FResource::GetClassResourceAttribute(), 0.0f);
	const float Before = System->GetNumericAttribute(Agility);

	System->SetNumericAttributeBase(FResource::GetClassResourceAttribute(), Maximum);
	TestTrue(TEXT("set-up: the bar is full"), System->FervourBarIsFull());
	TestEqual(TEXT("filling the bar gives 10 agility, with nothing else asked"),
			  System->GetNumericAttribute(Agility) - Before, 10.0f, Allowance);

	System->SetNumericAttributeBase(FResource::GetClassResourceAttribute(), Maximum - 1.0f);
	TestEqual(TEXT("and lowering it by one takes them away"), System->GetNumericAttribute(Agility) - Before, 0.0f,
			  Allowance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstVowReserveCapTest,
	"Cataclysm.FirstVow.ReservedFervourCountsAsHeldAtMostOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Full Lantern's "Fervour reserved counts as Fervour held" is the reserve stat at 100, beside Chained Souls' 8% a
 * point. Of 40 held back: Chained Souls' 48 alone counts 19.2; with Full Lantern's 100 beside it, 148, it counts 40 and
 * not 59.2.
 */
bool FCataclysmFirstVowReserveCapTest::RunTest(const FString&)
{
	using namespace CataclysmFirstVowTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FFighter Fighter(World, FVector::ZeroVector);
	const TCHAR* Reserve = UCataclysmAbilitySystemComponent::ReservedFervourCountsAsHeldPercentStat;
	Fighter.Wear(Reserve, 48.0f);
	TestEqual(TEXT("control: Chained Souls' 48% of 40 counts 19.2"),
			  Fighter.AbilitySystem->ReservedFervourCountedAsHeld(40.0f), 19.2f, Allowance);
	Fighter.Wear(Reserve, 148.0f);
	TestEqual(TEXT("with Full Lantern beside it the whole 40 counts, and no more"),
			  Fighter.AbilitySystem->ReservedFervourCountedAsHeld(40.0f), 40.0f, Allowance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstVowReapAgainTest,
	"Cataclysm.FirstVow.ReapAgainSpendsFiftyMoreToResetAnUltimatesCooldown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An Ultimate costing 50 Fervour with a 20-second cooldown, pressed three times by three fighters:
 * - THE CONTROL, without Reap Again, holding 100: the cost leaves 50 and the cooldown runs.
 * - With Reap Again holding 100: the cost leaves 50, Reap Again spends those 50, the cooldown is cleared, and the use
 *   carries the mark of one that spent Fervour.
 * - With Reap Again holding 90: the cost leaves 40, short of 50, so nothing more is spent and the cooldown runs (owner
 *   answer 6: a second cast needs 100).
 */
bool FCataclysmFirstVowReapAgainTest::RunTest(const FString&)
{
	using namespace CataclysmFirstVowTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FPressed Control = Press(World, ECataclysmAbilitySlot::Ultimate, 100.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: the control's Ultimate was pressed"), Control.bPressed))
	{
		return false;
	}
	TestEqual(TEXT("control: the Ultimate's own cost leaves 50"), Control.Left, 50.0f, Allowance);
	TestTrue(TEXT("control: and its cooldown runs"), Control.bCooling);

	const FPressed Reaped = Press(World, ECataclysmAbilitySlot::Ultimate, 100.0f, 50.0f);
	TestTrue(TEXT("with Reap Again at 100 held: pressed"), Reaped.bPressed);
	TestEqual(TEXT("Reap Again spent 50"), Reaped.ReapAgain, 50.0f, Allowance);
	TestEqual(TEXT("so nothing is left"), Reaped.Left, 0.0f, Allowance);
	TestFalse(TEXT("and the cooldown this use started is cleared"), Reaped.bCooling);
	TestTrue(TEXT("and the use carries the mark of one that spent Fervour"), Reaped.bMarked);

	const FPressed Short = Press(World, ECataclysmAbilitySlot::Ultimate, 90.0f, 50.0f);
	TestTrue(TEXT("with Reap Again at 90 held: pressed"), Short.bPressed);
	TestEqual(TEXT("Reap Again spent nothing of the 40 left"), Short.ReapAgain, 0.0f, Allowance);
	TestEqual(TEXT("so 40 are left"), Short.Left, 40.0f, Allowance);
	TestTrue(TEXT("and the cooldown runs"), Short.bCooling);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstVowReapAgainSpecialTest,
	"Cataclysm.FirstVow.ReapAgainLeavesASkillInAnotherSlotAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Special skill with no Fervour cost and a 20-second cooldown, pressed holding 100 while wearing Reap Again:
 * nothing is spent and its cooldown runs. "When you use an Ultimate" names the Ultimate alone.
 */
bool FCataclysmFirstVowReapAgainSpecialTest::RunTest(const FString&)
{
	using namespace CataclysmFirstVowTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FPressed Special = Press(World, ECataclysmAbilitySlot::Special, 100.0f, 50.0f);
	if (!TestTrue(TEXT("set-up: the Special skill was pressed"), Special.bPressed))
	{
		return false;
	}
	TestEqual(TEXT("Reap Again spent nothing"), Special.ReapAgain, 0.0f, Allowance);
	TestEqual(TEXT("so the 100 are all held"), Special.Left, 100.0f, Allowance);
	TestTrue(TEXT("and the Special skill's cooldown runs"), Special.bCooling);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstVowRealRowsTest,
	"Cataclysm.FirstVow.TheFirstAndThirdOptionsRowsAreTheirSentences",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The First Vow's options 1 and 3, by the generated table. Full Lantern: one row of `attributes_at_full_fervour` 10 and
 * one of `reserved_fervour_counts_as_held_percent` 100. Reap Again: one row of `ultimate_cooldown_reset_fervour_cost`
 * 50. THE CONTROL: neither option keeps a row of the option it replaced (Soul Tide's Fervour a kill, Swift Reaper's
 * movement speed). Passes once the slice's rows are in the DataTable assets.
 */
bool FCataclysmFirstVowRealRowsTest::RunTest(const FString&)
{
	using namespace CataclysmFirstVowTest;

	const auto Count = [](const TArray<const FCataclysmPassiveEffectRow*>& Rows, const TCHAR* Stat, float* OutValue)
	{
		int32 Found = 0;
		for (const FCataclysmPassiveEffectRow* Row : Rows)
		{
			if (Row->Stat == Stat)
			{
				++Found;
				if (OutValue)
				{
					*OutValue = Row->ValuePerPoint;
				}
			}
		}
		return Found;
	};

	const TArray<const FCataclysmPassiveEffectRow*> Lantern = RealRowsOf(1);
	float Attributes = 0.0f;
	float Reserve = 0.0f;
	TestEqual(TEXT("Full Lantern: two rows"), Lantern.Num(), 2);
	TestEqual(TEXT("Full Lantern: one row of attributes at a full bar"),
			  Count(Lantern, UCataclysmAbilitySystemComponent::AttributesAtFullFervourStat, &Attributes), 1);
	TestEqual(TEXT("Full Lantern: +10"), Attributes, 10.0f, Allowance);
	TestEqual(TEXT("Full Lantern: one row of the reserve counted as held"),
			  Count(Lantern, UCataclysmAbilitySystemComponent::ReservedFervourCountsAsHeldPercentStat, &Reserve), 1);
	TestEqual(TEXT("Full Lantern: all of it"), Reserve, 100.0f, Allowance);
	TestEqual(TEXT("control: no Fervour a kill is left"), Count(Lantern, TEXT("fervour_per_kill"), nullptr), 0);

	const TArray<const FCataclysmPassiveEffectRow*> Reap = RealRowsOf(3);
	float Cost = 0.0f;
	TestEqual(TEXT("Reap Again: one row"), Reap.Num(), 1);
	TestEqual(TEXT("Reap Again: the Fervour spent to reset an Ultimate"),
			  Count(Reap, UCataclysmSkillTemplate::UltimateCooldownResetFervourCostStat, &Cost), 1);
	TestEqual(TEXT("Reap Again: 50"), Cost, 50.0f, Allowance);
	TestEqual(TEXT("control: no movement speed is left"), Count(Reap, TEXT("movement_speed"), nullptr), 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
