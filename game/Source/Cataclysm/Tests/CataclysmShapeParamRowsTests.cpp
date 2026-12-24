// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmKillFervour.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmShapeParamRows.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Interface/CataclysmSkillBar.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A skill's shape parameters as the player's rows change them. Issue #3098, Parts 1 and 4.
 *
 * PART 1. `UCataclysmShapeParamRows::ParamsFor` applies the `shape_*` stats to a skill's stamped parameters; the skill
 * rebuilds `Params` from it at the start of every use (`UCataclysmSkillTemplate::PreActivate`), and a reader deciding
 * outside a use asks `CurrentParams`. Numbers go through the pipeline on the skill's own figure, and only a figure above
 * nought; `ForcedMovement`, `Immune`, `OnDeath` and `ScalingSource` gain every word; `Mode` and `Terrain` hold one, the
 * stamped value kept when two meet.
 *
 * PART 4. A ground zone a skill left rolls that skill's ailment chances on each enemy a sweep damaged, and the pool
 * action `roll_skill_ailments` rolls the event skill's chances, the row's added, with no blow.
 *
 * THE CASTER IS A BARE ACTOR AT THE ORIGIN holding an ability system with the combat and vital sets, a Demonic weapon
 * slot and an attack damage of 100, as `Cataclysm.NoSkillDotTags.` builds one. A ROW IS A STAT INPUT WRITTEN BY HAND, as
 * an item or a passive node writes it (`SetStatInputs`), so nothing is re-granted. A USE IS `TryActivateAbility`.
 * Helper names begin with `ShapeRows`, because this module is built as a unity blob.
 */
namespace CataclysmShapeParamRowsTest
{
	constexpr float M = 100.0f;
	constexpr float ShapeRowsEnemyHealth = 1000000.0f;

	struct FShapeRowsWorld
	{
		FShapeRowsWorld() : World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()) {}
		~FShapeRowsWorld()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}
		UWorld* World = nullptr;
	};

	struct FShapeRowsCaster
	{
		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	FShapeRowsCaster ShapeRowsMakeCaster(UWorld* World)
	{
		FShapeRowsCaster Made;
		Made.Actor = World->SpawnActor<AActor>();
		if (!Made.Actor)
		{
			return Made;
		}
		Made.AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Made.Actor);
		Made.AbilitySystem->RegisterComponent();
		Made.AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Made.Actor));
		Made.AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Made.Actor));
		Made.AbilitySystem->InitAbilityActorInfo(Made.Actor, Made.Actor);

		UCataclysmWeaponSlotsComponent* Slots = NewObject<UCataclysmWeaponSlotsComponent>(Made.Actor);
		Slots->RegisterComponent();
		Slots->SetDamageType(TEXT("Demonic"));

		Made.AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		return Made;
	}

	/** A creature of the monsters' side with no armour, evasion, block, resistance or energy shield. */
	ACataclysmEnemyCharacter* ShapeRowsEnemy(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(ShapeRowsEnemyHealth);
		Made->SetArmour(0.0f);
		Made->SetAttackDamage(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), ShapeRowsEnemyHealth);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), ShapeRowsEnemyHealth);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
		return Made;
	}

	/** Gives the creature an energy shield of `Shield`, full. */
	void ShapeRowsShield(AActor* Creature, float Shield)
	{
		if (UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Creature))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), Shield);
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), Shield);
		}
	}

	FGameplayTag ShapeRowsTag(const TCHAR* Name)
	{
		return FGameplayTag::RequestGameplayTag(FName(Name), /*ErrorIfNotFound=*/false);
	}

	template <typename TSkill>
	TSkill* ShapeRowsGrant(const FShapeRowsCaster& User, ECataclysmAbilitySlot Slot, const TCHAR* Tags,
						   const TCHAR* Params, FGameplayAbilitySpecHandle& OutHandle)
	{
		OutHandle = User.AbilitySystem->GiveAbilityInSlot(TSkill::StaticClass(), Slot, /*Level=*/100, User.Actor);
		FGameplayAbilitySpec* Spec = User.AbilitySystem->FindAbilitySpecFromHandle(OutHandle);
		TSkill* Skill = Spec ? Cast<TSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill)
		{
			Skill->SkillName = TEXT("Shape Rows Test Skill");
			Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			Skill->Params = UCataclysmSkillShapes::ParseParams(Params);
		}
		return Skill;
	}

	/** One modifier of a stat, as an item or a passive node records it. */
	FCataclysmStatModifier ShapeRowsModifier(ECataclysmStatBucket Bucket, float Value, const TCHAR* RequiredTags = nullptr)
	{
		FCataclysmStatModifier Modifier;
		Modifier.Bucket = Bucket;
		Modifier.Source = ECataclysmModifierSource::PassiveKeystone;
		Modifier.Value = Value;
		if (RequiredTags)
		{
			Modifier.RequiredTags = UCataclysmSkillShapes::TagsFromCell(RequiredTags);
		}
		return Modifier;
	}

	/** One stat and its modifiers. */
	struct FShapeRowsLine
	{
		const TCHAR* Stat;
		TArray<FCataclysmStatModifier> Modifiers;
	};

	/** Writes `Lines` as the system's whole stat line, as the item and the passive tree do, with nothing re-granted. */
	void ShapeRowsSetRows(UCataclysmAbilitySystemComponent* System,
						  const TArray<FShapeRowsLine>& Lines,
						  const TMap<FName, float>& Bases = TMap<FName, float>())
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FName, float>& Base : Bases)
		{
			Inputs.FindOrAdd(Base.Key).Base = Base.Value;
		}
		for (const FShapeRowsLine& Line : Lines)
		{
			FCataclysmStatInputs& Input = Inputs.FindOrAdd(FName(Line.Stat));
			Input.Modifiers = Line.Modifiers;
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** Whether the creature carries the ailment named. */
	bool ShapeRowsCarries(const AActor* Creature, const TCHAR* Ailment)
	{
		const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamed(Ailment);
		return Kind && UCataclysmSkillEffects::HasTag(Creature, ShapeRowsTag(Kind->TagName));
	}

	/**
	 * Uses the skill, and fails naming the use when it did not run. A refused use leaves `Params` as the last use rebuilt
	 * them, which reads as a wrong number rather than as a use that never happened. Issue #3098: that is how the first
	 * Unreal run of these tests failed.
	 */
	bool ShapeRowsUse(FAutomationTestBase& Test, const FShapeRowsCaster& User, FGameplayAbilitySpecHandle Handle,
					  const TCHAR* What)
	{
		return Test.TestTrue(FString::Printf(TEXT("%s: the use ran"), What),
							 User.AbilitySystem->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false));
	}

	/**
	 * Writes into the run's log what would stand in the way of the skill's next use: whether it is still running, and
	 * whether its cooldown and its cost allow it now. Read before `ShapeRowsClearTheWay`, so the log says what refused
	 * a second use when nothing clears the way.
	 */
	void ShapeRowsSayWhatStandsInTheWay(FAutomationTestBase& Test, UCataclysmSkillTemplate* Skill,
										FGameplayAbilitySpecHandle Handle, const TCHAR* When)
	{
		const FGameplayAbilityActorInfo* Info = Skill->GetCurrentActorInfo();
		Test.AddInfo(FString::Printf(TEXT("%s: still running %s; its cooldown %s a use now; its cost %s it"), When,
									 Skill->IsActive() ? TEXT("yes") : TEXT("no"),
									 Skill->CheckCooldown(Handle, Info, /*OptionalRelevantTags=*/nullptr) ? TEXT("allows") : TEXT("refuses"),
									 Skill->CheckCost(Handle, Info, /*OptionalRelevantTags=*/nullptr) ? TEXT("allows") : TEXT("refuses")));
	}

	/**
	 * Ends the skill's use if it is still running and takes away its slot's cooldown and mana cost, so the caster's next
	 * use of it is refused by nothing these tests are about. The same caster keeps its rows: these tests are about a row
	 * gained or lost between two uses by one player.
	 */
	void ShapeRowsClearTheWay(const FShapeRowsCaster& User, UCataclysmSkillTemplate* Skill, FGameplayAbilitySpecHandle Handle)
	{
		if (Skill->IsActive())
		{
			User.AbilitySystem->CancelAbilityHandle(Handle);
		}
		Skill->CooldownOverride = 0.0f;
		Skill->ManaCostOverride = 0.0f;
	}
}

