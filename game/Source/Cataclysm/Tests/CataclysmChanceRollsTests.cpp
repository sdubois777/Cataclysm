// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmChanceRolls.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * TWO APPROVED DRAWBACKS THAT CHANGE THE CHANCE ROLLS MADE FOR A HIT. The new-code drawbacks' slice 5, 2026-12-18:
 *   D2-4 "Non-critical hits cannot inflict ailments"                                `non_critical_hits_inflict_no_ailments`
 *   D2-5 "Chance rolls on your hits are made twice and the worse result kept"     `hit_chance_rolls_twice_worse_kept`
 *
 * HAND-BUILT ROWS, ON PURPOSE, as in `CataclysmNewCodeDrawbacksTests.cpp`: the coordinating session ruled that the code
 * slices add no design workbook rows, so each test gives its character the stat directly (`Hold`).
 *
 * WHAT COUNTS AS A HIT OF YOURS is the coordinating session's ruling (Q6, Q7, R1-R3 of the slice's plan), written out
 * in `CataclysmChanceRolls.h`. The controls here hold the stat and show a roll that is not a hit of the holder's is
 * left alone.
 *
 * EVERY ROLL IS PINNED. A chance roll succeeds when its draw is below the chance; each site has its own console
 * variable for the first draw, and `Cataclysm.SecondRoll` pins the second.
 */
namespace CataclysmChanceRollsTest
{
	/** A console variable held at a value for one scope, put back after. */
	struct FScopedPin
	{
		FScopedPin(const TCHAR* Name, float Value)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(Name);
			check(Variable);
			Previous = Variable->GetFloat();
			Variable->Set(Value, ECVF_SetByConsole);
		}

		~FScopedPin()
		{
			Variable->Set(Previous, ECVF_SetByConsole);
		}

		IConsoleVariable* Variable = nullptr;
		float Previous = -1.0f;
	};

	/** The ailment tests' fighter: health, offence and resistances, armed with 100 attack damage. */
	struct FFighter
	{
		explicit FFighter(UWorld* World, const FVector& Where = FVector::ZeroVector)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
			check(Actor);
			// A BODY A SKILL'S SWEEP FINDS, as `CataclysmNewCodeDrawbacksTests.cpp`'s fighter has.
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
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmAllResistanceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 5000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 5000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FFighter()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			AbilitySystem->SetNumericAttributeBase(Attribute, Value);
		}

		bool Carries(const TCHAR* TagName) const
		{
			const FGameplayTag Tag =
				UGameplayTagsManager::Get().RequestGameplayTag(FName(TagName), /*ErrorIfNotFound=*/false);
			return Tag.IsValid() && AbilitySystem->HasMatchingGameplayTag(Tag);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** Give `Who` a flat row of 1 of `Stat`, as an item's drawback row would be recorded: its whole stat line. */
	void Hold(const FFighter& Who, const TCHAR* Stat)
	{
		FCataclysmStatModifier Flat;
		Flat.Bucket = ECataclysmStatBucket::Flat;
		Flat.Source = ECataclysmModifierSource::GearAffix;
		Flat.Value = 1.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
		Line.Base = 0.0f;
		Line.Modifiers = {Flat};
		Who.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	}

	/** One plain hit of 100% attack damage from `Attacker` on `Defender`, through the whole blow pipeline. */
	FCataclysmDamageResult Strike(const FFighter& Attacker, const FFighter& Defender)
	{
		FCataclysmDamageResult Resolved;
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f, FGameplayTagContainer(),
										 FCataclysmHitDelivery(), &Resolved);
		return Resolved;
	}

	/** An enchantment row laying `StatusName` by chance on `Event`, on the event's other character or on the wearer. */
	FCataclysmPoolAction StatusRow(const TCHAR* Event, const TCHAR* StatusName, float ChancePercent,
								   bool bOnTheWearer = false)
	{
		FCataclysmPoolAction Action;
		Action.Event = FName(Event);
		Action.Pool = FName(UCataclysmAbilitySystemComponent::ApplyStatusAction);
		Action.Percent = ChancePercent;
		Action.ApplyStatus = ECataclysmApplyStatus::Chance;
		Action.StatusName = StatusName;
		Action.bStatusOnTheWearer = bOnTheWearer;
		Action.TriggerKey = FName(*FString::Printf(TEXT("ChanceRolls:%s:%s:%d"), Event, StatusName, bOnTheWearer ? 1 : 0));
		return Action;
	}

	/**
	 * Raise `Event` on `Wearer` against `Target` as `ACataclysmPlayerCharacter::OnSomethingWasHit` raises a hit of the
	 * wearer's: with the wearer's-hit flag held at `WearersAndCritical` (1 critical, 0 not) around it.
	 */
	void Raise(const FFighter& Wearer, const TCHAR* Event, const FFighter& Target, int32 WearersAndCritical)
	{
		const int32 Was = Wearer.AbilitySystem->SetHitBeingAnnouncedAsTheWearers(WearersAndCritical);
		Wearer.AbilitySystem->ActOnEvent(FName(Event), nullptr, /*EventAmount=*/200.0f, /*bLanded=*/true, Target.Actor);
		Wearer.AbilitySystem->SetHitBeingAnnouncedAsTheWearers(Was);
	}

	const TCHAR* BleedTag()
	{
		const FCataclysmAilmentKind* Bleed = UCataclysmAilments::KindNamed(TEXT("Bleed"));
		return Bleed ? Bleed->TagName : TEXT("");
	}

	const TCHAR* PoisonTag()
	{
		const FCataclysmAilmentKind* Poison = UCataclysmAilments::KindNamed(TEXT("Poison"));
		return Poison ? Poison->TagName : TEXT("");
	}
}

