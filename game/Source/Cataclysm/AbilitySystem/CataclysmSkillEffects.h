// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmEnemyMoves.h"
#include "AbilitySystem/CataclysmStruckArea.h"
#include "AttributeSet.h"
#include "GameplayTagContainer.h"
#include "Templates/Function.h"
#include "CataclysmSkillEffects.generated.h"

class UAbilitySystemComponent;
class UDataTable;
class UGameplayAbility;
class UGameplayEffect;
struct FGameplayEffectContextHandle;
struct FActiveGameplayEffectHandle;
struct FGameplayEffectSpec;

// What a blow resolved to on its target, reported back by `ApplyDirectDamage`
// and `ApplyHit`. Issue #1156. Declared rather than included, because both take
// it by pointer and `CataclysmDamageCalculation.h` includes this header's
// neighbours -- a full include here is a cycle waiting to be written.
struct FCataclysmDamageResult;

/**
 * One enemy a blow landed on and what it landed, for a caller that acts on each afterwards: Relentless's burst, which
 * lays a Bleed and a Poison on what it lands on (`UCataclysmSkillEffects::ExplodeForOverkill`, the Shadow tree's slice
 * S6, 2026-12-20). `Landed` is `FCataclysmDamageResult::Landed`, everything the blow dealt after mitigation.
 */
struct FCataclysmBlowLanded
{
	TWeakObjectPtr<AActor> Target;
	float DealtToHealth = 0.0f;
	float Landed = 0.0f;
};