#define CATACLYSM_SHAPE_ROWS_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ==========================================================================
// Part 1: the rebuild at every use
// ==========================================================================

CATACLYSM_SHAPE_ROWS_TEST(FCataclysmShapeRowsRebuildEachUseTest,
	"Cataclysm.ShapeParamRows.ARowGainedOrLostWithNothingRegrantedCountsAtTheNextUse")
{
	using namespace CataclysmShapeParamRowsTest;

	// A STRIKE STATING `MaxTargets=3`, used three times: with no row, with a flat 2 of `shape_max_targets` written into
	// the stat line as a passive node writes it, and with the line emptied again. Nothing is re-granted between them,
	// which is the case `StampOnto` alone never covered: a passive point, a level or a timed grant.
	FShapeRowsWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FShapeRowsCaster Caster = ShapeRowsMakeCaster(Scope.World);
	FGameplayAbilitySpecHandle Handle;
	UCataclysmStrikeSkill* Strike = ShapeRowsGrant<UCataclysmStrikeSkill>(
		Caster, ECataclysmAbilitySlot::Special, TEXT("Type.Melee"), TEXT("Radius=2; Angle=120; MaxTargets=3"), Handle);
	if (!TestNotNull(TEXT("set-up: a strike"), Strike))
	{
		return false;
	}

	// EACH USE MUST RUN, AND THE NEXT MUST NOT BE REFUSED BY THE ONE BEFORE: the first is read as it stands, then the way
	// is cleared (`ShapeRowsClearTheWay`). Before issue #3098's second window the later uses were refused unseen.
	const auto UseAndRead = [&](const TCHAR* What)
	{
		const int32 Read = ShapeRowsUse(*this, Caster, Handle, What) ? Strike->Params.MaxTargets : -1;
		ShapeRowsSayWhatStandsInTheWay(*this, Strike, Handle, *FString::Printf(TEXT("after %s"), What));
		ShapeRowsClearTheWay(Caster, Strike, Handle);
		return Read;
	};

	TestEqual(TEXT("with no row, a use reads the stamped 3"), UseAndRead(TEXT("the use with no row")), 3);
	ShapeRowsSetRows(Caster.AbilitySystem, {{TEXT("shape_max_targets"), {ShapeRowsModifier(ECataclysmStatBucket::Flat, 2.0f)}}});
	TestEqual(TEXT("with a flat 2 gained and nothing re-granted, the next use reads 5"),
			  UseAndRead(TEXT("the use with the row gained")), 5);
	TestEqual(TEXT("and the stamp is still 3"), Strike->StampedParamsOf().MaxTargets, 3);
	ShapeRowsSetRows(Caster.AbilitySystem, {});
	TestEqual(TEXT("with the row lost, the next use reads 3 again"), UseAndRead(TEXT("the use with the row lost")), 3);
	return true;
}

