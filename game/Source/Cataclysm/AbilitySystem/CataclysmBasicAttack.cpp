// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
// For the attack speed attribute the swing rate falls back to. Issue #1002.
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmTargeting.h"
// For telling a player character's swing from any other, where Cripple is read. Issue #2273.
#include "Character/CataclysmPlayerCharacter.h"
#include "GameFramework/Actor.h"

namespace
{
	/**
	 * The granted ability sitting in the basic attack slot, or null.
	 *
	 * MATCHED ON THE SPEC'S OWN TAGS RATHER THAN ON THE ABILITY CLASS, and
	 * HasTagExact rather than HasTag, which is the same rule
	 * UCataclysmAbilitySystemComponent::AbilityInputTagPressed follows. The slot
	 * is a property of the pairing of a weapon with an ability, not of the
	 * ability class: one placeholder class stands in for several slots.
	 */
	const FGameplayAbilitySpec* FindBasicAttackSpec(
		const UAbilitySystemComponent* AbilitySystem)
	{
		if (!AbilitySystem)
		{
			return nullptr;
		}

		const FGameplayTag SlotTag =
			CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::BasicAttack);
		if (!SlotTag.IsValid())
		{
			return nullptr;
		}

		for (const FGameplayAbilitySpec& Spec :
			 AbilitySystem->GetActivatableAbilities())
		{
			if (Spec.Ability
				&& Spec.GetDynamicSpecSourceTags().HasTagExact(SlotTag))
			{
				return &Spec;
			}
		}

		return nullptr;
	}
}

float UCataclysmBasicAttack::SecondsBetweenSwings(float AttackSpeedPerSecond)
{
	if (AttackSpeedPerSecond <= 0.0f)
	{
		// Holding nothing, or holding something that states no rate. The caller
		// must read this as "never swing" rather than as "swing continuously".
		return 0.0f;
	}

	return FMath::Max(FastestSwingSeconds, 1.0f / AttackSpeedPerSecond);
}

float UCataclysmBasicAttack::SecondsBetweenSwingsFor(
	const UCataclysmAbilitySystemComponent* AbilitySystem)
{
	const FGameplayAttribute Speed =
		UCataclysmCombatAttributeSet::GetAttackSpeedAttribute();
	if (!AbilitySystem || !AbilitySystem->HasAttributeSetForAttribute(Speed))
	{
		// No combat attribute set means no rate to read. Zero is "never swing",
		// which is what a character holding nothing already gets.
		return 0.0f;
	}

	// THE ATTRIBUTE IS THE FALLBACK AND NOT THE ANSWER. Issue #1002.
	// `StatForSkill` returns it unchanged for a character with no attack speed
	// modifier recorded at all -- every enemy, and every player before its first
	// stat refresh -- so nothing without a state-dependent node behaves
	// differently from before this existed.
	//
	// THE BASIC ATTACK'S OWN TAGS since 2026-12-14; see the last paragraph. Until
	// then no tags were passed, on the reasoning that the basic attack is not one
	// of the tree's skills, so a modifier scoped to a tag did not reach it.
	// AND WHAT CRIPPLE LEAVES OF THE RATE, FOR A PLAYER CHARACTER. Issue #2273. A creature's attack interval is
	// divided by the same share in `ACataclysmEnemyCharacter::SecondsBetweenAttacks`, and a creature does not come
	// through here: the two callers are the player character and the player controller. `AttackSpeedAfterSlows`
	// keeps it so, and applies Wither's share with it as a separate slow (issue #1722) -- unless the character holds
	// the flag that nothing may lower its attack speed, the Ravager tree rework of 2026-11-24.
	// ASKED WITH THE BASIC ATTACK'S OWN TAGS since 2026-12-14 (attack speed's intervals), so a row scoped to melee
	// (Berserker_dw_009#1, `Type.Melee`) speeds a melee basic attack and not a crossbow's. Until then this
	// asked with no tags and that row reached nothing. With no basic attack granted the tags are empty, as before.
	return SecondsBetweenSwingsForTags(AbilitySystem, BasicAttackTagsOf(AbilitySystem));
}