using namespace CataclysmChanceRollsTest;

/**
 * THE TWO RULES ON THEIR OWN. `WorseOfTwo` keeps the higher draw for a roll whose success helps the roller and the lower
 * for one whose success hurts it, and only for a holder of `hit_chance_rolls_twice_worse_kept`; `HitMayInflictAilments`
 * refuses only a non-critical hit of a holder of `non_critical_hits_inflict_no_ailments`. A null actor, which every roll
 * that is no one's hit is handed, is held to neither.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChanceRollsTheWorseOfTwoIsTheHigherForAGoodRollAndTheLowerForABadOneTest,
	"Cataclysm.ChanceRolls.TheWorseOfTwoIsTheHigherForAGoodRollAndTheLowerForABadOneAndOnlyForAHolder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmChanceRollsTheWorseOfTwoIsTheHigherForAGoodRollAndTheLowerForABadOneTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FFighter Holder(World);
	Hold(Holder, CataclysmChanceRolls::HitChanceRollsTwiceWorseKeptStat);
	const FFighter Plain(World);
	const FScopedPin Second(TEXT("Cataclysm.SecondRoll"), 90.0f);

	TestEqual(TEXT("a holder's good roll of 10 is kept at the second draw's 90"),
			  CataclysmChanceRolls::WorseOfTwo(Holder.Actor, 10.0f), 90.0f, 0.001f);
	TestEqual(TEXT("and a bad one at the first draw's 10, the lower"),
			  CataclysmChanceRolls::WorseOfTwo(Holder.Actor, 10.0f, /*bSuccessIsGoodForTheRoller=*/false), 10.0f,
			  0.001f);
	{
		const FScopedPin Lower(TEXT("Cataclysm.SecondRoll"), 40.0f);
		TestEqual(TEXT("a holder's bad roll of 60 is kept at the second draw's 40"),
				  CataclysmChanceRolls::WorseOfTwo(Holder.Actor, 60.0f, /*bSuccessIsGoodForTheRoller=*/false), 40.0f,
				  0.001f);
	}
	TestEqual(TEXT("CONTROL: a character without the stat keeps its first draw"),
			  CataclysmChanceRolls::WorseOfTwo(Plain.Actor, 10.0f), 10.0f, 0.001f);
	TestEqual(TEXT("CONTROL: and so does a roll handed no actor"),
			  CataclysmChanceRolls::WorseOfTwo(nullptr, 10.0f), 10.0f, 0.001f);

	const FFighter Refuser(World);
	Hold(Refuser, CataclysmChanceRolls::NonCriticalHitsInflictNoAilmentsStat);
	TestFalse(TEXT("a holder's non-critical hit may inflict no ailment"),
			  CataclysmChanceRolls::HitMayInflictAilments(Refuser.Actor, /*bCritical=*/false));
	TestTrue(TEXT("its critical hit may"), CataclysmChanceRolls::HitMayInflictAilments(Refuser.Actor, true));
	TestTrue(TEXT("CONTROL: a non-critical hit of a character without the stat may"),
			 CataclysmChanceRolls::HitMayInflictAilments(Plain.Actor, false));
	TestTrue(TEXT("CONTROL: and so may a roll handed no actor"), CataclysmChanceRolls::HitMayInflictAilments(nullptr, false));
	return true;
}