CATACLYSM_SHAPE_ROWS_TEST(FCataclysmShapeRowsScopedTest,
	"Cataclysm.ShapeParamRows.ARowReachesOnlyTheSkillsItsTagsName")
{
	using namespace CataclysmShapeParamRowsTest;

	// A ROW REQUIRING `Type.Ranged`: a melee strike is not reached, a ranged one is. Both state `MaxTargets=3`.
	FShapeRowsWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World) || !TestTrue(TEXT("set-up: Type.Ranged exists"),
		ShapeRowsTag(TEXT("Type.Ranged")).IsValid()))
	{
		return false;
	}
	const FShapeRowsCaster Caster = ShapeRowsMakeCaster(Scope.World);
	FGameplayAbilitySpecHandle MeleeHandle;
	FGameplayAbilitySpecHandle RangedHandle;
	UCataclysmStrikeSkill* Melee = ShapeRowsGrant<UCataclysmStrikeSkill>(
		Caster, ECataclysmAbilitySlot::Special, TEXT("Type.Melee"), TEXT("Radius=2; Angle=120; MaxTargets=3"), MeleeHandle);
	UCataclysmStrikeSkill* Ranged = ShapeRowsGrant<UCataclysmStrikeSkill>(
		Caster, ECataclysmAbilitySlot::Heavy, TEXT("Type.Ranged"), TEXT("Radius=2; Angle=120; MaxTargets=3"), RangedHandle);
	if (!TestNotNull(TEXT("set-up: a melee strike"), Melee) || !TestNotNull(TEXT("set-up: a ranged strike"), Ranged))
	{
		return false;
	}
	ShapeRowsSetRows(Caster.AbilitySystem, {{TEXT("shape_max_targets"),
		{ShapeRowsModifier(ECataclysmStatBucket::Flat, 2.0f, TEXT("Type.Ranged"))}}});
	ShapeRowsUse(*this, Caster, MeleeHandle, TEXT("the melee strike"));
	ShapeRowsSayWhatStandsInTheWay(*this, Ranged, RangedHandle, TEXT("the ranged strike, after the melee strike's use"));
	ShapeRowsClearTheWay(Caster, Melee, MeleeHandle);
	ShapeRowsClearTheWay(Caster, Ranged, RangedHandle);
	ShapeRowsUse(*this, Caster, RangedHandle, TEXT("the ranged strike"));
	TestEqual(TEXT("the melee strike, which the row does not reach, keeps 3"), Melee->Params.MaxTargets, 3);
	TestEqual(TEXT("the ranged strike, which it reaches, reads 5"), Ranged->Params.MaxTargets, 5);
	return true;
}

CATACLYSM_SHAPE_ROWS_TEST(FCataclysmShapeRowsBucketsTest,
	"Cataclysm.ShapeParamRows.NumbersGoThroughThePipelineAndOnlyAFigureAboveNought")
{
	using namespace CataclysmShapeParamRowsTest;

	// THE THREE BUCKETS ON THE SKILL'S OWN FIGURE: a Duration of 10 with 50% increased and 20% more is 10 x 1.5 x 1.2 =
	// 18. A MaxTargets of 0 means "no limit" and a flat 2 leaves it at 0. Asked of `ParamsFor` with a Summon.
	FShapeRowsWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FShapeRowsCaster Caster = ShapeRowsMakeCaster(Scope.World);
	const FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));
	const FCataclysmSkillShapeParams Stamped = UCataclysmSkillShapes::ParseParams(TEXT("Duration=10; MaxTargets=0"));
	ShapeRowsSetRows(Caster.AbilitySystem, {
		{TEXT("shape_duration"), {ShapeRowsModifier(ECataclysmStatBucket::Increased, 50.0f),
								  ShapeRowsModifier(ECataclysmStatBucket::More, 20.0f)}},
		{TEXT("shape_max_targets"), {ShapeRowsModifier(ECataclysmStatBucket::Flat, 2.0f)}}});
	const FCataclysmSkillShapeParams Now =
		UCataclysmShapeParamRows::ParamsFor(Stamped, ECataclysmSkillShape::Summon, Tags, Caster.AbilitySystem);
	TestEqual(TEXT("a Duration of 10 with 50% increased and 20% more is 18"), Now.Duration, 18.0f, 0.001f);
	TestEqual(TEXT("a MaxTargets of 0, no limit, stays 0 under a flat 2"), Now.MaxTargets, 0);
	TestEqual(TEXT("the control: with no owner, the stamp is returned"),
			  UCataclysmShapeParamRows::ParamsFor(Stamped, ECataclysmSkillShape::Summon, Tags, nullptr).Duration, 10.0f, 0.001f);
	return true;
}

CATACLYSM_SHAPE_ROWS_TEST(FCataclysmShapeRowsHandSetStampTest,
	"Cataclysm.ShapeParamRows.ParamsWrittenAfterAUseAreTheNewStamp")
{
	using namespace CataclysmShapeParamRowsTest;

	// A STAMP OR A TEST WRITES `Params` DIRECTLY. After a use with a flat 2 (3 read as 5), `Params` is written to 7 by
	// hand; the next use reads 9, from the new stamp, and not 5 from the old.
	FShapeRowsWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FShapeRowsCaster Caster = ShapeRowsMakeCaster(Scope.World);
	FGameplayAbilitySpecHandle Handle;
	UCataclysmStrikeSkill* Strike = ShapeRowsGrant<UCataclysmStrikeSkill>(
		Caster, ECataclysmAbilitySlot::Special, TEXT("Type.Melee"), TEXT("Radius=2; Angle=120; MaxTargets=3"), Handle);
	if (!TestNotNull(TEXT("set-up: a strike"), Strike))
	{
		return false;
	}
	ShapeRowsSetRows(Caster.AbilitySystem, {{TEXT("shape_max_targets"), {ShapeRowsModifier(ECataclysmStatBucket::Flat, 2.0f)}}});
	if (!ShapeRowsUse(*this, Caster, Handle, TEXT("the first use"))
		|| !TestEqual(TEXT("set-up: the first use reads 5"), Strike->Params.MaxTargets, 5))
	{
		return false;
	}
	ShapeRowsSayWhatStandsInTheWay(*this, Strike, Handle, TEXT("after the first use"));
	ShapeRowsClearTheWay(Caster, Strike, Handle);
	Strike->Params.MaxTargets = 7;
	TestEqual(TEXT("written by hand, the stamp is the 7 written"), Strike->StampedParamsOf().MaxTargets, 7);
	ShapeRowsUse(*this, Caster, Handle, TEXT("the next use"));
	TestEqual(TEXT("the next use reads the new stamp with the row: 9"), Strike->Params.MaxTargets, 9);
	return true;
}

// ==========================================================================
// Part 1: words
// ==========================================================================