float UCataclysmBasicAttack::SecondsBetweenSwingsForTags(const UCataclysmAbilitySystemComponent* AbilitySystem,
														  const FGameplayTagContainer& SkillTags)
{
	const FGameplayAttribute Speed = UCataclysmCombatAttributeSet::GetAttackSpeedAttribute();
	if (!AbilitySystem || !AbilitySystem->HasAttributeSetForAttribute(Speed))
	{
		return 0.0f;
	}

	return SecondsBetweenSwings(AttackSpeedAfterSlows(
		AbilitySystem, SkillTags, AbilitySystem->GetNumericAttribute(Speed), AbilitySystem->GetAvatarActor()));
}

FGameplayAbilitySpecHandle UCataclysmBasicAttack::HandleOf(const UCataclysmAbilitySystemComponent* AbilitySystem)
{
	const FGameplayAbilitySpec* const Spec = FindBasicAttackSpec(AbilitySystem);
	return Spec ? Spec->Handle : FGameplayAbilitySpecHandle();
}

FGameplayTagContainer UCataclysmBasicAttack::BasicAttackTagsOf(const UCataclysmAbilitySystemComponent* AbilitySystem)
{
	const FGameplayAbilitySpec* Spec = FindBasicAttackSpec(AbilitySystem);
	// THE GRANTED INSTANCE'S TAGS, which `UCataclysmWeaponSkills::StampOnto` writes; the class default holds none.
	const UCataclysmGameplayAbility* Basic =
		Spec ? Cast<const UCataclysmGameplayAbility>(Spec->GetPrimaryInstance()) : nullptr;
	return Basic ? Basic->SkillTagsForStats() : FGameplayTagContainer();
}

float UCataclysmBasicAttack::AttackSpeedRatioFor(const UCataclysmAbilitySystemComponent* AbilitySystem,
												 const FGameplayTagContainer& SkillTags, const AActor* Swinger)
{
	const FGameplayAttribute Speed = UCataclysmCombatAttributeSet::GetAttackSpeedAttribute();
	if (!AbilitySystem || !AbilitySystem->HasAttributeSetForAttribute(Speed))
	{
		return 1.0f;
	}

	const float Attribute = AbilitySystem->GetNumericAttribute(Speed);
	const FCataclysmStatInputs* Inputs = AbilitySystem->GetStatInputs(FName(TEXT("attack_speed")));
	const float Base = Inputs ? Inputs->Base : Attribute;
	const float Now = AttackSpeedAfterSlows(AbilitySystem, SkillTags, Attribute, Swinger);
	if (Base <= 0.0f || Now <= 0.0f)
	{
		return 1.0f;
	}
	return Now / Base;
}

float UCataclysmBasicAttack::ScaledInterval(float Stated, float Ratio)
{
	if (Stated <= 0.0f || Ratio <= 0.0f)
	{
		return Stated;
	}
	return FMath::Max(FastestSwingSeconds, Stated / Ratio);
}

const TCHAR* UCataclysmBasicAttack::AttackSpeedReductionSuppressedStat =
	TEXT("attack_speed_reduction_suppressed");