/**
 * How a hit reached its target, which decides two steps of the mitigation order.
 *
 * NOT WHAT THE HIT IS -- its damage and its damage type are elsewhere. This is
 * how it arrived, and it is the caller's to state because only the caller knows.
 *
 * THE RULE FOR `bIsArea` IS ABOUT HOW THE TARGET WAS FOUND, not about which
 * skill shape produced it. A hit that swept a volume and caught whatever was
 * inside is area damage; a hit that made contact with one target is direct. That
 * distinction is already in the code at every damage site, so nothing has to be
 * guessed from a shape's name: a projectile hits one thing while it travels and
 * sweeps a sphere when it detonates, and those are the same projectile.
 *
 * Both default to false, so a caller that says nothing deals an ordinary direct
 * blow. That is the common case and the safe one: the wrong default here would
 * make an attack unevadable rather than evadable.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmHitDelivery
{
	GENERATED_BODY()

	/** Area damage cannot be evaded. It can still be blocked. */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bIsArea = false;

	/**
	 * Bleed, poison, burn and the rest. An energy shield absorbs every kind but
	 * bleed (issue #2014; until then it absorbed none), and a tick restarts the
	 * shield's refill wait whatever its kind.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bIsDamageOverTime = false;

	/**
	 * The use of a skill this blow belongs to, as `UCataclysmAbilitySystemComponent::BeginAUse` numbered it, or 0 for a
	 * blow of no use. For "Each of your skills hits at most one enemy per use" (D1-1, the new-code drawbacks' slice 1,
	 * 2026-12-18), which `UCataclysmSkillEffects::ApplyHit` asks through
	 * `UCataclysmAbilitySystemComponent::MayStrikeInThisUse`.
	 *
	 * SET BY THE BLOWS A USE DEALS ITSELF: a sweep's (`UCataclysmSkillTemplate::HitEveryTarget`), a wall impact's, a
	 * movement skill's path and its blasts, and a fired projectile's (`ACataclysmProjectile::UseNumber`). 0 for every
	 * other blow -- a ground zone's tick, a minion's, a trap's, an echo, a share on an ally, a creature's -- so the row
	 * does not reach those.
	 */
	int32 UseNumber = 0;

	/**
	 * The use whose hit One Body passed on, for a blow it strikes, and nought for every other: a `UseNumber`, or a number
	 * below nought for a hit that belonged to no use. NOT `UseNumber` ITSELF, which would record the blow as one the use struck
	 * by itself. The Singularity's tree, 2026-12-22. See `UCataclysmNeighbourHits`.
	 */
	int32 PassedOnFromUse = 0;

	/**
	 * Whether this blow only repeats one the same use has dealt: Fault's second. One Body passes no such hit on. The echoes of
	 * Hollow Edge and of Phantom Blades raise no event at all, and an extra strike is told by `bIsAnExtraStrike`.
	 */
	bool bOnlyRepeatsAHit = false;

	/**
	 * Whether this is damage a character converted and has not yet taken: the bleed the Masochist's damage
	 * conversion lays on its own character. Ruled 2026-10-06. The effect is stamped with
	 * `UCataclysmSkillEffects::ConvertedDamageDataName`, and `UCataclysmDebuffs::Cleanse` keeps an effect that
	 * carries the stamp and nothing else a character laid on themselves. `UCataclysmVitalAttributeSet` reads the same
	 * stamp to keep the bleed's figure the same while its character moves (issues #918 and #2929). And the stamp keeps it out of
	 * the one bleed slot: each converted blow is its own effect, which no other application refreshes, replaces or is
	 * refreshed by (issue #2275, ruled 2026-11-01).
	 */
	bool bIsConvertedDamage = false;

	/**
	 * Whether this blow is the consequence of a death and not a blow the character struck: the explosion a slain
	 * enemy makes for its overkill. Ruled 2026-10-07. The effect is stamped with
	 * `UCataclysmSkillEffects::ConsequenceOfADeathDataName`, the hit announcement carries it as
	 * `FCataclysmHitNotice::bConsequenceOfADeath`, and `ACataclysmPlayerCharacter::OnSomethingWasHit` raises none
	 * of `hit_dealt`, `first_hit_dealt` and `critical_strike` for it.
	 *
	 * IT IS NOT DAMAGE OVER TIME AND IS NOT TREATED AS ONE. It changes nothing else: who is credited with a kill
	 * the blow makes, the `kill` event, leech and retaliation are each decided by their own flags.
	 */
	bool bIsConsequenceOfADeath = false;

	/**
	 * Whether this blow is one returned for a blow taken: a retaliation payment, a reflected melee hit, or a share of a
	 * blocked blow paid back. Issue #2749, ruled by the coordinating session on 2026-11-18 (B1). The effect is stamped
	 * with `UCataclysmSkillEffects::RetaliationDataName` and the hit announcement carries it as
	 * `FCataclysmHitNotice::bRetaliation`, so the player's hit log can say a blow was returned rather than struck.
	 *
	 * SET IN THREE PLACES: `UCataclysmRetaliation::Pay`, which pays both the retaliation stat and a reflected melee
	 * hit; `UCataclysmRetaliation::StrikeBack`, the creature modifier Thorns of Glass's blow for a hit taken since issue
	 * #2749 (B2), which until then gave the creature the retaliation stat that `Pay` paid; and the worn row that
	 * reflects a share of a blocked blow (`UCataclysmAbilitySystemComponent::ActOnEvent`). IT CHANGES NOTHING ABOUT WHAT THE BLOW DEALS: it is read by
	 * the announcement, and by the struck character's attribute set for whose hit a blow is and for Blood for Blood.
	 * Whether a returned blow can itself be returned is `bCannotBeRetaliatedAgainst`'s business.
	 */
	bool bIsRetaliation = false;

	/**
	 * Whether this blow is a minion's detonation: a hit of its caster's own skill, struck from where a minion of the
	 * caster's went off. The caster is the attacker and is credited with the kill, so without this nothing on a death says
	 * that a minion made it. The effect is stamped with `UCataclysmSkillEffects::MinionsDetonationDataName`, the record of
	 * the blow keeps it as `FCataclysmLastBlow::bAMinionsDetonation`, and the death notice carries it.
	 *
	 * SET IN ONE PLACE: `ACataclysmMinion::ExplodeSetOffBy`. A minion no summon skill raised bursts in its own name and
	 * needs none. It changes nothing about how the blow resolves. The Necromancer tree edit's change 9, 2026-12-21.
	 */
	bool bIsAMinionsDetonation = false;

	/**
	 * Whether this blow is a minion's part of a hit on another minion, which Bound Bones divided. Such a part is not divided
	 * again. The effect is stamped with `UCataclysmSkillEffects::PartOfADividedHitDataName`, which
	 * `UCataclysmVitalAttributeSet` reads before it asks `UCataclysmNecromancerArmy::OwnPartOfADividedHit`.
	 *
	 * SET IN ONE PLACE: `UCataclysmNecromancerArmy::SendDividedHits`. The Necromancer tree edit's change 6, 2026-12-21.
	 */
	bool bIsAPartOfADividedHit = false;

	/**
	 * Whether this blow is a minion's strike at an enemy its summoner hit: Strength in Numbers, "These strikes count as the
	 * minions' own hits and kills and never set off more of them". Under Conduit such a blow is the summoner's hit too, and
	 * this is what keeps it from setting off the next. Stamped with
	 * `UCataclysmSkillEffects::StrikeWithTheSummonerDataName`; the hit announcement carries it as
	 * `FCataclysmHitNotice::bStrikeWithTheSummoner`.
	 *
	 * SET FOR `UCataclysmNecromancerArmy::StrikeWithYou`, by `ACataclysmMinion::DeliverBlowTo` for a minion's blow and by
	 * that function itself for a thrall's, AND KEPT ON THE HALF OF ONE THAT UNCHAINED FURY CHAINS TO ANOTHER ENEMY
	 * (`UCataclysmSkillEffects::SetOffTheCommandersOnHitEffects`). The Necromancer tree edit's change 4, 2026-12-21.
	 */
	bool bIsAStrikeWithTheSummoner = false;

	/**
	 * This blow cannot kill the player: when it would take the player's health to nought it leaves 1 instead. A minion,
	 * a gadget or a creature it lands on is not saved. The owner's ruling of 2026-12-21 for Thorns of Glass: "thorns of
	 * glass is still ridiculous. I think we just need to make it so it can't kill you."
	 *
	 * SET IN TWO PLACES: `UCataclysmRetaliation::StrikeBack`, and an echo of Echoes of the Void (`FCataclysmVoidModifiers`,
	 * 2026-12-22). The effect is stamped with `UCataclysmSkillEffects::CannotKillThePlayerDataName`, and `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`
	 * reads it as the first of its saves from a lethal blow, so a save that costs something (a cooldown, the Fervour
	 * pool, the Demon King's reprieve) is never spent on a blow that could not have killed. A hit only: a damage over
	 * time tick is not saved by it, which is why both also carry no ailment chance. AND THE WHOLE BLOW LANDS AT
	 * ONCE on the player: no share of it is delayed (`UCataclysmDelayedDamage`) and none becomes Bleeding
	 * (`UCataclysmDamageConversion`), because either could kill afterwards. Ruled by the coordinating session that day.
	 */
	bool bCannotKillThePlayer = false;

	/**
	 * This blow cannot be evaded, whatever the target's evasion is. Ruled 2026-10-07 for the action
	 * `strike_target`: "When you evade a ranged attack, throw an attack dealing 20-70% of your attack damage at
	 * that enemy", whose thrown attack "cannot be evaded back into a loop and raises no dodge event of its own".
	 *
	 * THE BLOW SAYS SO BECAUSE EVASION IS ROLLED ON THE TARGET. The effect is stamped with
	 * `UCataclysmSkillEffects::CannotBeEvadedDataName`, `UCataclysmVitalAttributeSet` reads the stamp into
	 * `FCataclysmIncomingHit::bCannotBeEvaded`, and the evasion step of `UCataclysmDamageCalculation::Resolve`
	 * is skipped for it. A blow that skips that step is never reported evaded, so the character it strikes
	 * never reaches `UCataclysmAbilitySystemComponent::NoteEvaded` for it and raises no `dodge`.
	 *
	 * IT IS NOT AREA DAMAGE, which is the other thing a caller could set to skip the step. Area damage is a
	 * different fact about a blow and other rules read it. This changes evasion and nothing else: the blow can
	 * still be blocked, and armour and resistance meet it as they meet any blow.
	 */
	bool bCannotBeEvaded = false;

	/**
	 * The target cannot reduce or mitigate this blow. Ruled 2026-10-12 under the owner's delegation, for
	 * "Retaliation damage cannot be reduced or mitigated by the attacker". `UCataclysmRetaliation::Pay` is the one
	 * writer, for a retaliating character whose rows hold `UCataclysmRetaliation::CannotBeMitigatedStat`.
	 *
	 * "MITIGATED" IS SIX STEPS OF THE TARGET'S AND NOT ITS POOLS. `UCataclysmDamageCalculation::Resolve` skips, for
	 * a blow that carries this: evasion, block, armour, resistance, damage reduction (the capped line and the
	 * multiplicative one), and the target's `damage_taken`. It still meets the temporary absorb, mana and the
	 * energy shield, which are pools the target holds and not reductions of the blow.
	 *
	 * THE FLAG NEVER LOWERS A BLOW. Ruled 2026-10-12. Resistance is skipped only when the figure the blow meets
	 * is above nought, and `damage_taken` only when its net effect on the blow is a reduction. A target whose
	 * resistance is below nought, or that takes more damage than normal, takes as much from this blow as from the
	 * same blow without the flag.
	 *
	 * IT IS NOT AN IMMUNITY BYPASS. A creature that takes no damage, the no-damage window and the window against
	 * one damage type are read by `UCataclysmVitalAttributeSet` after the calculation and empty this blow as they
	 * empty any other. What the calculation does not touch is listed at `FCataclysmIncomingHit::bCannotBeMitigated`.
	 *
	 * THE BLOW SAYS SO BECAUSE EVERY ONE OF THE SIX IS READ ON THE TARGET, as `bCannotBeEvaded` above says of
	 * evasion. The effect is stamped with `UCataclysmSkillEffects::CannotBeMitigatedDataName` and
	 * `UCataclysmVitalAttributeSet` reads the stamp into `FCataclysmIncomingHit::bCannotBeMitigated`. It is still a
	 * blow written to the Damage attribute, so it raises what a blow raises: the hit notice, the death notice and
	 * the retaliating character's `retaliation_dealt`.
	 */
	bool bCannotBeMitigated = false;

	/**
	 * Per cent of the target's armour this blow ignores because a modifier NAMED the kind of thing that
	 * struck it. Nought for every blow but one. Ruled 2026-10-07 for "Your traps ignore 20%-40% of enemy
	 * armor": a trap's blow carries what its summoner's `armor_penetration` rows requiring `Type.Trap` come
	 * to. `ACataclysmMinion::AttackTarget` is the one writer.
	 *
	 * IT IS NOT `bCannotPenetrate` TURNED OFF. A minion's blow still takes none of its attacker's two
	 * penetration attributes and no piercing weapon's share; that flag is read exactly as before. This is a
	 * figure the caller worked out, stamped on the effect under
	 * `UCataclysmSkillEffects::NamedArmorPenetrationDataName` and added to
	 * `FCataclysmIncomingHit::ArmorPenetration` by `UCataclysmVitalAttributeSet` whether or not the blow may
	 * otherwise penetrate.
	 *
	 * THE SAME UNITS AND THE SAME LIMITS AS ANY ARMOUR PENETRATION. `UCataclysmDamageCalculation::Resolve`
	 * clamps the whole share ignored to between nought and 100, and a defender whose armour cannot be ignored
	 * (`armor_penetration_suppressed`, the Ravager's Ironhide) ignores this figure too.
	 */
	float NamedArmorPenetrationPercent = 0.0f;

	/**
	 * Whether this blow was struck by a worn row in answer to an event, and not by the character's own skill or
	 * basic attack: the hit the action `strike_target` deals (ruled 2026-10-07), and since 2026-12-23 every blow a row
	 * deals so: the smites of `ActOnNearby`, a share of maximum or of missing health, and Frenzy's chain.
	 *
	 * SUCH A BLOW IS NOT RECORDED AS ITS ATTACKER'S FIRST BLOW ON THE TARGET. A row's hit is dealt while its wearer
	 * is acting on an event, when none of the wearer's own rows can act. Recorded then, it would use up the
	 * wearer's "first hit against each enemy" for that enemy at a moment the row for it cannot fire, and the row
	 * would never fire for that enemy at all. The effect is stamped with
	 * `UCataclysmSkillEffects::RowsAnswerToAnEventDataName` and `UCataclysmVitalAttributeSet` skips `NoteStruckBy`
	 * for it, though it still notes the time, for what asks whom the attacker damaged a moment ago.
	 *
	 * AND `ApplyHit` SETS NONE OF THE ATTACKER'S ON-HIT EFFECTS OFF FOR IT: no extra strike of Flurry of the Dead, no crow at
	 * a critical strike, no chain of a melee hit, no count of hits on burning enemies, and none of a commander's under
	 * Conduit. A MARK OF ITS OWN, and not `bIsConsequenceOfADeath`: this is
	 * a blow the character struck, where an explosion at a death is not.
	 */
	bool bIsARowsAnswerToAnEvent = false;

	/**
	 * Whether this blow is the explosion a damage over time ailment makes when it ends by time: the blow
	 * `UCataclysmSkillEffects::ExplodeAtAnAilmentsEnd` deals. Ruled 2026-10-13, for "Your burn effects have a
	 * 20%-40% chance to explode for double their remaining damage when they expire".
	 *
	 * IT IS NOT A BLOW ITS APPLIER STRUCK. The effect is stamped with
	 * `UCataclysmSkillEffects::ExplosionAtAnAilmentsEndDataName`, the hit announcement carries it as
	 * `FCataclysmHitNotice::bExplosionAtAnAilmentsEnd`, and `ACataclysmPlayerCharacter::OnSomethingWasHit` raises
	 * none of `hit_dealt`, `first_hit_dealt` and `critical_strike` for it. `UCataclysmVitalAttributeSet` skips
	 * `NoteStruckBy` for it, so it is not recorded as its applier's first blow on what it strikes. It changes
	 * nothing else: the blow is announced, it is a combat event for both sides, and a kill it makes is its
	 * applier's.
	 *
	 * A MARK OF ITS OWN, and not `bIsConsequenceOfADeath`: nothing died. That mark would read the same to the two
	 * places that read it today, and would say of this blow something that is not so to whatever reads it next.
	 */
	bool bIsAnExplosionAtAnAilmentsEnd = false;

	/**
	 * Whether this blow is one of Flurry of the Dead's extra strikes (`UCataclysmShadowImages::StrikeAgain`). A full hit
	 * for damage, critical strike, ailments AND ON-HIT EFFECTS: the project owner's ruling of 2026-11-26 ("yes"), so
	 * `ACataclysmPlayerCharacter::OnSomethingWasHit` raises `hit_dealt` and `critical_strike` for it and pays the critical
	 * strike's Fervour as for any hit. Stamped with `UCataclysmSkillEffects::ExtraStrikeDataName`; the hit announcement
	 * carries it as `FCataclysmHitNotice::bExtraStrike`, so a listener can tell it from the hit it repeats. WHAT STOPS
	 * AN EXTRA STRIKE STRIKING AGAIN is not this mark but `bIsARowsAnswerToAnEvent`, which `StrikeAgain` also sets.
	 */
	bool bIsAnExtraStrike = false;

	/**
	 * Whether this blow applies none of its STRIKER's on-hit enemy modifiers: Infernal Brand, Withering Blows, Touch
	 * of Nothing, Mortal Reminder and Haunt. Set by `ACataclysmPsykerCharacter::PulseSteadyDamage` for Psychic
	 * Pressure and the pillar beams, and by `UCataclysmNecromancerArmy::SendDividedHits` for a part of a hit on another
	 * minion (2026-12-21). Ruled by the coordinating session on 2026-12-05, by issue #2874's reasoning that a
	 * tick is not a hit: steady damage is not a blow a player can answer. The owner's fight of 2026-12-05 died to five
	 * Infernal Brand explosions of 560 whose stacks were 2.2-health beams, two or three a second.
	 *
	 * IT CHANGES NOTHING ELSE. The blow is still a hit, met by the target's defences, announced, and a combat event
	 * for both sides. The STRUCK character's own answers -- Beguiling, Funeral Pyre, Soul Tether -- are not its
	 * striker's modifiers and are left as they were. Stamped with
	 * `UCataclysmSkillEffects::AppliesNoOnHitModifiersDataName` and read where `UCataclysmVitalAttributeSet` calls
	 * the five. A MARK OF ITS OWN, and not `bIsDamageOverTime`: that one also changes the energy shield's rules, its
	 * refill wait, the damage over time multipliers and what the hit log calls the blow.
	 */
	bool bAppliesNoOnHitModifiers = false;

	/**
	 * The blow was struck in melee. Issue #1032.
	 *
	 * SET FROM THE SKILL'S OWN TAGS IN `ApplyHit`, the same way and in the same
	 * place `bIsArea` is, and combined with whatever the caller said rather than
	 * overriding it. Both sides already state it: `Type.Melee` is on six of the
	 * seven enemy abilities since issue #1020 and on 27 rows of
	 * `game/Data/WeaponSkills.csv`, including every Fist skill the Masochist
	 * uses.
	 *
	 * IT TRAVELS AS A TAG ON THE EFFECT because nothing else crosses to the
	 * defender. A skill's tags are used where the blow is BUILT -- to look up
	 * what its damage should be -- and are not carried to whoever it lands on;
	 * only the handful `ApplyTypedSpec` puts on the spec make that journey. This
	 * is the fifth.
	 *
	 * MUTILATION MASTERY IS WHAT NEEDED IT: "Your melee critical strikes have a
	 * 5% chance per point to apply Bleeding." The rule fires in
	 * `UCataclysmVitalAttributeSet`, on the defender, where the skill is long
	 * out of scope.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bIsMelee = false;

	/**
	 * The blow came from range. Issue #666.
	 *
	 * SET FROM THE SKILL'S OWN TAGS IN `ApplyHit`, beside `bIsMelee` and combined
	 * with whatever the caller said the same way. `IsRanged` accepts
	 * `Type.Ranged` or `Type.Projectile`, because a projectile is ranged, and
	 * `ApplyTypedSpec` puts `Type.Ranged` on the damage effect so the defender can
	 * read it. "You take 10%-30% more damage from ranged attacks" is what asks.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bIsRanged = false;

	/**
	 * The blow was a spell. Issue #666.
	 *
	 * SET FROM `Type.Spell` ON THE SKILL IN `ApplyHit`, which is `IsSpell`, and
	 * carried to the defender as that tag. "You take 20%-40% less damage from
	 * spells" is what asks.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bIsSpell = false;

	/**
	 * This blow may not critically strike, whatever the attacker's chance is.
	 *
	 * FOR A SUMMONED MINION. A minion's damage is dealt in its summoner's name,
	 * so the attacker the engine reads a critical strike chance off is the
	 * player. The design says "a minion takes neither the summoner's critical
	 * strike chance nor its multiplier" and set minion damage at the top of its
	 * band because a minion has no critical strike layer to compound with.
	 * See "A minion reaches its summoner through exactly three channels"
	 * and "Each grants 1.0% increased minion damage per point" in
	 * `docs/Cataclysm_GDD_v2.md`.
	 *
	 * A DAMAGE OVER TIME TICK DOES NOT NEED THIS. It is already excluded by
	 * `bIsDamageOverTime`, which the defender's attribute set reads directly.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bCannotCriticallyStrike = false;

	/**
	 * This blow is a critical strike whatever the roll, should it land, at the attacker's multiplier. ONE WRITER: an
	 * `echo_hit_later` echo of a hit that was critical, Flaying Lash's second crack (WAR-WHP-H-4), ruled by the
	 * coordinating session 2026-12-10 (J1c): the echo copies the first crack's critical outcome. Handed to the defender
	 * as `CertainCriticalDataName`. It does not use up a next-hit critical strike charge, which only a hit that the
	 * charge made critical spends. Ignored when `bCannotCriticallyStrike` is set.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bCertainCritical = false;

	/**
	 * The critical strike multiplier, in per cent, this blow is dealt at should it critically strike, in place of the
	 * one the defender would ask the attacker for. Nought, the default, asks as before. ONE WRITER: an `echo_hit_later`
	 * echo of a critical hit, Flaying Lash's second crack, which carries the multiplier its first crack was dealt at.
	 * Issue #3258, ruled by the coordinating session 2026-12-11 (Option 2): the echo is struck as a direct blow, which is
	 * not marked melee, so asking again would miss every `crit_multiplier` row scoped to `Type.Melee`. Handed to the
	 * defender as `CarriedCritMultiplierDataName`.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	float CarriedCritMultiplier = 0.0f;

	/**
	 * What part of this blow, from nought to 1, neither a critical strike nor "non-critical strikes deal less" changes.
	 * ONE WRITER: `UCataclysmSkillEffects::ApplyHit`, for what Shield Bash adds after a block, "bonus damage equal to the
	 * largest amount you blocked" (ruled 2026-12-23). A SHARE OF THE BLOW AND NOT AN AMOUNT, so a rule that raises, lowers or
	 * divides the whole blow on its way changes this part by as much. Handed to the defender as
	 * `ShareNoCriticalChangesDataName`.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	float ShareNoCriticalChanges = 0.0f;

	/**
	 * This blow is a critical strike ALREADY PRICED at this multiplier, in per cent; nought, the default, for every other
	 * blow. ONE WRITER: a raised minion's blow that Master's Edge made critical (`ACataclysmMinion::PriceBlowAgainst`),
	 * whose figure already holds the multiplier. The defender reports the hit critical, should it land, at this
	 * multiplier, and never rolls or multiplies it again. Until 2026-12-20 such a blow was dealt larger and reported as
	 * a plain hit, so no on-critical effect heard it, with Conduit or without. Ruled by the coordinating session that
	 * day. Handed to the defender as `PricedCriticalDataName`; it works with `bCannotCriticallyStrike` set, as a
	 * minion's always is, because the blow does not crit here: it was critical when it was priced.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	float PricedCriticalMultiplier = 0.0f;

	/**
	 * This blow ignores none of the target's armour or resistance.
	 *
	 * FOR A SUMMONED MINION, and for the same reason the flag above exists. A
	 * minion's damage is dealt in its summoner's name, so the attacker the engine
	 * reads a penetration figure off is the player. The design blocks it: "A
	 * minion does not take the summoner's weapon damage, flat added damage,
	 * attack speed, critical strike chance or multiplier, penetration...", under
	 * the general rule that a minion reaches its summoner through exactly three
	 * channels and nothing else crosses. See `docs/Cataclysm_GDD_v2.md:1747`.
	 *
	 * IT COVERS THREE ROUTES RATHER THAN TWO. The attacker's `Penetration` and
	 * `ArmorPenetration` attributes are the obvious two. The third is the
	 * summoner's weapon: a piercing weapon makes `Resolve` ignore a further 20%
	 * of the target's armour, and the weapon is read off the effect causer, which
	 * for a minion's blow is also the summoner. Issue #659.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bCannotPenetrate = false;

	/**
	 * This blow carries none of the attacker's weapon sub-type effects.
	 *
	 * FOR A SUMMONED MINION, the third exclusion built for the same reason as the
	 * two above. The weapon a hit is credited to is read off the effect causer,
	 * and a minion's damage is dealt in its summoner's name, so without this a
	 * sword in the player's hand makes its imps deal 10% more to health and a
	 * wand makes them strip 10% more energy shield.
	 *
	 * BLOCKED BY THE DESIGN'S GENERAL RULE rather than by a sentence naming
	 * sub-types: "A minion reaches its summoner through exactly three channels,
	 * and nothing else crosses", then "Everything else is blocked unless a
	 * modifier says minion". A weapon sub-type is not one of the three.
	 * `docs/Cataclysm_GDD_v2.md:1747`. Issue #676.
	 *
	 * IT OVERLAPS WITH `bCannotPenetrate` ON PIERCING, on purpose: piercing's
	 * whole effect is armour penetration, so both flags block it and a hit needs
	 * only one of them to be free of it.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bCarriesNoWeaponSubType = false;

	/**
	 * This blow gives its attacker no leech.
	 *
	 * FOR A SUMMONED MINION, the fourth exclusion built for the same reason as
	 * the three above. Leech is read off the attacker when a hit lands.
	 *
	 * UNTIL ISSUE #1515, on 2026-09-17, a minion's damage was dealt in its
	 * summoner's name, and without this flag a Ravager's imps would have healed
	 * the Ravager with every blow they struck. THAT IS NO LONGER WHY IT IS
	 * HERE: a minion is its own instigator now, so it heals nobody else of its
	 * own accord. What the flag forbids today is a minion leeching from figures
	 * of ITS OWN, which the design does not ask for and no data can produce;
	 * `CataclysmMinion.cpp` states that where the flag is set, and it is kept so
	 * that the change of instigator moved no behaviour. Issue #2010 corrected
	 * this paragraph, which had gone on saying the old reason in the present
	 * tense and had already sent one reader to the wrong answer.
	 *
	 * THE DESIGN NAMES LEECH OUTRIGHT among what does not cross: "A minion does
	 * not take the summoner's weapon damage, flat added damage, attack speed,
	 * critical strike chance or multiplier, penetration, armour, evasion,
	 * block, resistances, energy shield, leech, movement speed..." Issue #895.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bCannotLeech = false;

	/**
	 * This blow provokes no retaliation from what it strikes.
	 *
	 * FOR A SUMMONED MINION, and the only one of its six exclusions that
	 * protects the summoner rather than the target. Retaliation is dealt back to
	 * the effect's CAUSER, which is the summoner for a minion's blow, so without
	 * this a Ritualist standing at range would take damage every time one of its
	 * imps struck a retaliating enemy.
	 *
	 * THE CAUSER AND NOT WHO THE BLOW IS CREDITED TO. Since issue #1515 a
	 * minion's hit is credited to the minion unless its summoner holds the
	 * Conduit keystone, while the causer stays the summoner either way, so this
	 * exclusion is needed whatever the keystone says.
	 *
	 * BLOCKED BY THE DESIGN'S GENERAL RULE, the same one that blocks the weapon
	 * sub-type: "A minion reaches its summoner through exactly three channels,
	 * and nothing else crosses." Issue #895.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bCannotBeRetaliatedAgainst = false;

	/**
	 * This blow carries no chance to apply an ailment. Issue #899.
	 *
	 * FOR A SUMMONED MINION, the sixth of its exclusions. `ApplyHit` works out
	 * a blow's chances from its attacker, and a minion's blow is dealt in its
	 * summoner's name, so without this every imp would carry its summoner's
	 * chance to bleed from gear. The design names it among what does not cross:
	 * "A minion does not take the summoner's ... chance to apply an ailment".
	 * That is the rule WITHOUT CONDUIT. Under Conduit the summoner's chances
	 * still do not travel on the blow; they join the minion's own roll where it
	 * lands (`UCataclysmAilments::RollForAFollowersBlow`, ruled 2026-12-20).
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bCarriesNoAilmentChance = false;

	/**
	 * This blow reports no distance to its target, so a row conditioned on
	 * one grants nothing for it. Issue #1596.
	 *
	 * THE SIXTH OF THE EXCLUSIONS A MINION'S BLOW SETS, and it is here for
	 * the reason the five above are: a minion strikes with the SUMMONER as
	 * the attacker, so every attacker-side reading reaches it unless it is
	 * stopped. A distance measured on that blow would be the summoner's
	 * distance to the minion's target.
	 *
	 * THAT NUMBER IS DEFENSIBLE AND IS REFUSED ANYWAY. "Enemies within 5
	 * meters of you" is a question about where the WEARER stands, so the
	 * summoner's distance is arguably the right reading. The refusal is not
	 * about the number: a player's conditional damage bonus should not reach
	 * a minion's blow at all, which is how the genre works. Path of Exile
	 * treats a minion's actions as separate from its summoner's, and Last
	 * Epoch's own documentation says a character's modifiers do not apply
	 * unless minions are specified. `docs/DECISIONS.md` carries the sources.
	 *
	 * SAID HERE RATHER THAN LEFT TO HAPPEN BY ITSELF. A row scoped to a
	 * skill tag already cannot match a minion's blow, because that blow
	 * passes no tags -- but that is a coincidence, not a safeguard, and it
	 * would disappear the moment a minion's blow carried its skill's tags.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bCarriesNoTargetDistance = false;

	/**
	 * This blow reports no STATE of its target, so a row conditioned on one
	 * grants nothing for it. Issue #45.
	 *
	 * THE EIGHTH OF THE EXCLUSIONS A MINION'S BLOW SETS, and the second of the
	 * kind the one above is. The first six each stop a CAPABILITY of the
	 * summoner's from crossing -- its critical strike, its penetration, its
	 * weapon, its leech, its ailment chances -- and in each case the number that
	 * would have crossed was simply the wrong number. These last two are refused
	 * on a different ground: a player's conditional damage bonus should not reach
	 * a minion's blow at all, which is how the genre works. Path of Exile treats
	 * a minion's actions as separate from its summoner's, and Last Epoch's own
	 * documentation says a character's modifiers do not apply unless minions are
	 * specified. `docs/DECISIONS.md` carries the sources.
	 *
	 * IT IS A SEPARATE FLAG FROM THE DISTANCE ABOVE BECAUSE IT EXCLUDES A
	 * DIFFERENT READING, not because the reason differs. The distance one is
	 * refused even though the number it would report is defensible; this one is
	 * refused even though the state it would report is simply CORRECT -- whether
	 * the minion's target is staggered is a fact about that target and does not
	 * depend on who struck it. Only the ownership of the bonus decides it.
	 *
	 * A MINION SETS BOTH TOGETHER AND ALWAYS WILL. If a third reading of the
	 * target ever appears, the three should become one flag rather than three.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	bool bCarriesNoTargetState = false;

	/**
	 * The base critical strike chance of the skill dealing this blow, or -1 to
	 * take whatever the attacker's own attribute holds.
	 *
	 * THE ONLY NUMBER ON THIS STRUCT, and it is here because critical strike
	 * chance belongs to the skill rather than to the character. The design says
	 * so twice: its stat source table names "the skill being used" as the source,
	 * and the sentence after it is "A character has no critical strike chance in
	 * the abstract." A character holds six skills at once and has one
	 * `CritChance` attribute, so the skill's own figure has to travel with the
	 * hit instead of being written onto the character. Issue #657.
	 *
	 * -1 IS THE ORDINARY CASE. Every one of the 398 rows of the weapon skill
	 * matrix leaves the Crit Chance column blank today, and an enemy's attack, a
	 * minion's blow and a burning patch of ground never had a skill row at all.
	 * All of them take the attacker's attribute, which is what happened before
	 * this existed.
	 *
	 * ZERO IS A REAL ANSWER, so it cannot be the sentinel. A skill designed never
	 * to critically strike states 0 and gets 0.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	float CritChancePercent = -1.0f;

	/**
	 * What the skill dealing this blow cost, as a percentage of the attacker's
	 * maximum health, or -1 for a blow with no skill behind it.
	 *
	 * THE SECOND NUMBER ON THIS STRUCT, and it is here for the same reason as
	 * the first. The Masochist's Grand Tithe node reads "a skill whose health
	 * cost is above 10% of your maximum health deals 4% increased damage per
	 * point", which asks about the SKILL rather than the character, so no state
	 * built from the character alone can answer it.
	 * `UCataclysmSkillEffects::ApplyHit` receives the skill's tags and not the
	 * skill, so the number has to travel with the blow. Issue #983.
	 *
	 * -1 IS THE ORDINARY CASE. An enemy's attack, a minion's blow and a burning
	 * patch of ground never had a skill behind them, and every one of those
	 * correctly refuses a condition about what a skill cost.
	 *
	 * ZERO IS A REAL ANSWER, so it cannot be the sentinel, exactly as for the
	 * critical strike chance above. A skill that was used and charged nothing
	 * reports zero, which is every skill in the game except Blood Pyre for a
	 * character with no point in the Deeper Cuts node.
	 *
	 * THREADED ON PURPOSE, AND NOT THE SAME VALUE AS THE BLOW CONTEXT'S. Issue
	 * #1602, ruled 2026-09-14. The cost is passed from the caller that knows it
	 * down to the lookup that needs it, through eight signatures and two stored
	 * members, because it exists BEFORE any blow does: a projectile carries it
	 * from firing to landing, and the structure describing a blow is built only
	 * when one lands. There is no second copy that can disagree, so this is not
	 * the duplication issue #1581 was about. Do not merge it onto the blow
	 * context; the same note sits at each of the three declarations.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	float SkillHealthCostPercent = -1.0f;

	/**
	 * How far the attacker had moved on foot since its own last melee attack when
	 * the skill behind this blow was paid for, in metres. Issue #41, slice 2.
	 *
	 * HERE FOR THE REASON THE SKILL'S COST ABOVE IS. It belongs to the skill and
	 * to the moment it was used, and `UCataclysmSkillEffects::ApplyHit` receives
	 * the skill's tags rather than the skill, so the number has to travel with the
	 * blow, for a damage row scaled by it. No row is today: Headlong reads the
	 * same figure for the attack's reach, off the skill itself.
	 *
	 * NOT THE DISTANCE TO THE TARGET, which the hit notice carries separately
	 * under that name.
	 *
	 * -1 IS THE ORDINARY CASE. A creature's attack, a minion's blow and a burning
	 * patch of ground never had a skill behind them, and each is worth nothing to a
	 * scale by how far a skill's user had walked.
	 *
	 * ZERO IS A REAL ANSWER, so it cannot be the sentinel: it means the attacker
	 * had not moved on foot since its own last melee attack.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	float MetresMovedBeforeBlow = -1.0f;

	/**
	 * How far the charge dealing this blow had gone when the blow landed, in
	 * metres. Ruled 2026-10-08, for "Charge skills deal 30%-60% bonus damage
	 * proportional to distance traveled".
	 *
	 * NOT `MetresMovedBeforeBlow` ABOVE, AND THAT FIELD IS UNTOUCHED. That one
	 * is the distance walked BEFORE the skill was pressed and belongs to
	 * Headlong and to the scale `metres_moved_since_melee_attack`. This is the
	 * ground the skill itself covered AFTER the press. A scale on the field
	 * above would have paid a charge for walking up to the press.
	 *
	 * FILLED IN ONE PLACE, `UCataclysmSkillTemplate::HitTargets`, from what
	 * `UCataclysmMovementSkill` says of its own blow, and only for a movement
	 * skill whose mode is a charge:
	 *
	 *   a charge that moves at once   from where it began to where it arrived
	 *   a charge that walks           the walk SO FAR when this blow lands
	 *
	 * -1 IS THE ORDINARY CASE: every blow that is not a charge's own. That is
	 * every other skill shape and every other movement mode, a creature's
	 * attack, a minion's blow, a tick, and the two hits a worn row gives a
	 * movement skill (the hit along the path and the explosions at both ends),
	 * which build deliveries of their own and are told no distance.
	 *
	 * ZERO IS A REAL ANSWER: a charge that struck before it had moved.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	float MetresCharged = -1.0f;

	/**
	 * The range the charge dealing this blow used, in metres: its stated range
	 * after the character's increases to skill range, which is how far it was
	 * allowed to go. Ruled 2026-10-08. Filled with `MetresCharged` above and -1
	 * whenever that is; `ECataclysmStatScale::ShareOfRangeMoved` divides the one
	 * by the other.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	float ChargeRangeMetres = -1.0f;

	/**
	 * How many enemies the attack this blow belongs to struck together. Issue
	 * #1515.
	 *
	 * SET ONCE PER ATTACK by `UCataclysmSkillTemplate::HitTargets`, before any of
	 * its blows is priced, and the same for every blow of that attack --
	 * including both halves of a Consume split, which `HitScaled` deals in two
	 * calls. What one attack is, and why an enemy that evades still counts, is
	 * `FCataclysmStatConditions::EnemiesStruckTogether`.
	 *
	 * ALSO SENT TO THE DEFENDER, under `EnemiesStruckTogetherDataName`, because
	 * armour penetration is asked for where the blow lands. Sundering ignores
	 * armour when "they hit three or more enemies at once".
	 *
	 * -1 IS THE ORDINARY CASE for a blow no skill dealt as part of a group: a
	 * creature's attack, a minion's blow, a projectile striking in flight, a
	 * patch of burning ground. Each refuses a condition about the count.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	int32 EnemiesStruckTogether = -1;

	/**
	 * The increased damage this attack bought with Fervour, in percent. Issue
	 * #1515.
	 *
	 * `Ravager_basic_b_b2` Bought With Ruin: "Each enemy your melee attack hits
	 * beyond the first costs 2 Fervour and deals +3% increased damage per
	 * point. If you cannot pay, the attack still hits but gains nothing."
	 * `UCataclysmFervour::BuyDamageForEnemiesStruckTogether` decides it once for
	 * the whole attack, and `ApplyHit` adds it into the increases on every blow
	 * of that attack.
	 *
	 * ZERO WHEN NOTHING WAS BOUGHT, which is every blow of a character without
	 * the node and every attack the character could not pay for.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	float IncreasedDamageBoughtPercent = 0.0f;

	/**
	 * Increased damage the use spent from next-use charges, in percentage
	 * points. Issue #1833, phase 2: "your next skill deals 30%-60% increased
	 * damage". `UCataclysmSkillTemplate::SpendHeldNextUseCharges` decides it
	 * once when the use is paid for, and `ApplyHit` adds it into the increases
	 * on every blow of that use, as it does the damage bought above.
	 *
	 * ZERO WHEN NOTHING WAS SPENT, which is every blow the game dealt before
	 * this existed.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	float IncreasedDamageSpentPercent = 0.0f;

	/**
	 * What the use's spent effectiveness charges multiply every blow by: 3
	 * for "your next skill is cast at 300% effectiveness", 1 for none. Issue
	 * #1833, timed grants. A "more", so it multiplies the finished figure
	 * rather than joining the increases above.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	float DamageMultiplierSpent = 1.0f;

	/**
	 * The attacker's chance to apply each ailment with this blow, in percent,
	 * keyed by the name it travels under on the damage effect. Issue #899.
	 *
	 * HERE FOR THE REASON THE TWO FIGURES ABOVE ARE. The chances belong to the
	 * attacker and are worked out with the skill's tags, which `ApplyHit` holds
	 * and the defender never sees, so they have to travel with the blow.
	 *
	 * `ApplyHit` FILLS IT, adding to whatever a caller put here, because the
	 * design sums every source of a chance. A tick of damage over time and a
	 * blow marked `bCarriesNoAilmentChance` carry none of it, whatever is here.
	 *
	 * EMPTY IS THE ORDINARY CASE: every enemy, every minion, and every character
	 * with no chance to apply anything. `UCataclysmAilments` names the keys.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	TMap<FName, float> AilmentChances;

	/**
	 * The ailments the skill dealing this blow lays by its own sentence, or a running buff lays with it, one bit each
	 * (`UCataclysmAilments::BitOf`). The blow does not roll those: whoever set this lays each once through
	 * `UCataclysmAilments::LayStated`, or `ApplyBurn` for a burn, with the character's own chance in its strength.
	 * Nought for a blow that lays none of its own, and for an extra strike, which nothing is laid after.
	 */
	int32 AilmentsItsSkillLays = 0;

	/**
	 * The share of the target's current health each tick of this effect takes,
	 * as a fraction, so 0.01 is 1%. Or -1 for every effect that is not Void
	 * Splinter. Issue #915.
	 *
	 * A SHARE AND NOT AN AMOUNT, because the amount is not known when the effect
	 * lands: it is a share of the health the target has at each tick, so it
	 * falls as the target does. `ApplyTypedSpec` writes it onto the effect, and
	 * the target's `UCataclysmVitalAttributeSet` turns it into damage when a
	 * tick arrives. `UCataclysmSkillEffects::ApplyShareOfHealthOverTime` is the
	 * one caller that sets it.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	float ShareOfCurrentHealth = -1.0f;

	/**
	 * The `Element.*` tag of the skill dealing this blow, for colour only.
	 *
	 * WHAT IT IS FOR. A player's effects were all drawn white because the only
	 * damage type anything could see was the attacker's, and a player's hits
	 * carry none. This carries the skill's own, which the skill row states and
	 * which nothing was reading. Issue #803.
	 *
	 * IT NEVER DECIDES A RESISTANCE. `UCataclysmSkillEffects::ApplyTypedSpec`
	 * puts it on the damage effect together with
	 * `Data.ElementIsForColourOnly`, and that marker is what stops the defender
	 * treating it as a damage type. See the marker's own declaration on
	 * `UCataclysmDamageCalculation` for why the two are separated at the source
	 * rather than at the far end.
	 *
	 * AN INVALID TAG IS THE ORDINARY CASE for everything that has no skill row:
	 * an enemy's attack, a minion's blow, a burning patch of ground. Those are
	 * typed by their attacker already, or are meant to be untyped.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	FGameplayTag SkillElement;

	/**
	 * Which of the defender's resistances this blow is met by, when the blow says so
	 * itself rather than through its attacker. Issue #1924.
	 *
	 * A DUNGEON FLOOR'S BLOWS SAY SO HERE. Every floor rule deals its damage in the
	 * name of the floor's one hazard source, `ACataclysmFloorHazardSource`, and a
	 * floor can carry rules of more than one Cataclysm. A type held on that shared
	 * actor was whatever rule wrote it last, so a blow could meet another rule's
	 * resistance, or none. A type carried by the blow cannot be changed by another
	 * rule. Each rule sets it from its row's `CataclysmType`, so the modifier that
	 * deals the damage says what the damage is.
	 *
	 * NAME_None MEANS "ASK THE ATTACKER", which is every other blow in the game: a
	 * creature's hit is typed by the creature, and a player's hit stays untyped. See
	 * `UCataclysmSkillEffects::DamageTypeOf`.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Cataclysm|Skill Effects")
	FName DamageType;

	/**
	 * The actor that dealt the blow, when that is not the instigator. Issue #41,
	 * slice 4.
	 *
	 * FOR A SUMMONED MINION, whose blow is dealt in its summoner's name, so the
	 * instigator and the causer are both the summoner and nothing else on the
	 * effect says a minion was involved. `ApplyDirectDamage` records this as
	 * the effect context's source object. The hit and death notices read it,
	 * and nothing that works out damage does.
	 *
	 * EMPTY IS THE ORDINARY CASE, for every blow a character deals itself.
	 */
	UPROPERTY()
	TWeakObjectPtr<AActor> DealtBy;

	/**
	 * The skill that dealt the blow, when a skill did. Issue #41, slice 4.
	 *
	 * CARRIED TO THE TARGET ON THE EFFECT CONTEXT, with the engine's own
	 * `FGameplayEffectContext::SetAbility`, so the hit and death notices can
	 * name it. The coordinating session chose that field on 2026-09-11 over a
	 * context type of this project's own, which would need an ability system
	 * globals class and a line of config.
	 *
	 * THE NOTICES READ THE INSTANCE, NOT THE CLASS. The context keeps both, and
	 * every player skill is an instance of one of the eight template classes
	 * with its name and tags set on the instance from its row, so the class
	 * default object names no skill at all. `UCataclysmCombatEvents` reads
	 * `GetAbilityInstance_NotReplicated`.
	 *
	 * EMPTY FOR A BLOW NO SKILL DEALT: a creature's attack, a minion's blow,
	 * retaliation. Not a UPROPERTY, because nothing reflects it and a weak
	 * pointer needs no reflection to be safe.
	 */
	TWeakObjectPtr<const UGameplayAbility> Skill;

	/**
	 * Where the use that struck this blow was cast from, when that was not the instigator's own place: read while
	 * `bStruckFromAPoint` is set. Ruled 2026-10-14 for a gadget's copy of its summoner's skill: the instigator is the
	 * summoner and the blow is struck from the gadget. THE DISTANCE TO THE TARGET IS MEASURED FROM HERE, by
	 * `ApplyHit` for the attacker's own lookups and, through the effect's stamp
	 * `UCataclysmSkillEffects::StruckFromXDataName` and its two siblings, by the hit announcement and by the
	 * defender's reading, so all three still agree about one strike. See `MetresFromWhereItWasStruck`. AND WHETHER IT IS
	 * STRUCK FROM BEHIND, for a row that asks (`TargetStruckFromBehind`), since 2026-12-21. A blow of a use that starts from
	 * a minion is struck from the minion the same way (`UCataclysmSkillTemplate::StartsFrom`).
	 */
	bool bStruckFromAPoint = false;
	FVector StruckFromPoint = FVector::ZeroVector;

	/**
	 * The area this blow is part of, unset for one that strikes none. Read only while the blow is priced, by a row that asks
	 * where in the area its target stands (`TargetInInnerHalfOfArea`, the Singularity's tree, 2026-12-21). It changes nothing
	 * by itself: `bIsArea` says whether a blow is area damage.
	 */
	TOptional<FCataclysmStruckArea> StruckArea;

	/**
	 * Whether this blow is a wearer's share of what another blow did to an ally beside it: the blow
	 * `UCataclysmAllyDamageShare::PayShares` deals, for "You take 5%-15% damage done to nearby allies". Ruled
	 * 2026-10-15 by the coordinating session.
	 *
	 * THE BLOW MEETS ITS WEARER'S DEFENCES AND RAISES NONE OF ITS WEARER'S ROWS. The effect is stamped with
	 * `UCataclysmSkillEffects::ShareOfDamageDoneToAnAllyDataName`. `UCataclysmVitalAttributeSet` reads the stamp and
	 * skips, for such a blow, everything a blow taken raises on its wearer: `hit_taken` and the other windows, the
	 * "every Nth hit you take" count, the stacks, the Fervour and the running buffs told of a blow. The hit
	 * announcement carries it as `FCataclysmHitNotice::bShareOfDamageDoneToAnAlly`, and
	 * `ACataclysmPlayerCharacter::OnSomethingWasHit` raises none of its attacker's on-hit events for it.
	 *
	 * AND IT IS NEVER SHARED AGAIN, which is the guard against two wearers passing one blow back and forth.
	 *
	 * A MARK OF ITS OWN, and not `bIsConsequenceOfADeath`: that mark stops the attacker's events and leaves the
	 * defender's, and this must stop both.
	 */
	bool bIsAShareOfDamageDoneToAnAlly = false;

	/**
	 * Above nought when this blow is the share of a point-blank skill's own blow that an ally inside its area is
	 * struck for, and then the percent of the priced figure it is: the blow `UCataclysmSkillTemplate::
	 * ShareTheBlowWithAllies` deals, for "Your AOE skills deal 50%-75% of their damage to nearby allies as well as
	 * enemies". Ruled 2026-10-15 by the coordinating session. Set by `UCataclysmAreaShareOnAllies::MarkAsShare`.
	 *
	 * `UCataclysmSkillEffects::ApplyHit` PRICES THE BLOW FOR THE ALLY AS FOR AN ENEMY STANDING THERE, sends this
	 * percent of the priced figure, and spends neither stored-damage store of the striker (R4, R7). The effect is
	 * stamped with `UCataclysmSkillEffects::AreaSkillShareOnAnAllyDataName`. The hit announcement and the record of
	 * the last blow carry it, and `ACataclysmPlayerCharacter` raises none of its rows for it: no `hit_dealt`,
	 * `first_hit_dealt` or `critical_strike`, and no `kill` when the share kills (R6).
	 *
	 * A MARK OF ITS OWN, and not `bIsAShareOfDamageDoneToAnAlly`: that mark keeps its blow's DEFENDER's rows off and
	 * keeps the blow from being shared again, and this blow's defender is the ally, whose loss "You take 5%-15% damage
	 * done to nearby allies" still shares (R9).
	 */
	float AreaSkillShareOnAnAllyPercent = 0.0f;

	/**
	 * The actor the use that struck this blow was cast from, when its caller named one: `UCataclysmSkillTemplate::
	 * FreeRepeatCastBy` as the use was made, CARRIED BY WHAT OUTLIVES THE USE. Ruled 2026-10-16 (skill gadgets,
	 * stack 2, item 3): a skill gadget's blow that lands after its one-use grant has ended (a rack's last axes, a
	 * buried axe's later leap, a projectile in flight when its use is cancelled) has lost `Skill`, so this is how
	 * `ACataclysmMinion::SkillGadgetCasting` still finds the gadget. Set by `ACataclysmProjectile::HitOne` from the
	 * projectile's own `CastBy`, by a rack's no-speed throw and by `UCataclysmBuriedWeapon::LeapFromDying`; a blow
	 * inside its use leaves it empty and is found through `Skill`. Weak: a gadget destroyed before its blow lands is no
	 * gadget. Not a UPROPERTY, as `Skill` is not.
	 */
	TWeakObjectPtr<AActor> CastBy;

	/**
	 * The tags `ApplyHit` was handed, which it writes here for every hit. `ApplyTypedSpec` puts them on the effect as captured
	 * source tags, and the critical strike roll reads them beside the effect's own, so a critical strike row scoped to a tag
	 * the effect does not carry -- `Slot.Movement`, `Use.SpentFervour`, `Type.AOE.Persistent` -- counts. NOT AS ASSET TAGS:
	 * those say what the hit is, and a skill's tags would answer questions about the hit that they do not know. 2026-12-22.
	 */
	FGameplayTagContainer SkillTagsOfTheHit;

	/**
	 * The tags of the skill this blow is a blow of, FOR A BLOW THAT NAMES NO SKILL OBJECT. ITS WRITERS: a buried weapon's
	 * leap, whose throwing use ended long before it (`UCataclysmBuriedWeapon::LeapFromDying`, with its own `SkillTags`);
	 * and a projectile whose firing skill has gone since it was fired, a trap's rack axe landing after the trap's one-use
	 * grant was removed (`ACataclysmProjectile::HitOne` and `StrikeTheWearerInItsBlast`, with the projectile's own
	 * `SkillTags`, and only when `FiringSkill` is stale); AND, SINCE ISSUE #2683, a ground zone's sweep whose skill has
	 * gone (`ACataclysmGroundZone::SkillTagsItWasLeftWith`); AND, SINCE 2026-12-21, the burst of a wound a strike left whose
	 * skill has gone (`UCataclysmStrikeSkill::StrikeWoundBurstsPercentStat`). Ruled 2026-10-22 (#2465, N1 (a), N2 (a)): "a leap's kill carries
	 * the throwing skill's tags", as a cast's blow's kill carries its skill's; and #2475 under the same N1.
	 * `ApplyDirectDamage` hands them, for this blow's effect alone, to `UCataclysmCombatEvents::NoteBlow`, which keeps a
	 * copy on the struck character's record of its last blow, which the death notice names as
	 * `FCataclysmDeathNotice::KillingSkillTags`, AND NAMES THEM ON THE BLOW'S HIT NOTICE as `FCataclysmHitNotice::SkillTags`
	 * (#2475). Nothing else reads them: the blow is priced with the tags `ApplyHit` is handed. Null for every other blow, a
	 * creature's shot included. Valid only during the call that deals the blow. Not a UPROPERTY, as `Skill` is not.
	 */
	const FGameplayTagContainer* SkillTagsWithNoSkill = nullptr;

	/**
	 * The skill row this blow earns experience for, or None. Issue #2764, slice 1b. SET BY `UCataclysmSkillEffects::
	 * ApplyHit` ALONE, for the blows its skill is credited with (`CataclysmSkillEffectsLevels::RowToCredit`), and None
	 * for every other blow. `ApplyDirectDamage` copies it onto the blow's effect (`UCataclysmRuntimeEffect::
	 * SkillRowToCredit`), and the struck creature's attribute set credits it there, once the blow's outcome is fixed
	 * and BEFORE A DEATH IS HANDLED, so the blow that kills is in the death's split. Until slice 1b the credit came after
	 * `ApplyDirectDamage` returned, when a killing blow's death had already paid. Not a UPROPERTY, as `Skill` is not.
	 */
	FName SkillRowToCredit;

	/**
	 * What the hit log calls this blow when it names no skill, or None: "Infernal Brand explosion", "Funeral Pyre
	 * explosion", "Artillery Barrage shell". Ruled by the coordinating session on 2026-12-05: the owner died to five Infernal
	 * Brand explosions that the log called "attack", and wrote "Not entirely sure why". `ApplyDirectDamage` copies it
	 * onto the blow's effect (`UCataclysmRuntimeEffect::BlowName`), `UCataclysmCombatEvents::NoteBlow` puts it on the
	 * announcement (`FCataclysmHitNotice::BlowName`), and `FCataclysmHitLog::WhatText` says it. It changes nothing about
	 * the blow. Not a UPROPERTY, as `SkillRowToCredit` is not.
	 */
	FName BlowName;

	/**
	 * The row of the skill this blow is a blow of, captured while the skill object was there, FOR A BLOW WHOSE SKILL
	 * OBJECT MAY HAVE GONE: a projectile's (`ACataclysmProjectile::FiringSkillRow`), a ground zone's sweep
	 * (`ACataclysmGroundZone::SkillRowItWasLeftWith`), a buried weapon's leap, the burst of a wound a strike left. Issue #2764, slice 2a. The row beside
	 * `SkillTagsWithNoSkill`, and for the same reason: a one-use grant -- a skill gadget's or a trap's cast -- is removed
	 * after the use, while its shot, its ground and its axe go on. `ApplyHit` reads it, through `UCataclysmSkillLevels::
	 * DamageFactorFor` and `RowOfBlow`, only when `Skill` names no levelling skill, so a blow whose skill is there is
	 * scaled and credited by the skill as before. None for every other blow. Not a UPROPERTY, as `Skill` is not.
	 */
	FName SkillRowWithNoSkill;

	/**
	 * Whether this damage over time effect's figure was priced from its applier's own damage over time stats: set by
	 * `UCataclysmSkillEffects::ApplyDamageOverTime` exactly when it asked `DamageOverTimeNumbers` with the applier,
	 * which is `bScalesWithInstigator`, and the applier is not the target. Ruled 2026-10-23 (#2235, point 3 accepted):
	 * "Only ticks whose figure was priced from the applier's stats read the attacker."
	 *
	 * THE EFFECT IS STAMPED WITH `UCataclysmSkillEffects::PricedFromItsAppliersStatsDataName`, and each of its ticks
	 * then asks its applier's `dot_damage` with the character it lands on. LEFT FALSE, so nothing is stamped, for a
	 * spread copy, the trap's damage over time share, a minion's burn, the Masochist's converted bleed, a ground zone's
	 * sweep, a dungeon hazard and a hit. A copy of the effect's tags in a burst of its remaining damage does not carry
	 * it either, because it is a number and not a tag.
	 */
	bool bPricedFromItsAppliersStats = false;

	/**
	 * Whether this damage is not a hit: a character releases it around itself because time passed, and strikes nobody.
	 * The owner's Masochist tree edit of 2026-12-21, whose four novas each say "It is not a hit: it cannot critically
	 * strike, leech, apply ailments or provoke retaliation."
	 *
	 * THE EFFECT IS STAMPED WITH `UCataclysmSkillEffects::NotAHitDataName`. The struck character's attribute set then
	 * treats the damage as it treats an aura's pulse (`FCataclysmIncomingHit::bIsAnAurasPulse`): it is never blocked,
	 * nothing that answers being struck answers it, and it is not its dealer's first hit. The hit announcement carries it
	 * as `FCataclysmHitNotice::bNotAHit`, and `ACataclysmPlayerCharacter::OnSomethingWasHit` raises none of the dealer's
	 * on-hit events for it. The target's armour, resistance, damage reduction and pools apply as to any damage, and a kill
	 * it makes is its dealer's kill.
	 *
	 * SET THROUGH `NotAHit` BELOW, which sets the flags the sentence names with it. Not damage over time either: no stat
	 * about damage over time changes it, which the sentences do not claim and this mark does not say.
	 */
	bool bIsNotAHit = false;

	/**
	 * Whether this blow, once it gets through, writes its attacker down as having struck the character it lands on
	 * (`UCataclysmAbilitySystemComponent::NoteStruckBy`). FALSE FOR THE SEVEN BLOWS `UCataclysmVitalAttributeSet` DOES NOT
	 * RECORD where a blow has got through, each ruled there: the consequence of a death, a worn row's answer to an
	 * event, the explosion an ailment made when it ended, a wearer's share of a blow on an ally beside it, a point-blank
	 * skill's share struck at an ally, a tick of converted damage, and damage that is not a hit. That set reads them from
	 * the effect's stamps,
	 * which `UCataclysmSkillEffects` writes from these fields.
	 *
	 * WRITTEN FOR "YOUR FIRST HIT AGAINST EACH ENEMY DEALS NO DAMAGE" (D2-2, the new-code drawbacks' slice 6,
	 * 2026-12-18): `UCataclysmSkillEffects::ApplyHit` marks the enemy itself for the blow it refuses, and must mark it
	 * for exactly the blows that set would have. `tools/tests/test_first_hit_exclusions_match_the_vital_set.py` checks
	 * the two lists name the same seven.
	 */
	bool MayMarkItsTarget() const
	{
		return !bIsConsequenceOfADeath && !bIsARowsAnswerToAnEvent && !bIsAnExplosionAtAnAilmentsEnd
			&& !bIsAShareOfDamageDoneToAnAlly && AreaSkillShareOnAnAllyPercent <= 0.0f && !bIsConvertedDamage
			&& !bIsNotAHit;
	}

	/**
	 * Whether this blow is a HIT of its dealer's as the rows about a hit mean it: one that sets off the dealer's on-hit rows.
	 * No tick of damage over time, none of the seven blows above, and no blow returned for a blow taken unless Reciprocity
	 * makes it strike as a hit. ONE MEANING FOR EVERY "FIRST HIT", ruled by the coordinating session on 2026-12-23. The
	 * struck side reads the same from the effect's stamps: `IsAHitOfItsDealer` in `CataclysmVitalAttributeSet.cpp`.
	 */
	bool IsAHitOfItsDealer() const
	{
		return !bIsDamageOverTime && MayMarkItsTarget() && (!bIsRetaliation || !bCannotCriticallyStrike);
	}

	/** A hit that covers ground rather than touching one target. */
	static FCataclysmHitDelivery Area()
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bIsArea = true;
		return Delivery;
	}

	/**
	 * Damage released around a character that is not a hit: see `bIsNotAHit`. Every flag its sentence names, set
	 * together, so no caller can set some of them.
	 *
	 * IT COVERS GROUND, SO IT CANNOT BE EVADED: a judgement of 2026-12-21, since evading answers a blow aimed at a body
	 * and this is aimed at nobody. AND IT CARRIES NO WEAPON SUB-TYPE, so no Slashing, Piercing or Blunt bonus of the
	 * weapon in hand reaches it: the weapon does not strike.
	 *
	 * @param Name  what the hit log calls it, such as "Unstable Aura"
	 */
	static FCataclysmHitDelivery NotAHit(FName Name)
	{
		FCataclysmHitDelivery Delivery = Area();
		Delivery.bIsNotAHit = true;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotLeech = true;
		Delivery.bCarriesNoAilmentChance = true;
		Delivery.bCannotBeRetaliatedAgainst = true;
		Delivery.bCarriesNoWeaponSubType = true;
		Delivery.BlowName = Name;
		return Delivery;
	}
};