CATACLYSM_SHAPE_ROWS_TEST(FCataclysmShapeRowsOneValueTest,
	"Cataclysm.ShapeParamRows.OneModeRowSetsTheModeAndTwoKeepTheStamp")
{
	using namespace CataclysmShapeParamRowsTest;

	// THE OWNER, 2026-12-05: "One or the other, offering both is just inviting problems". The data test keeps two from
	// reaching one skill; here two meet anyway, and the stamped Leap is kept. One alone sets it.
	FShapeRowsWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FShapeRowsCaster Caster = ShapeRowsMakeCaster(Scope.World);
	const FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));
	const FCataclysmSkillShapeParams Stamped = UCataclysmSkillShapes::ParseParams(TEXT("Mode=Leap; Range=6"));
	const auto ModeWith = [&](const TArray<FShapeRowsLine>& Lines)
	{
		ShapeRowsSetRows(Caster.AbilitySystem, Lines);
		return UCataclysmShapeParamRows::ParamsFor(Stamped, ECataclysmSkillShape::Movement, Tags, Caster.AbilitySystem)
			.MovementMode;
	};
	const FCataclysmStatModifier One = ShapeRowsModifier(ECataclysmStatBucket::Flat, 1.0f);
	TestTrue(TEXT("one Blink row sets Blink"),
			 ModeWith({{TEXT("shape_mode_blink"), {One}}}) == ECataclysmMovementMode::Blink);
	TestTrue(TEXT("a Blink and a Charge row together keep the stamped Leap"),
			 ModeWith({{TEXT("shape_mode_blink"), {One}}, {TEXT("shape_mode_charge"), {One}}}) == ECataclysmMovementMode::Leap);
	TestTrue(TEXT("a Mode row on a Strike changes nothing: a Strike does not act on Mode"),
			 UCataclysmShapeParamRows::ParamsFor(Stamped, ECataclysmSkillShape::Strike, Tags, Caster.AbilitySystem)
				 .MovementMode == ECataclysmMovementMode::Leap);
	return true;
}

CATACLYSM_SHAPE_ROWS_TEST(FCataclysmShapeRowsListsCombineTest,
	"Cataclysm.ShapeParamRows.ListKeysGainEveryWordAndAWordTheShapeIgnoresIsNotAdded")
{
	using namespace CataclysmShapeParamRowsTest;

	// THE OWNER'S RULE, 2026-12-05: "When possible, they should combine". A strike stating `OnDeath=SpreadDebuff`
	// and a burst figure gains Release and Burst from two rows and keeps SpreadDebuff; Leap, which only a projectile
	// acts on, is not added; Gore is not added to a skill stating no `OnDeathAilment`.
	FShapeRowsWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FShapeRowsCaster Caster = ShapeRowsMakeCaster(Scope.World);
	const FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));
	const FCataclysmSkillShapeParams Stamped = UCataclysmSkillShapes::ParseParams(
		TEXT("Radius=2; OnDeath=SpreadDebuff; OnDeathRange=3; BurstPercentOfMaximumHealth=10"));
	const FCataclysmStatModifier One = ShapeRowsModifier(ECataclysmStatBucket::Flat, 1.0f);
	ShapeRowsSetRows(Caster.AbilitySystem, {{TEXT("shape_on_death_release"), {One}}, {TEXT("shape_on_death_burst"), {One}},
											{TEXT("shape_on_death_leap"), {One}},
											{TEXT("shape_forced_movement_pull"), {One}}});
	const FCataclysmSkillShapeParams Now =
		UCataclysmShapeParamRows::ParamsFor(Stamped, ECataclysmSkillShape::Strike, Tags, Caster.AbilitySystem);
	TestTrue(TEXT("the stamped SpreadDebuff is kept"), UCataclysmShapeParamRows::ListHolds(Now.OnDeath, TEXT("SpreadDebuff")));
	TestTrue(TEXT("Release is added"), UCataclysmShapeParamRows::ListHolds(Now.OnDeath, TEXT("Release")));
	TestTrue(TEXT("Burst is added beside it"), UCataclysmShapeParamRows::ListHolds(Now.OnDeath, TEXT("Burst")));
	TestFalse(TEXT("Leap is not: a Strike does not act on it"), UCataclysmShapeParamRows::ListHolds(Now.OnDeath, TEXT("Leap")));
	TestFalse(TEXT("Gore is not: no row gives it"), UCataclysmShapeParamRows::ListHolds(Now.OnDeath, TEXT("Gore")));
	TestTrue(TEXT("a Pull row adds Pull to ForcedMovement"), UCataclysmShapeParamRows::ListHolds(Now.ForcedMovement, TEXT("Pull")));

	// AND A LIST A READER ASKS: a flicker scaling by `Bleeding, Kill` counts the deaths while it runs, which it did only
	// for a `ScalingSource` of exactly `Kill` before.
	FCataclysmSkillShapeParams Flicker = UCataclysmSkillShapes::ParseParams(TEXT("Mode=Flicker; Range=6"));
	Flicker.ScalingSource = TEXT("Bleeding, Kill");
	TestTrue(TEXT("a flicker scaling by Bleeding and Kill counts the deaths while it runs"),
			 UCataclysmKillFervour::CountsTheDeathsWhileItRuns(Flicker));
	return true;
}

// ==========================================================================
// Part 1: readers that decide outside a use
// ==========================================================================

CATACLYSM_SHAPE_ROWS_TEST(FCataclysmShapeRowsOutsideAUseTest,
	"Cataclysm.ShapeParamRows.AReaderOutsideAUseReadsTheRowsNow")
{
	using namespace CataclysmShapeParamRowsTest;

	// A SUMMON SKILL NEVER USED, stating a Duration of 10, with a flat 3 of `shape_duration` reaching it: its `Params`
	// still hold 10, and `CurrentParams`, which a re-summon asks, reads 13. A row-made minion's lifetime
	// (`SummonDurationFor`, Shallow Graves' husk, a rising curse, a risen imp) reads 13 with the skill's tags and 10 with
	// tags the row does not reach.
	FShapeRowsWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FShapeRowsCaster Caster = ShapeRowsMakeCaster(Scope.World);
	FGameplayAbilitySpecHandle Handle;
	UCataclysmSummonSkill* Summon = ShapeRowsGrant<UCataclysmSummonSkill>(
		Caster, ECataclysmAbilitySlot::Special, TEXT("Type.Melee"), TEXT("Duration=10"), Handle);
	if (!TestNotNull(TEXT("set-up: a summon skill"), Summon))
	{
		return false;
	}
	ShapeRowsSetRows(Caster.AbilitySystem, {{TEXT("shape_duration"),
		{ShapeRowsModifier(ECataclysmStatBucket::Flat, 3.0f, TEXT("Type.Melee"))}}});
	TestEqual(TEXT("the unused skill's Params still hold 10"), Summon->Params.Duration, 10.0f, 0.001f);
	TestEqual(TEXT("CurrentParams reads the row now: 13"), Summon->CurrentParams().Duration, 13.0f, 0.001f);
	TestEqual(TEXT("a row-made minion with the skill's tags lasts 13"),
			  UCataclysmShapeParamRows::SummonDurationFor(10.0f, UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee")),
														  Caster.Actor), 13.0f, 0.001f);
	TestEqual(TEXT("the control: with tags the row does not reach, 10"),
			  UCataclysmShapeParamRows::SummonDurationFor(10.0f, UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Ranged")),
														  Caster.Actor), 10.0f, 0.001f);
	return true;
}