float UCataclysmBasicAttack::AttackSpeedAfterSlows(
	const UCataclysmAbilitySystemComponent* AbilitySystem,
	const FGameplayTagContainer& SkillTags, float Attribute, const AActor* Swinger)
{
	if (!AbilitySystem)
	{
		return Attribute;
	}

	const float Asked = AbilitySystem->StatForSkill(FName(TEXT("attack_speed")), SkillTags, Attribute);

	// A PLAYER CHARACTER'S SLOWS, read off a player character only, as both readers did before this was shared.
	const bool bIsAPlayer = Cast<const ACataclysmPlayerCharacter>(Swinger) != nullptr;
	const float Slowed = bIsAPlayer
		? UCataclysmSkillEffects::CrippleMultiplierOn(Swinger) * UCataclysmSkillEffects::WitherMultiplierOn(Swinger)
		: 1.0f;

	// NOTHING MAY LOWER IT, IF A ROW SAYS SO. Relentless: "Your Movement Speed and Attack Speed cannot be reduced by
	// any effect." ASKED THROUGH THE PIPELINE, with the attribute's absence meaning nought, because a later row could
	// carry a condition. A fallback of nought, so every character without the flag goes the way it always went.
	const float Suppressed = AbilitySystem->StatForSkill(
		FName(AttackSpeedReductionSuppressedStat), FGameplayTagContainer(), 0.0f);
	if (Suppressed <= 0.0f)
	{
		return Asked * Slowed;
	}

	// THE REDUCING ROWS DROPPED, THE EARNED ONES KEPT, AND NO SLOW APPLIED. Each row is judged by its own sign, before
	// any is summed: a flat, an increase or a "more" stating a figure below nought is a reduction, and so is a removal.
	// `ACataclysmPlayerCharacter::RefreshMovementSpeed` drops movement speed's the same way, ruled 2026-11-24.
	// Dropping rows rather than flooring the sums is what keeps an earned increase that a larger reduction would
	// otherwise cancel: +40% and -50% leave +40%, not nought. A scaled row's sign is its value's, since every scale
	// counts whole steps of nought or more. The pass is asked with the state `StatForSkill` builds, so a conditioned or
	// scaled row is judged here exactly as it is there. No stat line means nothing to drop: the attribute is the
	// answer, and a player character's slows are still not applied.
	const FCataclysmStatInputs* Inputs = AbilitySystem->GetStatInputs(FName(TEXT("attack_speed")));
	if (!Inputs)
	{
		return Attribute;
	}
	TArray<FCataclysmStatModifier> Earned;
	Earned.Reserve(Inputs->Modifiers.Num());
	for (const FCataclysmStatModifier& Row : Inputs->Modifiers)
	{
		if (Row.Bucket != ECataclysmStatBucket::Removed && Row.Value >= 0.0f)
		{
			Earned.Add(Row);
		}
	}
	return FMath::Max(0.0f, UCataclysmStatPipeline::Evaluate(
		Inputs->Base, Earned, SkillTags,
		AbilitySystem->WithEnemiesInReach(
			Earned,
			UCataclysmAbilitySystemComponent::WithTargetState(
				Earned, /*Target=*/nullptr, AbilitySystem->CurrentConditions()))).Final);
}

float UCataclysmBasicAttack::AttackSpeedIncreasesFor(
	const UCataclysmAbilitySystemComponent* AbilitySystem, const FGameplayTagContainer& SkillTags)
{
	const FCataclysmStatInputs* Inputs =
		AbilitySystem ? AbilitySystem->GetStatInputs(FName(TEXT("attack_speed"))) : nullptr;
	if (!Inputs)
	{
		return 0.0f;
	}

	// RELENTLESS DROPS THE REDUCING ROWS, as `AttackSpeedAfterSlows` above does and for its reason: judged row by row
	// before the sum, so +40% and -50% leave +40%. The flag is asked with no tags there, so it is here.
	const bool bSuppressed = AbilitySystem->StatForSkill(
		FName(AttackSpeedReductionSuppressedStat), FGameplayTagContainer(), 0.0f) > 0.0f;
	TArray<FCataclysmStatModifier> Rows;
	Rows.Reserve(Inputs->Modifiers.Num());
	for (const FCataclysmStatModifier& Row : Inputs->Modifiers)
	{
		if (!bSuppressed || (Row.Bucket != ECataclysmStatBucket::Removed && Row.Value >= 0.0f))
		{
			Rows.Add(Row);
		}
	}

	const FCataclysmStatBreakdown Breakdown = UCataclysmStatPipeline::Evaluate(
		Inputs->Base, Rows, SkillTags,
		AbilitySystem->WithEnemiesInReach(
			Rows, UCataclysmAbilitySystemComponent::WithTargetState(
					  Rows, /*Target=*/nullptr, AbilitySystem->CurrentConditions())));

	// A REMOVED STAT IS WORTH NOTHING, WHATEVER THE BUCKETS MADE OF IT (issue #1791), so it shortens no cooldown.
	return Breakdown.RemovedCount > 0 ? 0.0f : Breakdown.SumOfIncreases / 100.0f;
}