/** How long an effect lasts and what it is worth. Read from the DoTs sheet. */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmStatusEffectNumbers
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Status Effect")
	float DurationSeconds = 0.0f;

	/** What one tick deals as a plain amount. Five of the six effects use this. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Status Effect")
	float FlatDamagePerTick = 0.0f;

	/**
	 * What one tick deals as a percent of the hit that applied it.
	 *
	 * Nothing states one as of 2026-08-24; it was Burn's base until the owner
	 * moved the ailments to a flat amount. See FCataclysmStatusEffectRow.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Status Effect")
	float PercentOfHit = 0.0f;

	/**
	 * What one tick deals as a percent of the target's current health.
	 *
	 * NOT USABLE THROUGH `ApplyDamageOverTime`, which computes one fixed amount
	 * per tick up front. A share of current health is a different amount every
	 * tick, so `ApplyShareOfHealthOverTime` applies it instead. Only Void
	 * Splinter states one. Issue #915.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Status Effect")
	float PercentOfCurrentHealth = 0.0f;

	/**
	 * How large the effect is, in whatever unit its own description states.
	 *
	 * Shred's 10 is resistance, Cripple's 30 is a percentage slow, Weaken's 20 is
	 * a percentage damage reduction.
	 *
	 * WHAT THE NUMBER IS OF IS IN THE DATA, in two columns. `MovesStat` names the
	 * stat and `MovesStatBy` says whether the strength is points off it or a
	 * share of it. This said "there is no column saying so -- which is issue
	 * #1144" after that issue had been closed by adding the first of them.
	 *
	 * CRIPPLE IS THE ONE ROW WITH A STRENGTH THAT NAMES NO STAT, because no enemy
	 * attribute is read for speed at all, so its own code reads the figure off
	 * the tag. Issue #1152.
	 *
	 * ZERO IS THE ORDINARY CASE. Twenty-three of the twenty-eight debuff rows
	 * state none, because they are a tag and a duration and nothing more. **This
	 * said twenty-seven**; measured on 2026-09-13 the sheet holds 28 debuffs, 18
	 * buffs and 8 damage over time rows.
	 *
	 * EIGHT OTHER COMMENTS SAY TWENTY-SEVEN AND ARE CORRECT, not stale. The
	 * sheet held that many until 2026-09-05, and they describe the past in as
	 * many words -- "until that issue that branch held", "used to be", "were
	 * counted by nothing". Correcting them would make a dated record report a
	 * number it never saw.
	 *
	 * THIS COMMENT ASKED FOR THAT SWEEP AND WAS WRONG. It named issue #1780,
	 * which is closed as a false premise; the closing note carries the date
	 * boundary. The test is tense: "come from" and "are" claim the present and
	 * can go wrong, while "until" and "used to be" describe a moment and stay
	 * true. No check can read that, which is why #1780's proposed one would have
	 * flagged the eight correct records.
	 *
	 * IT IS NOT COVERED BY `bUsable` BELOW, deliberately. That flag asks whether
	 * this row can be applied as damage over time, and Shred is not damage: it
	 * has a strength and no per-tick amount, so it is usable through
	 * `ApplyNamedEffect` and not through `ApplyDamageOverTime`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Status Effect")
	float Strength = 0.0f;

	/**
	 * Where that strength stops and the surplus rolls into duration instead.
	 * Issue #1256.
	 *
	 * ZERO MEANS NO NUMERIC CAP rather than a cap of nothing, which is the
	 * generator's own reading of an empty column: Shred's cap is the target's
	 * resistance reaching zero, a property of the target and not a number of
	 * this effect's. A caller must therefore ask whether it is above zero
	 * before treating it as a limit.
	 *
	 * IT WAS EXPOSED HERE ONLY WHEN SOMETHING FINALLY READ IT. The column has
	 * existed since issue #904 and no code anywhere read it until issue #1256:
	 * `docs/DECISIONS.md` recorded that this struct "does not even expose the
	 * `StrengthCap` column", and Cripple's row promised a cap of 80% that
	 * nothing could enforce.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Status Effect")
	float StrengthCap = 0.0f;

	/**
	 * False when no row was found, or when the row states nothing this path can
	 * apply -- no duration, or no flat amount and no percent of the hit.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Status Effect")
	bool bUsable = false;

	/**
	 * What one tick deals against a hit of this size, before the attacker's
	 * three damage over time stats.
	 *
	 * THE TWO BASES ARE SUMMED RATHER THAN ONE BEING PICKED. Exactly one is ever
	 * stated, which a test checks, so the sum is that one. Summing means a row
	 * that somehow stated both would deal both rather than silently losing one,
	 * which is the failure that is easier to notice.
	 */
	float DamagePerTickAgainst(float HitDamage) const
	{
		return FlatDamagePerTick + HitDamage * PercentOfHit / 100.0f;
	}
};

/**
 * What one damage over time effect will actually do, after the attacker's
 * three stats.
 *
 * SEPARATE FROM APPLYING IT so the arithmetic can be checked with plain numbers.
 * The alternative is watching a gameplay effect tick in a test world, which
 * measures the engine's timer as much as it measures this, and which cannot
 * show that all three stats multiply without running for several seconds.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmDamageOverTimeNumbers
{
	GENERATED_BODY()

	/** What one tick deals, after the attacker's damage over time stat. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Effects")
	float DamagePerTick = 0.0f;

	/** The gap between ticks, after the attacker's frequency stat. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Effects")
	float SecondsPerTick = 0.0f;

	/** How long it runs, after the attacker's duration stat. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Effects")
	float DurationSeconds = 0.0f;

	/** How many ticks that comes to. Not a whole number; see TotalDamage. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Effects")
	float Ticks = 0.0f;

	/**
	 * What it deals altogether.
	 *
	 * COMPUTED FROM THE OTHER THREE RATHER THAN STATED, which is the point of
	 * the design's rule: the total is what the three stats produce between them
	 * and is not itself a number anything states.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Effects")
	float TotalDamage = 0.0f;

	/** False when nothing would be applied at all. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Effects")
	bool bUsable = false;
};

/**
 * Dealing damage and applying effects, shared by every skill template.
 *
 * NOTHING COULD DO THIS BEFORE EITHER. UCataclysmDamageCalculation::Resolve was
 * called from exactly one place -- the defender's own attribute set, when the
 * Damage meta attribute changed -- and nothing in the project ever changed it.
 * Every number in the design that reads "250% weapon damage" was a percentage
 * of nothing, in the same way every cooldown reduction divided nothing before
 * issue #155.
 *
 * WHY EFFECTS ARE BUILT HERE RATHER THAN AUTHORED AS ASSETS. The magnitudes come
 * from generated data tables and from the caster's own attributes at the moment
 * of the hit, so there is no fixed number an authored asset could carry.
 * UCataclysmGameplayAbility::ApplyCooldown already builds its effect the same
 * way and for the same reason.
 */
UCLASS()
class CATACLYSM_API UCataclysmSkillEffects : public UObject
{
	GENERATED_BODY()

public:
	/** The name of the burn effect's row in the generated status effect table. */
	static const TCHAR* BurnRowName;

	/**
	 * The name of the bleed effect's row in that same table. Issue #1032.
	 *
	 * THE DESIGNED NUMBERS RATHER THAN INVENTED ONES. `game/Data/StatusEffects.csv`
	 * gives `DoT_Bleed` 20 damage a second for 5 seconds. The Masochist's
	 * Mutilation Mastery says only "apply Bleeding" and states neither a
	 * magnitude nor a duration, so the sheet is where both have to come from.
	 */
	static const TCHAR* BleedRowName;

	/**
	 * What one basic attack from this character deals.
	 *
	 * The design's anchor: the Skill Slots sheet gives the basic attack 100%
	 * because it IS weapon damage, and every other slot is a percentage of it.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Effects")
	static float WeaponDamageOf(const UAbilitySystemComponent* AbilitySystem);

	/**
	 * Deal one hit worth DamagePercent of the caster's weapon damage.
	 *
	 * THE CASTER'S OWN MODIFIERS APPLY HERE. Weapon damage times the skill's
	 * percentage is the BASE; the caster's stat modifiers then run over it
	 * through UCataclysmStatPipeline, which is where a self buff's magnitude
	 * becomes a number. Which modifiers reach it is decided by SkillTags: an
	 * increase scoped to Element.Demonic applies to a Demonic skill and to no
	 * other. Issue #166.
	 *
	 * @param SkillTags  the tags of the skill dealing the hit. An empty
	 *                   container means only unscoped and Scope.Global
	 *                   modifiers apply, which is the right answer for a hit
	 *                   that belongs to no skill.
	 * @param OutResolved  filled with what became of the blow: whether it was
	 *                     evaded or blocked, and what reached armour, resistance,
	 *                     the energy shield and health. Optional, and most
	 *                     callers pass nothing. Issue #1156: the return value
	 *                     below cannot answer any of that, because it is decided
	 *                     before the defender is consulted.
	 *
	 * @return the damage SENT, before the defender's mitigation. Zero when
	 *         either side is missing or the caster has no weapon damage.
	 *
	 *         **THIS IS NOT WHAT LANDED AND NEVER WAS.** Evasion, block, armour,
	 *         resistance and flat reduction are applied afterwards, inside the
	 *         defender's own `UCataclysmVitalAttributeSet::
	 *         PostGameplayEffectExecute`. A caller asking whether the blow landed
	 *         must read `OutResolved`, not this. The figure is still the right
	 *         one to scale a rider by, which is what every caller uses it for.
	 */
	static float ApplyHit(AActor* Instigator, AActor* Target, float DamagePercent,
						  const FGameplayTagContainer& SkillTags = FGameplayTagContainer(),
						  const FCataclysmHitDelivery& Delivery = FCataclysmHitDelivery(),
						  FCataclysmDamageResult* OutResolved = nullptr);

	/**
	 * Under Conduit, what a hit of the commander's does once it has landed, for a follower's blow that landed: the project
	 * owner's rulings of 2026-12-20, every on-hit effect of the commander's fires for it. Each reads the commander's stats
	 * and running buffs; a follower holds none of its own.
	 *
	 * - Carrion Crows, on a critical strike, an extra strike's included (`NoteCriticalStrikeLanded`).
	 * - Unchained Fury's chain, on a melee blow, never an extra strike's (`ChainAMeleeHit`). Half the follower's hit as it
	 *   was sent, dealt by the follower as a blow of its own.
	 * - Flurry of the Dead and Final Cut's third option (`hits_strike_again`): `StrikeOnceMore` that many times, never for
	 *   an extra strike, until the target or the follower is dead.
	 *
	 * ONE FUNCTION FOR A MINION'S OWN BLOW (`ACataclysmMinion::DeliverBlowTo`) AND A TAKEN ENEMY'S (`ApplyHit`), since
	 * 2026-12-21: until then a taken enemy's hits did none of the three. THE CALLER ASKS WHETHER THE BLOW LANDED. Nothing
	 * without Conduit, and nothing for a creature that follows nobody, which costs one `GetOwner`.
	 *
	 * NOT KNOWN HERE: which other enemies the same swing struck. Unchained Fury's chain leaves those out for a skill of the
	 * wearer's; for the few creatures whose one swing or charge strikes several, a chain may fall on one of them.
	 *
	 * @param Blow        how it was delivered: melee, ranged or area, and whether it is itself an extra strike or a strike
	 *                    with the summoner (Strength in Numbers), which the chained half of it is then as well
	 * @param HitAsDealt  the blow as it was sent, before the struck enemy's defences: what a chain deals half of
	 */
	static void SetOffTheCommandersOnHitEffects(AActor* Follower, AActor* Target, const FCataclysmHitDelivery& Blow,
												float HitAsDealt, bool bWasCritical, TFunctionRef<void()> StrikeOnceMore);

	/**
	 * What one hit of this size, from this caster, is worth after the caster's
	 * own stat modifiers.
	 *
	 * Separated from ApplyHit so a test can read the number without a defender,
	 * and so the burning ground can price a tick the same way a hit is priced.
	 *
	 * THE FOUR PER-BLOW FACTS ARE ARGUMENTS BECAUSE THEY ARE NOT PROPERTIES OF
	 * THE CHARACTER. Everything a condition can ask about the character -- its
	 * health, the stacks it holds, the debuffs it carries, whether it is moving
	 * -- `CurrentConditions` reads for itself. These four belong to the blow
	 * being dealt and nothing can read them from the caster, so a caller that
	 * knows them has to say. Issue #1729.
	 *
	 * EVERY ONE DEFAULTS TO "NOT KNOWN", AND THAT IS A REAL ANSWER RATHER THAN
	 * A PLACEHOLDER. `-1.0f` is the convention the stat pipeline already uses
	 * for "no blow in hand". A caller with no blow -- retaliation, a burn spread
	 * priced from the caster's own attack, a patch of burning ground priced once
	 * when it is created and deliberately not per tick -- passes nothing, and a
	 * modifier conditioned on a per-blow fact correctly does not apply to it.
	 *
	 * @param SkillHealthCostPercent what the skill in hand cost in health, or -1
	 * @param MetresMovedBeforeBlow  how far the caster moved since its own last
	 *        attack, measured when the skill was paid for, or -1
	 * @param TargetDistanceMetres   how far away the character being hit stood,
	 *        or -1
	 * @param bTargetIsStaggered     whether that character was staggered
	 * @param EnemiesStruckTogether  how many enemies the attack struck together,
	 *        or -1 for a blow no skill dealt as part of a group. Issue #1515.
	 * @param MetresCharged          how far the charge dealing the blow had gone
	 *        when it landed, or -1 for a blow that is not a charge's own. Ruled
	 *        2026-10-08. See `FCataclysmHitDelivery::MetresCharged`.
	 * @param ChargeRangeMetres      the range that charge used, or -1
	 */
	static float ModifiedDamage(const UAbilitySystemComponent* Source,
								float BaseDamage,
								const FGameplayTagContainer& SkillTags,
								float SkillHealthCostPercent = -1.0f,
								float MetresMovedBeforeBlow = -1.0f,
								float TargetDistanceMetres = -1.0f,
								bool bTargetIsStaggered = false,
								const AActor* Target = nullptr,
								int32 EnemiesStruckTogether = -1,
								float MetresCharged = -1.0f,
								float ChargeRangeMetres = -1.0f);

	/**
	 * Deal a hit of an amount already worked out.
	 *
	 * For the callers that hold an absolute number rather than a percentage:
	 * a burning patch of ground knows what one of its ticks is worth, because
	 * the skill that left it worked that out once when it was created.
	 *
	 * @return whether damage was sent
	 */
	/**
	 * Take health off an actor without any of it being a hit.
	 *
	 * NOT A HIT, AND THAT IS THE WHOLE POINT. It is written straight to the
	 * Health attribute rather than to the Damage meta attribute, so
	 * UCataclysmDamageCalculation::Resolve never sees it: no evasion roll, no
	 * block, no armour, no resistance, no critical strike, no ailment, and no
	 * retaliation of its own. What it does still do is clamp at zero and report
	 * a death, because the vital attribute set handles the Health attribute
	 * changing as well as the Damage one.
	 *
	 * TWO CALLERS, AND THE SHAPE COMES FROM THE GENRE. Retaliation was the
	 * first. Last Epoch's reflected damage "does not Hit and instead directly
	 * reduces Health and Ward without going through damage calculations", and
	 * Path of Exile's reflected damage cannot critically strike, cannot cause
	 * ailments and does not trigger on-hit effects. Without this, two characters
	 * who both retaliate would reflect at one another without end.
	 *
	 * THE SECOND IS A FLOOR RULE, since issue #41's slice 2. The Forced March
	 * dungeon modifier takes health from a player who stands still, and that
	 * damage comes from the floor rather than from an attacker, so none of
	 * evasion, block, armour, resistance, a critical strike or an ailment should
	 * touch it either.
	 *
	 * `bEvenIfImmune` TAKES IT EVEN FROM A CHARACTER IMMUNE TO THE INSTIGATOR, which nothing else does: for a death a
	 * script owes, not a blow. Today only a Psyker whose last Mirror Split body is killed
	 * (`ACataclysmPsykerCharacter::DieWithItsLastBody`), whose killer the player's "immune after 15 seconds" row would
	 * otherwise refuse. The coordinating session's judgement, 2026-12-05; issue #3037.
	 *
	 * @return whether any health was taken
	 */
	static bool ReduceHealthDirectly(AActor* Instigator, AActor* Target,
									 float Amount, bool bEvenIfImmune = false);

	/**
	 * Send a blow at a target and, if asked, report what became of it.
	 *
	 * @param OutResolved  filled with what the defender's own attribute set made
	 *                     of the blow -- evaded, blocked, what armour and
	 *                     resistance took, what reached health. Left at its
	 *                     defaults when the blow never reached the attribute set
	 *                     at all, which a caller cannot tell apart from an
	 *                     untouched hit and does not need to: both mean nothing
	 *                     landed. Optional; every caller but `ApplyHit` ignores
	 *                     it. Issue #1156.
	 *
	 * @return whether damage was SENT, which is not whether any of it landed.
	 */
	static bool ApplyDirectDamage(AActor* Instigator, AActor* Target, float Damage,
								  const FCataclysmHitDelivery& Delivery =
									  FCataclysmHitDelivery(),
								  FCataclysmDamageResult* OutResolved = nullptr);

	/**
	 * The tags of the skill the blow `Spec` is, when that blow names no skill object and its delivery named them
	 * (`FCataclysmHitDelivery::SkillTagsWithNoSkill`, a buried weapon's leap or a projectile whose firing skill has gone),
	 * or null. Ruled 2026-10-22 (#2465, N2 (a); #2475).
	 * ANSWERED ONLY WHILE `ApplyDirectDamage` APPLIES THAT BLOW'S OWN EFFECT, matched by the effect, so a blow dealt from
	 * inside it, an explosion at the death it causes, answers its own delivery's, null. Read by
	 * `UCataclysmCombatEvents::NoteBlow`, for the record of the last blow and for the hit notice.
	 *
	 * AND, FOR A DAMAGE OVER TIME TICK, THE TAGS ITS OWN EFFECT CARRIES (`UCataclysmRuntimeEffect::SkillTagsWithNoSkill`,
	 * written by `ApplyDamageOverTime`) when the tick names no skill that still exists. Issue #2683. Valid while that
	 * effect is: for the whole of the tick.
	 */
	static const FGameplayTagContainer* SkillTagsOfABlowWithNoSkill(const FGameplayEffectSpec& Spec);

	/**
	 * How far an overkill explosion reaches from the body, in centimetres: five metres.
	 *
	 * THE PROJECT'S "NEARBY" AT A DEATH, the figure `UCataclysmAbilitySystemComponent::NearbyActionRadiusCm`
	 * holds for a row's "nearby enemies". A labelled judgement of 2026-10-07: the Path of Exile pages read give
	 * about 2 metres ("Deal 30% of Overkill damage to enemies within 2 metres of the enemy killed").
	 */
	static constexpr float OverkillExplosionRadiusCm = 500.0f;

	/**
	 * How far The Ferryman's burst reaches from the body: "to enemies within 4 metres". The Death trees' slice C4c1
	 * (2026-11-25). The same 400 as `KillingBlowExplosionRadiusCm` and a constant of its own, because the two are two
	 * sentences.
	 */
	static constexpr float SlainBurstRadiusCm = 400.0f;

	/**
	 * "Enemies killed by you explode for the overkill amount." Ruled 2026-10-07.
	 *
	 * Every enemy OF THE KILLER within `OverkillExplosionRadiusCm` of `At`, the victim itself left out, takes
	 * `Overkill * SharePercent / 100` as one direct blow dealt by the killer: area damage, so it is not evaded;
	 * never retaliated against; never a critical strike; carrying no weapon sub-type; and of no damage type of
	 * its own, so a player's is untyped as every player's blow is. The killer's increases do not scale it. The
	 * enemy's own block, armour, damage reduction and energy shield meet it as they meet any blow.
	 *
	 * IT DOES NOT HIT THE KILLER OR THE KILLER'S SIDE: the search is the one every skill uses for enemies.
	 *
	 * THE PLAYER'S KILL HANDLER CALLS THIS AT A KILL, with the share and radius the rows recorded; see
	 * `UCataclysmAbilitySystemComponent::TakePendingOverkillExplosionSharePercent`. And for The Ferryman's burst, with the
	 * slain creature's maximum health as `Overkill` and `SlainBurstRadiusCm`. (This said "NOTHING CALLS THIS AT A KILL
	 * YET" until the Death trees' slice C4c1, 2026-11-25, long after the kill handler did.)
	 *
	 * A CHAIN BOUNDS ITSELF. An enemy this kills has its own overkill, which is less than what this dealt it,
	 * and when the second part is wired it explodes in turn. So a target is asked again whether it is still
	 * there and alive before it is struck: an explosion further down the chain may have killed it first.
	 *
	 * SINCE TRAPS LAYER 4 (2026-10-21, F10, F11) IT ALSO CARRIES "Enemies killed by traps explode, dealing 50%-100% of
	 * the trap's damage to all enemies within 4 meters": `Overkill` is then the killing blow's own figure before the
	 * victim's mitigation, and `RadiusCm` is `KillingBlowExplosionRadiusCm`. Every other caller leaves the radius as it
	 * was.
	 *
	 * @param Victim  the enemy killed, which takes nothing. May be null.
	 * @param At      where the body is.
	 * @param RadiusCm  how far it reaches from `At`.
	 * @param OncePerTarget  the group this explosion is one instance of, so an enemy another instance already struck is
	 *                       not struck again (`FCataclysmStruckOnce`, the shotgun stat ruled 2026-12-05): a remains
	 *                       detonation's, from `UCataclysmRemains::Detonate`. Null for every other caller, which strikes
	 *                       every enemy in reach as before.
	 * @param OutLanded  each enemy a blow landed on and what it landed, for Relentless's burst (the Shadow tree's slice
	 *                   S6, 2026-12-20). Null for every other caller.
	 * @return how many enemies a blow was sent at. Nought for an overkill or a share of nought.
	 */
	static int32 ExplodeForOverkill(AActor* Killer, const AActor* Victim, const FVector& At, float Overkill,
									float SharePercent, float RadiusCm = OverkillExplosionRadiusCm,
									struct FCataclysmStruckOnce* OncePerTarget = nullptr,
									TArray<FCataclysmBlowLanded>* OutLanded = nullptr);

