// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbilitySpecHandle.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmBasicAttack.generated.h"

class AActor;
class UAbilitySystemComponent;
class UCataclysmAbilitySystemComponent;
struct FGameplayTagContainer;

/**
 * The basic attack, which fires by itself.
 *
 * THE DESIGN IS UNUSUALLY SPECIFIC ABOUT THIS ONE, so almost nothing here is a
 * choice. docs/Cataclysm_GDD_v2.md:
 *
 *   "The basic attack is on no key. It fires automatically, as the Combat System
 *    section says. Nothing the player presses triggers it."
 *
 *   "The Basic Attack is automatic, so the weapon's attack speed sets its rate."
 *
 *   "There is no button to press and no rotation to perform. It is income for
 *    being in a fight rather than a filler action."
 *
 * SO IT SWINGS ONLY WHEN THERE IS SOMETHING TO HIT. "Income for being in a
 * fight" is the sentence that decides it: a character swinging at empty air
 * between fights is a filler action performed by the game rather than by the
 * player, which is the thing that sentence rules out. It also means the mana it
 * returns is earned by fighting, since the design pays that on hit rather than
 * on swing.
 *
 * WHY IT NEEDED ISSUE #647 FIRST. The rate is the equipped weapon's attack
 * speed, and until that issue nothing ever wrote a weapon's attack speed onto
 * the character -- the attribute sat at zero for every character in the game. A
 * basic attack built before it would have read a rate of zero and never swung.
 *
 * EVERY JUDGEMENT IS A STATIC FUNCTION HERE rather than sitting inside the
 * character, for the same reason UCataclysmImpactEffect and
 * UCataclysmCombatOverlay are built that way: a world built by
 * UWorld::CreateWorld is never ticked, so no automation test can watch a timer
 * fire. What can be tested is every decision the timer makes when it does.
 */