bool UCataclysmBasicAttack::WaitsForAnotherSkill(const UCataclysmAbilitySystemComponent* AbilitySystem)
{
	if (!AbilitySystem)
	{
		return false;
	}
	// ITS OWN SWING KEEPS NOTHING WAITING HERE: the time between swings is `TrySwingAt`'s own gate.
	const FGameplayAbilitySpec* Spec = FindBasicAttackSpec(AbilitySystem);
	return AbilitySystem->HasASavedPress()
		|| AbilitySystem->ASkillInUseBlocks(Spec ? Spec->Handle : FGameplayAbilitySpecHandle());
}

bool UCataclysmBasicAttack::MaySwing(const AActor* Character)
{
	if (!Character)
	{
		return false;
	}

	if (UCataclysmSkillEffects::IsDead(Character))
	{
		return false;
	}

	// THE SAME TEST THE PLAYER CONTROLLER USES TO REFUSE A SKILL AND A STEP. The
	// design defines a stun as the target being unable to act at all, so an
	// automatic attack carrying on through one would leave a stunned character
	// with exactly one thing it could still do.
	//
	// A KNOCKDOWN COUNTS TOO, WHICH IS WHY THIS ASKS `CannotAct` AND NOT
	// `IsStunned`. Section VI of the design document puts stun and knockdown in
	// one row of its table of hard stops, so a creature that kept swinging from
	// the floor would be exactly the defect this line was written to stop.
	//
	// A PIN DOES NOT COUNT. A pinned character cannot move and can still fight,
	// so its automatic attack keeps swinging at whatever stays within reach.
	// AND NOT WHILE FEARED: fear takes away every attack, the basic one included.
	return !UCataclysmSkillEffects::CannotAct(Character)
		&& !UCataclysmFear::IsFeared(Character);
}