	/** How far "Enemies killed by traps explode" reaches from the body: the sentence's 4 meters. Traps layer 4. */
	static constexpr float KillingBlowExplosionRadiusCm = 400.0f;

	/**
	 * The chance, in percent, that a damage over time ailment this character applied explodes when it ends by
	 * time. Ruled 2026-10-13 under the owner's delegation, for "Your burn effects have a 20%-40% chance to explode
	 * for double their remaining damage when they expire". Flat, with no gameplay attribute and no base.
	 * `DOT_EXPLODES_AT_EXPIRY_CHANCE_STAT` in `tools/generate_datatables.py` holds the same name.
	 *
	 * ASKED OF THE APPLIER WHEN THE AILMENT ENDS, with the tags the ended effect granted, so a row requiring
	 * `Keyword.DoT.Burn` reaches a Burn and no other ailment. A row put on after the ailment was laid counts, and
	 * one taken off before it ends does not.
	 */
	static const TCHAR* DotExplodesAtExpiryChanceStat;

	/**
	 * The name an effect is stamped under when its blow is the explosion at an ailment's end, with any value
	 * above nought. Ruled 2026-10-13. A plain name and no gameplay tag, as `ConsequenceOfADeathDataName` is. Read
	 * by `UCataclysmCombatEvents::NoteBlow` and by `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` where it
	 * records who struck the target. See `FCataclysmHitDelivery::bIsAnExplosionAtAnAilmentsEnd`.
	 */
	static const TCHAR* ExplosionAtAnAilmentsEndDataName;

	/**
	 * The name an effect is stamped under when its damage is not a hit, with any value above nought. The owner's
	 * Masochist tree edit, 2026-12-21. A plain name and no gameplay tag, as `ExplosionAtAnAilmentsEndDataName` is. Read
	 * by `IsStampedNotAHit`. See `FCataclysmHitDelivery::bIsNotAHit`.
	 */
	static const TCHAR* NotAHitDataName;

	/** Whether an effect carries `NotAHitDataName`. Asked by the struck character's attribute set and the announcement. */
	static bool IsStampedNotAHit(const FGameplayEffectSpec& Spec);

	/**
	 * Whether an effect is a blow returned for a blow taken that strikes as its dealer's own hits do: the retaliation of a
	 * holder of the Masochist's Reciprocity, the owner's edit of 2026-12-21. KNOWN BY NOT BEING BARRED FROM A CRITICAL
	 * STRIKE, which every other returned blow is. Asked by the struck character's attribute set and the announcement, for
	 * whose hit a blow is.
	 */
	static bool IsReturnedAsAHit(const FGameplayEffectSpec& Spec);

	/** The stamp `FCataclysmHitDelivery::bIsAnExtraStrike` leaves on the effect (Flurry of the Dead). */
	static const TCHAR* ExtraStrikeDataName;

	/**
	 * The stamp `FCataclysmHitDelivery::bAppliesNoOnHitModifiers` leaves on the effect, with any value above nought.
	 * Ruled 2026-12-05. A plain name and no gameplay tag, as `ExtraStrikeDataName` is. Read by
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` where it calls its striker's on-hit modifiers.
	 */
	static const TCHAR* AppliesNoOnHitModifiersDataName;

	/**
	 * The stamp of where a blow was struck from, when that was not its instigator's place: three set-by-caller
	 * figures, X, Y and Z in centimetres, and a fourth at 1 saying they are there. Written by `ApplyTypedSpec` from
	 * `FCataclysmHitDelivery::bStruckFromAPoint`. Ruled 2026-10-14, for a gadget's copy of its summoner's skill.
	 */
	static const TCHAR* StruckFromSetDataName;
	static const TCHAR* StruckFromXDataName;
	static const TCHAR* StruckFromYDataName;
	static const TCHAR* StruckFromZDataName;

	/**
	 * The name an effect is stamped under when its blow is a wearer's share of what another blow did to an ally
	 * beside it, with any value above nought. Ruled 2026-10-15. A plain name and no gameplay tag, as
	 * `ExplosionAtAnAilmentsEndDataName` is. Read by `UCataclysmAllyDamageShare::IsAShare`, which
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` and `UCataclysmCombatEvents::NoteBlow` ask. See
	 * `FCataclysmHitDelivery::bIsAShareOfDamageDoneToAnAlly`.
	 */
	static const TCHAR* ShareOfDamageDoneToAnAllyDataName;

	/**
	 * The name an effect is stamped under when its blow is the share of a point-blank skill's own blow struck at an
	 * ally inside its area, with any value above nought. Ruled 2026-10-15. A plain name and no gameplay tag, as
	 * `ShareOfDamageDoneToAnAllyDataName` is. Read by `UCataclysmAreaShareOnAllies::IsAShare`, which
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` and `UCataclysmCombatEvents::NoteBlow` ask. See
	 * `FCataclysmHitDelivery::AreaSkillShareOnAnAllyPercent`.
	 */
	static const TCHAR* AreaSkillShareOnAnAllyDataName;

	/**
	 * How far apart a blow's striker and `To` stood, in metres: from the point the blow's effect is stamped as
	 * struck from when it carries one, and `UCataclysmTargeting::MetresBetween(From, To)` otherwise. Ruled
	 * 2026-10-14. THE ONE READING the hit announcement and the defender's lookups make of a blow, so a gadget's copy
	 * is measured from the gadget by both, as `ApplyHit` measures it for the attacker. -1 when `To` is missing, as
	 * `MetresBetween` answers.
	 */
	static float MetresFromWhereItWasStruck(const FGameplayEffectSpec& Spec, const AActor* From, const AActor* To);

	/**
	 * How far the explosion at an ailment's end reaches from its carrier, in centimetres. Ruled 2026-10-13: five
	 * metres, because that is the overkill explosion's reach.
	 */
	static constexpr float ExplosionAtAnAilmentsEndRadiusCm = OverkillExplosionRadiusCm;

	/** What the ailment's whole stated damage is multiplied by for its explosion. "Double", ruled 2026-10-13. */
	static constexpr float ExplosionAtAnAilmentsEndMultiple = 2.0f;

	/**
	 * What a damage over time effect was laid to deal over one full duration, before its carrier's mitigation:
	 * the figure a tick times the ticks of that duration. Ruled 2026-10-13: this is what "remaining damage" is
	 * read as at an ailment's end, where nothing remains.
	 *
	 * THE TICKS ARE COUNTED BY THE ENGINE'S RULE, which `DamageOverTimeTicksLeft` holds: the first a whole
	 * interval in, then one each interval, the one due as the duration ends included. Four seconds at one a
	 * second is four ticks; four seconds at one every 0.75 is five.
	 *
	 * ONE DURATION, however long the effect really ran. An application that only refreshed it gave it more time
	 * and more ticks, and those are not counted: the figure is what the effect was laid to deal.
	 *
	 * @return nought for a figure, an interval or a duration of nought or less, and for a duration shorter than
	 *         one interval
	 */
	static float WholeStatedDamageOverTime(float DamagePerTick, float SecondsPerTick, float DurationSeconds);

	/**
	 * The explosion a damage over time ailment makes when it ends by time. Ruled 2026-10-13.
	 *
	 * `Carrier`, when it is an enemy of `Applier` and alive, and every other enemy OF THE APPLIER within
	 * `ExplosionAtAnAilmentsEndRadiusCm` of `At`, takes `Damage` as one direct blow dealt by the applier. THE
	 * DELIVERY IS THE OVERKILL EXPLOSION'S: area damage, so it is not evaded; never retaliated against; never a
	 * critical strike; carrying no weapon sub-type; and it does not leech. It also carries no chance to apply an
	 * ailment, and it is marked `bIsAnExplosionAtAnAilmentsEnd` where the overkill explosion is marked the
	 * consequence of a death. The applier's increases do not scale it. Each enemy's own block, armour, damage
	 * reduction and energy shield meet it, and an enemy immune to the applier's damage takes nothing.
	 *
	 * THE CARRIER IS STRUCK FIRST AND BY NAME, and not because the search found it, so a carrier the search
	 * would miss is still struck once.
	 *
	 * NOTHING ROLLS HERE. The chance was rolled by whoever calls this.
	 *
	 * @param DamageType  the ended ailment's own damage type, or NAME_None for the applier's
	 * @return how many enemies a blow was sent at
	 */
	static int32 ExplodeAtAnAilmentsEnd(AActor* Applier, AActor* Carrier, const FVector& At, float Damage,
										FName DamageType);

	/**
	 * Set a target alight, for the duration and share the DoTs sheet states.
	 *
	 * ONE STACK ONLY, which the design states for every ailment and damage over
	 * time effect a player applies. A second application refreshes the duration rather than adding a
	 * second burn, which matters here more than anywhere else: fifteen of the
	 * sixteen designed Demonic skills apply burn, and several apply it many
	 * times a second.
	 *
	 * A DESIGNED BURN LANDS WHATEVER THE HIT DID, AND AN INCIDENTAL ONE NEEDS
	 * THE HIT TO HAVE HURT. Issue #917, settled on 2026-09-02. Until then this
	 * refused any hit that dealt nothing, which was arithmetic while burn was a
	 * percent of the hit and became a decision when burn went flat on
	 * 2026-08-24 -- a fully mitigated hit would otherwise have set a target
	 * alight at full strength.
	 *
	 * WHY THE THRESHOLD RATHER THAN ALLOWING IT OUTRIGHT. When this was written
	 * the design said damage over time bypassed an energy shield, so ailments
	 * were the existing route past one defensive layer; since issue #2014 only
	 * bleed is. Letting an incidental one ignore
	 * every layer is a larger change than it looks and nobody asked for it. A
	 * designed one is different: it is part of what the skill IS, so a Support
	 * skill dealing no damage by design still sets alight what its sentence
	 * says it does.
	 *
	 * **THE TENTH OF MAXIMUM HEALTH IS GONE SINCE THE OWNER'S RULING OF
	 * 2026-11-26** ("I agree, fix it"): an incidental burn, like every ailment
	 * that is not the skill's own, needs a blow that dealt more than nought and
	 * a target still alive, and no longer a tenth of its maximum health. The
	 * stun and the knockdown keep the tenth, `StunDamageThresholdPercent`; the
	 * paragraphs on the threshold below describe the rule as it was.
	 *
	 * WHAT IT DOES NOT TAKE FROM THE STUN: the five second immunity window and
	 * boss immunity. Those belong to hard stops -- effects that completely stop
	 * a target operating -- and an ailment is damage over time. A boss burns.
	 *
	 * **THE THRESHOLD CANNOT FIRE TODAY AND THAT IS WORTH KNOWING.**
	 * `HitDamage` is what the attacker SENT, not what got through: `ApplyHit`
	 * returns the figure it handed to `ApplyDirectDamage`, and evasion, block,
	 * armour and resistance are all applied afterwards, inside the defender's
	 * own attribute set. So an incidental burn always arrives here with a
	 * positive figure, and a hit that was evaded outright sets a target alight
	 * exactly as it did before this change. Issue #1156 carries that, because it
	 * is a fault in what the number means rather than in this rule.
	 *
	 * WHAT THIS RULE ACTUALLY CHANGES TODAY, THEREFORE, is one thing: a skill
	 * whose own damage is zero can now set alight what its row says it does.
	 * That is the three Support-slot rows and nothing else. Every other caller
	 * behaves exactly as it did.
	 *
	 * @param HitDamage  the damage of the hit that caused it, BEFORE the
	 *                   defender's mitigation. Ignored when the burn is designed
	 * @param bBurnIsDesigned  true when the skill's own row states it burns.
	 *                   `Params.bBurns` is exactly that, so every caller that
	 *                   reads a skill row passes it. A gem or an enemy modifier
	 *                   would pass false. A chance to burn from gear does not
	 *                   come here: `UCataclysmAilments::RollOnLandedBlow` applies
	 *                   the same threshold once for every ailment. Issue #899
	 * @param DealtBy  the actor that dealt the blow, when that is not the
	 *                 instigator: a minion, whose burn is applied in its
	 *                 summoner's name. Recorded as the effect context's source
	 *                 object for the hit and death notices, and read by nothing
	 *                 that works out damage. Issue #41, slice 4
	 * @param Skill    the skill that applied it, when a skill did. Carried on
	 *                 the effect context so the notice of every tick can name
	 *                 it; see `FCataclysmHitDelivery::Skill`. Issue #41, slice 4
	 * @param SkillTagsWithNoSkill  the tags of the skill the burn is a burn of, when no skill object is handed in: a
	 *                 buried weapon's, and a tether's or a projectile's whose skill has gone. Kept on the effect for
	 *                 its ticks' kills, and IDENTITY ONLY; see `ApplyDamageOverTime`. Issue #2683
	 * @param SkillRowWithNoSkill  the row of that skill, captured while it was there, for the same blows; handed to
	 *                 `ApplyDamageOverTime`, which credits and scales the burn by it. Issue #2764, slice 2a
	 * @param LevelFactor  a skill level factor read elsewhere, multiplying the burn's figure, for a burn NOT scaled by its
	 *                 applier: a summoned minion's burn (its summoning skill's, `ACataclysmMinion::LevelFactorOnCreatures`)
	 *                 and a thrall's (the skill that took it, `ACataclysmEnemyCharacter::TakenLevelFactorOnCreatures`).
	 *                 1 for every other burn, and a burn scaled by its applier takes its factor in `ApplyDamageOverTime`
	 *                 instead. Issue #2784, ruled 2026-11-22 (Q4) from the owner's answer of 2026-11-19, "Yes, they
	 *                 scale too": a burn is flat (`DoT_Burn`, 25 a second), not a share of the blow, so a minion's
	 *                 burn took no level factor at all until this, and Summon Imp's imps never burned harder for it
	 * @return whether a burn was applied
	 */
	static bool ApplyBurn(AActor* Instigator, AActor* Target, float HitDamage,
						  bool bScalesWithInstigator = true,
						  bool bBurnIsDesigned = false,
						  AActor* DealtBy = nullptr,
						  const UGameplayAbility* Skill = nullptr,
						  const FGameplayTagContainer* SkillTagsWithNoSkill = nullptr,
						  FName SkillRowWithNoSkill = NAME_None,
						  float LevelFactor = 1.0f);

	/**
	 * A percentage-of-normal stat read as a plain multiplier.
	 *
	 * ONE HUNDRED MEANS UNCHANGED for area of effect and all three damage
	 * over time stats, which is what the design gives them: "They are
	 * percentages of whatever the skill or the effect itself does, so their
	 * baseline is 100% rather than zero." So 148 reads as 1.48, and a
	 * character with no such attribute gets 1.0 rather than 0.
	 *
	 * A NULL SOURCE ANSWERS 1.0, which is how a blow dealt in someone
	 * else's name declines the scaling without every caller writing a
	 * branch of its own.
	 */
	static float AsMultiplier(const UAbilitySystemComponent* Source,
							  const FGameplayAttribute& Stat);

	/**
	 * The same reading, but for the skill in hand rather than the character.
	 *
	 * WHY IT IS A SECOND FUNCTION AND NOT THE ONLY ONE. `AsMultiplier` above
	 * reads a finished gameplay attribute, which holds the value with no skill
	 * in hand, so every modifier naming a required tag is missing from it. That
	 * is the right answer for a character sheet and the wrong one for a skill:
	 * "+15% area of effect for traps" must widen a trap and nothing else. Issue
	 * #943.
	 *
	 * BOTH THE ATTRIBUTE AND THE NAME ARE NEEDED, and they are not the same
	 * thing. The attribute says whether this ability system has the stat at all
	 * and supplies the value to fall back on; the name is the key
	 * `UCataclysmPlayerClassStats::ApplyTo` recorded the stat's inputs under.
	 * `UCataclysmPlayerClassStats::StatToAttribute` is where the pairing is
	 * stated.
	 *
	 * IT FALLS BACK TO EXACTLY WHAT `AsMultiplier` WOULD HAVE ANSWERED whenever
	 * nothing was recorded -- an enemy, or a character before its first refresh
	 * -- so no caller is worse off for using this one.
	 */
	static float AsMultiplierForSkill(const UAbilitySystemComponent* Source,
									  const FGameplayAttribute& Stat,
									  FName StatName,
									  const FGameplayTagContainer& SkillTags);

	/** One tick a second before the attacker's frequency stat is applied. */
	static constexpr float BaseSecondsPerTick = 1.0f;

	/**
	 * What a damage over time effect will do, given who is applying it.
	 *
	 * ALL THREE STATS MULTIPLY, which the design states and which is the whole
	 * reason there are three of them rather than one: "A character with 48% more
	 * of each does not deal 148% of the base total; it deals 1.48 x 1.48 x 1.48,
	 * which is 324%."
	 *
	 * FREQUENCY DIVIDES THE INTERVAL rather than multiplying it, because it is a
	 * rate. The design gives cooldown reduction that form and says damage over
	 * time frequency shares it.
	 *
	 * @param Source  the attacker, or null for a blow dealt in someone else's
	 *                name, which takes none of these three
	 * @param Tags    what the three stats are asked with: the ailment's own
	 *                `Keyword.DoT.*` tag and the applying skill's tags, so a row
	 *                scoped to one ailment applies to that ailment. Empty asks
	 *                only unscoped rows. Issue #1833, the small engine halves
	 */
	static FCataclysmDamageOverTimeNumbers DamageOverTimeNumbers(
		const UAbilitySystemComponent* Source, float DamagePerTick,
		float DurationSeconds,
		const FGameplayTagContainer& Tags = FGameplayTagContainer());

	/** Burn's duration and damage share, or bUsable false if it has none. */
	static FCataclysmStatusEffectNumbers BurnNumbers();

	/** Bleed's duration and damage, or bUsable false if it has none. #1032. */
	static FCataclysmStatusEffectNumbers BleedNumbers();

	/**
	 * One status effect's designed numbers, read from the generated table.
	 *
	 * SHARED BY THE TWO ABOVE RATHER THAN COPIED, since issue #1032 needed a
	 * second one. The rule it enforces is the same for both and is worth stating
	 * once: an effect with no duration, or with no amount, is indistinguishable
	 * from an effect nobody wrote, which is exactly how the missing cooldown in
	 * issue #155 stayed hidden.
	 *
	 * @param RowName    the row in `game/Data/StatusEffects.csv`
	 * @param HumanName  what to call it in the warning, so a reader knows which
	 *                   effect is unusable without looking the row up
	 */
	static FCataclysmStatusEffectNumbers StatusEffectNumbers(
		const TCHAR* RowName, const TCHAR* HumanName);

	/**
	 * The same numbers, found from a status tag rather than a row name.
	 *
	 * WHY BOTH EXIST. Burn and Bleed are asked for by name, because the code
	 * asking is written for those two specifically. Everything that reads a
	 * skill's `Effect` cell has a tag instead, and turning one into the other at
	 * every call site is three lines of `FName` and `FString` juggling that
	 * would be copied rather than shared.
	 *
	 * Answers a struct with `bUsable` false when the tag names no row.
	 */
	static FCataclysmStatusEffectNumbers NumbersForEffectTag(
		const FGameplayTag& EffectTag);

	/**
	 * Which row of `game/Data/StatusEffects.csv` a lasting effect's tag names.
	 *
	 * THE OTHER DIRECTION FROM EVERYTHING ELSE HERE, and issues #1057 and #1058
	 * are why it is needed. Every existing caller knows which effect it wants and
	 * asks for its numbers by row name. Those two nodes start from a tag the
	 * character is already carrying -- "a random debuff you carry" -- and have to
	 * find out what it is before they can put it on anybody else.
	 *
	 * THE RULE IS THE ONE `tools/generate_gameplay_tags.py` ALREADY USES, read
	 * backwards: an effect's tag is its `EffectName` with every non-alphanumeric
	 * character removed, so "Void Splinter" becomes `VoidSplinter`. This compares
	 * the tag's LAST SEGMENT against that, which makes it right for both branches
	 * without knowing there are two: `Status.DoT.VoidSplinter` and
	 * `Keyword.DoT.VoidSplinter` are the same effect and both end in the same
	 * word.
	 *
	 * `State.Stunned` DELIBERATELY MATCHES NOTHING, and that is a fact about the
	 * data rather than a special case here. The stun row is `Debuff_Stun`, whose
	 * name reduces to `Stun`, and a stunned character carries `State.Stunned`.
	 * The consequence is that a character cannot pass its own stun on, which is
	 * the right outcome -- a stun applied with no hit behind it would go round
	 * the design's two anti-stun-lock rules -- but it is not the reason the rule
	 * is written this way.
	 *
	 * @return `NAME_None` when the tag is invalid, the table is missing, or no
	 *         row's name reduces to the tag's last segment
	 */
	static FName StatusEffectRowForTag(const FGameplayTag& EffectTag);

	/**
	 * Whether a skill carrying these tags deals AREA damage, which cannot be
	 * evaded.
	 *
	 * READ OFF THE SKILL'S OWN TAGS, which is where the answer already lived.
	 * `game/Data/WeaponSkills.csv` gives every designed skill a tag list and 37
	 * of them already say this: 33 carry `Type.AOE.PointBlank` and 4 carry
	 * `Type.AOE.Aura`. Nothing had to be invented and no call site has to decide.
	 *
	 * `Type.AOE.Persistent` DOES NOT COUNT, and that is the whole subtlety. The
	 * vocabulary defines it as "Ground effects, clouds, zones", so it describes
	 * the patch of burning ground a skill LEAVES rather than the blow it lands.
	 * Flamedart carries it and is a charge: the charge makes contact and is
	 * evadable, and the fire trail it leaves is a separate thing that damages
	 * whatever stands in it. The zone marks its own ticks as area damage where it
	 * deals them, in ACataclysmGroundZone.
	 *
	 * A SKILL WITH NO AREA TAG DEALS A DIRECT HIT. Cinderslash is
	 * `Type.Strike, Type.Melee` and nothing else, so it is one sword blow and can
	 * be evaded -- which is right, and is what an earlier version of this got
	 * wrong by treating every Strike as area damage.
	 *
	 * AN ENEMY'S ABILITY HAS NO TAG LIST, because enemy abilities are C++
	 * constants rather than rows in the skill matrix. Those pass
	 * `FCataclysmHitDelivery::Area()` instead, which sets the same flag. The
	 * Brute's stomp and the Abyssal Warden's ring are the two that do.
	 */
	static bool IsAreaDamage(const FGameplayTagContainer& SkillTags);

	/**
	 * Whether a blow is an aura's pulse: the skill on its effect context is a `UCataclysmAuraSkill`.
	 *
	 * WHY IT EXISTS. The owner's ruling of 2026-12-16 for Thorns of Glass, chosen as "Hits only": "Your attacks and
	 * skills set it off. Auras, burns, poison and other damage-over-time effects don't." The coordinating session ruled
	 * the same day, under the owner's consistency rule, that every effect answering being struck answers hits only:
	 * the strike back, a defender's retaliation, Beguiling's charm and Funeral Pyre. A tick was already told apart by
	 * `Keyword.DoT` (`FCataclysmIncomingHit::bIsDamageOverTime`). AN AURA'S PULSE WAS NOT: `UCataclysmAuraSkill::Pulse`
	 * deals it through `HitTargets` and `ApplyHit` as an ordinary hit, marked only as area damage, which a point-blank
	 * skill's blow is too. Conflagration's pulses set off 52% of the Thorns of Glass damage in the owner's log.
	 *
	 * READ OFF WHAT EVERY PLAYER BLOW ALREADY CARRIES: `HitTargets` puts the dealing skill on `FCataclysmHitDelivery::
	 * Skill`, and `ApplyHit` writes it to the context with the engine's `SetAbility`. So no new mark was invented.
	 *
	 * BY THE SKILL'S SHAPE AND NOT ITS `Type.AOE.Aura` TAG, deliberately: Whirlwind of Steel is a Strike that carries
	 * the tag, and it is a skill the player swings. Every row of the Aura shape is a `UCataclysmAuraSkill`; two deal
	 * damage today, Conflagration and Living Pyre.
	 *
	 * NOT A TICK TEST: an aura's burn carries the aura too, and is told apart as a tick, as every tick is.
	 *
	 * @return false for a blow no skill dealt -- a creature's attack, a minion's blow, a returned blow
	 */
	static bool IsAnAurasPulse(const FGameplayEffectContextHandle& Context);

	/**
	 * The percent of what a blow took that the skill which dealt it leeches of its own, its row's `LifeLeech`: the Void
	 * Fist's Rip Away, 2026-12-21. Read off the blow's context as `IsAnAurasPulse` reads the skill's shape. Nought for a
	 * skill whose row states none, and for a blow no skill dealt.
	 */
	static float LifeLeechOfTheSkill(const FGameplayEffectContextHandle& Context);

	/**
	 * Whether this skill is a spell, which decides whether spell damage applies.
	 *
	 * BY THE TAG ON THE SKILL, which is how Path of Exile scopes the same stat:
	 * a skill counts as a spell if it carries the Spell tag, and spell damage
	 * modifiers apply to those and to nothing else. In this project the tag is
	 * `Type.Spell` and it sits on the nine Wand and Staff skills -- the two
	 * Magic weapon types, which are also the two weapons whose implicits grant
	 * increased spell damage.
	 */
	static bool IsSpell(const FGameplayTagContainer& SkillTags);

	/** `Type.Spell`. See IsSpell. */
	static const TCHAR* SpellTagName;

	/** `Type.Spell`, or an invalid tag if the vocabulary has lost it. #666. */
	static FGameplayTag SpellTag();

	/**
	 * Whether this skill strikes from range. Issue #666.
	 *
	 * `Type.Ranged` or `Type.Projectile`, because a projectile is ranged. It says
	 * nothing about whether the skill is also a spell: the condition asking about
	 * a ranged ATTACK is what refuses a spell. See
	 * `ECataclysmStatCondition::HitIsRangedAttack`.
	 */
	static bool IsRanged(const FGameplayTagContainer& SkillTags);

	/**
	 * The attacker's increased damage against this target's own damage type.
	 *
	 * A FRACTION, and zero when the target has no type of its own or the
	 * attacker has nothing against it. Only an enemy carries a damage type: see
	 * DamageTypeOf.
	 */
	static float DamageAgainstTypeOf(const UAbilitySystemComponent* Source,
									 const AActor* Target);

	/**
	 * `DamageAgainstTypeOf` for a damage type named outright rather than read off a target: "Demonic", "Void", as
	 * `UCataclysmRoster::NameFor` and an enemy's `DamageType` spell them. A FRACTION; zero for a name that is not one of
	 * the eight, or an attacker with nothing against it.
	 *
	 * FOR A HIT PRICED WITH NO ENEMY IN IT that still has to say what it does to one kind of creature: the item
	 * comparison's line for the run's Cataclysm family (`UCataclysmItemComparison::BasicHitOnAFamilyOf`), ruled by the
	 * coordinating session on 2026-11-19. `DamageAgainstTypeOf` asks this, so the two cannot disagree.
	 */
	static float DamageAgainstTypeNamed(const UAbilitySystemComponent* Source, FName Type);