// ==========================================================================
// Part 4(a): a zone rolls the chances of the skill that left it
// ==========================================================================

namespace CataclysmShapeParamRowsTest
{
	/**
	 * A Demonic strike that leaves ground is used; an enemy is then made inside the ground, outside any blow of the
	 * strike, and the zone swept once with the roll pinned at 99. The caster's bleed chance is 30 on its attribute and
	 * its stat line, with `ScopedRow` more from a row requiring `Type.Melee`. Answers whether the enemy bleeds.
	 */
	bool ShapeRowsZoneLaysABleed(FAutomationTestBase& Test, float ScopedRow)
	{
		FShapeRowsWorld Scope;
		if (!Test.TestNotNull(TEXT("a world"), Scope.World))
		{
			return false;
		}
		const FShapeRowsCaster Caster = ShapeRowsMakeCaster(Scope.World);
		const FCataclysmAilmentKind* Bleed = UCataclysmAilments::KindNamed(TEXT("Bleed"));
		if (!Test.TestNotNull(TEXT("set-up: the bleed kind"), Bleed))
		{
			return false;
		}
		Caster.AbilitySystem->SetNumericAttributeBase(Bleed->Attribute(), 30.0f);
		TArray<FShapeRowsLine> Lines;
		if (ScopedRow > 0.0f)
		{
			Lines.Add(FShapeRowsLine{Bleed->Stat, {ShapeRowsModifier(ECataclysmStatBucket::Flat, ScopedRow, TEXT("Type.Melee"))}});
		}
		ShapeRowsSetRows(Caster.AbilitySystem, Lines, {{FName(Bleed->Stat), 30.0f}});

		FGameplayAbilitySpecHandle Handle;
		UCataclysmStrikeSkill* Trail = ShapeRowsGrant<UCataclysmStrikeSkill>(
			Caster, ECataclysmAbilitySlot::BasicAttack, TEXT("Item.Weapon.Greataxe, Element.Demonic, Type.Melee"),
			TEXT("Radius=2.4; Angle=120; MaxTargets=1; GroundRadius=3; GroundDuration=4; GroundPercent=25"), Handle);
		if (!Test.TestNotNull(TEXT("set-up: a strike that leaves ground"), Trail)
			|| !Test.TestTrue(TEXT("set-up: the strike started"), Caster.AbilitySystem->TryActivateAbility(Handle, false)))
		{
			return false;
		}
		ACataclysmGroundZone* Zone = nullptr;
		for (TActorIterator<ACataclysmGroundZone> It(Scope.World); It; ++It)
		{
			Zone = *It;
		}
		if (!Test.TestNotNull(TEXT("set-up: the strike left a zone"), Zone))
		{
			return false;
		}
		ACataclysmEnemyCharacter* Victim = ShapeRowsEnemy(Scope.World, FVector(1.0f * M, 0.0f, 0.0f));
		if (!Test.TestNotNull(TEXT("set-up: an enemy inside the ground"), Victim)
			|| !Test.TestFalse(TEXT("set-up: it does not bleed before the sweep"), ShapeRowsCarries(Victim, TEXT("Bleed"))))
		{
			return false;
		}
		const CataclysmTestWorld::FScopedAilmentRoll Pinned(99.0f);
		Zone->Sweep();
		Test.TestTrue(TEXT("set-up: the sweep dealt damage"),
					  Victim->GetAbilitySystemComponent()->GetNumericAttribute(
						  UCataclysmVitalAttributeSet::GetHealthAttribute()) < ShapeRowsEnemyHealth);
		return ShapeRowsCarries(Victim, TEXT("Bleed"));
	}
}

CATACLYSM_SHAPE_ROWS_TEST(FCataclysmShapeRowsZoneRollsTest,
	"Cataclysm.ShapeParamRows.AZoneRollsTheChancesOfTheSkillThatLeftIt")
{
	using namespace CataclysmShapeParamRowsTest;

	// THE PLAYER'S 30 AND A SCOPED ROW'S 70 ARE 100, WHICH LANDS AT A ROLL OF 99. THE CONTROL: the 30 alone does not.
	TestTrue(TEXT("a zone left by a melee skill bleeds its enemy at 30 + 70 = 100, rolled at 99"),
			 ShapeRowsZoneLaysABleed(*this, 70.0f));
	TestFalse(TEXT("the control: at 30 alone, rolled at 99, no bleed"), ShapeRowsZoneLaysABleed(*this, 0.0f));
	return true;
}

// ==========================================================================
// Part 4(b): roll_skill_ailments
// ==========================================================================