float UCataclysmBasicAttack::ReachCmOf(
	const UAbilitySystemComponent* AbilitySystem)
{
	const FGameplayAbilitySpec* Spec = FindBasicAttackSpec(AbilitySystem);
	if (!Spec)
	{
		return 0.0f;
	}

	// THE PRIMARY INSTANCE, NOT Spec->Ability, AND THE DIFFERENCE IS THE WHOLE
	// FUNCTION. Spec->Ability is the class default object, and a skill's shape
	// is not on the class: it is parsed out of the weapon's row and written onto
	// the granted instance by UCataclysmWeaponSlotsComponent, which sets
	// Spec->GetPrimaryInstance()->Params. Reading the class default answers 0
	// for every weapon in the game, so the basic attack would have found nothing
	// in reach and never swung -- the same shape of defect as the attack speed
	// this feature was waiting on. The test that caught it is
	// Cataclysm.BasicAttack.ALandedBasicAttackPutsTheManaOnTheCharacter.
	//
	// THE FALLBACK IS NOT DEAD CODE. GetPrimaryInstance answers null for an
	// ability granted as InstancedPerExecution or NonInstanced, and those keep
	// their shape on the class because there is no instance to put it on.
	const UGameplayAbility* Instance = Spec->GetPrimaryInstance();
	const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(
		Instance ? Instance : Spec->Ability.Get());

	// THE SHIELD IS THE CASE WITH NO BASIC ATTACK AT ALL, and it is handled
	// above by finding no spec: UCataclysmWeaponSkills::BasicAttackFor leaves
	// the slot as None for a base with an empty shape, so nothing is granted.
	if (!Skill)
	{
		return 0.0f;
	}

	// A RANGED BASIC ATTACK REACHES ITS RANGE, NOT ITS BOLT'S WIDTH. Ruled 2026-10-16 by the coordinating session
	// (P7, brief 38). A Projectile's radius is how wide its bolt is, 40 to 90 cm on the four ranged weapons, which no
	// click could ever be within past two capsules; its range is how far the bolt flies, 12 m or 14 m. THE SAME
	// FIGURE THE SHOT FLIES, `ScaledRangeCm`, which `UCataclysmProjectileSkill::ActivateAbility` sends a straight shot
	// along the aim (its whole range since the owner's ruling of 2026-12-02), so the walk stops where the bolt reaches. It carries the `skill_range` increases asked with
	// the basic's own tags (`Slot.Basic` and its element). NOT THE COIL'S HELD RANGE INCREASE BELOW (P7-a): the shot
	// does not read it, so it would stop the walk beyond where the bolt lands. Still measured between centres (P7-c).
	if (Skill->Shape() == ECataclysmSkillShape::Projectile)
	{
		return Skill->ScaledRangeCm();
	}

	// AND A RUNNING BUFF MAY LENGTHEN IT. The Whip's Coil of Embers: "your
	// attack range is increased by 30%". The basic attack is the clearest thing
	// "attack range" can mean, and it is a separate read from the one in
	// `UCataclysmSkillTemplate::ScaledRadiusCm` because the two answer different
	// questions -- that one is how far a SKILL reaches, this one is how far the
	// automatic swing reaches and how far away it will start swinging at all.
	//
	// `ShouldSwingNow` READS THIS, so a character holding the coil begins
	// swinging at something further away rather than reaching it and missing.
	//
	// AND THE FLAT MELEE REACH LAST, the same value the swing adds in
	// `ScaledRadiusCm`, so the walk stops where the swing reaches. Issue #1515,
	// Overreach. Without it the character would walk to the old reach and swing
	// short of the one its keystone gives. THROUGH THE SAME FUNCTION THE SWING
	// ADDS IT WITH, so a shortened reach (D3-2, 2026-12-18) meets the same floor.
	return Skill->WithMeleeReachBonusCm(Skill->Params.RadiusCm
		* (1.0f + UCataclysmSkillTemplate::HeldRangeIncreasePercent(
					  AbilitySystem ? AbilitySystem->GetAvatarActor() : nullptr)
					  / 100.0f));
}

bool UCataclysmBasicAttack::SomethingInReach(const AActor* Character,
											 float ReachCm)
{
	if (!Character || ReachCm <= 0.0f)
	{
		return false;
	}

	// THE SAME SEARCH THE SKILL ITSELF WILL DO, so the two cannot disagree about
	// what counts as a target. UCataclysmTargeting refuses anything on the same
	// side and, since issue #570, anything already marked dead -- so a corpse
	// lying in reach does not keep a character swinging at it.
	return UCataclysmTargeting::FindEnemiesInSphere(
			   Character->GetWorld(), Character,
			   Character->GetActorLocation(), ReachCm)
		.Num() > 0;
}

bool UCataclysmBasicAttack::ShouldSwingNow(const AActor* Character,
										   float ReachCm)
{
	return MaySwing(Character) && SomethingInReach(Character, ReachCm);
}