	/**
	 * This character's flat spell damage, or zero when it has none.
	 *
	 * ADDED TO A SPELL'S BASE RATHER THAN REPLACING IT. The project owner chose
	 * on 2026-08-24 that a spell keeps the weapon's damage and this is added on
	 * top, rather than the Path of Exile shape where a spell ignores the weapon
	 * entirely. That keeps a Wand's own 38 flat damage worth something to the
	 * caster holding it.
	 *
	 * ASKED FOR WITH THE SKILL'S TAGS RATHER THAN READ OFF THE ATTRIBUTE, since
	 * issue #958. The attribute holds the figure worked out with no skill in
	 * hand and with nothing known about the character, so a modifier naming a
	 * required tag and a modifier that depends on the character's state are both
	 * missing from it. "While at or below 35% health, +2% increased damage per
	 * point" is one of the second kind. The attribute is still the fallback, so
	 * an ability system that recorded nothing answers exactly what it did before.
	 *
	 * AND WITH WHAT THE SKILL COST, since issue #983, for the same reason:
	 * a modifier conditioned on the skill's own health cost is another the
	 * attribute could not carry. -1 means no skill in hand and refuses it.
	 *
	 * AND WITH HOW MANY ENEMIES THE ATTACK STRUCK, since issue #1686, for
	 * "Point blank AOE skills deal 15%-25% less damage to a single target":
	 * its spell damage row asks `enemies_hit_at_most`. -1 means no attack in
	 * hand and refuses it.
	 *
	 * AND WITH HOW FAR A CHARGE HAD GONE AND THE RANGE IT USED, ruled
	 * 2026-10-08, for the spell damage row of "Charge skills deal 30%-60%
	 * bonus damage proportional to distance traveled", which is scaled by
	 * `share_of_range_moved`. -1 for a blow that is not a charge's own, which
	 * scales that row to nothing.
	 *
	 * THE WHOLE LINE, THE INCREASES THAT STAND ALONE INCLUDED. `ApplyHit` and
	 * `SkillHitWithNoTarget` no longer price a spell from this since issue
	 * #3019: they take those increases out and put them in the whole hit's
	 * increases (`UCataclysmAbilitySystemComponent::SpellDamagePartsForSkill`).
	 * For a line holding no such increase the two agree.
	 */
	static float SpellDamageOf(const UAbilitySystemComponent* Source,
							   const FGameplayTagContainer& SkillTags,
							   float SkillHealthCostPercent = -1.0f,
							   float TargetDistanceMetres = -1.0f,
							   bool bTargetIsStaggered = false,
							   const AActor* Target = nullptr,
							   int32 EnemiesStruckTogether = -1,
							   float MetresCharged = -1.0f,
							   float ChargeRangeMetres = -1.0f);

	/**
	 * The sum of increases already applied to this character's attack damage.
	 *
	 * A hit needs it to reopen the increases bracket, so that a conditional
	 * increase can join it rather than becoming a second multiplier. Zero for an
	 * ability system this project did not make, which leaves the arithmetic
	 * exactly as it was before that mattered.
	 *
	 * THIS IS THE BRACKET TO UNDO, NOT THE ONE TO REDO. It is what
	 * `UCataclysmPlayerClassStats::ApplyTo` folded into the gameplay attribute,
	 * and it worked that out with no skill in hand and nothing known about the
	 * character. `IncreasesForSkill` below is the same sum worked out again for
	 * the skill being used and the state the character is in, and a hit needs
	 * both: one to take the attribute apart and the other to put it together.
	 */
	static float IncreasesBehindAttackDamage(
		const UAbilitySystemComponent* Source);

	/**
	 * The sum of increases attack damage should be multiplied by right now.
	 *
	 * A FRACTION, like `IncreasesBehindAttackDamage`, and it differs from that
	 * one by exactly the modifiers which could not be judged when the attribute
	 * was written: those scoped to a skill's tags, and those that depend on the
	 * character's state. With neither present the two are equal and the
	 * arithmetic is unchanged. Issues #947 and #958.
	 *
	 * IT FALLS BACK TO `IncreasesBehindAttackDamage` when nothing was recorded
	 * for attack damage, which is the ordinary case for an enemy and for a
	 * player before its first stat refresh.
	 *
	 * AND BY THOSE CONDITIONED ON WHAT THE SKILL COST, since issue #983.
	 * -1 means no skill in hand, which refuses such a modifier.
	 */
	static float IncreasesForSkill(const UAbilitySystemComponent* Source,
								   const FGameplayTagContainer& SkillTags,
								   float SkillHealthCostPercent = -1.0f,
								   float MetresMovedBeforeBlow = -1.0f,
								   float TargetDistanceMetres = -1.0f,
								   bool bTargetIsStaggered = false,
								   const AActor* Target = nullptr,
								   int32 EnemiesStruckTogether = -1,
								   float MetresCharged = -1.0f,
								   float ChargeRangeMetres = -1.0f);

	/**
	 * How much larger an attack should be than its attack-damage attribute
	 * makes it, from "more" multipliers that depend on the skill or the state.
	 *
	 * A MULTIPLIER, AND 1 MEANS NO CHANGE. It is 1 for an ability system this
	 * project did not make, and for any character whose "more" modifiers on
	 * attack damage are all unconditional, because those are already inside the
	 * attribute. `UCataclysmAbilitySystemComponent::AttackDamageMoreForSkill`
	 * says what it is worked out from.
	 *
	 * THE "MORE" HALF OF `IncreasesForSkill`. That one lets a hit count an
	 * increase the attribute could not carry. Until this existed nothing did the
	 * same for a "more" multiplier.
	 */
	static float MoreForSkill(const UAbilitySystemComponent* Source,
							  const FGameplayTagContainer& SkillTags,
							  float SkillHealthCostPercent = -1.0f,
							  float MetresMovedBeforeBlow = -1.0f,
							  float TargetDistanceMetres = -1.0f,
							  bool bTargetIsStaggered = false,
							  const AActor* Target = nullptr,
							  int32 EnemiesStruckTogether = -1,
							  float MetresCharged = -1.0f,
							  float ChargeRangeMetres = -1.0f);

	/**
	 * What one hit of this character's attack damage is worth to a skill with these
	 * tags, read from the whole attack damage line, when no enemy is being struck.
	 * Issue #2234, ruled 2026-10-23.
	 *
	 * FOR THE DAMAGE PRICED OUTSIDE `ApplyHit`: a self hit ("hits you instead",
	 * "backfire"), and next a copied blow and a ground patch. It is `ApplyHit`'s own
	 * weapon part -- the attribute with its folded increases undone, times
	 * `MoreForSkill`, times one plus `IncreasesForSkill` -- with no enemy in it. SINCE #2498 THE THREE ARE PRICED BY
	 * `SkillHitWithNoTarget` below, which is this at the skill's percent and, for a Spell, adds its spell damage. The
	 * copied blow was Echo Chamber's self hit until issue #2749 (B3) made that a share of the player's maximum health.
	 *
	 * NO TARGET AND NO BLOW BEYOND THE TWO USE FACTS. The target is null and every
	 * other blow fact is "not known", so a row about the enemy struck (a boss, its
	 * health, its distance, its ailments, how many were struck) refuses, and a row
	 * about the wearer (still, moving, wounded, its stacks) or the skill's tags is
	 * judged now.
	 *
	 * A PLAIN ROW IS NOT COUNTED TWICE. The attribute already holds it: dividing by
	 * one plus the folded increases takes those back out before `IncreasesForSkill`
	 * puts them in again, and `MoreForSkill` divides the folded "more" out of its own
	 * product. With no attack damage line it is the attribute exactly as it was.
	 *
	 * @param ExtraIncreases  a fraction added to the increases, for a caller with an
	 *        increase of its own to join them; nought for the self hit
	 */
	static float AttackDamageWithNoTarget(const UAbilitySystemComponent* Source,
										  const FGameplayTagContainer& SkillTags,
										  float SkillHealthCostPercent = -1.0f,
										  float MetresMovedBeforeBlow = -1.0f,
										  float ExtraIncreases = 0.0f);

	/**
	 * What one hit of a skill with these tags and this percent is worth when no enemy is being struck: the weapon
	 * part above at `DamagePercent`, AND A SPELL'S SPELL DAMAGE, as `ApplyHit` adds it. Issue #2498, settled
	 * 2026-10-25 by the coordinating session (Q-S1): a Spell's backfire ("half damage"), its Echo Chamber copy ("a
	 * tenth of what it would deal an enemy") and its ground ("one hit of the skill that left it") all name the
	 * Spell's own hit, and a Spell's hit includes its spell damage. THE ECHO CHAMBER COPY LEFT THIS WITH ISSUE #2749
	 * (B3, ruled 2026-11-18): its self hit is a share of the player's maximum health and reads no damage at all.
	 *
	 * `(W / (1 + F) x M x DamagePercent / 100 + SpellFlat) x (1 + A + ExtraIncreases)`, `ApplyHit`'s bracket: the
	 * spell damage is outside the skill's percent and inside the increases. `SpellFlat` is `SpellDamageOf` with this
	 * use's health cost and every blow fact "not known", and nought for a skill without `Type.Spell`, for which this
	 * is `AttackDamageWithNoTarget(...) x DamagePercent / 100` exactly. SINCE #2499 A SKILL WITHOUT `Type.Spell` TAKES
	 * IN ITS PLACE the flat attack damage rows the attribute cannot carry
	 * (`UCataclysmAbilitySystemComponent::FlatTheAttributeCannotCarry`, no row naming `Type.Deployable`), in the same
	 * place; with none worn it is still that exact expression.
	 *
	 * AND THE INCREASED SPELL DAMAGE THAT STANDS ALONE JOINS `A` FOR A SPELL, SINCE ISSUE #3019 (the Wand's and the
	 * Staff's implicits, the rolled affix, the Ritualist's spell damage nodes), and is taken out of `SpellFlat`, as
	 * `ApplyHit` prices it: it raises the whole hit of a spell, once. The spell half of a pair does not.
	 * See `UCataclysmAbilitySystemComponent::SpellDamagePartsForSkill`.
	 *
	 * WHILE A SKILL GADGET'S BLOW IS PRICED (`FPricingASkillGadgetsBlow`), THE SPELL DAMAGE ROWS NAMING
	 * `Type.Deployable` ARE LEFT OUT (Q-S2), as `ApplyHit` leaves them out of a gadget's blow: "Gadgets deal ..." is
	 * written on attack damage and spell damage both, and the attack damage row already reaches the whole hit.
	 */
	static float SkillHitWithNoTarget(const UAbilitySystemComponent* Source,
									  const FGameplayTagContainer& SkillTags,
									  float DamagePercent,
									  float SkillHealthCostPercent = -1.0f,
									  float MetresMovedBeforeBlow = -1.0f,
									  float ExtraIncreases = 0.0f);

	/**
	 * What damage over time of a character's own comes to before it meets anybody, for the two things that deal it by
	 * themselves and not as an effect laid on an enemy: the ground a skill leaves (`UCataclysmSkillTemplate::LeaveZoneAlong`,
	 * whose own expression this was until 2026-12-21) and Wade In (`FCataclysmWadeIn`).
	 *
	 * `SkillHitWithNoTarget` at `DamagePercent` with the `dot_damage` increases in its bracket, then the buffs on the
	 * character (`ModifiedDamage`), then `dot_damage`'s "more" on the whole. The owner's ruling of 2026-12-09: "burning
	 * ground would be dot", and "If it's something you can apply/inflict/etc then increasing your damage should also
	 * increase the damage of that thing".
	 *
	 * @param Tags  what the rows are asked with: `Keyword.DoT`, and no delivery tag, so a row for melee, ranged, projectile
	 *              or spell damage does not raise it
	 * @param ExtraIncreases  a fraction added in the same bracket, for a caller with an increase of its own
	 */
	static float DamageOverTimeWithNoTarget(const UAbilitySystemComponent* Source,
											const FGameplayTagContainer& Tags,
											float DamagePercent,
											float ExtraIncreases = 0.0f);

	/** The two tags that make a skill's hit area damage. */
	static const TCHAR* PointBlankAreaTagName;
	static const TCHAR* AuraAreaTagName;

	/**
	 * Which of the defender's eight resistances this attacker's damage is met by.
	 *
	 * An enemy's own damage type, and `NAME_None` for anything else. See the
	 * definition for why only one side of a fight is typed.
	 */
	static FName DamageTypeOf(const AActor* Attacker);

	/**
	 * Apply damage over a duration, scaled by the attacker's three stats.
	 *
	 * A FIXED AMOUNT PER TICK, NOT A TOTAL HANDED OUT IN INSTALMENTS, and until
	 * issue #895 it was the other way round. The design says so outright: "A
	 * damage over time effect deals a fixed amount per tick. It is not a total
	 * handed out in instalments. A bleed that deals 20 damage per tick, ticks
	 * once per second and lasts 5 seconds deals 100 damage in total, and every
	 * one of those three numbers can be raised on its own." It calls that a
	 * deliberate departure from Path of Exile and Last Epoch, both of which
	 * spread a total.
	 *
	 * THAT DIFFERENCE IS THE WHOLE REASON THERE ARE THREE STATS. Spreading a
	 * total means raising the tick rate delivers the same damage sooner and adds
	 * nothing, so `Stat_Increased_damage_over_time_frequency` could not have been
	 * worth anything. The project owner chose the per-tick reading on 2026-08-24.
	 *
	 * ALL THREE MULTIPLY. "A character with 48% more of each does not deal 148%
	 * of the base total; it deals 1.48 x 1.48 x 1.48, which is 324%."
	 *
	 *   Damage over Time            each tick hits harder
	 *   Damage over Time Frequency  more ticks in the same time
	 *   Damage over Time Duration   the effect runs for longer
	 *
	 * FREQUENCY DIVIDES THE INTERVAL RATHER THAN MULTIPLYING IT, because it is a
	 * rate, which is the same form the design gives cooldown reduction: "Damage
	 * over time frequency uses the same form, because it is also a rate."
	 *
	 * THE STRONGEST APPLICATION WINS. Issue #1503. A second application of the
	 * same effect on the same target replaces the running one only if it deals
	 * more damage a second, after the attacker's own stats. An equal or weaker
	 * one leaves the running one alone and only refreshes how long it runs,
	 * never shortening it, so the running one's ticks carry on.
	 *
	 * EXCEPT CONVERTED DAMAGE (`bIsConvertedDamage`), WHICH HOLDS NO SLOT. Issue
	 * #2275, ruled 2026-11-01. Each converted blow is laid as its own effect and
	 * takes nothing off; no other application is compared with one, refreshes
	 * one or takes one off; and a converted blow restarts no bleed's four
	 * seconds of movement.
	 *
	 * A TARGET CARRYING `ailment_immunity` FOR THIS AILMENT IS GIVEN NOTHING, and
	 * false is returned: "Unaffected by bleeding", ruled 2026-10-06. It is asked
	 * before anything else happens, so the applier's `dot_applied` event is not
	 * raised. Converted damage (`bIsConvertedDamage`) is not refused.
	 *
	 * @param DamagePerTick  what ONE tick deals before the attacker's stats
	 * @param DurationSeconds  before the attacker's duration stat
	 * @param EffectTag    granted for the duration, and what makes it one stack
	 * @param bScalesWithInstigator  false for a blow dealt in someone else's
	 *                     name. A minion's burn is applied with its summoner as
	 *                     the instigator, and the design names damage over time
	 *                     among what a minion does not take from its summoner.
	 * @param DealtBy      the actor that dealt it, when that is not the
	 *                     instigator. Recorded as the context's source object;
	 *                     see `ApplyBurn`. Issue #41, slice 4
	 * @param Skill        the skill that applied it, when a skill did; see
	 *                     `ApplyBurn`. Issue #41, slice 4
	 * @param DamageType   the type the ticks are met by, or NAME_None for the
	 *                     instigator's. A dungeon floor rule passes its row's,
	 *                     because its instigator is the floor's shared hazard
	 *                     source. Issue #1924
	 * @param SkillTagsWithNoSkill  the tags of the skill this effect's ticks are ticks of, when no skill object is
	 *                     handed in, or null. Issue #2683. Copied onto the effect (`UCataclysmRuntimeEffect`), so a
	 *                     tick's kill carries them to the killer's rows as `KillingSkillTags`, and its hit notice
	 *                     names them. When null, the tags of `Skill` are kept there instead, so a burn whose skill
	 *                     goes mid-burn keeps them. IDENTITY ONLY, ruled 2026-11-01 (J1): nothing that prices the
	 *                     effect reads them, and only `Skill` reaches the caster's stats
	 * @param SkillRowWithNoSkill  the row of the skill this effect's ticks are ticks of, captured while it was there,
	 *                     for an effect laid when its skill object may have gone: a trap's damage over time share, a
	 *                     projectile's, a buried weapon's or a zone's burn. Issue #2764, slice 2a. With `Skill`, it
	 *                     names the row each tick credits (`UCataclysmRuntimeEffect::SkillRowToCredit`) and the row
	 *                     whose level factor sizes the ticks, read once here, by the owner's ruling of 2026-11-19
	 */
	static bool ApplyDamageOverTime(AActor* Instigator, AActor* Target,
									float DamagePerTick, float DurationSeconds,
									const FGameplayTag& EffectTag,
									bool bScalesWithInstigator = true,
									AActor* DealtBy = nullptr,
									const UGameplayAbility* Skill = nullptr,
									FName DamageType = NAME_None,
									bool bIsConvertedDamage = false,
									const FGameplayTagContainer* SkillTagsWithNoSkill = nullptr,
									FName SkillRowWithNoSkill = NAME_None);

	/**
	 * Apply a share of the target's current health as damage over time. Void
	 * Splinter, which is the only effect stating one. Issue #915.
	 *
	 * A SHARE AND NOT AN AMOUNT. `game/Data/StatusEffects.csv` gives Void
	 * Splinter "1% of current HP per second over 4 seconds", so what a tick
	 * deals depends on the health the target has when it lands, and
	 * `ApplyDamageOverTime` above works out one fixed amount up front. The
	 * share travels on the effect under `ShareOfCurrentHealthDataName`, and the
	 * target's `UCataclysmVitalAttributeSet` turns it into damage on each tick.
	 *
	 * TWO OF THE ATTACKER'S THREE STATS. The project owner answered on #915 on
	 * 2026-09-11: the damage over time damage stat does not raise the share,
	 * and frequency and duration still apply. A chance past 100% still raises
	 * it; that is the caller's magnitude, already in `SharePerTick`.
	 *
	 * THE STRONGEST APPLICATION WINS, BY SHARE A SECOND, as
	 * `ApplyDamageOverTime` compares damage a second. Issue #1503. An equal or
	 * weaker one only refreshes how long the running one lasts, and never
	 * shortens it.
	 *
	 * A BOSS IS NEVER TAKEN BELOW HALF ITS MAXIMUM HEALTH BY IT. See
	 * `ShareOfHealthTick`.
	 *
	 * @param SharePerTick     a fraction of current health, so 0.01 is 1%
	 * @param DurationSeconds  before the attacker's duration stat
	 * @param EffectTag        granted for the duration, and what makes it one
	 *                         stack
	 * @return whether anything was applied or refreshed
	 */
	static bool ApplyShareOfHealthOverTime(AActor* Instigator, AActor* Target,
										   float SharePerTick, float DurationSeconds,
										   const FGameplayTag& EffectTag,
										   bool bScalesWithInstigator = true,
										   const UGameplayAbility* Skill = nullptr,
										   FName SkillRowWithNoSkill = NAME_None);

	/**
	 * Above nought, every damage over time effect this character applies also
	 * REFRESHES its other damage over time effects on that target. Ruled
	 * 2026-10-06 for "Plague Doctor (6-Piece Bonus): When you apply a DoT to an
	 * enemy, all other DoTs you have on that enemy have their duration
	 * refreshed". A yes or a no, with no gameplay attribute. Asked with the tag
	 * of the ailment being applied.
	 */
	static const TCHAR* DotApplicationRefreshesOthersStat;

	/**
	 * Give every damage over time effect `Owner` has on `Target`, other than the
	 * one granting `Except`, the whole of ITS OWN duration again: the duration it
	 * was applied with, counted from now. Never shorter than it has left. Its
	 * figures, its ticks and its instigator stay as they were. Only an effect
	 * that still has damage to deal is one; a slow or a mark is not.
	 *
	 * @return how many effects were given more time
	 */
	static int32 RefreshOtherDamageOverTime(const AActor* Owner, AActor* Target,
											const FGameplayTag& Except);

	/**
	 * The percent of what a running share of health ailment had left that it
	 * deals AT ONCE, when the character that applied it applies it again with
	 * no row saying so. NOUGHT: by itself the ailment does not detonate, and a
	 * second application refreshes or replaces the first as it always has.
	 * Ruled 2026-10-06: the row is what makes it detonate. THIS IS THE ONE
	 * SWITCH: at 100 every Void Splinter would detonate by itself, and a row's
	 * figure would be an increase on that, with nothing else to change.
	 */
	static constexpr float DetonationPercentByItself = 0.0f;

	/**
	 * The percent of what its running application has left that `Applier`
	 * deals at once by applying `Ailment` again: nought when it does not
	 * detonate. With a row of the applier's that hangs an increase on the
	 * ailment, 100 raised by that increase, so "detonate for 50%-100%
	 * increased damage" is 150 to 200. Asked of the applier now, so an item
	 * taken off stops it at the next application.
	 */
	static float DetonationPercentWhenReapplied(const UAbilitySystemComponent* Applier,
												const FGameplayTag& Ailment);

	/**
	 * What one tick of a share of current health deals, before the target's
	 * armour and resistance. Issue #915.
	 *
	 * THE SHARE TIMES THE HEALTH THE TARGET HAS NOW, so each tick is smaller
	 * than the one before and it never finishes anything off on its own.
	 *
	 * A BOSS IS HELD AT HALF ITS MAXIMUM HEALTH. A tick that would take it lower
	 * stops at that line, and a tick against a boss already below it deals
	 * nothing. The owner asked for bosses to be protected and left the form and
	 * the number to a judgement, which `docs/DECISIONS.md` records with its
	 * sources. A boss is what `ACataclysmEnemyCharacter::IsBoss` says: the Boss
	 * and Cataclysm Boss rarities.
	 *
	 * @param Share    a fraction of current health, so 0.01 is 1%
	 * @param bIsBoss  whether the target is a boss
	 */
	static float ShareOfHealthTick(float Share, float Health, float MaxHealth,
								   bool bIsBoss);

	/**
	 * How much this effect may still take from a target: what a boss holds above
	 * half its maximum health, and all of its health for anything else.
	 * Issue #915.
	 *
	 * THE FLOOR IN ONE PLACE, ASKED AT TWO. `ShareOfHealthTick` above asks
	 * before the target's defences, so a boss's armour and resistance still
	 * lower the tick. `UCataclysmVitalAttributeSet` asks again about what
	 * finally reaches health, because a stat making the boss take more damage
	 * than normal would otherwise carry the one tick that reaches the line past
	 * it. The coordinating session asked for the second on 2026-09-11.
	 */
	static float ShareOfHealthRoomLeft(float Health, float MaxHealth,
									   bool bIsBoss);

	/** The share of its maximum health a boss is held at. Issue #915. */
	static constexpr float BossFloorShareOfMaxHealth = 0.5f;

	/**
	 * How many ticks a running damage over time effect has left. Issue #1833
	 * group D part 4.
	 *
	 * THE ENGINE'S OWN RULE, read in UE 5.8's GameplayEffect.cpp: the period
	 * timer repeats every `SecondsPerTick`, and when the duration runs out
	 * `CheckDuration` runs one last tick only if the period timer is due at that
	 * moment (`PeriodTimeRemaining <= KINDA_SMALL_NUMBER`). So the ticks left are
	 * the one due in `FirstTickInSeconds` and each `SecondsPerTick` after it, up to
	 * and including the end, within that same tolerance.
	 *
	 * BOTH TIMES ON ONE CLOCK, the timer manager's: the period timer's remaining time
	 * and the duration timer's. The world clock differs from it within a frame.
	 *
	 * @param FirstTickInSeconds  what the period timer has left, or below 0 for none
	 * @param SecondsLeft         what the effect has left, or below 0 for no end
	 * @return 0 for an effect that does not tick or never ends
	 */
	static int32 DamageOverTimeTicksLeft(float FirstTickInSeconds, float SecondsPerTick,
										 float SecondsLeft);

	/**
	 * What `Ticks` ticks of a share of current health would take if nothing else
	 * struck: Health x (1 - (1 - Share)^Ticks), within `ShareOfHealthRoomLeft`, so a
	 * boss is held at its line as its ticks hold it. Ruled 2026-10-01 for the
	 * remaining damage of a Void Splinter. Issue #1833 group D part 4.
	 *
	 * @param Share  a fraction of current health a tick, so 0.01 is 1%
	 */
	static float ShareOfHealthOverTicks(float Share, float Health, float MaxHealth,
										bool bIsBoss, int32 Ticks);

	/**
	 * What a running damage over time effect on `Defender` would still deal,
	 * before the defender's defences: its per-tick damage times the ticks left,
	 * or for a share of current health, `ShareOfHealthOverTicks`. 0 for an effect
	 * that is not a damage over time, is inhibited, or has no tick left. Issue
	 * #1833 group D part 4.
	 *
	 * A BLEED'S TICKS COUNT AT THE FIGURE OF A TARGET THAT STANDS, moving or not: whether it will move when each lands
	 * is not known, and moving doubles a tick only as it lands. A judgement, issue #2929 (2026-12-23).
	 */
	static float RemainingDamageOverTime(const UAbilitySystemComponent* Defender,
										 const FActiveGameplayEffectHandle& Handle);

	/** One damage over time ailment running on a character. Issue #919. */
	struct FRunningAilment
	{
		/** The tag it grants, such as `Keyword.DoT.Disease`. */
		FGameplayTag Ailment;

		/**
		 * What it deals a second, as it was stated when it was applied. For an
		 * ailment that takes a share of health this is the SHARE a second, a
		 * fraction, and `bShareOfHealth` says so.
		 */
		float DamagePerSecond = 0.0f;

		/** Whether it takes a share of current health a tick, as a Void Splinter does. */
		bool bShareOfHealth = false;

		/** How long it has left. */
		float SecondsLeft = 0.0f;

		/** Who applied it: the instigator of the running effect. */
		TWeakObjectPtr<AActor> Applier;
	};

	/**
	 * The running application of this ailment on `Carrier`, when it has one that
	 * states a damage and has time left. The strongest, which is the one an
	 * enemy carries: it holds one application of an ailment at a time.
	 */
	static bool RunningAilmentOn(AActor* Carrier, const FGameplayTag& Ailment,
								 FRunningAilment& Out);

	/**
	 * Put a COPY of a running ailment on `Target`: the same damage a second, for
	 * the seconds the original had left, with `Applier` as its source. Issue
	 * #919, ruled 2026-10-06: "a copy carries what the source has left".
	 *
	 * NONE OF THE APPLIER'S DAMAGE OVER TIME STATS IS APPLIED AGAIN. The figure
	 * copied already holds them, and applying them twice would make each hop
	 * stronger than the last.
	 *
	 * IT IS NOT THE APPLIER APPLYING A DAMAGE OVER TIME, so its `dot_applied`
	 * event is not raised: the ailment moved, and nobody acted. The target does
	 * receive what the applier's rows hang on the ailment, as it would from an
	 * application, so a copy can pass on again when ITS carrier dies.
	 *
	 * WITH NO DAMAGE TYPE, as `UCataclysmContagion::SpreadOne` applies one.
	 *
	 * A target already carrying a stronger one would keep it and have it
	 * refreshed, by the rule every application follows; the spread at a death
	 * never offers it one, because it passes over whoever carries the ailment.
	 */
	static bool ApplySpreadCopy(AActor* Applier, AActor* Target,
								const FRunningAilment& Running);