namespace CataclysmShapeParamRowsTest
{
	/**
	 * A caster carrying a `roll_skill_ailments` row on `skill_use`, Bleed, `RowChance`, within 5 metres, and a bleed
	 * chance of `PlayersChance` on its attribute and stat line; an enemy 2 metres away with `Shield` energy shield.
	 * `skill_use` is raised with `Type.Melee`, the roll pinned at 99. Answers whether the enemy bleeds.
	 */
	bool ShapeRowsNoBlowRollBleeds(FAutomationTestBase& Test, float PlayersChance, float RowChance, float Shield)
	{
		FShapeRowsWorld Scope;
		if (!Test.TestNotNull(TEXT("a world"), Scope.World))
		{
			return false;
		}
		const FShapeRowsCaster Caster = ShapeRowsMakeCaster(Scope.World);
		const FCataclysmAilmentKind* Bleed = UCataclysmAilments::KindNamed(TEXT("Bleed"));
		if (!Test.TestNotNull(TEXT("set-up: the bleed kind"), Bleed))
		{
			return false;
		}
		Caster.AbilitySystem->SetNumericAttributeBase(Bleed->Attribute(), PlayersChance);
		ShapeRowsSetRows(Caster.AbilitySystem, {}, {{FName(Bleed->Stat), PlayersChance}});

		FCataclysmPoolAction Action;
		Action.Event = FName(TEXT("skill_use"));
		Action.Pool = FName(UCataclysmAbilitySystemComponent::RollSkillAilmentsAction);
		Action.bRollSkillAilments = true;
		Action.Percent = RowChance;
		Action.EventValue = 5.0f;
		Action.Ailment = ShapeRowsTag(Bleed->TagName);
		Action.TriggerKey = FName(TEXT("A_row:roll_skill_ailments:Bleed:skill_use"));
		Caster.AbilitySystem->SetPoolActions({Action});

		ACataclysmEnemyCharacter* Victim = ShapeRowsEnemy(Scope.World, FVector(2.0f * M, 0.0f, 0.0f));
		if (!Test.TestNotNull(TEXT("set-up: an enemy within the radius"), Victim))
		{
			return false;
		}
		if (Shield > 0.0f)
		{
			ShapeRowsShield(Victim, Shield);
		}
		const CataclysmTestWorld::FScopedAilmentRoll Pinned(99.0f);
		const FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));
		Caster.AbilitySystem->ActOnEvent(FName(TEXT("skill_use")), &Tags);
		return ShapeRowsCarries(Victim, TEXT("Bleed"));
	}
}

CATACLYSM_SHAPE_ROWS_TEST(FCataclysmShapeRowsNoBlowRollTest,
	"Cataclysm.ShapeParamRows.RollSkillAilmentsAddsThePlayersChanceWithNoBlow")
{
	using namespace CataclysmShapeParamRowsTest;

	TestTrue(TEXT("the player's 30 and the row's 70 are 100, which lands at a roll of 99"),
			 ShapeRowsNoBlowRollBleeds(*this, 30.0f, 70.0f, 0.0f));
	TestFalse(TEXT("the control: the row's 70 alone does not land at 99, so the player's chance was added"),
			  ShapeRowsNoBlowRollBleeds(*this, 0.0f, 70.0f, 0.0f));
	return true;
}

CATACLYSM_SHAPE_ROWS_TEST(FCataclysmShapeRowsNoBlowBleedShieldTest,
	"Cataclysm.ShapeParamRows.WithNoBlowABleedLandsOnlyWhereNoEnergyShieldIsLeft")
{
	using namespace CataclysmShapeParamRowsTest;

	// THE OWNER, 2026-11-26: "bleed should be the only ailment that doesn't apply against energy shield". With no blow
	// to say what reached health, a shielded target takes none. THE CONTROL is the same certain roll on no shield.
	TestTrue(TEXT("the control: a certain bleed lands on an enemy with no shield"),
			 ShapeRowsNoBlowRollBleeds(*this, 30.0f, 70.0f, 0.0f));
	TestFalse(TEXT("a certain bleed does not land on an enemy with 50 energy shield"),
			  ShapeRowsNoBlowRollBleeds(*this, 30.0f, 70.0f, 50.0f));
	return true;
}

// ==========================================================================
// Ruling D, 2026-12-05: a summon's Count and Duration rows, at the use and at a re-summon
// ==========================================================================

CATACLYSM_SHAPE_ROWS_TEST(FCataclysmShapeRowsSummonCountAndDurationTest,
	"Cataclysm.ShapeParamRows.ASummonsCountAndDurationRowsCombineAtTheUseAndAReSummonReadsTheRowsNow")
{
	using namespace CataclysmShapeParamRowsTest;

	// A SUMMON SKILL STATING ONE IMP FOR 10 SECONDS, used once. Carrying 2 of `shape_count` and 5 of `shape_duration`, the
	// use raises three imps of 15 seconds each: the two rows combine. THE CONTROL carries neither: one imp of 10. Then the
	// rows change to 8 of `shape_duration` alone, with nothing re-granted and the skill not pressed again, and a minion
	// lost is replaced (`SummonReplacementAt`, which a re-summon calls outside any use): it lasts 18.
	const auto Raised = [this](bool bRows, TArray<float>& OutLifetimes, float& OutReplacement) -> bool
	{
		FShapeRowsWorld Scope;
		if (!TestNotNull(TEXT("a world"), Scope.World))
		{
			return false;
		}
		// WITHOUT THE SECONDS AN IMP NEEDS TO CLIMB OUT OF THE GROUND, which come on top of any lifetime.
		const auto LifeOf = [](const ACataclysmMinion* Minion)
		{
			return IsValid(Minion) ? Minion->GetLifeSpan() - ACataclysmMinion::SecondsToRise(TEXT("Imp")) : -1.0f;
		};
		const FShapeRowsCaster Caster = ShapeRowsMakeCaster(Scope.World);
		FGameplayAbilitySpecHandle Handle;
		UCataclysmSummonSkill* Summon = ShapeRowsGrant<UCataclysmSummonSkill>(
			Caster, ECataclysmAbilitySlot::Special, TEXT("Type.Melee"), TEXT("Count=1; Duration=10; Minions=Imp:1"), Handle);
		if (!TestNotNull(TEXT("set-up: a summon skill"), Summon))
		{
			return false;
		}
		if (bRows)
		{
			ShapeRowsSetRows(Caster.AbilitySystem, {
				{TEXT("shape_count"), {ShapeRowsModifier(ECataclysmStatBucket::Flat, 2.0f, TEXT("Type.Melee"))}},
				{TEXT("shape_duration"), {ShapeRowsModifier(ECataclysmStatBucket::Flat, 5.0f, TEXT("Type.Melee"))}}});
		}
		if (!TestTrue(TEXT("set-up: the summon was used"),
					  Caster.AbilitySystem->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false)))
		{
			return false;
		}
		for (const ACataclysmMinion* Minion : Summon->Minions)
		{
			OutLifetimes.Add(LifeOf(Minion));
		}
		ShapeRowsSetRows(Caster.AbilitySystem, {
			{TEXT("shape_duration"), {ShapeRowsModifier(ECataclysmStatBucket::Flat, 8.0f, TEXT("Type.Melee"))}}});
		const ACataclysmMinion* Replacement = Summon->SummonReplacementAt(FVector(300.0f, 0.0f, 0.0f));
		OutReplacement = LifeOf(Replacement);
		return true;
	};

	TArray<float> Control;
	float ControlReplacement = 0.0f;
	if (!Raised(false, Control, ControlReplacement)
		|| !TestEqual(TEXT("control: the use raised one imp"), Control.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("control: of 10 seconds"), Control[0], 10.0f, 0.01f);

	TArray<float> WithRows;
	float Replacement = 0.0f;
	if (!Raised(true, WithRows, Replacement)
		|| !TestEqual(TEXT("carrying a count of 2, the use raised three imps"), WithRows.Num(), 3))
	{
		return false;
	}
	for (int32 Index = 0; Index < WithRows.Num(); ++Index)
	{
		TestEqual(*FString::Printf(TEXT("and imp %d lasts 15 seconds: the duration row combines with the count"), Index),
				  WithRows[Index], 15.0f, 0.01f);
	}
	TestEqual(TEXT("a replacement made after the rows changed reads them now: 18 seconds"), Replacement, 18.0f, 0.01f);
	TestEqual(TEXT("control: and the control's replacement read the same row, 18"), ControlReplacement, 18.0f, 0.01f);
	return true;
}