/**
 * D2-4 ON A HIT. A bleed chance of 100 on the attacker, the ailment roll pinned to always: a holder's non-critical hit
 * bleeds nothing, its critical hit bleeds, and a character without the stat bleeds the enemy with a non-critical hit.
 * The critical strike is pinned through `Cataclysm.CritRoll` against a chance of 50.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChanceRollsANonCriticalHitOfAHolderInflictsNoAilmentTest,
	"Cataclysm.ChanceRolls.ANonCriticalHitOfAHolderInflictsNoAilmentAndACriticalOneDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmChanceRollsANonCriticalHitOfAHolderInflictsNoAilmentTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FCataclysmAilmentKind* Bleed = UCataclysmAilments::KindNamed(TEXT("Bleed"));
	if (!TestNotNull(TEXT("set-up: Bleed is an ailment"), Bleed))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedAilmentRoll Always(0.0f);

	const auto Bled = [this, World, Bleed](bool bHeld, float CritRoll, bool bExpectCritical)
	{
		const FFighter Attacker(World);
		Attacker.Set(Bleed->Attribute(), 100.0f);
		Attacker.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 50.0f);
		if (bHeld)
		{
			Hold(Attacker, CataclysmChanceRolls::NonCriticalHitsInflictNoAilmentsStat);
		}
		const FFighter Defender(World);
		const CataclysmTestWorld::FScopedCritRoll Crit(CritRoll);
		const FCataclysmDamageResult Resolved = Strike(Attacker, Defender);
		TestEqual(*FString::Printf(TEXT("set-up: a crit roll of %.0f against 50 is %s"), CritRoll,
								   bExpectCritical ? TEXT("critical") : TEXT("not critical")),
				  Resolved.bWasCritical, bExpectCritical);
		return Defender.Carries(BleedTag());
	};

	TestFalse(TEXT("a holder's non-critical hit makes the enemy bleed not at all"), Bled(true, 100.0f, false));
	TestTrue(TEXT("a holder's critical hit makes it bleed"), Bled(true, 0.0f, true));
	TestTrue(TEXT("CONTROL: a non-critical hit of a character without the stat makes it bleed"), Bled(false, 100.0f, false));
	return true;
}

/**
 * D2-4 ON A SKILL'S STATED AILMENT (`Ailment=` in its row), which applies on a landed blow at no chance roll of the
 * attacker's: a holder's non-critical blow applies nothing and its critical blow applies it.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChanceRollsASkillsStatedAilmentNeedsACriticalForAHolderTest,
	"Cataclysm.ChanceRolls.ASkillsStatedAilmentNeedsACriticalForAHolder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmChanceRollsASkillsStatedAilmentNeedsACriticalForAHolderTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const auto Applied = [this, World](bool bHeld, bool bCritical)
	{
		const FFighter Caster(World);
		const FGameplayAbilitySpecHandle Handle = Caster.AbilitySystem->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/100, Caster.Actor);
		FGameplayAbilitySpec* Spec = Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle);
		UCataclysmSkillTemplate* Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
		if (!TestNotNull(TEXT("set-up: a strike"), Skill))
		{
			return false;
		}
		Skill->SkillName = TEXT("Test Skill");
		Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Ailment=Poison"));
		if (bHeld)
		{
			Hold(Caster, CataclysmChanceRolls::NonCriticalHitsInflictNoAilmentsStat);
		}
		const FFighter Target(World);
		Skill->ApplyStatedAilmentTo(Caster.Actor, Target.Actor, /*DealtToHealth=*/10.0f, bCritical);
		return Target.Carries(PoisonTag());
	};

	TestFalse(TEXT("a holder's non-critical blow lays the skill's Poison not at all"), Applied(true, false));
	TestTrue(TEXT("its critical blow lays it"), Applied(true, true));
	TestTrue(TEXT("CONTROL: a non-critical blow of a character without the stat lays it"), Applied(false, false));
	return true;
}