UCLASS()
class CATACLYSM_API UCataclysmBasicAttack : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * The shortest gap between two swings, however much attack speed is stacked.
	 *
	 * A FLOOR RATHER THAN A CAP ON THE ATTRIBUTE, because the attribute is a
	 * rate and the thing that must not run away is the timer. Twenty swings a
	 * second is already far beyond anything the design's affixes reach; this
	 * exists so that a data error putting a huge number in the AttackSpeed
	 * column produces a fast character rather than a frozen one.
	 */
	static constexpr float FastestSwingSeconds = 0.05f;

	/**
	 * Seconds between one swing and the next, from a rate in swings per second.
	 *
	 * ZERO MEANS NEVER, AND THAT IS THE IMPORTANT CASE. A character holding
	 * nothing has an attack speed of zero, and so does one whose weapon states
	 * no rate. Reading that as an interval of zero would ask the timer to fire
	 * as fast as it can forever, so it is reported as zero and the caller is
	 * required to treat zero as "do not swing at all".
	 */
	static float SecondsBetweenSwings(float AttackSpeedPerSecond);

	/**
	 * Seconds between one swing and the next for a particular character.
	 * Issue #1002.
	 *
	 * ASKED FOR RATHER THAN READ OFF THE ATTRIBUTE, which is the whole reason it
	 * exists beside the arithmetic above. A gameplay attribute holds what a stat
	 * is worth with no state taken into account, because a bonus that depends on
	 * the character's state is never folded into one -- it would be stale the
	 * moment the state moved. So the Masochist's Sanguine Momentum node, whose
	 * attack speed grows with a stack count that expires, is invisible to a read
	 * of the attribute, and nothing at run time would report that.
	 *
	 * THE SAME CHANGE ISSUE #982 MADE FOR RETALIATION, for the same reason.
	 *
	 * A FUNCTION RATHER THAN A LINE INSIDE `ACataclysmPlayerCharacter::
	 * BasicAttackTick`, so a test can hand it a character and check what the
	 * rate comes to. That tick runs off a timer on a possessed pawn and nothing
	 * in the suite drives it.
	 *
	 * ZERO MEANS NEVER, the same contract the arithmetic above states, and it is
	 * the answer for a component with no combat attribute set.
	 */
	static float SecondsBetweenSwingsFor(
		const UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * `attack_speed_reduction_suppressed`: a flag saying nothing may lower this
	 * character's attack speed. The Ravager tree rework of 2026-11-24, Relentless:
	 * "Your Movement Speed and Attack Speed cannot be reduced by any effect".
	 * The attack speed twin of `ACataclysmPlayerCharacter::
	 * MovementSpeedReductionSuppressedStat`, read the same way. No gameplay
	 * attribute, so `UCataclysmPlayerClassStats::StatsWithNoAttribute` lists it.
	 */
	static const TCHAR* AttackSpeedReductionSuppressedStat;

	/**
	 * A character's attack speed, in swings a second, after everything that
	 * slows it: its own rows and, for a player character, Cripple and Wither.
	 * The one place both attack speed readers take it from, the basic attack's
	 * swing and a projectile skill's rack. The Ravager tree rework of
	 * 2026-11-24.
	 *
	 * ASKED FOR, WITH THE SKILL'S TAGS, THE ATTRIBUTE THE FALLBACK, which is what
	 * both readers did before; an ability system with no stat line answers the
	 * attribute.
	 *
	 * AND NOTHING LOWERS IT FOR A CHARACTER HOLDING
	 * `AttackSpeedReductionSuppressedStat`, which is what Relentless says: every
	 * row stating a figure below nought, and every removal, is dropped before the
	 * pass, the earned rows are kept, and Cripple's and Wither's share of the
	 * rate is not applied at all. Flooring the answer at the attribute would take
	 * away a node's increase along with a slow, and the sentence says the
	 * reduction does not apply, not the bonus. ROW BY ROW AND NOT BY FLOORING THE
	 * SUMS, so +40% beside -50% keeps the +40%; and since the coordinating
	 * session's ruling of 2026-11-24 `ACataclysmPlayerCharacter::RefreshMovementSpeed`
	 * reads its own flag the same way.
	 *
	 * @param Swinger  the avatar; Cripple and Wither are read off a player
	 *                 character only, as before, because a creature's interval
	 *                 divides by the same share elsewhere
	 */
	static float AttackSpeedAfterSlows(const UCataclysmAbilitySystemComponent* AbilitySystem,
									   const FGameplayTagContainer& SkillTags, float Attribute,
									   const AActor* Swinger);

	/**
	 * A character's INCREASED attack speed for a skill with `SkillTags`, as a fraction: 0.5 for +50%. Only the
	 * increased bucket: the weapon's rate, a flat row, a "more" or "less" multiplier (a dungeon's haste), and Cripple's
	 * and Wither's slows are not in it. Ruled 2026-12-13: a Heavy's and a Special's cooldown is divided by
	 * `1 + cooldown reduction + increased attack speed` (`UCataclysmGameplayAbility::CooldownAfterReduction`), which
	 * names the increase and nothing else.
	 *
	 * ASKED WITH THE SKILL'S TAGS AND THE STATE `StatForSkill` BUILDS, so a "melee attack speed" row reaches a melee
	 * skill and not a crossbow's, and a conditioned row counts while its condition holds.
	 *
	 * RELENTLESS IS HONOURED AS `AttackSpeedAfterSlows` HONOURS IT: with `AttackSpeedReductionSuppressedStat` held,
	 * every row stating a figure below nought is dropped before the sum, so a reduction cannot cancel an earned
	 * increase. A REMOVED attack speed is worth nothing here, as it is everywhere (issue #1791). Nothing recorded is
	 * nought: an enemy, and a player before its first refresh.
	 *
	 * @param AbilitySystem  whose stat line is read; null gives nought
	 * @param SkillTags      the asking skill's tags (`SkillTagsForStats`)
	 */
	static float AttackSpeedIncreasesFor(const UCataclysmAbilitySystemComponent* AbilitySystem,
										 const FGameplayTagContainer& SkillTags);

	/**
	 * How much faster than its weapon a character attacks with a skill of `SkillTags`: the rate now divided by the
	 * weapon's base rate. 1.5 for +50% increased attack speed and nothing else; a dungeon's "more" haste, Cripple and
	 * Wither (`AttackSpeedAfterSlows`) and Relentless all count, since this is the whole rate and not its increase.
	 * Ruled 2026-12-13 ("More hits, same length", the owner) and 2026-12-14 (the ratio baseline, the coordinating
	 * session under delegation): a repeating skill's interval is its stated interval divided by this, so an unbuffed
	 * character gets the stated interval on every weapon.
	 *
	 * THE BASE IS THE STAT LINE'S BASE, the weapon's rate (`UCataclysmEquipmentComponent::StatBasesFromWeapons`). WITH
	 * NOTHING RECORDED -- every enemy, every test fighter given only the attribute, a player before its first refresh
	 * -- THE BASE IS THE ATTRIBUTE ITSELF, so the ratio is the slows alone and nothing else moves the repeats.
	 *
	 * ONE WHEN THERE IS NOTHING TO DIVIDE: no ability system, no combat attribute set, a base or a rate of nought.
	 *
	 * @param Swinger  the avatar, for Cripple and Wither, which a player character alone reads
	 */
	static float AttackSpeedRatioFor(const UCataclysmAbilitySystemComponent* AbilitySystem,
									 const FGameplayTagContainer& SkillTags, const AActor* Swinger);

	/**
	 * A repeating skill's interval at `Ratio` (`AttackSpeedRatioFor`): `Stated / Ratio`, never below
	 * `FastestSwingSeconds`. THE FLOOR IS A JUDGEMENT, ruled 2026-12-14: the swing's own floor, so no repeat fires
	 * faster than a swing can. It is reached only at twenty a second. A stated interval of nought or below, or a ratio
	 * of nought or below, is returned as stated.
	 */
	static float ScaledInterval(float Stated, float Ratio);

	/**
	 * The tags of the skill sitting in the basic attack slot (its `SkillTagsForStats`), or none. What the basic
	 * attack's own rate is asked with since 2026-12-14, so a "melee attack speed" row speeds a melee basic attack and
	 * not a crossbow's.
	 */
	static FGameplayTagContainer BasicAttackTagsOf(const UCataclysmAbilitySystemComponent* AbilitySystem);

	/** The handle of the skill in the basic attack slot, or an invalid one. */
	static FGameplayAbilitySpecHandle HandleOf(const UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * `SecondsBetweenSwingsFor` asked with a skill's own tags rather than the basic attack's: the swing of the skill
	 * with `SkillTags`. What `UCataclysmSkillTemplate::SecondsOfTheWholeSwing` and the player's attack clip read for a
	 * skill since 2026-12-14. Zero means never, as above.
	 */
	static float SecondsBetweenSwingsForTags(const UCataclysmAbilitySystemComponent* AbilitySystem,
											 const FGameplayTagContainer& SkillTags);

	/**
	 * Whether a character is in a state where it may swing at all.
	 *
	 * Not dead, and not stunned. The design defines a stun as the target being
	 * unable to act, and ACataclysmPlayerController already refuses skills and
	 * movement on the same test; an automatic attack that carried on through a
	 * stun would be the one thing a stunned character could still do.
	 */
	static bool MaySwing(const AActor* Character);

	/**
	 * Whether the player's basic attack waits for another skill: one is in use, or a press is saved to fire when it
	 * ends. The owner, 2026-12-12, "all abilities should be prevented from being used while another ability is in use";
	 * the saved press goes before the next swing (the coordinating session, J4, 2026-12-12). Asked by
	 * `ACataclysmPlayerController::TrySwingAt`, the press path, and not by `Swing`.
	 */
	static bool WaitsForAnotherSkill(const UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * How far this character's basic attack reaches, in centimetres.
	 *
	 * READ OFF THE GRANTED ABILITY rather than from a constant, because the
	 * reach belongs to the weapon: the design derives it as 0.9 metres plus the
	 * weapon's length past the fist, and it arrives here as the Radius in the
	 * Item Bases sheet's basic shape parameters. A Dagger and a Greataxe have
	 * different answers and neither is written in code.
	 *
	 * Returns 0 when the character has no basic attack granted, which is the
	 * Shield's case: it grants no attack damage and so has no hit to compose.
	 *
	 * THAT IS A STRIKE'S REACH. A PROJECTILE BASIC REACHES ITS RANGE, ruled
	 * 2026-10-16 (P7): the skill's `ScaledRangeCm`, the distance its bolt is
	 * clamped to, and not its Radius, which is the bolt's width.
	 */
	static float ReachCmOf(const UAbilitySystemComponent* AbilitySystem);

	/**
	 * Whether anything this character would attack is inside that reach.
	 *
	 * ASKED BEFORE SWINGING RATHER THAN LEFT TO THE SKILL, so the character does
	 * not swing at nothing. The skill would find no targets and do no harm, but
	 * "income for being in a fight rather than a filler action" is the design's
	 * own description and a swing at empty air is the filler action.
	 */
	static bool SomethingInReach(const AActor* Character, float ReachCm);

	/**
	 * Fires the basic attack, if this character has one granted.
	 *
	 * @param AimedAt the enemy a click swung at, or null. Ruled 2026-10-16
	 *        (P7-b): "a click attack on an enemy aims at that enemy, not at the
	 *        cursor". Given, it is written on the granted instance's
	 *        `ClickedTarget` for this use, which `AimPoint` answers.
	 *
	 * @return whether an ability was actually activated. False when there is no
	 *         basic attack granted, or when the ability system refused it.
	 */
	static bool Swing(UCataclysmAbilitySystemComponent* AbilitySystem, const AActor* AimedAt = nullptr);

	/**
	 * The whole decision, in one call: whether this character should swing right
	 * now, given how far its basic attack reaches.
	 *
	 * SEPARATE FROM Swing SO A TEST CAN REACH IT. Activating an ability needs a
	 * world, a granted spec and an avatar; deciding whether to needs none of
	 * those, and it is where every rule above meets.
	 */
	static bool ShouldSwingNow(const AActor* Character, float ReachCm);

	// ----------------------------------------------------------------------
	// Swinging at one chosen target, because a player presses a button now
	// ----------------------------------------------------------------------

	/**
	 * Whether this one target is something the character would attack, and near
	 * enough to attack.
	 *
	 * THE NARROW FORM OF `SomethingInReach`, WHICH ASKS ABOUT ANYTHING. Issue
	 * #1187 moved the basic attack onto the left mouse button, so the question
	 * stopped being "is a fight happening" and became "is the thing the player
	 * pointed at close enough to hit".
	 *
	 * IT ASKS THE SAME THREE QUESTIONS THE SPHERE SEARCH DOES -- hostile, not
	 * already dead, within reach -- rather than a distance alone, so a click on
	 * a corpse or on an ally does not start a swing.
	 */
	static bool TargetIsInReach(const AActor* Character, const AActor* Target,
								float ReachCm);

	/**
	 * Whether enough time has passed since the last swing to swing again.
	 *
	 * THE RATE LIMIT, WHICH USED TO BE THE TIMER ITSELF. While the basic attack
	 * fired from a repeating timer, the weapon's attack speed WAS the timer's
	 * interval and nothing else had to enforce it. A button can be pressed
	 * faster than any weapon swings, so removing the timer removed the rate
	 * limit with it and this is what puts it back.
	 *
	 * `Swing` REFUSING A SECOND COPY IS NOT THIS. That check asks whether the
	 * previous activation is still running, which is about the animation. A
	 * weapon whose animation is shorter than its interval would pass it and
	 * still swing faster than its attack speed allows.
	 *
	 * AN INTERVAL OF ZERO OR LESS MEANS NO RATE, which is what a character
	 * holding nothing reads, and the answer is false: never swing.
	 */
	static bool IntervalHasPassed(float LastSwingSeconds, float NowSeconds,
								  float IntervalSeconds);
};