	/**
	 * Put a copy of an ailment just applied to `Target` on the `Count` nearest
	 * enemies of `Applier` within 5 metres of it that do not already carry the
	 * ailment. Ruled 2026-10-06 for "Burn effects you apply spread to 1-2 nearby
	 * enemies". Each copy is a spread copy: the same damage a second for the
	 * same time, no `dot_applied`, and it spreads no further on application.
	 *
	 * @return how many copies were applied
	 */
	static int32 SpreadOnApplication(AActor* Applier, AActor* Target,
									 const FRunningAilment& Applied, int32 Count);

	/**
	 * How near the struck enemy another must stand to be given the random buff Plague's spread, in metres. Ruled
	 * 2026-10-26 (issue #2538, batch 4): "every enemy within 3 m". Not `UCataclysmContagion::SpreadFromTheDyingMetres`,
	 * the Plague Doctor blast's 5, which stays as it is. See `ApplyDamageOverTime`.
	 */
	static constexpr float PlagueSpreadMetres = 3.0f;

	/**
	 * Deal `Percent` of the remaining damage of every damage over time effect
	 * `Owner` placed on `Target`, each as ONE damage instance delivered as its
	 * ticks are: the effect's own context, so its instigator and causer, and its
	 * tags, so the same element, the damage over time flag and a bleed's flag.
	 * The share-of-current-health magnitude is not carried; the instance states
	 * its amount. Issue #1833 group D part 4, ruled 2026-10-01.
	 *
	 * OWN MEANS THE CONTEXT'S INSTIGATOR IS `Owner`. A minion's burn is the
	 * minion's (ruled 2026-09-17), so it is never the summoner's here.
	 *
	 * THROUGH THE SAME DAMAGE CALCULATION AS A TICK, block included, with no
	 * handling of its own, so a ruling about how damage over time meets a
	 * defence covers this instance and the ticks at once.
	 *
	 * @param OnlyGranting  only effects granting this tag, e.g. a Necrosis; an
	 *                      invalid tag takes every one
	 * @param bEndEach      remove each effect once its share is dealt
	 * @param OnlyAsked     when given, NOTHING IS DEALT AND NOTHING ENDS: what each instance would come to against the
	 *                      target's defences now is added here instead, worked out by the same damage code. Each is
	 *                      asked alone, so each meets the whole of the energy shield
	 * @return how many effects were dealt
	 */
	static int32 DealRemainingDamageOverTime(const AActor* Owner, AActor* Target, float Percent,
											 const FGameplayTag& OnlyGranting, bool bEndEach,
											 TArray<FCataclysmDamageResult>* OnlyAsked = nullptr);

	/** Flagellant's switch: above nought, `DealAtOnceWhatWouldKill` does what it says for this character's enemies. */
	static const TCHAR* DamageOverTimeDealtAtOnceStat;

	/**
	 * "When an enemy carries a debuff you also carry and your damage over time on it is enough to kill it, all that damage
	 * is dealt at once. It deals no more than your damage over time had left to deal." Flagellant, the owner's Masochist
	 * tree edit of 2026-12-21. Asked of the ENEMY, four times a second, for whoever's damage over time it carries.
	 *
	 * ENOUGH IS WHAT WOULD REACH ITS HEALTH, after its Armor, its resistance and its energy shield. While it has an energy
	 * shield a Bleed counts nothing, because a Bleed deals nothing to it then.
	 *
	 * AN ENEMY THAT CANNOT DIE NOW KEEPS YOUR DAMAGE OVER TIME and is asked again: one no damage reaches, one an Unholy
	 * Sigil protects or a take holds alive, one its own fight keeps above nought.
	 *
	 * @return how many damage over time effects were dealt at once
	 */
	static int32 DealAtOnceWhatWouldKill(AActor* Carrier);

	/**
	 * Where the damage code writes what a blow would come to, while `DealRemainingDamageOverTime` only asks; null at every
	 * other moment. `UCataclysmVitalAttributeSet` answers and returns before the blow changes anything.
	 */
	static FCataclysmDamageResult* AnswerTo;

	/**
	 * Grant a tag for a duration and nothing else.
	 *
	 * WHAT A BUFF OR A DEBUFF IS UNTIL ITS MAGNITUDE CAN BE APPLIED. Burning
	 * Wrath's more fire damage, Martyr's Ember's stored damage and
	 * Subjugate's Madness all name effects this project has no attribute or hook
	 * for. Granting the tag makes the duration real and makes "is it up?" a
	 * question with a true answer, which is what everything else can be built
	 * against later. Issue #166.
	 *
	 * ONE STACK ONLY, refreshed rather than added to. The design requires one stack
	 * of every ailment and damage over time effect (narrowed on 2026-11-17, #913);
	 * this keeps the same shape.
	 *
	 * AND A SHORTER APPLICATION NEVER CUTS A LONGER ONE SHORT. Issue #1576. An
	 * effect that is only a tag has no figure but its duration, so the longer of
	 * two applications wins: a shorter one changes nothing, and a longer one
	 * extends the running one to its own length.
	 *
	 * @param StatedStrength  the figure this application claims, or zero for an
	 *        effect that states none. Issue #1256.
	 *
	 *        WHY AN EFFECT WITH NO STAT TO MOVE MAY STILL STATE A FIGURE.
	 *        Cripple's 30 is a PERCENTAGE slow that
	 *        `ACataclysmEnemyCharacter::CrippleMultiplier` turns into a
	 *        multiplier. It cannot go through `ApplyNamedEffect`, which
	 *        SUBTRACTS its figure from an attribute -- that is right for Shred
	 *        taking 10 off a resistance and wrong for a percentage, and no
	 *        enemy attribute is read for speed in any case. So the figure
	 *        travels with the tag and the reader asks for it.
	 *
	 *        ZERO LEAVES EVERY EXISTING CALLER EXACTLY AS IT WAS, which is all
	 *        of them: no caller passed a figure before this parameter existed.
	 *
	 * THE 1576 EXEMPTION ENDS WHERE A FIGURE BEGINS, and that is a behaviour
	 * change worth stating. That judgement compares tag-only effects BY
	 * DURATION because they "have no figure but its duration". An application
	 * that states one is no longer that case, so the ruling it was an exception
	 * to applies again: the stronger application's figure wins, and a weaker
	 * one still refreshes the duration without shortening it.
	 */
	static bool ApplyTagForDuration(AActor* Instigator, AActor* Target,
									const FGameplayTag& EffectTag,
									float DurationSeconds,
									float StatedStrength = 0.0f);

	/**
	 * Apply a named status effect together with the stat change it carries.
	 *
	 * WHAT THIS ADDS OVER `ApplyTagForDuration` ABOVE, which grants the tag and
	 * nothing else: a debuff whose sentence names a number now applies that
	 * number. Shred is the first. Its row in `game/Data/StatusEffects.csv` reads
	 * "reduces the affected enemy's resistance by 10 for 6 seconds", and until
	 * this the tag went on and the resistance did not move.
	 *
	 * WHICH STATS IT MOVES IS THE `MovesStat` COLUMN of
	 * `game/Data/StatusEffects.csv`, since issue #1144: Shred's resistance of
	 * the attacker's element, and Abyssal Aura's Demonic and War resistance.
	 *
	 * THE STRONGEST APPLICATION WINS, which the project owner ruled on
	 * 2026-09-09. Issue #1503. Two applications of one effect on one target
	 * are compared by what each STATES, summed over the stats it touches and
	 * before the target's resistances. A weaker or equal one leaves the running
	 * one's figures alone and only refreshes how long it runs, never shortening
	 * it. A stronger one is sized against the target without the application
	 * it replaces.
	 *
	 * WHICH RESISTANCE IT REDUCES COMES FROM THE SKILL, not from the effect.
	 * Anathema reads "Demonic resistance cut by 40%" and carries
	 * `Element.Demonic`; a Shred from a Death skill should cut Death resistance.
	 * Passing no damage type reduces every resistance at once, through the
	 * generic All Resistance attribute.
	 *
	 * THE REDUCTION CANNOT TAKE A RESISTANCE PAST ZERO. `game/Data/StatusEffects.csv`
	 * says so for Shred: "magnitude raises the reduction until that resistance
	 * reaches zero, then extends the duration instead". The clamp is here; the
	 * spilling-into-duration half is not built, and #1144 carries it.
	 *
	 * @param Magnitude  the size to apply, or zero or less to take the effect's
	 *                   own designed Strength out of the status effect table
	 * @param DamageType the attacker's damage type, deciding which resistance is
	 *                   reduced. None reduces all resistance.
	 * @return whether anything was applied
	 */
	static bool ApplyNamedEffect(AActor* Instigator, AActor* Target,
								 const FGameplayTag& EffectTag,
								 float DurationSeconds,
								 float Magnitude = 0.0f,
								 FName DamageType = NAME_None);

	/**
	 * What a blow or a damage over time effect keeps while its attacker carries Withered Touch: one less the row's
	 * `Strength` as a share, 0.8 for its 20; one without the tag. Ruled 2026-10-26: "the cursed player's OWN damage
	 * only". `ApplyHit` and `ApplyDamageOverTime` ask it, and each leaves out a use a minion cast in the attacker's name.
	 */
	static float KeptUnderWitheredTouch(const AActor* Attacker);

	/**
	 * The name what a lasting effect STATED travels under, on the effect
	 * itself, as a set-by-caller number that no modifier reads. Issue #1503.
	 *
	 * `ApplyPin`, `ApplyNamedEffect` and `ApplyDamageOverTime` compare a new
	 * application with the running one by what each stated. What the running
	 * one took has been clamped against the target and cannot answer that.
	 *
	 * A PLAIN NAME AND NOT A GAMEPLAY TAG. Gameplay tags are registered in
	 * `game/Config/Tags/CataclysmTags.ini`, which is generated from the Tags
	 * sheet of `docs/All_Things_Cataclysm.xlsx`, so a new tag would be a
	 * workbook edit. A set-by-caller number can be keyed by a plain name, and
	 * nothing is ever scoped by this one.
	 */
	static const TCHAR* StatedMagnitudeDataName;

	/**
	 * The name an effect is stamped under when it is converted damage not yet taken, with any value above nought.
	 * Ruled 2026-10-06. A plain name and no gameplay tag, as `StatedMagnitudeDataName` is. Read by
	 * `UCataclysmDebuffs::Cleanse`, which keeps the effect, and by `UCataclysmVitalAttributeSet`, whose bleed tick
	 * does not double it while its carrier moves (issue #2929), and in `CataclysmSkillEffects.cpp` by
	 * `IsConvertedDamageNotYetTaken`, which keeps the effect out of the one bleed slot (issue #2275, ruled 2026-11-01).
	 */
	static const TCHAR* ConvertedDamageDataName;

	/**
	 * The name the damage over time dealing the healing a Necrosis denied is stamped under, with any value above
	 * nought. Issue #920, ruled by the coordinating session 2026-10-31. A plain name and no gameplay tag, as
	 * `ConvertedDamageDataName` is, and a mark of its own rather than that one, which the bleed gate and other code
	 * read. Read by `UCataclysmDebuffs::Cleanse`, which keeps the effect, since the denial has already happened, and by
	 * `RefreshOtherDamageOverTime`, which does not lengthen it, since that would deal more than was denied.
	 */
	static const TCHAR* DeniedHealingDataName;

	/**
	 * The name a blow certain to be critical is stamped under, with any value above nought:
	 * `FCataclysmHitDelivery::bCertainCritical`, read by `UCataclysmVitalAttributeSet` where it sets a hit's critical
	 * chance. A plain name and no gameplay tag, as `DeniedHealingDataName` is. Flaying Lash's second crack, 2026-12-10.
	 */
	static const TCHAR* CertainCriticalDataName;

	/**
	 * The name a blow's carried critical strike multiplier is stamped under: `FCataclysmHitDelivery::CarriedCritMultiplier`,
	 * read by `UCataclysmVitalAttributeSet` where it sets a hit's multiplier, which it replaces when above nought. Issue
	 * #3258 (2026-12-11).
	 */
	static const TCHAR* CarriedCritMultiplierDataName;

	/**
	 * The name the part of a blow that no critical strike changes is stamped under:
	 * `FCataclysmHitDelivery::ShareNoCriticalChanges`, read by `UCataclysmVitalAttributeSet`. Shield Bash, 2026-12-23.
	 */
	static const TCHAR* ShareNoCriticalChangesDataName;

	/**
	 * The name a blow's already-priced critical strike multiplier is stamped under:
	 * `FCataclysmHitDelivery::PricedCriticalMultiplier`, read by `UCataclysmVitalAttributeSet`. Master's Edge, 2026-12-20.
	 */
	static const TCHAR* PricedCriticalDataName;

	/**
	 * The name an effect is stamped under when its blow is the consequence of a death, with any value above
	 * nought. Ruled 2026-10-07. A plain name and no gameplay tag, as `ConvertedDamageDataName` is. Read by
	 * `UCataclysmCombatEvents::NoteBlow`. See `FCataclysmHitDelivery::bIsConsequenceOfADeath`.
	 */
	static const TCHAR* ConsequenceOfADeathDataName;

	/**
	 * The stat "Your first hit against each enemy deals no damage" (D2-2, the new-code drawbacks' slice 6, 2026-12-18)
	 * gives: a flag, worn when it reads above nought. It has no gameplay attribute; `ApplyHit` reads it with
	 * `UCataclysmAbilitySystemComponent::StatForSkill` and the blow's skill tags on the blow's instigator, as slice 1's
	 * flags are read.
	 */
	static const TCHAR* FirstHitDealsNoDamageStat;

	/**
	 * The name an effect is stamped under when its blow is one returned for a blow taken, with any value above nought.
	 * Issue #2749 (B1). A plain name and no gameplay tag, as `ConsequenceOfADeathDataName` is. Read by
	 * `UCataclysmCombatEvents::NoteBlow`. See `FCataclysmHitDelivery::bIsRetaliation`.
	 */
	static const TCHAR* RetaliationDataName;

	/**
	 * The name an effect is stamped under when its blow is a minion's detonation, with any value above nought. A plain name
	 * and no gameplay tag, as `RetaliationDataName` is. Read by `UCataclysmCombatEvents::NoteBlow`. See
	 * `FCataclysmHitDelivery::bIsAMinionsDetonation`.
	 */
	static const TCHAR* MinionsDetonationDataName;

	/**
	 * The name an effect is stamped under when its blow is a part of a hit Bound Bones divided, with any value above nought.
	 * A plain name and no gameplay tag, as `RetaliationDataName` is. See `FCataclysmHitDelivery::bIsAPartOfADividedHit`.
	 */
	static const TCHAR* PartOfADividedHitDataName;

	/** The stamp `FCataclysmHitDelivery::bIsAStrikeWithTheSummoner` leaves on the effect (Strength in Numbers). */
	static const TCHAR* StrikeWithTheSummonerDataName;

	/**
	 * The name an effect is stamped under when its blow cannot be evaded, with any value above nought. Ruled
	 * 2026-10-07. A plain name and no gameplay tag, as `ConsequenceOfADeathDataName` is. Read by
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` before the blow is resolved. See
	 * `FCataclysmHitDelivery::bCannotBeEvaded`.
	 */
	static const TCHAR* CannotBeEvadedDataName;

	/**
	 * The name an effect is stamped under when its target cannot reduce or mitigate its blow, with any value above
	 * nought. Ruled 2026-10-12. A plain name and no gameplay tag, as `CannotBeEvadedDataName` is. Read by
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` before the blow is resolved. See
	 * `FCataclysmHitDelivery::bCannotBeMitigated`.
	 */
	static const TCHAR* CannotBeMitigatedDataName;

	/**
	 * The name an effect is stamped under when its blow cannot kill the player, with any value above nought. The
	 * owner's ruling of 2026-12-21 for Thorns of Glass. A plain name and no gameplay tag, as `CannotBeMitigatedDataName`
	 * is. Read by `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` among its saves from a lethal blow. See
	 * `FCataclysmHitDelivery::bCannotKillThePlayer`.
	 */
	static const TCHAR* CannotKillThePlayerDataName;

	/**
	 * The name an effect is stamped under when its blow ignores a share of armour that a modifier naming its
	 * kind stated; the value is that share in per cent. Ruled 2026-10-07. A plain name and no gameplay tag, as
	 * `CannotBeEvadedDataName` is. Read by `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` before the
	 * blow is resolved. See `FCataclysmHitDelivery::NamedArmorPenetrationPercent`.
	 */
	static const TCHAR* NamedArmorPenetrationDataName;

	/**
	 * The name an effect is stamped under when its blow is a row's answer to an event, with any value above
	 * nought. Ruled 2026-10-07. A plain name and no gameplay tag, as `CannotBeEvadedDataName` is. Read by
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` where it records who struck the target. See
	 * `FCataclysmHitDelivery::bIsARowsAnswerToAnEvent`.
	 */
	static const TCHAR* RowsAnswerToAnEventDataName;

	/**
	 * What the running application of this effect on this actor STATED, or a
	 * negative number when nothing is running or it stated nothing. Issue #1256.
	 *
	 * WHAT ASKS FOR IT. `ACataclysmEnemyCharacter::CrippleMultiplier` read the
	 * Status Effects row's static `Strength` and so applied the designed 30%
	 * however the curse was applied -- no magnitude reached it, and the row's
	 * own sentence promising a cap of 80% could not be true.
	 *
	 * NEGATIVE MEANS UNKNOWN, the convention this project uses for every reading
	 * that may be absent, and the caller falls back to the row. Zero is NOT that
	 * signal: an application may legitimately state nothing, which is every
	 * tag-only effect, and a caller that wants the row's figure in that case has
	 * to ask for it rather than receive it by accident.
	 *
	 * THE STRONGEST RUNNING APPLICATION IS THE ONE ANSWERED, which is the rule
	 * the store was built for rather than a choice made here.
	 */
	static float StatedStrengthOn(const AActor* Target,
								  const FGameplayTag& EffectTag);

	/**
	 * The share of its speed a character keeps while it carries Cripple: 1 with no Cripple, otherwise 1 less the
	 * strongest stated strength, or less the row's own figure when the application stated none. Never nought,
	 * because an attack interval divides by it.
	 *
	 * ONE READER FOR EVERY CHARACTER, since issue #2273. A creature multiplies its walking speed by it and divides
	 * its seconds between attacks by it (`ACataclysmEnemyCharacter::SpeedMultiplier`). A player does the same for
	 * its walking speed, its seconds between swings and its seconds between throws. Until that issue only a
	 * creature read Cripple, and a player who carried it was not slowed. DEFINED IN CataclysmEnemyCharacter.cpp,
	 * where the body has always been.
	 */
	static float CrippleMultiplierOn(const AActor* Carrier);

	/**
	 * The share of its speed a character keeps while it carries Wither: 1 with no Wither, otherwise 1 less the
	 * figure the application stated, or the `Debuff_Wither` row's when it stated none. Issue #1722.
	 *
	 * A SEPARATE SLOW FROM CRIPPLE, MULTIPLIED WITH IT and not merged into it, because the design names them as two
	 * effects ("Cripple is the player's equivalent of Wither") and the project's rule since 2026-09-24 is that
	 * separate slows multiply. A player carrying both keeps 0.7 x 0.7 of a speed, not 0.4. Read in the same three
	 * places as Cripple's: the walking speed, the seconds between swings and the seconds between throws.
	 * DEFINED IN CataclysmEnemyCharacter.cpp, beside Cripple's.
	 */
	static float WitherMultiplierOn(const AActor* Carrier);

	/**
	 * The name the share of current health one tick of Void Splinter takes
	 * travels under, on the effect itself. Issue #915.
	 *
	 * A PLAIN NAME AND NOT A GAMEPLAY TAG, for the reason
	 * `StatedMagnitudeDataName` above gives.
	 */
	static const TCHAR* ShareOfCurrentHealthDataName;

	/** The name `FCataclysmHitDelivery::AilmentsItsSkillLays` travels under on a damage effect. */
	static const TCHAR* AilmentsItsSkillLaysDataName;

	/**
	 * The name `FCataclysmHitDelivery::EnemiesStruckTogether` travels under on
	 * the damage effect. Issue #1515.
	 *
	 * READ WHERE THE BLOW LANDS, by the defender's armour penetration lookup,
	 * which passes it into the attacker's conditions. ABSENT FOR A BLOW THAT
	 * CARRIES NO COUNT, and read back as -1, which refuses.
	 *
	 * A PLAIN NAME AND NOT A GAMEPLAY TAG, for the reason
	 * `StatedMagnitudeDataName` above gives.
	 */
	static const TCHAR* EnemiesStruckTogetherDataName;

	/**
	 * The name a damage over time effect is stamped under when its figure was priced from its applier's own stats,
	 * with any value above nought. Ruled 2026-10-23 (#2235). A plain name and no gameplay tag, as
	 * `ConvertedDamageDataName` is, so nothing has to be registered for it. Read by
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` on each tick. See
	 * `FCataclysmHitDelivery::bPricedFromItsAppliersStats`.
	 */
	static const TCHAR* PricedFromItsAppliersStatsDataName;

	/**
	 * Copy every debuff this actor carries onto each of these others.
	 *
	 * WHAT ASKS FOR IT. The Wand's Malefice, "copying every curse it already
	 * carries onto the two nearest enemies", and its Anathema, whose curse
	 * "passes to the nearest living enemy" when a damned enemy dies. Both are
	 * the Wand's designed verb, which `docs/DECISIONS.md` gives as inflicting.
	 *
	 * THE COPY LASTS THE EFFECT'S OWN DESIGNED DURATION, not whatever is left of
	 * the original. Neither row states a duration for the copy, and reading the
	 * remaining time off an active gameplay effect and handing it on would make
	 * a curse spread late worth almost nothing, which is not what either
	 * sentence describes.
	 *
	 * IT COPIES DEBUFFS AND NOT EVERY TAG. `UCataclysmDebuffs::TagsOnActor`
	 * answers only the tags under the debuff roots, so a burn, a stun or a buff
	 * the target happens to carry is not spread by this.
	 *
	 * @return how many effects were applied, summed over every recipient
	 */
	static int32 CopyDebuffsTo(AActor* Instigator, const AActor* From,
							   const TArray<AActor*>& To,
							   FName DamageType = NAME_None);

	/**
	 * The curses this actor carries: every tag it owns under `Status.Debuff.`, which names exactly the Debuffs sheet
	 * (issue #1145). EVERY ONE OF THEM IS A CURSE, ruled 2026-09-27 (`UCataclysmRisenImps`), Cripple included, which the
	 * coordinating session ruled again for Malefice's seek on 2026-12-09. A burn (`Keyword.DoT`) and a stun
	 * (`State.Stunned`) are not under that branch, so neither is a curse.
	 *
	 * THE ONE DEFINITION `CopyDebuffsTo` COPIES AND `CarriesACurse` ASKS, so Malefice's copy of curses and its seek of a
	 * cursed enemy (DEM-WND-H-6) cannot disagree about what a curse is. Empty for null and for an actor with no ability
	 * system.
	 */
	static FGameplayTagContainer CursesOn(const AActor* Carrier);

	/** Whether this actor carries any curse `CursesOn` names. Asked by Malefice's seek (DEM-WND-H-6). False for null. */
	static bool CarriesACurse(const AActor* Carrier);

	/**
	 * Take back every effect on this actor that grants the tag.
	 *
	 * THE OTHER HALF OF ApplyTagForDuration, AND THE FIRST THING THAT NEEDED
	 * ONE. Everything granted before this was granted for a stated duration and
	 * left to expire, which is right for a curse or a burn: the moment it ends
	 * is part of what it is. An AURA is not like that. The Succubus's Dominion
	 * is held on for as long as the creature lives, and the design's whole point
	 * is that killing it ends the buff AT ONCE -- "killing it first is the
	 * correct play". Waiting out a duration would make that false, and no
	 * duration short enough to hide it is long enough to survive between
	 * refreshes.
	 *
	 * IT REMOVES BY TAG RATHER THAN BY HANDLE, which is a deliberate
	 * simplification and has a consequence worth stating: two casters granting
	 * the same tag to one target share one effect, because these are all single
	 * stack, so either caster removing it removes it for both. The survivor's
	 * next refresh puts it back. Keeping handles per grantor would make that
	 * exact and is more machinery than the gap is worth. Issue #768 is where
	 * that would be revisited.
	 *
	 * @return how many effects were removed
	 */
	static int32 RemoveEffectsGranting(AActor* Target,
									   const FGameplayTag& EffectTag);

	/** Whether this actor currently carries the tag. */
	static bool HasTag(const AActor* Actor, const FGameplayTag& Tag);

	/** The Keyword.DoT.Burn tag, or an invalid tag if the vocabulary lacks it. */
	static FGameplayTag BurnTag();

	// --- Stun -----------------------------------------------------------------
	//
	// THE FIRST THING IN THE PROJECT THAT CAN HOLD A CHARACTER STILL. Section VI
	// of docs/Cataclysm_GDD_v2.md defines a stun as "the target cannot act at
	// all", separates it from a slow such as Cripple, and gives it three rules
	// against stun-locking. sim/cataclysm_sim/damage.py is the model those rules
	// are ported from and the names below follow it deliberately.
	//
	// The stun itself is a tag held for a duration, which is how every other
	// timed effect in this project works. What the tag stops is decided by the
	// things that read it: ACataclysmEnemyController refuses to act while it is
	// up and ACataclysmPlayerController refuses to move or activate a skill.

	/**
	 * How much of a target's maximum health one hit must take to stun it.
	 *
	 * The first anti-stun-lock rule, and the reason small hits cannot interrupt
	 * constantly. Measured against damage ACTUALLY DEALT rather than damage
	 * swung, so a hit that armour reduced to a scratch is a scratch.
	 * Mirrors STUN_DAMAGE_THRESHOLD in sim/cataclysm_sim/damage.py.
	 */
	static constexpr float StunDamageThresholdPercent = 10.0f;

	/**
	 * Seconds a target that has just been stunned cannot be stunned again for.
	 *
	 * The second anti-stun-lock rule. Mirrors STUN_IMMUNITY_SECONDS in
	 * sim/cataclysm_sim/damage.py, and it is the same five seconds the design
	 * reuses for displacement diminishing returns rather than a second number.
	 *
	 * NOTHING ENFORCED THIS BEFORE. damage.py says in terms that it resolves one
	 * hit with no clock and that the game enforces the window; the game had no
	 * stun at all, so this is the first implementation of it anywhere.
	 */
	static constexpr float StunImmunityWindowSeconds = 5.0f;

	/**
	 * Hold a target still for a duration, honouring the anti-stun-lock rules.
	 *
	 * THE THIRD RULE IS CHECKED, AND THIS COMMENT SAID IT COULD NOT BE. "A boss
	 * cannot be stunned at all" needed a boss, and none existed when this was
	 * written. Issue #395 added `ACataclysmEnemyCharacter::IsBoss`, and the
	 * implementation has refused to stun a boss ever since, under the heading
	 * "RULE THREE: A BOSS CANNOT BE STUNNED AT ALL". The comment was left behind
	 * and is corrected here.
	 *
	 * @param DamageDealt       the damage this hit actually did, after the
	 *                          defender's mitigation. Ignored when the stun is
	 *                          designed.
	 * @param bStunIsDesigned   true for a stun that is the point of the attack,
	 *                          such as the Brute's Stomp. A designed stun skips
	 *                          the damage threshold, because an attack built to
	 *                          stun should not fail to when it lands. It does
	 *                          NOT skip the immunity window.
	 * @return whether a stun was applied
	 */
	static bool ApplyStun(AActor* Instigator, AActor* Target,
						  float DurationSeconds, float DamageDealt,
						  bool bStunIsDesigned);