/**
 * D2-4 ON AN ENCHANTMENT ROW'S STATUS. A row laying Bleed on the other character of `hit_dealt` at a chance of 100: on a
 * holder's non-critical hit it lays nothing, on its critical hit it lays it. The same row on `hit_taken`, which is not
 * a hit of the wearer's, lays it on a non-critical announcement, so the rule reaches only the events ruled.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChanceRollsAnEnchantmentStatusOnAHitNeedsACriticalForAHolderTest,
	"Cataclysm.ChanceRolls.AnEnchantmentStatusOnAHitNeedsACriticalForAHolderAndOnAnotherEventDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmChanceRollsAnEnchantmentStatusOnAHitNeedsACriticalForAHolderTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FFighter Wearer(World);
	Hold(Wearer, CataclysmChanceRolls::NonCriticalHitsInflictNoAilmentsStat);
	Wearer.AbilitySystem->SetPoolActions({StatusRow(TEXT("hit_dealt"), TEXT("Bleed"), 100.0f),
										  StatusRow(TEXT("hit_taken"), TEXT("Bleed"), 100.0f)});

	const FFighter NonCritical(World);
	Raise(Wearer, TEXT("hit_dealt"), NonCritical, /*WearersAndCritical=*/0);
	TestFalse(TEXT("a holder's non-critical hit lays the row's Bleed not at all"), NonCritical.Carries(BleedTag()));

	const FFighter Critical(World);
	Raise(Wearer, TEXT("hit_dealt"), Critical, /*WearersAndCritical=*/1);
	TestTrue(TEXT("its critical hit lays it"), Critical.Carries(BleedTag()));

	const FFighter Attacker(World);
	Raise(Wearer, TEXT("hit_taken"), Attacker, /*WearersAndCritical=*/0);
	TestTrue(TEXT("CONTROL: the same row on hit_taken, not a hit of the wearer's, lays it"), Attacker.Carries(BleedTag()));
	return true;
}

