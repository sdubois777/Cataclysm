// Copyright Stephen Dubois. All Rights Reserved.

/**
 * ATTACK SPEED SHORTENS A HEAVY'S AND A SPECIAL'S COOLDOWN, ADDED INTO COOLDOWN REDUCTION. Ruled by the owner on
 * 2026-12-13 (docs/DECISIONS.md, "Attack speed shortens Heavy and Special cooldowns"): Base / (1 + cooldown reduction
 * + increased attack speed), the two added and not multiplied; Support, Movement, Ultimate keep their cooldowns. Only
 * the increased bucket counts (ruled the same day). `UCataclysmGameplayAbility::CooldownAfterReduction` is the one
 * function every cooldown reader goes through, and `UCataclysmBasicAttack::AttackSpeedIncreasesFor` the reading.
 *
 * MOST TESTS ASK THE FUNCTION DIRECTLY, on a bare ability system given a hand-built stat line, so the figures are the
 * rule's and nothing else's. THE LAST ONE USES A REAL HEAVY under a self buff's line, as Battle Rage lays it, and
 * reads both the cooldown the use lays and the one the skill bar shows.
 */

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmPrimaryAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Engine/World.h"
#include "GameplayEffect.h"
#include "Interface/CataclysmSkillBar.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

namespace CataclysmAttackSpeedCooldownTest
{
	using ESlot = ECataclysmAbilitySlot;

	/** One row of a hand-built stat line. */
	FCataclysmStatModifier Row(ECataclysmStatBucket Bucket, float Value,
							   const FGameplayTagContainer& RequiredTags = FGameplayTagContainer())
	{
		FCataclysmStatModifier Out;
		Out.Bucket = Bucket;
		Out.Source = ECataclysmModifierSource::Enchantment;
		Out.Value = Value;
		Out.RequiredTags = RequiredTags;
		return Out;
	}

	/** The tags a skill row's `Tags` cell would give, from the same parser. */
	FGameplayTagContainer Tags(const TCHAR* Cell)
	{
		return UCataclysmSkillShapes::TagsFromCell(Cell);
	}