	/**
	 * What a crowd control effect is worth against this target, after its
	 * crowd control resistance.
	 *
	 * WHY IT EXISTS. Until 2026-09-05 the `CrowdControlResistance` attribute was
	 * read in exactly one place: it reduced the CHANCE that a blunt weapon
	 * caused an incidental stun. It did nothing about the four skills that stun
	 * by design, nothing about a slow, and nothing about a shove. So a stat on
	 * the character sheet -- granted by an affix on seven gear slots, by two
	 * class lines and by a helmet implicit -- was worth almost nothing.
	 *
	 * IT REDUCES HOW MUCH, NOT WHETHER. A stun's seconds, a knockdown's seconds
	 * and a shove's centimetres are all scaled by it. Diablo IV's impairment
	 * reduction stat works this way, shortening a crowd control effect rather
	 * than rolling against it, and reducing an amount is the only rule that can
	 * serve a DESIGNED stun, which has no chance to reduce.
	 *
	 * THE KNOCKDOWN ARRIVED ON 2026-09-17, issue #1815. The decision of
	 * 2026-09-05 named stuns and shoves, and a knockdown -- built four days
	 * before it -- was left reading nothing, so a creature at 100 was still
	 * floored for the whole length. Diablo IV's "Control Impaired Duration
	 * Reduction" shortens its Knockdown and its Stun alike.
	 *
	 * **AT 100 NOTHING LANDS, AND THIS IS THE ONE PLACE THIS GAME LETS A STAT
	 * REACH IMMUNITY.** Every other unconditional mitigation layer is capped
	 * short of it on purpose -- armour at 75%, resistance at 70%, flat damage
	 * reduction at 75% -- and `UCataclysmDamageCalculation::DamageReductionCap`
	 * states the rule outright: "No combination of these layers reaches
	 * immunity." **The project owner was shown that this contradicts it, with
	 * the figures a player can actually reach, and chose an uncapped stat anyway
	 * on 2026-09-05.** `docs/DECISIONS.md` records it, so the next person finds
	 * a decision rather than a contradiction. Diablo IV makes the other choice
	 * and keeps immunity as a separate mechanic.
	 *
	 * ASKED THROUGH THE STAT PIPELINE SINCE ISSUE #1515, not read off the
	 * gameplay attribute. A CONDITIONED row is never folded into an attribute,
	 * so while this read the attribute directly a row granting resistance "while
	 * an enemy is within 4 metres" reached nothing at all and would have
	 * reported the base for ever. The same defect was fixed for evasion in pull
	 * request #1784 and for the regeneration rates in issue #1038, and the repair
	 * is the same: ask `StatForSkill`, passing the attribute as the fallback so a
	 * character the pipeline knows nothing about -- every creature, and a player
	 * before its first refresh -- answers exactly what it answered before.
	 *
	 * ASKED AFRESH AT THE MOMENT THE EFFECT LANDS, which is what lets the
	 * condition be one that changes. No caller keeps the answer: `ApplyStun` and
	 * `ApplyKnockdown` ask as the hold is applied, and the shared displacement
	 * body asks as the shove is resolved. A stat asked once and cached could not
	 * carry "while an enemy is within 4 metres", because the condition turning
	 * true later would never arrive.
	 *
	 * **BELOW ZERO IT LENGTHENS, TO AT MOST TWICE.** Issue #1951. "CC effects
	 * applied to you last 40%-70% longer" is written as -40 to -70, and -40 is
	 * 1.4 times the amount: the shape of Path of Exile's "increased Stun
	 * Duration on you". Until #1951 the stat was floored at zero, so that row did
	 * nothing. It is floored at `MostCrowdControlLengthening` instead, which
	 * mirrors the immunity end and keeps a drawback worn on every slot from
	 * reaching fourteen times. Ruled 2026-09-24 under the owner's delegation.
	 *
	 * CALLERS DO NOT TAKE THIS AS IT IS: a stun, a knockdown, a pin (since
	 * 2026-12-18), a fear, a silence and a taunt ask
	 * `HeldSecondsAfterCrowdControlResistance`, and a shove asks
	 * `ShoveAfterCrowdControlResistance`. Each puts its own bound on the
	 * lengthening.
	 *
	 * @param Amount  seconds, or centimetres, or whatever the effect is measured
	 *                in. Zero or less answers zero
	 * @return what is left, or zero when the target resists it entirely, or up
	 *         to twice the amount when the stat is below zero. A target with
	 *         no such attribute gets the amount back unchanged, which is every
	 *         creature nothing has given one to
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Effects")
	static float AfterCrowdControlResistance(const AActor* Target, float Amount);

	/**
	 * The lowest crowd control resistance counts as, so crowd control lasts at
	 * most twice as long. Issue #1951. It mirrors immunity at 100: the stat
	 * spans twice the amount at -100 to none at +100.
	 */
	static constexpr float MostCrowdControlLengthening = -100.0f;

	/**
	 * A hold's seconds (a stun's, a knockdown's, a pin's, a fear's, a silence's
	 * or a taunt's) after the target's crowd control
	 * resistance, which may lengthen them, but never past
	 * `UCataclysmDamageCalculation::LongestStunSeconds`. Issue #1951.
	 *
	 * THE ANTI-STUN-LOCK BOUND HOLDS AFTER LENGTHENING. That bound is 3 seconds
	 * so that no hold reaches the 5 second window a stunned target cannot be
	 * stunned again in. A lengthened hold at the window's length would let the
	 * next stun land as the window closed. So a lengthened hold stops at 3
	 * seconds, and **a hold already at 3 seconds is not lengthened at all**. A
	 * hold is never shortened by this bound: one stated longer than it, which
	 * none is, keeps its own length. Ruled 2026-09-24.
	 */
	static float HeldSecondsAfterCrowdControlResistance(const AActor* Target,
													float Seconds);

	/**
	 * A shove's distance after the target's crowd control resistance, which may
	 * shorten it and never lengthens it. Issue #1951.
	 *
	 * "CC EFFECTS ... LAST LONGER" DOES NOT DESCRIBE A DISTANCE. A knockback's
	 * distance does not last, so a negative resistance leaves a shove at its own
	 * distance rather than throwing the target further. Ruled 2026-09-24.
	 */
	static float ShoveAfterCrowdControlResistance(const AActor* Target,
												 float Distance);

	/**
	 * The stat name a crowd control resistance row is written against.
	 *
	 * ONE SPELLING, BECAUSE TWO WOULD FAIL SILENTLY. This name has to match the
	 * key in `UCataclysmPlayerClassStats::StatToAttribute` and the `Stat` column
	 * of the data rows; a character that disagreed by one character would grant
	 * the row and never read it, with nothing anywhere saying so.
	 * `Cataclysm.Unstoppable.TheStatNameIsTheOneTheMapKnows` asserts the match.
	 */
	static const TCHAR* CrowdControlResistanceStat;

	/**
	 * A flag above zero meaning a knockback does not move the character.
	 * Issue #1755, for Set Stance's "At 4 points: you cannot be knocked back
	 * while an enemy is within 4 metres."
	 *
	 * KNOCKBACK ONLY, NOT A PULL, A DRAG OR A LAUNCH. Ruled 2026-09-25 under the
	 * owner's delegation: the sentence names knockback, and Unstoppable's wider
	 * sentence covers the rest through `immune_to_crowd_control`. So it is read
	 * in `ApplyKnockback` and not in the displacement body the four share.
	 *
	 * ASKED THROUGH `StatForSkill`, NOT READ OFF AN ATTRIBUTE, because the row
	 * that grants it carries a condition, and a conditioned row reaches only a
	 * stat whose consumer asks the pipeline.
	 */
	static const TCHAR* KnockbackSuppressedStat;

	/** Whether this actor is stunned right now and may not act. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Effects")
	static bool IsStunned(const AActor* Actor);

	/**
	 * Shove a target directly away from whatever hit it.
	 *
	 * THE ONE DEFINITION OF DISPLACEMENT, and it is here rather than on the skill
	 * template because both directions need it. The template's own knockback rider
	 * calls this, and so do the enemy abilities that shove the player, which are
	 * not skill templates at all -- an enemy attack is C++ on the creature.
	 * Issue #625. Before that this body lived inside
	 * `UCataclysmSkillTemplate::ApplyKnockbackTo` and only a player skill could
	 * reach it.
	 *
	 * THE DIRECTION IS AWAY FROM THE INSTIGATOR, ALONG THE GROUND, and a target
	 * standing exactly on its instigator is not moved at all: there is no
	 * direction to push in and picking one would shove somebody somewhere they
	 * could not have predicted.
	 *
	 * HALVED FOR EACH DISPLACEMENT THE TARGET HAS ALREADY TAKEN inside the five
	 * second window, which is `TakeNextDisplacementShare` on the target's ability
	 * system component. That rule was written for "a target" rather than "an
	 * enemy" precisely so it would hold with the player as the target, and this
	 * is where that symmetry becomes real.
	 *
	 * A DISPLACEMENT RATHER THAN AN IMPULSE, because most of what this hits has no
	 * physics body and a knockback that silently did nothing would look exactly
	 * like a knockback. Swept, so a shove into a wall stops at the wall.
	 *
	 * @param DistanceCm  how far to shove before the halving rule is applied.
	 *                    Zero or less does nothing.
	 * @param bOutStoppedShort  when given, set true when something solid stopped
	 *                    the shove before the distance it was asked to cover --
	 *                    the War Fist's Haymaker's wall (issue #2972). False
	 *                    when it was refused, resisted to nothing or ran its
	 *                    whole way, and always for a target nothing can move.
	 *                    See `StoppedShortToleranceCm`.
	 * @return whether the target was moved
	 */
	static bool ApplyKnockback(AActor* Instigator, AActor* Target,
							   float DistanceCm, bool* bOutStoppedShort = nullptr);

	/**
	 * How far short of the distance asked a swept shove may stop, along the floor, and still be said to have run its
	 * whole way: one centimetre. Issue #2972, the War Fist's Haymaker. A sweep stops short only on a blocking hit, so
	 * anything past floating-point noise is something solid; a centimetre is far above that noise and far below any
	 * gap a wall would leave.
	 */
	static constexpr float StoppedShortToleranceCm = 1.0f;

	/**
	 * Shove `Target` along `Direction` rather than straight away from the
	 * instigator. Issue #1515, Shoulder Through's "pushes it aside". The same
	 * displacement as `ApplyKnockback` -- immunity, crowd control resistance and
	 * the halving rule all apply -- and a push that landed staggers the same
	 * way. Ruled 2026-09-25: the push is displacement.
	 *
	 * @param Direction   along the ground; its height and length are ignored
	 * @param DistanceCm  how far to shove before the halving rule. Zero or less
	 *                    does nothing.
	 * @return whether the target was moved
	 */
	static bool ApplyPushAside(AActor* Instigator, AActor* Target,
							   const FVector& Direction, float DistanceCm);

	// --- Stagger ----------------------------------------------------------
	//
	// WHAT A STAGGER IS HERE, answered by the project owner on 2026-09-11: "A
	// knockback, pull or knockdown also leaves the target Staggered for 1
	// second." Asked whether a staggered target can still act, the owner
	// answered yes. So it is not a hard stop, it takes none of the
	// anti-stun-lock rules, and it needs none of its own: it is a state that
	// other effects read.
	//
	// ELEVEN ENCHANTMENTS ASK FOR IT, nine benefits and two drawbacks, which
	// apply it, lengthen it, check for it or restrict it. None of them is
	// written yet. This is the state they will read.

	/**
	 * How long a landed knockback, pull or knockdown leaves a target staggered.
	 *
	 * ONE SECOND IS THE OWNER'S NUMBER, given in the answer above. The genre
	 * states no duration for a stagger: Diablo IV fills a boss's stagger bar
	 * from crowd control and then leaves it helpless, and Path of Exile 2's
	 * Heavy Stun is a helpless state lasting several seconds. Neither is this,
	 * because neither lets the target act.
	 */
	static constexpr float StaggerSeconds = 1.0f;

	/**
	 * What `stagger_duration` reads as unchanged. Issue #45.
	 *
	 * A PERCENTAGE OF NORMAL, 100 MEANING NO CHANGE, which is the shape
	 * `dot_damage`, `dot_frequency`, `dot_duration` and `area_of_effect` all
	 * have, and the same constant `UCataclysmDebuffs::NormalDuration` uses for
	 * the target's end of this duration.
	 */
	static constexpr float NormalStaggerDuration = 100.0f;

	/** How long a stagger THIS character applies lasts, as a percentage. #45. */
	static const TCHAR* StaggerDurationStat;

	/**
	 * How much longer every debuff THIS character places on an enemy lasts.
	 * Issue #1833, ruled 2026-09-30 under the owner's delegation: "Debuff
	 * effects you apply last 30%-60% longer" and Chronomancer's Time-Lock's
	 * "All debuffs you apply to enemies now last 50% longer". Asked in
	 * `SecondsLaidOn` when the target is hostile to the instigator, and summed
	 * with `dot_duration`'s increases in `DamageOverTimeNumbers` and
	 * `ApplyShareOfHealthOverTime`. No gameplay attribute; it is in
	 * `StatsWithNoAttribute()`.
	 */
	static const TCHAR* DebuffDurationStat;

	/** One plus the source's increases to `debuff_duration`, floored at nought. */
	static float DebuffDurationMultiplierOf(const UAbilitySystemComponent* Source);

	/**
	 * How long an effect of `Seconds` lasts on `Target` when `Instigator` lays it: lengthened by the instigator's
	 * `debuff_duration` if the target is its enemy, then by what the target's own rows do to `EffectTag`
	 * (`UCataclysmDebuffs::DurationOn`).
	 *
	 * THE ONE ANSWER FOR EVERY EFFECT THAT IS NOT DAMAGE OVER TIME, first laid or refreshed. Until 2026-12-21 only
	 * `ApplyTagForDuration` asked `debuff_duration`, so a debuff that lowers a figure -- Weaken, Shred, Withered Touch,
	 * Abyssal Aura, Battle Cry -- and a pin that raises the damage taken were never lengthened by it.
	 */
	static float SecondsLaidOn(AActor* Instigator, AActor* Target, const FGameplayTag& EffectTag, float Seconds);

	/**
	 * Percentage points off the health above which this character cannot
	 * stagger. Issue #45. A REDUCTION, so zero refuses nothing.
	 */
	static const TCHAR* StaggerHealthCeilingStat;

	/**
	 * `stagger_root_seconds`: "Enemies you stagger are also briefly rooted for 0.5-1.5 seconds". Ruled 2026-10-07.
	 * Seconds, flat, nought for no root. No gameplay attribute: read by `ApplyStagger` from the staggering
	 * character once the stagger has landed.
	 *
	 * ROOTED IS A PIN. `ApplyPin` with no damage taken increase: the enemy cannot walk and can still turn and
	 * attack. Refused for a target whose crowd control resistance is 100 or more and for one a running skill makes
	 * immune to `Pin` or to `CrowdControl`. Only on an enemy of the staggering character.
	 */
	static const TCHAR* StaggerRootSecondsStat;

	/**
	 * `crowd_control_health_ceiling_reduction`: percentage points off the
	 * health above which this character cannot apply crowd control to an
	 * enemy. Ruled 2026-10-07 under the owner's delegation, for "You cannot
	 * apply CC effects to enemies above 50% HP", which is a `flat` line of 50.
	 *
	 * A REDUCTION OF THE CEILING, the shape `StaggerHealthCeilingStat` and
	 * `healing_ceiling_reduction` have, and for their reason. The ceiling is
	 * 100 less the stat. At nought the ceiling is 100, nothing is above 100
	 * per cent, and a character with no such row applies what it always
	 * applied. A stat holding the ceiling itself would need nought to mean
	 * "no ceiling", and two worn copies would add in the flat bucket to 100
	 * and remove the drawback. As a reduction two copies add to 100, the
	 * ceiling is nought, and no living enemy can be controlled at all.
	 *
	 * NO GAMEPLAY ATTRIBUTE AND NO BASE. It is in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()` and is asked by
	 * `CrowdControlRefusedByHealthCeiling` below, with no tags.
	 */
	static const TCHAR* CrowdControlHealthCeilingStat;

	/**
	 * Whether `Instigator` may not apply crowd control to `Target` because the
	 * target's health is above the instigator's ceiling.
	 *
	 * WHAT COUNTS AS CROWD CONTROL HERE IS WHAT THE IMMUNITY COVERED IN CODE
	 * WHEN IT WAS RULED, 2026-10-07: the effects that asked
	 * `UCataclysmSkillTemplate::IsImmuneTo` then, which a row writing
	 * `Immune=CrowdControl` answers for. There are four questions and seven
	 * functions: `ApplyStun` ("Stun"), `ApplyKnockdown` ("Knockdown"),
	 * `UCataclysmFear::ApplyFear` ("Fear"), and the displacement body
	 * ("Displacement") that `ApplyKnockback`, `ApplyPushAside`, `ApplyPull`
	 * and `ApplyLaunch` all move a target through. Each asks this before any
	 * of its other rules. A silence and a taunt ask it too, ruled 2026-10-17.
	 *
	 * A STAGGER, A PIN AND MADNESS DO NOT ASK IT, AND A SLOW ASKS IT ELSEWHERE.
	 * A pin asks the immunity since 2026-12-18 and Madness since 2026-12-21, and
	 * neither was given this ceiling. Slow is asked since 2026-11-25 (the
	 * coordinating session's ruling that an actor immune to Slow ignores every
	 * movement reduction) by the code that works out a walking speed --
	 * `ACataclysmPlayerCharacter::RefreshMovementSpeed` and
	 * `ACataclysmEnemyCharacter::WalkSpeedMultiplierWithSlows` -- and not by
	 * a function applying an effect, so this ceiling does not reach it. The
	 * ruling follows the code. `ApplyStagger` keeps its own
	 * ceiling, `StaggerHealthCeilingStat`. A stagger that follows a shove or
	 * a knockdown is reached only when that landed, so it passes both
	 * ceilings: the target's health is at or below 100 less the larger of
	 * the two reductions.
	 *
	 * THE STAT IS THE INSTIGATOR'S OWN, read off the actor that was handed
	 * in, as `ApplyStagger` reads its ceiling. A minion asks its own stats,
	 * so a summoner's drawback does not stop a minion. A creature controlling
	 * the player asks the creature's stats, so the player's drawback does not
	 * shield the player.
	 *
	 * ONLY AGAINST AN ENEMY. The sentence says "enemies", and
	 * `UCataclysmTargeting::IsHostileTo` is what answers, as it does for
	 * `DebuffDurationStat`. It answers no for the instigator itself, so a
	 * drawback that stuns its own wearer is not refused.
	 *
	 * ABOVE, NOT AT. A target at exactly the ceiling can be controlled.
	 * HEALTH IS READ WHEN THE EFFECT IS APPLIED, which for a skill is after
	 * its blow has landed: a blow that takes a target from above the ceiling
	 * to below it controls that target.
	 *
	 * A TARGET WHOSE HEALTH CANNOT BE READ IS NOT REFUSED, for the reason
	 * `ApplyStagger` gives: refusing on an unknown would make the row
	 * stronger than it says.
	 *
	 * AND A HIT THAT THE MAW TURNED ASIDE LAYS NOTHING, whatever the ceiling
	 * (`UCataclysmMawPrey::TurnedAHitOf`, 2026-12-22).
	 *
	 * @return true when the application must be refused. Every caller then
	 *         answers false, before it shortens, moves, tags or notes
	 *         anything, so a refused application raises no `crowd_control`
	 *         event on the instigator and spends none of the target's
	 *         displacement window
	 */
	static bool CrowdControlRefusedByHealthCeiling(const AActor* Instigator,
												   const AActor* Target);

	/**
	 * Seconds a skill this character lands knocks its target down for. #45.
	 *
	 * NO KEYWORD IN THE NAME. The row that grants it scopes itself with
	 * `RequiredTags=Keyword.Charge`, and those tags are what the stat pipeline
	 * actually matches on. A keyword here as well would say it twice and leave
	 * the two free to disagree, with only the tags deciding.
	 */
	static const TCHAR* KnockdownSecondsStat;

	/**
	 * Leave a target staggered for a second.
	 *
	 * IT DOES NOT STOP THE TARGET ACTING. That is the owner's answer of
	 * 2026-09-11 and what separates it from a stun and from a knockdown.
	 * Nothing reads this tag to refuse an action, and nothing should without
	 * another answer.
	 *
	 * CALLED WHERE A DISPLACEMENT LANDS, by `ApplyKnockback`, `ApplyPull` and
	 * `ApplyKnockdown`. A shove an immunity refused, or one that crowd control
	 * resistance took to nothing, leaves no stagger, because those answer false
	 * and never reach this.
	 *
	 * A LAUNCH DOES NOT STAGGER. The owner named three verbs and a launch is
	 * not one of them, so it is left out rather than read in. `docs/DECISIONS.md`
	 * records that as a judgement, with what it would take to change it.
	 *
	 * @param Seconds  how long, defaulting to `StaggerSeconds`. The target's own
	 *                 debuff duration stat still applies, as it does to every
	 *                 timed effect in this file.
	 * @return whether the target was left staggered
	 */
	static bool ApplyStagger(AActor* Instigator, AActor* Target,
							 float Seconds = StaggerSeconds);

	// --- Forced movement --------------------------------------------------
	//
	// THE FIVE VERBS `ForcedMovement` MAY NAME: Knockdown, Launch, Pull, Drag
	// and Pin. `Knockback` is deliberately not one of them and is the function
	// above; the header on `FCataclysmSkillShapeParams::ForcedMovement` says so.
	// Nine skill rows across the Spear, the Warhammer and the Whip state one or
	// more of these and until now nothing read the key at all.
	//
	// TWO OF THE FIVE ARE HOLDS AND THREE ARE DISPLACEMENTS, and section VI of
	// `docs/Cataclysm_GDD_v2.md` treats those two groups completely differently.
	// A hold is checked against the anti-stun-lock rules; a displacement is not,
	// and is limited instead by halving its distance on repeat.
	//
	//   Knockdown  a hard stop. Covered by all three anti-stun-lock rules
	//   Pin        movement only. Covered by none of them -- see `ApplyPin`
	//   Pull       displacement toward whatever applied it
	//   Drag       the same displacement, applied after the caster has moved
	//   Launch     displacement straight up

	/**
	 * Put a target on the floor for a duration, honouring the anti-stun-lock
	 * rules in full.
	 *
	 * A HARD STOP, AND THE DESIGN SAYS SO IN TERMS. Section VI of
	 * `docs/Cataclysm_GDD_v2.md` lists Knockdown beside Stun in its table of
	 * what the rule covers -- "the target cannot act at all; it is simply on the
	 * floor while it happens" -- and then spends a paragraph on why: a knockdown
	 * runs 2 to 3 seconds where every stun runs 0.75 to 1.5, so leaving it
	 * outside the rule would make the longest hold in the game the one nothing
	 * limits.
	 *
	 * IT SHARES ONE IMMUNITY WINDOW WITH THE STUN RATHER THAN HAVING ITS OWN,
	 * which is the design's own wording: "The two share one window rather than
	 * one each, because two 3-second holds taken in turn is exactly the failure
	 * the window exists to stop." So this reads and writes `State.StunImmune`,
	 * and a target just stunned cannot be knocked down either.
	 *
	 * THE SAME ONE EXEMPTION AS A STUN. A skill whose stated effect is to knock
	 * down skips the damage threshold and skips neither the window nor boss
	 * immunity. Every row that states `ForcedMovement=Knockdown` means to, so
	 * `bKnockdownIsDesigned` is true for all three of them.
	 *
	 * AND THE TARGET'S CROWD CONTROL RESISTANCE SHORTENS IT, AS IT DOES A STUN,
	 * before any of those rules are asked; at 100 nothing lands. Since
	 * 2026-09-17, issue #1815. See `AfterCrowdControlResistance`.
	 *
	 * @param DamageDealt  what this hit actually did, after mitigation. Ignored
	 *                     when the knockdown is designed.
	 * @return whether the target was knocked down
	 */
	static bool ApplyKnockdown(AActor* Instigator, AActor* Target,
							   float DurationSeconds, float DamageDealt,
							   bool bKnockdownIsDesigned);

	/**
	 * Keep a knocked down `Target` on the floor `Seconds` longer, once each time it is knocked down: Molten Crush's skill
	 * enchantment (`UCataclysmStrikeSkill::StrikeKeepsDownLongerSecondsStat`, DEM-HAM-H-5, 2026-12-21).
	 *
	 * WHAT SHORTENS A KNOCKDOWN SHORTENS THIS: the target's crowd control resistance, and a row of the instigator's that
	 * refuses to hold a target above a share of its health; and what lengthens one, the instigator's debuff duration and the
	 * target's own, lengthens it. The running effect is moved, not laid anew, so nothing waiting for it to end sees it end.
	 *
	 * AND THE IMMUNITY LASTS AS MUCH LONGER, a judgement of the building session: the 5 seconds run from the start of a hold
	 * and leave the target the rest of them to act, which the design document names as what the longest stun is capped for.
	 * Without this, a 3 second knockdown kept down 2 more would leave none, and the next could follow at once.
	 *
	 * ONCE EACH KNOCKDOWN, by whichever strike comes first and whether or not anything was added: the knockdown is noted on
	 * the target (`UCataclysmAbilitySystemComponent::KnockdownKeptLonger`), and one laid later is another.
	 *
	 * @return whether it stays down longer. False for one that is standing, or already kept longer, or fully resistant.
	 */
	static bool KeepKnockedDownLonger(AActor* Instigator, AActor* Target, float Seconds);

	/** Whether this actor is on the floor by a knockdown `KeepKnockedDownLonger` has not been asked to lengthen yet. */
	static bool IsKnockedDownAndNotKeptLonger(const AActor* Actor);

	/**
	 * Hold a target where it stands for a duration, and optionally make it take
	 * more damage while held.
	 *
	 * NOT A HARD STOP, AND THEREFORE NOT COVERED BY THE ANTI-STUN-LOCK RULES.
	 * This is the one judgement in forced movement that the design document does
	 * not settle outright, so the reasoning is written here rather than assumed.
	 * Section VI states the test -- an effect is covered "when it completely
	 * stops the target operating any part of its character" -- and then applies
	 * it to Disarm, which is not covered because "movement and any skill that
	 * does not need the weapon still work". A pin is that sentence with the two
	 * halves swapped: attacks, turning and any skill that does not need movement
	 * still work. So it takes no damage threshold, no immunity window and no
	 * boss exemption, exactly as a slow does not.
	 *
	 * IT IS RECORDED AS A DECISION RATHER THAN A DERIVATION, because the covered
	 * table in section VI lists seven effects and pinning is not one of them:
	 * the Spear kit that introduced `ForcedMovement=Pin` was added on 2026-09-01
	 * and no entry was written for it. Issue #1149 puts the question to the
	 * project owner. The consequence if it is wrong is that Thicket holds a boss
	 * still for 6 seconds; the boss can still fight back throughout.
	 *
	 * WHAT THE TAG STOPS IS DECIDED BY WHAT READS IT, the same way a stun works.
	 * `ACataclysmEnemyController` stops ordering a pinned creature to walk and
	 * lets it keep attacking, and `ACataclysmPlayerController` refuses movement
	 * input and allows skills.
	 *
	 * REFUSED BY A TARGET IMMUNE TO A PIN, OR WHOSE CROWD CONTROL RESISTANCE
	 * TAKES THE HOLD TO NOTHING, whatever applies it: a skill's own pin (Impale,
	 * Nail Down), the Device wire, the Thicket, the root after a stagger and a
	 * summon rising at an enemy all come through here. Ruled by the coordinating
	 * session on 2026-12-18 for consistency, so a player does not find by testing
	 * that Unyielding stops some pins and not others. Immunity is
	 * `UCataclysmSkillTemplate::IsImmuneTo(Target, "Pin")`, which
	 * `immune_to_crowd_control` answers for every effect; either refusal
	 * is noted as a refused crowd control, as a stun's is. A resistance below a
	 * hundred shortens the pin, through `HeldSecondsAfterCrowdControlResistance`,
	 * as it shortens a stun, a knockdown, a fear, a silence and a taunt: 50 holds
	 * a 4 second pin for 2.
	 *
	 * A SECOND PIN ON A TARGET ALREADY PINNED AT LEAST AS STRONGLY leaves that
	 * pin's increase standing and only refreshes how long it runs, never
	 * shortening it. The project owner ruled on 2026-09-09 that the strongest
	 * application of a lasting effect wins. Issue #1503.
	 *
	 * @param DamageTakenIncrease  percentage points added to the target's Damage
	 *                             Taken stat for as long as the pin lasts, or
	 *                             zero for none. The Spear's Impale states 30:
	 *                             "while a target is pinned it takes 30% more
	 *                             damage from every source". It rides on the
	 *                             same gameplay effect as the tag, so it is
	 *                             taken back when the pin ends and cannot be
	 *                             left behind by any path.
	 * @return whether the target was pinned
	 */
	static bool ApplyPin(AActor* Instigator, AActor* Target,
						 float DurationSeconds,
						 float DamageTakenIncrease = 0.0f);