/**
 * D2-5 ON THE CRITICAL STRIKE, and the coordinating session's caution that `Cataclysm.CritRoll` keeps its meaning.
 * Against a chance of 50, with the second draw pinned to 90 throughout:
 * - without the stat, a pinned roll of 100 is not critical and 0 is, so the second pin changes nothing for anyone else;
 * - a holder's first draw of 10 with a second of 90 is not critical, while both at 10 is;
 * - and under a critical strike cap of 20 a holder's draws of 10 and 15 are critical and 10 and 25 are not, so the kept
 *   draw is compared with the chance the cap lowered.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChanceRollsTheCriticalStrikeIsRolledTwiceForAHolderTest,
	"Cataclysm.ChanceRolls.TheCriticalStrikeIsRolledTwiceForAHolderAndAPinnedRollKeepsItsMeaningWithoutTheStat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmChanceRollsTheCriticalStrikeIsRolledTwiceForAHolderTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const auto Critical = [World](bool bHeld, float First, float Second, float Cap = -1.0f)
	{
		const FFighter Attacker(World);
		Attacker.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 50.0f);
		if (Cap >= 0.0f)
		{
			Attacker.Set(UCataclysmCombatAttributeSet::GetMaxCritChanceAttribute(), Cap);
		}
		if (bHeld)
		{
			Hold(Attacker, CataclysmChanceRolls::HitChanceRollsTwiceWorseKeptStat);
		}
		const FFighter Defender(World);
		const CataclysmTestWorld::FScopedCritRoll Crit(First);
		const FScopedPin SecondPin(TEXT("Cataclysm.SecondRoll"), Second);
		return Strike(Attacker, Defender).bWasCritical;
	};

	TestFalse(TEXT("CONTROL: without the stat a pinned crit roll of 100 is not critical"), Critical(false, 100.0f, 90.0f));
	TestTrue(TEXT("CONTROL: and a pinned 0 is, whatever the second pin says"), Critical(false, 0.0f, 90.0f));
	TestTrue(TEXT("CONTROL: and a pinned 10 is, though the second pin is 90"), Critical(false, 10.0f, 90.0f));
	TestFalse(TEXT("a holder's draws of 10 and 90 keep 90, which is not under 50"), Critical(true, 10.0f, 90.0f));
	TestTrue(TEXT("a holder's draws of 10 and 10 are critical"), Critical(true, 10.0f, 10.0f));
	TestTrue(TEXT("under a cap of 20 a holder's draws of 10 and 15 keep 15, under the capped chance"),
			 Critical(true, 10.0f, 15.0f, 20.0f));
	TestFalse(TEXT("under a cap of 20 a holder's draws of 10 and 25 keep 25, not under the capped chance though under 50"),
			  Critical(true, 10.0f, 25.0f, 20.0f));
	return true;
}

/**
 * D2-5 ON AN AILMENT CHANCE AND A SKILL'S STATED AILMENT CHANCE. A bleed chance of 50 with the ailment roll pinned to
 * 10 and the second draw to 90: a holder's hit bleeds nothing and a hit of a character without the stat bleeds. The
 * stated chance of 50 likewise, through `StatedAilmentChanceLands`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChanceRollsAnAilmentChanceIsRolledTwiceForAHolderTest,
	"Cataclysm.ChanceRolls.AnAilmentChanceAndAStatedAilmentChanceAreRolledTwiceForAHolder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmChanceRollsAnAilmentChanceIsRolledTwiceForAHolderTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FCataclysmAilmentKind* Bleed = UCataclysmAilments::KindNamed(TEXT("Bleed"));
	if (!TestNotNull(TEXT("set-up: Bleed is an ailment"), Bleed))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedAilmentRoll First(10.0f);
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	const auto Bled = [World, Bleed](bool bHeld, float Second)
	{
		const FFighter Attacker(World);
		Attacker.Set(Bleed->Attribute(), 50.0f);
		if (bHeld)
		{
			Hold(Attacker, CataclysmChanceRolls::HitChanceRollsTwiceWorseKeptStat);
		}
		const FFighter Defender(World);
		const FScopedPin SecondPin(TEXT("Cataclysm.SecondRoll"), Second);
		Strike(Attacker, Defender);
		return Defender.Carries(BleedTag());
	};

	TestFalse(TEXT("a holder's ailment draws of 10 and 90 against 50 bleed nothing"), Bled(true, 90.0f));
	TestTrue(TEXT("a holder's draws of 10 and 10 bleed"), Bled(true, 10.0f));
	TestTrue(TEXT("CONTROL: a character without the stat, drawing 10, bleeds"), Bled(false, 90.0f));

	const FFighter Holder(World);
	Hold(Holder, CataclysmChanceRolls::HitChanceRollsTwiceWorseKeptStat);
	const FFighter Plain(World);
	const FScopedPin StatedFirst(TEXT("Cataclysm.SkillAilmentRoll"), 10.0f);
	const FScopedPin SecondPin(TEXT("Cataclysm.SecondRoll"), 90.0f);
	TestFalse(TEXT("a holder's stated ailment draws of 10 and 90 against 50 do not land"),
			  UCataclysmSkillTemplate::StatedAilmentChanceLands(50.0f, Holder.Actor));
	TestTrue(TEXT("CONTROL: a character without the stat, drawing 10, lands"),
			 UCataclysmSkillTemplate::StatedAilmentChanceLands(50.0f, Plain.Actor));
	TestTrue(TEXT("CONTROL: and a roll handed no actor lands"), UCataclysmSkillTemplate::StatedAilmentChanceLands(50.0f));
	return true;
}

/**
 * D2-5 ON AN ENCHANTMENT ROW'S CHANCE, both ways round (the coordinating session's ruling R1: "worse" means worse for
 * you). A row laying Bleed on the other character of `hit_dealt` at 50, the status roll pinned to 10 and the second to
 * 90: a holder lays nothing and a character without the stat lays it. The same row on `hit_taken` is not a hit of the
 * wearer's and is rolled once. And a row laying Poison on THE WEARER at 50, drawn 60 then 40: an ailment on the wearer
 * hurts the wearer, so a holder keeps the lower draw and is poisoned, while a character without the stat is not.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChanceRollsAnEnchantmentChanceIsRolledTwiceTest,
	"Cataclysm.ChanceRolls.AnEnchantmentChanceOnAHitIsRolledTwiceAndAnAilmentOnTheWearerKeepsTheLowerDraw",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmChanceRollsAnEnchantmentChanceIsRolledTwiceTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	{
		const FScopedPin First(TEXT("Cataclysm.StatusRoll"), 10.0f);
		const FScopedPin Second(TEXT("Cataclysm.SecondRoll"), 90.0f);
		const auto Laid = [World](bool bHeld, const TCHAR* Event)
		{
			const FFighter Wearer(World);
			if (bHeld)
			{
				Hold(Wearer, CataclysmChanceRolls::HitChanceRollsTwiceWorseKeptStat);
			}
			Wearer.AbilitySystem->SetPoolActions({StatusRow(Event, TEXT("Bleed"), 50.0f)});
			const FFighter Other(World);
			Raise(Wearer, Event, Other, /*WearersAndCritical=*/1);
			return Other.Carries(BleedTag());
		};
		TestFalse(TEXT("a holder's hit_dealt row drawn 10 and 90 against 50 lays nothing"), Laid(true, TEXT("hit_dealt")));
		TestTrue(TEXT("CONTROL: a character without the stat, drawing 10, lays it"), Laid(false, TEXT("hit_dealt")));
		TestTrue(TEXT("CONTROL: a holder's row on hit_taken, not a hit of the wearer's, is rolled once and lays it"),
				 Laid(true, TEXT("hit_taken")));
	}
	{
		const FScopedPin First(TEXT("Cataclysm.StatusRoll"), 60.0f);
		const FScopedPin Second(TEXT("Cataclysm.SecondRoll"), 40.0f);
		const auto Poisoned = [World](bool bHeld)
		{
			const FFighter Wearer(World);
			if (bHeld)
			{
				Hold(Wearer, CataclysmChanceRolls::HitChanceRollsTwiceWorseKeptStat);
			}
			Wearer.AbilitySystem->SetPoolActions({StatusRow(TEXT("hit_dealt"), TEXT("Poison"), 50.0f, true)});
			const FFighter Other(World);
			Raise(Wearer, TEXT("hit_dealt"), Other, /*WearersAndCritical=*/1);
			return Wearer.Carries(PoisonTag());
		};
		TestTrue(TEXT("a holder's Poison on itself, drawn 60 and 40 against 50, keeps 40 and lands"), Poisoned(true));
		TestFalse(TEXT("CONTROL: a character without the stat, drawing 60, is not poisoned"), Poisoned(false));
	}
	return true;
}