// ==========================================================================
// Part 1's follow-up: a row worn on a real item, through the game's own change of gear
// ==========================================================================

/**
 * WHAT THE TWO TESTS BELOW ADD. `ARowGainedOrLostWithNothingRegrantedCountsAtTheNextUse`, above, writes the stat line by
 * hand and shows that a use reads whatever the line holds. Issue #3098 also asked for the line to follow the gear: a
 * row applies when its item goes on and stops when it comes off, including across a weapon swap that leaves the skill on
 * its key. These wear a real item through the equipment's own `Equip`, `EquipInto` and `Unequip`, on a player the game's
 * own controller possesses, and never call `RefreshAttributes`: the change of gear the component announces is what
 * refreshes the line (`ACataclysmPlayerCharacter::OnEquipmentChanged`).
 *
 * THE ROW IS SNARE LINE'S, `strike_arc_at_least_degrees` at 360, AND NOT A `shape_*` ROW, because no row in
 * `game/Data/EnchantmentEffects.csv` carries a `shape_*` stat yet. Both are skill-scoped stats on the same stat line,
 * asked with the skill's tags when it is used, so what these show about the line holds for both. When the first
 * `shape_*` row is built, a test of it worn belongs here.
 *
 * Helper names begin `RowsWorn` so no unity build meets two of one name.
 */
namespace CataclysmRowsWornTest
{
	const TCHAR* const RowsWornSnareLineRow = TEXT("Positive_Your_Snare_Line_seizes_every_enemy_within_4_mete");
	const TCHAR* const RowsWornDrawback = TEXT("Negative_Can_t_use_a_basic_attack");
	const FName RowsWornWar(TEXT("War"));

	/** A player possessed by the game's own controller, with its equipment. */
	struct FRowsWornPlayer
	{
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;

		explicit FRowsWornPlayer(UWorld* World)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetActorTickEnabled(false);
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetLevelAndExperience(100, 0);
			Equipment = Character->GetEquipment();
			System = State->GetCataclysmAbilitySystemComponent();
		}

		bool IsUsable() const { return Character && State && Equipment && System; }

		/** The name the skill bar shows on the Special key, empty for an empty box. */
		FString SpecialOnTheBar() const
		{
			for (const FCataclysmSkillBarSlot& Box : UCataclysmSkillBar::Read(Character))
			{
				if (Box.Slot == ECataclysmAbilitySlot::Special)
				{
					return Box.bFilled ? Box.Name : FString();
				}
			}
			return FString();
		}
	};

	/** A War item of this base, carrying the Snare Line row beside a drawback when `bWithTheRow`. */
	FCataclysmItem RowsWornItem(const TCHAR* Base, bool bWithTheRow)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		Item.GearLevel = 0;
		if (FString(Base).StartsWith(TEXT("Weapon_")))
		{
			Item.DamageTypes = {RowsWornWar};
		}
		if (bWithTheRow)
		{
			FCataclysmRolledEnchantment Rolled;
			Rolled.Positive = FName(RowsWornSnareLineRow);
			Rolled.Negative = FName(RowsWornDrawback);
			Item.Enchantments.Add(Rolled);
			Item.EnchantmentCount = 1;
		}
		return Item;
	}

	/** The real War skill row of this name, or none. */
	TOptional<FCataclysmWeaponSkill> RowsWornWarSkill(const TCHAR* Name)
	{
		for (const FCataclysmWeaponSkill& Row :
			 UCataclysmWeaponSkills::SkillsOfDamageType(UCataclysmWeaponSkills::LoadGeneratedTable(), TEXT("War")))
		{
			if (Row.Name == Name)
			{
				return Row;
			}
		}
		return {};
	}

	/** A real War Special other than Snare Line, or none. It shares `Element.War` and `Slot.Special`. */
	TOptional<FCataclysmWeaponSkill> RowsWornAnotherWarSpecial()
	{
		for (const FCataclysmWeaponSkill& Row :
			 UCataclysmWeaponSkills::SkillsOfDamageType(UCataclysmWeaponSkills::LoadGeneratedTable(), TEXT("War")))
		{
			if (Row.Slot == ECataclysmAbilitySlot::Special && Row.Name != TEXT("Snare Line"))
			{
				return Row;
			}
		}
		return {};
	}

	/** What the arc stat comes to for these tags, with `Type.Trap` added as Snare Line's trap casts its strike. */
	float RowsWornArc(const FRowsWornPlayer& Player, const FCataclysmWeaponSkill& Skill)
	{
		FGameplayTagContainer Tags = Skill.Tags;
		Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Trap")), /*ErrorIfNotFound=*/false));
		return Player.System->StatForSkill(FName(UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat), Tags, 0.0f);
	}
}