	/**
	 * Take a pin off a target early.
	 *
	 * WHAT ASKS FOR IT. The Spear's Skewer: "the whole line is held together for
	 * 4 seconds. Killing any one of them frees the rest." `UCataclysmPinnedLine`
	 * is what remembers which creatures are in one line and calls this on the
	 * survivors.
	 *
	 * THE DAMAGE TAKEN INCREASE GOES WITH IT, because the two ride on one
	 * gameplay effect and this removes the effect rather than the tag.
	 *
	 * @return whether a pin was actually removed
	 */
	static bool ReleasePin(AActor* Target);

	/**
	 * Haul a target toward whatever applied it.
	 *
	 * THE SAME DISPLACEMENT AS A KNOCKBACK, POINTED THE OTHER WAY, and it goes
	 * through the same halving rule for the reason the design gives: a pull is
	 * a displacement, section VI does not cover displacement with the
	 * anti-stun-lock rules, and what limits it instead is that each one inside
	 * the five second window moves the target half as far as the one before.
	 *
	 * ZERO DISTANCE MEANS ALL THE WAY, WHICH IS WHAT THE TWO ROWS ASK FOR AND
	 * WHAT NEITHER OF THEM STATES. The Whip's The Gathering hauls enemies "into
	 * a burning heap at your feet" and its Reel dumps them "at your feet", and
	 * neither writes `ForcedMovementDistance`. A stated distance is honoured and
	 * moves the target that far toward the instigator instead. The halving still
	 * applies to both, so a second haul inside the window brings a target half
	 * the remaining way rather than all of it.
	 *
	 * A TARGET STANDING ON ITS INSTIGATOR IS NOT MOVED, for the reason a
	 * knockback does not move one: there is no direction, and it is already
	 * where a pull would put it.
	 *
	 * @param DistanceCm  how far to haul before the halving rule, or zero or
	 *                    less for the whole distance to the instigator
	 * @return whether the target was moved
	 */
	static bool ApplyPull(AActor* Instigator, AActor* Target,
						  float DistanceCm);

	/**
	 * Throw a target straight up.
	 *
	 * THE WARHAMMER'S UPTHRUST IS THE ONLY ROW THAT STATES IT: "anything
	 * standing where it rises is thrown into the air and set alight."
	 *
	 * A DISPLACEMENT AND NOT A HOLD. The row states no
	 * `ForcedMovementDuration`, and nothing about being in the air stops a
	 * character acting, so this takes no anti-stun-lock rule. It is halved on
	 * repeat like every other displacement.
	 *
	 * SWEPT, so a launch under a low ceiling stops at the ceiling rather than
	 * putting the target inside it. That is the same reason `ApplyKnockback`
	 * sweeps.
	 *
	 * WHAT BRINGS IT BACK DOWN IS GRAVITY AND NOTHING HERE. A character with a
	 * movement component falls; a bare actor with none stays where it was put,
	 * which is what the test harness sees and is why a test measures the rise
	 * rather than the fall.
	 *
	 * @param DistanceCm  how far up, before the halving rule. Zero or less does
	 *                    nothing, so a row that states no distance launches
	 *                    nobody rather than guessing a height.
	 * @return whether the target was moved
	 */
	static bool ApplyLaunch(AActor* Instigator, AActor* Target,
							float DistanceCm);

	/** Whether this actor is pinned right now and may not move. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Effects")
	static bool IsPinned(const AActor* Actor);

	/**
	 * `cannot_walk`, a flag: above nought, the character's own steps are
	 * refused. Ruled 2026-10-08 under the owner's delegation, for "You cannot
	 * move while channeling any skill", whose row is a `flat` line of 1 under
	 * the condition `while_channelling`.
	 *
	 * A FLAG AND NOT A SPEED. The sentence could have been a walking speed taken
	 * to nothing, and `ACataclysmPlayerCharacter::ApplyMovementSpeed` refuses a
	 * speed of nought for its own written reason: a speed of zero is a
	 * character who cannot move with nothing on screen to say why. So no speed
	 * is moved, and the step is refused where a pin's and a held swing's are, in
	 * `ACataclysmPlayerController::PawnCannotWalk`.
	 *
	 * IT STOPS THE CHARACTER'S OWN WALKING AND NOTHING ELSE. A knockback, a pull
	 * and every other forced movement read neither this nor a pin. A movement
	 * SKILL is refused by a second row, on `UCataclysmSkillSlots::LockedStat`.
	 *
	 * NO GAMEPLAY ATTRIBUTE AND NO BASE. It is in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()` and is asked by
	 * `CannotWalkByARow` below, with no tags.
	 */
	static const TCHAR* CannotWalkStat;

	/**
	 * Whether a row this character carries forbids it to walk right now:
	 * `CannotWalkStat` above nought, asked with no tags and the character's
	 * state at this moment, so a row under a condition answers for now. Ruled
	 * 2026-10-08.
	 *
	 * NO TAGS, because walking is not a skill: a row scoped to a skill's tags
	 * would never apply, and none should. False for an actor with no ability
	 * system of this project's, and for a character with no such row, which is
	 * every character today.
	 *
	 * A FUNCTION OF THE ACTOR, as `IsPinned` above is, so that the one question
	 * the player controller asks can be asked without a player controller.
	 */
	static bool CannotWalkByARow(const AActor* Actor);

	/**
	 * `suffering_aura_mana_drain_immunity`, a flag: above nought, the dungeon
	 * rule Suffering Aura takes no mana from the character that holds it. Ruled
	 * 2026-10-09 under the owner's delegation, for the first half of "Mana
	 * Weaver (6-Piece Bonus): You gain an aura that makes you and nearby allies
	 * immune to all mana-draining effects", whose row is to be a `flat` line
	 * of 1.
	 *
	 * ONE RULE'S DRAIN AND NOTHING ELSE. The sentence says "all mana-draining
	 * effects"; by ruling the flag stops the mana loss of Suffering Aura only.
	 * A skill's cost and every other loss of mana are paid as
	 * before, and none of them reads this. The health that rule takes is not
	 * stopped either: the sentence says mana.
	 *
	 * THE HOLDER'S ONLY. The rule takes mana from the player's character and
	 * from nobody else, so there is no ally whose mana it could spare.
	 *
	 * NO GAMEPLAY ATTRIBUTE AND NO BASE. It is in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()` and is asked by
	 * `ImmuneToSufferingAuraManaDrainByARow` below, with no tags.
	 */
	static const TCHAR* SufferingAuraManaDrainImmunityStat;

	/**
	 * Whether a row this character carries stops the dungeon rule Suffering Aura
	 * taking its mana right now: `SufferingAuraManaDrainImmunityStat` above
	 * nought, asked with no tags and the character's state at this moment.
	 * Ruled 2026-10-09.
	 *
	 * ONE CALLER IN PLAY: `ACataclysmDungeonGameMode::StepSufferingAura`, in the
	 * condition on its mana loss. NO TAGS, because the drain is not a skill.
	 * False for an actor with no ability system of this project's, and for a
	 * character with no such row, which is every character until the row is
	 * authored.
	 *
	 * A FUNCTION OF THE ACTOR, as `CannotWalkByARow` above is, so that the
	 * question can be asked without a dungeon game mode.
	 */
	static bool ImmuneToSufferingAuraManaDrainByARow(const AActor* Actor);

	/** The tag a character carries while nothing can hit it. */
	static FGameplayTag UntargetableTag();

	/**
	 * Make this actor impossible to hit for a while.
	 *
	 * ONE ROW STATES IT: the Dagger's Everywhere at Once, "for 4 seconds you are
	 * nowhere long enough to be hit ... nothing can touch you between arrivals".
	 * Its `Untargetable=1` is what asks.
	 *
	 * IT REFUSES THE HIT RATHER THAN HIDING THE CHARACTER, and that is the
	 * narrower of the two readings on purpose. "Nothing can touch you" is a
	 * statement about what lands, so `ApplyHit` refuses a blow against a carrier
	 * and every source of damage in the game goes through that one function.
	 * Making enemies fail to FIND the character instead would mean changing what
	 * the enemy brain searches, and a creature that forgot its target for four
	 * seconds would still be wandering off after the skill ended.
	 *
	 * IT IS NOT A HARD STOP AND DOES NOT JOIN `CannotAct`. The character keeps
	 * acting throughout -- the whole skill is a string of blows -- so this is the
	 * opposite of a stun rather than a relative of it.
	 *
	 * DAMAGE OVER TIME ALREADY ON THE CHARACTER KEEPS TICKING, because a burn is
	 * applied once and then deals its damage through the attribute set rather
	 * than through `ApplyHit`. "Nothing can touch you" is about being reached,
	 * and a fire already burning has reached you.
	 *
	 * @return whether the tag was applied
	 */
	static bool ApplyUntargetable(AActor* Instigator, AActor* Target,
								  float DurationSeconds);

	/**
	 * Whether this actor cannot be hit right now: it carries the tag above, or it is nobody's target
	 * (`UCataclysmTargeting::IsNeverATarget`, Demonic Guide's guide, issue #2860).
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Effects")
	static bool IsUntargetable(const AActor* Actor);

	/** Whether this actor is on the floor right now and may not act. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Effects")
	static bool IsKnockedDown(const AActor* Actor);

	/**
	 * Whether this actor is under a hard stop and may not act at all.
	 *
	 * ONE QUESTION RATHER THAN TWO, AND THAT IS THE POINT. Section VI of the
	 * design document puts Stun and Knockdown in one row of its table -- both
	 * "completely stop the target operating any part of its character" -- and
	 * everything that has to refuse to drive a character wants that row and not
	 * either half of it. Three places ask: the enemy brain, the player
	 * controller and the basic attack. Asking `IsStunned` alone at any of them
	 * would let a knocked-down creature keep fighting from the floor.
	 *
	 * A PIN IS DELIBERATELY NOT INCLUDED. It stops movement and nothing else;
	 * see `ApplyPin`.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Effects")
	static bool CannotAct(const AActor* Actor);

	/**
	 * How wide the cone behind a creature is, in degrees, for a blow to count
	 * as landed from behind.
	 *
	 * NINETY, MEASURED SYMMETRICALLY ABOUT THE CREATURE'S BACK, so an attacker
	 * must be within 45 degrees of directly behind it. That is the rear quadrant
	 * Final Fantasy XIV uses, which divides a creature's hitbox into a front, two
	 * flanks and a rear off its facing.
	 *
	 * THE ALTERNATIVE THE GENRE ALSO OFFERS IS TWICE AS WIDE. Guild Wars 2
	 * defines "behind" as the 180 degree cone directly behind a target, and
	 * "flanking" as everything outside the front 90. Divinity: Original Sin 2
	 * draws a rear arc segment on the targeting circle and allows a backstab only
	 * from inside it, and only with a dagger.
	 *
	 * NINETY WAS CHOSEN BECAUSE IT IS THE STRICTER OF THE TWO and this is the
	 * Dagger's identity rather than a bonus every weapon gets. It is also the
	 * vocabulary the Weapon Skills sheet already uses: `Angle` is a cone in
	 * degrees, and Emberpierce's own is 60.
	 *
	 * IT IS A TUNING NUMBER AND SHOULD MOVE AGAINST REAL PLAY. Enemies turn to
	 * face whoever is hitting them, so how often a player can be inside 45
	 * degrees of a creature's back is a question about the enemy brain's turning
	 * speed and cannot be settled by reading. One constant, so moving it moves
	 * every skill that asks.
	 */
	static constexpr float RearArcDegrees = 90.0f;

	/**
	 * Whether the attacker is standing behind the target.
	 *
	 * THREE DAGGER ROWS ASK. Slipstream returns the movement cooldown for "every
	 * enemy you strike from behind"; Emberpierce "deals 40% more damage from
	 * behind"; and Everywhere at Once strikes "each from behind as you arrive",
	 * which its `RearHits=1` states outright rather than leaving to geometry.
	 *
	 * MEASURED FROM THE TARGET'S FACING AND NOT FROM THE ATTACKER'S. What makes
	 * a blow a blow in the back is that the creature taking it was looking the
	 * other way. Where the attacker happens to be facing does not enter into it,
	 * and asking about it would mean a character walking backwards out of a fight
	 * could not be struck from behind at all.
	 *
	 * FLATTENED TO THE GROUND PLANE. A creature standing on a ledge above another
	 * is behind it or not for the same reason one standing level with it is, and
	 * leaving the height in would make the same ground position answer
	 * differently for a tall creature and a short one.
	 *
	 * FALSE WHEN THE TWO ARE IN THE SAME PLACE, because there is no direction
	 * between them to judge, and false for anything with no facing at all.
	 *
	 * TRUE WHEREVER THE ATTACKER STANDS while a skill of its own says so: `CountsEveryHitAsFromBehind`.
	 *
	 * @return whether the attacker is inside `RearArcDegrees` about the target's
	 *         back, or a skill of its own says it counts as there
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Effects")
	static bool IsBehind(const AActor* Attacker, const AActor* Target);

	/**
	 * Whether every hit `Attacker` lands now counts as from behind wherever it stands: in the second after a movement skill
	 * for a holder of Slipstream's skill enchantment (`UCataclysmSelfBuffSkill::StrikesFromBehindAfterMoving`), and in the
	 * first seconds of an aura whose row states `RearHitsSeconds`, Grave Shroud
	 * (`UCataclysmAuraSkill::StrikesFromBehindAsItBegins`). Asked by `IsBehind`, and beside `IsBehindFrom` by a player's blow
	 * judged from another place than the player's own, so the two kinds of blow cannot disagree.
	 */
	static bool CountsEveryHitAsFromBehind(const AActor* Attacker);

	/**
	 * `IsBehind`, `ApplyKnockback` and `ApplyPull` measured from a POINT rather than from the instigator's own
	 * place. Ruled 2026-10-14, for "Gadgets copy the last skill you used and fire it at their target once every 2
	 * seconds": the copy is the summoner's blow, so the summoner is still the instigator, and it is struck from the
	 * gadget's place, so that place is what is behind the target, what the target is shoved away from and what it is
	 * hauled toward.
	 *
	 * THE ONE BODY OF EACH. The three above are these, asked with the instigator's location, so a blow from a point
	 * and a blow from a character cannot be judged by two rules.
	 */
	static bool IsBehindFrom(const FVector& AttackerAt, const AActor* Target);
	static bool ApplyKnockbackFrom(AActor* Instigator, AActor* Target, const FVector& From, float DistanceCm,
								   bool* bOutStoppedShort = nullptr, bool bOutsideTheHalving = false);
	static bool ApplyPullFrom(AActor* Instigator, AActor* Target, const FVector& Centre, float DistanceCm,
							  const FCataclysmPullRules& Rules = FCataclysmPullRules());

	/**
	 * Whether this actor's health has reached zero.
	 *
	 * A TAG RATHER THAN A FLAG, for the reason a stun is one: the two controllers
	 * that have to refuse to drive a dead character already ask about state this
	 * way, and anything else that needs to know can ask without holding a pointer
	 * to the character's own class.
	 *
	 * IT IS NOT TIMED, unlike every other state tag here. `ApplyTagForDuration`
	 * grants a tag that expires; this one is added loosely and comes off only
	 * when something takes it off deliberately. Issue #517.
	 *
	 * NOTHING TAKES IT OFF AN ENEMY, which is what it was written for: an enemy
	 * is destroyed on the next tick, so there is nobody left to clear it from.
	 * A PLAYER IS DIFFERENT AND THAT IS WHY `ClearDead` EXISTS. A player is not
	 * destroyed -- the design says ordinary death continues the run and never
	 * costs the character -- so a player comes back, and coming back means this
	 * tag comes off. Issue #570.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Effects")
	static bool IsDead(const AActor* Actor);

	/**
	 * Mark this actor dead. Does nothing to one already marked, AND NOTHING TO ONE WHOSE DEATH IS BEING MARKED NOW.
	 *
	 * THE SECOND HALF IS ISSUE #2871. The tag is added at the END of this function, after six hooks that can strike
	 * other creatures, and the check that refuses a second death is at its TOP. A hook's blow can reach back to the
	 * dying actor before the tag is on it: Harrower's axe leaps to a creature carrying Sacrificial Bond, the bond pays
	 * a share of that blow to its allies by `ReduceHealthDirectly`, the dying creature is one of them, and the health
	 * write calls its `HandleDeath` again. Each such call passed the top check, ran the hooks again (another leap) and
	 * returned true, so the creature's `HandleDeath` ran once per leap, all in one frame with the same seed: the owner
	 * saw at least 13 identical "Masterful Fetish of Venom" drops, and the log shows 31 leaps on one creature.
	 */
	static bool MarkDead(AActor* Actor);

	/**
	 * Whether this actor's death is being marked at this moment: `MarkDead` has begun for it and has not yet put the
	 * tag on. FOR `UCataclysmVitalAttributeSet::NotifyIfHealthReachedZero`, which refuses to start a second death for
	 * such an actor, as it refuses one already dead. Issue #2871.
	 *
	 * NOT PART OF `IsDead`, deliberately: the hooks inside `MarkDead` run while the dying actor is still an ordinary
	 * target, and each of them that searches excludes it by name. Making it read as dead there would change what every
	 * one of them finds.
	 */
	static bool IsBeingMarkedDead(const AActor* Actor);

	/**
	 * Take the dead mark off again. Does nothing to one that is not marked.
	 *
	 * THE RETURN VALUE IS THE POINT, the same way it is on `MarkDead`. Both
	 * answer "did this call change anything", which is what lets a caller run
	 * once rather than every time it is asked. Reviving something that was not
	 * dead is a caller getting its own state wrong, not a thing to do quietly.
	 */
	static bool ClearDead(AActor* Actor);

	/** The State.Dead tag, or an invalid tag if the vocabulary lacks it. */
	static FGameplayTag DeadTag();

	/** The State.Stunned tag, or an invalid tag if the vocabulary lacks it. */
	static FGameplayTag StunnedTag();

	/** The State.StunImmune tag, or an invalid tag if the vocabulary lacks it. */
	static FGameplayTag StunImmuneTag();

	/** The State.KnockedDown tag, or an invalid tag if the vocabulary lacks it. */
	static FGameplayTag KnockedDownTag();

	/** The State.Pinned tag, or an invalid tag if the vocabulary lacks it. */
	static FGameplayTag PinnedTag();

	/** The State.Staggered tag, or an invalid tag if the vocabulary lacks it. */
	static FGameplayTag StaggeredTag();

	/**
	 * Whether a knockback, pull or knockdown has left this actor staggered.
	 *
	 * IT ANSWERS A QUESTION AND STOPS NOTHING, unlike `IsStunned` and
	 * `IsKnockedDown`, which the controllers read to refuse an action.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Effects")
	static bool IsStaggered(const AActor* Actor);

	/**
	 * Whether this actor is under crowd control right now. Issue #1686.
	 *
	 * THE SIX EFFECTS DESIGN SECTION VI NAMES, ruled under the owner's
	 * delegation on 2026-09-23: stun, knockdown, slow, displacement, pin and
	 * madness -- the list `UCataclysmSkillTemplate::IsImmuneTo` calls "crowd
	 * control". A slow is the Cripple debuff, and madness the Madness debuff.
	 *
	 * AND FEAR, THE SEVENTH, since it was built on 2026-09-25: `State.Feared`,
	 * a target moved away and unable to attack. `IsImmuneTo`'s "CrowdControl"
	 * already names every effect, fear included.
	 *
	 * AND SILENCE, THE EIGHTH, ruled 2026-10-17 (O4): `State.Silenced`, a creature that cannot start any ability
	 * but its basic attack. See `UCataclysmSilence`.
	 *
	 * AND TAUNT, THE NINTH, ruled 2026-10-18 (B) for Warlord's Will's six-piece: a creature that targets only its
	 * taunter, held in a register and not as a tag. See `UCataclysmTaunt`.
	 *
	 * DISPLACEMENT HAS NOTHING TO READ. A knockback, pull or launch is a move
	 * and leaves no state of its own; the Staggered state it leaves afterwards
	 * is not a hold, by the owner's answer of 2026-09-11, and is not read here.
	 *
	 * NOT WHAT `crowd_control_resistance` SHORTENS, which is a narrower list for
	 * a different question; `docs/DECISIONS.md` carries both.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Effects")
	static bool IsCrowdControlled(const AActor* Actor);

	/**
	 * Tell the character a crowd control effect landed on, or was refused by its immunity, that it happened, naming
	 * whose act it was. Raises `crowd_control_taken` or `crowd_control_refused` on it, with that character as the event's
	 * own (`UCataclysmAbilitySystemComponent::NoteCrowdControlReceived`). A refusal of the character's own act, or of a
	 * dungeon rule's, names nobody. Since the Ravager's tree edit of 2026-12-21 (Nothing Moves You) every
	 * refusal by an immunity is told: a fear's, a taunt's, what `KnockbackSuppressedStat` stops, and what 100 or more crowd
	 * control resistance stops. The War trees' slice E1 (2026-11-27), for
	 * Iron Mind, Dead Weight (R27) and Immovable Object (R4). Called beside every `NoteCrowdControlApplied`: the stun,
	 * the knockdown, the four displacements, a fear, a silence and a taunt; and where the stun, the knockdown, the
	 * displacements, the stagger, the pin, the silence and Madness are refused by an immunity.
	 */
	static void NoteCrowdControlReceived(const AActor* Instigator, AActor* Target, bool bRefused);

	/**
	 * Tell the character whose act it was that it moved `Target`, when `Target` is its enemy. "Move an enemy" of the
	 * Singularity's tree (2026-12-21; the design document, section IV): a pull, a push or a knockdown, a steady pull
	 * included. What that pays, and how often, is `UCataclysmAbilitySystemComponent::NoteEnemyMoved`'s.
	 *
	 * CALLED WHERE ONE HAS LANDED: the knockback, the push aside, the pull, the knockdown, a patch's steady pull
	 * (`ACataclysmGroundZone::PullStep`) and a chain's drag (`ACataclysmTether`). NOT A LAUNCH, which staggers nobody
	 * either, and not a change of places.
	 *
	 * AN ENEMY KILLED BY THE BLOW THAT MOVES IT COUNTS, because its body is moved all the same. So the two sides are
	 * compared by `UCataclysmTeams::AttitudeBetween`: `UCataclysmTargeting::IsHostileTo` answers no for a corpse. A
	 * CREATURE NOTHING CAN MOVE never counts, though a shove on it lands (`CataclysmDisplace`).
	 *
	 * ON `UCataclysmCombatEvents::AttackerOf`, as `crowd_control` is: a minion's pull is the minion's own, and its
	 * summoner's only under the Ritualist keystone Conduit.
	 */
	static void NoteEnemyMoved(AActor* Instigator, AActor* Target);

	/**
	 * The same for an enemy that already stands where a pull would put it. It counts, unless it would have refused the
	 * pull. For a caller that leaves such an enemy out of its pull, and for `ApplyPullFrom` itself.
	 */
	static void NoteEnemyAlreadyThere(AActor* Instigator, AActor* Target);

	/**
	 * The same for one step of a steady pull or push, which is no single one: it never falls short and pays half
	 * (`UCataclysmEnemyMoves`).
	 */
	static void NoteSteadyMove(AActor* Instigator, AActor* Target, bool bPush, bool bAgainstAWallOrAnEnemy);

	/**
	 * Whether `Target` would refuse any pull or push by `Instigator`: a creature nothing can move, one above the health
	 * ceiling a drawback of the instigator's sets, and one immune to displacement, which 100 or more crowd control
	 * resistance makes it. IT ONLY ASKS. A pull that is really made tells an immune target that it refused one.
	 */
	static bool RefusesToBeMoved(const AActor* Instigator, const AActor* Target);

	/**
	 * One step of a STEADY PULL: `Target` is moved across the ground up to `StepCm` towards `Centre` and never past it.
	 * EVERY STEADY PULL MAKES ITS STEP HERE, on a creature or on the player: ground that draws enemies, the wells of a Void
	 * dungeon, the Death boss's Harvest and Reaping, and the Void Nexus. The project owner, 2026-12-22, of an immunity to
	 * crowd control and the bosses' pulls: "Immunity stops them".
	 *
	 * AN IMMUNITY STOPS IT (`RefusesToBeMoved`) AND CROWD CONTROL RESISTANCE SHORTENS IT. Not halved by the
	 * diminishing-distance rule, which would end it within seconds, and it spends none of that rule. Swept, so a wall holds
	 * the target. A step of a centimetre or less is not made.
	 *
	 * @return whether `Target` lets itself be moved, true as well for one that already stands at the centre.
	 */
	static bool DrawSteadily(const AActor* Puller, AActor* Target, const FVector& Centre, float StepCm);

	/**
	 * The same step towards `Centre` or, with `bAway`, away from it: the steady pull of a holder of Inversion (the
	 * Singularity's tree, 2026-12-22). `DrawSteadily` is this one towards it.
	 *
	 * @param bOutAgainstAWallOrAnEnemy  whether a wall or another enemy of the puller's stopped the step
	 */
	static bool MoveSteadily(const AActor* Puller, AActor* Target, const FVector& Centre, float StepCm, bool bAway,
							 bool& bOutAgainstAWallOrAnEnemy);

	/** The imported status effect table, held for the game's life. Public as every other table's loader is. Issue #2969. */
	static const UDataTable* LoadStatusEffectTable();

	/**
	 * Start a madness whatever the 5 second rule says: Fight, Not Flight, whose fear stands inside it already, and Falling Further
	 * In (the Avatar of Madness, step 4, 2026-12-22). An immunity still stops it. The caller leaves Bosses out.
	 *
	 * @param bOpensTheWindow  whether the 5 seconds begin with it. Not where a fear became the madness: they began with the fear
	 */
	static bool MaddenPastTheWindow(AActor* Instigator, AActor* Target, float Seconds, bool bOpensTheWindow);

private:
	/**
	 * `ApplyNamedEffect` without the rules Madness takes. The public function asks
	 * those rules first for the Madness tag, then calls this. Fear change,
	 * 2026-09-25.
	 */
	static bool ApplyNamedEffectOnly(AActor* Instigator, AActor* Target,
									 const FGameplayTag& EffectTag, float DurationSeconds,
									 float Magnitude, FName DamageType);

	/** Where the imported status effect table lives. */
	static const TCHAR* StatusEffectTableAssetPath;

	/**
	 * Apply a damage-carrying effect with the attacker's damage type on it.
	 *
	 * Every path that damages anything goes through here, so there is one place
	 * a hit's properties are attached and one place they can be forgotten.
	 *
	 * @param StatedMagnitude  what a lasting application stated, carried on the
	 *                         effect under `StatedMagnitudeDataName` when it is
	 *                         zero or more. Damage over time passes its damage
	 *                         a second; a direct blow passes nothing. #1503.
	 */
	static void ApplyTypedSpec(UGameplayEffect* Effect,
							   const FGameplayEffectContextHandle& Context,
							   UAbilitySystemComponent* Defender,
							   const AActor* Attacker,
							   const FCataclysmHitDelivery& Delivery,
							   float StatedMagnitude = -1.0f);
};