/**
 * THE RECORD A SKILL'S NAMED EFFECTS READ. `BlowOfUseWasCritical` answers true only for the use and the target of a
 * recorded critical blow: the coordinating session ruled on 2026-12-18 that a record of another use, or of no blow on
 * this target, counts as not critical. A later blow of the same use on the same target replaces its entry, and a blow of
 * a new use clears the old use's entries.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChanceRollsTheCriticalRecordAnswersOnlyForItsUseAndTargetTest,
	"Cataclysm.ChanceRolls.TheCriticalRecordAnswersOnlyForItsOwnUseAndTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmChanceRollsTheCriticalRecordAnswersOnlyForItsUseAndTargetTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FFighter Striker(World);
	const FFighter First(World);
	const FFighter Second(World);
	UCataclysmAbilitySystemComponent* Record = Striker.AbilitySystem;

	Record->NoteBlowOfAUse(7, First.Actor, /*bCritical=*/true);
	Record->NoteBlowOfAUse(7, Second.Actor, /*bCritical=*/false);
	TestTrue(TEXT("use 7's critical blow on the first target is recorded"), Record->BlowOfUseWasCritical(7, First.Actor));
	TestFalse(TEXT("and its non-critical blow on the second"), Record->BlowOfUseWasCritical(7, Second.Actor));
	TestFalse(TEXT("a record of use 7 answers not critical for use 8"), Record->BlowOfUseWasCritical(8, First.Actor));
	TestFalse(TEXT("and for a target use 7 struck no blow on"), Record->BlowOfUseWasCritical(7, Striker.Actor));

	Record->NoteBlowOfAUse(7, First.Actor, /*bCritical=*/false);
	TestFalse(TEXT("a later non-critical blow of use 7 on the first target replaces its entry"),
			  Record->BlowOfUseWasCritical(7, First.Actor));

	Record->NoteBlowOfAUse(7, First.Actor, /*bCritical=*/true);
	Record->NoteBlowOfAUse(8, Second.Actor, /*bCritical=*/true);
	TestFalse(TEXT("a blow of use 8 clears use 7's entries"), Record->BlowOfUseWasCritical(7, First.Actor));
	TestTrue(TEXT("and records its own"), Record->BlowOfUseWasCritical(8, Second.Actor));
	return true;
}

