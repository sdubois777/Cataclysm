// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerClassStats.h"
#include "Engine/World.h"
#include "GameplayTagsManager.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A minion's own chances to apply an ailment. Issue #3098, Part 6, ruled by the coordinating session on 2026-12-06:
 * one summoner stat per ailment, `minion_<ailment>_chance`, asked with the minion's tags; rolled where a minion's blow
 * lands, through the roll a player's blow takes, with the minion as the applier; priced as the summoned imp's burn is
 * (`FCataclysmLaidByAMinion`). Without Conduit the summoner's own chances still never reach a minion's blow (the design
 * document: "Everything else is blocked unless a modifier says "minion""). Under Conduit they do, priced as the
 * summoner's: the project owner's rulings of 2026-12-20, "ailment chance counts as on-hit".
 *
 * EVERY CHANCE HERE IS 100 OR MORE, which `RollChancesOn` does not roll (issue #2201), so no case depends on the
 * ailment roll.
 */
namespace CataclysmMinionAilmentChanceTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Combat = UCataclysmCombatAttributeSet;

	constexpr float M = 100.0f;

	/** Large enough that no imp blow here kills, small enough to read a blow as a difference. */
	constexpr float HealthPool = 10'000.0f;

	/** A character carrying the attributes a blow needs at both ends, as the stat exemption probes' fighter does. */
	struct FMinionAilmentsFighter
	{
		FMinionAilmentsFighter(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			Actor->SetActorLocation(Where);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			UCataclysmVitalAttributeSet* NewVitals = NewObject<UCataclysmVitalAttributeSet>(Actor);
			UCataclysmCombatAttributeSet* NewCombat = NewObject<UCataclysmCombatAttributeSet>(Actor);
			UCataclysmResistanceAttributeSet* NewResist = NewObject<UCataclysmResistanceAttributeSet>(Actor);
			UCataclysmAllResistanceAttributeSet* NewAllResist = NewObject<UCataclysmAllResistanceAttributeSet>(Actor);
			AbilitySystem->AddAttributeSetSubobject(NewVitals);
			AbilitySystem->AddAttributeSetSubobject(NewCombat);
			AbilitySystem->AddAttributeSetSubobject(NewResist);
			AbilitySystem->AddAttributeSetSubobject(NewAllResist);
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), HealthPool);
			AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), HealthPool);
		}

		~FMinionAilmentsFighter()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** One stat line holding each of these flat figures, replacing whatever was there. */
	void HoldFlats(UCataclysmAbilitySystemComponent* System, const TMap<FString, float>& Flats,
				   const TCHAR* RequiredTagCell = nullptr)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FString, float>& Each : Flats)
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::Enchantment;
			Flat.Value = Each.Value;
			if (RequiredTagCell)
			{
				Flat.RequiredTags = UCataclysmSkillShapes::TagsFromCell(RequiredTagCell);
			}
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(*Each.Key));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Flat);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** An imp of the Imp row, summoned by `Summoner` beside it, that sets nothing alight of its own. */
	ACataclysmMinion* SummonImp(FAutomationTestBase& Test, AActor* Summoner)
	{
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
			Summoner, Summoner->GetActorLocation() + FVector(1.0f * M, 0.0f, 0.0f), /*Lifetime=*/20.0f,
			/*bBurns=*/false, TEXT("Imp"));
		Test.TestNotNull(TEXT("set-up: an imp of the Imp row. If missing, DT_MinionTypes may be older than "
							  "game/Data/MinionTypes.csv"),
						 Imp);
		return Imp;
	}

	FGameplayTag PoisonTag()
	{
		return FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Poison")), /*ErrorIfNotFound=*/false);
	}

	/** The running effect granting `Tag` on `Who`, or null. */
	const FActiveGameplayEffect* RunningOn(const AActor* Who, const FGameplayTag& Tag)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
		if (!System || !Tag.IsValid())
		{
			return nullptr;
		}
		const TArray<FActiveGameplayEffectHandle> Handles = System->GetActiveEffects(
			FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag)));
		return Handles.Num() > 0 ? System->GetActiveGameplayEffect(Handles[0]) : nullptr;
	}

	/** A running damage over time's figure a tick, before the target's defences: -1 when there is none. */
	float PerTickOf(const FActiveGameplayEffect* Running)
	{
		const UGameplayEffect* Def = Running ? Running->Spec.Def.Get() : nullptr;
		if (!Def)
		{
			return -1.0f;
		}
		for (const FGameplayModifierInfo& Modifier : Def->Modifiers)
		{
			float Figure = 0.0f;
			if (Modifier.Attribute == Vital::GetDamageAttribute()
				&& Modifier.ModifierMagnitude.GetStaticMagnitudeIfPossible(1.0f, Figure))
			{
				return Figure;
			}
		}
		return -1.0f;
	}

	/** The poison one imp blow lays on a fresh target, as a figure a tick: -1 when it lays none. */
	float PoisonTickFromOneBlow(AActor* Summoner, AActor* Target, float LevelFactorOnCreatures = 1.0f)
	{
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
			Summoner, Summoner->GetActorLocation() + FVector(1.0f * M, 0.0f, 0.0f), /*Lifetime=*/20.0f,
			/*bBurns=*/false, TEXT("Imp"));
		if (!Imp)
		{
			return -2.0f;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
		Imp->LevelFactorOnCreatures = LevelFactorOnCreatures;
		Imp->AttackTarget(Target);
		return PerTickOf(RunningOn(Target, PoisonTag()));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAilmentsStatListTest,
	"Cataclysm.MinionAilments.EveryMinionAilmentStatIsAStatWithNoAttribute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmPlayerClassStats::StatsWithNoAttribute` writes the minion ailment stats out, because the data generator
 * reads that list as text, while `UCataclysmAilments::MinionStatFor` derives them from the ailment table. This holds the
 * two alike: every ailment's minion chance, and the minion magnitude beside each ailment that has one, is on the list.
 * Thirteen: eleven chances and the two magnitudes, Cripple's and Weaken's.
 */
bool FCataclysmMinionAilmentsStatListTest::RunTest(const FString&)
{
	const TArray<FString>& Listed = UCataclysmPlayerClassStats::StatsWithNoAttribute();
	int32 Expected = 0;
	for (const FCataclysmAilmentKind& Kind : UCataclysmAilments::Kinds())
	{
		const FString Chance = UCataclysmAilments::MinionStatFor(Kind.Stat);
		++Expected;
		TestTrue(*FString::Printf(TEXT("%s is a stat with no attribute"), *Chance), Listed.Contains(Chance));
		if (Kind.MagnitudeStat)
		{
			const FString Magnitude = UCataclysmAilments::MinionStatFor(Kind.MagnitudeStat);
			++Expected;
			TestTrue(*FString::Printf(TEXT("%s is a stat with no attribute"), *Magnitude), Listed.Contains(Magnitude));
		}
	}
	TestEqual(TEXT("eleven chances and two magnitudes"), Expected, 13);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAilmentsLaysTest,
	"Cataclysm.MinionAilments.AMinionsBlowLaysTheAilmentItsSummonersMinionChanceGivesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two summoners, each with an imp striking its own target. One holds `minion_poison_chance` 100 and its imp's blow
 * poisons, laid by the imp; the other holds none and its imp's blow lays nothing.
 */
bool FCataclysmMinionAilmentsLaysTest::RunTest(const FString&)
{
	using namespace CataclysmMinionAilmentChanceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FMinionAilmentsFighter Plain(World, FVector(0.0f, 0.0f, 0.0f));
	FMinionAilmentsFighter Holding(World, FVector(0.0f, 10.0f * M, 0.0f));
	FMinionAilmentsFighter PlainsTarget(World, FVector(2.0f * M, 0.0f, 0.0f));
	FMinionAilmentsFighter HoldingsTarget(World, FVector(2.0f * M, 10.0f * M, 0.0f));
	HoldFlats(Holding.AbilitySystem, {{TEXT("minion_poison_chance"), 100.0f}});
	if (!TestTrue(TEXT("set-up: the Poison tag"), PoisonTag().IsValid()))
	{
		return false;
	}

	ACataclysmMinion* PlainImp = SummonImp(*this, Plain.Actor);
	ACataclysmMinion* HoldingImp = SummonImp(*this, Holding.Actor);
	if (!PlainImp || !HoldingImp)
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		if (IsValid(PlainImp)) { PlainImp->Destroy(); }
		if (IsValid(HoldingImp)) { HoldingImp->Destroy(); }
	};

	PlainImp->AttackTarget(PlainsTarget.Actor);
	HoldingImp->AttackTarget(HoldingsTarget.Actor);
	const float PlainTook = HealthPool - PlainsTarget.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
	const float HoldingTook = HealthPool - HoldingsTarget.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
	const FActiveGameplayEffect* Laid = RunningOn(HoldingsTarget.Actor, PoisonTag());
	AddInfo(FString::Printf(TEXT("MINION POISON: blows took %.3f and %.3f; poisoned: %d (no stat), %d (100)"), PlainTook,
							HoldingTook, RunningOn(PlainsTarget.Actor, PoisonTag()) != nullptr, Laid != nullptr));

	TestTrue(TEXT("PREMISE: BOTH IMPS' BLOWS LANDED"), PlainTook > 0.0f && HoldingTook > 0.0f);
	TestNull(TEXT("CONTROL: AN IMP WHOSE SUMMONER HOLDS NO MINION CHANCE LAYS NO POISON"),
			 RunningOn(PlainsTarget.Actor, PoisonTag()));
	TestNotNull(TEXT("AN IMP WHOSE SUMMONER HOLDS minion_poison_chance 100 POISONS WHAT IT STRIKES"), Laid);
	if (Laid)
	{
		TestTrue(TEXT("AND THE IMP LAID IT, NOT ITS SUMMONER"),
				 Laid->Spec.GetContext().GetInstigator() == HoldingImp
					 || Laid->Spec.GetContext().GetEffectCauser() == HoldingImp);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAilmentsOwnChanceTest,
	"Cataclysm.MinionAilments.ASummonersOwnChanceDoesNotReachItsMinionsBlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A summoner holding the player's own `poison_chance` 100, as the Of The Viper gem gives it, and no minion stat: its
 * imp's blow lays no poison. The premise shows the summoner really holds the chance for its own blows.
 */
bool FCataclysmMinionAilmentsOwnChanceTest::RunTest(const FString&)
{
	using namespace CataclysmMinionAilmentChanceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FMinionAilmentsFighter Summoner(World, FVector::ZeroVector);
	FMinionAilmentsFighter Target(World, FVector(2.0f * M, 0.0f, 0.0f));
	Summoner.AbilitySystem->SetNumericAttributeBase(Combat::GetPoisonChanceAttribute(), 100.0f);
	HoldFlats(Summoner.AbilitySystem, {{TEXT("poison_chance"), 100.0f}});
	const float OwnChance =
		UCataclysmAilments::ChancesFor(Summoner.AbilitySystem, FGameplayTagContainer())
			.FindRef(FName(TEXT("Cataclysm.AilmentChance.Poison")));
	TestTrue(TEXT("PREMISE: THE SUMMONER'S OWN BLOWS WOULD CARRY A POISON CHANCE OF 100"), OwnChance >= 100.0f);

	ACataclysmMinion* Imp = SummonImp(*this, Summoner.Actor);
	if (!Imp)
	{
		return false;
	}
	ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
	Imp->AttackTarget(Target.Actor);

	TestTrue(TEXT("PREMISE: THE IMP'S BLOW LANDED"),
			 Target.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute()) < HealthPool);
	TestNull(TEXT("THE SUMMONER'S OWN POISON CHANCE DOES NOT REACH ITS IMP'S BLOW"), RunningOn(Target.Actor, PoisonTag()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAilmentsOwnChanceUnderConduitTest,
	"Cataclysm.MinionAilments.UnderConduitASummonersOwnChanceRidesItsMinionsBlowPricedAsTheSummoners",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The twin of the test above, with Conduit: ruled by the coordinating session 2026-12-20 under the project owner's
 * rulings that day ("ailment chance counts as on-hit"). A summoner holding the player's own `poison_chance` 100 and no
 * minion stat: its imp's blow lays a poison, IN THE SUMMONER'S NAME (the instigator), dealt by the imp (the source
 * object), so it is priced from the summoner's damage over time stats as the summoner's own poison is.
 */
bool FCataclysmMinionAilmentsOwnChanceUnderConduitTest::RunTest(const FString&)
{
	using namespace CataclysmMinionAilmentChanceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FMinionAilmentsFighter Summoner(World, FVector::ZeroVector);
	FMinionAilmentsFighter Target(World, FVector(2.0f * M, 0.0f, 0.0f));
	Summoner.AbilitySystem->SetNumericAttributeBase(Combat::GetPoisonChanceAttribute(), 100.0f);
	HoldFlats(Summoner.AbilitySystem, {{TEXT("poison_chance"), 100.0f}, {TEXT("minion_hits_count_as_yours"), 1.0f}});

	ACataclysmMinion* Imp = SummonImp(*this, Summoner.Actor);
	if (!Imp)
	{
		return false;
	}
	ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
	TestTrue(TEXT("PREMISE: THE IMP'S BLOWS COUNT AS ITS SUMMONER'S"), ACataclysmMinion::HitsCountAsTheSummoners(Imp));
	Imp->AttackTarget(Target.Actor);

	TestTrue(TEXT("PREMISE: THE IMP'S BLOW LANDED"),
			 Target.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute()) < HealthPool);
	const FActiveGameplayEffect* Laid = RunningOn(Target.Actor, PoisonTag());
	TestNotNull(TEXT("UNDER CONDUIT THE SUMMONER'S OWN POISON CHANCE RIDES ITS IMP'S BLOW"), Laid);
	if (Laid)
	{
		TestTrue(TEXT("LAID IN THE SUMMONER'S NAME, SO PRICED AS THE SUMMONER'S"),
				 Laid->Spec.GetContext().GetInstigator() == Summoner.Actor);
		TestTrue(TEXT("AND DEALT BY THE IMP"), Laid->Spec.GetContext().GetSourceObject() == Imp);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAilmentsShieldTest,
	"Cataclysm.MinionAilments.AMinionsBleedNeedsHealthReachedAndItsPoisonDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A summoner holding `minion_bleed_chance` and `minion_poison_chance` 100. On a target whose 100,000 energy shield took
 * the whole blow, the imp's poison lands and its bleed does not: "bleed should be the only ailment that doesn't apply
 * against energy shield" (the owner, 2026-11-26). On a target with no shield both land.
 */
bool FCataclysmMinionAilmentsShieldTest::RunTest(const FString&)
{
	using namespace CataclysmMinionAilmentChanceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FMinionAilmentsFighter Summoner(World, FVector::ZeroVector);
	FMinionAilmentsFighter Bare(World, FVector(2.0f * M, 0.0f, 0.0f));
	FMinionAilmentsFighter Shielded(World, FVector(2.0f * M, 3.0f * M, 0.0f));
	Shielded.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxEnergyShieldAttribute(), 100'000.0f);
	Shielded.AbilitySystem->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 100'000.0f);
	HoldFlats(Summoner.AbilitySystem,
			  {{TEXT("minion_bleed_chance"), 100.0f}, {TEXT("minion_poison_chance"), 100.0f}});
	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	if (!TestTrue(TEXT("set-up: the Bleed and Poison tags"), Bleed.IsValid() && PoisonTag().IsValid()))
	{
		return false;
	}

	ACataclysmMinion* Imp = SummonImp(*this, Summoner.Actor);
	if (!Imp)
	{
		return false;
	}
	ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
	Imp->AttackTarget(Bare.Actor);
	Imp->AttackTarget(Shielded.Actor);

	const float ShieldTaken =
		100'000.0f - Shielded.AbilitySystem->GetNumericAttribute(Vital::GetEnergyShieldAttribute());
	const float HealthTaken = HealthPool - Shielded.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
	AddInfo(FString::Printf(TEXT("MINION BLEED THROUGH A SHIELD: the shield took %.3f and health %.3f; bare bleeding %d "
								 "poisoned %d; shielded bleeding %d poisoned %d"),
							ShieldTaken, HealthTaken, RunningOn(Bare.Actor, Bleed) != nullptr,
							RunningOn(Bare.Actor, PoisonTag()) != nullptr, RunningOn(Shielded.Actor, Bleed) != nullptr,
							RunningOn(Shielded.Actor, PoisonTag()) != nullptr));

	TestNotNull(TEXT("CONTROL: THE TARGET WITH NO SHIELD BLEEDS"), RunningOn(Bare.Actor, Bleed));
	TestNotNull(TEXT("CONTROL: AND IS POISONED"), RunningOn(Bare.Actor, PoisonTag()));
	TestTrue(TEXT("PREMISE: THE SHIELD TOOK THE BLOW AND HEALTH LOST NOTHING"),
			 ShieldTaken > 0.0f && FMath::IsNearlyZero(HealthTaken, 1.0e-3f));
	TestNull(TEXT("A BLOW THE SHIELD TOOK WHOLE LAYS NO BLEED"), RunningOn(Shielded.Actor, Bleed));
	TestNotNull(TEXT("AND IT STILL POISONS, SO THE REFUSAL IS THE BLEED'S RULE AND NOT A MISSED BLOW"),
				RunningOn(Shielded.Actor, PoisonTag()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAilmentsPricingTest,
	"Cataclysm.MinionAilments.AMinionsChanceAboveAHundredLaysALargerAilmentPricedAsItsImpsBurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The poison an imp lays, as a figure a tick, for four summoners and targets:
 * - `minion_poison_chance` 100: the Poison row's own flat figure, magnitude one;
 * - 250: two and a half times it, as a player's chance past 100 becomes magnitude;
 * - 100, the summoner also holding 100% increased `dot_damage`: unchanged, because neither side's damage over time stats
 *   reach a minion's ailment (priced as the imp's burn, ruled 2026-12-06);
 * - 100, struck on a creature by an imp whose summoning skill's level factor is 2: twice the figure, as the imp's burn
 *   takes that factor on a creature.
 */
bool FCataclysmMinionAilmentsPricingTest::RunTest(const FString&)
{
	using namespace CataclysmMinionAilmentChanceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmStatusEffectNumbers Row = UCataclysmSkillEffects::NumbersForEffectTag(PoisonTag());
	if (!TestTrue(TEXT("set-up: the Poison row states a flat figure a tick"), Row.bUsable && Row.FlatDamagePerTick > 0.0f))
	{
		return false;
	}

	FMinionAilmentsFighter AtHundred(World, FVector(0.0f, 0.0f, 0.0f));
	FMinionAilmentsFighter AtTwoFifty(World, FVector(0.0f, 10.0f * M, 0.0f));
	FMinionAilmentsFighter WithDotDamage(World, FVector(0.0f, 20.0f * M, 0.0f));
	FMinionAilmentsFighter OfACreature(World, FVector(0.0f, 30.0f * M, 0.0f));
	HoldFlats(AtHundred.AbilitySystem, {{TEXT("minion_poison_chance"), 100.0f}});
	HoldFlats(AtTwoFifty.AbilitySystem, {{TEXT("minion_poison_chance"), 250.0f}});
	HoldFlats(OfACreature.AbilitySystem, {{TEXT("minion_poison_chance"), 100.0f}});
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatModifier Chance;
		Chance.Bucket = ECataclysmStatBucket::Flat;
		Chance.Source = ECataclysmModifierSource::Enchantment;
		Chance.Value = 100.0f;
		Inputs.FindOrAdd(FName(TEXT("minion_poison_chance"))).Modifiers.Add(Chance);
		FCataclysmStatModifier MoreDot;
		MoreDot.Bucket = ECataclysmStatBucket::Increased;
		MoreDot.Source = ECataclysmModifierSource::Enchantment;
		MoreDot.Value = 100.0f;
		// WITH THE CLASS LINE'S BASE OF 100, as a character's `dot_damage` line carries (`AsMultiplierForSkill` divides
		// by 100), so the line reads 200: twice. With a base of nought it would read nought, and a pricing that wrongly
		// read it would refuse the poison rather than double it.
		FCataclysmStatInputs& DotLine = Inputs.FindOrAdd(FName(TEXT("dot_damage")));
		DotLine.Base = 100.0f;
		DotLine.Modifiers.Add(MoreDot);
		WithDotDamage.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	}

	FMinionAilmentsFighter TargetAtHundred(World, FVector(2.0f * M, 0.0f, 0.0f));
	FMinionAilmentsFighter TargetAtTwoFifty(World, FVector(2.0f * M, 10.0f * M, 0.0f));
	FMinionAilmentsFighter TargetWithDotDamage(World, FVector(2.0f * M, 20.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Creature = World->SpawnActor<ACataclysmEnemyCharacter>(
		FVector(2.0f * M, 30.0f * M, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a creature"), Creature))
	{
		return false;
	}
	ON_SCOPE_EXIT { if (IsValid(Creature)) { Creature->Destroy(); } };
	if (UAbilitySystemComponent* CreatureSystem = Creature->GetAbilitySystemComponent())
	{
		CreatureSystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), HealthPool);
		CreatureSystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), HealthPool);
	}

	const float TickAtHundred = PoisonTickFromOneBlow(AtHundred.Actor, TargetAtHundred.Actor);
	const float TickAtTwoFifty = PoisonTickFromOneBlow(AtTwoFifty.Actor, TargetAtTwoFifty.Actor);
	const float TickWithDotDamage = PoisonTickFromOneBlow(WithDotDamage.Actor, TargetWithDotDamage.Actor);
	const float TickOnACreature =
		PoisonTickFromOneBlow(OfACreature.Actor, Creature, /*LevelFactorOnCreatures=*/2.0f);
	AddInfo(FString::Printf(TEXT("MINION POISON A TICK: row %.4f; chance 100 %.4f; 250 %.4f; 100 with dot_damage %.4f; "
								 "on a creature at level factor 2 %.4f"),
							Row.FlatDamagePerTick, TickAtHundred, TickAtTwoFifty, TickWithDotDamage, TickOnACreature));

	TestTrue(TEXT("SET-UP: EVERY BLOW LAID A POISON WITH A FIGURE"),
			 TickAtHundred > 0.0f && TickAtTwoFifty > 0.0f && TickWithDotDamage > 0.0f && TickOnACreature > 0.0f);
	TestEqual(TEXT("AT A CHANCE OF 250 THE POISON IS TWO AND A HALF TIMES THE ONE AT 100"), TickAtTwoFifty,
			  TickAtHundred * 2.5f, 1.0e-3f);
	TestEqual(TEXT("THE SUMMONER'S 100% INCREASED dot_damage DOES NOT REACH ITS MINION'S POISON"), TickWithDotDamage,
			  TickAtHundred, 1.0e-3f);
	TestEqual(TEXT("ON A CREATURE, AN IMP WHOSE SKILL'S LEVEL FACTOR IS 2 LAYS TWICE THE POISON"), TickOnACreature,
			  TickAtHundred * 2.0f, 1.0e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAilmentsTagsTest,
	"Cataclysm.MinionAilments.AMinionsChanceIsAskedWithTheMinionsOwnTags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `minion_poison_chance` 100 scoped to `Minion.Machine` does not reach an imp, which carries `Minion.Creature`; the same
 * figure scoped to `Minion.Creature` does. So a row can name which minions its chance reaches.
 */
bool FCataclysmMinionAilmentsTagsTest::RunTest(const FString&)
{
	using namespace CataclysmMinionAilmentChanceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FMinionAilmentsFighter ForMachines(World, FVector(0.0f, 0.0f, 0.0f));
	FMinionAilmentsFighter ForCreatures(World, FVector(0.0f, 10.0f * M, 0.0f));
	FMinionAilmentsFighter MachinesTarget(World, FVector(2.0f * M, 0.0f, 0.0f));
	FMinionAilmentsFighter CreaturesTarget(World, FVector(2.0f * M, 10.0f * M, 0.0f));
	HoldFlats(ForMachines.AbilitySystem, {{TEXT("minion_poison_chance"), 100.0f}}, TEXT("Minion.Machine"));
	HoldFlats(ForCreatures.AbilitySystem, {{TEXT("minion_poison_chance"), 100.0f}}, TEXT("Minion.Creature"));

	ACataclysmMinion* MachinesImp = SummonImp(*this, ForMachines.Actor);
	ACataclysmMinion* CreaturesImp = SummonImp(*this, ForCreatures.Actor);
	if (!MachinesImp || !CreaturesImp)
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		if (IsValid(MachinesImp)) { MachinesImp->Destroy(); }
		if (IsValid(CreaturesImp)) { CreaturesImp->Destroy(); }
	};
	TestTrue(TEXT("set-up: the imp carries Minion.Creature and not Minion.Machine"),
			 CreaturesImp->TypeTags.HasTagExact(FGameplayTag::RequestGameplayTag(FName(TEXT("Minion.Creature"))))
				 && !CreaturesImp->TypeTags.HasTagExact(FGameplayTag::RequestGameplayTag(FName(TEXT("Minion.Machine")))));

	MachinesImp->AttackTarget(MachinesTarget.Actor);
	CreaturesImp->AttackTarget(CreaturesTarget.Actor);
	TestNull(TEXT("A CHANCE FOR MINION.MACHINE DOES NOT REACH AN IMP"), RunningOn(MachinesTarget.Actor, PoisonTag()));
	TestNotNull(TEXT("A CHANCE FOR MINION.CREATURE DOES"), RunningOn(CreaturesTarget.Actor, PoisonTag()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAilmentsMachineTest,
	"Cataclysm.MinionAilments.AMachinesBlowLaysTheAilmentAMachineScopedChanceGivesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A machine's blow rolls its summoner's minion chances as any minion's does, because a summoner's `minion_damage`
 * reaches a machine's blow the same way (`UCataclysmCommand::SummonerMultiplierAgainst` in
 * `ACataclysmMinion::AttackTarget`, asked with the machine's tags, with no machine excluded). Ruled by the coordinating
 * session on 2026-12-06. A ballista whose summoner holds `minion_poison_chance` 100 scoped to `Minion.Machine` poisons
 * what it strikes, laid by the ballista; a ballista whose summoner holds none lays nothing.
 */
bool FCataclysmMinionAilmentsMachineTest::RunTest(const FString&)
{
	using namespace CataclysmMinionAilmentChanceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FMinionAilmentsFighter Plain(World, FVector(0.0f, 0.0f, 0.0f));
	FMinionAilmentsFighter Holding(World, FVector(0.0f, 10.0f * M, 0.0f));
	FMinionAilmentsFighter PlainsTarget(World, FVector(2.0f * M, 0.0f, 0.0f));
	FMinionAilmentsFighter HoldingsTarget(World, FVector(2.0f * M, 10.0f * M, 0.0f));
	HoldFlats(Holding.AbilitySystem, {{TEXT("minion_poison_chance"), 100.0f}}, TEXT("Minion.Machine"));

	const auto MakeBallista = [](AActor* Summoner)
	{
		return ACataclysmMinion::Spawn(Summoner, Summoner->GetActorLocation() + FVector(1.0f * M, 0.0f, 0.0f),
									   /*Lifetime=*/20.0f, /*bBurns=*/false, TEXT("Ballista"));
	};
	ACataclysmMinion* PlainBallista = MakeBallista(Plain.Actor);
	ACataclysmMinion* HoldingBallista = MakeBallista(Holding.Actor);
	if (!TestNotNull(TEXT("set-up: a ballista with no chance. If missing, DT_MinionTypes may be older than "
						  "game/Data/MinionTypes.csv"), PlainBallista)
		|| !TestNotNull(TEXT("set-up: a ballista with the chance"), HoldingBallista))
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		if (IsValid(PlainBallista)) { PlainBallista->Destroy(); }
		if (IsValid(HoldingBallista)) { HoldingBallista->Destroy(); }
	};
	TestTrue(TEXT("set-up: the ballista is a machine and carries Minion.Machine"),
			 HoldingBallista->IsDeployable()
				 && HoldingBallista->TypeTags.HasTagExact(
					 FGameplayTag::RequestGameplayTag(FName(TEXT("Minion.Machine")))));

	PlainBallista->AttackTarget(PlainsTarget.Actor);
	HoldingBallista->AttackTarget(HoldingsTarget.Actor);
	const float PlainTook = HealthPool - PlainsTarget.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
	const float HoldingTook = HealthPool - HoldingsTarget.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
	const FActiveGameplayEffect* Laid = RunningOn(HoldingsTarget.Actor, PoisonTag());
	AddInfo(FString::Printf(TEXT("MACHINE POISON: blows took %.3f and %.3f; poisoned: %d (no stat), %d (100)"),
							PlainTook, HoldingTook, RunningOn(PlainsTarget.Actor, PoisonTag()) != nullptr,
							Laid != nullptr));

	TestTrue(TEXT("PREMISE: BOTH BALLISTAS' BLOWS LANDED"), PlainTook > 0.0f && HoldingTook > 0.0f);
	TestNull(TEXT("CONTROL: A BALLISTA WHOSE SUMMONER HOLDS NO MINION CHANCE LAYS NO POISON"),
			 RunningOn(PlainsTarget.Actor, PoisonTag()));
	TestNotNull(TEXT("A BALLISTA WHOSE SUMMONER HOLDS minion_poison_chance 100 FOR MINION.MACHINE POISONS WHAT IT "
					 "STRIKES"), Laid);
	if (Laid)
	{
		TestTrue(TEXT("AND THE BALLISTA LAID IT, NOT ITS SUMMONER"),
				 Laid->Spec.GetContext().GetInstigator() == HoldingBallista
					 || Laid->Spec.GetContext().GetEffectCauser() == HoldingBallista);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
