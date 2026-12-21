// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Tests/CataclysmTestWorld.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"

/**
 * The Shadow's kill strikes, Lethal Dose, and the Necromancer's Interpose and Guard the Master (the Death trees' slice
 * C6e, 2026-11-25, as ruled): Blade Echo and Thousand Cuts strike the strongest enemy within 10 metres, and Thousand
 * Cuts moves beside it first (Q6); since the Shadow tree's slice S5 (2026-12-20) neither prefers the wearer's mark,
 * Blade Echo is certain to Bleed a marked enemy and Thousand Cuts strikes only a marked one; a critical strike's Poison
 * or Bleed takes half the critical strike multiplier's increases (Q8); a hit is taken by the nearest minion within 3
 * metres on a roll (Q9); minions turn on the last enemy that hit their commander and deal more to it.
 */

namespace CataclysmShadowStrikesTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	constexpr float M = 100.0f;

	/** A character on the player's side at `Where`, with 100 attack damage and no critical strikes. */
	ACataclysmEnemyCharacter* WearerAt(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			Made->SetAttackDamage(100.0f);
			Made->SetHealth(10'000.0f);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
			}
		}
		return Made;
	}

	/** A creature on the monsters' side at `Where` with `Health`. */
	ACataclysmEnemyCharacter* CreatureAt(UWorld* World, const FVector& Where, float Health = 1000.0f,
										 float AttackDamage = 0.0f)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(Health);
			Made->SetAttackDamage(AttackDamage);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
			}
		}
		return Made;
	}

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	float HealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** A kill action of 100% weapon damage: Blade Echo's, or Thousand Cuts' with `bDash`. */
	FCataclysmPoolAction KillStrike(bool bDash)
	{
		FCataclysmPoolAction Action;
		Action.Event = FName(TEXT("kill"));
		Action.Pool = FName(bDash ? UCataclysmAbilitySystemComponent::DashToStrongestStrikeIfMarkedAction
								  : UCataclysmAbilitySystemComponent::StrikeStrongestNearAction);
		Action.Percent = 100.0f;
		Action.bStrikeStrongestNear = !bDash;
		Action.bDashToStrongestStrikeIfMarked = bDash;
		Action.TriggerKey = FName(TEXT("Passive_kill_strike:kill"));
		return Action;
	}

	/** One line per stat, each holding its rows. */
	void Lines(UCataclysmAbilitySystemComponent* System,
			   const TArray<TPair<const TCHAR*, FCataclysmStatModifier>>& Rows, float Base = 0.0f)
	{
		TMap<FName, FCataclysmStatInputs> Made;
		for (const TPair<const TCHAR*, FCataclysmStatModifier>& Row : Rows)
		{
			FCataclysmStatInputs& Line = Made.FindOrAdd(FName(Row.Key));
			Line.Base = Base;
			Line.Modifiers.Add(Row.Value);
		}
		System->SetStatInputs(MoveTemp(Made));
	}

	FCataclysmStatModifier Row(ECataclysmStatBucket Bucket, float Value,
							   ECataclysmStatCondition Condition = ECataclysmStatCondition::Always)
	{
		FCataclysmStatModifier Made;
		Made.Bucket = Bucket;
		Made.Source = ECataclysmModifierSource::PassiveKeystone;
		Made.Value = Value;
		Made.Condition = Condition;
		return Made;
	}

	/** Pins a console variable for the test and restores it after. */
	struct FPinned
	{
		FPinned(const TCHAR* Name, float Value)
			: Variable(IConsoleManager::Get().FindConsoleVariable(Name))
		{
			if (Variable)
			{
				Was = Variable->GetFloat();
				Variable->Set(Value, ECVF_SetByConsole);
			}
		}
		~FPinned()
		{
			if (Variable)
			{
				Variable->Set(Was, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
		float Was = -1.0f;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShadowStrikesBladeEchoTest,
	"Cataclysm.ShadowStrikes.BladeEchoStrikesTheStrongestWithinTenMetresAndBleedsItIfMarked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Blade Echo's action by hand on a kill, as the owner edited it (the Shadow tree's slice S5, 2026-12-20): "Each kill
 * throws a spectral blade at the strongest enemy within 10 metres for 100% weapon damage. If they are also Deathmarked
 * it has 100% chance to bleed." A weak creature 3 metres away is marked while it is the only one in reach, then a
 * stronger one arrives 8 metres away; the mark is sticky, and a kill strikes the stronger, unmarked one, which does not
 * bleed: the wearer has no chance to Bleed of its own. Then the mark is moved to the stronger one, and the next kill
 * strikes it and leaves a Bleed of the wearer's on it. A stronger one at 20 metres is beyond the reach throughout.
 */
bool FCataclysmShadowStrikesBladeEchoTest::RunTest(const FString&)
{
	using namespace CataclysmShadowStrikesTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmEnemyCharacter* Wearer = WearerAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Weak = CreatureAt(World, FVector(3.0f * M, 0, 0), 1000.0f);
	ACataclysmEnemyCharacter* Far = CreatureAt(World, FVector(-20.0f * M, 0, 0), 9000.0f);
	UCataclysmAbilitySystemComponent* System = SystemOf(Wearer);
	if (!TestNotNull(TEXT("set-up: a wearer and two creatures"), Weak && Far ? System : nullptr))
	{
		return false;
	}
	System->SetPoolActions({KillStrike(/*bDash=*/false)});
	Lines(System, {{UCataclysmAbilitySystemComponent::ShadowMarksStat, Row(ECataclysmStatBucket::Flat, 1.0f)}});
	System->MaintainShadowMarks();
	const bool bWeakMarked = System->HoldsShadowMarkOn(Weak);
	ACataclysmEnemyCharacter* Strong = CreatureAt(World, FVector(0, 8.0f * M, 0), 5000.0f);
	if (!TestNotNull(TEXT("set-up: a stronger creature arrives"), Strong))
	{
		return false;
	}
	System->MaintainShadowMarks();
	const bool bStrongUnmarked = !System->HoldsShadowMarkOn(Strong);

	float WeakWas = HealthOf(Weak), StrongWas = HealthOf(Strong);
	const float FarWas = HealthOf(Far);
	System->ActOnEvent(FName(TEXT("kill")), nullptr, 0.0f, /*bLanded=*/true, nullptr);
	const float MarkedWeakLost = WeakWas - HealthOf(Weak);
	const float UnmarkedStrongLost = StrongWas - HealthOf(Strong);
	const float UnmarkedStrongBleed = UCataclysmDebuffs::BleedLeftLaidBy(Strong, Wearer);

	// THE MARK MOVED TO THE STRONGER: lifted, then laid again on the strongest within 15 metres.
	Lines(System, {});
	System->MaintainShadowMarks();
	Lines(System, {{UCataclysmAbilitySystemComponent::ShadowMarksStat, Row(ECataclysmStatBucket::Flat, 1.0f)}});
	System->MaintainShadowMarks();
	const bool bStrongMarked = System->HoldsShadowMarkOn(Strong);
	WeakWas = HealthOf(Weak);
	StrongWas = HealthOf(Strong);
	System->ActOnEvent(FName(TEXT("kill")), nullptr, 0.0f, /*bLanded=*/true, nullptr);
	const float MarkedStrongLost = StrongWas - HealthOf(Strong);
	const float MarkedStrongBleed = UCataclysmDebuffs::BleedLeftLaidBy(Strong, Wearer);
	const float WeakLostSecond = WeakWas - HealthOf(Weak);

	AddInfo(FString::Printf(TEXT("BLADE ECHO: with the mark on the weak, it lost %.1f and the unmarked strong "
								 "%.1f, bleeding %.1f; with the mark on the strong, it lost %.1f, bleeding %.1f, "
								 "and the weak %.1f; the far lost %.1f in all"),
							MarkedWeakLost, UnmarkedStrongLost, UnmarkedStrongBleed, MarkedStrongLost,
							MarkedStrongBleed, WeakLostSecond, FarWas - HealthOf(Far)));
	TestTrue(TEXT("set-up: the weak creature was marked while it was the only one in reach"), bWeakMarked);
	TestTrue(TEXT("set-up: and the stronger one was not marked when it arrived"), bStrongUnmarked);
	TestTrue(TEXT("the strongest within 10 metres is struck, marked or not"), UnmarkedStrongLost > 0.0f);
	TestEqual(TEXT("CONTROL: and the marked weaker one is not"), MarkedWeakLost, 0.0f, 0.001f);
	TestEqual(TEXT("CONTROL: an unmarked one struck does not bleed"), UnmarkedStrongBleed, 0.0f, 0.001f);
	TestTrue(TEXT("set-up: the mark moved to the stronger one"), bStrongMarked);
	TestTrue(TEXT("a marked one is struck"), MarkedStrongLost > 0.0f);
	TestTrue(TEXT("**and bleeds**"), MarkedStrongBleed > 0.0f);
	TestEqual(TEXT("CONTROL: the weaker one is not struck either time"), WeakLostSecond, 0.0f, 0.001f);
	TestEqual(TEXT("CONTROL: a stronger one at 20 metres is beyond the reach"), FarWas - HealthOf(Far), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShadowStrikesThousandCutsTest,
	"Cataclysm.ShadowStrikes.ThousandCutsMovesBesideTheStrongestAndStrikesItOnlyIfMarked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Thousand Cuts' action by hand on a kill, as the owner edited it (the Shadow tree's slice S5, 2026-12-20): "Each kill
 * moves you straight to the strongest enemy within 10 metres and strikes it if they are Deathmarked". Twice, in a fresh
 * world each time: the wearer is moved from the origin to stand beside a creature 7 metres away, its capsule touching
 * and not inside the creature's, both times. With the wearer's mark on the creature it is struck; with no mark it is
 * not.
 */
bool FCataclysmShadowStrikesThousandCutsTest::RunTest(const FString&)
{
	using namespace CataclysmShadowStrikesTest;

	float Lost[2] = {0.0f, 0.0f};
	float MovedTo[2] = {0.0f, 0.0f};
	bool bBeside[2] = {false, false};
	bool bMarked[2] = {false, false};
	for (int32 WithMark = 0; WithMark < 2; ++WithMark)
	{
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Wearer = WearerAt(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Target = CreatureAt(World, FVector(7.0f * M, 0, 0), 5000.0f);
		UCataclysmAbilitySystemComponent* System = SystemOf(Wearer);
		if (!TestNotNull(TEXT("set-up: a wearer and a creature"), Target ? System : nullptr))
		{
			return false;
		}
		System->SetPoolActions({KillStrike(/*bDash=*/true)});
		if (WithMark)
		{
			Lines(System, {{UCataclysmAbilitySystemComponent::ShadowMarksStat, Row(ECataclysmStatBucket::Flat, 1.0f)}});
			System->MaintainShadowMarks();
		}
		bMarked[WithMark] = System->HoldsShadowMarkOn(Target);
		const float Was = HealthOf(Target);
		System->ActOnEvent(FName(TEXT("kill")), nullptr, 0.0f, /*bLanded=*/true, nullptr);
		const float Apart = FVector::Dist2D(Wearer->GetActorLocation(), Target->GetActorLocation());
		const float Touching = Wearer->GetCapsuleComponent()->GetScaledCapsuleRadius()
			+ Target->GetCapsuleComponent()->GetScaledCapsuleRadius();
		Lost[WithMark] = Was - HealthOf(Target);
		MovedTo[WithMark] = Wearer->GetActorLocation().X;
		bBeside[WithMark] = Apart >= Touching - 0.5f && Apart <= Touching + 10.5f;
	}

	AddInfo(FString::Printf(TEXT("THOUSAND CUTS: unmarked, the wearer moved to %.0f cm and the creature lost %.1f; "
								 "marked, %.0f cm and %.1f"),
							MovedTo[0], Lost[0], MovedTo[1], Lost[1]));
	TestFalse(TEXT("set-up: the first creature is not marked"), bMarked[0]);
	TestTrue(TEXT("set-up: the second is"), bMarked[1]);
	TestTrue(TEXT("the wearer is moved toward an unmarked creature"), MovedTo[0] > 5.0f * M);
	TestTrue(TEXT("and stands beside it, outside it and within one 10 cm step"), bBeside[0]);
	TestEqual(TEXT("**and does not strike it**"), Lost[0], 0.0f, 0.001f);
	TestTrue(TEXT("the wearer is moved toward a marked creature"), MovedTo[1] > 5.0f * M);
	TestTrue(TEXT("and stands beside it"), bBeside[1]);
	TestTrue(TEXT("**and strikes it**"), Lost[1] > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShadowStrikesLethalDoseTest,
	"Cataclysm.ShadowStrikes.LethalDoseAddsItsShareToTheDamageOverTimeIncreases",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Lethal Dose's addition, as ruled (Q8), into the increased bucket: with `dot_damage` at 100% increased, a Poison
 * priced while 50 points are lent is 2.5 / 2 of the same Poison priced with none, 1.25 and not 1.5, because the share
 * sums with the increases rather than multiplying them.
 */
bool FCataclysmShadowStrikesLethalDoseTest::RunTest(const FString&)
{
	using namespace CataclysmShadowStrikesTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmEnemyCharacter* Wearer = WearerAt(World, FVector::ZeroVector);
	UCataclysmAbilitySystemComponent* System = SystemOf(Wearer);
	if (!TestNotNull(TEXT("set-up: a wearer"), System))
	{
		return false;
	}
	System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetDotFrequencyAttribute(), 100.0f);
	System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetDotDamageAttribute(), 100.0f);
	System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetDotDurationAttribute(), 100.0f);
	Lines(System, {{TEXT("dot_damage"), Row(ECataclysmStatBucket::Increased, 100.0f)}}, /*Base=*/100.0f);
	const FGameplayTagContainer Tags;
	const float Plain = UCataclysmSkillEffects::DamageOverTimeNumbers(System, 10.0f, 4.0f, Tags).DamagePerTick;
	float Lent = 0.0f;
	{
		TGuardValue<float> Lends(System->AilmentIncreasePercentLentByCritical, 50.0f);
		Lent = UCataclysmSkillEffects::DamageOverTimeNumbers(System, 10.0f, 4.0f, Tags).DamagePerTick;
	}

	AddInfo(FString::Printf(TEXT("LETHAL DOSE: %.4f a tick plain, %.4f with 50 points lent"), Plain, Lent));
	if (!TestTrue(TEXT("set-up: the Poison is priced"), Plain > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the share sums with the increases: (1 + 1 + 0.5) / (1 + 1)"), Lent / Plain, 1.25f, 0.001f);
	TestEqual(TEXT("and nothing is lent afterwards"), System->AilmentIncreasePercentLentByCritical, 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShadowStrikesInterposeTest,
	"Cataclysm.ShadowStrikes.InterposeHandsAHitToTheNearestMinionWithinThreeMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Interpose's row by hand at 100%, its roll pinned. A creature's blow on the defender is taken by its Imp 2 metres
 * away: the defender loses nothing and the Imp loses health. CONTROL: with no row, the defender loses health.
 */
bool FCataclysmShadowStrikesInterposeTest::RunTest(const FString&)
{
	using namespace CataclysmShadowStrikesTest;

	FPinned Roll(TEXT("Cataclysm.InterposeRoll"), 0.0f);
	float DefenderLost[2] = {0.0f, 0.0f};
	float ImpLost[2] = {0.0f, 0.0f};
	for (int32 WithRow = 0; WithRow < 2; ++WithRow)
	{
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Defender = WearerAt(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Attacker = CreatureAt(World, FVector(3.0f * M, 0, 0), 1000.0f, /*AttackDamage=*/100.0f);
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Defender, FVector(0, 2.0f * M, 0), /*Lifetime=*/60.0f,
													   /*bBurns=*/false, TEXT("Imp"));
		UCataclysmAbilitySystemComponent* System = SystemOf(Defender);
		UAbilitySystemComponent* ImpSystem = UCataclysmTargeting::AbilitySystemOf(Imp);
		if (!TestNotNull(TEXT("set-up: a defender, an attacker and an Imp"), Attacker && ImpSystem ? System : nullptr))
		{
			return false;
		}
		ImpSystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100'000.0f);
		ImpSystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100'000.0f);
		if (WithRow)
		{
			Lines(System, {{UCataclysmAbilitySystemComponent::InterposeChanceStat, Row(ECataclysmStatBucket::Flat, 100.0f)}});
		}
		const float DefenderWas = HealthOf(Defender), ImpWas = HealthOf(Imp);
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotBeEvaded = true;
		UCataclysmSkillEffects::ApplyHit(Attacker, Defender, 100.0f, FGameplayTagContainer(), Delivery);
		DefenderLost[WithRow] = DefenderWas - HealthOf(Defender);
		ImpLost[WithRow] = ImpWas - HealthOf(Imp);
	}

	AddInfo(FString::Printf(TEXT("INTERPOSE: without the row the defender lost %.1f and the Imp %.1f; with it, %.1f and "
								 "%.1f"),
							DefenderLost[0], ImpLost[0], DefenderLost[1], ImpLost[1]));
	TestTrue(TEXT("CONTROL: with no row the defender takes the hit"), DefenderLost[0] > 0.0f);
	TestEqual(TEXT("CONTROL: and the Imp takes nothing"), ImpLost[0], 0.0f, 0.001f);
	TestEqual(TEXT("with the row the defender takes nothing"), DefenderLost[1], 0.0f, 0.001f);
	TestTrue(TEXT("and the Imp takes the hit"), ImpLost[1] > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLungeKillRowTest,
	"Cataclysm.SkillEnchantmentRows.ALungeKillMovesBesideTheStrongestWithinTenMetresAndStrikesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When your Lunge kills, you move beside the strongest enemy within 10 meters (the enemy Deathmark marked, if you have
 * Deathmark) and strike it for 100% of weapon damage", as its real row's actions, built by the walk equipping a helm
 * carrying it takes (issue #2882, PR 1). The action is Thousand Cuts' (`dash_to_strongest_and_strike`), whose mark and
 * reach the tests above prove; this proves the row carries it, at 100, and only for Lunge. A creature of 1000 health 3
 * metres away, one of 5000 at 8 metres and one of 9000 at 20, past the reach. THE CONTROL, first: a kill by another War
 * sword skill, which shares `Item.Weapon.Sword` and `Element.War` and differs in its slot, moves nobody and strikes
 * nothing. Then a Lunge kill moves the wearer beside the 5000 and strikes it, and neither of the others.
 */
bool FCataclysmLungeKillRowTest::RunTest(const FString&)
{
	using namespace CataclysmShadowStrikesTest;

	const TArray<FCataclysmWeaponSkill> War =
		UCataclysmWeaponSkills::SkillsOfDamageType(UCataclysmWeaponSkills::LoadGeneratedTable(), TEXT("War"));
	const FGameplayTag Sword = FGameplayTag::RequestGameplayTag(FName(TEXT("Item.Weapon.Sword")), false);
	const FCataclysmWeaponSkill* Lunge =
		War.FindByPredicate([](const FCataclysmWeaponSkill& Skill) { return Skill.Name == TEXT("Lunge"); });
	const FCataclysmWeaponSkill* Other = War.FindByPredicate([Sword](const FCataclysmWeaponSkill& Skill)
		{ return Skill.Name != TEXT("Lunge") && Skill.Tags.HasTagExact(Sword); });

	TMap<FName, TArray<FCataclysmStatModifier>> Totals;
	TArray<FCataclysmPoolAction> Actions;
	FCataclysmItem Helm;
	Helm.Base = FName(TEXT("Head_Helm"));
	FCataclysmRolledEnchantment Rolled;
	Rolled.Positive = FName(TEXT("Positive_When_your_Lunge_kills_you_move_beside_the_stron"));
	Rolled.Negative = FName(TEXT("Negative_Can_t_use_a_basic_attack"));
	Helm.Enchantments.Add(Rolled);
	Helm.EnchantmentCount = 1;
	UCataclysmItemModifiers::AccumulateEnchantmentsInto(
		Totals, {Helm}, UCataclysmItemModifiers::LoadEnchantmentEffectTable(),
		UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable(), &Actions);

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmEnemyCharacter* Wearer = WearerAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Weak = CreatureAt(World, FVector(3.0f * M, 0, 0), 1000.0f);
	ACataclysmEnemyCharacter* Strong = CreatureAt(World, FVector(0, 8.0f * M, 0), 5000.0f);
	ACataclysmEnemyCharacter* Far = CreatureAt(World, FVector(-20.0f * M, 0, 0), 9000.0f);
	UCataclysmAbilitySystemComponent* System = SystemOf(Wearer);
	if (!TestTrue(TEXT("set-up: Lunge and another War sword skill are real skills"), Lunge && Other)
		|| !TestNotNull(TEXT("set-up: a wearer and three creatures"), Weak && Strong && Far ? System : nullptr)
		|| !TestEqual(TEXT("set-up: the row gives one action"), Actions.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("the row's action is the move-and-strike"), Actions[0].bDashToStrongestAndStrike);
	TestEqual(TEXT("for 100% of weapon damage"), Actions[0].Percent, 100.0f, 0.001f);
	AddInfo(FString::Printf(TEXT("the control's sword skill is %s"), *Other->Name));
	System->SetPoolActions(TArray<FCataclysmPoolAction>(Actions));

	float WeakWas = HealthOf(Weak), StrongWas = HealthOf(Strong), FarWas = HealthOf(Far);
	System->ActOnEvent(FName(TEXT("kill")), &Other->Tags, 0.0f, /*bLanded=*/true, nullptr);
	TestEqual(TEXT("CONTROL: another War sword skill's kill: the wearer has not moved"),
			  FVector::Dist(Wearer->GetActorLocation(), FVector::ZeroVector), 0.0, 1.0);
	TestEqual(TEXT("CONTROL: and the 5000 is not struck"), StrongWas - HealthOf(Strong), 0.0f, 0.001f);

	System->ActOnEvent(FName(TEXT("kill")), &Lunge->Tags, 0.0f, /*bLanded=*/true, nullptr);
	const float Apart = FVector::Dist2D(Wearer->GetActorLocation(), Strong->GetActorLocation());
	const float Touching = Wearer->GetCapsuleComponent()->GetScaledCapsuleRadius()
		+ Strong->GetCapsuleComponent()->GetScaledCapsuleRadius();
	AddInfo(FString::Printf(TEXT("LUNGE: the wearer %.1f cm from the 5000's centre (radii %.1f); the 5000 lost %.1f, "
								 "the 1000 %.1f, the 9000 %.1f"),
							Apart, Touching, StrongWas - HealthOf(Strong), WeakWas - HealthOf(Weak),
							FarWas - HealthOf(Far)));
	TestTrue(TEXT("a Lunge kill: the wearer stands outside the strongest within 10 metres"), Apart >= Touching - 0.5f);
	TestTrue(TEXT("beside it, within one 10 cm step"), Apart <= Touching + 10.5f);
	TestTrue(TEXT("and strikes it"), StrongWas - HealthOf(Strong) > 0.0f);
	TestEqual(TEXT("CONTROL: and not the weaker one"), WeakWas - HealthOf(Weak), 0.0f, 0.001f);
	TestEqual(TEXT("CONTROL: nor the stronger one at 20 metres, past the reach"), FarWas - HealthOf(Far), 0.0f, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