bool UCataclysmBasicAttack::Swing(
	UCataclysmAbilitySystemComponent* AbilitySystem, const AActor* AimedAt)
{
	const FGameplayAbilitySpec* Spec = FindBasicAttackSpec(AbilitySystem);
	if (!Spec)
	{
		return false;
	}

	if (Spec->IsActive())
	{
		// The previous swing has not finished. Starting a second copy would let
		// a weapon whose animation is longer than its interval overlap with
		// itself, which is not what a rate means.
		return false;
	}

	// THE ENEMY CLICKED IS WHERE THIS USE AIMS. Ruled 2026-10-16 (P7-b). Written on the granted instance just before
	// the activation, which reads it in `AimPoint` (the turn, the announced aim and a bolt's destination are all read
	// there); `EndAbility` clears it, and so does a refused activation below, so no later use of the instance reads
	// it. NULL FOR A SWING NAMING NO ENEMY, which aims as before. The instance alone, as `ReachCmOf` reads it: an
	// ability granted without one keeps its aim on the cursor.
	UCataclysmSkillTemplate* Aiming = Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance());
	if (Aiming)
	{
		Aiming->ClickedTarget = AimedAt;
	}

	// REMOTE ACTIVATION LEFT ON, for the same reason ProcessAbilityInput leaves
	// it on: abilities in this project default to ServerInitiated, and the
	// engine turns a client's TryActivateAbility on such an ability into a
	// server call rather than refusing it.
	const bool bStarted = AbilitySystem->TryActivateAbility(Spec->Handle,
															/*bAllowRemoteActivation=*/true);
	// AND WHAT WAITED FOR ITS END, #2472.
	AbilitySystem->ActOnWhatWaitedForTheAbilityList();
	if (!bStarted && Aiming)
	{
		Aiming->ClickedTarget.Reset();
	}
	return bStarted;
}

// ---------------------------------------------------------------------------
// Swinging at one chosen target. Issue #1187
// ---------------------------------------------------------------------------

bool UCataclysmBasicAttack::TargetIsInReach(const AActor* Character,
											const AActor* Target, float ReachCm)
{
	if (!Character || !Target || ReachCm <= 0.0f)
	{
		return false;
	}

	// THE SAME THREE QUESTIONS THE SPHERE SEARCH ASKS, in the same order, so a
	// click cannot start a swing the automatic search would never have started.
	// `UCataclysmTargeting::FindEnemiesInSphere` refuses anything on the same
	// side and, since issue #570, anything already marked dead.
	if (!UCataclysmTargeting::IsHostileTo(Target, Character))
	{
		return false;
	}

	if (UCataclysmSkillEffects::IsDead(Target))
	{
		return false;
	}

	// MEASURED ON THE FLOOR, as the swing's own cone measures (`UCataclysmTargeting::IsBodyInCone`).
	// Until 2026-12-09 this was a distance in three dimensions, and capsule centres sit at different
	// heights: a rarer creature is scaled bigger and stood on the floor after it, so a Herald Brute's
	// centre is 94 cm above the player's and touching it measured 156 cm, past a dagger's 150. The
	// player walked into it and never swung. Issue #373 is the same fault on the creatures' side,
	// mended the same way in `ACataclysmEnemyController::IsInReach`.
	//
	// AND TO THE TARGET'S NEAR EDGE, NOT ITS CENTRE. The owner's ruling of 2026-12-09, reversing
	// P7-c for the player's own attacks: "Count their body". The swing's cone measures the same way
	// for the player (`UCataclysmStrikeSkill::SwingOnce`), so the walk stops where the swing reaches.
	return UCataclysmTargeting::DistanceToTheBodyEdgeCm(
			   FVector::Dist2D(Character->GetActorLocation(), Target->GetActorLocation()),
			   UCataclysmTargeting::BodyRadiusToward(Target, Character->GetActorLocation()))
		<= ReachCm;
}

bool UCataclysmBasicAttack::IntervalHasPassed(float LastSwingSeconds,
											  float NowSeconds,
											  float IntervalSeconds)
{
	if (IntervalSeconds <= 0.0f)
	{
		// No rate at all: holding nothing, or holding something that states no
		// attack speed. `SecondsBetweenSwings` says this reads as "never swing"
		// rather than as "swing continuously", and it is read that way here.
		return false;
	}

	// A FIRST SWING IS ALWAYS ALLOWED. A controller that has never swung holds a
	// last-swing time far enough in the past that the subtraction answers true,
	// and there is nothing to special-case.
	return (NowSeconds - LastSwingSeconds) >= IntervalSeconds;
}