CATACLYSM_SHAPE_ROWS_TEST(FCataclysmRowsWornRingTest,
	"Cataclysm.RowsFollowTheGear.ARingsSkillRowCountsWhenItGoesOnAndStopsWhenItComesOff")
{
	using namespace CataclysmRowsWornTest;

	// A WAR WHIP IN THE FIRST HAND, put there by `EquipInto` as the game puts any weapon there, and the Snare Line row on
	// a ring that goes on and comes off through `Equip` and `Unequip`. No call refreshes the stat line by hand.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FRowsWornPlayer Player(World);
	const TOptional<FCataclysmWeaponSkill> Snare = RowsWornWarSkill(TEXT("Snare Line"));
	const TOptional<FCataclysmWeaponSkill> Other = RowsWornAnotherWarSpecial();
	if (!TestTrue(TEXT("set-up: a possessed player with equipment and an ability system"), Player.IsUsable())
		|| !TestTrue(TEXT("set-up: Snare Line and another War Special are real skills"), Snare.IsSet() && Other.IsSet()))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("the control's Special is %s"), *Other->Name));

	FCataclysmItem Removed;
	FCataclysmItem AlsoRemoved;
	const ECataclysmEquipResult Wielded = Player.Equipment->EquipInto(
		RowsWornItem(TEXT("Weapon_Whip"), /*bWithTheRow=*/false), ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
	if (!TestTrue(TEXT("set-up: a War Whip goes into the first hand"),
				  Wielded == ECataclysmEquipResult::Equipped || Wielded == ECataclysmEquipResult::Swapped)
		|| !TestEqual(TEXT("set-up: the Special key holds Snare Line"), Player.SpecialOnTheBar(), FString(TEXT("Snare Line"))))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: with no ring, Snare Line is not widened"), RowsWornArc(Player, *Snare), 0.0f, 0.001f);

	ECataclysmGearSlot RingSlot = ECataclysmGearSlot::Count;
	const ECataclysmEquipResult RingOn = Player.Equipment->Equip(
		RowsWornItem(TEXT("Ring_Band"), /*bWithTheRow=*/true), Removed, AlsoRemoved, RingSlot);
	if (!TestTrue(TEXT("set-up: the ring carrying the row goes on"),
				  RingOn == ECataclysmEquipResult::Equipped || RingOn == ECataclysmEquipResult::Swapped))
	{
		return false;
	}
	TestEqual(TEXT("the ring on: Snare Line strikes across 360 degrees, with no refresh by hand"),
			  RowsWornArc(Player, *Snare), 360.0f, 0.001f);
	TestEqual(TEXT("CONTROL: and another War Special is not widened"), RowsWornArc(Player, *Other), 0.0f, 0.001f);

	TestTrue(TEXT("set-up: the ring comes off"), Player.Equipment->Unequip(RingSlot, Removed));
	TestEqual(TEXT("the ring off: Snare Line is not widened again"), RowsWornArc(Player, *Snare), 0.0f, 0.001f);
	TestEqual(TEXT("and the Special key still holds Snare Line"), Player.SpecialOnTheBar(), FString(TEXT("Snare Line")));
	return true;
}

CATACLYSM_SHAPE_ROWS_TEST(FCataclysmRowsWornWeaponSwapTest,
	"Cataclysm.RowsFollowTheGear.AWeaponSwapThatKeepsTheSkillOnItsKeyBringsTheNewWeaponsRows")
{
	using namespace CataclysmRowsWornTest;

	// TWO WAR WHIPS, ONE CARRYING THE ROW, swapped in the first hand through `EquipInto`. The skill stays on its key
	// through each swap, so the only thing that can change what Snare Line reads is the stat line following the weapon.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FRowsWornPlayer Player(World);
	const TOptional<FCataclysmWeaponSkill> Snare = RowsWornWarSkill(TEXT("Snare Line"));
	if (!TestTrue(TEXT("set-up: a possessed player with equipment and an ability system"), Player.IsUsable())
		|| !TestTrue(TEXT("set-up: Snare Line is a real skill"), Snare.IsSet()))
	{
		return false;
	}

	FCataclysmItem Removed;
	FCataclysmItem AlsoRemoved;
	const auto Wield = [&](bool bWithTheRow, const TCHAR* What)
	{
		const ECataclysmEquipResult Result = Player.Equipment->EquipInto(
			RowsWornItem(TEXT("Weapon_Whip"), bWithTheRow), ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
		AddInfo(FString::Printf(TEXT("%s: %s"), What, *Player.Character->HandsAndKeysLine()));
		return TestTrue(*FString::Printf(TEXT("set-up: %s goes into the first hand"), What),
						Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped);
	};

	if (!Wield(/*bWithTheRow=*/true, TEXT("the whip carrying the row"))
		|| !TestEqual(TEXT("set-up: the Special key holds Snare Line"), Player.SpecialOnTheBar(), FString(TEXT("Snare Line"))))
	{
		return false;
	}
	TestEqual(TEXT("the whip carrying the row: Snare Line strikes across 360 degrees"),
			  RowsWornArc(Player, *Snare), 360.0f, 0.001f);

	if (!Wield(/*bWithTheRow=*/false, TEXT("a whip without the row")))
	{
		return false;
	}
	TestEqual(TEXT("swapped to a whip without it: the Special key still holds Snare Line"), Player.SpecialOnTheBar(),
			  FString(TEXT("Snare Line")));
	TestEqual(TEXT("and Snare Line is not widened"), RowsWornArc(Player, *Snare), 0.0f, 0.001f);

	if (!Wield(/*bWithTheRow=*/true, TEXT("the whip carrying the row, again")))
	{
		return false;
	}
	TestEqual(TEXT("swapped back: Snare Line strikes across 360 degrees again"), RowsWornArc(Player, *Snare), 360.0f,
			  0.001f);
	return true;
}

#undef CATACLYSM_SHAPE_ROWS_TEST

#endif // WITH_DEV_AUTOMATION_TESTS