/**
 * D2-4 ON A SKILL'S NAMED EFFECT, the coordinating session's required case. A ring strike naming Cripple, used twice on
 * one target: the first use critical, the second not, with the Cripple taken off in between. A holder's first use
 * cripples the target and its second does not, because the second use's blow was not critical; a character without the
 * stat cripples it both times.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChanceRollsANamedCrippleFollowsOnlyACriticalBlowOfTheSameUseTest,
	"Cataclysm.ChanceRolls.ANamedCrippleFollowsOnlyACriticalBlowOfTheSameUseForAHolder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmChanceRollsANamedCrippleFollowsOnlyACriticalBlowOfTheSameUseTest::RunTest(const FString&)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FGameplayTag Cripple = UGameplayTagsManager::Get().RequestGameplayTag(
		FName(TEXT("Status.Debuff.Cripple")), /*ErrorIfNotFound=*/false);
	if (!TestTrue(TEXT("set-up: Cripple has a tag"), Cripple.IsValid())
		|| !TestNotNull(TEXT("set-up: and it is an ailment of the table"), UCataclysmAilments::KindWithTag(Cripple)))
	{
		return false;
	}

	struct FTwoUses
	{
		bool bAfterTheCritical = false;
		bool bAfterTheNonCritical = false;
	};
	const auto Use = [this, World, &Cripple](bool bHeld)
	{
		FTwoUses Out;
		const FFighter Caster(World);
		const FFighter Target(World, FVector(150.0f, 0.0f, 0.0f));
		Caster.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 50.0f);
		if (bHeld)
		{
			Hold(Caster, CataclysmChanceRolls::NonCriticalHitsInflictNoAilmentsStat);
		}
		const FGameplayAbilitySpecHandle Handle = Caster.AbilitySystem->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/100, Caster.Actor);
		FGameplayAbilitySpec* Spec = Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle);
		UCataclysmStrikeSkill* Ring = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!TestNotNull(TEXT("set-up: a ring strike"), Ring))
		{
			return Out;
		}
		Ring->SkillName = TEXT("Test Skill");
		Ring->Params = UCataclysmSkillShapes::ParseParams(
			TEXT("Radius=5; Angle=360; Effect=Cripple; EffectMagnitude=30; EffectDuration=4"));
		{
			const CataclysmTestWorld::FScopedCritRoll Critical(0.0f);
			TestTrue(TEXT("set-up: the first use is made"), Caster.AbilitySystem->TryActivateAbility(Handle));
		}
		Out.bAfterTheCritical = Target.AbilitySystem->HasMatchingGameplayTag(Cripple);
		Target.AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(Cripple));
		TestFalse(TEXT("set-up: the Cripple is taken off between the uses"),
				  Target.AbilitySystem->HasMatchingGameplayTag(Cripple));
		{
			const CataclysmTestWorld::FScopedCritRoll NotCritical(100.0f);
			TestTrue(TEXT("set-up: the second use is made"), Caster.AbilitySystem->TryActivateAbility(Handle));
		}
		Out.bAfterTheNonCritical = Target.AbilitySystem->HasMatchingGameplayTag(Cripple);
		return Out;
	};

	const FTwoUses Plain = Use(false);
	TestTrue(TEXT("CONTROL: without the stat the first use cripples the target"), Plain.bAfterTheCritical);
	TestTrue(TEXT("CONTROL: and so does the second, not critical"), Plain.bAfterTheNonCritical);

	const FTwoUses Held = Use(true);
	TestTrue(TEXT("a holder's critical use cripples the target"), Held.bAfterTheCritical);
	TestFalse(TEXT("and its next use, not critical, on the same target does not"), Held.bAfterTheNonCritical);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