	/**
	 * A bare ability system carrying `Lines`, keyed by stat. Attack speed's line has the base a sword gives, 1.3 swings
	 * a second, as `UCataclysmEquipmentComponent::StatBasesFromWeapons` records it; every other stat's base is nought,
	 * as for cooldown reduction, whose rows are flat.
	 */
	UCataclysmAbilitySystemComponent* Carrying(UWorld* World, const TMap<FName, TArray<FCataclysmStatModifier>>& Lines)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		check(Actor);
		UCataclysmAbilitySystemComponent* System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
		System->RegisterComponent();
		System->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
		System->InitAbilityActorInfo(Actor, Actor);

		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FName, TArray<FCataclysmStatModifier>>& Line : Lines)
		{
			FCataclysmStatInputs& Input = Inputs.FindOrAdd(Line.Key);
			Input.Base = Line.Key == FName(TEXT("attack_speed")) ? 1.3f : 0.0f;
			Input.Modifiers = Line.Value;
		}
		System->SetStatInputs(MoveTemp(Inputs));
		return System;
	}

	const FName AttackSpeed(TEXT("attack_speed"));
	const FName Reduction(TEXT("cooldown_reduction"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAttackSpeedCooldownAddedTest,
	"Cataclysm.AttackSpeedCooldown.IncreasedAttackSpeedIsAddedToAHeavysAndASpecialsCooldownReduction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * +50% attack speed and 25 cooldown reduction: a Heavy's 1.5 seconds become 1.5 / 1.75 and a Special's 5 become
 * 5 / 1.75. ADDED, NOT MULTIPLIED: multiplied would be 1.5 / (1.25 x 1.5) = 0.8, against 0.857 added, a gap 57 times
 * the tolerance. The control is the same reduction without the attack speed, 1.5 / 1.25, so the attack speed is what
 * moved it.
 */
bool FCataclysmAttackSpeedCooldownAddedTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedCooldownTest;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FGameplayTagContainer Heavy = Tags(TEXT("Slot.Heavy"));
	const FGameplayTagContainer Special = Tags(TEXT("Slot.Special"));
	if (!TestEqual(TEXT("set-up: Slot.Heavy is a real tag"), Heavy.Num(), 1)
		|| !TestEqual(TEXT("set-up: Slot.Special is a real tag"), Special.Num(), 1))
	{
		return false;
	}

	UCataclysmAbilitySystemComponent* Both = Carrying(World, {
		{AttackSpeed, {Row(ECataclysmStatBucket::Increased, 50.0f)}},
		{Reduction, {Row(ECataclysmStatBucket::Flat, 25.0f)}}});
	UCataclysmAbilitySystemComponent* ReductionOnly = Carrying(World, {
		{Reduction, {Row(ECataclysmStatBucket::Flat, 25.0f)}}});

	TestEqual(TEXT("set-up: the reduction alone makes a Heavy's 1.5 seconds 1.5 / 1.25"),
		UCataclysmGameplayAbility::CooldownAfterReduction(ReductionOnly, 1.5f, Heavy), 1.5f / 1.25f, 0.001f);
	TestEqual(TEXT("A HEAVY'S 1.5 SECONDS BECOME 1.5 / (1 + 0.25 + 0.5)"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Both, 1.5f, Heavy), 1.5f / 1.75f, 0.001f);
	TestEqual(TEXT("A SPECIAL'S 5 SECONDS BECOME 5 / 1.75"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Both, 5.0f, Special), 5.0f / 1.75f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAttackSpeedCooldownOtherSlotsTest,
	"Cataclysm.AttackSpeedCooldown.SupportMovementUltimateAuraAndTheBasicAttackKeepTheirCooldowns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * +100% attack speed leaves a four-second cooldown four for every slot the ruling leaves out, and for a skill asked with
 * no tags at all. The control: the same character's Heavy is halved, so the attack speed was there to be added.
 */
bool FCataclysmAttackSpeedCooldownOtherSlotsTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedCooldownTest;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	UCataclysmAbilitySystemComponent* Fast = Carrying(World, {
		{AttackSpeed, {Row(ECataclysmStatBucket::Increased, 100.0f)}}});

	TestEqual(TEXT("set-up: the same character's Heavy waits 4 / 2"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Fast, 4.0f, Tags(TEXT("Slot.Heavy"))), 2.0f, 0.001f);

	for (const TCHAR* Slot : {TEXT("Slot.Support"), TEXT("Slot.Movement"), TEXT("Slot.Ultimate"), TEXT("Slot.Aura"),
							  TEXT("Slot.Basic")})
	{
		const FGameplayTagContainer SlotTags = Tags(Slot);
		if (!TestEqual(FString::Printf(TEXT("set-up: %s is a real tag"), Slot), SlotTags.Num(), 1))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("A SKILL TAGGED %s KEEPS ITS FOUR SECONDS"), Slot),
			UCataclysmGameplayAbility::CooldownAfterReduction(Fast, 4.0f, SlotTags), 4.0f, 0.001f);
	}
	TestEqual(TEXT("AND SO DOES A SKILL ASKED WITH NO TAGS"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Fast, 4.0f), 4.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAttackSpeedCooldownBucketTest,
	"Cataclysm.AttackSpeedCooldown.OnlyTheIncreasedBucketShortensACooldown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A "more" of 100% attack speed (a dungeon haste is one) and a flat row adding a swing a second each double or nearly
 * double the rate and leave a Heavy's 1.5 seconds alone: the ruling names the increase. The control is an increase of
 * 100%, which halves it.
 */
bool FCataclysmAttackSpeedCooldownBucketTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedCooldownTest;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FGameplayTagContainer Heavy = Tags(TEXT("Slot.Heavy"));
	UCataclysmAbilitySystemComponent* More = Carrying(World, {
		{AttackSpeed, {Row(ECataclysmStatBucket::More, 100.0f)}}});
	UCataclysmAbilitySystemComponent* Flat = Carrying(World, {
		{AttackSpeed, {Row(ECataclysmStatBucket::Flat, 1.0f)}}});
	UCataclysmAbilitySystemComponent* Increased = Carrying(World, {
		{AttackSpeed, {Row(ECataclysmStatBucket::Increased, 100.0f)}}});

	TestEqual(TEXT("set-up: the 'more' row doubles the rate"),
		More->StatForSkill(AttackSpeed, Heavy, 0.0f), 2.6f, 0.001f);
	TestEqual(TEXT("A 'MORE' OF 100% LEAVES A HEAVY'S 1.5 SECONDS"),
		UCataclysmGameplayAbility::CooldownAfterReduction(More, 1.5f, Heavy), 1.5f, 0.001f);
	TestEqual(TEXT("AND SO DOES A FLAT SWING A SECOND"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Flat, 1.5f, Heavy), 1.5f, 0.001f);
	TestEqual(TEXT("while an increase of 100% halves it"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Increased, 1.5f, Heavy), 0.75f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAttackSpeedCooldownReducedTest,
	"Cataclysm.AttackSpeedCooldown.AReducedAttackSpeedCancelsReductionAndLengthensNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * -30% attack speed with 20 reduction sums to -10, which `FinalCooldown` clamps at nought: a Heavy keeps its 1.5 and
 * is not lengthened. With 50 reduction it sums to 20: 1.5 / 1.2. So a reduced attack speed cancels reduction as a
 * negative reduction would, in the same sum.
 */
bool FCataclysmAttackSpeedCooldownReducedTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedCooldownTest;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FGameplayTagContainer Heavy = Tags(TEXT("Slot.Heavy"));
	UCataclysmAbilitySystemComponent* Small = Carrying(World, {
		{AttackSpeed, {Row(ECataclysmStatBucket::Increased, -30.0f)}},
		{Reduction, {Row(ECataclysmStatBucket::Flat, 20.0f)}}});
	UCataclysmAbilitySystemComponent* Large = Carrying(World, {
		{AttackSpeed, {Row(ECataclysmStatBucket::Increased, -30.0f)}},
		{Reduction, {Row(ECataclysmStatBucket::Flat, 50.0f)}}});

	TestEqual(TEXT("-30% AND 20 REDUCTION LEAVE A HEAVY AT 1.5, NOT LONGER"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Small, 1.5f, Heavy), 1.5f, 0.001f);
	TestEqual(TEXT("-30% AND 50 REDUCTION MAKE IT 1.5 / 1.2"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Large, 1.5f, Heavy), 1.25f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAttackSpeedCooldownRelentlessTest,
	"Cataclysm.AttackSpeedCooldown.RelentlessKeepsAnEarnedIncreaseThatAReductionWouldCancel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * +40% and -50% attack speed, with Relentless's flag ("Your Movement Speed and Attack Speed cannot be reduced by any
 * effect"): the -50% row is dropped, as `AttackSpeedAfterSlows` drops it, so a Heavy waits 1.5 / 1.4. The control is
 * the same rows without the flag: -10%, clamped, 1.5.
 */
bool FCataclysmAttackSpeedCooldownRelentlessTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedCooldownTest;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FGameplayTagContainer Heavy = Tags(TEXT("Slot.Heavy"));
	const TArray<FCataclysmStatModifier> Rows = {
		Row(ECataclysmStatBucket::Increased, 40.0f), Row(ECataclysmStatBucket::Increased, -50.0f)};
	UCataclysmAbilitySystemComponent* Plain = Carrying(World, {{AttackSpeed, Rows}});
	UCataclysmAbilitySystemComponent* Relentless = Carrying(World, {
		{AttackSpeed, Rows},
		{FName(UCataclysmBasicAttack::AttackSpeedReductionSuppressedStat), {Row(ECataclysmStatBucket::Flat, 1.0f)}}});

	TestEqual(TEXT("set-up: without the flag the two rows sum to -10%, and a Heavy keeps 1.5"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Plain, 1.5f, Heavy), 1.5f, 0.001f);
	TestEqual(TEXT("WITH RELENTLESS THE -50% IS DROPPED AND A HEAVY WAITS 1.5 / 1.4"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Relentless, 1.5f, Heavy), 1.5f / 1.4f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAttackSpeedCooldownTagsTest,
	"Cataclysm.AttackSpeedCooldown.AMeleeOnlyRowShortensAMeleeHeavyAndNotACrossbowsHeavy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * +50% attack speed that requires `Type.Melee`, as Berserker_dw_009's "melee attack speed" does: a melee Heavy's 1.5
 * seconds become 1.0 and a ranged Heavy's stay 1.5. The attack speed is asked with the skill's own tags.
 */
bool FCataclysmAttackSpeedCooldownTagsTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedCooldownTest;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FGameplayTagContainer MeleeOnly = Tags(TEXT("Type.Melee"));
	const FGameplayTagContainer MeleeHeavy = Tags(TEXT("Slot.Heavy, Type.Melee"));
	const FGameplayTagContainer RangedHeavy = Tags(TEXT("Slot.Heavy, Type.Ranged, Type.Projectile"));
	if (!TestEqual(TEXT("set-up: a melee Heavy carries two real tags"), MeleeHeavy.Num(), 2)
		|| !TestEqual(TEXT("set-up: a ranged Heavy carries three real tags"), RangedHeavy.Num(), 3))
	{
		return false;
	}

	UCataclysmAbilitySystemComponent* Berserker = Carrying(World, {
		{AttackSpeed, {Row(ECataclysmStatBucket::Increased, 50.0f, MeleeOnly)}}});

	TestEqual(TEXT("A MELEE HEAVY'S 1.5 SECONDS BECOME 1.0"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Berserker, 1.5f, MeleeHeavy), 1.0f, 0.001f);
	TestEqual(TEXT("A RANGED HEAVY'S STAY 1.5"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Berserker, 1.5f, RangedHeavy), 1.5f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAttackSpeedCooldownRemovedTest,
	"Cataclysm.AttackSpeedCooldown.ARemovedAttackSpeedShortensNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * +100% attack speed with a removal: the stat is worth nothing (issue #1791), so a Heavy keeps 1.5. The control is the
 * same increase with no removal, which halves it.
 */
bool FCataclysmAttackSpeedCooldownRemovedTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedCooldownTest;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FGameplayTagContainer Heavy = Tags(TEXT("Slot.Heavy"));
	UCataclysmAbilitySystemComponent* Kept = Carrying(World, {
		{AttackSpeed, {Row(ECataclysmStatBucket::Increased, 100.0f)}}});
	UCataclysmAbilitySystemComponent* Removed = Carrying(World, {
		{AttackSpeed, {Row(ECataclysmStatBucket::Increased, 100.0f), Row(ECataclysmStatBucket::Removed, 0.0f)}}});

	TestEqual(TEXT("set-up: +100% alone halves a Heavy's 1.5"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Kept, 1.5f, Heavy), 0.75f, 0.001f);
	TestEqual(TEXT("set-up: the removal leaves no attack speed"),
		Removed->StatForSkill(AttackSpeed, Heavy, 1.0f), 0.0f, 0.001f);
	TestEqual(TEXT("A REMOVED ATTACK SPEED LEAVES IT AT 1.5"),
		UCataclysmGameplayAbility::CooldownAfterReduction(Removed, 1.5f, Heavy), 1.5f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAttackSpeedCooldownAgainstTheSwingTest,
	"Cataclysm.AttackSpeedCooldown.AttackSpeedNeverBringsAHeavysCooldownCloserToItsSwing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Attack speed shortens the swing too, so adding it to the cooldown cannot bring a Heavy's cooldown nearer its own swing
 * than cooldown reduction alone does. With 50 reduction and a sword's 1.3 swings a second: at no attack speed a Heavy's
 * 1.5 seconds become 1.0 against a 0.769 second swing (1.30 swings' worth); at +100% they become 0.6 against 0.385
 * (1.56). The cooldown over the swing RISES. Why no floor of one swing was added with the ruling: a cooldown below the
 * swing is reached by reduction alone, not by this.
 */
bool FCataclysmAttackSpeedCooldownAgainstTheSwingTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedCooldownTest;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FGameplayTagContainer Heavy = Tags(TEXT("Slot.Heavy"));
	UCataclysmAbilitySystemComponent* Slow = Carrying(World, {
		{AttackSpeed, {}},
		{Reduction, {Row(ECataclysmStatBucket::Flat, 50.0f)}}});
	UCataclysmAbilitySystemComponent* Fast = Carrying(World, {
		{AttackSpeed, {Row(ECataclysmStatBucket::Increased, 100.0f)}},
		{Reduction, {Row(ECataclysmStatBucket::Flat, 50.0f)}}});

	const float SlowSwing = UCataclysmBasicAttack::SecondsBetweenSwingsFor(Slow);
	const float FastSwing = UCataclysmBasicAttack::SecondsBetweenSwingsFor(Fast);
	const float SlowCooldown = UCataclysmGameplayAbility::CooldownAfterReduction(Slow, 1.5f, Heavy);
	const float FastCooldown = UCataclysmGameplayAbility::CooldownAfterReduction(Fast, 1.5f, Heavy);
	TestEqual(TEXT("set-up: a sword swings every 1 / 1.3 seconds"), SlowSwing, 1.0f / 1.3f, 0.001f);
	TestEqual(TEXT("set-up: and at +100% every 1 / 2.6"), FastSwing, 1.0f / 2.6f, 0.001f);
	TestEqual(TEXT("set-up: 50 reduction makes a Heavy's 1.5 seconds 1.0"), SlowCooldown, 1.0f, 0.001f);
	TestEqual(TEXT("set-up: and with +100% attack speed 0.6"), FastCooldown, 0.6f, 0.001f);
	TestTrue(FString::Printf(TEXT("THE COOLDOWN IS MORE SWINGS LONG AT +100%% (%.3f) THAN AT NONE (%.3f)"),
							 FastCooldown / FastSwing, SlowCooldown / SlowSwing),
		FastCooldown / FastSwing > SlowCooldown / SlowSwing + 0.1f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAttackSpeedCooldownUsedTest,
	"Cataclysm.AttackSpeedCooldown.AHeavyUsedUnderBattleRageWaitsTheShortenedCooldownAndTheBarSaysSo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A real Heavy (a strike skill granted in the Heavy slot, tagged as a row tags it, with a 1.5 second cooldown) used
 * while a self buff's line gives +20% attack speed, the line Battle Rage lays (`AddSkillBuffStatLine`): the cooldown
 * the use lays is 1.5 / 1.2 and the skill bar's Heavy box says the same length. With the line taken off again, the
 * next use lays 1.5, so the buff is what shortened it and a running cooldown keeps the length it was laid with.
 */
bool FCataclysmAttackSpeedCooldownUsedTest::RunTest(const FString&)
{
	using namespace CataclysmAttackSpeedCooldownTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	AActor* Actor = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("an actor"), Actor))
	{
		return false;
	}
	UCataclysmAbilitySystemComponent* System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
	System->RegisterComponent();
	System->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
	System->AddAttributeSetSubobject(NewObject<UCataclysmPrimaryAttributeSet>(Actor));
	System->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
	System->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
	System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
	System->InitAbilityActorInfo(Actor, Actor);
	UCataclysmEquipmentComponent* Equipment = NewObject<UCataclysmEquipmentComponent>(Actor);
	Equipment->RegisterComponent();
	Equipment->RefreshAttributes(System);
	System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100000.0f);
	System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 100000.0f);

	const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
		UCataclysmStrikeSkill::StaticClass(), ESlot::Heavy, /*Level=*/1, Actor);
	FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
	UCataclysmStrikeSkill* Heavy = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a Heavy is granted"), Heavy))
	{
		return false;
	}
	Heavy->SkillName = TEXT("Test Heavy");
	Heavy->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=2"));
	Heavy->SkillTags = Tags(TEXT("Slot.Heavy, Type.Melee"));
	Heavy->CooldownOverride = 1.5f;

	const FGameplayTag CooldownTag = UCataclysmSkillSlots::CooldownTag(ESlot::Heavy);
	const auto SecondsLeft = [System, &CooldownTag]()
	{
		float Most = 0.0f;
		for (const float Left : System->GetActiveEffectsTimeRemaining(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(CooldownTag))))
		{
			Most = FMath::Max(Most, Left);
		}
		return Most;
	};
	const auto BarLength = [Actor]()
	{
		for (const FCataclysmSkillBarSlot& Box : UCataclysmSkillBar::Read(Actor))
		{
			if (Box.Slot == ESlot::Heavy)
			{
				return Box.CooldownLength;
			}
		}
		return -1.0f;
	};

	FCataclysmStatModifier BattleRage;
	BattleRage.Bucket = ECataclysmStatBucket::Increased;
	BattleRage.Source = ECataclysmModifierSource::SkillBuff;
	BattleRage.Value = 20.0f;
	const int32 Line = System->AddSkillBuffStatLine(AttackSpeed, BattleRage);
	if (!TestTrue(TEXT("set-up: the line is laid"), Line > 0))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the line reaches the Heavy as +20%"),
		UCataclysmBasicAttack::AttackSpeedIncreasesFor(System, Heavy->SkillTagsForStats()), 0.2f, 0.001f);

	TestEqual(TEXT("THE BAR'S HEAVY BOX SAYS 1.5 / 1.2"), BarLength(), 1.25f, 0.01f);
	if (!TestTrue(TEXT("set-up: the Heavy is used"),
				  System->TryActivateAbility(Heavy->GetCurrentAbilitySpecHandle(), false)))
	{
		return false;
	}
	TestEqual(TEXT("THE USE LAYS A COOLDOWN OF 1.5 / 1.2"), SecondsLeft(), 1.25f, 0.01f);

	TestTrue(TEXT("set-up: the line is taken off"), System->RemoveSkillBuffStatLine(Line));
	TestEqual(TEXT("THE RUNNING COOLDOWN KEEPS THE LENGTH IT WAS LAID WITH"), SecondsLeft(), 1.25f, 0.01f);
	System->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(CooldownTag));
	TestEqual(TEXT("and the bar now says 1.5"), BarLength(), 1.5f, 0.01f);
	if (!TestTrue(TEXT("set-up: the Heavy is used again"),
				  System->TryActivateAbility(Heavy->GetCurrentAbilitySpecHandle(), false)))
	{
		return false;
	}
	TestEqual(TEXT("THE NEXT USE, WITH NO LINE, LAYS 1.5"), SecondsLeft(), 1.5f, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
