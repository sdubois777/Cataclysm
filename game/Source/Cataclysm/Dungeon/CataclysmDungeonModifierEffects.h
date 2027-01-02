// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmContagion.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmDungeonModifierEffects.generated.h"

class UCataclysmAbilitySystemComponent;
class UCataclysmEquipmentComponent;
class UDataTable;
struct FCataclysmFloorPlan;
struct FCataclysmFloorPopulation;
struct FCataclysmFloorSections;
struct FCataclysmHitDelivery;
struct FCataclysmWeaponSkill;

/**
 * How much of what a dungeon modifier's row says has been built.
 *
 * SHOWN TO THE PLAYER. The project owner's answer on 2026-09-11, relayed by the
 * coordinating session, was that every row stays in the draw while most of them
 * do nothing, and that the floor panel marks the ones that do nothing. This is
 * what the panel reads to mark them. Issue #41.
 */
UENUM(BlueprintType)
enum class ECataclysmModifierBuilt : uint8
{
	/** Nothing the row describes happens. Its danger score still counts. */
	NotBuilt	UMETA(DisplayName = "Not built yet"),

	/** Some of what the row describes happens and some does not. */
	Partly		UMETA(DisplayName = "Partly built"),

	/** What the row describes happens. */
	Built		UMETA(DisplayName = "Built"),
};

/**
 * Why `Chaos_Wild_Magic` leaves a skill out of its pool, or that it does not. Asked in this order, so a skill is
 * counted under the first reason that applies. See `UCataclysmDungeonModifierEffects::WildMagicKey`.
 */
enum class ECataclysmWildMagicLeftOut : uint8
{
	/** In the pool. */
	InThePool,

	/** No shape, or a shape with no template: the skill does nothing. */
	NoShape,

	/** It moves the character somewhere the player did not choose. */
	Movement,

	/** A toggle that reserves mana while on (a per-second upkeep until 2026-11-27). */
	Aura,

	/** It reserves Fervour and counts against a most-active figure. */
	SummonOrDeployable,

	/** It waits for a key release that never comes: tagged a channel, or it has a charge time. */
	ChannelledOrHeld,

	/** It plants the character's weapon. */
	DisarmsTheCaster,

	/** It refuses unless a condition holds. */
	Requires,

	/** It costs health, which a free use does not pay. */
	HealthCost,
};

/**
 * What the modifiers in force on one floor do to the player's own numbers.
 *
 * PLAIN NUMBERS AND NOT STAT MODIFIERS, so a rule can be read and tested without
 * knowing how the stat pipeline stores anything. `StatModifiersFor` is the one
 * place they become modifiers.
 *
 * EVERY FIELD IS A PERCENTAGE OF A FINISHED NUMBER, and zero is exactly
 * "nothing". Four are taken off -- three maximums and every resistance --
 * and one is added to every resistance. A default-constructed one is a floor
 * whose modifiers do nothing to the player, which is what every floor was
 * before issue #41.
 *
 * THE FIELDS BELOW THE FIRST THREE ARE NOT PER-FLOOR SHARES. The first three
 * are worked out once when a floor is entered; the rest change while the
 * player plays, so the dungeon game mode works them out on its
 * quarter-second beat and sets them here before applying. Issue #41,
 * slice 2.
 *
 * SAID THAT WAY RATHER THAN AS A COUNT, because it used to read "THE LAST
 * TWO" and there are now more than two. Issue #1760. A comment that counts
 * the members beneath it becomes wrong the next time one is added, and
 * nothing reports it.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmPlayerFloorEffects
{
	GENERATED_BODY()

	/** How much less maximum health, in percent. Starvation. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float MaxHealthLessPercent = 0.0f;

	/** How much less maximum energy shield, in percent. Starvation. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float MaxEnergyShieldLessPercent = 0.0f;

	/** How much less maximum mana, in percent. Dehydration. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float MaxManaLessPercent = 0.0f;

	/**
	 * How much more armour the player carries for the commanders they have killed, in
	 * percent. March of Progress. Issues #1820 and #41.
	 *
	 * ITS OWN FIELD, NOT A SHARE OF ONE ALREADY HERE. No other rule writes armour, so
	 * nothing forced this; the reason is that a shared field is what makes two rules
	 * silently overwrite each other, which is the hazard `SetPlacedDamageMultiplier`
	 * carries the same warning about on the creature side. Adding a field costs nothing.
	 *
	 * IT SURVIVES A FLOOR CHANGE, ALONE AMONG THE FIELDS HERE. Every other value in this
	 * struct is worked out from the floor being stood on or from where the player is
	 * standing, so a new floor starts it again. This one is the run's count of commanders
	 * killed, and `ACataclysmDungeonGameMode::LeaveEmpireDungeon` is the only thing that
	 * clears it.
	 *
	 * A More MULTIPLIER ON `armor`, WHICH IS NOT THE SAME AS 10% LESS DAMAGE TAKEN.
	 * `UCataclysmDamageCalculation::ArmorReduction` is 100 x Armor / (Armor + K) capped
	 * at 75, so armour has diminishing returns of its own and 10% more armour is always
	 * worth less than 10% of a hit. The row says "increase the player's armor by 10%",
	 * which is what this does.
	 *
	 * IT IS WORTH NOTHING TO A CHARACTER WITH NO ARMOUR, and that is a real difference
	 * between classes rather than a fault. `game/Data/ClassStats.csv` gives an armour
	 * line to the Ravager and the Masochist and to no other class, so every other class
	 * carries armour only from gear, and a More multiplying a base of nothing is nothing.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float ArmourMorePercent = 0.0f;

	/**
	 * How much less of every resistance, in percent. The Nihil's Embrace.
	 * Issue #41, slice 2.
	 *
	 * IT GROWS AS THE CHARACTER WALKS and is given back by a cleanse, so it is
	 * worked out on the beat rather than once a floor.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float ResistanceLessPercent = 0.0f;

	/**
	 * How much more of every resistance, in percent: The Nihil's Embrace's reward
	 * for defeating a high tier enemy, while it lasts. Issue #41, slice 2.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float ResistanceMorePercent = 0.0f;

	/**
	 * How many percentage points less of each healing amount arrives. Death's
	 * Embrace. Issue #41, slice 5.
	 *
	 * THE AMOUNT AND NOT THE RATE, which is what makes it reach everything. It
	 * writes `UCataclysmVitalAttributeSet::HealingReceivedReduction`, whose own
	 * comment carries the scope: health regeneration, life leech and direct
	 * healing alike, health only. A rule wanting the RATES alone -- Withered
	 * Ground says "recovery (regen/leech)" -- wants a Less multiplier on
	 * `health_regen` and `mana_regen` instead, and needs nothing here.
	 *
	 * IT GROWS WHILE THE PLAYER STAYS ON THE FLOOR and is gone when they take
	 * the stairs, so it is worked out on the beat rather than once a floor.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float HealingReceivedLessPercent = 0.0f;

	/**
	 * How much slower the character moves, in percent. Singularity Wells.
	 * Issues #1605 and #41.
	 *
	 * ON AND OFF AS THE PLAYER WALKS IN AND OUT OF A WELL, so it is worked out on
	 * the beat rather than once a floor.
	 *
	 * IT SAID "AND IT IS THE ONLY FIELD HERE THAT CAN GO BACK TO NOTHING WITHOUT
	 * THE FLOOR CHANGING", AND THAT WAS ALREADY FALSE BEFORE THE CHANGE THAT
	 * CORRECTED IT. Three other fields say so in their own comments:
	 * `RecoveryLessPercent` is "ON AND OFF AS THE PLAYER WALKS IN AND OUT OF A
	 * PATCH", `GraspMovementLessPercent` is "ON AND OFF AS A GRAB TAKES HOLD AND
	 * RELEASES", and `SkillsLockedValue` is "ON AND OFF ON A CLOCK". The two
	 * mushroom fields make five. Corrected while building
	 * `Pestilence_Fungal_Overgrowth`, which is why it is in that change rather
	 * than one of its own. Issues #1820 and #41.
	 *
	 * A MULTIPLIER ON `movement_speed` AND DELIBERATELY NOT A STATUS EFFECT ROW.
	 * `UCataclysmSkillEffects::ApplyNamedEffect` resolves what to move from the
	 * `MovesStat` column of game/Data/StatusEffects.csv and then SUBTRACTS a flat
	 * value clamped against the attribute's own current value. A player's
	 * `movement_speed` is 4.0 metres a second, so a magnitude of 40 would clamp
	 * to 4.0 and leave them standing still. That path is built for resistances,
	 * where subtracting points is the right shape, and a speed is not that.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float MovementSpeedLessPercent = 0.0f;

	/**
	 * How much less health and mana the character gets back, in percent.
	 * Withered Ground. Issue #41.
	 *
	 * ON AND OFF AS THE PLAYER WALKS IN AND OUT OF A PATCH, like the field
	 * above it and unlike the three per-floor shares. The two are the only
	 * fields here that report where the player is STANDING rather than what
	 * the floor is.
	 *
	 * ONE FIELD FOR FOUR STATS, because the row states one figure for all of
	 * them -- "your Health and Mana recovery (regen/leech) is reduced by
	 * 80%". `StatModifiersFor` turns it into four Less multipliers, on
	 * `health_regen`, `mana_regen`, `life_leech` and `mana_leech`.
	 *
	 * TWO OF THOSE FOUR ARE WORTH NOTHING TO ALMOST EVERY CHARACTER TODAY,
	 * which is worth knowing before somebody reports it as a bug. A Less
	 * multiplies, and a multiplier on a base of zero is zero.
	 * `game/Data/ClassStats.csv` gives `health_regen` and `mana_regen` a
	 * Default row, so every class has them; it gives `life_leech` to the
	 * Ravager alone and gives NO class any `mana_leech`. So the regeneration
	 * half of this reaches everyone and the leech half reaches a Ravager and
	 * anyone whose gear grants leech.
	 *
	 * ALL FOUR ARE WRITTEN ANYWAY, AND THAT IS THE DECISION RATHER THAN AN
	 * OVERSIGHT. The row names leech, the reduction is correct for the
	 * characters that carry it, and it becomes correct for the rest the day a
	 * class line or an affix grants leech -- with no change here.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float RecoveryLessPercent = 0.0f;

	/**
	 * How much less maximum health and maximum mana the stacks of Wasting
	 * Sickness take. Issues #1786 and #41.
	 *
	 * TWO FIELDS RATHER THAN THE PER-FLOOR PAIR ABOVE, AND THAT IS THE WHOLE
	 * POINT OF THEM. Starvation writes `MaxHealthLessPercent` and Dehydration
	 * writes `MaxManaLessPercent`, once per floor, inside `PlayerEffectsFor`.
	 * This rule's reduction is driven by stacks and is written on the beat with
	 * plain assignment ON TOP of what that function produced, so sharing either
	 * field would silently erase the other rule's share on a floor carrying
	 * both, and only on such a floor. Issue #1765 describes that fault and
	 * Withered Ground's `RecoveryLessPercent` took a new field for the same
	 * reason.
	 *
	 * SEPARATE FIELDS ALSO COMPOSE THE WAY THIS GAME COMPOSES. `StatModifiersFor`
	 * turns each into its own Less multiplier, and
	 * `UCataclysmStatPipeline` multiplies each source on its own rather than
	 * summing them first. So Starvation at 10% and Wasting Sickness at 15% leave
	 * a character with 0.9 x 0.85 of their maximum, not 0.75 of it.
	 *
	 * NAMED FOR THEIR SOURCE WHERE EVERY OTHER FIELD HERE IS NAMED FOR ITS
	 * EFFECT, because two fields that take a share of the same stat cannot both
	 * be called after the stat.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float SicknessMaxHealthLessPercent = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float SicknessMaxManaLessPercent = 0.0f;

	/**
	 * How much less maximum health, energy shield and mana a player revived by Phylactery has for the rest of the
	 * dungeon, in percent: 50, "your maximum health/energy shield/mana values are set to 50% for the remainder of the
	 * dungeon". The Soul Collector tree's slice 8a (2026-12-20). Nought until the revival. Written by
	 * `ACataclysmDungeonGameMode` from the figure it kept at the revival, on every floor until the dungeon is left. ITS
	 * OWN FIELD, for the reason `SicknessMaxHealthLessPercent` gives: a Less multiplier of its own on each of the three
	 * stats, multiplied with Starvation's and Wasting Sickness's rather than summed with them.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PhylacteryMaximumsLessPercent = 0.0f;

	/**
	 * How much slower a grabbed character moves, in percent. Grasping Tentacles.
	 * Issues #1786 and #41.
	 *
	 * NOT `MovementSpeedLessPercent`, THOUGH IT MOVES THE SAME STAT, and the
	 * reason is the one `SicknessMaxHealthLessPercent` above gives. Singularity
	 * Wells writes that field, both rows are Void, and a floor can carry both --
	 * at which point a shared field means whichever rule wrote second erases the
	 * first. Issue #1765 names that fault; two fields become two Less
	 * multipliers, which is how every other pair in this game composes.
	 *
	 * ON AND OFF AS A GRAB TAKES HOLD AND RELEASES, so it is worked out on the
	 * beat rather than once a floor.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float GraspMovementLessPercent = 0.0f;

	/**
	 * What the starvation curse takes off movement speed and off maximum health, in percent.
	 * Issues #1820 and #41.
	 *
	 * THEIR OWN FIELDS, for the reason `SicknessMaxHealthLessPercent` gives: Starvation
	 * writes `MaxHealthLessPercent` and Singularity Wells `MovementSpeedLessPercent`, and a
	 * floor can carry those rows with this one. As separate entries the pipeline multiplies
	 * each on its own.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float CurseMovementLessPercent = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float CurseMaxHealthLessPercent = 0.0f;

	/**
	 * How much faster a treat has the player moving and attacking, in percent. Trick or
	 * Treat. Issues #1820 and #41. Their own fields, beside Fungal Overgrowth's
	 * `MushroomSpeedMorePercent`, so a floor carrying both multiplies them.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float TreatSpeedMorePercent = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float TreatAttackSpeedMorePercent = 0.0f;

	/**
	 * What Chaos Touched's stacks move, in percent: a More and a Less for each of four stats.
	 * Issues #1820 and #41. Their own fields, for the reason `SicknessMaxHealthLessPercent`
	 * gives; a buff and a debuff of one stat are two multipliers.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float TouchedMaxHealthMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float TouchedMaxHealthLessPercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float TouchedSpeedMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float TouchedSpeedLessPercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float TouchedAttackSpeedMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float TouchedAttackSpeedLessPercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float TouchedResistanceMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float TouchedResistanceLessPercent = 0.0f;

	/**
	 * Damage the player takes, more, while further from Demonic Guide's guide than its chain. Issues #1820 and #41.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float GuideDamageTakenMorePercent = 0.0f;

	/**
	 * What the voidlings attached to the player take, in percent, off attack damage, spell damage, all
	 * eight resistances and movement speed alike. Void Parasite. Issues #1820 and #41.
	 *
	 * ITS OWN FIELD, for the reason `SicknessMaxHealthLessPercent` gives: Chaos Touched, The Nihil's
	 * Embrace and three slows already write these stats, and a floor can carry them with this row.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float ParasiteLessPercent = 0.0f;

	/** Movement speed a phantasm's hit takes off the player for a moment, less. Mind-Shattering Illusions. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float IllusionSlowLessPercent = 0.0f;

	/** Damage a Reality Rifts gift rift gives the player for a time, more. Issues #1820 and #41. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float RealityGiftDamageMorePercent = 0.0f;

	/**
	 * Damage the player's held Warzone Control Points give, more, summed over the points held. Issues #1820 and #41.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float WarzoneDamageMorePercent = 0.0f;

	/**
	 * Resistance the player's held Warzone Control Points give, added to each of the eight resistances as points,
	 * as an item's resistance is, summed over the points held. A percentage because a resistance is one. Issues
	 * #1820 and #41.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float WarzoneResistancePercent = 0.0f;

	/** The damage the blood debt paid so far blesses the player with, more. Blood Debt. Issues #1820 and #41. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float BloodDebtDamageMorePercent = 0.0f;

	/** The damage an unpaid blood debt takes off the player on the final boss's floor, less. Blood Debt. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float BloodDebtDamageLessPercent = 0.0f;

	/**
	 * The magic find the rifts destroyed have earned the player, added flat. Abyssal Rifts. Issues #1820, #41 and
	 * #2864 (a rift was closed in time until #2864). The only field here that rewards the player for a rule's own
	 * success.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float RiftMagicFindAdded = 0.0f;

	/** The magic find the Infernal Beacons activated in this dungeon give the player, added flat. Issues #1820, #41. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float BeaconMagicFindAdded = 0.0f;

	/**
	 * How much faster the player moves while standing on a mushroom that helps.
	 * Fungal Overgrowth. Issues #1820 and #41.
	 *
	 * THE ONLY FIELD HERE THAT RAISES A STAT BESIDES `ResistanceMorePercent`,
	 * and that one is the precedent this copies rather than a thing this beats.
	 * The Nihil's Embrace has given back more resistance than a character
	 * started with since issue #41's second slice, through the same helper with
	 * a positive value, and `Describe` has printed it beside the "less" version
	 * for as long.
	 *
	 * ITS OWN FIELD AND NOT A NEGATIVE `MovementSpeedLessPercent`, which is the
	 * rule `SicknessMaxHealthLessPercent` and `GraspMovementLessPercent` above
	 * both follow. A floor can carry a Singularity Well, a tentacle and a
	 * mushroom at once; a shared field means whichever rule wrote second erased
	 * the first, which is issue #1765. As separate entries the pipeline
	 * multiplies each on its own.
	 *
	 * ON AND OFF AS THE PLAYER WALKS ON AND OFF A MUSHROOM, like the three
	 * fields around it that report where the player is STANDING rather than what
	 * the floor is.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float MushroomSpeedMorePercent = 0.0f;

	/**
	 * How much slower the player moves while standing on a mushroom that hurts.
	 * Fungal Overgrowth. Issues #1820 and #41.
	 *
	 * ITS OWN FIELD FOR THE REASON THE FIELD ABOVE GIVES, and separate from it
	 * for one more: a player standing where a helping and a hurting mushroom
	 * overlap is under both, and one field could hold only the sum of two
	 * figures neither of which the row states.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float MushroomSpeedLessPercent = 0.0f;

	/**
	 * How much less of ONE resistance the player has, in percent: the Judgment
	 * stacks Holy Repercussions leaves on them. Issues #1820 and #41.
	 *
	 * THE FIRST FIELD HERE THAT MOVES ONE RESISTANCE RATHER THAN ALL EIGHT, and
	 * that is the whole reason it is a new field. `ResistanceLessPercent` and
	 * `ResistanceMorePercent` above are each applied inside a loop over every
	 * damage type and each is documented as "of every resistance". Carrying a
	 * type on one of them would mean a branch inside that loop and a change to
	 * how The Nihil's Embrace's own two values are applied -- a shipped rule
	 * altered for a new one's convenience. This is one stat, written once,
	 * outside the loop.
	 *
	 * WHICH RESISTANCE IS NOT A FIELD, because the row names it and only this
	 * rule writes this. `HolyRepercussionsResistance` is the damage type, and
	 * `UCataclysmItemModifiers::ResistanceStatFor` turns it into the stat name
	 * -- the same call the loop above makes, so a renamed damage type moves both
	 * together.
	 *
	 * NAMED FOR ITS SOURCE, like `SicknessMaxHealthLessPercent` and
	 * `GraspMovementLessPercent` and for the same reason: a second field that
	 * moves a stat another field already moves cannot be named after the stat.
	 *
	 * IT GROWS ON A BLOW AND IS GONE AT THE STAIRS, so it is worked out on the
	 * beat rather than once a floor.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float JudgmentResistanceLessPercent = 0.0f;

	/**
	 * Whether the player's skills are locked, and by how much. Edict of Silence.
	 * Issues #1786 and #41.
	 *
	 * NOT A PERCENTAGE, WHICH MAKES IT THE ONLY FIELD HERE THAT IS NOT. The
	 * struct's own comment says every field is a percentage of a finished number;
	 * this one is the VALUE of `skill_locked`, and everything that reads that
	 * stat asks only whether it is above zero. One is what above zero is written
	 * as. Said here rather than left to be discovered, because a reader who
	 * assumed the pattern would look for a share of something.
	 *
	 * ON AND OFF ON A CLOCK, so it is worked out on the beat rather than once a
	 * floor -- and unlike every other beat-driven field here, its clock is not
	 * reset by taking the stairs. See `ACataclysmDungeonGameMode`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float SkillsLockedValue = 0.0f;

	/**
	 * Whether the player's SPELLS are locked, and by how much. Anti-Magic Zones. Issues
	 * #1820 and #41.
	 *
	 * THE SAME STAT AS `SkillsLockedValue` AND A FIELD OF ITS OWN, because the two differ
	 * in what they reach. That one is written UNSCOPED and reaches every skill; this one
	 * is written with `RequiredTags` set to `Type.Spell` and reaches only spells. Sharing
	 * a field would mean whichever rule wrote second decided the scope for both, which is
	 * issue #1765's fault in another shape. A floor carrying both rows gives
	 * `skill_locked` two entries, and a skill asks whether their sum is above zero.
	 *
	 * NOT A PERCENTAGE, for the reason `SkillsLockedValue` gives: it is the VALUE of
	 * `skill_locked`. ON AND OFF AS THE PLAYER WALKS IN AND OUT OF A ZONE.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float SpellsLockedValue = 0.0f;

	/**
	 * The share of current health a cast pays instead of its mana while mana is
	 * low. Desperate Measures. Issues #1820 and #41.
	 *
	 * ONCE A FLOOR, NOT ON THE BEAT: the floor carries the row or it does not,
	 * and whether mana is low right now is judged at each cast by the condition
	 * the modifier carries. `DesperateMeasuresManaBelowPercent` is that
	 * condition's threshold and is not a field, because only this rule writes it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float ManaCostAsCurrentHealthPercent = 0.0f;

	/**
	 * Above zero, `ManaCostAsCurrentHealthPercent` holds at any mana and not only while mana is low. Rule of Chaos'
	 * change "skills are paid in health". Issues #1820 and #41. A flag written as a value, as `SkillsLockedValue` is.
	 *
	 * A FLAG ON THE ONE LEVER AND NOT A SECOND SHARE, so a floor carrying Desperate Measures and this change writes
	 * ONE modifier worth one share. Two fields each writing a share would add on `mana_cost_as_current_health_percent`
	 * while mana is low, and a cast would pay twice. `StatModifiersFor` writes the share without a condition when this
	 * is set and under Desperate Measures' low-mana condition when it is not.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float ManaCostAsHealthAtAnyManaValue = 0.0f;

	/** Damage a Grim Totem the player embraced gives, more, for a time. Issues #1820 and #41. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float GrimEmbraceDamageMorePercent = 0.0f;

	/**
	 * What activated Battlefield Relics give the player, for a time, each kind its own field: a Relic of Fury's damage,
	 * more; a Relic of Haste's attack and movement speed, more; a Relic of the Bulwark's points on each resistance.
	 * Issues #1820 and #41.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float RelicDamageMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float RelicAttackSpeedMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float RelicSpeedMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float RelicResistancePercent = 0.0f;

	/**
	 * What a planted War Banner's aura gives the player while standing inside it: damage, more, and points on each
	 * resistance. Issues #1820 and #41.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float BannerDamageMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float BannerResistancePercent = 0.0f;

	/**
	 * Fragmented Reality: what the pair in force gives and takes while the player stands in the floor's Fragmented
	 * section. Issues #1820 and #41. Every one is nought outside the section and on a floor with no Fragmented
	 * section. Written together from the one pair in force by
	 * `UCataclysmDungeonModifierEffects::WriteFragmentedRealityEffects`, so at most two are above nought at once. The
	 * skill lock of the pair that doubles maximum health is not here: it is on `SkillsLockedValue`, as the greatest
	 * of the rules that lock every skill.
	 *
	 * THEIR OWN SEVEN FIELDS, for issue #1765's reason: other rules write the same stats on the same floor, and a
	 * shared field would let whichever wrote second erase the first. Each is a More or a Less of its own on the
	 * stat, multiplied beside the other rules' and not added to them.
	 *
	 * `FragmentedDamageMorePercent` and `FragmentedDamageLessPercent` are on attack damage and spell damage, as Void
	 * Parasite's and the War Banner's are. `FragmentedDefencesLessPercent` is on armour and on each of the eight
	 * resistances. `FragmentedCooldownRecoveryMorePercent` is a flat addition to `cooldown_recovery`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float FragmentedDamageMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float FragmentedDefencesLessPercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float FragmentedMaxHealthMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float FragmentedSpeedMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float FragmentedDamageLessPercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float FragmentedCooldownRecoveryMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float FragmentedMaxHealthLessPercent = 0.0f;

	/**
	 * Pact of Temptation. Issues #1820 and #41. THE BUFF of the pact taken on the floor before, for this floor: damage
	 * more (Wrath, Blood), attack and movement speed more (Haste), points on each resistance (the Bulwark) and magic
	 * find added (Greed). THE CURSES of every pact taken in this dungeon, added: maximum health less (Wrath), points
	 * off each resistance (Haste), movement speed less (the Bulwark) and healing received less (Blood). Greed's curse is
	 * on the creatures, not here.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PactDamageMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PactAttackSpeedMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PactSpeedMorePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PactResistancePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PactMagicFindAdded = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PactMaxHealthLessPercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PactCurseResistancePercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PactCurseSpeedLessPercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PactHealingLessPercent = 0.0f;

	/**
	 * How much longer every cooldown is while the player is within earshot of an Eternal Chorus,
	 * in percent: a flat addition to `cooldown_lengthening`, whose 50 makes a cooldown 1.5 times as
	 * long. Issues #1820 and #41.
	 *
	 * ON AND OFF AS THE PLAYER WALKS IN AND OUT OF EARSHOT, like `RecoveryLessPercent`.
	 *
	 * AND, SINCE 2026-10-08, WHAT RULE OF CHAOS' CHANGE TO SKILL BEHAVIOUR ADDS FOR THE WHOLE FLOOR:
	 * `UCataclysmDungeonModifierEffects::PlayerEffectsFor` writes `RuleOfChaosCooldownLongerPercent` here once a floor,
	 * and `ACataclysmDungeonGameMode::ApplyChangingFloorEffects` ADDS the chorus's share to it instead of assigning
	 * over it. On a floor carrying both, within earshot the two add: one figure, one flat entry.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float ChorusCooldownLongerPercent = 0.0f;

	/**
	 * How much less resource the player regenerates within earshot of an Eternal Chorus, in
	 * percent: a Less on `mana_regen` and on `fervour_per_second`. Issues #1820 and #41.
	 *
	 * ITS OWN FIELD AND NOT `RecoveryLessPercent`, which also cuts health regeneration and both
	 * leeches. The row says "resource regeneration": health is not a resource, and neither is an
	 * energy shield, so `health_regen`, the leeches and `energy_shield_regen` are untouched.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float ChorusRegenLessPercent = 0.0f;

	/**
	 * How many percentage points less of each healing amount arrives under the Edict of Temperance: "healing the
	 * player receives is halved, and life leech does nothing" (`docs/Cataclysm_GDD_v2.md`, Heaven's Wrath). A flat
	 * addition to `healing_received_reduction`, as Death's Embrace's is, and, while it is above nought, `life_leech`
	 * REMOVED. 2026-10-22, G7b.
	 *
	 * ITS OWN FIELD AND NOT `HealingReceivedLessPercent`, WHICH THE BEAT ASSIGNS. `PlayerEffectsFor` writes this once a
	 * floor; `ACataclysmDungeonGameMode::ApplyChangingFloorEffects` assigns Death's Embrace's and Necrotic Ground's
	 * share to that one on every beat that changes, so a Temperance written there would be erased on any floor that
	 * also carried a beat rule -- issue #1765's trap. Two flat additions to one stat add, and the attribute holds the
	 * sum between 0 and 100 (`UCataclysmVitalAttributeSet::PreAttributeChange`).
	 *
	 * THE LEECH REMOVAL DOES NOT SCALE, ruled 2026-10-22: it is the field being above nought, at any strength.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float TemperanceHealingLessPercent = 0.0f;

	/**
	 * How much longer every cooldown is under the Edict of Patience, in percent: "every cooldown takes 50% longer". A
	 * flat addition to `cooldown_lengthening`, as Eternal Chorus's is. 2026-10-22, G7b.
	 *
	 * ITS OWN FIELD AND NOT `ChorusCooldownLongerPercent`, for the reason the field above gives: the beat writes that
	 * one, and since 2026-10-08 it adds rather than assigns only because Rule of Chaos shares it. A field of its own
	 * cannot be erased by any beat rule however the beat is written. Two flat additions add.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PatienceCooldownLongerPercent = 0.0f;

	/**
	 * How much slower the player moves under the Edict of Stillness, in percent: "using one [a movement skill] slows the
	 * player by 40% for 3 seconds". A Less on `movement_speed`. 2026-10-22, G7b.
	 *
	 * WRITTEN ON THE BEAT, the Singularity Wells route: the game mode reads
	 * `UCataclysmAbilitySystemComponent::SecondsSinceMovementSkillUsed` on each beat and sets this while that is within
	 * the 3 seconds. NOT A TIMED CONDITION ON THE STAT (`WithinSecondsOfMovementSkill`), because nothing showed that a
	 * dungeon rule's conditional modifier is evaluated again as time passes rather than when the stat line is rebuilt.
	 *
	 * ITS OWN FIELD AND NOT `MovementSpeedLessPercent`, which Singularity Wells writes on the same beat, nor the grab's
	 * or the mushrooms'. Each is its own Less, so a player in a well just after a dash is slowed by both.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float StillnessMovementLessPercent = 0.0f;

	/**
	 * The Edict of Abstinence: what share of the mana a skill's cast takes from the mana pool is also taken from
	 * health, in percent: "a quarter of a skill's mana cost is also taken from health" (`docs/Cataclysm_GDD_v2.md`,
	 * Heaven's Wrath). Written flat on `mana_cost_also_taken_from_health_percent`, which
	 * `UCataclysmGameplayAbility::ApplyCost` reads when the pool paying a cast is mana, and
	 * `UCataclysmSkillTemplate::PayHealthCost` takes from health. 2026-10-23, G7c.
	 *
	 * "MANA COST" IS THE MANA ACTUALLY TAKEN FROM THE MANA POOL, after every reduction, ruled 2026-10-23: nothing for a
	 * cost paid from health or energy shield, nothing for a free cast. (Nothing for an aura's upkeep either, until auras stopped draining on 2026-11-27.)
	 *
	 * ITS OWN FIELD, WRITTEN ONCE A FLOOR BY `PlayerEffectsFor` AT THE EDICT STRENGTH, which no beat rule assigns: the
	 * #1765 trap the three G7b Edicts' fields name. NOT `ManaCostAsCurrentHealthPercent`, Desperate Measures', which
	 * REPLACES a cast's mana with a share of current health where this ADDS a share of the mana taken.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float AbstinenceManaAlsoAsHealthPercent = 0.0f;

	/**
	 * The Edict of Humility: above nought, a critical strike deals no extra damage: "a critical strike deals no extra
	 * damage". A flag written as a value, as `SkillsLockedValue` is, flat on `critical_strikes_deal_no_extra_damage`,
	 * which holds the critical multiplier at 100 where `UCataclysmVitalAttributeSet` asks for it. 2026-10-23, G7c.
	 *
	 * IT DOES NOT SCALE: the design says "the Edict of Humility does not scale". A CRITICAL STRIKE STILL COUNTS AS ONE,
	 * ruled 2026-10-23: the roll, the hit notice and every on-crit row are untouched; only the extra damage goes.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float HumilityNoExtraCriticalDamageValue = 0.0f;

	/**
	 * Above zero, no potion may be drunk on this floor. Hard Mode. Issue #806.
	 * A flag written as a value, as `SkillsLockedValue` is.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PotionsForbiddenValue = 0.0f;

	/** The percentage less every kill adds to the potion slots. Recession. Issue #806. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PotionKillChargesLessPercent = 0.0f;

	/**
	 * The percentage of a potion's heal lost for each drink already taken in the
	 * dungeon. Diminishing Returns. Issue #806.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	float PotionHealLessPerDrinkPercent = 0.0f;

	/** Whether this takes nothing from anything and adds nothing either. */
	bool IsEmpty() const
	{
		return MaxHealthLessPercent <= 0.0f && MaxEnergyShieldLessPercent <= 0.0f
			&& MaxManaLessPercent <= 0.0f && ResistanceLessPercent <= 0.0f
			&& ResistanceMorePercent <= 0.0f
			&& HealingReceivedLessPercent <= 0.0f
			&& MovementSpeedLessPercent <= 0.0f
			&& RecoveryLessPercent <= 0.0f
			&& SicknessMaxHealthLessPercent <= 0.0f
			&& SicknessMaxManaLessPercent <= 0.0f
			&& PhylacteryMaximumsLessPercent <= 0.0f
			&& GraspMovementLessPercent <= 0.0f
			&& CurseMovementLessPercent <= 0.0f
			&& CurseMaxHealthLessPercent <= 0.0f
			&& TreatSpeedMorePercent <= 0.0f
			&& TreatAttackSpeedMorePercent <= 0.0f
			&& TouchedMaxHealthMorePercent <= 0.0f && TouchedMaxHealthLessPercent <= 0.0f
			&& TouchedSpeedMorePercent <= 0.0f && TouchedSpeedLessPercent <= 0.0f
			&& TouchedAttackSpeedMorePercent <= 0.0f && TouchedAttackSpeedLessPercent <= 0.0f
			&& TouchedResistanceMorePercent <= 0.0f && TouchedResistanceLessPercent <= 0.0f
			&& GuideDamageTakenMorePercent <= 0.0f
			&& ParasiteLessPercent <= 0.0f
			&& IllusionSlowLessPercent <= 0.0f
			&& RealityGiftDamageMorePercent <= 0.0f
			&& WarzoneDamageMorePercent <= 0.0f && WarzoneResistancePercent <= 0.0f
			&& BloodDebtDamageMorePercent <= 0.0f
			&& BloodDebtDamageLessPercent <= 0.0f
			&& RiftMagicFindAdded <= 0.0f
			&& BeaconMagicFindAdded <= 0.0f
			&& MushroomSpeedMorePercent <= 0.0f
			&& MushroomSpeedLessPercent <= 0.0f
			&& JudgmentResistanceLessPercent <= 0.0f
			&& SkillsLockedValue <= 0.0f
			&& SpellsLockedValue <= 0.0f
			&& ManaCostAsCurrentHealthPercent <= 0.0f
			&& ManaCostAsHealthAtAnyManaValue <= 0.0f
			&& GrimEmbraceDamageMorePercent <= 0.0f
			&& RelicDamageMorePercent <= 0.0f && RelicAttackSpeedMorePercent <= 0.0f
			&& RelicSpeedMorePercent <= 0.0f && RelicResistancePercent <= 0.0f
			&& BannerDamageMorePercent <= 0.0f && BannerResistancePercent <= 0.0f
			&& FragmentedDamageMorePercent <= 0.0f && FragmentedDefencesLessPercent <= 0.0f
			&& FragmentedMaxHealthMorePercent <= 0.0f && FragmentedSpeedMorePercent <= 0.0f
			&& FragmentedDamageLessPercent <= 0.0f && FragmentedCooldownRecoveryMorePercent <= 0.0f
			&& FragmentedMaxHealthLessPercent <= 0.0f
			&& PactDamageMorePercent <= 0.0f && PactAttackSpeedMorePercent <= 0.0f && PactSpeedMorePercent <= 0.0f
			&& PactResistancePercent <= 0.0f && PactMagicFindAdded <= 0.0f && PactMaxHealthLessPercent <= 0.0f
			&& PactCurseResistancePercent <= 0.0f && PactCurseSpeedLessPercent <= 0.0f && PactHealingLessPercent <= 0.0f
			&& ChorusCooldownLongerPercent <= 0.0f
			&& ChorusRegenLessPercent <= 0.0f
			&& TemperanceHealingLessPercent <= 0.0f
			&& PatienceCooldownLongerPercent <= 0.0f
			&& StillnessMovementLessPercent <= 0.0f
			&& AbstinenceManaAlsoAsHealthPercent <= 0.0f
			&& HumilityNoExtraCriticalDamageValue <= 0.0f
			&& PotionsForbiddenValue <= 0.0f
			&& PotionKillChargesLessPercent <= 0.0f
			&& PotionHealLessPerDrinkPercent <= 0.0f
			// AND THE ONE FIELD HERE THAT IS A REWARD RATHER THAN A LOSS. Issues #1820
			// and #41. March of Progress' armour is still something the floor is doing
			// to the player, so a floor carrying it is not empty.
			&& ArmourMorePercent <= 0.0f;
	}
};

/**
 * What the 123 dungeon modifiers do on a floor, for the ones that do something.
 *
 * WHY IT EXISTS. Until issue #41's first modifier slice, a dungeon modifier was a
 * name and a danger score. The score reaches the enemy score, and the enemy
 * score's only reader outside the tests is the experience a kill grants, so a
 * dungeon's modifiers made its kills worth more and changed nothing a player
 * could see. Of the 117 rows of `game/Data/DungeonModifiers.csv`, only Unstable
 * Dimensions changed a floor at all, and it did so by drawing another modifier
 * that did nothing either. Issue #1558 records the score half of that.
 *
 * WHAT IS BUILT HERE. The two per-floor rules change the player's own maximums
 * floor by floor, which is the cheapest shape a modifier comes in: no new
 * actor, no new creature, no art. The two that issue #41's slice 2 added are
 * the first that change while the player plays rather than once a floor, and
 * both read the movement state `UCataclysmMovement` keeps. Slice 5's Death's
 * Embrace is the first to change what a player's healing is worth rather than
 * what their bars hold.
 *
 * NAMED RATHER THAN COUNTED, AND THE COUNT IS EXACTLY WHAT WENT WRONG. This
 * heading read "AND IT IS FIVE" from the commit that made it five until the one
 * that added Mortal Decay, and three rules landed in between without moving it.
 * Read the table's rows; do not write their number here again. Issue #1786.
 *
 * DEATH'S EMBRACE IS THE ONE THAT USES THE FLAT BUCKET. A rule taking a share
 * of a stat with a real base can say what it means with a Less multiplier;
 * `healing_received_reduction` is zero for every class, and a multiplier on zero
 * is zero however large it is.
 *
 * | Row | Its words | What happens |
 * | :-- | :-- | :-- |
 * | `Famine_Starvation` | "Each floor the players's maximum hp and energy shield are reduced by 3%. Up to 60%." | maximum health and maximum energy shield are 3% less per floor, up to 60% |
 * | `Famine_Dehydration` | "Each floor the player's maximum resource is reduced by 3%." | maximum mana is 3% less per floor, up to 60% |
 * | `War_Forced_March` | "You take stacking damage if you stand still for >3s. It forces a ""run and gun"" playstyle." | after 3 seconds without moving, one stack a second, each costing 1% of maximum health a second, up to 5 stacks, every stack cleared by moving |
 * | `Void_The_Nihil_s_Embrace` | "As you move, your resistances are slowly and permanently reduced. To cleanse the effect, you must defeat a high tier enemy. The boss's defeat will restore all of your resistances and grant a temporary buff." | 1% off every resistance for each 10 metres walked, down to 10% off; defeating a Boss or Cataclysm Boss gives every point back and grants 10% more for 20 seconds |
 * | `Death_Death_s_Embrace` | "Players periodically gain stacks of a debuff called ""Embrace of Death,"" which reduces healing received. Stacks reset when entering a new floor." | one stack every 10 seconds spent on the floor, each taking 10 percentage points off every amount of health restored, up to 5 stacks; the stairs clear them |
 * | `Celestial_Edict_of_Silence` | "Every 90 seconds, a divine silence sweeps the dungeon for 15 seconds, preventing all skill usage. Only basic attacks function during this period." | every 90 seconds of play on a floor carrying the row, every skill but the basic attack is refused for 15 seconds; the clock carries across the stairs |
 * | `Void_Grasping_Tentacles` | "Void tentacles appear all over the dungeon. The player will have to be careful of getting too close or they might be grabbed, restricting their movement." | a tentacle appears near the player every 8 seconds, up to 5 on the floor; each beat spent within 3 metres of one has a 5% chance to be grabbed, and a grab takes 99% of the character's speed for 1.5 seconds before releasing that tentacle for 5 |
 * | `Famine_Wasting_Sickness` | "Enemies have a chance to inflict a stacking debuff that reduces your max HP and max mana. This debuff is permanent for the duration of the dungeon and can only be removed by defeating a floor boss." | each landed enemy blow has a 10% chance to add a stack, up to 5, and each stack takes 3% off maximum health and maximum mana; a boss's death on the floor clears them, and so does the player's own death |
 * | `Death_Mortal_Decay` | "The Death cataclysm introduces an affliction of mortal decay, gradually sapping the player's life force as they progress through the dungeon. To counter this, the player must give death his due souls by reaping enemies to temporarily slow the effect of the affliction." | health drains by 0.1% of the maximum a second for each floor of depth, up to 1% a second; a creature the player kills halves that for 5 seconds |
 *
 * `docs/DECISIONS.md` carries the judgements these needed. FOUR ARE THE FIRST
 * TWO RULES', dated 2026-09-11: that a floor's share is taken as a Less
 * multiplier on the finished maximum rather than as a negative increase; that
 * floor 1 already counts; that Dehydration stops at 60% although its row states
 * no cap; and that "maximum resource" means maximum mana.
 *
 * EIGHT MORE ARE SLICE 2'S, dated 2026-09-12, because its two rows between them
 * state one number -- Forced March's three seconds -- and nothing else. Seven of
 * the eight are numbers: what a stack costs a second, how often one is added,
 * the most stacks Forced March reaches, the walk one point of resistance costs,
 * the most The Nihil's Embrace takes, the size of the reward a cleanse grants,
 * and how long it lasts. The eighth is which rung of the rarity ladder a cleanse
 * needs, where a Boss counts and a Herald deliberately does not.
 *
 * ONLY SIX OF THE SEVEN NUMBERS ARE CONSTANTS HERE. How often a stack is added
 * is one a second, and it lives in the shape of `ForcedMarchStacksAfter` -- one
 * stack plus one for each whole second past the threshold -- rather than in a
 * constant of its own.
 *
 * THE EDICT OF SILENCE ADDED NONE, dated 2026-09-14, AND THAT IS THE POINT OF
 * ITS ENTRY. It is the only row of the four built in this pass to state its own
 * numbers, so its entry records a reading and two rulings instead: what "sweeps
 * the dungeon" was taken to mean and why that reading has an expiry, and why its
 * clock alone survives the stairs. Issue #1786.
 *
 * FIVE MORE ARE GRASPING TENTACLES', dated 2026-09-14, and its row states no
 * number either: how many a floor carries, the chance a beat inside a reach is
 * grabbed, how long a grab holds, how long before the same tentacle may grab
 * again, and how much speed a grab takes. Three further figures it uses are
 * BORROWED rather than chosen -- the reach, the appearance distance and the
 * cadence -- and that entry says which is which. It also records the two
 * readings of "grabbed" and why a third shape was built instead. Issue #1786.
 *
 * THREE MORE ARE WASTING SICKNESS'S, dated 2026-09-13, and its row states no
 * number either: the chance a landed blow inflicts a stack, what one stack takes
 * off both maximums, and the most stacks. That entry also records why stacks are
 * allowed at all for a debuff an enemy puts on the player, and which of the two
 * readings of "a floor boss" was taken. Issue #1786.
 *
 * FOUR MORE ARE MORTAL DECAY'S, dated 2026-09-13, and its row states no number
 * either: how much faster the decay runs per floor of depth, the fastest it
 * runs, how much a kill takes off it, and how long that lasts. Issue #1786.
 *
 * THREE MORE ARE SLICE 5'S, dated 2026-09-12, and Death's Embrace's row states
 * no number either: what one stack takes off healing, the most stacks it
 * reaches, and how long a stack takes to arrive. All three are constants here.
 * The first two have a published range to sit inside -- Path of Exile's map
 * modifiers run 10% to 60% less recovery -- and the third has no precedent in
 * any game found.
 *
 * A PLAIN CLASS OF STATICS OVER PLAIN STRUCTS, the shape
 * `FCataclysmDungeonFloorRules` and `UCataclysmDungeonModifierRules` already
 * use, for the reason they give: the automation tests run with `-nullrhi`, and a
 * rule that can be called with numbers typed by hand can be checked at every
 * floor from 1 to 150 without building one.
 */
UCLASS()
class CATACLYSM_API UCataclysmDungeonModifierEffects : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The row keys of the modifiers built here. */
	static const TCHAR* StarvationKey;
	static const TCHAR* DehydrationKey;
	static const TCHAR* ForcedMarchKey;

	/**
	 * The row that rains fireballs and leaves burning ground. Issues #1605, #41.
	 *
	 * BUILT SINCE 2026-10-01, WHEN THE FIREBALL WAS ADDED. A fireball is lobbed onto a point near the player on a
	 * cadence and the patch is placed where it lands, `InfernalRainFireballFallSeconds` later. The patch carries the
	 * row's own Cataclysm type so one of the player's eight resistances meets it, and burns for the ten seconds the
	 * row states. The fireball deals nothing and is coloured by the row's type through an `Element.` tag: there is no
	 * Fire element among the eight. Issue #1699.
	 *
	 * "IN COMBAT ZONES" IS READ AS "NEAR THE PLAYER", because the game has no
	 * combat-zone concept to bind to. `ECataclysmFloorLayout::Arena` is a floor's
	 * whole shape rather than a region inside one, and nothing tracks where
	 * fighting is happening. `docs/DECISIONS.md` records that as a judgement.
	 *
	 * AN EARLIER VERSION OF THIS COMMENT SAID THE KEY WAS DELIBERATELY ABSENT
	 * FROM `KeysWithARule`, and that was true while the rule was unwritten. It is
	 * in that list now, and the two move together: `EveryRuleNamesARowOfTheTable`
	 * walks the list and asks the state, `EveryRowWithSomethingBuiltIsInTheRuleList`
	 * walks the table and asks the list, so a half-done edit fails.
	 */
	static const TCHAR* InfernalRainKey;
	static const TCHAR* NihilsEmbraceKey;
	static const TCHAR* DeathsEmbraceKey;
	static const TCHAR* FieldMedicKey;

	/**
	 * Mortal Decay: "The Death cataclysm introduces an affliction of mortal
	 * decay, gradually sapping the player's life force as they progress through
	 * the dungeon. To counter this, the player must give death his due souls by
	 * reaping enemies to temporarily slow the effect of the affliction."
	 * Issues #1786 and #41.
	 *
	 * "AS THEY PROGRESS THROUGH THE DUNGEON" IS THE FLOOR NUMBER AND NOT THE
	 * WALK, AND THAT IS A READING OF A STANDING RULE RATHER THAN A NEW
	 * JUDGEMENT. `CLAUDE.md`: "Depth and reward are the same axis. Depth and
	 * time are not, once a player has invested in separating them ... Resolve
	 * timers scale with depth and never with the walk time, for that reason."
	 * `FCataclysmDungeon::Floors` is the depth and `FCataclysmDungeon::WalkDays`
	 * is the walk cost. A decay keyed to the distance walked would let a player
	 * who had bought faster walking take less of it at the same depth, which
	 * inverts what the row is for.
	 *
	 * THE SECOND RULE HERE THAT TAKES HEALTH RATHER THAN MOVING A STAT, after
	 * Forced March. So it needs no field on `FCataclysmPlayerFloorEffects` and
	 * appears in neither `StatModifiersFor` nor `Describe`.
	 */
	static const TCHAR* MortalDecayKey;

	/**
	 * Wasting Sickness: "Enemies have a chance to inflict a stacking debuff that
	 * reduces your max HP and max mana. This debuff is permanent for the
	 * duration of the dungeon and can only be removed by defeating a floor
	 * boss." Issues #1786 and #41.
	 *
	 * THE FIRST RULE IN THIS FILE THAT READS A BLOW LANDING ON THE PLAYER.
	 * `UCataclysmCombatEvents::OnHit` has announced every blow since issue
	 * #41's slice 4 and nothing outside the tests listened to it; this row is
	 * its first production listener. The announcement was not built here.
	 *
	 * IT HAS TWO REMOVAL ROUTES AND THE ROW STATES ONE. The row names the floor
	 * boss. `docs/DECISIONS.md` of 2026-09-10 adds the other: the project owner
	 * ruled that anything lasting only for a dungeon ends at the player's death,
	 * "since in the real game that dungeon would resolve on death and you
	 * wouldn't respawn in it", and named this row as one of the five it covers --
	 * under its old name, `Famine_Withering_Touch`, which the dungeon side
	 * stopped using on 2026-09-13.
	 *
	 * "A FLOOR BOSS" IS `ACataclysmDungeonGameMode::DiedAsAFloorsBoss`: a Gatekeeper,
	 * the creature the game places as a floor's boss, or any creature at the Boss
	 * rung. Ruled by the coordinating session under the owner's delegation,
	 * 2026-09-23, replacing the judgement of 2026-09-14 that it was any creature at
	 * the Boss rung alone. That judgement rested on nothing marking the creature at a
	 * floor's exit; the Gatekeeper draws its rung like every creature, so it made the
	 * cure a 1% draw per creature.
	 */
	static const TCHAR* WastingSicknessKey;

	/**
	 * Grasping Tentacles: "Void tentacles appear all over the dungeon. The player
	 * will have to be careful of getting too close or they might be grabbed,
	 * restricting their movement." Issues #1786 and #41.
	 *
	 * A GRAB IS AN EVENT AND NOT A PLACE THE PLAYER IS STANDING, which is the
	 * ruling this rule was built to. "Grabbed" has two plain readings and neither
	 * is clean: rooted in place fits the word and nothing in the game implements
	 * a root, while slowed-while-inside-a-reach is entirely buildable and would
	 * make this row a near-duplicate of `Void_Singularity_Wells`, whose own row
	 * already says "slowing movement by 40%". So a grab takes hold on a chance,
	 * lasts a few seconds, RELEASES, and that tentacle cannot grab again for a
	 * while. The coordinating session ruled on 2026-09-14; `docs/DECISIONS.md`
	 * carries both readings.
	 *
	 * NINETY-NINE PER CENT AND NOT A NEW STATE. `UCataclysmStatPipeline::
	 * LessMultiplierFloor` is -99, so the strongest single reduction the pipeline
	 * allows takes a 4.0 metre-a-second character to 0.04 -- held in place, while
	 * still able to attack. That difference is exactly what separates "restricting
	 * their movement" from `Debuff_Stun`, which stops the target acting at all.
	 *
	 * AND DELIBERATELY NOT THE STATUS EFFECT PATH. `UCataclysmSkillEffects::
	 * ApplyNamedEffect` SUBTRACTS a flat value clamped against the attribute's own
	 * value, so a magnitude against a speed of 4.0 leaves a character standing
	 * still with nothing to lift it. `FCataclysmPlayerFloorEffects::
	 * MovementSpeedLessPercent` records that for Singularity Wells, and it is why
	 * `Debuff_Cripple` is the wrong instrument here as well.
	 *
	 * THE SPAWN NEEDED NO NEW CODE, AND ISSUE #1786 SAYS OTHERWISE. That issue
	 * reports this row as needing one new function because `ACataclysmTerrain`
	 * has no floor-lasting spawn. True of that class -- its kinds are None, Pit
	 * and Wall -- and beside the point: `ACataclysmGroundZone::SpawnForTheFloor`
	 * does exactly this and already has two production users, Singularity Wells
	 * and Withered Ground.
	 */
	static const TCHAR* GraspingTentaclesKey;

	/**
	 * Edict of Silence: "Every 90 seconds, a divine silence sweeps the dungeon
	 * for 15 seconds, preventing all skill usage. Only basic attacks function
	 * during this period." Issues #1786 and #41.
	 *
	 * THE ONLY ROW OF THE FOUR BUILT IN THIS PASS THAT STATES ITS OWN NUMBERS.
	 * Ninety and fifteen are the row's, so neither is a judgement, and
	 * `tools/tests/test_dungeon_modifier_rules_are_the_rows.py` fails if the row
	 * stops saying either.
	 *
	 * THE MECHANISM IT NEEDS WAS ALREADY BUILT, AND ISSUE #1786 SAYS OTHERWISE.
	 * That issue flagged this row rather than scheduling it, for needing "a
	 * floor-wide timed on and off cycle that no existing rule has". Both halves
	 * of such a cycle exist and are each used three times in this file: a cadence
	 * counted on the beat, as Infernal Rain, Singularity Wells and Grasping
	 * Tentacles do, and a world-time stamp that expires, as The Nihil's Embrace's
	 * reward, Mortal Decay's slow and a tentacle's grab do. This row is the two
	 * together.
	 *
	 * AND THE LOCK ITSELF NEEDED NOTHING. `UCataclysmSkillTemplate::
	 * CanActivateAbility` already refuses every skill outside the Basic Attack
	 * slot while `UCataclysmSkillSlots::LockedStat` is above zero, and it skips
	 * the check for that slot UNCONDITIONALLY. The row's second sentence -- "Only
	 * basic attacks function during this period" -- is that exemption, already
	 * written.
	 *
	 * UNSCOPED, WHICH IS WHAT "ALL SKILL USAGE" MEANS AND WHAT SEPARATES THIS
	 * FROM THE TWO ENCHANTMENTS THAT USE THE SAME STAT. The lock is read through
	 * `StatForSkill` with the skill's own tags, so a value carrying
	 * `RequiredTags` reaches only skills that match. The two enchantment rows in
	 * `game/Data/EnchantmentEffects.csv` are scoped to one slot each, under a
	 * condition the player controls; this one carries no tags and no condition.
	 *
	 * "SWEEPS THE DUNGEON" IS BUILT AS THE FLOOR THE PLAYER STANDS ON, AND THAT
	 * READING HAS A STATED EXPIRY RATHER THAN BEING A JUDGEMENT THAT STANDS FOR
	 * EVER. Only one floor exists at a time -- a floor is built on arrival and
	 * `UCataclysmFloorContents::ClearTheFloor` empties it on leaving -- so "every
	 * floor at once" and "this floor" are indistinguishable today, and the second
	 * costs no state nothing can observe. `docs/DECISIONS.md` records that a
	 * change which keeps floors alive has to revisit it.
	 *
	 * THE CLOCK IS THE ONE PLACE THE TWO READINGS DIFFER IN PLAY, AND IT CARRIES
	 * ACROSS THE STAIRS FOR THAT REASON. Every other beat-driven rule here
	 * forgets its clock when the floor changes. This one does not: a player who
	 * descended every eighty seconds would otherwise never be silenced at all,
	 * and the row says the silence sweeps the dungeon rather than the floor.
	 */
	static const TCHAR* EdictOfSilenceKey;

	/**
	 * Three Divine Edicts, rows since 2026-10-22 (G7b): the Edict of Temperance, "healing the player receives is
	 * halved, and life leech does nothing"; the Edict of Patience, "every cooldown takes 50% longer"; and the Edict of
	 * Stillness, "using one [a movement skill] slows the player by 40% for 3 seconds". `docs/Cataclysm_GDD_v2.md`,
	 * Heaven's Wrath, the Edict table.
	 *
	 * EACH IS STRONGER IN AN ASCENDANT, by `ACataclysmDungeonGameMode::EdictStrengthHere`, up to its cap, ruled by the
	 * coordinating session on 2026-10-22 under the owner's delegation and written into the design beside the 10% rule:
	 * Temperance withholds at most 90% of healing, and its life leech removal does not scale; Patience has no cap;
	 * Stillness slows by at most 90%, and its 3 seconds do not scale. Everywhere else each is at its base strength.
	 *
	 * TEMPERANCE AND PATIENCE ARE PER-FLOOR, written by `PlayerEffectsFor`; STILLNESS IS ON THE BEAT, written by the
	 * game mode. Each has a field of its own in `FCataclysmPlayerFloorEffects`, and the fields say why.
	 */
	static const TCHAR* EdictOfTemperanceKey;
	static const TCHAR* EdictOfPatienceKey;
	static const TCHAR* EdictOfStillnessKey;

	/**
	 * The last three Divine Edicts, rows since 2026-10-23 (G7c): the Edict of Abstinence, "a quarter of a skill's mana
	 * cost is also taken from health"; the Edict of Vigil, "standing still for 3 seconds calls a smite on that spot for
	 * 10% of the player's maximum health, with the usual telegraph"; and the Edict of Humility, "a critical strike deals
	 * no extra damage". `docs/Cataclysm_GDD_v2.md`, Heaven's Wrath, the Edict table.
	 *
	 * EACH SCALES ITS ONE NUMBER IN AN ASCENDANT UP TO ITS CAP, the design's beside the 10% rule: Abstinence takes at
	 * most 100% of the mana cost from health; Vigil smites for at most 50% of maximum health, its 3 seconds fixed;
	 * Humility does not scale. Everywhere else each is at its base strength.
	 *
	 * ABSTINENCE AND HUMILITY ARE PER-FLOOR, written by `PlayerEffectsFor` on fields of their own; VIGIL IS ON THE BEAT,
	 * `ACataclysmDungeonGameMode::StepEdictOfVigil`, which marks the spot with Wings of the Host's telegraph.
	 *
	 * THE PUNISHING EDICTS A PLAYER BREAKS -- Abstinence's payment, Vigil's smite being called, Stillness's slow and
	 * Patience's longer cooldown -- EACH WAKE AN ANGELIC WARDEN, ruled 2026-10-23:
	 * `ACataclysmDungeonGameMode::NoteDivineLawViolated`. Humility, like Silence and Temperance, forbids and cannot be
	 * broken. Tithe is not counted: paying it ends the floor.
	 */
	static const TCHAR* EdictOfAbstinenceKey;
	static const TCHAR* EdictOfVigilKey;
	static const TCHAR* EdictOfHumilityKey;

	/**
	 * Artillery Strike: "Every 30 seconds, a massive red circle appears on the
	 * ground. A powerful artillery strike will land in that circle, dealing
	 * massive damage to everything inside. Enemies and players can be hit,
	 * creating a strategic element of using the enemy's own weapons against
	 * them." Issues #1820 and #41.
	 *
	 * THE ROW STATES ONE NUMBER AND THIS RULE CHOOSES THREE. Thirty seconds is
	 * the row's. The warning, the radius and the damage are not in it; each is
	 * recorded as a judgement in `docs/DECISIONS.md` with what it was derived
	 * from.
	 *
	 * "ENEMIES AND PLAYERS CAN BE HIT" IS THE ONLY CLAUSE THAT NEEDED ANYTHING
	 * UNUSUAL, and what it needed already existed:
	 * `UCataclysmTargeting::FindEveryoneInLine` finds whatever is standing in a
	 * place rather than only the other side. `ACataclysmGroundZone` chooses
	 * between that and `FindEnemiesInLine` on its own `bBurnsEveryone`, and this
	 * rule asks the same question directly, because the circle it places deals
	 * no damage of its own and a flag on a harmless zone would decide nothing.
	 */
	static const TCHAR* ArtilleryStrikeKey;

	/**
	 * Hallowed Groundfall: "Angelic artillery bombards random areas every 30
	 * seconds, leaving consecrated craters that burn players and empower
	 * enemies." Issues #1820 and #41.
	 *
	 * TWO THINGS IN ONE ROW AND BOTH ARE BUILT. The craters are burning ground,
	 * which `Demonic_Infernal_Rain` already places; the empowerment is
	 * `Status.Buff.Commander`, which `ACataclysmEnemyCharacter` already reads as
	 * twenty percent more movement and attack speed. NOTHING NEW WAS INVENTED
	 * FOR EITHER HALF.
	 *
	 * "EMPOWER" IS READ AS THE BUFF THE GAME ALREADY HAS, which is the same
	 * argument `UCataclysmEnemyModifiers` makes where it rallies allies: "THE
	 * COMMANDER BUFF, WHICH ALREADY EXISTS AND ALREADY SAYS THIS ... A second
	 * buff meaning the same thing would be two names for one effect." The row
	 * names no stat, so nothing here chooses one.
	 *
	 * THE CRATER BURNS THE PLAYER AND THE BEAT EMPOWERS THE CREATURES, which is
	 * two different questions asked of two different sides. The zone's own sweep
	 * finds the hazard source's enemies, which is the player; the beat asks for
	 * the PLAYER's enemies, which is everything else. That is why neither half
	 * needs a flag and why a creature is never burned by a crater it is standing
	 * in.
	 */
	static const TCHAR* HallowedGroundfallKey;

	/**
	 * Spore Clouds: "Enemies have a chance to release spores on death that
	 * poison the player." Issues #1820 and #41.
	 *
	 * THIS RULE STATES NO FIGURE FOR THE POISON AND THAT IS THE POINT. It applies
	 * `DoT_Poison` from `game/Data/StatusEffects.csv`, whose own row says 20
	 * damage a second for 8 seconds, one stack -- read through
	 * `UCataclysmSkillEffects::NumbersForEffectTag` rather than copied here, so
	 * the rule and the data cannot drift apart.
	 *
	 * THIS IS THE FIRST THING IN THE GAME THAT APPLIES POISON. Measured
	 * 2026-09-14: outside `game/Source/Cataclysm/Tests/`, the only mention of
	 * `DoT_Poison` in the module is the line in `CataclysmAilments.cpp` that
	 * names it and its keyword tag. So this rule has no applier to copy, and
	 * `NumbersForEffectTag` is how it reads the row instead.
	 *
	 * THE POISON ROW CALLS ITSELF "A player-applied effect" AND THAT DESCRIBES
	 * WHO USUALLY APPLIES IT RATHER THAN WHO MAY. `DoT_Burn`'s row opens with the
	 * same sentence and then names an enemy modifier that applies it to the
	 * player, Hellfire Aura, and that is real code:
	 * `UCataclysmEnemyModifiers::AuraStep` calls `ApplyBurn` with an enemy as
	 * the instigator. A sibling row already reads that way, so this one may.
	 * The row named Infernal Brand as well until issue #1538; the brand applies
	 * no Burn, so its name was dropped.
	 *
	 * THE POISON ROW ALSO NAMES "the Toxic Trail enemy modifier" AND NOTHING IN
	 * `game/Source` IMPLEMENTS IT, so that sentence is not evidence of anything
	 * and is not cited as such here. That gap is issue #1832's subject, not this
	 * rule's.
	 *
	 * A SECOND, PESTILENCE-FLAVOURED POISON WOULD BE TWO NAMES FOR ONE EFFECT,
	 * which is the argument `UCataclysmEnemyModifiers` already makes about the
	 * Commander buff.
	 */
	static const TCHAR* SporeCloudsKey;

	/**
	 * Hellfire: "Enemies have a chance to explode in hellfire when killed."
	 * Issues #1820 and #41.
	 *
	 * THIS RULE STATES NO DAMAGE FIGURE, AND THAT IS COPIED FROM AN EXPLOSION THE
	 * GAME ALREADY HAS. `UCataclysmEnemyModifiers::InfernalBrand` explodes a
	 * creature and works out the damage as that creature's own `AttackDamage`
	 * attribute times a count of hits, under the comment "Read off the creature
	 * rather than written here, so a Herald's brand is a Herald's brand". The same
	 * reading here means a deeper floor's creatures explode harder with no scaling
	 * code, because the game mode already gives each creature kind its damage when
	 * it spawns them.
	 *
	 * A CREATURE WITH NO ATTACK DAMAGE EXPLODES FOR NOTHING, and that is correct
	 * rather than a fault. `ACataclysmEnemyCharacter::StartingAttackDamage` is 0
	 * by default -- its own comment says "Zero means it deals nothing" -- and
	 * Infernal Brand guards the same case with an early return.
	 *
	 * IT IS A BLOW AND NOT AN AILMENT, WHICH IS WHAT SEPARATES IT FROM
	 * `Pestilence_Spore_Clouds`. That row names an ailment -- "spores ... that
	 * poison the player" -- and applies `DoT_Poison`; this row names an explosion
	 * and says nothing about a lasting effect. Reading this one as an ailment too
	 * would make the two rows the same rule under two names.
	 */
	static const TCHAR* HellfireKey;

	/**
	 * Brand of the Aggressor: "Hitting an enemy applies a stack of 'Brand' to
	 * you. At 20 stacks, you erupt in a fire nova that deals 20% of your max HP
	 * to you and nearby allies." Issues #1820 and #41.
	 *
	 * THE ROW STATES BOTH OF ITS NUMBERS, so this rule judges neither. Twenty
	 * stacks and twenty percent of maximum health are read off the sentence.
	 *
	 * THAT IS NOT UNIQUE AND THE FIRST DRAFT OF THIS COMMENT SAID IT WAS.
	 * Measured across the seventeen rows built before this one:
	 * `Famine_Starvation` states two ("reduced by 3%. Up to 60%") and
	 * `Celestial_Edict_of_Silence` states two ("Every 90 seconds ... for 15
	 * seconds"). What IS true is narrower and worth the line: the only figure
	 * this rule decides is the nova's radius, which is one fewer than
	 * `Demonic_Hellfire` below it and one fewer than `Pestilence_Spore_Clouds`,
	 * each of which had to answer a "chance" the table left open.
	 *
	 * IT IS THE PLAYER'S OWN BLOW THAT BRANDS, WHICH IS THE OPPOSITE WAY ROUND
	 * FROM `Famine_Wasting_Sickness`. That row counts stacks when a blow lands ON
	 * the player and its listener tests `Notice.Target`; this row counts them
	 * when the player's blow lands on a creature, so its listener tests
	 * `Notice.Attacker`. Everything else about the two counts is the same shape.
	 *
	 * THE NOVA REACHES THE PLAYER AND THEIR ALLIES AND NOT THE CREATURES, which
	 * is the row's own wording -- "to you and nearby allies" -- and the opposite
	 * of `Demonic_Hellfire` above, whose row names nobody and therefore catches
	 * everyone.
	 */
	static const TCHAR* BrandOfTheAggressorKey;

	/**
	 * Fungal Overgrowth: "Killing enemies creates mushrooms. Stepping on them
	 * grants either a 50% speed boost or a 50% slow." Issues #1820 and #41.
	 *
	 * BOTH OF ITS FIGURES ARE THE ROW'S, so this rule judges neither share. What
	 * it does judge is named beside each constant: how wide a mushroom is, how
	 * often each kind comes up, how long one lasts, and what colour each is
	 * drawn in.
	 *
	 * PLACED BY A DEATH AND READ BY THE BEAT, WHICH IS WITHERED GROUND'S SHAPE
	 * EXACTLY. That rule leaves a patch where a creature dies and asks on each
	 * beat whether the player is standing on one. This one does the same and
	 * differs in two ways: it places one of TWO kinds, and one of the two helps
	 * the player.
	 *
	 * THE FIRST RULE HERE THAT CAN HELP, WHICH IS A STATEMENT ABOUT DUNGEON
	 * RULES AND NOT ABOUT THE STRUCT. `FCataclysmPlayerFloorEffects::
	 * ResistanceMorePercent` already raises a player stat for The Nihil's
	 * Embrace, so the machinery is not new; what is new is a modifier whose own
	 * row offers the player something. Every other built row costs them
	 * something or costs them nothing.
	 *
	 * THE TWO KINDS LOOK DIFFERENT AND THE ROW DOES NOT SAY WHICH IS WHICH. A
	 * player meeting their first mushroom on a floor is guessing, and after they
	 * step on one they know that colour for the rest of the dungeon. That is the
	 * reading of "either ... or" this rule takes: a gamble that turns into
	 * knowledge, rather than a coin flip repeated for ever.
	 */
	static const TCHAR* FungalOvergrowthKey;

	/**
	 * Which element's colours each kind of mushroom is drawn in.
	 *
	 * A JUDGEMENT. The row says the two kinds exist and says nothing about how
	 * either looks.
	 *
	 * THE PAIR WAS MEASURED RATHER THAN PICKED BY EYE. Of the 28 pairs of rows
	 * in `game/Data/ElementVisuals.csv`, Celestial and Void are the second
	 * furthest apart by plain distance between their primary colours (0.96) and
	 * the second furthest by a luminance-weighted one (0.58), and they are the
	 * furthest-apart pair that does not use Demonic. Measured 2026-09-14 by
	 * comparing every pair in that file.
	 *
	 * DEMONIC IS EXCLUDED DELIBERATELY, which is why the furthest pair overall
	 * -- Death and Demonic -- is not this one. Demonic red is the colour every
	 * `Demonic_Infernal_Rain` patch is drawn in, and that is burning ground a
	 * player must get off. A mushroom in that colour would tell them the
	 * opposite of what it does, whichever kind it was.
	 *
	 * NEITHER NAME MEANS ANYTHING HERE BEYOND THE COLOUR, and that is worth
	 * stating because both are damage types. A mushroom deals no damage at all,
	 * so nothing ever asks what element it is: `ACataclysmGroundZone::Sweep`
	 * returns early on a zone with no damage and no curse, and the damage type a
	 * blow is met by comes from the zone's OWNER in any case. See
	 * `ACataclysmGroundZone::DrawnAsType`.
	 *
	 * NEITHER COLOUR PROMISES ANYTHING EITHER, and that was checked rather than
	 * assumed. `Celestial_Hallowed_Groundfall` leaves craters that burn the
	 * player, so gold is not the game's colour for safety; both Void rows that
	 * place a zone slow the player, which happens to agree with the slow
	 * mushroom but is not a convention anything else relies on. The two colours
	 * are here to differ from each other.
	 */
	static const TCHAR* FungalOvergrowthBoostDrawnAs;
	static const TCHAR* FungalOvergrowthSlowDrawnAs;

	/**
	 * Illusory Enemies: "Some enemies are illusions. They look and act like real
	 * enemies but do no damage." Issues #1820 and #41.
	 *
	 * THE SMALLEST RULE IN THIS FILE, AND THAT IS A PROPERTY OF THE GAME RATHER
	 * THAN OF THE ROW. Every route by which a creature damages the player takes
	 * its figure from one attribute, `attack_damage`, on that creature -- the
	 * basic attack, every creature ability, every creature projectile, the
	 * Hellhound's burning lane, the Gatekeeper's burning ground, and the
	 * exploding brand a creature modifier grants. Measured 2026-09-14 by reading
	 * all 30 damage-apply call sites in the 133 non-test source files of
	 * `game/Source/Cataclysm`. So "do no damage" is one number.
	 *
	 * THE ROW STATES NO FIGURE AT ALL. "Some" is the only quantity in it, and
	 * `IllusoryEnemiesSharePercent` below is this rule's own judgement.
	 *
	 * IT CHANGES NOTHING ELSE ABOUT A CREATURE, which is the row's own sentence
	 * -- "they look and act like real enemies". An illusion has its kind's
	 * health and armour, is drawn and animated as its kind, chases and attacks as
	 * its kind, takes blows, dies, announces its death, and is worth what its
	 * kind is worth. Only the damage its attacks carry is zero.
	 *
	 * SO `Demonic_Hellfire` ON AN ILLUSION EXPLODES FOR NOTHING, and that is the
	 * zero working rather than a case anybody wrote. That rule's explosion is the
	 * dying creature's own attack damage multiplied by a count, and it refuses at
	 * zero. A floor carrying both rules needs no code that knows about both.
	 *
	 * TWO THINGS STILL REACH THE PLAYER FROM AN ILLUSION AND THE ROW PERMITS
	 * BOTH. The Abyssal Warden's aura strips two resistances through a status
	 * effect that deals no damage, and a status effect carrying a
	 * `FlatDamagePerTick` would not scale with attack damage at all. No creature
	 * applies one of the second kind today -- the resistance strip is the only
	 * status effect any creature applies -- so the row holds as written. Said
	 * here because it is a fact about today and not a law.
	 */
	static const TCHAR* IllusoryEnemiesKey;

	/**
	 * Holy Repercussions: "Enemies have a chance to retaliate with radiant
	 * bursts upon being hit, dealing damage in an area and inflicting 'Judgment'
	 * (a stacking debuff that increases holy damage taken)." Issues #1820 and
	 * #41.
	 *
	 * THE ROW STATES NO FIGURE AT ALL -- not the chance, the damage, the reach,
	 * the cap, or what a stack is worth. All five are judgements and each is
	 * named beside its constant, with the precedent it follows or the absence of
	 * one. `docs/DECISIONS.md` carries the same five.
	 *
	 * IT IS THE PLAYER'S BLOW THAT PROVOKES IT, which is Brand of the
	 * Aggressor's direction and the opposite of Wasting Sickness's. "upon being
	 * hit" is the creature being hit, so the listener tests that the player is
	 * the attacker and a creature is the target.
	 *
	 * THE BURST IS THE CREATURE'S OWN AND REACHES THE PLAYER, which is why it
	 * asks `FindEnemiesInSphere` with the creature as instigator: a creature's
	 * enemies are the player's side. `Demonic_Brand_of_the_Aggressor` asks
	 * `FindAlliesInSphere` because its row names the player's own side, and
	 * `Demonic_Hellfire` asks `FindEveryoneInLine` because its row names nobody.
	 * Three rows, three searches, each read off its own sentence.
	 *
	 * AN ILLUSION RETALIATES FOR NOTHING, and no code here knows that. The burst
	 * is the creature's own attack damage, `Chaos_Illusory_Enemies` makes that
	 * zero, and `ApplyDirectDamage` of nothing is nothing. A floor carrying both
	 * rows needs nothing written for the pair.
	 */
	static const TCHAR* HolyRepercussionsKey;

	/**
	 * Which resistance Judgment lowers.
	 *
	 * THE ROW'S OWN WORD. "increases holy damage taken" -- holy is Celestial in
	 * this game's vocabulary, which is the Cataclysm type this row belongs to,
	 * so the row and its own column agree.
	 *
	 * A DAMAGE TYPE AND NOT A STAT NAME. `UCataclysmItemModifiers::
	 * ResistanceStatFor` builds `resistance_celestial` from it, which is the
	 * same call `StatModifiersFor`'s all-resistance loop makes, so a damage type
	 * renamed in the design workbook moves this with it rather than leaving a
	 * stat name nothing writes.
	 */
	static const TCHAR* HolyRepercussionsResistance;

	/**
	 * Leech Spores: "When you kill an enemy, a cloud of Leech Spores explodes
	 * from their corpse. If you come into contact with the spores, a small
	 * portion of your health is drained and used to heal any enemies within a
	 * 10-meter radius." Issues #1820 and #41.
	 *
	 * THREE THINGS ABOUT IT WERE DECIDED BEFORE THIS RULE EXISTED, and none is
	 * a judgement made here. `docs/DECISIONS.md` records, for the change that
	 * built `ACataclysmGroundZone::SpawnForTheFloor`, that this row is one of the
	 * hazards that "state no duration at all" and so lasts the floor; that the
	 * floor hazard source owns its cloud, because a hazard placed "from their
	 * corpse" cannot be owned by a creature that is already dead; and that it
	 * acts differently on the player and on creatures.
	 *
	 * ONE READING IN THAT RECORD IS SUPERSEDED FOR THIS ROW. It grouped Leech
	 * Spores with hazards acting on "creatures standing in the same patch". The
	 * row's own words are "any enemies within a 10-meter radius", and a cloud is
	 * 300 cm in radius, so the two name different creatures. The row's words win;
	 * the grouping was a summary of a family of rows, not a reading of this one.
	 *
	 * A DRAIN AND NOT A BLOW. The player's health is taken through
	 * `UCataclysmSkillEffects::ReduceHealthDirectly`, which no armour, resistance
	 * or evasion reduces and which is NOT announced as a hit -- so a floor
	 * carrying a rule that listens for blows does not count the drain as one.
	 * `War_Forced_March` and `Death_Mortal_Decay` take health the same way.
	 *
	 * HEALTH MOVES AND NONE IS CREATED. What heals the creatures is what
	 * actually left the player, measured before and after, which is less than
	 * the share asked for when the player has less health than that share. The
	 * creatures divide it equally; a creature already at its maximum takes its
	 * share and wastes it, because `UCataclysmRegeneration::TopUp` caps there.
	 */
	static const TCHAR* LeechSporesKey;

	/**
	 * Blood Altar: "Slaying enemies contributes to the blood altar. The altar sends
	 * out damaging pulses that grow stronger with the number of enemies slain."
	 * Issues #1820 and #41.
	 *
	 * EVERY CREATURE DEATH ON THE FLOOR FEEDS IT, including deaths the player did
	 * not cause. "Slaying enemies" names no killer, which is the rule
	 * `docs/DECISIONS.md` records for Fungal Overgrowth's "Killing enemies" and
	 * Withered Ground's "on death". That is the OPPOSITE of Leech Spores above,
	 * whose row says "When you kill an enemy" and so counts only the player's kills.
	 *
	 * ONE ALTAR A FLOOR, ON THE EXIT CELL, which is where the stairs are placed.
	 * Nothing is drawn at the altar's centre, so "at" and "beside" the stairs are
	 * the same place. It is marked by a ring lasting the floor.
	 *
	 * A PULSE REACHES THE PLAYER ANYWHERE ON THE FLOOR, since issue #2855 ("The altar
	 * sends out damaging pulses"). Until then it reached only the ring around the
	 * stairs, and in play it never found the player.
	 *
	 * A PULSE HITS THE PLAYER'S PAWN AND NOTHING ELSE. A pulse that struck creatures
	 * could kill them, and every death it caused would make the next pulse stronger.
	 *
	 * EVERY PULSE SAYS ONE LINE in the log, "Blood Altar: pulse on floor ...", with the
	 * deaths counted and what it sent and took, an unfed altar's included.
	 *
	 * DEMONIC DAMAGE DEALT FROM THE FLOOR, the way Artillery Strike's shell is:
	 * `ApplyDirectDamage` from the floor hazard source as an area hit. So the
	 * player's Demonic resistance applies, and a rule listening for hits sees a blow
	 * the floor dealt rather than a creature's. The pulse carries this row's type
	 * on its own delivery, as every floor rule's damage does since issue #1924.
	 */
	static const TCHAR* BloodAltarKey;

	/**
	 * Necrotic Ground: "The dungeon floor is covered in a spreading necrotic fog. The
	 * fog deals damage over time and reduces your healing effectiveness by 50% while
	 * standing in it. Enemies standing in the fog regen their health at 10%/s."
	 * Issues #1820 and #41.
	 *
	 * THE WHOLE FLOOR IS FOG FROM THE FLOOR'S FIRST BEAT. Issue #3026, the owner: "The entire floor should be
	 * covered in a necrotic fog, not some random spots here and there at the start." Until then the fog was patches
	 * that spread on a cadence, twelve at most.
	 *
	 * SO THE PLAYER IS ALWAYS IN IT, AND IT DOES TWO THINGS TO THEM. Health restored is cut by the row's 50 points,
	 * which add to Death's Embrace's in the same stat, and once a second, starting on the first beat, the fog burns
	 * for a share of maximum health as Death damage.
	 *
	 * EVERY LIVING CREATURE ON THE PLAYER'S OTHER SIDE, bosses included, regains the row's 10% of its own maximum
	 * health a second, EXCEPT ONE THAT CANNOT MOVE (issue #2334): a fog over the whole floor is one no player can lead
	 * it out of, so it would heal for good a creature a floor may need dead.
	 *
	 * DRAWN AS BANKS OF FOG LOW OVER THE WHOLE FLOOR (`ACataclysmLowFog`), taken away when the floor's rules are cleared.
	 */
	static const TCHAR* NecroticGroundKey;

	/**
	 * The row whose creatures grow stronger the longer they stay alive. Issues #1820
	 * and #41.
	 *
	 * EACH CREATURE COUNTS ITS OWN TIME ALIVE, from the first beat that finds it, and
	 * holds a stack for every `RavenousHoardSecondsPerStack` of it, up to
	 * `RavenousHoardMostStacks`. Each stack adds `RavenousHoardDamagePercentPerStack`
	 * of its own base to its attack damage. Nothing else about the creature changes,
	 * its health least of all: see
	 * `ACataclysmEnemyCharacter::SetTimeAliveDamageMultiplier`, which was called
	 * `SetFloorRuleDamageMultiplier` until Grave Tide added a second source.
	 */
	static const TCHAR* RavenousHoardKey;

	/**
	 * The row whose waves of creatures rise through the floor. Issues #1820 and #41.
	 *
	 * THE FIRST WAVE `GraveTideFirstWaveSeconds` INTO THE FLOOR AND ONE EVERY `GraveTideSecondsBetweenWaves` AFTER
	 * IT, each one creature larger than the last and each creature placed with a damage multiplier a step above the
	 * last wave's, up to `GraveTideMostWaves` waves. The creatures are of the floor's own kinds; the row's "undead"
	 * names no creature this game has.
	 *
	 * WHERE AND HOW THEY RISE, the owner's ruling of 2026-11-29 (issue #2990, "Yes, all of it (Rec.)"), after a play-test
	 * that found the tide "doesn't seem to do anything":
	 * - ON THE FLOOR'S OWN CREATURE CELLS `GraveTideNearestCm` TO `GraveTideFarthestCm` FROM THE PLAYER, OUT OF THEIR
	 *   SIGHT: a cell the player cannot see along the floor grid, or one beyond the player's sight on a dark floor.
	 *   With none hidden, the band's farthest cells. With no cell in the band, anywhere the floor would put a creature,
	 *   as before. Until then a wave stood anywhere on the floor, usually far from the player.
	 * - THEY COME FOR THE PLAYER FROM THE MOMENT THEY RISE: they notice from anywhere on the floor
	 *   (`GraveTideSightMultiplier`, the Reaper's), so they walk in.
	 * - A DEATH MARK `GraveTideRiseMarkRadiusCm` ACROSS UNDER EACH FOR `GraveTideRiseMarkSeconds`, and a log line a wave.
	 * - THE FIRST WAVE AT 10 SECONDS, so a fast floor still meets one; it was at 30 until then.
	 */
	static const TCHAR* GraveTideKey;

	/**
	 * The row whose wounded creatures turn into a rarer kind. Issues #1820 and #41.
	 *
	 * A CREATURE BELOW `VolatileEvolutionHealthPercentToMutate` OF ITS MAXIMUM HEALTH
	 * HAS `VolatileEvolutionChancePercent` ON EACH BEAT of rising
	 * `VolatileEvolutionRungsGained` rung of the rarity ladder. It rises once and never
	 * past `VolatileEvolutionHighestRung`, and rising re-reads its whole stat block and
	 * draws the modifiers its new rung carries.
	 *
	 * SO IT IS WORTH MORE WHEN IT DIES, WITH NOTHING WRITTEN TO MAKE THAT SO.
	 * `UCataclysmDropSpawner::SpawnDropsFor` and the experience grant beside it in
	 * `ACataclysmEnemyCharacter`'s death handler both read the rarity step the creature
	 * holds at the moment it dies.
	 *
	 * THE HEALTH AND ENERGY SHIELD IT HAD ARE PUT BACK AFTERWARDS.
	 * `ACataclysmEnemyCharacter::SetRarityStep` and `DrawModifiersForRarity` both end by
	 * calling `ApplyStartingAttributes`, which refills both pools, and a mutation that
	 * healed the creature would undo the work that wounded it.
	 */
	static const TCHAR* VolatileEvolutionKey;

	/**
	 * The row whose wounded creatures call two guards of their own kind. Issues #1820
	 * and #41.
	 *
	 * A CREATURE OF `RoyalGuardLowestRungThatSummons` OR ABOVE, BELOW
	 * `RoyalGuardHealthPercentToSummon` OF ITS MAXIMUM HEALTH, HAS
	 * `RoyalGuardChancePercent` ONCE of calling `RoyalGuardGuardsSummoned` creatures of
	 * its own kind, a rung above itself and never past `RoyalGuardHighestRung`.
	 *
	 * "ABOVE UNCOMMON RANKED" NAMES NO RUNG THIS GAME HAS. `game/Data/EnemyRarities.csv`
	 * is Common, Elite, Legendary, Herald, Boss and Cataclysm Boss; the only Uncommon in
	 * the game's data is the second crafting material tier in
	 * `game/Data/MaterialTiers.csv`, and gear uses a third vocabulary again. Ruled to
	 * mean every rung above the bottom one, so Elite and above. THE PROJECT OWNER HAS
	 * SINCE CHOSEN TO REWORD THE ROW to "above Common ranked", which means the same
	 * rung and leaves `RoyalGuardLowestRungThatSummons` where it is; the row's text
	 * lives in the design workbook and the reword lands in a later change.
	 *
	 * THE GUARDS ARE ORDINARY CREATURES. Each drops loot and pays experience by its own
	 * rung when it dies, from its own death handler, so a floor carrying this row is
	 * worth more than one without it. That follows from the row rather than from a
	 * choice, and the entry says so.
	 */
	static const TCHAR* RoyalGuardKey;

	/**
	 * The row where a creature the PLAYER kills can bring a greater one out of its corpse.
	 * Issues #1820 and #41.
	 *
	 * A KILL THE PLAYER MADE HAS `DemonPrinceChancePercent` OF BRINGING ONE, with no ceiling
	 * a floor since 2026-12-02 (issue #3027); a prince's own death brings none. What rises is
	 * a creature of the slain one's own kind at `DemonPrinceRung`, standing where it died,
	 * with "Demon Prince" under its bar.
	 *
	 * "A DEMONIC PRINCE" NAMES NO CREATURE THIS GAME HAS. The seven kinds a floor places
	 * are the Imp, the Hellhound, the Brute, the Abyssal Warden, the Corrupted Sentinel,
	 * the Succubus and the Gatekeeper. Ruled: the slain creature's own kind, raised to the
	 * rung below the first boss rung, until the project owner names a creature for it.
	 *
	 * THE KILL MUST BE THE PLAYER'S, OR BY SOMETHING THE PLAYER OWNS. The row says "when
	 * you slay an enemy". The killer on the death notice is the minion, trap or gadget
	 * when one of those struck the last blow, and `UCataclysmTeams::IsOwnedBy` follows its
	 * commander to the player. The project owner ruled on 2026-12-03, "All ten count",
	 * knowing this rule punishes a kill: a minion build does not avoid it. THIS SAID UNTIL
	 * THEN that the rule refused a blow dealt by a minion, which had stopped being the
	 * code when issue #1515 left only a Conduit keystone exception.
	 */
	static const TCHAR* DemonPrinceKey;

	/**
	 * The row where a disease passes from a corpse to the creature beside it, and a chain
	 * of them kills a whole group. Issues #1820 and #41.
	 *
	 * A KILL THE PLAYER MADE, ON A CREATURE CARRYING A DEBUFF THAT CAN SPREAD, HAS
	 * `EpidemicSpreadChancePercent` of putting ALL of that creature's spreadable debuffs
	 * on the nearest creature within `EpidemicRadiusMetres`. Each one that lands adds to
	 * the floor's chain; a roll that misses sets the chain back to nothing.
	 *
	 * A CREATURE CARRYING NOTHING IS NOT DISEASED AND NOTHING IS ROLLED, so the chain is
	 * left where it is rather than broken. That is a different case from a roll that
	 * misses, and the two are ruled differently on purpose.
	 *
	 * AT `EpidemicSpreadsToKill` THE CHAIN ENDS ITSELF: every creature within the same
	 * reach dies, one Plague Lord rises, and the chain goes back to nothing.
	 *
	 * THOSE ARE REAL DEATHS AND THEY PAY. The rule writes each creature's health to zero
	 * and calls `HandleDeath`, which is the pair `UCataclysmHealthDebt` uses, so the loot
	 * roll and the experience grant in the creature's own handler both run. Marking a
	 * creature dead instead would announce the death and pay nothing.
	 *
	 * "PLAGUE LORD" NAMES NO CREATURE THIS GAME HAS, so it is a creature of the last
	 * victim's kind at the same ceiling the other rules use, `EpidemicPlagueLordsPerFloor`
	 * a floor, until the project owner names one. The reading Grave Tide's "undead",
	 * Royal Guard's "Uncommon" and Demon Prince's "demonic prince" all needed.
	 */
	static const TCHAR* EpidemicKey;

	/**
	 * The row where an Elite grows on the deaths of the creatures around it. Issues
	 * #1820 and #41.
	 *
	 * A CREATURE THAT DIES WITHIN `BloodForgedChampionsRadiusMetres` OF AN ELITE FEEDS
	 * THE NEAREST ONE. At `BloodForgedChampionsDeathsPerRung` fed, that creature rises
	 * one rung of the rarity ladder and its tally starts again. It rises from
	 * `BloodForgedChampionsLowestRung` and never past `BloodForgedChampionsHighestRung`.
	 *
	 * "TRANSFORMING INTO A MINI-BOSS" IS NOT A JUDGEMENT HERE, WHICH IS WHY THIS ROW WAS
	 * CHOSEN. `ACataclysmEnemyCharacter.h` says of the rarity ladder that "Herald, at 3,
	 * is deliberately below the line -- the Abyssal Warden's reference rarity is Herald
	 * and it is a mini-boss", and elsewhere that a floor rule may reach "Herald, so a
	 * floor rule cannot make a boss out of an ordinary creature". So the row's own last
	 * words land on the ceiling the other three rules already share, and this rule needs
	 * no fifth meaning of any word.
	 *
	 * NO KILLER IS ASKED FOR, AND THAT IS DELIBERATE. Volatile Evolution, Royal Guard,
	 * Demon Prince and Epidemic all ask "did the player do this". This row does not: it
	 * says "nearby dying allies" and names no killer, so a creature killed by another
	 * creature, by burning ground, or by another floor rule feeds a champion exactly as
	 * the player's own kill does. Ruled under the project owner's delegation. A check on
	 * `Notice.Killer` here would be a fifth rule's habit carried into a row that does not
	 * have it.
	 *
	 * THE HEALTH AND ENERGY SHIELD IT HAD ARE PUT BACK AFTERWARDS, for the reason
	 * `VolatileEvolutionKey` above gives at length: `SetRarityStep` and
	 * `DrawModifiersForRarity` both end in `ApplyStartingAttributes`, which refills both
	 * pools, and a champion that healed itself every third death would undo the work the
	 * player had done on it.
	 */
	static const TCHAR* BloodForgedChampionsKey;

	/**
	 * The row where a kill of the player's may stand back up as something that hunts it.
	 * Issues #1820 and #41.
	 *
	 * A CREATURE THE PLAYER KILLS HAS `VengefulWraithsChancePercent` OF LEAVING A WRAITH
	 * of its own kind where it fell. A wraith takes
	 * `VengefulWraithsDamageReductionMore` off every hit as ONE multiplicative source,
	 * carries `VengefulWraithsIncreasePercent` more attack damage, attack speed and
	 * movement speed than its kind would, and notices a target from
	 * `VengefulWraithsSightMultiplier` times its own sight.
	 *
	 * THE ROW'S KEY IS SPELT `Death_Vengful_Wraiths`, WITHOUT THE SECOND `e`. That is the
	 * design data's spelling and the key has to match it exactly; the constants here are
	 * spelt properly. `test_every_row_key_the_rules_name_is_a_row_of_the_table` is what
	 * catches the two drifting apart.
	 *
	 * "THE ONE WHO KILLED THEM" DECIDES WHETHER A WRAITH RISES, NOT WHOM IT CHASES. The
	 * creature AI picks targets by sight and nothing in the module takes a named quarry,
	 * so a wraith does not hold a grudge against a particular actor. What the sight
	 * multiplier buys is that it notices a target from anywhere on the floor, which is
	 * what the row describes in play. So the rule asks who killed the creature, and a
	 * kill that was not the player's raises nothing at all.
	 *
	 * A KILL BY THE PLAYER'S MINION, TRAP OR GADGET RAISES ONE as the player's own kill
	 * does, with or without the Conduit keystone: the rule asks
	 * `UCataclysmTeams::IsOwnedBy(Notice.Killer, Player)`. The project owner ruled on
	 * 2026-12-03, "All ten count", which removed the floor-rule part of issue #1515.
	 */
	static const TCHAR* VengefulWraithsKey;

	/**
	 * The row where radiant ground punishes standing still and pays for it. Issues #1820
	 * and #41.
	 *
	 * A ZONE APPEARS EVERY `JudgmentZonesSecondsBetweenZones`, up to
	 * `JudgmentZonesMostZones` at once, each lasting `JudgmentZonesSeconds` and reaching
	 * `JudgmentZonesRadiusCm`. A player standing in one takes
	 * `JudgmentZonesPercentPerSecond` of their maximum health for the first second and one
	 * step more for each further second, never past `JudgmentZonesMostPercentPerSecond`.
	 * Stepping out sets that back to nothing. At `JudgmentZonesTriggersForTheBonus` the
	 * floor grants `JudgmentZonesMagicFind` on a boss kill for the rest of the floor.
	 *
	 * "HOLY DAMAGE" NAMES NO DAMAGE TYPE THIS GAME HAS -- the eight are the eight
	 * Cataclysms -- AND NOTHING HAD TO RULE ON IT. The four built zone rules read the type
	 * off the row rather than writing one, and `StepInfernalRain` says why: "a row retyped
	 * in the workbook retypes its hazard with no code change. A constant here would be this
	 * file's opinion of the data." This row's own `CataclysmType` is Celestial, so the
	 * mechanism answers the question.
	 *
	 * THE RULE DEALS THE DAMAGE AND COUNTS THE TRIGGERS, AND THE ZONE CARRIES NEITHER.
	 * A zone's damage is fixed when it is spawned and it ticks on its own second, so a rule
	 * that owned the count while the zone owned the damage would have two clocks for one
	 * figure and they could disagree by up to a second. The zone is spawned with no damage
	 * -- which issue #1701 made possible so Singularity Wells could have a well that slows
	 * without damaging -- and is the ground the player sees and stands in. So a trigger IS
	 * a tick of this rule's damage, and "five triggers" and "five seconds of damage" are
	 * the same five by construction. Ruled under the project owner's delegation.
	 *
	 * THE FIVE NEED NOT BE CONSECUTIVE. The row says "5+ times" and not "in a row", so
	 * ticks anywhere on the floor count towards the same total.
	 */
	static const TCHAR* JudgmentZonesKey;

	/**
	 * March of Progress: "Each floor, enemies damage increases by 10%. Killing the
	 * Commander in each level will increase the player's armor by 10%. If the player
	 * skips killing too many commanders, they may find they can't withstand the
	 * increasing damage." Issues #1820 and #41.
	 *
	 * THE ROW DESCRIBES A TRADE AND THE TRADE IS THE WHOLE RULE. The damage rises with
	 * the floor whatever the player does; the armour rises only for the player who goes
	 * and kills the floor's Commander. Its last sentence is the consequence of the two
	 * and not a third mechanism: a player who skips commanders keeps the rising damage
	 * and none of the armour.
	 *
	 * THE COMMANDER IS A CREATURE THIS RULE CHOOSES AND NOT A CREATURE THAT CARRIES THE
	 * COMMANDER TAG. `ACataclysmEnemyCharacter::CommanderMultiplier` makes whoever
	 * carries that tag 20% faster, and both granters give it to OTHERS, so the tag means
	 * "buffed by a commander" rather than "is a commander". One tag with two meanings is
	 * what that class's own comment forbids. The game mode holds this rule's Commander as
	 * a weak pointer instead, chosen once when the floor is populated.
	 *
	 * NOTHING ON THE CHOSEN CREATURE CHANGES. It is an ordinary creature of its kind and
	 * rung, and the floor panel is the only thing that says a Commander exists. What a
	 * player would need in order to pick it out of a crowd is issue #1997, deliberately
	 * not folded in here.
	 */
	static const TCHAR* MarchOfProgressKey;

	/**
	 * Commander's Aura: "Certain elite enemies act as commanders, providing buffs (e.g.,
	 * increased health, damage, or resistance) to nearby allies." Issues #1820 and #41.
	 *
	 * THE WORD "COMMANDER" NOW MEANS THREE DIFFERENT THINGS IN THIS GAME, AND A READER
	 * MUST GO BY THE RULE KEY RATHER THAN BY THE WORD. They are:
	 *
	 *   the Commander gameplay tag        "buffed by a commander", never "is a
	 *                                     commander". `CommanderMultiplier` makes
	 *                                     whoever holds it 20% faster, and all four
	 *                                     things that grant it give it to OTHERS.
	 *   `War_March_of_Progress`           ONE creature a floor, chosen and hunted. It
	 *                                     carries no tag and nothing on it changes.
	 *   this row                          EVERY creature at Elite or above, each
	 *                                     granting the tag to its neighbours.
	 *
	 * So a floor carrying both War rows has one creature the player must hunt and
	 * several creatures buffing their neighbours, and neither is the other. Every
	 * identifier here carries its rule's key for that reason, and the floor panel names
	 * the rule beside its count. `docs/DECISIONS.md` records the three meanings.
	 *
	 * "CERTAIN ELITE ENEMIES" IS READ AS EVERY CREATURE AT ELITE OR ABOVE. The row names
	 * no number, so "certain" is read as the rung and not as a count; ruled under the
	 * project owner's delegation. `War_Royal_Guard`'s row was reworded by the owner to
	 * "above Uncommon ranked" and this library reads that as Elite, the rung above
	 * Common, so the same reading is used here rather than a second one.
	 *
	 * THE ROW'S OWN EXAMPLES ARE NOT FOLLOWED, AND THAT IS A JUDGEMENT WITH A MEASURED
	 * REASON. It suggests "increased health, damage, or resistance"; the Commander tag
	 * raises movement speed and attack speed. The project owner decided on 2026-08-20
	 * which stats that tag covers, and excluded maximum health for a reason this row
	 * would walk straight into: an enemy's attributes are BASE values and current health
	 * does not rise with the maximum, so an ally walking in and out of an aura would lose
	 * health permanently from an effect meant to help it. "e.g." states examples rather
	 * than a requirement, and `ACataclysmEnemyCharacter` records that this tag "remains
	 * the only thing in the game that makes a creature better", so using it is the one
	 * reading that needs no new buff.
	 */
	static const TCHAR* CommandersAuraKey;

	/**
	 * The row where patches of ground refuse the player's spells. Issues #1820 and #41.
	 *
	 * A ZONE APPEARS EVERY `AntiMagicZonesSecondsBetweenZones`, up to
	 * `AntiMagicZonesMostZones` at once, each lasting `AntiMagicZonesSeconds` and reaching
	 * `AntiMagicZonesRadiusCm`. While the player stands in one, every skill they carry
	 * that is tagged `Type.Spell` is refused when pressed; stepping out gives them back.
	 *
	 * "MAGICAL ABILITIES" IS READ AS THE SKILLS TAGGED `Type.Spell`, AND NOTHING ELSE IS
	 * LOCKED. Ruled under the project owner's delegation. The row sets "magical" against
	 * "physical", and `Type.Spell` is the one tag this game's skill data uses for that
	 * split: `UCataclysmSkillEffects::IsSpell` reads it to decide whether spell damage
	 * reaches a blow. So the lock is a `skill_locked` modifier SCOPED BY `RequiredTags`
	 * to that tag, and `UCataclysmStatPipeline` judges a modifier's required tags against
	 * the skill being pressed -- the same scoping the enchantment row "your own ultimate
	 * ability is disabled" uses for `Slot.Ultimate`.
	 *
	 * WHAT THAT REACHES TODAY, MEASURED ON `game/Data/WeaponSkills.csv`. Nine skills
	 * carry `Type.Spell`, all of them Demonic wand and staff skills. The tenth designed
	 * wand or staff skill, the Demonic Staff's "Summon Imp", is untagged and stays usable
	 * in a zone: a summon is not a spell, which is the project owner's decision of
	 * 2026-09-23. The wand and staff slots of the other six Cataclysms are undesigned
	 * placeholders today, with no skill name, so no player casts them (issue #2012).
	 *
	 * A BASIC ATTACK IS NEVER LOCKED, AND NOTHING HERE HAS TO SAY SO.
	 * `UCataclysmSkillTemplate::CanActivateAbility` skips the lock check for the basic
	 * attack's slot unconditionally, for the Edict of Silence's "Only basic attacks
	 * function during this period".
	 *
	 * THE LOCK IS SHOWN SLOT BY SLOT WITH NOTHING ADDED HERE. The skill bar marks a slot
	 * locked by asking `skill_locked` with that slot's own skill tags (issue #1810, built
	 * in #1819), so inside a zone each spell's slot is marked and every other slot is not.
	 * The heads-up display's "skills locked" line needs EVERY filled slot locked, and a
	 * Demonic caster's Aura is not a spell, so it does not appear -- which is accurate.
	 * The floor panel says how many zones are standing.
	 */
	static const TCHAR* AntiMagicZonesKey;

	/**
	 * The row where a player low on mana pays for skills in health. Issues #1820
	 * and #41.
	 *
	 * "When your Mana falls below 10%, your skills cost 5% of your current Health
	 * to cast instead of Mana." Both figures are the row's own:
	 * `DesperateMeasuresManaBelowPercent` and `DesperateMeasuresHealthPercent`.
	 *
	 * A ROW ON THE CHARACTER'S STAT LINE AND NOTHING ON THE BEAT. The floor writes
	 * `mana_cost_as_current_health_percent` under the condition `mana_below`, and
	 * the condition is judged each time a cast asks what it costs -- so the rule
	 * turns on and off with the mana in hand, with no clock of its own.
	 *
	 * ONLY A CAST THAT WOULD HAVE TAKEN MANA PAYS, ruled under the project owner's
	 * delegation on 2026-09-23: "instead of Mana" replaces a cost and does not
	 * add one. `UCataclysmGameplayAbility::ManaCostPaidAsHealthPercent` holds
	 * that rule, and its comment says why the cost after the character's own
	 * reductions decides it rather than the slot's figure.
	 *
	 * AN AURA'S UPKEEP WAS NOT A CAST AND STILL DRAINED MANA, a judgement under
	 * the same delegation, until 2026-11-27, when auras stopped draining and
	 * began to reserve mana instead; a reservation is no cast either.
	 */
	static const TCHAR* DesperateMeasuresKey;

	/**
	 * "Players cannot use potions in this dungeon." Issue #806.
	 *
	 * EVERY DRINK IS REFUSED, and the slots still fill from kills, so a player
	 * leaves such a dungeon with what they earned in it. Written on every floor
	 * carrying the row as `UCataclysmPotions::ForbiddenStat`.
	 */
	static const TCHAR* HardModeKey;

	/**
	 * "Potions take 4x as many kills to fill." Issue #806.
	 *
	 * A KILL ADDS A QUARTER OF WHAT IT WOULD, so four kills fill what one did:
	 * `UCataclysmPotions::KillChargesLessStat` at
	 * `RecessionKillChargesLessPercent`.
	 */
	static const TCHAR* RecessionKey;

	/**
	 * "Potions lose effectiveness over time, forcing players to find new resources
	 * or adapt their playstyle." Issue #806.
	 *
	 * READ PER DRINK, ruled on 2026-09-25 under the project owner's delegation,
	 * because "over time" does not say per drink or per minute and per drink makes
	 * the drinking cost rather than the waiting. Each drink already taken in the
	 * dungeon takes `DiminishingReturnsLessPercentPerDrink` off the next one's heal,
	 * down to `UCataclysmPotions::LeastHealShare` of a full heal.
	 */
	static const TCHAR* DiminishingReturnsKey;

	/** "4x as many kills": each kill adds a quarter, which is 75% less. */
	static constexpr float RecessionKillsMultiplier = 4.0f;
	static constexpr float RecessionKillChargesLessPercent =
		100.0f - 100.0f / RecessionKillsMultiplier;

	/** A JUDGEMENT: 10% of the heal lost for each drink already taken. */
	static constexpr float DiminishingReturnsLessPercentPerDrink = 10.0f;

	/**
	 * The row where the floor's dead rise again, once. Issues #1820 and #41.
	 *
	 * "Once per floor, all defeated enemies on that floor resurrect at half health in a
	 * sudden holy revival." Both figures are the row's own: once a floor, and
	 * `DivineResurgenceHealthPercent`.
	 *
	 * WHEN IT FIRES IS A RULING, UNDER THE PROJECT OWNER'S DELEGATION ON 2026-09-23:
	 * the moment at least `DivineResurgenceFallenPercent` of the creatures the floor
	 * placed have died, counted at each death and rounded up. A state the player
	 * creates, which cannot fire on an empty floor. `DivineResurgenceIsDue` holds the
	 * arithmetic.
	 *
	 * EVERY CREATURE RECORDED AS DYING BEFORE THAT MOMENT RISES, AT THE KIND AND RUNG
	 * IT DIED AT, and none that dies afterwards: once means once. No cap -- the row says
	 * "all", and the trigger holds the number at about half the floor.
	 *
	 * EACH ONE RISES MARKED, so its second death pays no loot and no experience (the
	 * owner's decision of 2026-09-17), is not counted among the creatures the floor
	 * placed, and is never recorded as a death that could rise.
	 */
	static const TCHAR* DivineResurgenceKey;

	/**
	 * The row where a killed creature may get up again. Issues #1820 and #41.
	 *
	 * "Enemies have a chance to revive after being killed." The row gives no figure, so
	 * the chance is `DeadRisingChancePercent`, the ten this table already uses for a
	 * chance fired by a death.
	 *
	 * RULED UNDER THE PROJECT OWNER'S DELEGATION ON 2026-09-23:
	 * - EVERY DEATH ROLLS, WHOEVER DEALT IT. The row says "after being killed" and names
	 *   no killer, where Vengeful Wraiths says "the one who killed them".
	 * - AT ONCE, in the same death notice, where it fell.
	 * - AT THE KIND AND RUNG IT DIED AT, AND AT FULL HEALTH. "Revive" with no reduction
	 *   stated is the creature as it was placed; Divine Resurgence's half is that row's
	 *   own figure.
	 * - MARKED, so its second death pays no loot and no experience (the owner's decision
	 *   of 2026-09-17), and A MARKED CREATURE NEVER ROLLS: one extra life at most.
	 */
	static const TCHAR* DeadRisingKey;

	/**
	 * The row where the dungeon drains the player's health and mana. Issues #1820 and
	 * #41.
	 *
	 * "The dungeon passively saps the player's resources (e.g., health, mana, stamina)
	 * at a slow but constant rate." Each quarter-second beat takes
	 * `SufferingAuraHealthPercentPerSecond` of the player's maximum health and
	 * `SufferingAuraManaPercentPerSecond` of their maximum mana, for the beat's length.
	 *
	 * RULED UNDER THE PROJECT OWNER'S DELEGATION ON 2026-09-23:
	 * - HEALTH AND MANA ONLY. No stamina exists in this game, and the row names neither
	 *   the energy shield nor a class resource.
	 * - THE SAME RATE ON EVERY FLOOR: "constant". Mortal Decay's grows with depth.
	 * - IT CAN KILL, as Mortal Decay can. The health goes through
	 *   `UCataclysmSkillEffects::ReduceHealthDirectly`, which is not a hit.
	 *
	 * THE RATES ARE THE PROJECT OWNER'S DECISION OF 2026-09-23: a drain the player
	 * notices, enough to beat every class's BASE regeneration. See the two constants.
	 */
	static const TCHAR* SufferingAuraKey;

	/**
	 * The row where the stairs stay sealed until the player has killed enough. Issues
	 * #1820 and #41.
	 *
	 * "Doors leading to the next level in a dungeon are sealed shut until the player has
	 * slain enough enemies to open them." Taking the stairs does nothing until the player
	 * has slain `BloodGatesSlainPercent` of the creatures the floor placed, rounded up.
	 *
	 * RULED UNDER THE PROJECT OWNER'S DELEGATION ON 2026-09-23:
	 * - "PLACED" IS THE PLAYER'S KILLS PLUS THE UNMARKED CREATURES STILL STANDING, counted
	 *   at each arrival. A creature that dies to anything but the player leaves both the
	 *   count and the target. SO ONCE NO UNMARKED CREATURE STANDS, THE GATE IS OPEN: a
	 *   count that kept the other deaths could leave a player on a floor they could never
	 *   leave, which is why this reading replaced it.
	 * - "THE PLAYER HAS SLAIN" is the killer on the death notice when it is the player or
	 *   something the player owns (`UCataclysmTeams::IsOwnedBy`): a minion, trap or gadget
	 *   of the player's counts. The owner's report and ruling of 2026-12-03, "All ten
	 *   count"; until then a minion's kill counted only under the Conduit keystone.
	 * - A MARKED CREATURE (one brought back from the dead) is neither placed nor slain.
	 * - THE LAST FLOOR IS NOT SEALED: its stairs lead out, not to a next level.
	 *
	 * A HORDE DUNGEON HAS NO STAIRS, so on one this row does nothing.
	 */
	static const TCHAR* BloodGatesKey;

	/**
	 * The row where the stairs are locked by a seal whose pieces the floor's strongest creatures hold. Issues #1820
	 * and #41.
	 *
	 * "The door on each floor is locked by a particular seal. The seals are held by powerful enemies on each floor and
	 * the player must collect all 4 pieces of the seal in order to unlock the door to the next floor."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-10-01, each a labelled judgement:
	 * - THE BEARERS ARE THE FLOOR'S FOUR HIGHEST-RUNG CREATURES, chosen from its own population as March of Progress
	 *   chooses its Commander (ties keep the earlier), each below the Elite rung raised to it; one above Elite, a Boss,
	 *   keeps its rung. "Powerful" names no rung this game has.
	 * - A PIECE IS GIVEN ON THE BEARER'S DEATH, whoever kills it; "collect" is read as that, not as a pickup.
	 * - NEVER MORE PIECES THAN BEARERS: a floor with fewer than four creatures the rule can choose needs that many.
	 * - NO SOFT LOCK: a bearer the player can no longer kill gives its piece too -- one taken as a thrall (issue #1202),
	 *   one gone from the world without its death heard (a Morale Break escapee is destroyed when it flees), and one
	 *   made unable to be hurt (a Blood Bond can fall on a bearer). Checked on the beat.
	 * - THE LAST FLOOR IS NOT SEALED, as Blood Gates rules: its way out leads out, not to a next floor.
	 *
	 * A HORDE DUNGEON HAS NO STAIRS (`GoToFloor` places none when `bWaveWalksIn`), so this row does nothing there.
	 */
	static const TCHAR* InfernalSealsKey;

	/**
	 * The row where the way down is sealed until the player channels at a Divine Gate, and every creature comes while
	 * it lasts. Issues #1820 and #41.
	 *
	 * "Divine gates require a 10s channel to open; enemies surge toward the gate during the unlock."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-10-01, each a labelled judgement:
	 * - THE GATE IS A FLOOR OBJECT, "Divine Gate", on a cell beside the exit by `ExitAltarWorld`, so it never shares a
	 *   cell with another exit altar. Its one choice, "Channel", begins the channel; the stairs stay sealed while the
	 *   gate stands, and it goes when the channel completes.
	 * - THE CHANNEL COUNTS ONLY WHILE THE PLAYER IS WITHIN `UCataclysmAbilitySystemComponent::NearbyActionRadiusCm` OF
	 *   THE GATE, the 2026-09-11 "nearby" reach. Stepping away PAUSES it and keeps its progress. TAKING DAMAGE DOES NOT
	 *   INTERRUPT IT.
	 * - "ENEMIES SURGE TOWARD THE GATE": while the channel lasts every creature of the floor notices the player from
	 *   `TheReaperSightMultiplier` times its own sight, as Plague Convergence's arrivals do, and each is given its own
	 *   sight back when the channel ends.
	 * - NO GATE, NO SEAL: a floor that could not place one is not sealed, so nothing can lock the player in.
	 * - THE LAST FLOOR IS NOT SEALED, as Blood Gates rules: its way out leads out, not to a next floor.
	 *
	 * A HORDE DUNGEON HAS NO STAIRS (`GoToFloor` places none when `bWaveWalksIn`), so this row does nothing there.
	 */
	static const TCHAR* SanctionedPassageKey;

	/**
	 * The row where the way down is sealed until every creature the floor placed is slain. Issues #1820 and #41.
	 *
	 * "Radiant barriers seal sections until all enemies in the area are slain, forcing full clears."
	 *
	 * `Built` SINCE 2026-10-08, when "sections" were built on `FCataclysmFloorGenerator::FindSections`. Until then it was
	 * `Partly`: the stairs were the one barrier and the floor the one area, which is still what the row is on every
	 * floor that gets no sections.
	 *
	 * SECTIONS, RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-10-08, each a labelled judgement:
	 * - WHICH FLOORS: one that carries this row, has the Halls layout and is not a Horde arena
	 *   (`ACataclysmDungeonGameMode::FloorGetsSections`). A Halls floor on which the search finds no sections has none
	 *   either.
	 * - A BARRIER is the cells of one boundary closed with pillars in this row's colour, standing from the moment the
	 *   floor begins with no warning. Barrier i opens when no creature the floor placed in section i still stands,
	 *   asked on the quarter-second beat, and stays open for the floor, also after the player dies and returns. A
	 *   section with no creature in it is open when the floor begins. The last section has no barrier: the stairs
	 *   are its seal, as below.
	 * - A CREATURE'S SECTION is that of the cell the floor placed it on (`ACataclysmEnemyCharacter::FloorSection`).
	 *   A creature a rule adds later has none, holds no barrier, and still holds the stairs when it is counted.
	 * - AN OBSTACLE RAISED DURING PLAY is refused, while a barrier is closed, when it would strand a cell with the
	 *   barriers treated as open or split an area with them shut (`CataclysmFloorCanBlockBesideBarriers`).
	 * - SACRIFICIAL BOND does not reach an ally across a closed barrier (`UCataclysmEnemyModifiers::ShareOfDamageKept`).
	 * - A REALITY RIFT CAN CARRY THE PLAYER PAST A BARRIER AND NOTHING PREVENTS IT. Its row says players "can use these
	 *   rifts strategically to teleport", and the stairs still hold the floor to a full clear.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-10-01, each a labelled judgement:
	 * - "ALL ENEMIES" IS EVERY CREATURE THE FLOOR PLACED: one in the floor's creatures that was not raised by a rule,
	 *   can be hurt, and is not the player's follower. So the Reaper, a Blood Bond's elite, and every rule's arrivals
	 *   never hold the stairs, and nothing can lock the player in. The count is
	 *   `ACataclysmDungeonGameMode::IsOneOfTheFloorsOwnStanding`, which `FloorIsCleared` reads too since issue #2194;
	 *   before that, `FloorIsCleared` never counted a floor with the Reaper or a Blood Bond elite as cleared.
	 * - THE LAST FLOOR IS NOT SEALED, as Blood Gates rules: its way out leads out.
	 *
	 * A HORDE DUNGEON HAS NO STAIRS (`GoToFloor` places none when `bWaveWalksIn`), so this row does nothing there.
	 */
	static const TCHAR* LightforgedWallsKey;

	/**
	 * War's Siege Lines, the row that was Battlefield Tactics (`War_Battlefield_Tactics`). 2026-12-03.
	 *
	 * "Barricades cut each floor; every line has one gap, and enemies hold the gaps." THE OWNER'S CHOICE, 2026-12-03:
	 * asked to replace or remove Battlefield Tactics ("Enemies may employ formations, flanking maneuvers, or defensive
	 * barriers"), which nothing in the game could do -- no creature moves in formation or flanks -- the owner chose
	 * the option labelled "Siege Lines (Recommended)", and the row's Description is that option's text word for word.
	 * The row keeps its danger of 10 and War's count of fifteen rows; its Modifier Name is the option's name, so its
	 * key, which `tools/generate_datatables.py` builds from the Cataclysm and that name, is `War_Siege_Lines`.
	 *
	 * BUILT ON LIGHTFORGED WALLS' SECTIONS (`FCataclysmFloorGenerator::FindSections`). A floor carrying this row is
	 * made in the Halls layout and divided into two or three sections, as that row's floors are; each line of cells
	 * a boundary is made of (`FCataclysmFloorSections::BoundaryLines`) is one barricade. Measured on 200 Halls floors
	 * when sections were built: 178 in three sections, 18 in two, 4 in none.
	 *
	 * JUDGEMENTS BY THE WRITING SESSION, accepted by the coordinating session on 2026-12-03:
	 * - THE GAP IS ONE CELL, THE LINE'S MIDDLE (`SiegeLinesFor`): 4 m, `FCataclysmFloorGenerator::CellSizeCm`.
	 *   Every other cell of the line holds a pillar in War's colour that blocks movement and shots and stands for the
	 *   whole floor: nothing opens a barricade.
	 * - "ENEMIES HOLD THE GAPS": before the floor begins, the middle of one group of the floor's creatures is put no
	 *   more than `SiegeLinesMostCellsBeyondAGap` cells beyond each gap (`SiegeLinesHoldTheGaps`).
	 * - WITH LIGHTFORGED WALLS ON THE SAME FLOOR its barrier closes only the gaps, and opens them as it opens a
	 *   barrier; the barricades stay.
	 *
	 * THE COORDINATING SESSION'S RULING, 2026-12-03: "FAR SIDE" is the side of the barricade farther along the path
	 * from the entrance, which the player reaches after crossing the gap; one group a gap, each group used once, the
	 * nearest unused group on that side winning.
	 *
	 * ON WAR'S FIELD IT CLOSES WAYS OVER THE TRENCHES INSTEAD (`SiegeLinesOnAField`), since 2026-12-23.
	 *
	 * IT DOES NOTHING on any other floor with no sections: a Horde arena, a Halls floor on which the search finds none, and
	 * a floor whose barricades would strand a walkable cell. The floor panel says so.
	 */
	static const TCHAR* SiegeLinesKey;

	/** How many cells beyond its gap the middle of the group holding a Siege Lines gap stands, at most. A judgement. */
	static constexpr int32 SiegeLinesMostCellsBeyondAGap = 2;

	/**
	 * The barricades a floor's sections make under Siege Lines: `OutBarricaded`, every cell that holds a pillar, and
	 * `OutGaps`, one cell a line, each the middle of its line's cells taken in order. A line two boundaries share is
	 * one barricade; a cell that is any line's gap holds no pillar. Returns how many barricades there are. Nothing for
	 * a floor with no sections. Draws nothing at random.
	 */
	static int32 SiegeLinesFor(const FCataclysmFloorSections& Sections, TArray<FIntPoint>& OutBarricaded,
							   TArray<FIntPoint>& OutGaps);

	/**
	 * The same row on War's field (`ECataclysmFloorLayout::WarField`), ruled 2026-12-23: AT EVERY TRENCH BARRICADES CLOSE
	 * TWO OF ITS THREE WAYS AND A SQUAD HOLDS THE THIRD. Which one stays open is drawn from the floor's seed, trench by
	 * trench; a way the great sword lies over stays open, so nothing stands in the sword. A trench where no two ways can
	 * close without cutting off ground, for a body two cells wide too, or without closing a cell of `Held`, keeps all three:
	 * 61 of 902 trenches on 200 fields, because there the ground beside the trench is one only over two of its ways.
	 *
	 * `OutBarricaded` is every cell that holds a pillar, `OutGaps` the two cells of each open way, a pair a trench, and
	 * `OutStrips` the ground between the trenches as sections, 0 the arrival's, with no boundary: `SiegeLinesHoldTheGaps`
	 * asks it which side of a gap is the far one. Returns how many trenches are closed so. Nothing on another layout.
	 */
	static int32 SiegeLinesOnAField(const FCataclysmFloorPlan& Plan, const TSet<FIntPoint>& Held,
									TArray<FIntPoint>& OutBarricaded, TArray<FIntPoint>& OutGaps,
									FCataclysmFloorSections& OutStrips);

	/** Mixed with a field's seed and a trench's number for the way that stays open. */
	static constexpr int32 SiegeLinesOpenWaySalt = 0x5D0B;

	/**
	 * The section on a gap's far side: the highest-numbered section among its four neighbours, since section 0 holds
	 * the entrance and the sections lie in a row from it. `INDEX_NONE` when no neighbour is in a section.
	 */
	static int32 SiegeLinesFarSideOf(const FCataclysmFloorPlan& Plan, const FCataclysmFloorSections& Sections,
									 FIntPoint Gap);

	/**
	 * Moves one group of `Population` to each of `Gaps`, in order: the group whose middle is nearest the gap, in a
	 * straight line, among the groups in the gap's far-side section not yet moved. Its middle is put on the far-side
	 * cell `SiegeLinesMostCellsBeyondAGap` steps straight on from the gap, or the nearest far-side cell to it, and its
	 * members on the far-side cells nearest that, no cell another creature holds, no gap and no barricade. Returns the
	 * group moved to each gap, `INDEX_NONE` for a gap with no group on its far side. Draws nothing at random.
	 */
	static TArray<int32> SiegeLinesHoldTheGaps(FCataclysmFloorPopulation& Population, const FCataclysmFloorPlan& Plan,
											   const FCataclysmFloorSections& Sections,
											   const TArray<FIntPoint>& Gaps);

	/**
	 * The row whose statues wake and come for the player. Issues #1820 and #41.
	 *
	 * "Massive angelic statues are scattered throughout the dungeon. When players trigger certain traps or violate
	 * "divine laws," these statues animate and relentlessly hunt them for the rest of the floor."
	 *
	 * THE OWNER, 2026-10-08, asked what wakes a statue: "I forget the exact wording of this one, but i'm pretty sure it
	 * was meant to be when you get close or use an ability near them?"
	 *
	 * NOT BUILT, AND SAID FIRST: "trigger certain traps". The game has no trap a player triggers. Only the owner's two
	 * triggers are built. AND THE GAME HAS NO CELESTIAL CREATURE: all seven creature kinds are the Demonic roster, so
	 * a demon stands where an angelic statue was.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-10-08, each a labelled judgement resting on
	 * the owner's words above. Every figure is a judged number for the owner's play-check:
	 * - BEFORE IT WAKES A STATUE IS A PILLAR ON ONE CELL (`ACataclysmFloorObstacle`, the pillar kind, in this row's
	 *   colour) and not a creature. It cannot be hurt, targeted or counted. A dormant creature is not built: nothing
	 *   in the code stops and restarts a creature thinking, and every rule that counts or targets creatures would
	 *   have to learn to leave a dormant one out.
	 * - `AngelicWardensStatuesPerFloor` A FLOOR, on cells beside a wall at least `EternalChorusApartCm` from the
	 *   entrance and from each other (`ACataclysmDungeonGameMode::FloorSourceCells`), each asked of
	 *   `ACataclysmDungeonGameMode::AnObstacleMayClose`. A cell refused is skipped, so a floor may have fewer.
	 * - WHAT WAKES ONE, EITHER OF TWO: the player within `AngelicWardensWakeWithinCm` of the statue's centre, asked
	 *   on the quarter-second beat; or the player using a skill other than the basic attack while within
	 *   `AngelicWardensSkillWakesWithinCm` of it, asked when the skill is used. The basic attack is left out as Wild
	 *   Magic leaves it out. Neither has a wall test, as no target search has.
	 * - AND, SINCE 2026-10-23 (G7c), A DIVINE LAW BROKEN, the row's "violate 'divine laws'" as the design reads it:
	 *   "breaking a punishing Edict counts as violating a divine law". Each payment of the Edict of Abstinence, each
	 *   smite the Edict of Vigil calls, each movement skill under the Edict of Stillness and each skill with a cooldown
	 *   under the Edict of Patience wakes the nearest standing statue, at any distance, one for each, not across a
	 *   closed barrier: `ACataclysmDungeonGameMode::NoteDivineLawViolated`. Ruled by the coordinating session.
	 * - WAKING: the pillar is removed, its cell is walkable again, and an Abyssal Warden at `AngelicWardensRung` is
	 *   raised on that cell at once, with no warning marker. Each statue wakes once.
	 * - THE HUNT IS `AngelicWardensSightMultiplier`. The warden is raised by a rule, by both marks, so it never holds
	 *   the stairs sealed and holds no section's barrier. It can be killed and pays for its death as its rung does.
	 * - THE ABYSSAL WARDEN, as the Reaper and the Unstable Portal's mini-boss are: the kind every rule already uses
	 *   for a single creature that comes for the player. Its designed walk is 2.8 metres a second and the slowest
	 *   class moves at 3.5.
	 * - A WOKEN WARDEN STAYS AWAKE AND A SLAIN ONE STAYS SLAIN after the player dies and returns: nothing is built
	 *   for it, and nothing in a death or a return touches the statues or the floor's creatures.
	 * - ON A FLOOR IN SECTIONS a statue is not woken by a player in another section while a barrier between the two
	 *   sections is closed (`ACataclysmDungeonGameMode::AClosedBarrierStandsBetweenSections`). A woken warden carries
	 *   no section.
	 * - THE PANEL: "angelic wardens: N statues standing, M awake".
	 */
	static const TCHAR* AngelicWardensKey;

	/**
	 * `Void_Those_in_the_Dark`: "The dungeon has chasms spread throughout leading to the abyss. If the player falls
	 * into them, they fall down into the void realm where dangerous enemeis lurk. The player will have to fight their
	 * way out in order to get back to the main dungeon and surviving will bring great rewards." Issues #1820 and #41.
	 *
	 * BUILT IN TWO LAYERS, 2026-10-09. Layer 1 is the chasms and the test of whether the player stands on one. Layer
	 * 2 is the dark floor a fall leads to; its rulings and figures are at `ThoseInTheDarkFloorsDeeper`. THE ROW IS
	 * IN `BuiltStateOf` AND `KeysWithARule` SINCE LAYER 2: its state is Built.
	 *
	 * THE OWNER, 2026-10-08, first: "This one is more complicated. In my head it's like the player falls through the
	 * void and winds up in a dark place full of more powerful enemies for a single floor. Getting through that floor
	 * should get them 10 floors deeper and 10 days faster, or to the final floor of the dungeon. Whichever applies."
	 *
	 * THE OWNER, 2026-10-08, on the proposal: "I like the proposal for those in the dark, except I want it to
	 * basically create a bunch of chasms that the player can fall into. The point is that players who just spam their
	 * movement button to blaze through the floor are more likely to fall in, and be in danger. Also, the dungeon
	 * modifiers should still apply."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-10-08 AND 2026-10-09, each a labelled
	 * judgement resting on the owner's words above. Every figure is a judged number for the owner's play-check:
	 * - A CHASM IS ONE MARKED CELL THAT STAYS WALKABLE in the floor's plan. It is not an obstacle and blocks nothing.
	 * - THE PLAYER FALLS IF THEY ARE STANDING WITHIN ITS RING, asked on the game mode's quarter-second beat: the
	 *   player is at or within `ThoseInTheDarkMarkRadiusCm`, flat, of the middle of a chasm's cell. Ruled
	 *   2026-10-09: the place that falls is the place that is marked, so the corners of a chasm's cell are safe
	 *   ground and nothing unmarked falls. Nothing in any skill file. Walking into the ring falls; a blink, leap or
	 *   charge that ends in it falls; a player shoved into it by an enemy falls; a charge that crosses it between
	 *   two beats does not. A clip of the ring for under a quarter second is not caught.
	 * - CREATURES WALK ACROSS CHASMS AND DO NOT FALL. A player will see creatures walk over a hole. A minion or
	 *   follower does not fall.
	 * - HOW MANY: one for every `ThoseInTheDarkWalkableCellsPerChasm` walkable cells, rounded down.
	 * - WHERE (`ThoseInTheDarkChasmCellsOn`): none within `ThoseInTheDarkClearOfTheEntranceCm` of the entrance and none
	 *   within `ThoseInTheDarkClearOfTheStairsCm` of the stairs, which stand on the plan's exit; none on a cell another rule holds and none on a section
	 *   barrier's cell, closed or open; no two within `ThoseInTheDarkApartCm` of each other; and the floor can always be
	 *   crossed WITHOUT COMING NEAR ONE, which is the question obstacles are asked
	 *   (`CataclysmFloorCanBlockBesideBarriers`) asked of each chasm as it is added, of its own cell AND OF THE THREE BY
	 *   THREE CELLS ROUND IT (`ThoseInTheDarkBlockOf`), with those of the chasms already chosen counted as closed. So a
	 *   way to every walkable cell stays that is 6 metres or more from every chasm's middle. A cell that fails is
	 *   skipped, so a floor may have fewer. Until 2026-12-30 the stairs' own cell only, no two side by side, and the
	 *   chasm's own cell only.
	 * - THE DRAW IS SEEDED: a stream of its own made from the floor's seed, so the same dungeon seed and floor give
	 *   the same chasms.
	 * - NONE on the final floor, none on a Horde arena, and none while the player is on the dark floor.
	 * - WHAT A PLAYER SEES: A HOLE IN THE FLOOR over each chasm cell (`ACataclysmChasm`), `ThoseInTheDarkMarkRadiusCm`
	 *   in radius: a torn edge, a shaft, dark violet far below. Until 2026-12-30 it was a ground zone that dealt no
	 *   damage, drawn in the Void type's colours, of which the owner wrote after playing, 2026-12-26: "you can't see
	 *   the chasms?"
	 * - IT PULLS, the owner the same day: "give the chasms a significant gravitational pull if the player is within 8
	 *   meters. Significant meaning most players will need to use a movement ability to get out of the pull. I think
	 *   the pull of the death boss is a good start." The figures are at `ThoseInTheDarkPullWithinCm`.
	 *   Not through a wall, and not while a movement skill carries the player.
	 * - THE PANEL: "those in the dark: N chasms".
	 * - THE FALL: `ACataclysmDungeonGameMode::ThePlayerFellIntoAChasm`, once a floor. Until layer 2 it recorded the
	 *   fall and logged it and nothing else; since layer 2 it takes the player to the dark floor.
	 */
	static const TCHAR* ThoseInTheDarkKey;

	/**
	 * `Chaos_Fragmented_Reality`: "Certain sections of the dungeon are "Fragmented." When you enter one, your stats
	 * are randomly scrambled. For example, your power might be increased but your defenses are halved, or your health
	 * is doubled but you can no longer use skills." Issues #1820 and #41.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-10-08, each a labelled judgement. Every
	 * figure is a judged number for the owner's play-check:
	 * - THE ROW DOES NOTHING ON A FLOOR WITH NO SECTIONS: Caverns, Arena, a Horde arena, and a Halls floor the search
	 *   could not divide.
	 * - ONE SECTION OF THE FLOOR IS FRAGMENTED, NEVER THE ENTRANCE'S. With two sections it is the stairs' section.
	 *   With three it is one of the two that do not hold the entrance, drawn from the floor's seed mixed with
	 *   `FragmentedRealitySectionSalt`, so the same dungeon seed and floor give the same section
	 *   (`FragmentedRealitySectionFor`).
	 * - SECTIONS ARE PLANNED WHEN EITHER THIS ROW OR LIGHTFORGED WALLS IS ON THE FLOOR. BARRIERS STAND ONLY WITH
	 *   LIGHTFORGED WALLS. Nothing marks the Fragmented section on the floor; the panel's line is the only sign.
	 * - ENTERING IT DRAWS ONE OF FOUR PAIRS. The draw holds while the player stays inside, ends on leaving and is
	 *   made again on each entry. A boundary's cells are in no section, so a player standing on one is outside.
	 *   Asked on the game mode's quarter-second beat, so a pair turns on or off up to a quarter second after the
	 *   player crosses. THE DRAW IS SEEDED from the floor's seed, `FragmentedRealityPairSalt` and how many times the
	 *   section has been entered on this floor (`FragmentedRealityPairFor`): a judgement by the writing session.
	 *   Two entries in a row may draw the same pair.
	 * - THE FOUR PAIRS, each a More or a Less in the damage formula's sense:
	 *   `FragmentedRealityPowerForDefences`: `FragmentedRealityDamageMorePercent` more attack and spell damage;
	 *   armour and each of the eight resistances `FragmentedRealityDefencesLessPercent` less. Damage over time
	 *   and minion damage are not raised. A Less does nothing to an armour or resistance of nought and halves the
	 *   penalty of a negative resistance.
	 *   `FragmentedRealityHealthForSkills`: maximum health `FragmentedRealityMaxHealthMorePercent` more, which
	 *   doubles it; every skill locked but the basic attack. Current health keeps its figure, and on leaving it is
	 *   held to the old maximum. A skill already in use when the lock turns on is not cancelled: the lock is asked
	 *   only when a skill is activated.
	 *   `FragmentedRealitySpeedForDamage`: `FragmentedRealitySpeedMorePercent` more movement speed;
	 *   `FragmentedRealityDamageLessPercent` less attack and spell damage.
	 *   `FragmentedRealityCooldownsForHealth`: cooldowns recover `FragmentedRealityCooldownRecoveryMorePercent`
	 *   faster, a cooldown taking its length divided by 1.5 whatever other reduction is held;
	 *   `FragmentedRealityMaxHealthLessPercent` less maximum health. Current health is held to the lowered maximum
	 *   and is not given back on leaving. A cooldown already running is not changed on entering or leaving.
	 * - THE PANEL: `FragmentedRealityPanelLine`.
	 */
	static const TCHAR* FragmentedRealityKey;

	/** Fragmented Reality's four pairs, numbered as `FragmentedRealityPairFor` answers. No pair is `INDEX_NONE`. */
	static constexpr int32 FragmentedRealityPowerForDefences = 0;
	static constexpr int32 FragmentedRealityHealthForSkills = 1;
	static constexpr int32 FragmentedRealitySpeedForDamage = 2;
	static constexpr int32 FragmentedRealityCooldownsForHealth = 3;
	static constexpr int32 FragmentedRealityPairs = 4;

	/** Fragmented Reality's figures, every one a judged number of 2026-10-08 for the owner's play-check. See the key. */
	static constexpr float FragmentedRealityDamageMorePercent = 50.0f;
	static constexpr float FragmentedRealityDefencesLessPercent = 50.0f;
	static constexpr float FragmentedRealityMaxHealthMorePercent = 100.0f;
	static constexpr float FragmentedRealityLockValue = 1.0f;
	static constexpr float FragmentedRealitySpeedMorePercent = 50.0f;
	static constexpr float FragmentedRealityDamageLessPercent = 30.0f;
	static constexpr float FragmentedRealityCooldownRecoveryMorePercent = 50.0f;
	static constexpr float FragmentedRealityMaxHealthLessPercent = 30.0f;

	/** Mixed with the floor's seed for which section is Fragmented, and for which pair an entry draws. */
	static constexpr int32 FragmentedRealitySectionSalt = 0x46A1;
	static constexpr int32 FragmentedRealityPairSalt = 0x46A2;

	static_assert(
		FragmentedRealityPairs == 4 && FragmentedRealityCooldownsForHealth == FragmentedRealityPairs - 1
			&& FragmentedRealityDamageMorePercent > 0.0f && FragmentedRealityDefencesLessPercent > 0.0f
			&& FragmentedRealityDefencesLessPercent < 100.0f && FragmentedRealityMaxHealthMorePercent > 0.0f
			&& FragmentedRealityLockValue > 0.0f && FragmentedRealitySpeedMorePercent > 0.0f
			&& FragmentedRealityDamageLessPercent > 0.0f && FragmentedRealityDamageLessPercent < 100.0f
			&& FragmentedRealityCooldownRecoveryMorePercent > 0.0f && FragmentedRealityMaxHealthLessPercent > 0.0f
			&& FragmentedRealityMaxHealthLessPercent < 100.0f,
		"A pair of Fragmented Reality that gives nothing, takes nothing or takes everything is not the row.");

	/**
	 * Which section of a floor of `SectionCount` sections is Fragmented, for the floor's seed: `INDEX_NONE` for
	 * fewer than two sections, 1 for two, and for three or more one of the sections that do not hold the entrance,
	 * by the floor's seed mixed with `FragmentedRealitySectionSalt`. Never 0. Draws nothing at random.
	 */
	static int32 FragmentedRealitySectionFor(int32 SectionCount, int32 FloorSeed);

	/**
	 * Which of the four pairs entry number `Entry` draws on the floor of this seed, the first entry being 0: the
	 * floor's seed mixed with `FragmentedRealityPairSalt` and then with the entry. From 0 to
	 * `FragmentedRealityPairs` - 1. Draws nothing at random, so a test can say which pair an entry draws.
	 */
	static int32 FragmentedRealityPairFor(int32 FloorSeed, int32 Entry);

	/**
	 * The seven Fragmented Reality fields of the player's floor effects for the pair in force: the two the pair
	 * names at their figures and the rest nought, and all nought for `INDEX_NONE` or any number that is no pair.
	 */
	static void WriteFragmentedRealityEffects(FCataclysmPlayerFloorEffects& Into, int32 Pair);

	/** What `skill_locked` on every skill should be for the pair in force: the lock's value under the pair that doubles maximum health, else nought. */
	static float FragmentedRealitySkillsLockedFor(int32 Pair);

	/**
	 * The floor panel's line for the row: that the floor has no Fragmented section when `FragmentedSection` is
	 * `INDEX_NONE`; else which pair is in force inside, or that nothing is in force outside when `Pair` is no pair.
	 */
	static FString FragmentedRealityPanelLine(int32 FragmentedSection, int32 Pair);

	/**
	 * `Celestial_Heaven_s_Quake`: "Radiant pillars crash through the ceiling, creating impassable terrain and forcing
	 * reroutes mid-combat." Issues #1820 and #41.
	 *
	 * BUILT ON THE RUNTIME FLOOR OBSTACLE, `ACataclysmFloorObstacle`, which closes a cell during play with collision, a
	 * navigation modifier and the floor plan. RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION,
	 * 2026-10-02, each a labelled judgement:
	 * - A PILLAR EVERY `HeavensQuakeSecondsBetween` on a cell `FloorObstacleNearestCm` to `FloorObstacleFurthestCm`
	 *   from the player -- "mid-combat" read as near the player, as Infernal Rain's "combat zones" are -- after a
	 *   warning of `FloorObstacleWarningSeconds` on the cell.
	 * - PILLARS LAST THE FLOOR, up to `HeavensQuakeMostPillars`: the row says "terrain". Diablo IV's Waller, the one
	 *   shipped precedent found, is temporary (7 s); this row is not, and `CataclysmFloorCanBlock` asking for every
	 *   pillar is what stops them adding up to a cut floor.
	 * - NO DAMAGE. A cell anyone stands in is never chosen, and one the player or a creature walks into during its
	 *   warning is cancelled.
	 * - SOLID TO SHOTS: a pillar stands in the way of a projectile as a wall does.
	 */
	static const TCHAR* HeavensQuakeKey;

	/**
	 * `Death_Cryptquake`: "Sections of the floor collapse into pits of bones, forcing new routes and spawning skeletal
	 * swarms from below." Issues #1820 and #41.
	 *
	 * BUILT ON THE SAME RUNTIME FLOOR OBSTACLE as Heaven's Quake. RULED 2026-10-02, each a labelled judgement:
	 * - A SECTION IS TWO CELLS BY TWO, all four passing the placement rule or the section is skipped, every
	 *   `CryptquakeSecondsBetween`, in the same band and after the same warning, up to `CryptquakeMostSections`.
	 * - A PIT STOPS MOVEMENT AND NOT A SHOT: a shot flies over a hole. Its blocker is the full wall height, so the
	 *   Warden's charge, which looks for walls with a sphere at body height, stops at its edge.
	 * - THE SWARM IS `CryptquakeCreaturesPerSection` SKELETONS (`ACataclysmCryptSkeletonCharacter`), at Common, that climb
	 *   out of the pit over its rim on every side. Raised by a rule, the swarm never holds the floor uncleared nor
	 *   Lightforged Walls shut (`IsOneOfTheFloorsOwnStanding`). Until 2026-12-30 it was three of the floor's own kinds.
	 * - THE OWNER, 2026-11-29 (issue #2989), after a play-test that saw "square areas that are slightly raised" and
	 *   no skeletons: "Hole + swarm (Rec.)" -- THE PIT STAYS A HOLE YOU WALK AROUND, the collapse raises the swarm, and
	 *   nothing happens on stepping near it. THE SWARM IS SEEN RISING, a Death mark under each for
	 *   `GraveTideRiseMarkSeconds`, and each collapse is logged.
	 * - THE OWNER, 2026-12-27, from play: "still doesn't do anything and is just grey squares that block your movement
	 *   instead of pits of bone". So the floor cracks, falls in and is a pit of bones (`ACataclysmFloorObstacle`), its edge
	 *   is what stops a step, and it falls where the player sees it (`CryptquakeSeenWithinCm`).
	 */
	static const TCHAR* CryptquakeKey;

	/**
	 * `Death_Soul_Chains`: "Certain sections of the dungeon are lined with ethereal chains that bind the souls of
	 * trapped adventurers. Players must release these souls by defeating specific enemies. Freeing the souls may grant
	 * rewards or open up new paths." Issues #1820 and #41.
	 *
	 * BUILT ON THE GATED SHORTCUT (`FCataclysmFloorShortcut`): a corridor the generator carves between two places far
	 * apart to walk and close in space, closed at once by a gate of two pillar obstacles. Three measurements of
	 * 2026-10-02 are why it is carved rather than found (docs/DECISIONS.md): natural detours exist on 9 of 20 Halls
	 * plans, 2 of 20 Caverns and no Arena; a carved shortcut between any two places saving 10 cells exists on 20 of 20
	 * Halls plans (median 99, at least 2 sharing no cell), a median of 0 on Caverns and none on Arena.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-10-04, each a labelled judgement:
	 * - HALLS FLOORS ONLY, and never a Horde arena. Elsewhere the row places nothing and the panel says so.
	 * - `SoulChainsGates` CHAINED GATES A FLOOR, each held by `SoulChainsBearersPerGate` of the floor's own creatures
	 *   raised to `SoulChainsBearerRung`, Elite, chosen as Infernal Seals' bearers are. "SECTIONS ... LINED WITH
	 *   CHAINS" IS READ AS THE GATED STRETCH, not a sealed region.
	 * - A GATE OPENS WHEN BOTH ITS BEARERS ARE DEAD, "open up new paths", and gives ONE drop roll as a kill of
	 *   `SoulChainsRewardRung` gives, "may grant rewards": one a gate, not one a bearer, through the existing loot
	 *   path. A gate with no bearer to hold it opens at once and gives nothing.
	 */
	static const TCHAR* SoulChainsKey;

	/**
	 * `Chaos_The_Labrynth`: "Dungeon rooms rearrange themselves periodically. Players might find paths they already
	 * cleared are now blocked or redirected." Issues #1820 and #41.
	 *
	 * `Built` SINCE 2026-10-12, AND THE ROOMS DO NOT MOVE: the floor is not carved again and no room changes place.
	 * Gated shortcuts opening and closing in turn are the row. Until that day `BuiltStateOf` answered `Partly`, for
	 * "rooms rearrange". Nothing the rule does changed on that day; only the answer did. WHY: the coordinating session
	 * recommended that The Labrynth be accepted as blocked and redirected paths and marked Built, and the owner
	 * answered on 2026-10-12 "your rec on all three, continue". THE ROW'S SENTENCE STILL SAYS "ROOMS REARRANGE", and
	 * the floor panel shows that sentence under the row's name; see the entry of 2026-10-12 in `docs/DECISIONS.md`.
	 *
	 * What is built is on the gated shortcut (see `SoulChainsKey`), RULED 2026-10-04, each a labelled judgement:
	 * - HALLS FLOORS ONLY, and never a Horde arena.
	 * - UP TO `LabrynthMostGates` GATED SHORTCUTS, half closed when the floor begins. EVERY
	 *   `LabrynthSecondsBetweenSwaps` one open gate closes and one closed gate opens, so a path walked a moment ago is
	 *   blocked and another has opened.
	 * - A GATE NEVER CLOSES ONTO A CELL THE FLOOR HOLDS (`CellsTheFloorHolds`), nor one whose closing would strand a
	 *   walkable cell; that turn another open gate is tried, and if none can close nothing swaps.
	 */
	static const TCHAR* LabrynthKey;

	/**
	 * `Chaos_Wild_Magic`: "Casting a skill has a 5% chance to trigger the effect of a random different skill from
	 * your class tree." Issues #1820 and #41.
	 *
	 * "YOUR CLASS TREE" IS READ AS YOUR DAMAGE TYPE'S SKILLS, RULED 2026-10-04 BY THE COORDINATING SESSION UNDER THE
	 * OWNER'S DELEGATION, a labelled judgement. Skills are not on class trees: a class tree holds passives, and a
	 * skill comes from a weapon type and a damage type with no level (docs/Cataclysm_GDD_v2.md, "Skills are not
	 * leveled or unlocked through a skill tree"). The damage type is what gives a player their class trees, so its
	 * skills, on every weapon type, are the nearest thing the data has. THE RULING OF 2026-10-01, "the whole class
	 * tree at the player's level", rested on a wrong picture of the data and is replaced.
	 *
	 * THE POOL IS DERIVED BY RULE FROM THE TABLE, never from a list of names, so a skill designed later is in or
	 * out by its own row. `WildMagicLeavesOut` is the rule and `ECataclysmWildMagicLeftOut` its eight reasons.
	 *
	 * EACH A LABELLED JUDGEMENT OF THE SAME DATE:
	 * - `WildMagicChancePercent` ON EACH SKILL USE THE PLAYER PAYS FOR. The basic attack does not roll, the line the
	 *   worn "on skill use" rows draw (ruled 2026-09-14).
	 * - THE TRIGGERED SKILL IS FREE AND IS NOT A USE: no mana, no cooldown, no health cost, no skill-used notice. So
	 *   it cannot roll again and feeds no "on skill use" row. See `UCataclysmTriggeredSkill`.
	 * - `WildMagicSecondsBetweenTriggers` BETWEEN TRIGGERS, the wait a triggered action row has (2026-09-30).
	 * - NEVER THE SKILL JUST USED, the row's "different".
	 * - AIMED WHERE THE PRESSED SKILL WAS AIMED, and it uses the player's own weapon damage and stats.
	 * - A DAMAGE TYPE WITH NO SKILL IN THE POOL TRIGGERS NOTHING, and the panel says so. War's pool is one skill
	 *   on 2026-10-04, because 54 of its 61 named skills have no shape yet: the state of the War skills, not a
	 *   fault of the rule.
	 */
	static const TCHAR* WildMagicKey;

	/**
	 * `Chaos_Echo_Chamber`: "Every time you use an ability, a ghostly copy of that ability is fired in a random
	 * direction. The copy can hit enemies, but it can also hit you, dealing a small amount of damage. This creates a
	 * new layer of risk/reward to using skills." Issues #1820 and #41.
	 *
	 * THE COPY IS THE SAME SKILL, TRIGGERED FREE (`UCataclysmTriggeredSkill`) at the distance the use was aimed and at
	 * a drawn angle. It is not a use: it sends no skill-used notice, so a copy is not copied and rolls no Wild Magic.
	 *
	 * "IT CAN ALSO HIT YOU" IS THE ROW'S OWN STATED EXCEPTION TO THE OWNER'S RULE OF 2026-08-20, "a creature does not
	 * burn itself or its own side". RULED 2026-10-05 BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, a
	 * labelled judgement: the row's sentence decides yes, ONLY WHEN THE PLAYER STANDS INSIDE THE COPY'S OWN AREA.
	 * "A small amount" has no figure in the row.
	 *
	 * HOW MUCH, SINCE ISSUE #2749 (B3, ruled by the coordinating session on 2026-11-18):
	 * `EchoChamberSelfHitShareOfMaximumHealthPercent` of the player's maximum health per copy that reaches them, before
	 * the player's defences,
	 * "so the row's 'a small amount' holds at every level". It no longer follows the player's damage. Until then it
	 * was 10% of what the copy would deal to an enemy, which the issue's survey put at about 13.5 on a level 1
	 * character, and it grew with every increase to the player's damage.
	 *
	 * EACH A LABELLED JUDGEMENT OF THE WRITING SESSION, 2026-10-05:
	 * - EVERY SKILL USE THE PLAYER PAYS FOR, the basic attack excepted, the line Wild Magic and the worn "on skill
	 *   use" rows draw.
	 * - WHICH SKILLS ARE COPIED: the ones Wild Magic may trigger (`WildMagicLeavesOut`) whose shape is a strike, a
	 *   projectile or a debuff. A self buff is not "fired" anywhere, and a copy of a movement skill would move the
	 *   player. `EchoChamberCopies` is the rule.
	 * - "INSIDE THE COPY'S OWN AREA" IS: the copy's aim point is within the skill's own radius of the player. The
	 *   copy is aimed as far from the player as the use was, so a skill aimed at one's own feet copies onto oneself
	 *   and one aimed far away does not. `EchoChamberHitsTheCaster` is the rule.
	 * - THE SELF HIT IS DEALT AS THE PLAYER'S OWN DIRECT DAMAGE TO THEMSELVES: the player's own defences reduce it as
	 *   an enemy's would, and it cannot critically strike, leeches nothing and is not retaliated against. Until issue
	 *   #2749 it was what the copy would deal to an enemy, the player's weapon damage at the skill's damage percent with
	 *   the player's own modifiers for that skill's tags (`ModifiedDamage`, #2234 path C and #2498).
	 */
	static const TCHAR* EchoChamberKey;

	/**
	 * The row where a crescendo hastes every creature on the floor for ten seconds.
	 * Issues #1820 and #41.
	 *
	 * "Distant funeral music plays; when it crescendos, all enemies gain haste and fear
	 * immunity for 10 seconds." Every `DirgeResonanceEverySeconds` of the floor's beat,
	 * every living creature on the floor gains `Status.Buff.Commander` for
	 * `DirgeResonanceHasteSeconds`.
	 *
	 * RULED UNDER THE PROJECT OWNER'S DELEGATION ON 2026-09-23:
	 * - THE PERIOD IS THE EDICT OF SILENCE'S NINETY SECONDS, the only period the table
	 *   states for a repeating event across a whole floor; the first crescendo comes
	 *   ninety seconds into the floor.
	 * - "HASTE" IS `Status.Buff.Commander`, 20% more movement and attack speed, the one
	 *   haste-like status a creature can hold. It reaches both speeds through
	 *   `ACataclysmEnemyCharacter::SpeedMultiplier`, and refreshes rather than stacks.
	 * - "ALL ENEMIES" is every living creature on the floor at the crescendo, marked ones
	 *   included. One that arrives during the ten seconds waits for the next.
	 *
	 * "FEAR IMMUNITY" IS BUILT SINCE 2026-09-25: the crescendo also gives every living
	 * creature `State.FearImmune` for the same ten seconds, and `UCataclysmFear::ApplyFear`
	 * refuses a creature holding it. ONE HALF OF THE ROW STILL DOES NOTHING: there is no
	 * audio for the "distant funeral music".
	 */
	static const TCHAR* DirgeResonanceKey;

	/**
	 * The row where one worn piece of gear gives nothing for a floor. Issues #1820 and #41.
	 *
	 * "At the start of each floor, a random equipment slot (excluding weapons) has its
	 * stats and enchantments disabled for that floor." As each floor begins, one of the
	 * non-weapon slots that hold an item is drawn, and
	 * `UCataclysmEquipmentComponent::SetDisabledSlot` switches it off until the next.
	 *
	 * RULED UNDER THE PROJECT OWNER'S DELEGATION ON 2026-09-23:
	 * - DRAWN EVENLY FROM THE NON-WEAPON SLOTS THAT HOLD AN ITEM, so the rule always costs
	 *   something; with nothing but weapons worn, nothing is switched off. Rings are drawn
	 *   more often because there are more of them: a play-test point.
	 * - THE ITEM COUNTS AS NOT WORN FOR STATS: no implicit, affix or enchantment, and no
	 *   piece of a set. It stays worn and visible.
	 * - THE SLOT, NOT THE ITEM, for the whole floor, so swapping gear is the answer.
	 *
	 * THE DRAW IS SEEDED BY THE DUNGEON AND THE FLOOR, the way a floor's contents are, so
	 * the same floor of the same dungeon draws from the same stream; `ScarcityPick` holds it.
	 */
	static const TCHAR* ScarcityKey;

	/**
	 * The row where an enemy drop's affix tiers are drawn evenly. Issues #1820 and #41.
	 *
	 * "Items dropped by enemies have randomized stats within a wide range, making each
	 * piece potentially extremely valuable or useless." On a floor carrying it, each
	 * affix of an enemy drop draws its tier evenly from T1 to the difficulty's cap
	 * (`UCataclysmDropRoll::RollChaoticAffixTier`), and its value evenly within it.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-23:
	 * - THE CAP STAYS: docs/Cataclysm_GDD_v2.md section VII, "The affix tier column IS
	 *   still a hard cap." From difficulty 6 up every tier is 1 in 7; at difficulty 1,
	 *   T1 and T2 are 1 in 2 each, where they are 2 in 3 and 1 in 3 elsewhere.
	 * - RARITY, THE NUMBER OF AFFIXES AND MAGIC FIND ARE UNCHANGED: the row says stats.
	 * - EVERY ENEMY DROP ON THE FLOOR, whoever made the kill. Nothing crafted or already
	 *   owned, and no material.
	 *
	 * THE DUNGEON GAME MODE ANSWERS `ACataclysmGameMode::DropsAreChaotic` from its floor,
	 * and the drop spawner asks it as it asks the difficulty tier.
	 */
	static const TCHAR* ChaoticLootKey;

	/**
	 * The row where the stairs are a portal that may not take the player down. Issues
	 * #1820 and #41.
	 *
	 * "Stepping through a portal has a 50% chance of taking you to the next floor, a 25%
	 * chance of returning you to the beginning of the current floor, and a 25% chance of
	 * spawning a powerful, unpredictable mini-boss." All three odds are the row's own;
	 * `UnstablePortalOutcomeFor` holds them.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-23:
	 * - THE MINI-BOSS IS AN ABYSSAL WARDEN at `UnstablePortalMiniBossRung`, the Herald rung
	 *   the built rules already call the mini-boss rung, with modifiers drawn afresh:
	 *   docs/Cataclysm_GDD_v2.md names the Warden as the mini-boss, and its random
	 *   modifiers are the "unpredictable". It drops loot as any creature of its rung.
	 * - ONE ROLL PER STEP: after a roll that did not take the player down, the stairs
	 *   ignore the player until a look finds them out of reach.
	 * - BLOOD GATES FIRST: sealed stairs roll nothing. THE LAST FLOOR'S STAIRS ARE NOT A
	 *   PORTAL: they lead out, not to a next floor.
	 * - "THE BEGINNING OF THE CURRENT FLOOR" moves the player only, to the entrance; the
	 *   floor keeps all its state.
	 * - A WARDEN THE PORTAL RAISED IS LEFT OUT OF BLOOD GATES' COUNT, placed and slain, so it
	 *   cannot seal again stairs the player had opened.
	 *
	 * A HORDE DUNGEON HAS NO STAIRS, so on one this row does nothing.
	 */
	static const TCHAR* UnstablePortalKey;

	/**
	 * The row where the player's kills fuel the dungeon's final boss. Issues #1820 and #41.
	 *
	 * "Enemies that the player kills aren't forgotten, instead a portion of their stats are
	 * fed back into the void to fuel the final boss of the dungeon." Each creature the
	 * player kills on a floor carrying the row adds `NothingIsForgottenPortionPercent` of
	 * its maximum health and of its attack damage to a total the dungeon keeps; when the
	 * final floor's boss is placed, the total is added to it.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-23:
	 * - TWELVE AND A HALF PERCENT OF EACH since 2027-01-01, a judgement: no figure in the design settles it. Five until
	 *   then, in dungeons two and a half times as deep.
	 * - THE HEALTH IS UNCAPPED; THE DAMAGE IS CAPPED at `NothingIsForgottenMostDamagePercent`
	 *   of the boss's own, so it hits at most twice as hard. Capped by the master session
	 *   under the owner's delegation, because uncapped damage over a long dungeon could make
	 *   a fight the player cannot survive; a play-test point. The uncapped health is one too.
	 * - THE FINAL BOSS ONLY: the Gatekeeper the last floor places at its exit, even in an
	 *   Elite dungeon where every floor ends with one.
	 * - THE PLAYER'S KILLS OF UNMARKED CREATURES, only on floors carrying the row. A risen
	 *   creature's second death feeds nothing. The total empties when the player leaves.
	 */
	static const TCHAR* NothingIsForgottenKey;

	/**
	 * The row where every floor adds a starvation debuff that stays until it is cleansed.
	 * Issues #1820 and #41.
	 *
	 * "Each new floor adds a starvation debuff, such as slower movement or reduced max
	 * health. These debuffs persist unless cleansed." Each floor carrying the row adds
	 * `StacksAFloor` stacks, each of one of the row's two examples, drawn at random: movement speed or maximum
	 * health, `StarvationCursePercentPerStack` less per stack. A draw for a kind already at
	 * its cap goes to the other kind; a floor adds nothing only when both are at their cap. The stacks are the dungeon's
	 * and stay on floors that do not carry the row.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-23:
	 * - THE ROW'S TWO EXAMPLES ONLY. "Such as" gives examples and both already had appliers.
	 * - FIVE PERCENT PER STACK, AT MOST TEN STACKS OF EACH (50%). A play-test point.
	 * - A FLOOR'S BOSS CLEANSES BOTH: the death of a Gatekeeper, which is the creature the
	 *   game places as a floor's boss, or of any creature at the Boss rung. The Gatekeeper
	 *   draws its own rung like every creature, so `IsBoss()` alone is a 1% draw.
	 * - THE PLAYER'S OWN DEATH CLEARS BOTH, under the owner's ruling of 2026-09-10 that
	 *   anything lasting only for a dungeon ends at a death. Leaving the dungeon empties them.
	 * - A CLEANSE OF THE PLAYER CLEARS BOTH, since 2026-09-26: the row says "persist unless
	 *   cleansed". `UCataclysmDebuffs::Cleanse`, heard by the dungeon game mode.
	 * - FLOOR 1 COUNTS.
	 */
	static const TCHAR* StarvationCurseKey;

	/**
	 * The row where picking up loot raises creatures or hastes the player. Issues #1820 and
	 * #41.
	 *
	 * "Picking up loot spawns additional enemies or applies temporary buffs to the player."
	 * Each drop the player clicks on a floor carrying the row rolls 0 to 100: below
	 * `TrickOrTreatEnemiesBelow`, two creatures of the floor's kinds arrive where it lay;
	 * otherwise the player moves and attacks `TrickOrTreatHastePercent` faster for
	 * `TrickOrTreatHasteSeconds`.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-23:
	 * - CLICKED PICKUPS ONLY. A crafting material swept up by walking near it rolls nothing:
	 *   the player did not choose it, and a sweep runs every frame.
	 * - EVEN ODDS, pinned for tests by `Cataclysm.TrickOrTreatRoll`.
	 * - TWO CREATURES OF THE FLOOR'S KINDS, their rarity drawn as usual, which Blood Gates
	 *   leaves out of its count, as it does the Unstable Portal's Warden.
	 * - 20% MORE MOVEMENT AND ATTACK SPEED FOR TEN SECONDS; a second treat restarts the
	 *   clock and does not stack. A play-test point.
	 * - NO EXCEPTIONS, on the last floor or in a Horde.
	 */
	static const TCHAR* TrickOrTreatKey;

	/**
	 * The row where every death releases a soul that floats to the nearest demon. Issues #1820,
	 * #41 and #1671.
	 *
	 * "Defeated enemies release demonic souls that empower other enemies nearby. Souls float
	 * toward the nearest demon, granting increased health, damage, and resistances." Each
	 * creature that dies on a floor carrying the row releases one soul where it died, an
	 * `ACataclysmHarvestedSoul`, bound for the nearest living demon within
	 * `SoulHarvestRadiusMetres`. The soul floats there at `SoulHarvestSoulSpeedMetresPerSecond`
	 * and, on arrival, gives that one creature more maximum health, more attack damage and more
	 * of its one all-resistance figure, up to `SoulHarvestMostSouls`.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-24:
	 * - EVERY DEATH, WHOEVER KILLED IT, but a risen creature's second death releases nothing.
	 * - THE NEAREST LIVING CREATURE WITHIN 6 METRES, the Blood-Forged radius.
	 * - 10% MORE MAXIMUM HEALTH, 10% MORE ATTACK DAMAGE AND +5 ALL-RESISTANCE PER SOUL, at
	 *   most five souls. A play-test point. A creature holds one resistance figure, not eight
	 *   (the owner's ruling of 2026-08-12), so the +5 is to that figure.
	 * - THE GAIN STAYS UNTIL THE CREATURE DIES and is written again after a rung change.
	 * - THE HEALTH AND RESISTANCE ARE WRITTEN ONTO THE ATTRIBUTE BASES; THE DAMAGE IS THE CREATURE'S
	 *   OWN SOUL HARVEST PART, a "more" of 1 + 10% a soul (`ACataclysmEnemyCharacter::SetRuleDamagePart`),
	 *   since issue #2723: written onto the base, it was dropped by the next damage multiplier.
	 *
	 * AND BY THE WORKER SESSION OF 2026-11-17 UNDER THE SAME DELEGATION, issue #1671, which
	 * replaced the instant grant of 2026-09-24 with a soul that travels:
	 * - A DEMON IS A CREATURE WHOSE DAMAGE TYPE IS DEMONIC (`SoulHarvestTakesAsADemon`): the
	 *   design gives each Cataclysm one damage type and its creatures deal it. The 2026-09-24
	 *   entry said this reading must be revisited. SINCE SLICE B3 (2026-11-25) A CREATURE IS THE
	 *   CATACLYSM'S THAT SENT ITS DUNGEON (`ACataclysmDungeonGameMode::GiveTheDungeonsCataclysm`),
	 *   AND THIS ROW'S DEMONS ARE THE DUNGEON'S OWN CREATURES, whoever sent it: a creature of the
	 *   type the dungeon's own creatures deal, Demonic in a dungeon nobody sent. Ruled by the
	 *   coordinating session on 2026-11-25, so the row keeps working in a Death or War dungeon;
	 *   #1671's reading stays true everywhere but in this row. `SoulHarvestTakesAsADemon`.
	 * - NO DEMON WITHIN 6 METRES OF THE DEATH: no soul is released.
	 * - ITS TARGET DIES, OR STOPS BEING AN ENEMY DEMON, BEFORE IT ARRIVES: it turns to the
	 *   nearest demon within 6 metres of where the soul is then; with none, it fades, giving
	 *   nothing.
	 * - SEVERAL SOULS TO ONE CREATURE: each is one soul, to the same cap of five; one reaching
	 *   a creature at five gives nothing and is spent, as under the instant grant.
	 * - IT CANNOT BE STRUCK, BLOCKED OR TAKEN: nothing in the row or #1671 lets the player
	 *   intercept it, so it collides with nothing and passes through walls.
	 * - IT FADES AFTER `SoulHarvestSoulLifetimeSeconds`, giving nothing, so one chasing a
	 *   hastened creature that outruns it does not fly forever.
	 * - A FLOOR CLEARED UNDER IT DESTROYS IT, giving nothing, beside the Reaper's Souls.
	 * - A SAVE COUNTS IT AS ARRIVED: its target's record holds the soul, so a load gives it.
	 *   The soul itself is not saved, as a projectile is not.
	 */
	static const TCHAR* SoulHarvestKey;

	/**
	 * The row where every floor adds a random buff or debuff to the player. Issues #1820 and
	 * #41.
	 *
	 * "Every floor, a random buff or debuff is added to the player. These do not have the
	 * normal time limits and will continue to stack unless cleansed." Each floor carrying the
	 * row adds `StacksAFloor` stacks, each of one of `ChaosTouchedKinds` kinds, drawn evenly: 10% more or 10%
	 * less of maximum health, movement speed, attack speed or all eight resistances.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-24:
	 * - THE EIGHT KINDS ARE THIS GAME'S OWN PLAYER-EFFECT ROUTES. game/Data/StatusEffects.csv
	 *   offers no pool a player could carry: of its 46 buff and debuff rows, three move a stat
	 *   and two of those are the player's own debuffs on enemies.
	 * - EVEN ODDS, pinned for tests by `Cataclysm.ChaosTouchedRoll`.
	 * - FIVE STACKS OF A KIND AT MOST; a draw for a full kind goes to the next kind with room.
	 *   A buff and a debuff of one stat are two multipliers and do not cancel.
	 * - A FLOOR'S BOSS CLEANSES THE DEBUFFS ONLY, and the buffs stay: a cleanse removes what
	 *   harms. The player's own death clears every stack (the owner's ruling of 2026-09-10),
	 *   and leaving the dungeon empties them.
	 * - A CLEANSE OF THE PLAYER CLEARS THE DEBUFFS ONLY TOO, since 2026-09-26, the split a
	 *   floor's boss makes. `UCataclysmDebuffs::Cleanse`, heard by the dungeon game mode.
	 * - FLOOR 1 COUNTS.
	 */
	static const TCHAR* ChaosTouchedKey;

	/**
	 * The row where death stalks the player and one blow of his kills. Issues #1820 and #41.
	 *
	 * "The embodiment of death slowly stalks the player, raising his scythe over a marked half circle before each blow. If
	 * they are hit by his scythe, they instantly die." The design document does not mention the Reaper.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-24:
	 * - AN ABYSSAL WARDEN AT THE COMMON RUNG (`TheReaperRung`), raised by the rule. A WRAITH SINCE 2026-11-26, the
	 *   owner's ruling that the Wraith art plays The Reaper, with neither its dash nor its pull
	 *   (`ACataclysmWraithCharacter::BecomeTheReaper`).
	 * - IT WALKS AT HALF THE PLAYER'S CURRENT SPEED AND HUNTS ONLY THE PLAYER, the owner's ruling of 2026-11-28 (issue
	 *   #2988): "should move at like 50% of the players movespeed and ONLY target the player". The walk is read every
	 *   beat (`ACataclysmWraithCharacter::ReaperShareOfPlayersWalk`); no minion, gadget, taunt or order draws it
	 *   (`ACataclysmEnemyCharacter::HuntsOnlyThePlayer`).
	 * - IT CANNOT DIE: blows on it resolve and nothing reaches its health
	 *   (`ACataclysmEnemyCharacter::bCannotBeHurt`).
	 * - ONCE PER FLOOR CARRYING THE ROW, `TheReaperDelaySeconds` after the floor begins,
	 *   at the entrance. A play-test point.
	 * - IN A HORDE ARENA, ONCE PER ARENA: its clock is the arena's, so it comes `TheReaperDelaySeconds` into the arena
	 *   on whichever wave that is, stays across the arena's waves, and leaves when the last wave is cleared. Issue
	 *   #3227, ruled by the coordinating session 2026-12-09; until then it never came on a Horde wave, for no recorded
	 *   reason.
	 * - A BLOW OF ITS THAT LANDS KILLS through the ordinary death path, so revival and the
	 *   owner's ruling of 2026-09-10 apply. The kill writes health directly, so Nothing
	 *   Stops It, which saves only from a blow, cannot catch it: the row says "instantly
	 *   die".
	 * - EACH BLOW IS ANNOUNCED, the owner's ruling of 2026-12-23: the scythe is raised for one second over a marked half
	 *   circle of 2.1 m, and whoever is outside it when it falls is missed. The next raise begins one attack interval, 1.25
	 *   seconds, after the blow (`ACataclysmWraithCharacter::TheReapersReap`).
	 * - IT GOES WITH THE FLOOR; the next floor carrying the row raises a new one.
	 *
	 * "SLOWLY" IS HALF THE PLAYER'S WALK since issue #2988; it was the Warden's 2.8 metres a second until then.
	 * "STALKS" IS `TheReaperSightMultiplier`.
	 */
	static const TCHAR* TheReaperKey;

	/**
	 * `Generic_Corrupted_Stalker`: "A corrupted former player character hunts you across the dungeon floors rather
	 * than waiting to be found. It is drawn at random from a shared table of characters consumed by Worn Residue,
	 * rebuilt to the peak of player power for this dungeon tier, and fights with player skills rather than a monster
	 * ability list. It drops its equipped items on death." Issue #1308, part B; the part A grant puts it on one dungeon
	 * in twenty.
	 *
	 * LAYER 1 (2026-10-25): it arrives `CorruptedStalkerFirstFloorSeconds` into the first floor it hunts, at the
	 * walkable cell farthest from the player, and `CorruptedStalkerFollowSeconds` after the player on each later floor,
	 * at the entrance, with the share of its health it had; once slain it is not raised again in that dungeon. It is
	 * raised by the rule, so no wave and no floor clear waits for it. It wears an authored entry's build
	 * (`ACataclysmCorruptedStalkerCharacter`) and swings its weapon's basic attack. The owner's answers and the
	 * coordinating session's rulings of 2026-10-25.
	 */
	static const TCHAR* CorruptedStalkerKey;

	/**
	 * The row that binds the player to the first elite that notices them. Issues #1820
	 * and #41.
	 *
	 * "You are soul-linked to the first elite you see on each floor. This enemy cannot die
	 * unless you do and is immune to your damage." The design document does not mention it.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-24:
	 * - AN ELITE IS A CREATURE AT EXACTLY `BloodBondRung`, the rung
	 *   game/Data/EnemyRarities.csv names "Elite".
	 * - "SEE" IS THE ELITE'S OWN NOTICE RADIUS, checked on the beat. The game has no
	 *   line-of-sight check to ask; its creatures notice the player by distance alone.
	 * - IT CANNOT BE HURT (`ACataclysmEnemyCharacter::bCannotBeHurt`), so no damage from
	 *   anyone reaches it, and subjugation refuses it.
	 * - THE PLAYER'S DEATH ON THE SAME FLOOR KILLS IT, credited to nobody and paying
	 *   nothing (`bDiesUnpaid`).
	 * - ONE BOND PER FLOOR; a revival on the same floor does not bond again. A floor change
	 *   releases a bond still held, so it cannot reach into the next floor.
	 * - NEVER A FLOOR'S BOSS; the bonded creature is one a rule raised, so Blood Gates does
	 *   not wait on it; Horde waves bond as any floor does.
	 */
	static const TCHAR* BloodBondKey;

	/**
	 * The row where a floor stood on too long sends hordes whose blows carry a disease.
	 * Issues #1820 and #41.
	 *
	 * "If players spend too long on a floor, the dungeon begins to 'converge' on them. Hordes of
	 * enemies will spawn continuously, all carrying highly contagious diseases that stack
	 * exponentially with every hit. The only way to stop the convergence is to complete
	 * objectives quickly and descend to the next floor."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-24. Every figure
	 * is a play-test value:
	 * - IT BEGINS `PlagueConvergenceBeginsAfterSeconds` INTO A FLOOR, counted on the beat as
	 *   the Reaper's arrival is (`TheReaperDelaySeconds`); never on a Horde wave.
	 * - A WAVE EVERY `PlagueConvergenceSecondsBetweenWaves` OF `PlagueConvergenceCreaturesPerWave`
	 *   of the floor's own kinds, at the floor's edge cells farthest from the player, with at
	 *   most `PlagueConvergenceMostAlive` alive; a wave at the cap brings only as many as fit.
	 * - A LANDED BLOW FROM ONE OF THEM ADDS A DISEASE STACK on the player: damage over time,
	 *   typed as the row, `PlagueConvergenceDiseaseBasePercent` of maximum health a second at
	 *   one stack and doubling with each further stack, up to `PlagueConvergenceMostStacks`.
	 *   The player's death and a floor change clear it.
	 * - ONLY DESCENDING STOPS IT: killing the creatures does not reset the clock.
	 * - THE CREATURES PAY NOTHING (`bDiesUnpaid`) and are raised by the rule, so Blood Gates
	 *   does not wait on them.
	 */
	static const TCHAR* PlagueConvergenceKey;

	/**
	 * The row whose beams of light chase the player, destroy creatures and burn the player.
	 * Issues #1820 and #41.
	 *
	 * "Players are periodically targeted by massive beams of radiant light that chase them
	 * across the floor. These beams destroy enemies in their path but deal devastating damage
	 * to players if they fail to avoid them."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-24. Every figure
	 * is a play-test value:
	 * - ONE BEAM AT A TIME, every `DivineWrathSecondsBetween`, appearing `DivineWrathAppearsAwayCm`
	 *   from the player at a random angle and lasting `DivineWrathBeamSeconds`. Horde waves too.
	 * - IT CHASES: re-aimed at the player on every beat, at `DivineWrathSpeedCmPerSecond`, which
	 *   is slower than every class, so a player who keeps moving escapes it.
	 * - `DivineWrathRadiusCm` wide; it burns the player for `DivineWrathMaxHealthPercent` of
	 *   maximum health a sweep, once a second, typed as the row, and beams of it do not stack
	 *   (issue #2074).
	 * - IT DESTROYS THE CREATURES IT COVERS, killed by the game mode on the beat with no killer
	 *   named; they pay as any death does, and Blood Gates does not count them. Never a floor's
	 *   boss, and never a creature that cannot be hurt. The zone itself burns only its owner's
	 *   enemies, so `ACataclysmGroundZone::bBurnsEveryone` stays unset: the owner's rule that a
	 *   creature does not burn itself or its own side is about a creature's fire, and this beam
	 *   is the dungeon's.
	 */
	static const TCHAR* DivineWrathKey;

	/**
	 * The row where the last floor's dead come back for one attack. Issues #1820 and #41.
	 *
	 * "Spectral versions of enemies killed on the previous floor appear and repeat their
	 * final attacks before vanishing."
	 *
	 * REBUILT TO THE PROJECT OWNER'S RULING OF 2026-11-18, issue #2740: "All of last floor" and "Wait, strike once" --
	 * "Each echo stands somewhere across the floor. When you come near, it moves in, makes its last attack once, and
	 * vanishes. It cannot be hurt." The coordinating session ruled what the owner left open (R1 to R7 on the issue);
	 * every figure is a play-test value. Until then (ruled 2026-09-24) the last six appeared in a ring around the
	 * player five seconds into the floor and all struck together a second later.
	 * - DEATHS ARE RECORDED ON EVERY FLOOR, whether or not it carries the row, EVERY ONE OF THEM: the row decides
	 *   only whether echoes appear on the next. Each record is the creature's kind, rung and last attack
	 *   (`ACataclysmEnemyCharacter::LastAttackUsed`); a creature that made no attack repeats its ordinary attack. Not
	 *   echoes, and not deaths that pay nothing. A floor's boss is recorded: its echo is still one attack. The record
	 *   covers one floor.
	 * - AS THE FLOOR BEGINS, ON ITS FIRST BEAT, every recorded death stands as an echo on one of the cells the floor
	 *   puts its own creatures on (`EchoesPlaces`): none within `EchoesLeastFromArrivalCm` of where the player
	 *   stands then, and no two on one cell while the floor has enough cells. It stands still and does nothing.
	 * - IT NOTICES THE PLAYER AT ITS OWN KIND'S NOTICE DISTANCE (`ACataclysmEnemyCharacter::NoticeRadiusCm`),
	 *   measured along the floor, and then moves in to its own reach of the player, never more than
	 *   `EchoesMostAwayCm`; one that cannot walk strikes from its full reach (`EchoesStrikeWithinCm`). Within that
	 *   reach it makes its recorded attack on the player once, at the attack's normal damage, and vanishes
	 *   `EchoesVanishAfterSeconds` later. Its ordinary attack is its own swing, measured against its reach when it
	 *   lands, so a player who steps out of it is not struck; the strike is spent either way. One that has not struck
	 *   `EchoesGiveUpAfterSeconds` after noticing vanishes without striking. Each echo runs its own clock. The two
	 *   rulings in this item are the coordinating session's of 2026-11-18, after phase 1. IN A HORDE DUNGEON it
	 *   notices from the floor's widened distance, as the Horde's own creatures do (`NoticesFromCm`), and its give-up
	 *   clock runs only within its own kind's notice distance: the owner's play test and the coordinating session's
	 *   ruling of 2026-11-27.
	 * - AN ECHO CANNOT BE HURT, PAYS NOTHING, IS RAISED BY THE RULE AND TAKES NO HOSTILE ACTION OF ITS OWN: its brain
	 *   only stands it still and walks it in (`ACataclysmEnemyCharacter::bIsAnEchoOfThePast`), and the game mode
	 *   makes its one attack.
	 * - HORDE WAVES TOO: the previous wave is the previous floor.
	 */
	static const TCHAR* EchoesOfThePastKey;

	/**
	 * The row where some creatures lay disease trails. Issues #1820 and #41.
	 *
	 * "Certain enemies act as \"Harbingers\", spreading disease trails wherever they walk.
	 * These trails linger, damaging players who cross them and amplifying nearby enemy stats.
	 * Killing Harbingers cleanses the trails and weakens nearby enemies."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-24. Every figure
	 * is a play-test value:
	 * - ONE HARBINGER PER `PlagueHarbingersCreaturesEach` CREATURES PLACED, rounded up, chosen at
	 *   random once the floor's creatures -- or a Horde wave's -- are all placed. Never a
	 *   floor's boss. "Harbinger" is said under its health bar.
	 * - A HARBINGER LAYS A PATCH each time it has moved `PlagueHarbingersPatchEveryCm` from its
	 *   last, `PlagueHarbingersPatchRadiusCm` across the radius, lasting the floor; each keeps
	 *   its newest `PlagueHarbingersMostPatchesEach`.
	 * - A PATCH BURNS THE PLAYER for `PlagueHarbingersMaxHealthPercentPerSecond` of maximum
	 *   health a second, typed as the row, once however many patches overlap (#2074). No
	 *   disease stacks: those are Plague Convergence's.
	 * - A CREATURE STANDING IN ANY PATCH, Harbingers included, holds `Status.Buff.Commander`,
	 *   the reading of "empower" Hallowed Groundfall and Commander's Aura already use.
	 * - ANY DEATH OF A HARBINGER CLEARS ITS PATCHES and gives every living creature within
	 *   `PlagueHarbingersWeakenRadiusCm` the Weaken debuff of `game/Data/StatusEffects.csv`.
	 *   A Harbinger that cannot be hurt keeps its trail.
	 */
	static const TCHAR* PlagueHarbingersKey;

	/**
	 * The row where a line of feathers falls across the floor. Issues #1820 and #41.
	 *
	 * "Angelic flyovers carpet-bomb the map with radiant feathers that pierce terrain and deal
	 * % max HP damage."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-24. Every figure
	 * is a play-test value:
	 * - A FLYOVER EVERY `WingsOfTheHostSecondsBetween`, Artillery Strike's cadence, Horde waves
	 *   included.
	 * - IT IS A STRAIGHT LINE at a random angle through the middle of a random floor cell within
	 *   `WingsOfTheHostPassesWithinCm` of the player, across the whole floor, with a mark every
	 *   `WingsOfTheHostFeatherEveryCm`, `WingsOfTheHostFeatherRadiusCm` across the radius, on
	 *   floor cells only. The marks never overlap, so a player is struck once at most. THROUGH A
	 *   FLOOR CELL by a second ruling, 2026-09-25: a line through any point near the player could
	 *   cross no floor, mark nothing and be tried again a beat later, which broke the thirty
	 *   seconds; through a floor cell's middle it always marks that cell's feather.
	 * - EVERY FEATHER LANDS TOGETHER after `WingsOfTheHostWarningSeconds`, Artillery Strike's
	 *   warning, and strikes the PLAYER ONLY -- the row names no creature -- for
	 *   `WingsOfTheHostMaxHealthPercent` of maximum health, typed as the row.
	 * - "PIERCE TERRAIN" NEEDS NOTHING BUILT: no area damage in this game checks line of sight,
	 *   so a wall between a player and a feather protects nothing.
	 */
	static const TCHAR* WingsOfTheHostKey;

	/**
	 * The row where a hymn lengthens cooldowns and halves resource regeneration. Issues #1820 and #41.
	 *
	 * "Certain areas resonate with a haunting celestial hymn. While within earshot of the chorus, all
	 * cooldowns are increased, and resource regeneration is halved. Players must destroy the source of
	 * the hymn to silence it."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-24. "Halved" is the
	 * row's; every other figure is a play-test value:
	 * - `EternalChorusSources` CHORUSES A FLOOR, on random floor cells at least
	 *   `EternalChorusApartCm` from the entrance and from each other; ONE on a Horde arena, placed with
	 *   its first wave.
	 * - EACH IS A SOURCE THE PLAYER DESTROYS, `ACataclysmChorusSourceCharacter`: a creature with no
	 *   brain, attack or ability, saying "Chorus" under its bar, paying nothing and raised by the
	 *   rule. Its earshot is a visible zone `EternalChorusEarshotCm` across the radius for as long as
	 *   it lives.
	 * - WITHIN ANY EARSHOT, once however many, cooldowns are `EternalChorusCooldownLongerPercent`
	 *   longer and mana and fervour regeneration `EternalChorusRegenLessPercent` less.
	 */
	static const TCHAR* EternalChorusKey;

	/**
	 * The row where cursed flowers send waves of creatures until destroyed. Issues #1820 and #41.
	 *
	 * "Cursed flowers sprout in random areas; if not destroyed, they spawn waves of undead every 20s."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. "Every 20s" is the
	 * row's; every other figure is a play-test value:
	 * - `NecroticBloomFlowers` FLOWERS A FLOOR, placed once where the floor is placed, on Eternal
	 *   Chorus's rule for where things stand (`EternalChorusCells`); ONE on a Horde arena, placed with
	 *   its first wave and kept for the waves after it.
	 * - EACH IS A FLOWER THE PLAYER DESTROYS, `ACataclysmBloomCharacter`: a creature with no brain,
	 *   attack or ability, with the Imp's health, saying "Bloom" under its bar, paying nothing, raised
	 *   by the rule and not one of the floor's creatures.
	 * - A WAVE EVERY `NecroticBloomSecondsBetween` FROM EACH LIVING FLOWER, the first that long after
	 *   it is placed: `NecroticBloomCreaturesPerWave` creatures of the floor's own kinds -- Grave
	 *   Tide's reading of "undead", which the owner kept -- at the Common rung, on floor cells within
	 *   `NecroticBloomWaveWithinCm` of their flower.
	 * - `NecroticBloomMostWaves` WAVES A FLOWER AT MOST, as Grave Tide has, because the waves pay: a
	 *   total cannot be farmed, where a cap on how many are alive could be.
	 * - THE WAVES PAY AND ARE SAVED like any creature, and destroying a flower leaves them standing.
	 */
	static const TCHAR* NecroticBloomKey;

	/**
	 * The row where radiant spires heal the creatures near them and raise their damage until
	 * destroyed. Issues #1820 and #41.
	 *
	 * "Floors feature radiant towers that heal enemies and buff their damage. These spires must be
	 * destroyed to progress effectively."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no
	 * figure; every figure here is a play-test value:
	 * - `GoldenSpiresPerFloor` SPIRES A FLOOR, placed once where the floor is placed, on Eternal
	 *   Chorus's rule for where things stand; ONE on a Horde arena, placed with its first wave and kept.
	 * - EACH IS A SPIRE THE PLAYER DESTROYS, `ACataclysmSpireCharacter`: a creature with no brain,
	 *   attack or ability, with the Imp's health, saying "Spire" under its bar, paying nothing, raised
	 *   by the rule and not one of the floor's creatures.
	 * - IT HEALS AS FIELD MEDIC'S MEDIC DOES, unchanged: 5% of each ally's maximum a second within
	 *   `GoldenSpiresRadiusCm`, which is that heal's own radius.
	 * - CREATURES WITHIN `GoldenSpiresRadiusCm` OF ANY LIVING SPIRE deal
	 *   `GoldenSpiresDamageMorePercent` more damage, once however many spires are near; written every
	 *   beat and gone on leaving the radius or when the spire dies. A visible zone of that radius
	 *   stands around each living spire.
	 * - "MUST BE DESTROYED TO PROGRESS EFFECTIVELY" LOCKS NOTHING: "effectively" is read as advice.
	 */
	static const TCHAR* GoldenSpiresKey;

	/**
	 * The row where plague beacons left standing strengthen the creatures of later floors. Issues
	 * #1820 and #41.
	 *
	 * "Players must find and destroy the plague beacons on each floor if they want to lower the power
	 * of enemies on later floors."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no
	 * figure; every figure here is a play-test value:
	 * - "LOWER" IS READ AS "KEEP LOWER THAN IT WOULD BE": every beacon still standing when the player
	 *   leaves its floor adds `PestilentEmpowermentPercentPerBeacon` to the damage of the creatures on
	 *   every later floor of that dungeon, summed and capped at `PestilentEmpowermentMostPercent`. A
	 *   destroyed beacon adds nothing, so a dungeon whose beacons all fall plays as it would without
	 *   the row. "Power" is damage only.
	 * - `PestilentEmpowermentBeaconsPerFloor` BEACONS A FLOOR on Eternal Chorus's rule for where things
	 *   stand; ONE on a Horde arena, placed with its first wave, kept, and counted once, at the first
	 *   wave change after it is placed.
	 * - EACH IS A BEACON THE PLAYER DESTROYS, `ACataclysmBeaconCharacter`: a creature with no brain,
	 *   attack or ability, with the Imp's health, saying "Beacon" under its bar, paying nothing, raised
	 *   by the rule and not one of the floor's creatures.
	 * - THE COUNT CLEARS WHEN THE PLAYER LEAVES THE DUNGEON, and is not saved, as Echoes of the Past's
	 *   carried dead are not: a run saved inside an empire dungeon is not loaded (#753).
	 */
	static const TCHAR* PestilentEmpowermentKey;

	/**
	 * The row whose portals keep sending creatures for as long as the floor lasts, held back only by killing
	 * them. Issues #1820 and #41.
	 *
	 * "The dungeon is riddled with unstable portals that periodically spawn twisted abominations from the void.
	 * Players must swiftly dispatch these creatures before they overwhelm the party."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no figure;
	 * every figure here is a play-test value:
	 * - `PortalUnleashingPerFloor` PORTALS A FLOOR, placed by Eternal Chorus's picker; ONE on a Horde arena,
	 *   kept. Each is `ACataclysmPortalCharacter`, a floor source that cannot be hurt, with the Imp's health,
	 *   "Portal" under its bar and a visible Void zone `PortalUnleashingRadiusCm` across that does no damage.
	 * - EVERY `PortalUnleashingSecondsBetween` A PORTAL SENDS ONE CREATURE onto a floor cell within
	 *   `PortalUnleashingRadiusCm`, while fewer than `PortalUnleashingMostAlivePerPortal` of its own stand. From
	 *   the floor's placing, with no quiet start.
	 * - NO ABOMINATION CREATURE EXISTS. What comes is a creature of the floor's own kinds at Common, "Abomination"
	 *   under its bar, until the project owner names a creature for it.
	 * - IT PAYS NOTHING, IS RAISED BY THE RULE AND IS NOT ONE OF THE FLOOR'S CREATURES, for two reasons: a portal
	 *   never stops, so a paid creature would be unlimited loot and experience; and Trial of Endurance's
	 *   "cleared" and every floor's clear-time log count the floor's creatures, which would otherwise never all
	 *   be dead while a portal stands.
	 */
	static const TCHAR* PortalUnleashingKey;

	/**
	 * The row whose floor sends phantasms that hurt and disorient the player and fall at a touch. Issues #1820 and #41.
	 *
	 * "The Void manipulates perception, creating hallucinations and phantasmal enemies that can harm or disorient
	 * players. They must discern reality from illusion, navigate through treacherous encounters, and maintain their
	 * sanity."
	 *
	 * NOT `Chaos_Illusory_Enemies`, which makes a share of the floor's own creatures illusions whose damage is nothing.
	 * These phantasms come on their own and do harm.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no figure; every
	 * figure here is a play-test value:
	 * - EVERY `IllusionSecondsBetween`, `IllusionPhantasms` phantasms of the floor's kinds appear
	 *   `IllusionAppearsAwayCm` from the player.
	 * - THEY DEAL DAMAGE, PAY NOTHING AND ARE NOT THE FLOOR'S CREATURES.
	 * - THEY DIE TO ANY ONE HIT: "discern reality from illusion" is that they fall at a touch.
	 * - A PHANTASM'S HIT SLOWS THE PLAYER `IllusionSlowLessPercent` FOR `IllusionSlowSeconds`: "disorient".
	 */
	static const TCHAR* MindShatteringIllusionsKey;

	/**
	 * The row whose floor holds rifts the player can use: paired rifts that carry the player from one to the other, and
	 * a rift that gives a moment's strength. Issues #1820 and #41.
	 *
	 * "The fabric of reality is unstable in Chaos Lord dungeons, leading to the creation of temporary portals or rifts.
	 * Players can use these rifts strategically to teleport, gain buffs, or access hidden areas."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25 AND 2026-10-08, AND BUILT SINCE
	 * 2026-10-10. The row states no figure; every figure here is a play-test value:
	 * - `RealityRiftPairs` PAIRS A FLOOR: stepping into one rift carries the player to the other of its pair; then the
	 *   rifts rest for `RealityRiftRestSeconds`.
	 * - ONE GIFT RIFT A FLOOR: stepping into it gives `RealityGiftDamageMorePercent` more damage for
	 *   `RealityGiftSeconds`.
	 * - "ACCESS HIDDEN AREAS" IS A HIDDEN CHAMBER, on one floor in `RealityChamberOneFloorIn` carrying the row and
	 *   never on a Horde arena: `RealityChamberSide` by `RealityChamberSide` cells that no walk reaches, off the
	 *   floor's plan, entered and left only by a rift of its own that never rests, and holding one drop roll as an
	 *   Elite kill's. See `RealityChamberSide` and `ACataclysmDungeonGameMode::StepTheRealityChamber`.
	 */
	static const TCHAR* RealityRiftsKey;

	/**
	 * The row whose floors hold piles of loot guarded by Elite creatures. Issues #1820 and #41.
	 *
	 * "Certain rooms contain elites or mini-bosses guarding piles of resources. Players must choose whether to expend
	 * resources fighting for potential rewards."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no figure; every
	 * figure here is a play-test value:
	 * - `LuxuryHoardersPerFloor` HOARDS A FLOOR. The floor plan keeps no rooms, so a hoard stands where Eternal
	 *   Chorus's picker puts its sources.
	 * - A HOARD IS A PILE of `LuxuryHoardersPileRolls` drop rolls at rung `LuxuryHoardersPileRung`, Legendary in
	 *   `game/Data/EnemyDrops.csv`, lying on the floor from the start, and `LuxuryHoardersGuards` creatures of the
	 *   floor's kinds at the Elite rung standing on it. They pay and are the floor's creatures.
	 * - "EXPEND RESOURCES" is the player's health and time: there are no potions yet.
	 */
	static const TCHAR* LuxuryHoardersKey;

	/**
	 * The row whose floor sends bursts of insanity that take the player's skills or their footing for a moment. Issues
	 * #1820 and #41.
	 *
	 * "Prolonged exposure to the Void's influence triggers bursts of insanity, causing players to lose control over
	 * their abilities, attack allies, or experience debilitating effects. Players must regain composure or rely on
	 * teamwork to overcome these moments of chaos"
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25, AND PARTLY BUILT. The row states no
	 * figure; every figure here is a play-test value:
	 * - EXPOSURE IS TIME ON THE FLOOR: every `InsanityBurstsSecondsBetween` on a floor, a burst, after a warning of
	 *   `InsanityBurstsWarningSeconds`.
	 * - A BURST IS ONE OF TWO, AT RANDOM: every skill locked for `InsanityBurstsLockSeconds` ("lose control over their
	 *   abilities", Edict of Silence's lock), or a stun of `InsanityBurstsStunSeconds` ("debilitating effects").
	 * - AND "ATTACK ALLIES", BY THE OWNER'S DECISION OF 2026-09-26: a third burst maddens the player for
	 *   `InsanityBurstsMadnessSeconds`, Madness as every other source applies it (`ApplyNamedEffect`, the shared window).
	 *   While it lasts the player's clicks, swings, skills, areas and ground zones reach their own minions, and the
	 *   minions turn on them; the player keeps full control. It is drawn only while a living minion of theirs stands:
	 *   thirds then, and the lock or the stun half and half without one (`InsanityBurstsKindFor`).
	 * - STILL PARTLY BUILT: "attack allies" against other players waits on co-operative play.
	 */
	static const TCHAR* InsanityBurstsKey;

	/**
	 * The row whose six Boss pole-bearers carry a coffin to the way out of each floor, and give up its loot when they are
	 * stopped. The owner's design of 2026-12-02, issue #3025, which replaced a line that burned and feared the player it
	 * touched. `ACataclysmFunerealProcession` is the rule on one floor and holds its figures.
	 */
	static const TCHAR* FunerealProcessionKey;

	/**
	 * The row whose wagon rolls to the way out of each floor while the player is with it, and whose dungeon is lost with it.
	 *
	 * "A supply cart must be escorted to the end of the dungeon. If the cart is destroyed, you lose."
	 *
	 * THE COORDINATING SESSION'S FIGURES OF 2026-12-23: `ACataclysmSupplyWagon` is the rule on one floor and holds them.
	 */
	static const TCHAR* SupplyLinesKey;

	/**
	 * The row whose dungeon begins with a debt the player pays in kills, blessed as they pay it and cursed on the
	 * final boss's floor if they have not. Issues #1820 and #41.
	 *
	 * "Players start the dungeon owing a "blood debt" to a war god. As they kill enemies, they reduce the debt,
	 * gaining blessings. However, if they fail to pay off the debt by the end, they are cursed with a powerful
	 * debuff during the boss fight."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no figure; every
	 * figure here is a play-test value:
	 * - THE DEBT is `BloodDebtKillsPerFloor` kills for each floor of the dungeon, at most `BloodDebtMostKills`.
	 * - EVERY `BloodDebtPercentPerBlessing` OF IT PAID blesses the player with `BloodDebtDamageMorePerBlessing` more
	 *   damage, summed.
	 * - UNPAID ON THE DUNGEON'S FINAL BOSS'S FLOOR, the player deals `BloodDebtCurseLessPercent` less damage there.
	 */
	static const TCHAR* BloodDebtKey;

	/**
	 * The row whose containment holds a group the player may choose to release and fight, for their loot, at the
	 * risk of spreading their infection. Issues #1820 and #41.
	 *
	 * "Groups of monsters containing highly infectious diseases have been frozen in time in order to prevent the
	 * diseases they carry from spreading. Players can choose to break the containment to fight these enemies for
	 * great rewards, but doing so risks spreading the infection further."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no figure; every
	 * figure here is a play-test value:
	 * - ONE CONTAINMENT A FLOOR, a floor source the player can destroy, with the Imp's health, placed by Eternal
	 *   Chorus's picker. "FROZEN" IS READ AS NOT YET IN THE WORLD: the group does not exist until it is released.
	 * - IT SHOWS WHAT IT HOLDS: "Quarantine: 5 <creature kind>" under its bar, so breaking it is an informed choice.
	 * - DESTROYED, it releases `QuarantineBreachHeld` creatures of that one kind at `QuarantineBreachRung`, beside
	 *   it. They pay and are the floor's creatures, so the "great rewards" are their rung's drops.
	 * - "SPREADING THE INFECTION": each released creature leaves a Pestilence patch where it dies, Necrotic Ground's
	 *   patch in size, which burns the player standing in it `QuarantineBreachPatchPercentPerSecond` of maximum health
	 *   a second for the rest of the floor.
	 */
	static const TCHAR* QuarantineBreachKey;

	/**
	 * The row whose bloom spreads diseased ground that strengthens creatures, sends waves while it stands, and
	 * sends a last surge when it is destroyed. Issues #1820 and #41.
	 *
	 * "Certain areas of the dungeon are overtaken by massive, living "Infection Blooms," grotesque, pulsating masses
	 * of diseased flesh and tendrils. These blooms slowly spread across the environment, corrupting the terrain and
	 * empowering nearby enemies. If left unchecked, they release waves of plague-ridden creatures that swarm players.
	 * Destroying the bloom halts its spread and weakens affected enemies, but the destruction also triggers a final
	 * surge of toxic spores or pestilent minions as a last defense."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no figure; every
	 * figure here is a play-test value:
	 * - ONE BLOOM A FLOOR, a floor source the player can destroy, "Infection Bloom" under its bar, with the Imp's
	 *   health at Common, placed by Eternal Chorus's picker.
	 * - IT SPREADS: a diseased patch under it from the first beat, and one more every
	 *   `InfectionBloomSecondsBetweenPatches`, each touching one already there as Necrotic Ground's do, to
	 *   `InfectionBloomMostPatches`.
	 * - A CREATURE ON A PATCH deals `InfectionBloomDamageMorePercent` more damage.
	 * - WHILE IT STANDS, `InfectionBloomWaveCreatures` of the floor's kinds come beside it every
	 *   `InfectionBloomSecondsBetweenWaves`.
	 * - DESTROYED, its patches go, and with them the damage they gave; and `InfectionBloomSurgeCreatures` of the
	 *   floor's kinds come beside it at once, the "final surge".
	 */
	static const TCHAR* InfectionBloomKey;

	/**
	 * The row whose creatures drop infested loot that drains the player who takes it. Issues #1820 and #41.
	 *
	 * "All enemies have a chance to drop infested gold and items. Picking up infested loot will apply a stack of
	 * "Infestation" that drains your health over time. However, the more stacks you have, the higher your chance of
	 * finding more infested loot. It's a risk/reward system where you must weigh the benefits of a huge haul against
	 * the dangerous health drain."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no figure; every
	 * figure here is a play-test value:
	 * - ONE INFESTED DROP, sometimes, when one of the floor's creatures dies and pays: `InfestedHoardChancePercentFor`
	 *   of the stacks held. It is exactly one drop, gear or a crafting material in the creature's own ratio, rolled
	 *   at its rarity and magic find as its own drops are, and it is extra to them. The game had no gold drops then,
	 *   so "gold and items" was read as items and materials; since gold drops arrived (issue #2742, 2026-11-18) the
	 *   reading is kept, ruled the same day: no dungeon rule pays gold in that work.
	 * - "INFESTED " IN FRONT OF ITS NAME while it lies on the floor. The mark is lost once it is picked up.
	 * - NEVER COLLECTED AUTOMATICALLY, material or not, so taking it is always a click and always a choice.
	 * - TAKEN BY HAND, IT ADDS ONE STACK, to `InfestedHoardMostStacks`.
	 * - EACH STACK DRAINS `InfestedHoardPercentPerStack` OF MAXIMUM HEALTH A SECOND, summed, dealt as damage over
	 *   time typed Pestilence.
	 * - THE STACKS END WITH THE FLOOR, with the player's death, and with leaving the dungeon.
	 */
	static const TCHAR* InfestedHoardKey;

	/**
	 * The row whose rifts send a hunter every three seconds from the floor's start until the player destroys them.
	 * Issues #1820, #41 and #2864.
	 *
	 * "Portals to the Abyss tear open across the dungeon, several to a floor. From the moment you enter, each rift
	 * sends a demonic creature every 3 seconds to hunt you down, leaving a trail back to its source. A rift is a boss
	 * with great health that must be destroyed to stop it, and the creatures it sends grow stronger the longer it
	 * stays open. The rewards increase with each rift destroyed."
	 *
	 * THE OWNER'S REDESIGN OF 2026-11-23 (#2864), which replaced the rift of 2026-09-25 that opened near the player,
	 * sent three waves and closed when they were killed in time: "maybe more than one should be able to spawn per
	 * floor, and they should spawn an enemy every 3 seconds that hunts you on the floor from the moment you enter, so
	 * you can basically follow the trail back to the source. I think this means the rifts should also be targetable
	 * and able to be killed, but they should spawn as Bosses and have much more health. The enemies the spawn from
	 * them should slowly increase in difficulty the longer the rift is alive." The three seconds are the owner's;
	 * every other figure here is A JUDGEMENT, recorded in `docs/DECISIONS.md`:
	 * - `AbyssalRiftsFor` RIFTS A FLOOR, two, or three on a floor whose plan holds `AbyssalRiftsLargeFloorCells`
	 *   cells or more, placed by Eternal Chorus's picker; NONE on a Horde arena, whose waves already come to the
	 *   player. `ACataclysmRiftCharacter`, "Rift" under its bar, with a visible Demonic zone
	 *   `AbyssalRiftsZoneRadiusCm` across.
	 * - A RIFT IS A BOSS THE PLAYER CAN TARGET AND KILL: the Boss rung, `AbyssalRiftsRiftRung`, and the health the
	 *   floor's enemy score gives an average creature (the Baseline archetype) at that rung, times
	 *   `AbyssalRiftsHealthMultiplier`. No brain, no attack, no modifier; it pays nothing itself and is not one of the
	 *   floor's creatures.
	 * - FROM THE FLOOR'S START, EVERY `AbyssalRiftsSecondsBetweenHunters` A RIFT SENDS ONE HUNTER, a creature of the
	 *   floor's kinds that can close on a player -- not the Corrupted Sentinel, too slow to catch anyone since it began
	 *   to walk (2026-11-27), nor the Gatekeeper, the floor's boss --
	 *   at Common onto a cell within `AbyssalRiftsZoneRadiusCm`, while fewer than
	 *   `AbyssalRiftsMostHuntersPerRift` of its own stand. A hunter notices the player from
	 *   `AbyssalRiftsHunterSightMultiplier` times its own sight, which covers the largest floor, so it walks to the
	 *   player from wherever it was sent. Like Portal Unleashing's creatures, it pays nothing, is raised by the rule and
	 *   is not one of the floor's creatures: a rift left standing would otherwise be unlimited loot and experience.
	 * - A HUNTER IS SENT STRONGER THE LONGER ITS RIFT HAS STOOD: `AbyssalRiftsStrengthPercentPerStep` more health and
	 *   attack damage for every `AbyssalRiftsSecondsPerStrengthStep` the rift has stood, at most
	 *   `AbyssalRiftsMostStrengthSteps` steps (`AbyssalRiftsHunterMultiplierFor`).
	 * - A RIFT KILLED SENDS NO MORE; the hunters it sent stay. Each rift killed is one success: the successes give
	 *   `AbyssalRiftsMagicFindPerSuccess` magic find each, at most `AbyssalRiftsMostMagicFind`, count across the
	 *   dungeon, and end at leaving the dungeon or at the player's death, as ruled on 2026-09-25. The rung a success
	 *   added to later rifts' creatures until #2864 is gone: the rift's age is the difficulty now.
	 */
	static const TCHAR* AbyssalRiftsKey;

	/**
	 * The row whose swarms cross the floor and burn the player they cover, unless the player is in a shelter.
	 * Issues #1820 and #41. PARTLY BUILT: the row's "obscuring vision" waits on the vision system.
	 *
	 * "Periodically, swarms of locusts sweep through the dungeon, obscuring vision and dealing continuous damage.
	 * Players must find shelter or use specific abilities to survive the swarm."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no figure; every
	 * figure here is a play-test value:
	 * - EVERY `SwarmOfLocustsSecondsBetween` A SWARM: a zone `SwarmOfLocustsRadiusCm` across the radius, appearing
	 *   `SwarmOfLocustsAppearsAwayCm` from the player at a random angle and standing there for
	 *   `SwarmOfLocustsWarningSeconds` as its warning, then travelling in a straight line through where the player
	 *   stood when it appeared, at `SwarmOfLocustsSpeedCmPerSecond`, until it has gone `SwarmOfLocustsTravelsCm`.
	 * - WHILE IT COVERS THE PLAYER, once a second, `SwarmOfLocustsPercentPerSecond` of maximum health, typed as the
	 *   row, dealt by the rule's own step and not by the zone -- Infested Veins' pattern -- so a shelter can stop it.
	 * - `SwarmOfLocustsSheltersPerFloor` SHELTERS A FLOOR, one on a Horde arena, kept: visible zones
	 *   `SwarmOfLocustsShelterRadiusCm` across, doing nothing, placed by Eternal Chorus's picker. A player inside
	 *   one takes nothing from a swarm.
	 * - CREATURES ARE NOT BURNED.
	 * - "OBSCURING VISION": while a travelling swarm covers the player, the player's sight is
	 *   `SwarmOfLocustsSightCm`, through the vision system; a shelter does not lift it. Accepted by the coordinating
	 *   session, 2026-09-26. "Use specific abilities" has no rule of its own: moving out of the swarm's line escapes
	 *   it, and resistances meet its damage.
	 */
	static const TCHAR* SwarmOfLocustsKey;

	/**
	 * The row whose floor holds control points the player captures by standing in them while creatures come, each
	 * held point making the player stronger until the floor ends. Issues #1820 and #41.
	 *
	 * "Dungeons in the War cataclysm feature control points that players must capture and hold against waves of
	 * enemies. Holding these points provides strategic advantages, such as summoning allied soldiers, gaining access
	 * to powerful buffs, or opening shortcuts to progress deeper into the dungeon."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25 AND 2026-09-26, AND PARTLY BUILT.
	 * The row states no figure; every figure here is a play-test value:
	 * - `WarzoneControlPointsPerFloor` POINTS A FLOOR, zones `WarzoneControlPointRadiusCm` across the radius, placed
	 *   by Eternal Chorus's picker away from the entrance.
	 * - STANDING IN ONE FOR `WarzoneCaptureSeconds` CAPTURES IT. Stepping out pauses the count; it does not reset it.
	 * - WHILE THE PLAYER CAPTURES ONE, `WarzoneCreaturesPerWave` Common creatures of the floor's kinds come every
	 *   `WarzoneWaveSeconds`, `WarzoneWaveAwayCm` from the point. They pay nothing.
	 * - EACH HELD POINT GIVES `WarzoneDamageMorePercentPerPoint` MORE DAMAGE AND `WarzoneResistancePercentPerPoint`
	 *   RESISTANCE until the floor ends.
	 * - "SUMMONING ALLIED SOLDIERS", ruled 2026-10-01, each a labelled judgement: a captured point brings
	 *   `WarzoneAlliesPerPoint` creatures of the floor's own kinds at `WarzoneAllyRung`, placed beside the point as a
	 *   wave is, and taken onto the player's side by `UCataclysmCommand::Subjugate`. They last the floor: they are
	 *   removed at the floor change before the player's followers are carried, and with the hold on a Horde arena's next
	 *   wave. No Fervour is reserved for them and no cap counts them; A Second Self may choose one. They are marked raised
	 *   by a rule, so one is never the floor's own (issue #2194).
	 * - "OPENING SHORTCUTS" IS BUILT SINCE 2026-10-04, ON HALLS FLOORS: each point has a corridor carved for it when
	 *   the floor is built and closed by a gate, which capturing the point opens. It shortens the walk from the point
	 *   to the exit; where no corridor can, to the entrance; where none can, it is the best shortcut between any two
	 *   places with one end within `WarzoneShortcutNearCells` of the point. The floor panel says which. A Caverns
	 *   floor or a Horde arena has no shortcuts, and the panel says so. See `SoulChainsKey` for the mechanism and its
	 *   measurements. (Until then: "waits on doors and on changing the floor's layout during play".)
	 */
	static const TCHAR* WarzoneControlPointsKey;

	/**
	 * The row whose rivers of waste give the player disease stacks that burn and never run out. Issues #1820 and
	 * #41.
	 *
	 * "The dungeon is an actual cesspool, filled with rivers of toxic waste that will spread disease stacks to
	 * the player. These disease stacks do not time out and must be cleansed."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no figure; every
	 * figure here is a play-test value:
	 * - `RawSewageRiversPerFloor` RIVERS A FLOOR, one on a Horde arena, kept: each a straight line of marks across
	 *   the floor, Wings of the Host's feathers, through a cell Eternal Chorus's picker gives, doing no damage.
	 * - ENTERING A RIVER ADDS A STACK, and each further `RawSewageSecondsPerStack` in it adds another, at most
	 *   `RawSewageMostStacks`.
	 * - EACH STACK BURNS `RawSewagePercentPerStack` OF MAXIMUM HEALTH A SECOND, summed, typed as the row: the
	 *   rule's own burn in Plague Convergence's pattern, a share of maximum health, and NOT the Disease ailment.
	 * - THE STACKS ARE THE DUNGEON'S. They stay on later floors, with the row or not, and clear when a floor's boss
	 *   dies or the player dies, as Wasting Sickness's do, AND WHEN THE PLAYER IS CLEANSED, since 2026-09-26:
	 *   `UCataclysmDebuffs::Cleanse`, heard by the dungeon game mode, which the enchantment "You are cleansed every 5
	 *   seconds" calls since its row was written on 2026-10-05, and Grim Totems' Cleanse choice when that change moves.
	 */
	static const TCHAR* RawSewageKey;

	/**
	 * The row whose floor has a guide the player must keep near: it walks to the exit, and a player further from it
	 * than its chain takes more damage. Issues #1820 and #41.
	 *
	 * "Players are chained to a demonic guide that walks to the exit. Straying too far from it, more than 12 meters,
	 * makes them take increased damage and lose 2% of their maximum health every second." The row's sentence since
	 * 2026-12-02 (`tools/reapply_demonic_guide_straying_workbook_edit.py`); until then it named no figure and no drain.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25 AND 2026-09-26. The row states no
	 * figure; every figure here is a play-test value:
	 * - THE GUIDE IS AN IMP AT THE COMMON RUNG, raised at the entrance of each new arena. It cannot be hurt, pays
	 *   nothing, takes no hostile action, and is labelled "Guide" under its health bar.
	 * - IT WALKS TO THE FLOOR'S EXIT AT `DemonicGuideWalkShareOfPlayer` OF THE PLAYER'S OWN WALK SPEED, read at every
	 *   step, and waits once the player is further from it than `DemonicGuideWaitsBeyondCm`, UNTIL THE PLAYER IS BACK
	 *   INSIDE ITS CHAIN. Issue #2790: it walked at the Imp's own 650 cm/s against the player's 400, and walked on again
	 *   at 15 m, outside its chain, so a player following it could not get back inside. The creature brain walks it;
	 *   see `bGuidesThePlayerForTheFloorRule` and `ACataclysmEnemyCharacter::GuideWalkSpeedCmPerSecond`.
	 * - BEYOND `DemonicGuideChainCm` FROM IT, THE PLAYER TAKES `DemonicGuideDamageTakenMorePercent` MORE DAMAGE, AND
	 *   LOSES `DemonicGuideStrayHealthPercentPerSecond` OF MAXIMUM HEALTH EVERY SECOND, dealt as damage over time typed
	 *   as the row. The owner's ruling of 2026-12-02, on "You don't take damage if you move away from it": "Damage over
	 *   time ... while you are beyond the distance, you lose a share of your maximum health every second (figure
	 *   delegated), with a visible tether/warning, and the increased damage taken stays too."
	 * - WHILE THE PLAYER IS BEYOND IT, A TETHER IS DRAWN FROM THE PLAYER TO THE GUIDE (`ACataclysmDeviceWire`, in
	 *   `DemonicGuideTetherColourHex`), and taken away when the player is back. Nothing holds the player back.
	 * - THE GUIDE IS MARKED BY A STEADY RING AT ITS FEET, moved with it and never drawn again, the footprints' yellow.
	 *   Until 2026-12-02 its chain was a ground zone of the chain's radius, spawned again every metre the guide walked,
	 *   and the owner found "that flashing pulse effect it has is super annoying".
	 */
	static const TCHAR* DemonicGuideKey;

	/**
	 * The row where veins in the walls poison the ground around them, grow back when destroyed, and
	 * summon guardians when too many are destroyed. Issues #1820 and #41.
	 *
	 * "Living tunnels and walls pulsate with veins of infectious growths that create a toxic
	 * environment. Players can choose to destroy these veins to temporarily cleanse the area, but
	 * destroying too much summons toxic "guardians" from the infection."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no
	 * figure; every figure here is a play-test value:
	 * - `InfestedVeinsPerFloor` VEINS A FLOOR, on floor cells beside a wall -- at least one of the four
	 *   neighbours not floor -- at least `EternalChorusApartCm` from the entrance and from each other;
	 *   ONE on a Horde arena, kept. A floor with fewer such cells has fewer veins.
	 * - EACH IS A VEIN THE PLAYER DESTROYS, `ACataclysmVeinCharacter`: a creature with no brain, attack or
	 *   ability, with the Imp's health, saying "Vein" under its bar, paying nothing, raised by the rule
	 *   and not one of the floor's creatures.
	 * - AROUND EACH LIVING VEIN, a visible zone `InfestedVeinsRadiusCm` across the radius where the player
	 *   loses `InfestedVeinsPercentPerSecond` of maximum health a second. The player only.
	 * - "TEMPORARILY CLEANSE": destroying a vein takes its zone away, and a new vein grows on the same
	 *   cell `InfestedVeinsRegrowSeconds` later, at full health and with its zone.
	 * - "DESTROYING TOO MUCH": the `InfestedVeinsDestroyedBeforeGuardians`-th vein destroyed on a floor --
	 *   regrown ones counted -- summons `InfestedVeinsGuardians` creatures of the floor's own kinds at the
	 *   Elite rung beside it, ONCE a floor, or once an arena on a Horde floor. They pay and are the
	 *   floor's creatures.
	 */
	static const TCHAR* InfestedVeinsKey;

	/**
	 * The row whose slain creatures leave carcasses that become carrion feeders unless burned, every carcass eaten
	 * making the feeders stronger. Issues #1820 and #41.
	 *
	 * "Rotting carcasses attract swarms of carrion feeders that consume the bodies, growing stronger and more numerous
	 * with each corpse. Players can prevent this by burning bodies with fire-based abilities or finding "purification
	 * altars" to consecrate the area."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25, 2026-09-26 AND 2026-09-30, AND
	 * BUILT. The row states no figure; every figure here is a play-test value:
	 * - A FLOOR CREATURE SLAIN LEAVES A CARCASS where it died: a floor source labelled "Carcass" that cannot be hurt.
	 *   A creature a rule raised, a floor source and a feeder leave none.
	 * - A CARCASS NOT BURNED WITHIN `CarrionFeastEatenAfterSeconds` IS EATEN: it goes, and a feeder of the floor's
	 *   kinds at Common stands in its place, while fewer than `CarrionFeastMostFeeders` stand.
	 * - EACH CARCASS EATEN MAKES EVERY FEEDER `CarrionFeastStrongerPercentPerCarcass` STRONGER in damage and health,
	 *   up to `CarrionFeastMostStacks` carcasses. Feeders pay as the floor's creatures do.
	 * - A HIT CARRYING `Element.Demonic`, THIS PROJECT'S FIRE, BURNS A CARCASS: it goes and no feeder comes.
	 * - THE "PURIFICATION ALTARS", SINCE 2026-09-30: `CarrionFeastAltarsPerFloor` a floor, `CarrionFeastAltarsPerHordeArena`
	 *   on a Horde arena kept across its waves, placed by Eternal Chorus's picker: a floor object named "Purification
	 *   Altar" offering "Consecrate", which goes once used. Consecrating draws a Celestial zone
	 *   `CarrionFeastAltarRadiusCm` across the altar, lasting the floor: every carcass lying inside burns at once, and
	 *   every one that falls inside later burns on the next beat, through the burn a Demonic hit makes. Feeders already
	 *   standing are not touched.
	 */
	static const TCHAR* CarrionFeastKey;

	/** A Purification Altar's one choice. */
	static constexpr const TCHAR* CarrionFeastConsecrate = TEXT("Consecrate");

	/**
	 * The row whose Plaguebearer strengthens every other creature of the floor and runs from the player. Issues #1820
	 * and #41.
	 *
	 * "One random elite on each floor is a "Plaguebearer." This enemy doesn't directly attack you, but it constantly
	 * applies a stacking disease debuff to all other enemies in the dungeon. The Plaguebearer's debuff increases the
	 * damage of other enemies by 5% per stack, to a maximum of 10 stacks. The Plaguebearer will flee when you get close,
	 * forcing you to hunt it down to make the rest of the floor manageable."
	 *
	 * THE ROW STATES 5% A STACK AND 10 STACKS. RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION,
	 * 2026-09-30, every other figure a play-test value, AND BUILT:
	 * - ONE A FLOOR: a random floor creature at the Elite rung, or a Common raised to it when the floor has no Elite;
	 *   never a boss or the Gatekeeper. It never attacks (`TakesNoHostileAction`) and stands when it is not fleeing.
	 * - IT FLEES while the player is within `PlaguebearerFleeWithinCm`, through `FleeFrom`, which is not fear.
	 * - EVERY `PlaguebearerSecondsBetweenStacks` every other floor creature gains a stack, up to
	 *   `PlaguebearerMostStacks`; a creature that comes later joins at the count. `PlaguebearerDamagePercentPerStack`
	 *   more damage a stack, ADDED, so 1 + 0.05n: +50% at ten. Through its own key of the damage map.
	 * - ITS DEATH clears every stack at once, and no more come that floor. A new floor starts again at nought.
	 * - THE DISEASE IS NOT THE PLAYER'S DISEASE AILMENT, which deals damage (the design document's ailment table);
	 *   this one only raises damage.
	 */
	static const TCHAR* PlaguebearerKey;

	/**
	 * The row where a group whose leader dies runs from the player, and comes back stronger if it gets away. Issues
	 * #1820 and #41.
	 *
	 * "Certain enemies panic and flee when their leader dies, but if allowed to escape, they return later with
	 * reinforcements."
	 *
	 * THE ROW STATES NO FIGURE. RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-30, every
	 * figure a play-test value, AND BUILT:
	 * - A LEADER is the highest-rung creature of a group of two or more that the floor was populated with, when that
	 *   rung is `MoraleBreakLeaderLowestRung` (Elite) or above; ties to the first placed. A group of Commons has none,
	 *   which is what makes "certain enemies" true. It says "Leader" under its bar.
	 * - ITS DEATH makes the living rest of ITS OWN group panic: they run from the player through `FleeFrom`, which is
	 *   not fear, refreshed each beat, and say "Panicked".
	 * - `MoraleBreakFleeSeconds` after the death, each panicked creature still alive and farther than
	 *   `MoraleBreakEscapeBeyondCm` from the player has ESCAPED: it leaves the floor without dying, so no loot, no
	 *   experience and no death rule. One nearer stops running and fights on.
	 * - `MoraleBreakReturnSeconds` after escaping, the escaped come back at their group's middle cell, each at its own
	 *   rung, with `MoraleBreakReinforcementsPerEscapee` more of its kind at `MoraleBreakReinforcementRung` (Common).
	 *   Once only: what comes back belongs to no group. Every one pays as its rung does. Forgotten on leaving the floor.
	 * - THE ESCAPED COUNT AS LIVING until they return, so the floor is not cleared while they are away.
	 * - A LEADER CARRYING `Generic_Horde_Leader` RALLIES ITS GROUP INSTEAD: that modifier enrages its allies on its
	 *   death, the creature's own rule is the more specific, and the two cannot both happen. Nobody panics.
	 */
	static const TCHAR* MoraleBreakKey;

	/**
	 * The row where a creature's touch puts a stack on the player instead of damage, and every hit the player lands
	 * costs them a share of the struck creature's health for each stack. Issues #1820 and #41.
	 *
	 * "Enemies no longer deal damage on contact. Instead, they apply a stacking "Contagion" debuff. When you hit an
	 * enemy, you take a percentage of their total health as damage for every stack of the debuff. The only way to
	 * remove the debuff is to kill the enemy that applied it."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-30, every figure a play-test value, AND
	 * BUILT:
	 * - CONTACT IS A CREATURE'S BASIC ATTACK (`ACataclysmEnemyCharacter::AttackTarget`) at the player. It deals nothing
	 *   and adds `ContagiousTouchStacksPerTouch`, up to `ContagiousTouchMostStacks` in total. Charges, stomps, leaps,
	 *   projectiles and auras still deal damage.
	 * - EVASION STOPS A STACK, asked of the damage calculation's own evasion step through the whole pipeline; block,
	 *   which only halves a blow, does not.
	 * - EACH CREATURE COUNTS THE STACKS IT APPLIED (`ContagionStacksApplied`); the player carries the sum over the
	 *   living, so killing a creature removes exactly its stacks.
	 * - EACH HIT THE PLAYER LANDS on a creature costs the player `ContagiousTouchPercentPerStack` of THAT creature's
	 *   maximum health for every stack carried, charged per hit, so an area skill striking ten creatures pays ten
	 *   times: the literal reading. Minions' hits do not count. Dealt from the floor's hazard source, typed as the row
	 *   as Raw Sewage's burn is, as an area blow so it cannot be evaded, and so never heard as the player's own hit.
	 */
	static const TCHAR* ContagiousTouchKey;

	/**
	 * The row where creatures walk to drops on the floor and eat them, growing stronger. Issues #1820 and #41.
	 *
	 * "Enemies actively seek out and consume dropped items, denying players their rewards and getting stronger with
	 * each item eaten."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-30, every figure a play-test value, AND
	 * BUILT:
	 * - EVERY DROP ON THE FLOOR IS EATEN, gear and material, EXCEPT The Infested Hoard's (`bInfested`): that drop
	 *   exists so the player chooses whether to take it and its risk, and a creature eating it would remove the other
	 *   rule's choice. `FamishedBeastsEats` is the one place that says so.
	 * - A CREATURE OF THE FLOOR'S KINDS with a drop within `FamishedBeastsSeekWithinCm` walks to the nearest and eats
	 *   it before chasing the player, unless the player is within its attack reach, where it fights.
	 * - WITHIN `FamishedBeastsEatWithinCm`, the roam's acceptance radius, it eats the drop at once. GONE FOR GOOD: the
	 *   row's own "denying players their rewards".
	 * - EACH DROP EATEN makes it `FamishedBeastsStrongerPercentPerDrop` stronger in damage and maximum health, added,
	 *   up to `FamishedBeastsMostStacks`: Carrion Feast's figures and shape, on its own key of the damage map. It pays
	 *   as its rung does, and nothing extra.
	 */
	static const TCHAR* FamishedBeastsKey;

	/**
	 * The row whose relics the player activates for a short buff that brings spirits after them. Issues #1820 and
	 * #41.
	 *
	 * "Scattered throughout the dungeon are ancient relics of war that can be activated to give powerful but temporary
	 * buffs. However, activating a relic also summons the spirits of fallen warriors who will relentlessly pursue the
	 * players until they are defeated."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-30, every figure a play-test value, AND
	 * BUILT:
	 * - `BattlefieldRelicsPerFloor` RELICS A FLOOR, `BattlefieldRelicsPerHordeArena` ON A HORDE ARENA, kept across its
	 *   waves, placed by Eternal Chorus's picker. Each is a floor object named for its kind -- "Battlefield Relic of
	 *   Fury" -- not "Relic", which is the name of an equipment slot. It offers "Activate", and goes once activated.
	 * - EACH IS ONE OF THREE KINDS, drawn when it is placed, each lasting `BattlefieldRelicsSeconds`: FURY,
	 *   `BattlefieldRelicsFuryDamageMorePercent` more damage; HASTE, `BattlefieldRelicsHasteAttackSpeedMorePercent`
	 *   more attack speed and `BattlefieldRelicsHasteSpeedMorePercent` more movement speed; BULWARK,
	 *   `BattlefieldRelicsBulwarkResistance` on every resistance. The same kind again refreshes its time; different
	 *   kinds add together. The buffs end with the floor.
	 * - ACTIVATING BRINGS `BattlefieldRelicsSpiritCount` SPIRITS: creatures of the floor's kinds at Common,
	 *   `BattlefieldRelicsSpiritAwayCm` from the relic, noticing the player from anywhere on the floor. They say
	 *   "Spirit", are the floor's creatures, pay as their rung does and stay on their floor. The buff and the spirits
	 *   are independent: killing the spirits changes nothing about the buff.
	 * - WHAT A "SPIRIT OF A FALLEN WARRIOR" IS AS A CREATURE is a question for the owner; until then it is a stand-in of
	 *   the floor's own kinds, as the Vampire Lord is.
	 */
	static const TCHAR* BattlefieldRelicsKey;

	/** A Battlefield Relic's one choice. */
	static constexpr const TCHAR* BattlefieldRelicsActivate = TEXT("Activate");

	/**
	 * The row whose chests either give a boss's loot or let out waves of creatures. Issues #1820 and #41.
	 *
	 * "Random chests appear throughout the dungeon. Opening them can either grant powerful rewards or unleash waves of
	 * chaos-spawned enemies, forcing players to gamble on their luck."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-30, every figure a play-test value, AND
	 * BUILT:
	 * - `PandorasBoxPerFloor` BOXES A FLOOR, `PandorasBoxPerHordeArena` ON A HORDE ARENA, kept across its waves, placed
	 *   by Eternal Chorus's picker: floor objects named "Pandora's Box" offering "Open". A box goes once opened.
	 * - ONE OUTCOME, NOT BOTH: the row says "either ... or". One roll from 0 to 100, pinned for tests by
	 *   `Cataclysm.PandorasBoxRoll`: below `PandorasBoxUnleashBelow` it lets out the waves; otherwise it gives the
	 *   reward.
	 * - THE REWARD is the drops of a kill at `PandorasBoxRewardRung` (the Boss rung) at the box, with the player's own
	 *   magic find and loot quantity, through `UCataclysmDropSpawner::SpawnDropsFor`: no new rarity floor.
	 * - THE WAVES: `PandorasBoxWaveCount` waves of `PandorasBoxWaveSize` creatures of the floor's kinds, their rung drawn
	 *   as usual, `PandorasBoxWaveAwayCm` from the box, noticing the player from anywhere on the floor, each saying
	 *   "Chaos Spawn". The next wave comes once the last is all dead. They are the floor's creatures, pay as their rung
	 *   does and stay on their floor.
	 */
	static const TCHAR* PandorasBoxKey;

	/** A Pandora's Box's one choice. */
	static constexpr const TCHAR* PandorasBoxOpen = TEXT("Open");

	/**
	 * The row whose beacons the player activates, each making every creature of the dungeon hit harder and the player
	 * find better loot, for the rest of the dungeon. Issues #1820 and #41.
	 *
	 * "Each floor contains an Infernal Beacon. Enemies in the dungeon gain a stacking power score buff per beacon
	 * activated while the player gains a stacking magic find buff."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-30, every figure a play-test value, AND
	 * BUILT:
	 * - `InfernalBeaconsPerFloor` A FLOOR, `InfernalBeaconsPerHordeArena` ON A HORDE ARENA, placed by Eternal Chorus's
	 *   picker: a floor object named "Infernal Beacon" offering "Activate", which goes once activated. One left alone
	 *   does nothing.
	 * - EACH ACTIVATED ADDS ONE STACK FOR THE REST OF THE DUNGEON; leaving the dungeon clears the count.
	 * - "POWER" IS DAMAGE ONLY, by Pestilent Empowerment's ruling of 2026-09-25: each stack gives every creature
	 *   `InfernalBeaconsDamagePercentPerStack` more damage, added, capped at `InfernalBeaconsMostDamagePercent`, through
	 *   its own key of the damage map, written on the beat from the floor it was activated on. With Pestilent
	 *   Empowerment the two keys stack as separate keys.
	 * - THE PLAYER GAINS `InfernalBeaconsMagicFindPerStack` MAGIC FIND A STACK, added, capped at
	 *   `InfernalBeaconsMostMagicFind`.
	 */
	static const TCHAR* InfernalBeaconsKey;

	/** An Infernal Beacon's one choice. */
	static constexpr const TCHAR* InfernalBeaconsActivate = TEXT("Activate");

	/**
	 * The row whose banner the player plants: an aura for standing inside it, doubled once it has been held through the
	 * waves it draws. Issues #1820 and #41.
	 *
	 * "Players can plant a "War Banner" that grants significant buffs in a radius but also attracts waves of enemies.
	 * The banner must be defended for a certain period to gain its full benefits."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-30, every figure a play-test value, AND
	 * BUILT:
	 * - `WarBannerPerFloor` A FLOOR, `WarBannerPerHordeArena` ON A HORDE ARENA, placed by Eternal Chorus's picker: a
	 *   floor object named "War Banner" offering "Plant the banner". IT PLANTS WHERE IT STANDS: THE PLAYER CHOOSES WHEN
	 *   TO PLANT IT BUT NOT WHERE. A "plant here" key would need editor input assets, and is not built.
	 * - PLANTED, a zone `WarBannerRadiusCm` across, drawn as War, lasting the floor. While the player stands inside:
	 *   `WarBannerDamageMorePercent` more damage and `WarBannerResistance` on every resistance.
	 * - DEFENDING IS STANDING INSIDE. `WarBannerHoldSeconds`, counted only while the player is inside, never reset; a
	 *   wave of `WarBannerWaveSize` creatures of the floor's kinds AS IT IS PLANTED and after every
	 *   `WarBannerWaveEverySeconds` of it, and NONE AS THE HOLD COMPLETES: at 0, 15, 30 and 45 s, four in all.
	 *   `WarBannerWaveAwayCm` from the banner, noticing the player from anywhere on the floor, each saying "Assailant".
	 *   They are the floor's creatures, pay as their rung does and stay on their floor.
	 * - HELD: the waves stop and the aura inside becomes `WarBannerHeldDamageMorePercent` and `WarBannerHeldResistance`
	 *   for the rest of the floor.
	 * - THE BANNER CANNOT BE HARMED: "defended" is holding the ground, since no creature attacks an object.
	 */
	static const TCHAR* WarBannerKey;

	/** A War Banner's one choice. */
	static constexpr const TCHAR* WarBannerPlant = TEXT("Plant");

	/**
	 * The row whose altar at a floor's end asks a price to go on: health, a potion drink or materials, or angels.
	 * Issues #1820 and #41.
	 *
	 * "At the end of each floor, players must pay a tithe (e.g., currency, consumables, health) to progress. Refusing or
	 * offering too little summons a horde of angels that attack with relentless zeal."
	 *
	 * THE OWNER DECIDED, 2026-09-30, asked by the coordinating session: payable in HEALTH, A POTION DRINK and CRAFTING
	 * MATERIALS, all three built now; CURRENCY is added once gold exists, since the game has none yet.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-30, every figure a play-test value, AND
	 * BUILT:
	 * - A floor object named "Tithe Altar" ON THE EXIT CELL OF EVERY FLOOR BUT THE LAST, and on each wave of a Horde
	 *   arena but the last. ANOTHER ALTAR AT THE EXIT GOES ONE CELL APART, never on the same cell: see
	 *   `ACataclysmDungeonGameMode::ExitAltarWorld`.
	 * - THE BASE PRICES, one paid whole -- fixed outside an Ascendant; in one, all three scale with the Edict strength,
	 *   the health share capped, see `ForcedTithesHealthPercentAt` below: `ForcedTithesHealthPercent` of maximum health
	 *   taken from current health, never
	 *   leaving less than 1; `ForcedTithesPotionCharges` charges from the fullest potion slot; `ForcedTithesMaterials` of
	 *   the most plentiful crafting material carried. A PRICE THE PLAYER CANNOT PAY IS SHOWN AND REFUSED; no partial
	 *   offer. Paying, the altar goes.
	 * - "Refuse" BRINGS THE ANGELS AT ONCE, beside the altar, and the altar goes. LEAVING UNPAID IS REFUSING: the angels
	 *   come at the next floor's entrance, or on a Horde arena at the entrance as the next wave arrives.
	 * - THE ANGELS: `ForcedTithesAngelCount` creatures of the floor's kinds at Common, `ForcedTithesAngelsAwayCm` from
	 *   where they come, noticing the player from anywhere on the floor, each saying "Angel". They are the floor's
	 *   creatures and pay as their rung does. What an angel is, is the owner's content question for later; these stand
	 *   in for one.
	 */
	static const TCHAR* ForcedTithesKey;

	/** A Tithe Altar's four choices: the three prices and the refusal. */
	static constexpr const TCHAR* ForcedTithesPayHealth = TEXT("Health");
	static constexpr const TCHAR* ForcedTithesPayPotion = TEXT("Potion");
	static constexpr const TCHAR* ForcedTithesPayMaterials = TEXT("Materials");
	static constexpr const TCHAR* ForcedTithesRefuse = TEXT("Refuse");

	/**
	 * Forced Tithes' three prices at `Strength` times their base, the strength of an Edict on the floor being walked
	 * (`ACataclysmDungeonGameMode::EdictStrengthHere`: 1 outside an Ascendant). Since 2026-10-22, as the coordinating
	 * session ruled that day under the owner's delegation, verbatim: "TITHE: scale all three prices together by the
	 * multiplier, and keep the 8 angels fixed, as you recommend, with one cap. The health price is capped at 50% of
	 * maximum health, the same cap as Vigil's smite: an uncapped 20% reaches 158% at floor 70, which no player could
	 * pay. The potion-charge and material prices are uncapped."
	 *
	 * THE HEALTH SHARE is `ForcedTithesHealthPercent` times the strength, held at `ForcedTithesMostHealthPercent`.
	 * THE CHARGES AND THE MATERIALS are whole numbers: the base times the strength, ROUNDED HALF UP
	 * (`FMath::RoundToInt`, so 12.5 charges are 13), and never below the base. A strength below 1 is read as 1. The
	 * altar shows and charges these same numbers. THE ANGELS DO NOT SCALE.
	 */
	static float ForcedTithesHealthPercentAt(float Strength)
	{
		return FMath::Min(ForcedTithesHealthPercent * FMath::Max(1.0f, Strength), ForcedTithesMostHealthPercent);
	}

	static int32 ForcedTithesPotionChargesAt(float Strength)
	{
		const int32 Base = FMath::RoundToInt(ForcedTithesPotionCharges);
		return FMath::Max(Base, FMath::RoundToInt(ForcedTithesPotionCharges * FMath::Max(1.0f, Strength)));
	}

	static int32 ForcedTithesMaterialsAt(float Strength)
	{
		return FMath::Max(ForcedTithesMaterials,
						  FMath::RoundToInt(static_cast<float>(ForcedTithesMaterials) * FMath::Max(1.0f, Strength)));
	}

	/** Forced Tithes' health price for this maximum health, at `Strength`. */
	static float ForcedTithesHealthPrice(float MaximumHealth, float Strength = 1.0f)
	{
		return MaximumHealth * ForcedTithesHealthPercentAt(Strength) / 100.0f;
	}

	/** Whether a player at this health can pay the health price: it never leaves them below 1. */
	static bool ForcedTithesHealthIsAffordable(float Health, float MaximumHealth, float Strength = 1.0f)
	{
		return Health - ForcedTithesHealthPrice(MaximumHealth, Strength) >= 1.0f;
	}

	/**
	 * The row whose altar at a floor's end offers pacts: a buff for the next floor, a curse for the rest of the dungeon.
	 * Issues #1820 and #41.
	 *
	 * "Players are offered pacts by the dungeon at the end of each floor. Accepting a pact grants a powerful buff for
	 * the floor but applies a curse for the rest of the dungeon."
	 *
	 * THE OWNER DECIDED, 2026-09-30, asked by the coordinating session: THE FIVE PACTS AS DRAFTED, names and figures,
	 * Greed's curse on the creatures approved. Each a buff for the next floor and a curse for the rest of the dungeon:
	 * - WRATH: `PactWrathDamageMorePercent` more damage / `PactWrathMaxHealthLessPercent` less maximum health.
	 * - HASTE: `PactHasteSpeedMorePercent` more attack and movement speed / `PactHasteCurseResistance` off every
	 *   resistance.
	 * - THE BULWARK: `PactBulwarkResistance` on every resistance / `PactBulwarkSpeedLessPercent` less movement speed.
	 * - GREED: `PactGreedMagicFind` magic find / every creature `PactGreedCreatureDamagePercent` more damage, on its
	 *   own key of the damage map.
	 * - BLOOD: `PactBloodDamageMorePercent` more damage / `PactBloodHealingLessPercent` less healing received.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-30, AND BUILT:
	 * - A floor object named "Pact Altar" ON THE EXIT CELL OF EVERY FLOOR BUT THE LAST, and on each wave of a Horde
	 *   arena but the last. ANOTHER ALTAR AT THE EXIT GOES ONE CELL APART: see
	 *   `ACataclysmDungeonGameMode::ExitAltarWorld`.
	 * - `PactsOffered` OF THE FIVE OFFERED, DIFFERENT EACH FLOOR; AT MOST ONE ACCEPTED, and the altar goes then.
	 * - THE BUFF LASTS THE NEXT FLOOR. THE CURSE LASTS UNTIL THE PLAYER LEAVES THE DUNGEON; it is not cleansed, and
	 *   curses add, the same pact twice included.
	 * - A PACT'S CURSE COUNTS `StacksAFloor` TIMES since 2027-01-01, and its button says the figure that adds up to.
	 */
	static const TCHAR* PactOfTemptationKey;

	/** The five pacts, in the order the altar lists them. */
	static constexpr int32 PactWrath = 0;
	static constexpr int32 PactHaste = 1;
	static constexpr int32 PactBulwark = 2;
	static constexpr int32 PactGreed = 3;
	static constexpr int32 PactBlood = 4;
	static constexpr int32 PactKinds = 5;

	/** A pact's name, "Wrath" to "Blood", which is also its choice's key; "" for no pact. */
	static const TCHAR* PactName(int32 Pact);

	/** The pact a choice's key names, or INDEX_NONE. */
	static int32 PactOfChoice(FName ChoiceKey);

	/** A pact's button: "Pact of Wrath: 50% more damage next floor; 20% less maximum health for the dungeon", the curse at
	 *  the stacks of it taking the pact here adds. */
	static FString PactButtonLabel(int32 Pact, int32 CurseStacks);

	/** A pact's curse at this many of it, for the panel: "-10% health", "creatures +20% damage". */
	static FString PactCurseText(int32 Pact, int32 Taken);

	/** What every creature's damage is multiplied by for this many Pacts of Greed taken: 10% more each, added. */
	static float PactGreedDamageMultiplier(int32 Taken)
	{
		return 1.0f + FMath::Max(Taken, 0) * PactGreedCreatureDamagePercent / 100.0f;
	}

	/** The pact fields of the player's floor effects: this floor's buff, and the curses of every pact taken. */
	static void WritePactEffects(FCataclysmPlayerFloorEffects& Into, int32 BuffPact, const TArray<int32>& CursesTaken);

	/**
	 * The row where every choice at a floor object costs health and leaves a bleed for the rest of the dungeon. Issues
	 * #1820 and #41.
	 *
	 * "Interacting with chests, shrines, or levers costs a percentage of current HP. Gain a permanent, uncleansable
	 * stack of bleed each time."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-30, every figure a play-test value, AND
	 * BUILT:
	 * - EVERY CHOICE AT ANY FLOOR OBJECT COSTS, on a floor carrying the row; the panel's "Leave" does not, and neither
	 *   does PAYING A TITHE. Opening a Pandora's Box and accepting a pact do cost. See `BloodPriceIsAsked`.
	 * - `BloodPriceHealthPercent` OF CURRENT HEALTH, read before the choice acts, and NEVER KILLS: it leaves at least 1.
	 * - ONE BLEED STACK A CHOICE, for the rest of the dungeon, at most `BloodPriceMostStacks`: `BloodPricePercentPerStack`
	 *   of maximum health a second a stack, dealt once a second as damage over time typed as the row, from the floor's
	 *   hazard source; the player carries `Keyword.DoT.Bleed` while any stack is held. NOT REMOVED BY A CLEANSE.
	 * - Each button says "(costs 10% health)"; the panel says the stacks, the bleed and the price.
	 */
	static const TCHAR* BloodPriceKey;

	/** Whether a choice at an object the rule of this key placed costs the blood price: every one but a tithe paid. */
	static bool BloodPriceIsAsked(FName RuleKey, FName ChoiceKey)
	{
		return RuleKey != FName(ForcedTithesKey) || ChoiceKey == FName(ForcedTithesRefuse);
	}

	/** The blood price at this current health: its share, leaving at least 1, and nothing from 1 or less. */
	static float BloodPriceCost(float CurrentHealth)
	{
		return FMath::Max(0.0f, FMath::Min(CurrentHealth * BloodPriceHealthPercent / 100.0f, CurrentHealth - 1.0f));
	}

	/** The bleed a second at this many stacks, as a percentage of maximum health, at most the cap's. */
	static float BloodPricePercentPerSecond(int32 Stacks)
	{
		return FMath::Clamp(Stacks, 0, BloodPriceMostStacks) * BloodPricePercentPerStack;
	}

	/**
	 * The row where a floor not cleared in time doubles its creatures. Issues #1820 and #41.
	 *
	 * "A divine timer per floor; if it expires before the floor is cleared, all enemies gain doubled
	 * damage and resistances."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. "Doubled" is the row's;
	 * the time is a play-test value and UNMEASURED:
	 * - `TrialOfEnduranceSeconds` A FLOOR, counted from when the floor is placed.
	 * - "CLEARED" IS NO LIVING CREATURE LEFT IN THE FLOOR'S CREATURE LIST, the creatures other rules add
	 *   included and the floor sources, which are not the floor's creatures, not.
	 * - CLEARED IN TIME, the clock stops and nothing happens; a creature arriving later does not start it.
	 * - RUN OUT, every creature on the player's other side but a floor source deals
	 *   `TrialOfEnduranceDamageMultiplier` times its damage and holds `TrialOfEnduranceResistanceMultiplier`
	 *   times its own all-resistance, until the floor ends; later arrivals on the next beat.
	 * - NO TIMER ON A HORDE FLOOR, whose next wave walks in by design before the last is cleared.
	 */
	static const TCHAR* TrialOfEnduranceKey;

	/**
	 * The row whose floor the player sees only a short way across: creatures beyond the player's sight are hidden, and
	 * the camera is darkened. Issues #1820 and #41. The first rule to use the vision system (`SightRadiusFor`,
	 * `ACataclysmDungeonGameMode::PlayerSightRadiusCm`).
	 *
	 * "Vision is limited by a thick battlefield fog. Players can only see a short distance ahead, making ambushes
	 * frequent and navigating difficult."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-26: `FogOfWarSightCm` of sight, the
	 * distance a drop's or a floor object's name is shown from. A play-test value.
	 */
	static const TCHAR* FogOfWarKey;

	/**
	 * The row whose floor is dark but for a small light around the player: creatures outside it are hidden and, while
	 * outside it, deal more damage and attack faster. Issues #1820 and #41. On the vision system.
	 *
	 * "The dungeon is pitch black. A single, small orb of light follows the player, but it is not enough to illuminate
	 * the entire dungeon. Enemies that are not in the light are completely invisible, and they gain a permanent
	 * "Invisible Stalker" buff that grants them 100% more damage and 50% faster attack speed."
	 *
	 * DECIDED BY THE OWNER, 2026-09-26: the Invisible Stalker buff holds only while the creature is outside the light
	 * and goes when it enters; "permanent" means it has no timer. The light is `BlackestShadowLightCm`, the player's
	 * sight on such a floor, a play-test value accepted by the coordinating session. "Completely invisible" is the
	 * body, bar and name, not the telegraph, as ruled for the vision system.
	 */
	static const TCHAR* BlackestShadowKey;

	/**
	 * The row whose enemies evade more: "Every enemy has at least 25% evasion."
	 *
	 * RULED BY THE OWNER, 2026-12-28, from play: "Shadowy Enemies should probably just give all mobs like a high evasion
	 * chance. Right now it seems really annoying to deal with." Until then a creature took no damage until a light or a
	 * fire hit reached it. `ShadowyEnemiesEvasionPercent` IS THE FLOOR OF A CREATURE'S OWN EVASION AND NOT AN ADDITION TO
	 * IT: an Imp, which evades 25% by nature, stays at 25. The higher of the two, because a sum would make the quick
	 * creatures evade half of all hits, twice as annoying as what the owner took off. EVASION'S OWN RULES HOLD: area
	 * damage and damage over time are not evaded, and Overwhelm lowers it. Every enemy: bosses, waves and raised creatures too, and
	 * not a player's thrall or a floor source.
	 */
	static const TCHAR* ShadowyEnemiesKey;

	/**
	 * The player's sight on a floor carrying these rows: the smallest radius any of them asks for, in centimetres, or 0
	 * for unlimited. The vision system's one source of the radius, so a rule asks here and nothing else writes it.
	 * Issues #1820 and #41.
	 */
	static float SightRadiusFor(const TArray<FName>& Modifiers);

	/**
	 * The row where a kill of the player's may leave a voidling that comes for the player and, reaching
	 * them, takes some of their power until they stand in light. Issues #1820 and #41.
	 *
	 * "Every enemy you kill has a chance to spawn a parasitic voidling. If the voidling reaches you, it
	 * will attach to you and siphon your power, reducing your damage, resistances, and movement speed.
	 * The voidling can be removed by standing in a "light" zone, but these are rare: this modifier puts
	 * only one on each floor."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no other
	 * figure; every figure here is a play-test value:
	 * - A CREATURE THE PLAYER KILLS HAS `VoidParasiteChancePercent` OF LEAVING A VOIDLING where it died,
	 *   the kill read as Demon Prince reads it. A floor source, and a death that pays nothing -- a
	 *   voidling's own among them -- leaves none.
	 * - A VOIDLING IS `ACataclysmVoidlingCharacter` AT COMMON, "Voidling" under its bar, with the Imp's
	 *   figures (an Imp with a mark on it until 2026-12-21). One this rule leaves pays nothing and is not
	 *   one of the floor's creatures. Killed first, it attaches nothing.
	 * - WITHIN `VoidParasiteAttachCm` OF THE PLAYER ON A BEAT IT ATTACHES, unless something stops it acting,
	 *   it flees, it fights for the player or it is in the middle of a blow
	 *   (`ACataclysmVoidlingCharacter::MayClingTo`): it is gone, and the player carries one more stack. WHILE
	 *   `VoidParasiteMostStacks` CLING, AND WHILE THE PLAYER STANDS IN A LIGHT, NONE ATTACHES: it stays and
	 *   strikes, since 2026-12-25. EVERY VOIDLING DOES THIS, on any floor and wherever it came from, since
	 *   step 5b of the Void plan.
	 * - EACH STACK TAKES `VoidParasitePercentPerStack` OFF ATTACK DAMAGE AND SPELL DAMAGE, as "more"
	 *   multipliers as the enchantment "You deal 20%-35% less damage" writes them; OFF ALL EIGHT
	 *   RESISTANCES in the form The Nihil's Embrace and Chaos Touched use, a More-bucket multiplier, so
	 *   six per cent OF the resistance and not six points of it; AND OFF MOVEMENT SPEED.
	 * - ONE LIGHT ZONE A FLOOR, `VoidParasiteLightRadiusCm` across the radius, at least
	 *   `EternalChorusApartCm` from the entrance, visible and doing no damage. Standing in it clears every
	 *   stack. It stays. A Horde arena has one, kept for its waves. ANY LIGHT ZONE CLEARS THEM; a Void
	 *   floor without this row has `VoidFloorLightZonesPerFloor` of its own.
	 * - STACKS CLEAR WHEN THE FLOOR ENDS; a Horde arena keeps them for its waves.
	 */
	static const TCHAR* VoidParasiteKey;

	/**
	 * The row whose coffins strengthen the creatures near them and, fed enough deaths, let out a lord that
	 * hunts the player. Issues #1820 and #41.
	 *
	 * "Indestructible coffins pulse with death magic, granting enemies in range bonus damage and resistance.
	 * Once enough nearby enemies have been slain, a Vampire Lord erupts from the coffin to kill the player."
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-09-25. The row states no figure;
	 * every figure here is a play-test value:
	 * - `ObsidianSarcophagiPerFloor` COFFINS A FLOOR, placed by Eternal Chorus's picker; ONE on a Horde arena,
	 *   kept. Each is `ACataclysmSarcophagusCharacter`, a floor source that cannot be hurt, with the Imp's
	 *   health and "Sarcophagus" under its bar, and a visible Death zone `ObsidianSarcophagiRadiusCm` across.
	 * - EVERY CREATURE ON THE PLAYER'S OTHER SIDE BUT A FLOOR SOURCE, within `ObsidianSarcophagiRadiusCm` of a
	 *   coffin, deals `ObsidianSarcophagiDamageMorePercent` more, once however many coffins are near, and
	 *   holds `ObsidianSarcophagiResistancePoints` more all-resistance. With a Trial of Endurance run out as
	 *   well that is (own + the points) x 2: the coffin's bonus is a resistance the creature holds.
	 * - `ObsidianSarcophagiDeathsForTheLord` PAID DEATHS of the floor's creatures within
	 *   `ObsidianSarcophagiDeathCountRadiusCm` of a coffin, whoever killed them, let its Vampire Lord out, once a
	 *   coffin, beside it. The coffin goes on granting. A death counts for the NEAREST coffin within that reach only.
	 * - EACH COFFIN COMES WITH `ObsidianSarcophagiGuardsPerCoffin` OF THE FLOOR'S CREATURES around it, within
	 *   `ObsidianSarcophagiRadiusCm`, so its lord can always be earned. Not on a Horde arena, whose waves walk in.
	 *
	 * THE OWNER, 2026-11-28 (issue #2996), after a play-test in which the lord never came: "I'm guessing it's because
	 * there aren't 8 enemies near them. Probably need to increase the range that triggers." and "let's just guarantee
	 * it comes with enemies around it and make the range closer to 20m". The coordinating session read "the range" as
	 * the counting range; the bonus zone stays at 6 m. Until then deaths were counted within the bonus zone, 6 m.
	 * The guards' rung (Common), their number (the deaths a lord takes) and the nearest-coffin rule are the coordinating
	 * session's judgements, 2026-12-02: coffins stand `EternalChorusApartCm` (20 m) apart, so without it one death
	 * could count for two.
	 * - NO VAMPIRE LORD CREATURE EXISTS. What comes is Demon Prince's stand-in: a creature of the floor's own
	 *   kinds at `DemonPrinceRung`, "Vampire Lord" under its bar, seeing across the floor, one of the floor's
	 *   creatures and paying normally, until the project owner names a creature for it.
	 */
	static const TCHAR* ObsidianSarcophagiKey;

	/**
	 * The row whose totems the player clicks and chooses at: embrace one for a moment's strength that brings Elite
	 * creatures, or cleanse it to weaken the creatures near it. Issues #1820 and #41. The first rule to use the choice
	 * screen (`ACataclysmFloorObject`, `UCataclysmChoicePanelWidget`).
	 *
	 * "Throughout the dungeons, players encounter grim totems emanating dark energy. Interacting with these totems
	 * offers a choice between embracing their malevolent power or dispelling them to cleanse the area. Embracing the
	 * power of the totems grants temporary bonuses but may also trigger more difficult enemy spawns or curses.
	 * Cleansing the totems purifies the environment, removing harmful effects and weakening nearby enemies."
	 *
	 * FIGURES BY THIS CHANGE UNDER THE OWNER'S DELEGATION, 2026-09-26, every one a play-test value, AND BUILT:
	 * - `GrimTotemsPerFloor` TOTEMS A FLOOR, `GrimTotemsPerHordeArena` ON A HORDE ARENA, kept across its waves, placed
	 *   by Eternal Chorus's picker, each a floor object named "Grim Totem" with a zone drawn under it.
	 * - EMBRACE: `GrimTotemsEmbraceDamageMorePercent` more damage for `GrimTotemsEmbraceSeconds`, and
	 *   `GrimTotemsEliteCount` creatures of the floor's kinds at the Elite rung come `GrimTotemsEliteAwayCm` from the
	 *   totem. The totem goes.
	 * - CLEANSE: every creature of the floor within `GrimTotemsCleanseRadiusCm` of the totem deals
	 *   `GrimTotemsCleanseDamageLessPercent` less damage for as long as it lives. The totem goes.
	 * - "REMOVING HARMFUL EFFECTS", SINCE 2026-09-30: a dispelled totem also cleanses the player
	 *   (`UCataclysmDebuffs::Cleanse`), removing what others put on the player. A floor rule's zones are not removed:
	 *   the rules draw them again on the next beat.
	 */
	static const TCHAR* GrimTotemsKey;

	/** Grim Totems' two choices, as the rule and the choice panel name them. */
	static constexpr const TCHAR* GrimTotemsEmbrace = TEXT("Embrace");
	static constexpr const TCHAR* GrimTotemsCleanse = TEXT("Cleanse");

	/**
	 * The row whose void orbs pull, damage and slow. Issues #1605, #41.
	 *
	 * BUILT SINCE 2026-10-01, WHEN THE PULL WAS ADDED. The orbs are placed, they deal void damage read off the row's
	 * own type, and standing in one slows the player by the 40% the row states.
	 *
	 * THE PLAYER IS PULLED `SingularityWellsPullCmPerSecond` TOWARD THE CENTRE OF THE NEAREST WELL COVERING THEM, a
	 * beat's worth each beat, through the movement component's `SafeMoveUpdatedComponent` -- a plain swept move begun
	 * on the floor is refused, issue #2203 -- and never past the centre. NOT `UCataclysmSkillEffects::ApplyPull`: its diminishing-returns rule halves every displacement
	 * inside a five second window, so a pulsing pull would fade to nothing within about a second.
	 *
	 * A PROJECTILE INSIDE A WELL TURNS TOWARD ITS CENTRE, up to `SingularityWellsProjectileTurnDegreesPerSecond`, in
	 * its own `ACataclysmProjectile::Step` through the register of pulling zones; see
	 * `ACataclysmGroundZone::SetProjectilePull`. Every projectile: the row says "projectiles".
	 */
	static const TCHAR* SingularityWellsKey;

	/**
	 * Withered Ground: "Enemies leave patches of Barren Earth on death. While
	 * standing on it, your Health and Mana recovery (regen/leech) is reduced
	 * by 80%." Issue #41.
	 *
	 * THE FIRST RULE HERE PLACED BY AN EVENT RATHER THAN BY A CLOCK, AND NO
	 * LONGER THE ONLY ONE. Infernal Rain and Singularity Wells both drop a
	 * hazard on a cadence and cap how many may exist. This one places a patch
	 * every time a creature dies, and caps nothing, because the row states the
	 * trigger and states no limit: a cap would make "enemies leave patches on
	 * death" stop being true at whichever enemy hit it.
	 *
	 * THIS SAID "THE ONLY RULE" UNTIL `Pestilence_Fungal_Overgrowth` WAS BUILT,
	 * which places a mushroom on every creature's death and caps nothing either,
	 * for the reason given here. Issues #1820 and #41.
	 */
	static const TCHAR* WitheredGroundKey;

	/**
	 * HOW MANY STACKS A FLOOR ADDS, for the three rows that add one thing a floor and keep it: Starvation Curse, Chaos
	 * Touched and a pact's curse. Two since 2027-01-01, when dungeons became less than half as deep; one until then. A
	 * Horde's waves share them, two waves a floor: `ACataclysmDungeonGameMode::StacksAddedHere`.
	 */
	static constexpr int32 StacksAFloor = 2;

	/**
	 * What Starvation takes per floor, and the most it takes.
	 *
	 * BOTH ARE THE ROW'S OWN FIGURES: "reduced by 3%. Up to 60%." Three, and not one, since 2027-01-01: a dungeon has
	 * about 4, 8 or 13 floors where it had 7, 20 or 32, and its last floor is to take what it took.
	 * `tools/tests/test_dungeon_modifier_rules_are_the_rows.py` fails if the row
	 * stops saying either number.
	 */
	static constexpr float StarvationPercentPerFloor = 3.0f;
	static constexpr float StarvationMostPercent = 60.0f;

	/**
	 * What Dehydration takes per floor, and the most it takes.
	 *
	 * THE 3% IS THE ROW'S (1% until 2027-01-01, as Starvation's). **THE 60% IS NOT.** The row states no cap, and without
	 * one a 100-floor dungeon would take every point of mana a character has, so
	 * it stops where its sister row, Starvation, stops. That is a judgement and
	 * `docs/DECISIONS.md` says so. The Python test above fails if the row ever
	 * states a cap of its own, so the two cannot quietly disagree.
	 */
	static constexpr float DehydrationPercentPerFloor = 3.0f;
	static constexpr float DehydrationMostPercent = 60.0f;

	/**
	 * Forced March: how long a character may stand still before it is hurt, what
	 * each stack costs a second, and the most stacks it reaches.
	 *
	 * THE THREE SECONDS ARE THE ROW'S OWN FIGURE: "You take stacking damage if
	 * you stand still for >3s".
	 * `tools/tests/test_dungeon_modifier_rules_are_the_rows.py` fails if the row
	 * stops saying it.
	 *
	 * THE OTHER TWO ARE JUDGEMENTS AND THE ROW STATES NEITHER. One per cent of
	 * maximum health a second per stack, capped at five stacks, means a character
	 * that stops for ten seconds has lost about a third of its health and is in no
	 * danger once it moves, while one that stands still for half a minute dies.
	 * That is the "run and gun" the row asks for, at a danger score of 5 out of
	 * the table's range.
	 *
	 * NO GAME IN THE GENRE PUBLISHES A FIGURE FOR THIS, which is why both are
	 * judgements rather than borrowed. The nearest are a Path of Exile mechanic
	 * that kills in five seconds with no cap at all, and a World of Warcraft
	 * dungeon affix of a few per cent of maximum health a stack capped at four --
	 * which its own developers retuned twice in eleven days. **Expect these to
	 * need tuning against real play.** `docs/DECISIONS.md` records all of it.
	 *
	 * A SHARE OF MAXIMUM HEALTH RATHER THAN A FLAT NUMBER, which is what both of
	 * those do, so it means the same thing at every character level.
	 */
	static constexpr float ForcedMarchSecondsBeforeDamage = 3.0f;
	static constexpr float ForcedMarchPercentPerStackPerSecond = 1.0f;
	static constexpr int32 ForcedMarchMostStacks = 5;

	/**
	 * Infernal Rain's six figures, and which of them are judgements.
	 *
	 * THE ROW STATES ONE OF THEM. "patches of burning ground that deal fire
	 * damage over time for 10 seconds" gives the life outright, so
	 * `InfernalRainPatchSeconds` is not a choice.
	 *
	 * THE RADIUS IS BORROWED FROM THIS PROJECT RATHER THAN CHOSEN. The
	 * Gatekeeper's Soulfall burning ground is `SoulfallGroundRadiusCm = 300`, so
	 * a burning patch in this game is three metres across the radius and this one
	 * is the same size as the one a player has already learned to step out of.
	 *
	 * THE DAMAGE IS A SHARE OF MAXIMUM HEALTH, WHICH IS WHAT A MODIFIER USES.
	 * `ForcedMarchPercentPerStackPerSecond` above states the reason in its own
	 * comment: a share "means the same thing at every character level".
	 *
	 * AND THE OTHER PROJECT RULE IS DELIBERATELY NOT USED. A creature's burning
	 * ground deals `100 / duration` percent OF AN ORDINARY HIT, so a full stay
	 * costs exactly one hit -- 10 over 10 seconds for the Gatekeeper, 25 over 4
	 * for the Hellhound. **A floor hazard has no ordinary hit**, so there is
	 * nothing for that percentage to be a percentage of.
	 *
	 * TWO PER CENT A SECOND IS A JUDGEMENT, and a full ten-second stay therefore
	 * costs a fifth of maximum health. Forced March reaches five per cent a
	 * second and its comment says a character standing still for half a minute
	 * dies; a patch can be walked out of, so it should cost less per second and
	 * still be worth moving for. Expect tuning against real play, which Forced
	 * March says of its own figures too.
	 *
	 * FIVE SECONDS BETWEEN PATCHES IS A JUDGEMENT TAKEN FROM A SHAPE RATHER THAN
	 * A FIGURE, AND NOTHING SHIPPED PUBLISHES THE FIGURE. Diablo IV's Volcanic
	 * dungeon affix is almost this row -- gouts of flame periodically erupt near
	 * players while in combat -- and it states no number at all: not a cadence,
	 * not a radius, not a duration, not a rate. Nor do Path of Exile 2's own
	 * threads about its burning-ground map modifier. So the five is mine.
	 * `docs/DECISIONS.md` names the sources.
	 *
	 * AND WHERE A SHIPPED VERSION WENT WRONG IS WHY THIS IS THE LOW SIDE. Path of
	 * Exile 2's Early Access feedback on the same modifier is that it hurts badly
	 * even at high fire resistance, and that a patch cannot be told apart from
	 * the player's own effects. The first is an argument for a modest share; the
	 * second is issue #1699 and why this row is `Partly` built.
	 *
	 * THREE AT ONCE IS WHAT MAKES THE CADENCE SAFE. Five seconds against a
	 * ten-second life accumulates on purpose -- that is what rain means -- where
	 * the Gatekeeper's ground asserts that lasting exactly its cooldown is what
	 * stops patches accumulating faster than they expire. Two is the steady
	 * state, three allows the transient, and a long fight cannot fill the floor.
	 *
	 * TWELVE METRES IS "IN COMBAT ZONES" MADE CONCRETE, AND THE READING IS NOT
	 * ONLY MINE. The game has no combat-zone concept to bind to --
	 * `ECataclysmFloorLayout::Arena` is a whole floor's shape rather than a
	 * region inside one, and nothing tracks where fighting is happening -- so the
	 * player's position is the only thing this rule can locate on every beat.
	 * Diablo IV's Volcanic affix settles that this is what a shipped game means
	 * by the sentence: its flames erupt near players, while in combat.
	 *
	 * THE DISTANCE ITSELF IS THE JUDGEMENT. Far enough that a patch is not
	 * dropped on a standing player's feet with no warning -- Path of Exile 2's
	 * players complain about exactly that, a patch that damages instantly on
	 * appearing -- and near enough that moving a few steps is not an escape from
	 * the modifier itself.
	 *
	 * THIS IS THE FURTHEST AND THE NEAREST IS NOT A CONSTANT, which is worth
	 * knowing before reading the placer. The nearest is one centimetre PAST
	 * `InfernalRainRadiusCm` rather than at it, because
	 * `UCataclysmTargeting::IsInLine` decides who is inside with `<=`: a patch
	 * centred at exactly the radius covers a standing player, and the point of the
	 * nearest distance is that it does not.
	 */
	static constexpr float InfernalRainPatchSeconds = 10.0f;

	/**
	 * Infernal Rain's fireball: how long it falls, lobbed onto the patch from this far to one side and this high, and
	 * how wide it is drawn. It deals nothing; the patch it lands as does. Judgements, 2026-10-01: three beats, so the
	 * patch appears on the beat the ball lands. Issue #1699.
	 */
	static constexpr float InfernalRainFireballFallSeconds = 0.75f;
	static constexpr float InfernalRainFireballFromSideCm = 600.0f;
	static constexpr float InfernalRainFireballFromHeightCm = 1500.0f;
	static constexpr float InfernalRainFireballRadiusCm = 40.0f;
	static constexpr float InfernalRainRadiusCm = 300.0f;
	static constexpr float InfernalRainPercentPerSecond = 2.0f;
	static constexpr float InfernalRainSecondsBetweenPatches = 5.0f;
	static constexpr int32 InfernalRainMostPatches = 3;
	// NO DIGIT SEPARATOR IN THIS NUMBER, AND THAT IS NOT A STYLE CHOICE. With an
	// apostrophe between the thousands and the hundreds, this file does not build:
	// Unreal Header Tool reads the apostrophe as the start of a character literal
	// and fails with "Unterminated character constant" before the compiler ever
	// sees the line. Measured on this line, which was written that way first.
	//
	// EVERY DIGIT SEPARATOR IN game/Source IS IN A .cpp FILE, which Unreal Header
	// Tool does not parse, and this was the only one in a header. So the project's
	// practice was already right and nothing stated it.
	//
	// AN APOSTROPHE IN A COMMENT IS FINE, which is worth saying because the
	// failure was a tokeniser error and the cautious reading would be that no
	// apostrophe may appear anywhere. Counted: this header on development carries
	// 55 of them in prose and builds. It is the one in the number that breaks it.
	// Issue #1703.
	static constexpr float InfernalRainFallsWithinCm = 1200.0f;

	static_assert(
		InfernalRainSecondsBetweenPatches < InfernalRainPatchSeconds,
		"Infernal Rain's patches no longer overlap. A cadence at or beyond the "
		"patch life means one patch expires before the next falls, which is not "
		"rain -- it is one hazard at a time. The cap is what bounds the "
		"accumulation, not the cadence.");

	static_assert(
		InfernalRainPercentPerSecond * InfernalRainPatchSeconds < 100.0f,
		"Standing in one Infernal Rain patch for its whole life now costs a "
		"character its entire maximum health. The row describes a hazard to "
		"walk out of, not a death sentence for being caught once.");

	/**
	 * Singularity Wells' six figures, and which of them are judgements.
	 *
	 * THE ROW STATES ONE: "slowing movement by 40%". That is
	 * `SingularityWellsSlowPercent` and it is not a choice.
	 *
	 * TWO ARE BORROWED FROM THIS PROJECT RATHER THAN CHOSEN. The radius is the
	 * burning ground's `SoulfallGroundRadiusCm`, so a well is the size of a patch
	 * a player has already learned to step out of; the distance is Infernal
	 * Rain's, for the reason that comment gives.
	 *
	 * THE OTHER THREE ARE JUDGEMENTS, and `docs/DECISIONS.md` carries the
	 * research behind each. What follows is the short form.
	 *
	 * WHAT THE GENRE SAYS TO WORRY ABOUT, AND WHY IT WAS THE WRONG WORRY. Path of
	 * Exile 2 ships a movement-slowing map modifier that its players object to in
	 * at least eight feedback threads, at a published 30% -- less than this row's
	 * 40% -- and the complaint is that it is "impossible to actually interact with
	 * and avoid". So this was designed for avoidability first.
	 *
	 * THEN THE ARITHMETIC REVERSED IT. Three wells of this radius cover 0.33% of
	 * a 160 by 160 metre floor. The risk was never that the slow is everywhere;
	 * it is that a player never meets the modifier at all, which is how a row
	 * ends up doing nothing. So the wells are placed near the player, the way
	 * Infernal Rain's patches are, and then they cover 18.8% of the twelve metre
	 * circle around them and leave 81% of it clear.
	 *
	 * WALKING OUT OF ONE TAKES 1.2 SECONDS FROM ITS CENTRE, at the slowed speed
	 * of 2.4 metres a second. That is the figure that makes this avoidable rather
	 * than the 40%, and it is why three is the cap.
	 *
	 * ONE PER CENT A SECOND IS THE SMALLEST DAMAGE OF THE THREE HAZARDS HERE, at
	 * half Infernal Rain's. Diablo IV's pulling affix Tempest "deals light damage
	 * and pulls in players", and where a shipped affix both moves a player and
	 * hurts them the damage is the lesser half. This row slows AND pulls AND
	 * damages, so its damage is the least of what it does.
	 *
	 * EIGHT SECONDS BETWEEN WELLS IS THE ONLY FIGURE THE RESEARCH OFFERED. Diablo
	 * IV publishes cadences for the affixes that act rather than persist --
	 * Teleporter every 8 seconds, Hellbound every 15 -- and publishes no radius,
	 * pull distance or slow percentage for any of them. So eight is the bottom of
	 * a shipped range rather than a number of mine.
	 *
	 * **Expect these to need tuning against real play**, which Forced March and
	 * Infernal Rain both say of their own figures.
	 */
	static constexpr float SingularityWellsSlowPercent = 40.0f;
	static constexpr float SingularityWellsRadiusCm = 300.0f;
	static constexpr float SingularityWellsFallsWithinCm = 1200.0f;
	static constexpr int32 SingularityWellsMostWells = 3;
	static constexpr float SingularityWellsPercentPerSecond = 1.0f;
	static constexpr float SingularityWellsSecondsBetweenWells = 8.0f;

	/**
	 * Singularity Wells' pull on the player, toward the centre of the nearest well covering them, and its turn on a
	 * projectile inside one. Judgements under the owner's delegation, 2026-10-01; no shipped game publishes a pull
	 * speed. 120 cm/s is half the player's walk inside a well (400 cm/s slowed by 40% is 240), so a player walking
	 * straight out leaves at 120 cm/s net, and one standing still is drawn from the edge to the centre in 2.5 s, near
	 * Last Epoch's Black Hole drawing over its radius in its 2.75 s. See docs/DECISIONS.md, 2026-10-01.
	 */
	static constexpr float SingularityWellsPullCmPerSecond = 120.0f;
	static constexpr float SingularityWellsProjectileTurnDegreesPerSecond = 120.0f;

	static_assert(
		SingularityWellsSlowPercent > 0.0f && SingularityWellsSlowPercent < 100.0f,
		"Singularity Wells' slow is no longer a fraction of a character's speed. "
		"At 100 it stops the player dead, which the row does not ask for, and the "
		"pipeline floors a Less at -99 so the figure would stop meaning what it "
		"says.");

	static_assert(
		SingularityWellsFallsWithinCm > SingularityWellsRadiusCm,
		"A Singularity Well can no longer land clear of the player. The nearest "
		"distance is past the radius so a well does not cover someone standing "
		"still, and the furthest has to be beyond that for there to be anywhere "
		"to put one.");

	static_assert(
		SingularityWellsPercentPerSecond < InfernalRainPercentPerSecond,
		"A Singularity Well now costs at least as much a second as a patch of "
		"Infernal Rain. A well slows and pulls as well as damaging, so its damage "
		"is meant to be the least of the three things it does; the burning ground "
		"only damages.");

	/**
	 * Withered Ground: how much recovery a patch takes, and how wide a patch is.
	 *
	 * THE FIRST IS THE ROW'S OWN NUMBER AND NOT A JUDGEMENT. "reduced by 80%"
	 * is stated, which makes this the only hazard rule here whose main figure
	 * came with the row. `tools/tests/test_dungeon_modifier_rules_are_the_rows.py`
	 * holds the two together, so the row and this constant cannot drift.
	 *
	 * 80% IS INSIDE THE PIPELINE'S FLOOR, which matters because the pipeline
	 * clamps a single Less at -99 and counts the clamp.
	 * `UCataclysmStatPipeline::LessMultiplierFloor` is -99, so an 80 applies as
	 * written and the figure keeps meaning what the row says.
	 *
	 * THE RADIUS IS A JUDGEMENT AND IT IS THE HOUSE FIGURE. Three separate
	 * things already use 300 cm for a patch of ground a player stands in: the
	 * Gatekeeper's Soulfall burning ground, Infernal Rain's patches, and a
	 * Singularity Well. Choosing a fourth number would make this row's patch
	 * differently sized for no reason the row gives.
	 *
	 * NO CAP AND NO CADENCE CONSTANT, WHICH IS WHY THERE ARE ONLY TWO FIGURES
	 * HERE. The two hazard rules above need `Most...` and `SecondsBetween...`
	 * because a clock places them; this one is placed by a death, and the row
	 * gives neither a limit nor a chance.
	 *
	 * IF A LIMIT EVER BECOMES NECESSARY it is a performance concern -- actor
	 * count on a floor with many kills -- and the project owner deprioritised
	 * performance work on 2026-09-10 with "do not make feature work wait on a
	 * performance capture". The version to build then is replacing the oldest
	 * patch rather than refusing a new one, because that is the only form that
	 * keeps the row's sentence true.
	 */
	static constexpr float WitheredGroundRecoveryLessPercent = 80.0f;
	static constexpr float WitheredGroundPatchRadiusCm = 300.0f;

	static_assert(
		WitheredGroundRecoveryLessPercent > 0.0f
			&& WitheredGroundRecoveryLessPercent < 100.0f,
		"Withered Ground's reduction is no longer a fraction of what a character "
		"recovers. At 100 it stops recovery dead, which the row does not ask for, "
		"and the pipeline floors a Less at -99 so the figure would stop meaning "
		"what it says.");

	static_assert(
		WitheredGroundPatchRadiusCm == SingularityWellsRadiusCm
			&& WitheredGroundPatchRadiusCm == InfernalRainRadiusCm,
		"A patch of Barren Earth is no longer the size of the other two patches a "
		"player can stand in. That was the whole argument for the figure -- no row "
		"states a radius, so the three agree rather than each inventing one. If "
		"this row's patch should differ, say why beside the constant and delete "
		"this assertion rather than loosening it.");

	/**
	 * The Nihil's Embrace: how far the player walks for each point of resistance
	 * lost, the most it takes, and what defeating a high tier enemy gives back.
	 *
	 * ALL FOUR ARE JUDGEMENTS. The row states no number at all: "As you move, your
	 * resistances are slowly and permanently reduced. To cleanse the effect, you
	 * must defeat a high tier enemy. The boss's defeat will restore all of your
	 * resistances and grant a temporary buff." The Python test above fails if the
	 * row ever states one of its own, at which point the judgement stops being a
	 * judgement.
	 *
	 * TEN METRES A POINT IS WHAT "SLOWLY" WAS TAKEN TO MEAN: a floor's worth of
	 * walking costs a few points rather than a character's whole defence.
	 *
	 * TEN PER CENT IS THE FLOOR, and it is the one figure here with a precedent:
	 * a Diablo IV run modifier takes 10% of all resistances for a whole run.
	 * Without a limit a long floor would take every point a character has, which
	 * is why the coordinating session asked for one, as it did for the per-floor
	 * rule whose own row states no cap.
	 *
	 * THE REWARD MATCHES THE PENALTY IT CANCELS, for twenty seconds, which is the
	 * shorter of the two windows Path of Exile gives a reward for killing a rare
	 * monster. It reads as the curse lifted and a moment of grace rather than as a
	 * new power.
	 */
	static constexpr float NihilsEmbraceMetresPerResistancePercent = 10.0f;
	static constexpr float NihilsEmbraceMostResistancePercent = 10.0f;
	static constexpr float NihilsEmbraceRewardResistancePercent = 10.0f;
	static constexpr float NihilsEmbraceRewardSeconds = 20.0f;

	/**
	 * Death's Embrace: what one stack of Embrace of Death takes off the healing
	 * a player receives, the most stacks it reaches, and how long one takes to
	 * arrive.
	 *
	 * ALL THREE ARE JUDGEMENTS. The row states no number: "Players periodically
	 * gain stacks of a debuff called ""Embrace of Death,"" which reduces healing
	 * received. Stacks reset when entering a new floor." The Python test fails if
	 * it ever states one, at which point these stop being judgements.
	 *
	 * FIFTY PER CENT AT WORST SITS INSIDE WHAT THE GENRE PUBLISHES. Path of Exile
	 * runs reduced recovery on MAP modifiers, the closest thing in the genre to a
	 * dungeon modifier, from "10% less Recovery Rate" to "60% less Recovery Rate
	 * of Life and Energy Shield"; items sit at "(20-30)% reduced Recovery rate"
	 * and keystones at "50% less Life Regeneration Rate". Five stacks of ten is
	 * inside that range and below its top, which suits a row whose danger weight
	 * is 10 on a ladder that runs 5, 10, 15, 20 (issue #1790: this said the
	 * heaviest was 15, and it was 20 when that was written). NOT SIXTY: this is
	 * not the harshest recovery row in the set, and the two that are -- Necrotic
	 * Ground's 50% and Withered Ground's 80% -- state their own figures in the
	 * data.
	 *
	 * FIVE STACKS IS THIS PROJECT'S OWN CAP, matching Forced March, so a player
	 * reads the two alike.
	 *
	 * TEN SECONDS A STACK IS THE ONE FIGURE WITH NO PRECEDENT ANYWHERE. No game
	 * found publishes an interval at which a healing-reduction stack arrives, so
	 * it rests on the row's word "periodically" and on what a floor lasts: fifty
	 * seconds to the cap is about one floor's fighting, which fits a row whose
	 * stacks "reset when entering a new floor". A player who clears briskly never
	 * sees the cap and one who lingers does.
	 *
	 * EXPECT ALL THREE TO NEED TUNING. The one comparable lever with published
	 * figures -- a World of Warcraft dungeon affix adding a share of maximum
	 * health per stack -- was retuned twice in eleven days by its own developers,
	 * which `docs/DECISIONS.md` already records for Forced March.
	 */
	static constexpr float DeathsEmbracePercentPerStack = 10.0f;
	static constexpr int32 DeathsEmbraceMostStacks = 5;
	static constexpr float DeathsEmbraceSecondsPerStack = 10.0f;

	/**
	 * Mortal Decay: how much faster the decay runs for each floor of depth, the
	 * fastest it ever runs, how much a kill takes off it, and for how long.
	 *
	 * ALL FOUR ARE JUDGEMENTS. The row states no number and no percentage at
	 * all. `tools/tests/test_dungeon_modifier_rules_are_the_rows.py` fails if it
	 * ever states one, at which point whichever of these it names stops being a
	 * judgement.
	 *
	 * A SHARE OF MAXIMUM HEALTH PER SECOND, WHICH IS BOTH THE HOUSE UNIT AND THE
	 * GENRE'S. Forced March's comment above gives the house reason: a share
	 * "means the same thing at every character level". Path of Exile's Delve
	 * prices its own depth-scaled drain the same way -- standing in the Darkness
	 * costs 2% of Life and Energy Shield per second per stack, and a player's
	 * Darkness Resistance falls automatically the deeper they delve. So a life
	 * drain that worsens with depth is a shape a shipped game in this genre
	 * already runs, and it is priced in exactly these units.
	 *
	 * ONE PER CENT A SECOND AT WORST, WHICH IS THE BOTTOM OF THIS GAME'S OWN
	 * BAND RATHER THAN THE MIDDLE OF IT. Forced March reaches 5% a second at
	 * five stacks, a patch of Infernal Rain costs 2% a second, and a Singularity
	 * Well costs 1%. **Every one of those three stops when the player moves** --
	 * out of the patch, out of the well, or off the spot Forced March punishes.
	 * This one has nowhere to stand: no position on the floor is free of it, and
	 * the only lever the row gives the player is killing. So its ceiling sits at
	 * the bottom of the band, and Delve's 2% is NOT evidence for a larger
	 * figure, because Delve's darkness is cleared by one step back into light.
	 *
	 * A TENTH OF A PER CENT A FLOOR, SO THE CEILING ARRIVES AT FLOOR 10. Against
	 * the fifty seconds Death's Embrace's comment calls "about one floor's
	 * fighting", floor 1 costs about 5% of a health bar and floor 10 and deeper
	 * costs about half of one, for a player who never kills anything. Five per
	 * cent is the "gradually" the row asks for; half a bar is the reason to
	 * reap.
	 *
	 * HALF, BECAUSE "SLOW" IS NOT "STOP". The row says "temporarily slow the
	 * effect of the affliction", so a kill must not buy immunity. Half is the
	 * plain reading of the word and is large enough that reaping is clearly
	 * worth doing.
	 *
	 * FIVE SECONDS A KILL, SO FIGHTING HOLDS IT AND WALKING DOES NOT. A player
	 * working through a pack kills every few seconds and keeps the slow up; one
	 * crossing an empty floor loses it. That is what makes "give death his due
	 * souls" something the player keeps doing rather than did once.
	 *
	 * THE GENRE SETTLES THE SHAPE OF THAT WINDOW AND NOT ITS LENGTH. Path of
	 * Exile's Breach is the published case of killing buying time: a Breach
	 * stays open a minimum of 30 seconds and a maximum of 60, and how fast its
	 * monsters die is what moves it between the two. So a BOUNDED window is what
	 * a shipped game grants for killing, and this one is bounded by expiring
	 * rather than by a ceiling. The five seconds themselves are mine.
	 *
	 * EXPECT ALL FOUR TO NEED TUNING AGAINST REAL PLAY, which Forced March,
	 * Infernal Rain, Singularity Wells and Death's Embrace each say of their own
	 * figures. `docs/DECISIONS.md` carries the sources.
	 */
	/**
	 * Wasting Sickness: the chance one landed blow inflicts a stack, what a stack
	 * takes off both maximums, and the most stacks it reaches.
	 *
	 * ALL THREE ARE JUDGEMENTS. The row states no number and no percentage.
	 * `tools/tests/test_dungeon_modifier_rules_are_the_rows.py` fails if it ever
	 * states one.
	 *
	 * THREE PER CENT A STACK COMES FROM THE FAMILY THIS ROW IS ACTUALLY IN.
	 * World of Warcraft's Necrotic affix has enemy melee attacks apply a stacking
	 * debuff at 3% a stack, and a sibling affix of the same shape uses 2%. That
	 * is the shipped figure for "enemy hits stack a debuff on you", and it is
	 * where this comes from.
	 *
	 * AND NOT FROM THE GAMES THAT TAKE A QUARTER OF A HEALTH BAR, which are the
	 * closer match for the WORDING and the wrong match for the SIZE. Vermintide
	 * 2's Grimoire curse takes 30% of every party member's maximum health for the
	 * mission, and Darktide's corruption about 25% for one grimoire and 50% for
	 * two -- mission-scoped maximum-health reductions, exactly this row's "for
	 * the duration of the dungeon". **In both, the player CHOOSES to take it in
	 * exchange for reward.** This one is inflicted by being hit, so those settle
	 * that the shape is shipped and settle nothing about the magnitude.
	 *
	 * FIVE STACKS IS THE HOUSE CAP, matching Forced March and Death's Embrace, so
	 * a player reads the three alike. Fifteen per cent at worst against
	 * Starvation's 60% suits a row of weight 15 against that row's 20.
	 *
	 * THE CAP IS LOAD-BEARING HERE AND DECORATIVE IN THE OTHER TWO, because of
	 * how rarely the row's own cure appears. Only the Elite dungeon sub-type ends
	 * every floor with a boss; on other sub-types a player can meet no boss for
	 * many floors, and the debuff really does last the dungeon. Forced March's
	 * stacks clear by moving and Death's Embrace's by the stairs.
	 *
	 * TEN PER CENT A BLOW SITS BELOW THIS PROJECT'S OWN RANGE FOR AN ON-HIT
	 * DEBUFF CHANCE. `game/Data/EnchantmentsPositive.csv` carries "Strike skills
	 * have a 15%-30% chance to apply a random debuff on hit". Below it because
	 * that one is a reward the player built for and this is a penalty they did
	 * not choose, and because this one does not expire on its own.
	 *
	 * A LANDED BLOW AND NOT AN ATTEMPT, which is what makes the chance mean what
	 * it says: `FCataclysmHitNotice::Landed` is zero for a blow that was evaded
	 * or wholly mitigated, and such a blow inflicts nothing.
	 *
	 * EXPECT ALL THREE TO NEED TUNING AGAINST REAL PLAY, which every other rule
	 * in this file says of its own figures.
	 */
	/**
	 * Grasping Tentacles: how wide a tentacle's reach is, how far from the player
	 * one appears, how many a floor carries, how often another appears, the
	 * chance a beat inside a reach is grabbed, how long a grab holds, how long
	 * before that tentacle may grab again, and how much speed a grab takes.
	 *
	 * THE ROW STATES NO NUMBER AT ALL, so none of these is read off it.
	 * `tools/tests/test_dungeon_modifier_rules_are_the_rows.py` fails if it ever
	 * states one.
	 *
	 * THREE ARE BORROWED FROM THIS PROJECT RATHER THAN CHOSEN. The reach is the
	 * house figure for a patch of ground a character stands in -- the Gatekeeper's
	 * Soulfall ground, Infernal Rain, a Singularity Well and Withered Ground all
	 * use 300, and a fifth number would make this one differently sized for no
	 * reason the row gives. The appearance distance is Infernal Rain's twelve
	 * metres, for the reason that comment states. The cadence is Singularity
	 * Wells' eight seconds, which is itself the bottom of the only published
	 * range found: Diablo IV states cadences for the affixes that act rather than
	 * persist, and publishes no radius, reach or duration for any of them.
	 *
	 * "ALL OVER THE DUNGEON" IS READ AS "NEAR THE PLAYER, REPEATEDLY", WHICH IS A
	 * JUDGEMENT AND NOT A NEW ONE. Nothing the beat can reach knows the shape of
	 * the floor: the game mode does not keep the floor plan after building, and
	 * the player's position is the only thing it can locate four times a second.
	 * Infernal Rain reads "in combat zones" the same way and `docs/DECISIONS.md`
	 * records that as a judgement. So a tentacle appears near the player on a
	 * cadence, and a player who walks the floor meets them all over it.
	 *
	 * FIVE AT ONCE, WHICH IS MORE THAN THE THREE SINGULARITY WELLS ALLOWS AND
	 * DELIBERATELY SO. That row is weight 15 and each of its wells damages,
	 * slows and is meant to pull; this row is weight 5 and a tentacle does
	 * nothing at all until it grabs. More of a milder thing is what "all over"
	 * asks for.
	 *
	 * A TWENTIETH OF A BEAT IS THE CHANCE, AND WHAT SIZES IT IS CROSSING RATHER
	 * THAN STANDING. The beat is a quarter second, so walking through a three
	 * metre reach at 4 metres a second is about six beats and a one-in-four
	 * chance of being caught, while lingering four seconds is about even. That is
	 * "have to be careful of getting too close" -- a risk when you stay, rarely a
	 * toll when you pass.
	 *
	 * A SECOND AND A HALF IS THIS PROJECT'S OWN FIGURE AND NOT AN INVENTED ONE.
	 * `game/Data/StatusEffects.csv` says of a stun that "designed skills run 0.75
	 * to 1.5 seconds". A grab is gentler than a stun, because the character can
	 * still act, so it sits at the top of that band rather than beyond it.
	 *
	 * FIVE SECONDS BEFORE THE SAME TENTACLE MAY GRAB AGAIN, AND THE SHAPE IS THE
	 * GENRE'S EVEN THOUGH THE FIGURE IS MINE. Crowd control in this genre is
	 * governed by diminishing returns precisely so that repeated application
	 * cannot hold a player indefinitely -- Diablo III makes a target progressively
	 * resistant to repeated control, and one published system halves a root's
	 * duration on a second application within fifteen seconds, quarters it on the
	 * third, then grants immunity. **No published root DURATION was found for
	 * Path of Exile or Diablo IV**; the searches returned design commentary. So
	 * the shape is borrowed and the number is not.
	 *
	 * WHAT THE COOLDOWN BUYS, IN ARITHMETIC: a character standing on one tentacle
	 * is held 1.5 seconds in every 6.5, about 23 per cent of the time, and is free
	 * the rest. At weight 5 -- the lightest band in the table, shared with Forced
	 * March and Withered Ground -- that is the intended weight of it.
	 *
	 * EXPECT THESE TO NEED TUNING AGAINST REAL PLAY, which every other rule in
	 * this file says of its own figures.
	 */
	/**
	 * Edict of Silence: how often the silence comes, how long it lasts, and what
	 * the lock is written as.
	 *
	 * THE FIRST TWO ARE THE ROW'S OWN AND NEITHER IS A JUDGEMENT: "Every 90
	 * seconds, a divine silence sweeps the dungeon for 15 seconds".
	 * `tools/tests/test_dungeon_modifier_rules_are_the_rows.py` fails if the row
	 * stops saying either, which is what keeps them from quietly drifting apart
	 * from what a player is shown.
	 *
	 * THE THIRD IS NOT A FIGURE ANYBODY CHOSE. Everything that reads
	 * `UCataclysmSkillSlots::LockedStat` asks whether it is above zero, so one is
	 * simply how "above zero" is written. It is a constant rather than a literal
	 * so that the rule and its tests cannot disagree about it.
	 *
	 * NINETY IS THE GAP BETWEEN SILENCES AND NOT THE GAP BETWEEN THEM ENDING AND
	 * BEGINNING, which is worth stating because the row can be read either way.
	 * "Every 90 seconds ... for 15 seconds" reads as a ninety-second cycle with
	 * fifteen of it silent, not as fifteen seconds of silence separated by ninety
	 * of quiet, which would be a hundred-and-five-second cycle. The first is the
	 * ordinary reading of "every N seconds" and is what the beat implements.
	 */
	static constexpr float EdictOfSilenceEverySeconds = 90.0f;
	static constexpr float EdictOfSilenceLastsSeconds = 15.0f;
	static constexpr float EdictOfSilenceLockValue = 1.0f;

	/**
	 * The longest an Edict of Silence lasts, however much stronger an Ascendant
	 * makes it: 67.5 seconds, three quarters of its 90 second cycle. Since
	 * 2026-10-22.
	 *
	 * A CAP AND NOT A NEW CADENCE. An Edict in an Ascendant is 25% stronger a
	 * floor deeper, so from 21 floors down the silence would be six times 15, as
	 * long as the cycle, and skills would never come back. The coordinating session ruled the cap on
	 * 2026-10-22 under the owner's delegation of the numbers the design leaves
	 * open; it is written into the design beside the 10% rule. The static
	 * assertions below keep it inside the cycle and above the base length.
	 */
	static constexpr float EdictOfSilenceMostLastsSeconds = 67.5f;

	/**
	 * The Edict of Temperance's base share of healing withheld, 50 ("halved"), and the most an Ascendant makes it, 90.
	 * The Edict of Patience's base lengthening, 50 ("50% longer"), uncapped. The Edict of Stillness's base slow, 40,
	 * the most an Ascendant makes it, 90, and how long it lasts after a movement skill, 3 seconds, which does not
	 * scale. 2026-10-22, G7b.
	 *
	 * THE BASE NUMBERS ARE THE DESIGN'S TABLE AND THE CAPS ARE THE COORDINATING SESSION'S, 2026-10-22, under the owner's
	 * delegation of unstated numbers; both are in `docs/Cataclysm_GDD_v2.md`, Heaven's Wrath.
	 * `tools/tests/test_three_celestial_edicts_in_the_game.py` reads each back out of the design's sentences and the
	 * rows' descriptions.
	 */
	static constexpr float EdictOfTemperanceHealingLessPercent = 50.0f;
	static constexpr float EdictOfTemperanceMostHealingLessPercent = 90.0f;
	static constexpr float EdictOfPatienceCooldownLongerPercent = 50.0f;
	static constexpr float EdictOfStillnessSlowPercent = 40.0f;
	static constexpr float EdictOfStillnessMostSlowPercent = 90.0f;
	static constexpr float EdictOfStillnessSeconds = 3.0f;

	/**
	 * The Edict of Abstinence's base share of the mana a cast takes, also taken from health, 25 ("a quarter"), and the
	 * most an Ascendant makes it, 100. The Edict of Humility's flag, 1, which does not scale. 2026-10-23, G7c. The Edict
	 * of Vigil's figures are after Wings of the Host's, whose telegraph they are.
	 *
	 * THE BASE NUMBERS ARE THE DESIGN'S TABLE AND THE CAP IS THE COORDINATING SESSION'S, 2026-10-22, under the owner's
	 * delegation of unstated numbers; both are in `docs/Cataclysm_GDD_v2.md`, Heaven's Wrath.
	 * `tools/tests/test_three_celestial_edicts_in_the_game.py` reads each back out of the design's sentences and the
	 * rows' descriptions.
	 */
	static constexpr float EdictOfAbstinenceManaAlsoAsHealthPercent = 25.0f;
	static constexpr float EdictOfAbstinenceMostManaAlsoAsHealthPercent = 100.0f;
	static constexpr float EdictOfHumilityValue = 1.0f;

	/**
	 * How often a strike is called in. THE ROW'S OWN NUMBER: "Every 30 seconds".
	 */
	static constexpr float ArtilleryStrikeSecondsBetween = 30.0f;

	/**
	 * How long the circle sits on the ground before the shell lands.
	 *
	 * A JUDGEMENT, AND DERIVED RATHER THAN PICKED. The row says a circle appears
	 * and a strike "will land", which is a delay, and gives no length for it.
	 * `ACataclysmPlayerCharacter::DefaultWalkSpeedCmPerSecond` is 400, so walking
	 * out of a 600 cm circle from its centre takes 1.5 seconds at base speed.
	 * Three seconds is twice that, and still clears the 40% slow
	 * `Void_Singularity_Wells` can be applying on the same floor, where the walk
	 * out takes 2.5 seconds.
	 *
	 * IF EITHER FIGURE MOVES, THIS ONE HAS TO BE RE-DERIVED. A larger radius or a
	 * slower player makes three seconds too short, which is why the static
	 * assertion below ties it to the radius and the walk speed rather than
	 * leaving it as a number somebody once liked.
	 */
	static constexpr float ArtilleryStrikeWarningSeconds = 3.0f;

	/**
	 * How big the bolt seen falling onto the circle is drawn: the arrow, scaled to this width. A judgement for the
	 * owner's eyes (the approved plan of 2026-12-14); it strikes nothing, so no figure of the rule depends on it.
	 */
	static constexpr float ArtilleryStrikeShellDrawnRadiusCm = 120.0f;

	/**
	 * How wide the circle is.
	 *
	 * A JUDGEMENT. "Massive" is not a number. `InfernalRainRadiusCm` is 300 and
	 * that row says only "patches", so this being twice it is what "massive"
	 * buys.
	 */
	static constexpr float ArtilleryStrikeRadiusCm = 600.0f;

	/**
	 * What the shell takes off whatever it lands on, once, as a share of
	 * maximum health.
	 *
	 * A JUDGEMENT, AND THE ONE WITH THE LEAST BEHIND IT. No source read for this
	 * change gives a telegraphed ground attack's damage as a share of maximum
	 * health, so this is not derived from anything. What it is measured against:
	 * `InfernalRainPercentPerSecond` is 2 for `InfernalRainPatchSeconds` of 10,
	 * so standing in fire for its whole life costs 20% -- and a player can step
	 * out at any moment. This lands once and cannot be partly taken, so being
	 * slightly worse than the whole of the other is the intent.
	 *
	 * AND THIS ROW IS WEIGHT 5.0, THE LIGHTEST BAND IN THE TABLE, shared with 24
	 * other rows. A lightest-band row that hurt more than the heavy ones would be
	 * wrong however good the number looked on its own.
	 */
	static constexpr float ArtilleryStrikeMaxHealthPercent = 25.0f;

	/**
	 * How far from the player a strike can be called in.
	 *
	 * THE SAME FIGURE INFERNAL RAIN USES, and for its reason: a hazard that only
	 * ever appears on top of the player is not a thing to walk out of. Copied as
	 * a conclusion rather than as a number -- see `InfernalRainFallsWithinCm`.
	 */
	static constexpr float ArtilleryStrikeLandsWithinCm = 1200.0f;

	/**
	 * How often the artillery comes. THE ROW'S OWN NUMBER: "every 30 seconds".
	 */
	static constexpr float HallowedGroundfallSecondsBetween = 30.0f;

	/**
	 * How often a death releases spores, as a percentage.
	 *
	 * A JUDGEMENT, DERIVED FROM THE TABLE ITSELF. The row says "a chance" and
	 * gives no figure, and it is not alone: measured 2026-09-14, EIGHT of the 117
	 * rows in `game/Data/DungeonModifiers.csv` say "a chance" with no percentage
	 * beside it. One of those eight is `Famine_Wasting_Sickness`, which is built,
	 * and the project answered that same gap with ten -- see
	 * `WastingSicknessChancePercentPerHit` below.
	 *
	 * THIS PARAGRAPH SAID `WastingSicknessChancePercentPerHit` WAS "the only other
	 * chance comparison in the built rules" AND `Demonic_Hellfire` MADE THAT
	 * FALSE. There are three now: Wasting Sickness on a blow, this row on a death,
	 * and Hellfire on a death. The sentence was true when written and was
	 * corrected by the change that stopped it being true.
	 *
	 * TEN IS ALSO WHAT THE TABLE USES FOR THIS EXACT TRIGGER.
	 * `Death_Vengful_Wraiths` -- "Enemies have a 10% chance of turning into
	 * wraiths when killed" -- is the only row that states a figure for a chance
	 * fired by ANY enemy's death, which is the shape this row has.
	 * `Pestilence_Epidemic` states 25% but conditions it on the dead enemy being
	 * diseased, so it answers a narrower question.
	 *
	 * THE STATED CHANCES ACROSS THE WHOLE TABLE ARE 5, 10, 25, 30 AND 50, in
	 * `Chaos_Wild_Magic`, `Death_Vengful_Wraiths`, `Chaos_Unstable_Portal`,
	 * `Pestilence_Epidemic` and `War_Royal_Guard`. Ten is inside that vocabulary
	 * rather than a new number.
	 *
	 * THE ROW IT WAS DERIVED FROM NOW HAS A RULE OF ITS OWN, and that rule's
	 * `VengefulWraithsChancePercent` is declared as THIS constant rather than
	 * writing ten a second time. Two rules holding one design figure must not be
	 * able to drift apart. The tie is written that way round only because a
	 * static member can name only one declared before it, and this one is first;
	 * the borrowing here still runs the other way, from Spore Clouds to the row.
	 */
	static constexpr float SporeCloudsChancePercentOnDeath = 10.0f;

	/**
	 * How far from the corpse the spores reach.
	 *
	 * THE SAME FIGURE `WitheredGroundPatchRadiusCm` USES, and copied as a
	 * conclusion rather than derived again: spores released at a corpse and a
	 * patch left at a corpse are one question -- how far does a thing left by a
	 * death reach -- and the project has already answered it once. Two answers to
	 * one question is what this avoids.
	 */
	static constexpr float SporeCloudsReachCm = WitheredGroundPatchRadiusCm;

	/**
	 * How often a death explodes, as a percentage.
	 *
	 * THE SAME GAP AND THE SAME ANCHOR AS `SporeCloudsChancePercentOnDeath` above,
	 * and the anchor is about the data rather than about this file, so building a
	 * second rule on it does not weaken it: `Death_Vengful_Wraiths` -- "Enemies
	 * have a 10% chance of turning into wraiths when killed" -- is the only row of
	 * `game/Data/DungeonModifiers.csv` that states a figure for a chance fired by
	 * ANY enemy's death, which is the shape this row has too.
	 *
	 * BOTH ROWS SAY "a chance" AND NEITHER GIVES A FIGURE. Eight of the 117 rows
	 * are written that way, measured 2026-09-14.
	 */
	static constexpr float HellfireChancePercentOnDeath = 10.0f;

	/**
	 * How far the explosion reaches.
	 *
	 * DECLARED AS `InfernalRainRadiusCm` AND NOT AS A FIGURE. 300 is this
	 * project's settled answer for a thing at a point on the floor: Infernal
	 * Rain's patch, Singularity Wells, Withered Ground's patch, Grasping
	 * Tentacles' reach, the Gatekeeper's Soulfall ground and Spore Clouds' reach
	 * are all that number.
	 *
	 * NOT `ArtilleryStrikeRadiusCm`, WHICH IS 600. That figure belongs to a circle
	 * its own row calls "a massive red circle"; this row says nothing about size,
	 * so taking the larger number would be inventing one.
	 */
	static constexpr float HellfireRadiusCm = InfernalRainRadiusCm;

	/**
	 * How many of the dying creature's own blows the explosion is worth.
	 *
	 * A JUDGEMENT, AND THE ONLY ONE IN THIS RULE. The row states no magnitude.
	 *
	 * ONE, NOT `UCataclysmEnemyModifiers::InfernalBrandExplosionHits`, WHICH IS 5.
	 * That five has a reason -- the brand banks one hit's worth per stack and
	 * explodes when five have built up -- and the reason does not transfer to a
	 * death that banks nothing. What is copied from Infernal Brand is the shape,
	 * reading the damage off the creature; the count is derived again here.
	 *
	 * WHY ONE. This fires at the moment the player kills something, when they are
	 * usually standing next to it, and there is no warning to react to.
	 * `War_Artillery_Strike` takes a quarter of maximum health but announces
	 * itself three seconds early and can be walked out of; an unavoidable blow
	 * cannot be priced like an avoidable one. The smallest honest reading of a
	 * creature exploding is that it lands one more of its own blows as it dies.
	 */
	static constexpr float HellfireExplosionHits = 1.0f;

	/**
	 * How many of the player's landed blows brand before the nova.
	 *
	 * THE ROW'S OWN FIGURE: "At 20 stacks, you erupt". Nothing is derived here
	 * and nothing is judged.
	 */
	static constexpr int32 BrandStacksToErupt = 20;

	/**
	 * What share of the player's maximum health the nova deals.
	 *
	 * THE ROW'S OWN FIGURE: "deals 20% of your max HP".
	 *
	 * DEALT AND NOT TAKEN, AND THE DIFFERENCE IS NOT PEDANTRY. The nova is
	 * delivered as an ordinary area blow, the same way `War_Artillery_Strike`
	 * delivers its own, so armour and resistances take their cut on the way in
	 * and what reaches health is less than the figure stated. The row says what
	 * is dealt. `ACataclysmDungeonGameMode` cannot promise what arrives without
	 * bypassing every defence the player has earned, which no other rule does.
	 */
	static constexpr float BrandNovaMaxHealthPercent = 20.0f;

	/**
	 * How far the nova reaches.
	 *
	 * THE ONE FIGURE THE ROW DOES NOT STATE, and it is declared as
	 * `InfernalRainRadiusCm` rather than as a number for the reason
	 * `HellfireRadiusCm` above gives: 300 is this project's settled answer for a
	 * thing at a point on the floor.
	 *
	 * NOT `ArtilleryStrikeRadiusCm`, WHICH IS 600, because that figure belongs to
	 * a circle its own row calls "a massive red circle" and this row says nothing
	 * about size.
	 */
	static constexpr float BrandNovaRadiusCm = InfernalRainRadiusCm;

	static_assert(
		BrandStacksToErupt > 1,
		"A nova at one stack is a nova on every blow, and the row's word 'stacks' "
		"describes nothing.");

	static_assert(
		BrandNovaMaxHealthPercent > 0.0f && BrandNovaMaxHealthPercent < 100.0f,
		"At zero the nova deals nothing and the row is unbuilt; at a hundred it "
		"kills a player at full health outright, which the row does not say.");

	static_assert(
		BrandNovaRadiusCm > 0.0f,
		"A nova that reaches nowhere reaches nobody, the player included.");

	/**
	 * What a mushroom does to the player standing on it, in percent, each way.
	 *
	 * BOTH ARE THE ROW'S OWN FIGURES: "either a 50% speed boost or a 50% slow".
	 * `tools/tests/test_dungeon_modifier_rules_are_the_rows.py` holds each
	 * constant against the sentence it came from, so the row and these cannot
	 * drift apart.
	 *
	 * THEY ARE NOT THE SAME NUMBER TWICE, WHICH IS WORTH SAYING BECAUSE THEY
	 * READ AS ONE. A 50% boost multiplies speed by 1.5 and a 50% slow multiplies
	 * it by 0.5, so the pair is not symmetrical and a player who steps on one of
	 * each is left at 0.75 of their speed rather than back where they started.
	 * The row asks for two shares of the same stat and says nothing about
	 * cancelling, so they compose the way every other pair in this game
	 * composes.
	 */
	static constexpr float FungalOvergrowthSpeedMorePercent = 50.0f;
	static constexpr float FungalOvergrowthSpeedLessPercent = 50.0f;

	/**
	 * How often a mushroom is the kind that helps, in percent.
	 *
	 * A JUDGEMENT, AND AN EVEN SPLIT IS THE ONLY ONE THE ROW SUPPORTS. "either a
	 * 50% speed boost or a 50% slow" names two outcomes and no odds between
	 * them. Any other figure would be this file deciding a thing the design left
	 * open in a direction nobody asked for.
	 *
	 * NOT A CHANCE THAT A MUSHROOM APPEARS AT ALL, which is the figure
	 * `SporeCloudsChancePercentOnDeath` and `HellfireChancePercentOnDeath` hold
	 * for their rows. This row states no such chance -- "Killing enemies creates
	 * mushrooms" is unconditional, the way Withered Ground's "Enemies leave
	 * patches of Barren Earth on death" is -- so every creature death leaves one
	 * and this figure only decides which kind.
	 */
	static constexpr float FungalOvergrowthBoostChancePercent = 50.0f;

	/**
	 * How wide a mushroom is.
	 *
	 * A JUDGEMENT AND IT IS THE HOUSE FIGURE, declared as another rule's
	 * constant rather than as a number for the reason `BrandNovaRadiusCm` above
	 * gives. Withered Ground's patch, a Singularity Well, Infernal Rain's patch
	 * and the Gatekeeper's Soulfall are all 300 cm, and a mushroom is the same
	 * thing: a piece of ground a player stands on.
	 */
	static constexpr float FungalOvergrowthMushroomRadiusCm =
		WitheredGroundPatchRadiusCm;

	static_assert(
		FungalOvergrowthSpeedLessPercent > 0.0f
			&& FungalOvergrowthSpeedLessPercent < 100.0f,
		"A mushroom's slow is no longer a fraction of the speed a character "
		"walks at. At 100 it stops them dead, which the row does not ask for, "
		"and the pipeline floors a Less at -99 so the figure would stop meaning "
		"what it says.");

	static_assert(
		FungalOvergrowthSpeedMorePercent > 0.0f,
		"A boost of nothing is not a boost, and the row's promise of one is "
		"then unbuilt.");

	static_assert(
		FungalOvergrowthBoostChancePercent > 0.0f
			&& FungalOvergrowthBoostChancePercent < 100.0f,
		"Every mushroom is now the same kind, and the row's word 'either' "
		"describes nothing.");

	// A MUSHROOM THAT REACHES NOWHERE CAN BE STOOD ON BY NOBODY, so this row is
	// unbuilt at zero however right everything else is.
	//
	// AND NOT `== WitheredGroundPatchRadiusCm`, WHICH IS WHAT THIS ASSERTION
	// SAID FIRST. The constant is DECLARED as that one three lines above, so
	// comparing the two is A == A: an assertion no edit to this file could ever
	// make fail, which is worse than none because it reads like a guard. The
	// derivation is held instead by
	// `test_fungal_overgrowth_mushroom_radius_is_still_a_derivation` in
	// `tools/tests/test_dungeon_modifier_rules_are_the_rows.py`, which reads the
	// declaration as text and fails when it becomes a number -- the same way
	// Hellfire's and Brand of the Aggressor's derived radii are held, and each
	// of those asserts only that it is positive.
	static_assert(
		FungalOvergrowthMushroomRadiusCm > 0.0f,
		"A mushroom that reaches nowhere is a mushroom nobody can stand on.");

	/**
	 * What share of a floor's creatures are illusions, in percent.
	 *
	 * A JUDGEMENT, AND THE ROW STATES NOTHING. "Some enemies are illusions" is
	 * the whole of it. `tools/tests/test_dungeon_modifier_rules_are_the_rows.py`
	 * fails if the row ever states a figure of its own, at which point this
	 * stops being a judgement and has to be read off the row instead.
	 *
	 * ONE IN FOUR, AND THE REASONING IS THE ROW'S OWN SUBJECT. This rule works by
	 * uncertainty: it is worth something only while the player cannot tell which
	 * creature in front of them is real. That fails in both directions. At a
	 * large share most of what a player meets is harmless and the floor stops
	 * being dangerous; at a small one a player would finish a dungeon without
	 * meeting an illusion and the row would change nothing. A quarter keeps most
	 * enemies real and still puts illusions in front of a player on every floor.
	 *
	 * NOT THE TABLE'S 10, WHICH IS THE FIGURE THE TWO ROWS BEFORE THIS ONE TOOK.
	 * `SporeCloudsChancePercentOnDeath` and `HellfireChancePercentOnDeath` are
	 * both 10 because that is what `game/Data/DungeonModifiers.csv` uses for a
	 * CHANCE FIRED BY AN EVENT. This is not that: it is a share of a floor's
	 * population, decided once per creature as it is placed, and nothing in the
	 * table sets a precedent for one.
	 *
	 * DECIDED PER CREATURE AND NOT AS A COUNT PER FLOOR. A count would need to
	 * know how many creatures a floor holds before placing any of them, and it
	 * would make the number of illusions predictable to a player who counted.
	 */
	static constexpr float IllusoryEnemiesSharePercent = 25.0f;

	/**
	 * How often a blow the player lands provokes a retaliation, in percent.
	 *
	 * A JUDGEMENT, AND THE TABLE'S OWN FIGURE FOR THIS SHAPE. The row says
	 * "a chance" and states none. Ten is what `game/Data/DungeonModifiers.csv`
	 * uses for a chance fired by an event, and it is what
	 * `SporeCloudsChancePercentOnDeath` and `HellfireChancePercentOnDeath` both
	 * took for the same reason.
	 *
	 * THAT PRECEDENT APPLIES HERE AND DID NOT APPLY TO THE ROW BEFORE THIS ONE.
	 * `IllusoryEnemiesSharePercent` is deliberately 25 rather than 10, because a
	 * share of a floor's population is not a chance fired by an event. This one
	 * is fired by an event, so the ten is the right precedent rather than a
	 * habit.
	 */
	static constexpr float HolyRepercussionsChancePercentOnHit = 10.0f;

	/**
	 * How far a radiant burst reaches.
	 *
	 * A JUDGEMENT, declared as another rule's constant rather than as a number
	 * for the reason `BrandNovaRadiusCm` gives: 300 is this project's settled
	 * answer for a thing at a point on the floor. The row says "in an area" and
	 * nothing about size.
	 */
	static constexpr float HolyRepercussionsBurstRadiusCm = InfernalRainRadiusCm;

	/**
	 * The most Judgment stacks the player carries, and what one is worth.
	 *
	 * BOTH ARE JUDGEMENTS AND THE ROW STATES NEITHER. It says "a stacking debuff
	 * that increases holy damage taken" and stops.
	 *
	 * THE CAP IS `WastingSicknessMostStacks`'S FIGURE AND NOT BRAND'S. Five,
	 * because Judgment makes the player take MORE damage and an uncapped count
	 * would make a floor lethal in a way the row does not ask for.
	 * `Famine_Wasting_Sickness` caps at five for the same shape of reason;
	 * `Demonic_Brand_of_the_Aggressor`'s twenty is a count that ERUPTS and
	 * clears rather than a debuff that stays.
	 *
	 * WHAT A STACK IS WORTH HAS NO PRECEDENT IN THIS FILE AT ALL, and that is
	 * said plainly rather than dressed up. No other rule lowers one resistance,
	 * so there is no figure to follow. Five percent per stack is twenty-five at
	 * the cap, which is a quarter of one resistance -- enough for a player to
	 * feel on a Celestial floor and far from the pipeline's clamp.
	 */
	static constexpr int32 HolyRepercussionsJudgmentMostStacks = 5;
	static constexpr float HolyRepercussionsJudgmentLessPerStackPercent = 5.0f;

	/**
	 * What one cloud drains from the player, as a share of MAXIMUM health.
	 *
	 * A JUDGEMENT. The row says "a small portion of your health" and states no
	 * figure. A share of the maximum rather than of what the player has now,
	 * which is `Demonic_Brand_of_the_Aggressor`'s shape, so a cloud costs a
	 * wounded player the same as a healthy one rather than less.
	 */
	static constexpr float LeechSporesDrainPercentOfMaximumHealth = 10.0f;

	/**
	 * How wide a cloud is.
	 *
	 * A JUDGEMENT, declared as another rule's constant rather than as a number
	 * for the reason `BrandNovaRadiusCm` gives: 300 cm is this project's settled
	 * answer for a thing at a point on the floor. The row says "a cloud".
	 */
	static constexpr float LeechSporesCloudRadiusCm = WitheredGroundPatchRadiusCm;

	/**
	 * How far from the player a creature can be and still be healed.
	 *
	 * THE ROW'S OWN FIGURE: "any enemies within a 10-meter radius". Measured
	 * from the PLAYER at the moment of the drain rather than from the cloud,
	 * because the drain is what feeds the heal and it is the player who is
	 * drained.
	 */
	static constexpr float LeechSporesHealRadiusCm = 1000.0f;

	static_assert(
		LeechSporesDrainPercentOfMaximumHealth > 0.0f
			&& LeechSporesDrainPercentOfMaximumHealth < 100.0f,
		"A cloud that drains nothing heals nothing and the row is unbuilt; one "
		"that drains all of a player's maximum kills them on contact, which 'a "
		"small portion' does not describe.");

	static_assert(
		LeechSporesCloudRadiusCm > 0.0f,
		"A cloud that covers nowhere can be touched by nobody.");

	static_assert(
		LeechSporesHealRadiusCm > LeechSporesCloudRadiusCm,
		"The heal now reaches no further than the cloud is wide. The row says "
		"'within a 10-meter radius', which is wider than a cloud, and this rule "
		"deliberately read that over a record that grouped it with rules acting "
		"only inside their own patch.");

	/**
	 * What each death counted adds to one pulse, as a share of the player's MAXIMUM
	 * health.
	 *
	 * A JUDGEMENT, ruled under the owner's delegation of unstated figures. The row
	 * says the pulses "grow stronger with the number of enemies slain" and gives no
	 * figure. A share of the maximum follows `ArtilleryStrikeMaxHealthPercent` and
	 * `BrandNovaMaxHealthPercent`, so a pulse costs a wounded player what it costs a
	 * healthy one. An altar nobody has fed deals nothing.
	 */
	static constexpr float BloodAltarMaxHealthPercentPerDeath = 0.5f;

	/**
	 * The most one pulse can take, as a share of the player's maximum health.
	 *
	 * A JUDGEMENT. The row states no ceiling; without one, enough deaths make every
	 * pulse a certain kill, and the row does not say the altar kills outright. For
	 * comparison, `ArtilleryStrikeMaxHealthPercent` is 25.
	 */
	static constexpr float BloodAltarMostMaxHealthPercent = 30.0f;

	/**
	 * The death at which a pulse stops growing.
	 *
	 * DERIVED FROM THE TWO FIGURES ABOVE rather than written down, so the count the
	 * floor panel shows and the damage stop at the same death.
	 */
	static constexpr int32 BloodAltarDeathsToCeiling = static_cast<int32>(
		BloodAltarMostMaxHealthPercent / BloodAltarMaxHealthPercentPerDeath + 0.5f);

	/**
	 * How wide the ring that marks the altar at the exit is drawn.
	 *
	 * ONLY A MARK SINCE ISSUE #2855: A PULSE REACHES THE PLAYER ANYWHERE ON THE FLOOR.
	 * Until then this was the pulse's reach, a judgement of 2026-09-16 ("The stairs
	 * stand at the centre, so no player leaves the floor without entering it"), and
	 * a player who walked onto the stairs and down was inside it for well under one
	 * of the 30 second pulses: the owner played four Blood Altar floors on 2026-11-22
	 * and took no pulse at all. The ring keeps its old width so the altar looks as it
	 * did; nothing reads it to decide who a pulse hits.
	 */
	static constexpr float BloodAltarRingRadiusCm = 1000.0f;

	/**
	 * How long after the floor's start, and after each pulse, the next pulse comes.
	 *
	 * THE PROJECT OWNER'S FIGURE, not a judgement. Nothing derives it, and nothing
	 * else here is derived from it.
	 */
	static constexpr float BloodAltarSecondsBetweenPulses = 30.0f;

	static_assert(
		BloodAltarMaxHealthPercentPerDeath > 0.0f
			&& BloodAltarMaxHealthPercentPerDeath <= BloodAltarMostMaxHealthPercent,
		"A death that adds nothing leaves the altar harmless however much it is "
		"fed, and one that adds more than the ceiling reaches the ceiling at the "
		"first death, which is not 'grow stronger'.");

	static_assert(
		BloodAltarMostMaxHealthPercent < 100.0f,
		"A pulse allowed to take all of a player's maximum health is a certain kill "
		"once the altar is fed, which the row does not describe.");

	static_assert(
		static_cast<float>(BloodAltarDeathsToCeiling) * BloodAltarMaxHealthPercentPerDeath
			== BloodAltarMostMaxHealthPercent,
		"The share per death no longer divides the ceiling evenly, so a pulse would "
		"reach its ceiling part way through a death and the floor panel's count "
		"would stop at a different death from the damage.");

	static_assert(
		BloodAltarRingRadiusCm > 0.0f && BloodAltarSecondsBetweenPulses > 0.0f,
		"An altar drawn as nothing, or one that pulses on every beat, is not the row.");

	/**
	 * How much Necrotic Ground cuts the health a player standing in its fog restores,
	 * in points of `HealingReceivedReduction`.
	 *
	 * THE ROW'S OWN FIGURE: "reduces your healing effectiveness by 50%". Death's
	 * Embrace writes the same stat, and the two add. The stat is held between 0 and
	 * 100, so a player at five Embrace stacks (50) standing in the fog (50 more)
	 * restores no health at all.
	 */
	static constexpr float NecroticGroundHealingLessPercent = 50.0f;

	/**
	 * What a creature in the fog regains a second, as a share of its own maximum health, unless it is a boss
	 * (`NecroticGroundBossRegenPercentPerSecond`).
	 *
	 * THE ROW'S OWN FIGURE, as the coordinating session ruled it on 2026-12-03: "Enemies standing in the fog regen
	 * their health at 3%/s, and bosses at 0.5%/s." The row said 10%/s until then, which a creature at full fight
	 * outhealed most players' damage with; `docs/DECISIONS.md` has the regeneration the genre gives and why three. Since
	 * issue #3026 the fog is the whole floor, so this reaches every creature that can move; the tests and the floor
	 * panel read it from here.
	 */
	static constexpr float NecroticGroundCreatureRegenPercentPerSecond = 3.0f;

	/**
	 * What a boss in the fog regains a second, as a share of its own maximum health.
	 *
	 * THE ROW'S OWN FIGURE, the same ruling's "and bosses at 0.5%/s". A boss is what
	 * `ACataclysmEnemyCharacter::IsBoss` says one is: the Boss and Cataclysm Boss rarity rungs.
	 */
	static constexpr float NecroticGroundBossRegenPercentPerSecond = 0.5f;

	static_assert(
		NecroticGroundBossRegenPercentPerSecond > 0.0f
			&& NecroticGroundBossRegenPercentPerSecond < NecroticGroundCreatureRegenPercentPerSecond,
		"The row gives a boss a regeneration of its own and a lower one than every other creature's.");

	/**
	 * What the fog burns a player standing in it for, a second, as a share of maximum
	 * health.
	 *
	 * A JUDGEMENT. The ground zones other floor rules place that burn by the second
	 * take one of two shares: 2%, Infernal Rain's and Hallowed Groundfall's, or 1%,
	 * `SingularityWellsPercentPerSecond`. The fog takes the lower because it also
	 * halves healing. The row says "deals damage over time" and gives no figure.
	 */
	static constexpr float NecroticGroundPercentPerSecond = SingularityWellsPercentPerSecond;

	/** How often the burn lands, which is what "a second" in the figure above means. */
	static constexpr float NecroticGroundSecondsBetweenBurns = 1.0f;

	static_assert(
		NecroticGroundHealingLessPercent > 0.0f && NecroticGroundHealingLessPercent <= 100.0f,
		"The healing cut is a share of a hundred, and at zero the fog cuts nothing.");

	/**
	 * How long a creature must stay alive for each stack of Ravenous Hoard.
	 *
	 * A JUDGEMENT, ruled under the owner's delegation of unstated figures, and Death's
	 * Embrace's figure: that row is this project's answer to "worse the longer you
	 * stay", on the player's side. The row states no rate.
	 */
	static constexpr float RavenousHoardSecondsPerStack = DeathsEmbraceSecondsPerStack;

	/** The most stacks a creature holds. A JUDGEMENT, and Death's Embrace's cap. */
	static constexpr int32 RavenousHoardMostStacks = DeathsEmbraceMostStacks;

	/**
	 * What each stack adds to a creature's attack damage, as a share of its own base.
	 *
	 * A JUDGEMENT, and Death's Embrace's figure for a stack, so at the cap a creature
	 * hits half as hard again. The row says only "grow stronger".
	 */
	static constexpr float RavenousHoardDamagePercentPerStack =
		DeathsEmbracePercentPerStack;

	static_assert(
		RavenousHoardSecondsPerStack > 0.0f && RavenousHoardMostStacks > 0
			&& RavenousHoardDamagePercentPerStack > 0.0f,
		"A creature that never gains a stack, or gains one worth nothing, does not grow "
		"stronger the longer it lives.");

	/**
	 * How long between one wave of Grave Tide and the next, counted from the floor's
	 * start.
	 *
	 * A JUDGEMENT, ruled under the owner's delegation, and the figure this project uses
	 * for a floor event on a clock: `ArtilleryStrikeSecondsBetween`. The row says
	 * "periodically" and states no figure.
	 */
	static constexpr float GraveTideSecondsBetweenWaves = ArtilleryStrikeSecondsBetween;

	/** How long into a floor the first wave rises: 10 seconds, the owner's ruling of 2026-11-29 (issue #2990). */
	static constexpr float GraveTideFirstWaveSeconds = 10.0f;

	/** The band around the player a wave rises in: 10 to 25 metres, the owner's ruling of 2026-11-29 (issue #2990). */
	static constexpr float GraveTideNearestCm = 1000.0f;
	static constexpr float GraveTideFarthestCm = 2500.0f;

	/** The Death mark drawn under each rising creature: 1.5 seconds (the ruling) and a metre across (a judgement). */
	static constexpr float GraveTideRiseMarkSeconds = 1.5f;
	static constexpr float GraveTideRiseMarkRadiusCm = 100.0f;

	static_assert(GraveTideFirstWaveSeconds > 0.0f && GraveTideFirstWaveSeconds < GraveTideSecondsBetweenWaves
					  && GraveTideNearestCm < GraveTideFarthestCm,
				  "A first wave later than the cadence, or a band with no width, is not the owner's ruling.");

	/** How many creatures rise in the first wave. A JUDGEMENT. */
	static constexpr int32 GraveTideFirstWaveCreatures = 3;

	/** How many more rise in each wave after the first. A JUDGEMENT: "more numerous". */
	static constexpr int32 GraveTideMoreCreaturesPerWave = 1;

	/** How many waves one floor holds. A JUDGEMENT: without a ceiling a floor fills. */
	static constexpr int32 GraveTideMostWaves = 6;

	/**
	 * What each wave after the first adds to its creatures' attack damage, as a share of
	 * their own.
	 *
	 * A JUDGEMENT, and Death's Embrace's figure for a step, the same share Ravenous
	 * Hoard gives for time alive. "Grow stronger" states no figure.
	 */
	static constexpr float GraveTideDamagePercentPerWave = DeathsEmbracePercentPerStack;

	/**
	 * The most a wave's creatures are placed with, as a share of their own damage.
	 *
	 * A JUDGEMENT, and Ravenous Hoard's ceiling: that rule's cap of stacks at that share
	 * each, so a wave cannot place a creature stronger than one that lived to its cap.
	 */
	static constexpr float GraveTideMostDamagePercent =
		RavenousHoardMostStacks * GraveTideDamagePercentPerWave;

	static_assert(
		GraveTideSecondsBetweenWaves > 0.0f && GraveTideMostWaves > 0
			&& GraveTideFirstWaveCreatures > 0,
		"A tide with no wave, no creature in it or no time between waves is not the row.");

	/**
	 * How far a creature's health must fall before it can mutate, as a share of its
	 * maximum.
	 *
	 * STATED BY THE ROW, WHICH IS UNUSUAL AMONG THESE FIGURES: "once they drop below 75%
	 * hp". It is not a judgement, and
	 * `tools/tests/test_dungeon_modifier_rules_are_the_rows.py` reads the row's own
	 * sentence for the number rather than trusting this line.
	 */
	static constexpr float VolatileEvolutionHealthPercentToMutate = 75.0f;

	/**
	 * The chance a creature under that share mutates, on each beat of the floor.
	 *
	 * A JUDGEMENT, ruled under the project owner's delegation. The row says only "a
	 * chance" and states no figure.
	 *
	 * ITS OWN NUMBER RATHER THAN ANOTHER ROW'S, DELIBERATELY. Ten is what this library
	 * already uses wherever a row says a chance -- `SporeCloudsChancePercentOnDeath`,
	 * `HellfireChancePercentOnDeath` and `HolyRepercussionsChancePercentOnHit` are all
	 * ten -- so this starts from that figure. Writing it as `= SporeCloudsChance...`
	 * would say the two must move together, and nothing in the design says that.
	 */
	static constexpr float VolatileEvolutionChancePercent = 10.0f;

	/** How many rungs of the rarity ladder one mutation climbs. A JUDGEMENT: one. */
	static constexpr int32 VolatileEvolutionRungsGained = 1;

	/**
	 * The highest rung a mutation reaches: Herald, the rung under the first boss.
	 *
	 * A JUDGEMENT, ruled under the project owner's delegation.
	 * `ACataclysmEnemyCharacter::FirstBossRarityStep` is 4 and `IsBoss()` is that
	 * comparison, so a rule allowed one rung higher could make a boss out of an
	 * ordinary creature in the middle of a fight, carrying the boss stun rule and the
	 * boss row of `game/Data/EnemyDrops.csv` with it.
	 *
	 * TIED TO THAT CONSTANT BY A `static_assert` IN `CataclysmDungeonGameMode.cpp`,
	 * where the cap is applied, because this header does not include the creature class
	 * and should not: it is a table of figures that the tests and the Python checks
	 * read.
	 */
	static constexpr int32 VolatileEvolutionHighestRung = 3;

	static_assert(
		VolatileEvolutionHealthPercentToMutate > 0.0f
			&& VolatileEvolutionHealthPercentToMutate < 100.0f
			&& VolatileEvolutionChancePercent > 0.0f
			&& VolatileEvolutionChancePercent <= 100.0f
			&& VolatileEvolutionRungsGained > 0
			&& VolatileEvolutionHighestRung >= VolatileEvolutionRungsGained,
		"A threshold at full health or at none, a chance of nothing, a climb of no rungs "
		"or a ceiling below one climb is not a creature that mutates when it is wounded.");

	/**
	 * How far a creature's health must fall before it calls its guards, as a share of its
	 * maximum. STATED BY THE ROW: "drops below 30% health".
	 */
	static constexpr float RoyalGuardHealthPercentToSummon = 30.0f;

	/** The chance it calls them when it falls that far. STATED BY THE ROW: "50% chance". */
	static constexpr float RoyalGuardChancePercent = 50.0f;

	/** How many arrive. STATED BY THE ROW: "two guards". */
	static constexpr int32 RoyalGuardGuardsSummoned = 2;

	/**
	 * The lowest rung that calls guards at all: Elite, the rung above Common.
	 *
	 * A JUDGEMENT, ruled under the project owner's delegation, because the row's own
	 * words name no rung this game has. See `RoyalGuardKey` above for what it says and
	 * what the three ladders in the data actually are.
	 */
	static constexpr int32 RoyalGuardLowestRungThatSummons = 1;

	/**
	 * The highest rung a guard can arrive at: the same ceiling Volatile Evolution has.
	 *
	 * NOT A SECOND NUMBER, DELIBERATELY. Both rules are held below the first boss rung
	 * for one reason -- a floor rule must not make a boss out of an ordinary creature in
	 * the middle of a fight -- and that reason is tied to
	 * `ACataclysmEnemyCharacter::FirstBossRarityStep` by the `static_assert` beside the
	 * other rule's ceiling in `CataclysmDungeonGameMode.cpp`. Writing a second 3 here
	 * would be the same fact in two places with nothing holding them together.
	 */
	static constexpr int32 RoyalGuardHighestRung = VolatileEvolutionHighestRung;

	static_assert(
		RoyalGuardHealthPercentToSummon > 0.0f
			&& RoyalGuardHealthPercentToSummon < 100.0f
			&& RoyalGuardChancePercent > 0.0f
			&& RoyalGuardChancePercent <= 100.0f
			&& RoyalGuardGuardsSummoned > 0
			&& RoyalGuardLowestRungThatSummons > 0,
		"A threshold at full health or at none, a chance of nothing, no guards at all, or "
		"a rule that every creature answers is not the row.");

	/**
	 * The chance a kill the player made brings a greater creature out of the corpse.
	 *
	 * A JUDGEMENT, ruled under the project owner's delegation. The row says
	 * "Occassionally" -- its own spelling -- and states no figure.
	 *
	 * FIVE, A PLAY-TEST FIGURE, WITH NO CEILING A FLOOR. The coordinating session's ruling of
	 * 2026-12-02 (issue #3027), on the owner's "Not sure why there would only be one of them
	 * popping out but it should be more. Like the dead rising chance.": Dead Rising has no
	 * ceiling, so neither has this, and the chance came down from the house figure of ten
	 * so a floor of about 190 creatures sees about nine princes rather than nineteen. A
	 * creature that rose as a prince brings none (`ACataclysmEnemyCharacter::bIsADemonPrince`),
	 * as a creature that rose under Dead Rising never rolls again.
	 */
	static constexpr float DemonPrinceChancePercent = 5.0f;

	/**
	 * The rung the risen creature stands at: the same ceiling the other two rules use.
	 *
	 * NOT A THIRD NUMBER, for the reason `RoyalGuardHighestRung` gives: one fact, one
	 * place, and the tie to `ACataclysmEnemyCharacter::FirstBossRarityStep` lives beside
	 * Volatile Evolution's ceiling in `CataclysmDungeonGameMode.cpp`.
	 */
	static constexpr int32 DemonPrinceRung = VolatileEvolutionHighestRung;

	static_assert(
		DemonPrinceChancePercent > 0.0f && DemonPrinceChancePercent <= 100.0f,
		"A chance of nothing is not the row.");

	/**
	 * The chance a kill the player made passes the corpse's debuffs on.
	 *
	 * STATED BY THE ROW: "there is a 25% chance for the disease to spread". Not a
	 * judgement, and `tools/tests/test_dungeon_modifier_rules_are_the_rows.py` reads the
	 * row's own sentence for it.
	 */
	static constexpr float EpidemicSpreadChancePercent = 25.0f;

	/**
	 * How many spreads in a row end the chain by killing everything nearby.
	 *
	 * STATED BY THE ROW: "If the disease spreads 5 times in a single chain".
	 */
	static constexpr int32 EpidemicSpreadsToKill = 5;

	/**
	 * How far the disease reaches, and how far the killing at the end of a chain reaches.
	 *
	 * A JUDGEMENT, ruled under the project owner's delegation, and NOT A NUMBER OF ITS
	 * OWN: it is the reach the two existing spreading nodes already have,
	 * `UCataclysmContagion::RadiusMetres`. The row says "a nearby enemy" and "all nearby
	 * enemies" and states no distance, and a second six in this file would be the same
	 * design figure written twice.
	 */
	static constexpr float EpidemicRadiusMetres = UCataclysmContagion::RadiusMetres;

	/** How many Plague Lords one floor may have. A JUDGEMENT: one, so a floor cannot fill. */
	static constexpr int32 EpidemicPlagueLordsPerFloor = 1;

	/** The rung a Plague Lord stands at: the ceiling the other rules share. */
	static constexpr int32 EpidemicPlagueLordRung = VolatileEvolutionHighestRung;

	static_assert(
		EpidemicSpreadChancePercent > 0.0f && EpidemicSpreadChancePercent <= 100.0f
			&& EpidemicSpreadsToKill > 0 && EpidemicRadiusMetres > 0.0f
			&& EpidemicPlagueLordsPerFloor > 0,
		"A chance of nothing, a chain that is over before it starts, no reach at all, or "
		"no Plague Lord allowed is not the row.");

	/**
	 * How far a death has to be from an Elite to feed it.
	 *
	 * A JUDGEMENT, ruled under the project owner's delegation, and NOT A NUMBER OF ITS
	 * OWN. The row says "nearby" and states no distance. This is the reach Epidemic
	 * already uses for the same word, `UCataclysmContagion::RadiusMetres`, so "nearby" in
	 * a floor rule means one distance rather than two.
	 */
	static constexpr float BloodForgedChampionsRadiusMetres =
		UCataclysmContagion::RadiusMetres;

	/**
	 * How many deaths nearby raise a champion one rung.
	 *
	 * A JUDGEMENT, ruled under the project owner's delegation. The row says only that
	 * Elites "absorb the strength of nearby dying allies, growing stronger". Three, so an
	 * Elite needs six deaths to reach Herald and the change is something a player watches
	 * happen rather than meets already finished.
	 */
	static constexpr int32 BloodForgedChampionsDeathsPerRung = 3;

	/**
	 * The lowest rung that absorbs anything: Elite, the rung above Common.
	 *
	 * DECLARED AS `RoyalGuardLowestRungThatSummons` AND NOT AS 1. That constant already
	 * carries this project's answer to "which creatures count as Elite", with the reading
	 * of `game/Data/EnemyRarities.csv` that produced it. Rules meaning the same rung
	 * should not be able to drift apart.
	 *
	 * THIS SENTENCE COUNTED THE RULES UNTIL 2026-09-18 AND SAID "TWO". `Commander's Aura`
	 * declares its own lowest rung the same way and made it three. Count the declarations
	 * rather than reading a number here: a comment that counts what sits under it goes
	 * wrong without being touched, and nothing reports it. Issue #1760 records the habit.
	 */
	static constexpr int32 BloodForgedChampionsLowestRung =
		RoyalGuardLowestRungThatSummons;

	/**
	 * The rung a champion stops at, which is the mini-boss the row names.
	 *
	 * DECLARED AS `VolatileEvolutionHighestRung` AND NOT AS 3, for the reason Royal
	 * Guard, Demon Prince and Epidemic all declare theirs that way: that constant is tied
	 * to `ACataclysmEnemyCharacter::FirstBossRarityStep` by the `static_assert` beside it,
	 * so no floor rule can make a boss out of an ordinary creature.
	 */
	static constexpr int32 BloodForgedChampionsHighestRung = VolatileEvolutionHighestRung;

	static_assert(
		BloodForgedChampionsRadiusMetres > 0.0f
			&& BloodForgedChampionsDeathsPerRung > 0
			&& BloodForgedChampionsLowestRung < BloodForgedChampionsHighestRung,
		"No reach at all, a rung earned by no deaths, or a floor already at the ceiling "
		"is not the row: an Elite has to be able to rise.");

	/**
	 * The chance a creature the player kills leaves a wraith.
	 *
	 * STATED BY THE ROW: "Enemies have a 10% chance of turning into wraiths when killed".
	 *
	 * DECLARED AS `SporeCloudsChancePercentOnDeath` AND NOT AS TEN, AND THAT READS
	 * BACKWARDS UNTIL YOU KNOW WHY. That constant was DERIVED FROM THIS ROW on 2026-09-14,
	 * as the comment above it says at length: this is the only row in the table stating a
	 * figure for a chance fired by ANY enemy's death. So the two are one design figure,
	 * and the rule this project follows everywhere else -- the reach, the Elite floor and
	 * the Herald ceiling all name an existing constant rather than repeat its number --
	 * says they must not be able to drift apart.
	 *
	 * THE DIRECTION IS FORCED BY DECLARATION ORDER, not chosen. A static member can only
	 * name one declared before it, and Spore Clouds' sits 765 lines above this. The
	 * comment on that one points back here so a reader coming from either end finds the
	 * other. Ruled under the project owner's delegation.
	 */
	static constexpr float VengefulWraithsChancePercent = SporeCloudsChancePercentOnDeath;

	/**
	 * What a wraith takes off every hit, as ONE multiplicative source.
	 *
	 * STATED BY THE ROW: "Wraiths have 90% damage reduction". **WHICH LAYER IT IS WRITTEN
	 * INTO IS THE PROJECT OWNER'S DECISION OF 2026-09-17**, and it had to be made because
	 * 90 IS ABOVE THE CAP ON THE ADDITIVE LAYER. `UCataclysmDamageCalculation::
	 * DamageReductionCap` is 75 and its comment records that Path of Exile's 90% "was
	 * deliberately not copied", because that 90% covers physical damage alone where this
	 * covers all eight types. Issue #644.
	 *
	 * SO IT IS WRITTEN INTO `DamageReductionMore`, the multiplicative bucket, whose bound
	 * is `MoreDamageReductionCap` at 99. A wraith therefore takes a tenth of whatever the
	 * other layers leave, which is what the row's number says, and the 75 cap on the
	 * additive pool is untouched.
	 *
	 * THIS IS THE LARGEST MULTIPLICATIVE REDUCTION IN THE GAME, and the entry says so.
	 * That bound's own comment notes "the largest multiplicative node in any class tree
	 * is 3% per point over 8 points, which is 24%". The owner's reason for allowing it
	 * here: a wraith is one temporary creature the player is meant to hunt down, which is
	 * not the same kind of number as a permanent node on a passive tree.
	 */
	static constexpr float VengefulWraithsDamageReductionMore = 90.0f;

	/**
	 * How much more attack damage, attack speed and movement speed a wraith has.
	 *
	 * STATED BY THE ROW: "20% increased damage, movespeed, and attack speed". ONE FIGURE
	 * FOR ALL THREE, because the row states one.
	 */
	static constexpr float VengefulWraithsIncreasePercent = 20.0f;

	/**
	 * What a wraith multiplies its own sight by, so it hunts across the whole floor.
	 *
	 * A JUDGEMENT, ruled under the project owner's delegation, and SIZED BY MEASUREMENT
	 * rather than picked. The row says "across the entire dungeon" and states no
	 * distance.
	 *
	 * THE MULTIPLIER SCALES EACH CREATURE'S OWN RADIUS, not a shared base --
	 * `ACataclysmCharacterBase::NoticesFromCm` is `SightRadiusCm() * multiplier` -- and
	 * the smallest of the seven designed creatures' own radii is 1000 cm. The largest
	 * floor is `FCataclysmFloorGenerator::MostFloorSide` of
	 * `FCataclysmFloorGenerator::CellSizeCm`, so 48 x 400 = 19,200 cm a side and about
	 * 27,153 cm corner to corner. Thirty times 1000 is 30,000, which covers it.
	 *
	 * `CataclysmDungeonGameMode.cpp` carries the `static_assert` that holds this figure to
	 * that span; it is there rather than here because that file already includes the floor
	 * generator and the Imp, and this one includes neither.
	 */
	static constexpr float VengefulWraithsSightMultiplier = 30.0f;

	static_assert(
		VengefulWraithsChancePercent > 0.0f && VengefulWraithsChancePercent <= 100.0f
			&& VengefulWraithsDamageReductionMore > 0.0f
			&& VengefulWraithsIncreasePercent > 0.0f
			&& VengefulWraithsSightMultiplier > 1.0f,
		"A chance of nothing, a wraith that takes no less damage, a wraith no stronger "
		"than what it rose from, or one that sees no further than its kind is not the "
		"row.");

	/**
	 * How long a judgment zone stands.
	 *
	 * STATED BY THE ROW: "Radiant zones spawn for 20 seconds".
	 */
	static constexpr float JudgmentZonesSeconds = 20.0f;

	/**
	 * How many ticks of this rule's damage earn the floor's loot bonus.
	 *
	 * STATED BY THE ROW: "if triggered 5+ times". THE PLUS IS WHY THIS IS A FLOOR AND NOT
	 * AN EXACT COUNT, and why the ticks need not be consecutive.
	 */
	static constexpr int32 JudgmentZonesTriggersForTheBonus = 5;

	/**
	 * How far a judgment zone reaches.
	 *
	 * DECLARED AS `WitheredGroundPatchRadiusCm` AND NOT AS 300. That is this project's
	 * settled answer for a patch of ground, shared by Infernal Rain, Singularity Wells and
	 * Withered Ground, and Spore Clouds already declares itself as it. The row states no
	 * distance.
	 */
	static constexpr float JudgmentZonesRadiusCm = WitheredGroundPatchRadiusCm;

	/**
	 * How far from the player a zone may appear.
	 *
	 * DECLARED AS `InfernalRainFallsWithinCm` AND NOT AS 1200, for the same reason: it is
	 * the settled answer for where a hazard laid near the player falls, shared with
	 * Singularity Wells.
	 */
	static constexpr float JudgmentZonesFallsWithinCm = InfernalRainFallsWithinCm;

	/**
	 * How many judgment zones may stand at once.
	 *
	 * A JUDGEMENT, ruled under the project owner's delegation, WRITTEN AS A FIGURE AND NOT
	 * TIED. Infernal Rain's `InfernalRainMostPatches` and Singularity Wells'
	 * `SingularityWellsMostWells` are both 3, written independently. That makes three a
	 * VOCABULARY rather than one design figure, so this follows it without naming either --
	 * the same treatment `HolyRepercussionsChancePercentOnHit` gets for the table's ten.
	 */
	static constexpr int32 JudgmentZonesMostZones = 3;

	/**
	 * How long between one judgment zone appearing and the next.
	 *
	 * A JUDGEMENT, ruled under the project owner's delegation, and again a vocabulary
	 * rather than a tie: Infernal Rain lays one every 5 seconds and Singularity Wells one
	 * every 8.
	 *
	 * EIGHT, WITH THE ARITHMETIC: a zone lasts 20 seconds and three may stand at once, so
	 * one every 8 seconds reaches three at 16 seconds, just as the first is due to go. At
	 * five the ceiling would be reached at 10 seconds and the floor would sit at three for
	 * the rest of its life, which is a different rule from the one the row describes.
	 */
	static constexpr float JudgmentZonesSecondsBetweenZones = 8.0f;

	/**
	 * What a first second inside a zone costs, and what each further second adds.
	 *
	 * A JUDGEMENT ON A SHAPE THE ROW ONLY HINTS AT, ruled under the project owner's
	 * delegation. The row says standing inside "RAMPS" the damage, so it grows; the two
	 * zone rules that damage are both flat, at `SingularityWellsPercentPerSecond` 1.0 and
	 * `InfernalRainPercentPerSecond` 2.0. This starts at the lower of those and adds it
	 * again for each further whole second in the same zone.
	 */
	static constexpr float JudgmentZonesPercentPerSecond = 1.0f;

	/**
	 * Where the ramp stops.
	 *
	 * A JUDGEMENT, ruled under the project owner's delegation. Five steps of one, so the
	 * ceiling is reached at the fifth second.
	 *
	 * THAT IT LANDS ON THE SAME NUMBER AS `JudgmentZonesTriggersForTheBonus` IS A
	 * CONSEQUENCE OF TWO JUDGEMENTS AND NOT A DESIGN FACT. The row states the five; the
	 * ramp's step and ceiling were chosen separately. A reader should not infer that one
	 * was derived from the other, and moving either does not move the other.
	 */
	static constexpr float JudgmentZonesMostPercentPerSecond = 5.0f;

	/**
	 * What the floor adds to the player's magic find on a boss kill, once earned.
	 *
	 * A JUDGEMENT, ruled under the project owner's delegation, AND THE LEAST EVIDENCED
	 * FIGURE IN THIS RULE. No built floor rule writes magic find at all; the six player
	 * stats a floor rule writes are max health, maximum energy shield, max mana, healing
	 * received, movement speed and health regeneration.
	 *
	 * THE UNIT WAS MEASURED RATHER THAN ASSUMED, because the data files disagree.
	 * `UCataclysmDropRoll` multiplies by `(1 + MagicFind / 100)`, so the stat is a
	 * PERCENTAGE where 100 means +100%, and `MagicFindCeiling` stops the effective figure
	 * at 400.
	 *
	 * TWENTY, WITH THE ARITHMETIC: one gear affix, `Stat_Flat_magic_find` in
	 * `game/Data/Affixes.csv`, is worth flat 10, so this is two affixes' worth. It is
	 * bought with five ticks of the ramp above, which is 1+2+3+4+5 = 15% of the player's
	 * maximum health, and it is 5% of the 400 ceiling, so it cannot crowd out gear.
	 */
	static constexpr float JudgmentZonesMagicFind = 20.0f;

	static_assert(
		JudgmentZonesSeconds > 0.0f && JudgmentZonesTriggersForTheBonus > 0
			&& JudgmentZonesMostZones > 0 && JudgmentZonesSecondsBetweenZones > 0.0f
			&& JudgmentZonesPercentPerSecond > 0.0f
			&& JudgmentZonesMostPercentPerSecond >= JudgmentZonesPercentPerSecond
			&& JudgmentZonesMagicFind > 0.0f,
		"A zone that does not stand, a bonus earned by nothing, no zones at all, a ramp "
		"that does not climb or whose ceiling is below its first step, or a reward of "
		"nothing is not the row.");

	/**
	 * What each floor adds to every creature's damage, and what killing the floor's
	 * Commander adds to the player's armour. Issues #1820 and #41.
	 *
	 * BOTH ARE THE ROW'S OWN FIGURES, and it states the same 10% for each:
	 * "enemies damage increases by 10%" and "increase the player's armor by 10%".
	 * `tools/tests/test_dungeon_modifier_rules_are_the_rows.py` fails if the row stops
	 * saying either.
	 *
	 * TWO CONSTANTS AND NOT ONE, THOUGH THEY HOLD THE SAME NUMBER. They are two figures
	 * in the row that happen to agree, on opposite sides of the trade, and tuning one
	 * must not move the other. `JudgmentZonesMostPercentPerSecond` carries the same
	 * warning about the same coincidence.
	 */
	static constexpr float MarchOfProgressEnemyDamagePercentPerFloor = 10.0f;
	static constexpr float MarchOfProgressArmourPercentPerCommander = 10.0f;

	static_assert(
		MarchOfProgressEnemyDamagePercentPerFloor > 0.0f
			&& MarchOfProgressArmourPercentPerCommander > 0.0f,
		"A floor that makes creatures no stronger, or a Commander worth no armour, is "
		"not the row.");

	static_assert(
		HolyRepercussionsChancePercentOnHit > 0.0f
			&& HolyRepercussionsChancePercentOnHit < 100.0f,
		"Holy Repercussions is a CHANCE on a blow. At zero nothing ever "
		"retaliates and the row is unbuilt; at a hundred every blow the player "
		"lands is answered and the row's own word 'chance' describes nothing.");

	static_assert(
		HolyRepercussionsBurstRadiusCm > 0.0f,
		"A burst that reaches nowhere reaches nobody, the player included.");

	static_assert(
		HolyRepercussionsJudgmentMostStacks > 1,
		"A cap of one is not a stacking debuff, and the row's word 'stacking' "
		"describes nothing.");

	static_assert(
		HolyRepercussionsJudgmentLessPerStackPercent > 0.0f
			&& HolyRepercussionsJudgmentLessPerStackPercent
				* HolyRepercussionsJudgmentMostStacks < 100.0f,
		"Judgment at the cap now takes all of a resistance or more. The row asks "
		"for holy damage TAKEN to increase, not for the resistance to stop "
		"existing, and the pipeline clamps a single Less at -99 so the figure "
		"would stop meaning what it says.");

	static_assert(
		IllusoryEnemiesSharePercent > 0.0f
			&& IllusoryEnemiesSharePercent < 100.0f,
		"At zero no creature is ever an illusion and the row is unbuilt; at a "
		"hundred every creature is one and a floor carrying this row cannot hurt "
		"the player at all, which 'Some enemies are illusions' does not ask "
		"for.");

	static_assert(
		HellfireChancePercentOnDeath > 0.0f
			&& HellfireChancePercentOnDeath < 100.0f,
		"Hellfire is a CHANCE on death. At zero it never happens and the row is "
		"unbuilt; at a hundred every kill explodes and the row's own word "
		"'chance' describes nothing.");

	static_assert(
		HellfireRadiusCm > 0.0f,
		"An explosion that reaches nowhere hits nobody.");

	static_assert(
		HellfireExplosionHits > 0.0f,
		"An explosion worth no blows deals nothing, which is the row unbuilt "
		"rather than the row tuned low.");

	static_assert(
		SporeCloudsChancePercentOnDeath > 0.0f
			&& SporeCloudsChancePercentOnDeath < 100.0f,
		"Spore Clouds is a CHANCE on death. At zero it never happens and the row "
		"is unbuilt; at a hundred it happens every time and the row's own word "
		"'chance' describes nothing.");

	static_assert(
		SporeCloudsReachCm > 0.0f,
		"Spores that reach nowhere poison nobody.");

	/**
	 * How many craters one bombardment leaves.
	 *
	 * A JUDGEMENT, DERIVED FROM AN EXISTING BOUND RATHER THAN CHOSEN. The row
	 * says "areas", plural, and gives no count. `InfernalRainMostPatches` is the
	 * most burning ground this game already allows on a floor at once, so a
	 * bombardment that leaves that many never puts more on the floor than a rule
	 * already shipped permits.
	 */
	static constexpr int32 HallowedGroundfallCraters = InfernalRainMostPatches;

	/**
	 * How long a crater burns.
	 *
	 * A JUDGEMENT, DERIVED FROM THE ROW'S OWN CADENCE: half of it. The row says
	 * the artillery comes every thirty seconds, and a crater lasting half that
	 * makes the floor alternate between dangerous and clear, which is what a
	 * bombardment describes.
	 *
	 * NEAREST EXISTING FIGURE, AND WHY IT IS NOT COPIED:
	 * `InfernalRainPatchSeconds` is 10, but that rule drops a patch every five
	 * seconds, so ITS floor is never clear. This one's is, for half of every
	 * cycle. The difference is the point of the row rather than an accident.
	 */
	static constexpr float HallowedGroundfallCraterSeconds =
		HallowedGroundfallSecondsBetween / 2.0f;

	/**
	 * How wide a crater is.
	 *
	 * A JUDGEMENT. The row says "craters" with no size word, where
	 * `War_Artillery_Strike` says "massive" and takes 600. This is
	 * `InfernalRainRadiusCm`, so three craters cover the same ground as the three
	 * patches the game already permits.
	 */
	static constexpr float HallowedGroundfallCraterRadiusCm = InfernalRainRadiusCm;

	/**
	 * What standing in a crater costs per second, as a share of maximum health.
	 *
	 * COPIED AS A CONCLUSION RATHER THAN DERIVED, and that is deliberate. These
	 * ARE burning ground, and `InfernalRainPercentPerSecond` is the intensity
	 * this project has already settled for it. What differs between the two rules
	 * is WHEN the ground burns, not how hot it is.
	 *
	 * THE CONSEQUENCE, SAID RATHER THAN HIDDEN: fifteen seconds at two percent is
	 * thirty percent of maximum health for standing in one crater for its whole
	 * life, against Infernal Rain's twenty. That is a judgement. It is defensible
	 * because this hazard is rare and avoidable where Infernal Rain's is
	 * constant, and `docs/DECISIONS.md` records it beside both figures.
	 */
	static constexpr float HallowedGroundfallPercentPerSecond =
		InfernalRainPercentPerSecond;

	/**
	 * How long the empowerment lasts once it is granted.
	 *
	 * A JUDGEMENT, DERIVED FROM THE BEAT AND NOT FROM TASTE. The rule steps four
	 * times a second, and this is re-applied on every beat a creature is standing
	 * in a crater, so one second is four beats of margin: a creature inside never
	 * flickers out, and one that walks out loses it promptly.
	 *
	 * THE STATUS ROW STATES NO DURATION. `Buff_Commander` in
	 * `game/Data/StatusEffects.csv` carries `DurationSeconds` of zero, so every
	 * caller supplies its own -- `UCataclysmEnemyModifiers` passes eight seconds
	 * for the buff a sacrifice grants. Re-applying on a clock is the Abyssal
	 * Aura's shape, which says why in terms: a second application refreshes the
	 * one already there rather than adding another.
	 */
	static constexpr float HallowedGroundfallEmpowerSeconds = 1.0f;

	/**
	 * How far from the player a crater can fall. The same figure Infernal Rain
	 * uses, and for its reason: ground that only ever appears underfoot is not
	 * ground to walk out of.
	 */
	static constexpr float HallowedGroundfallFallsWithinCm = InfernalRainFallsWithinCm;

	static_assert(
		HallowedGroundfallCraterSeconds < HallowedGroundfallSecondsBetween,
		"A crater now outlasts the gap between bombardments, so the floor would "
		"never be clear and the row's 'every 30 seconds' would describe nothing "
		"the player could feel.");

	static_assert(
		HallowedGroundfallEmpowerSeconds < HallowedGroundfallCraterSeconds,
		"The empowerment now outlasts the crater that grants it, so a creature "
		"would keep it after the ground it was standing on had gone.");

	/**
	 * How far a commander's aura reaches, for Commander's Aura. Issues #1820 and #41.
	 *
	 * THE SUCCUBUS'S OWN FIGURE, 800 cm, AND NOT A SECOND ONE. `Dominion` grants this
	 * same tag to every ally within 8 metres, so a second distance for the same buff
	 * would mean the game empowered creatures at two different ranges with no row asking
	 * it to. Ruled under the project owner's delegation.
	 *
	 * WRITTEN HERE AND CHECKED AGAINST THE SUCCUBUS BY A PYTHON TEST rather than
	 * included from that creature's header. This library holds figures for the tests and
	 * the checks to read and does not include the creature classes; the check is what
	 * stops the two drifting apart.
	 */
	static constexpr float CommandersAuraRadiusCm = 800.0f;

	/**
	 * How long the buff a commander grants lasts, for Commander's Aura.
	 *
	 * RE-APPLIED EVERY BEAT RATHER THAN TRACKED, WHICH IS WHY THIS IS SHORT.
	 * `ApplyTagForDuration` keeps one effect per tag, so a second application refreshes
	 * the first rather than stacking. A creature that stays beside its commander keeps
	 * the buff; one that walks away loses it when this runs out, which is at most this
	 * long and in practice within a beat.
	 *
	 * ONE SECOND, WHICH IS `HallowedGroundfallEmpowerSeconds`. That rule grants this same
	 * tag from this same beat in exactly this shape, so its figure is used rather than a
	 * new one. The beat is a quarter second, so the buff is refreshed four times over
	 * before it could lapse.
	 */
	static constexpr float CommandersAuraGrantSeconds = HallowedGroundfallEmpowerSeconds;

	/**
	 * The lowest rung that commands: Elite, the rung above Common.
	 *
	 * DECLARED AS `RoyalGuardLowestRungThatSummons` AND NOT AS 1, for the reason
	 * `BloodForgedChampionsLowestRung` is: that constant already carries this project's
	 * answer to "which creatures count as Elite", with the reading of
	 * `game/Data/EnemyRarities.csv` that produced it. Rules meaning the same rung should
	 * not be able to drift apart.
	 */
	static constexpr int32 CommandersAuraLowestRung = RoyalGuardLowestRungThatSummons;

	static_assert(
		CommandersAuraRadiusCm > 0.0f && CommandersAuraGrantSeconds > 0.0f
			&& CommandersAuraLowestRung > 0,
		"An aura that reaches nowhere, a buff that lasts no time, or a rung that lets "
		"every Common command is not the row.");

	/**
	 * How many anti-magic zones may stand at once.
	 *
	 * THE ROW STATES NO FIGURE, SO NONE IS INVENTED. Every figure of this rule is the
	 * shared constant it copies, ruled under the project owner's delegation: Judgment
	 * Zones is the one built rule that lays timed ground near the player for a rule of
	 * its own to act on, and this rule has that shape exactly. So its three, its eight
	 * seconds and its twenty are used rather than a second set of the same kind.
	 */
	static constexpr int32 AntiMagicZonesMostZones = JudgmentZonesMostZones;

	/** How long between one anti-magic zone appearing and the next. Judgment Zones' own. */
	static constexpr float AntiMagicZonesSecondsBetweenZones =
		JudgmentZonesSecondsBetweenZones;

	/** How long an anti-magic zone stands. Judgment Zones' own. */
	static constexpr float AntiMagicZonesSeconds = JudgmentZonesSeconds;

	/**
	 * How far an anti-magic zone reaches.
	 *
	 * DECLARED AS `WitheredGroundPatchRadiusCm`, this project's settled answer for a
	 * patch of ground, which Judgment Zones and Spore Clouds declare themselves as too.
	 */
	static constexpr float AntiMagicZonesRadiusCm = WitheredGroundPatchRadiusCm;

	/**
	 * How far from the player a zone may appear.
	 *
	 * DECLARED AS `InfernalRainFallsWithinCm`, the settled answer for where ground laid
	 * near the player falls, shared with Singularity Wells and Judgment Zones.
	 */
	static constexpr float AntiMagicZonesFallsWithinCm = InfernalRainFallsWithinCm;

	/**
	 * What `skill_locked` is set to while the player stands in a zone.
	 *
	 * DECLARED AS `EdictOfSilenceLockValue`, because every reader of that stat asks only
	 * whether it is above zero, and one value meaning "locked" is enough for the game.
	 */
	static constexpr float AntiMagicZonesLockValue = EdictOfSilenceLockValue;

	// NO static_assert COMPARES THESE WITH WHAT THEY COPY, because each is declared AS
	// the other, and `X = Y` beside `X == Y` could never fail. The Python check
	// `test_anti_magic_zones_figures_are_the_shared_constants` reads the declarations
	// instead. This one asks something the declarations do not say.
	static_assert(
		AntiMagicZonesMostZones > 0 && AntiMagicZonesSecondsBetweenZones > 0.0f
			&& AntiMagicZonesSeconds > 0.0f && AntiMagicZonesRadiusCm > 0.0f
			&& AntiMagicZonesFallsWithinCm > AntiMagicZonesRadiusCm
			&& AntiMagicZonesLockValue > 0.0f,
		"No zones, zones that never come or never stand, zones of no size, zones that "
		"cannot be laid clear of the player, or a lock of nothing is not the row.");

	/**
	 * The share of maximum mana below which Desperate Measures turns a cast's
	 * cost into health. STATED BY THE ROW: "When your Mana falls below 10%".
	 * Strictly below, which is the reading `mana_below` takes.
	 */
	static constexpr float DesperateMeasuresManaBelowPercent = 10.0f;

	/**
	 * The share of CURRENT health a cast pays instead of its mana, once below
	 * that. STATED BY THE ROW: "your skills cost 5% of your current Health".
	 */
	static constexpr float DesperateMeasuresHealthPercent = 5.0f;

	static_assert(
		DesperateMeasuresManaBelowPercent > 0.0f
			&& DesperateMeasuresManaBelowPercent < 100.0f
			&& DesperateMeasuresHealthPercent > 0.0f
			&& DesperateMeasuresHealthPercent < 100.0f,
		"A threshold no mana is below or all mana is below, or a health cost of "
		"nothing or of everything, is not the row.");

	/**
	 * The share of its maximum health a creature rises with. STATED BY THE ROW:
	 * "resurrect at half health".
	 */
	static constexpr float DivineResurgenceHealthPercent = 50.0f;

	/**
	 * The share of the creatures the floor placed that must have died for the
	 * revival to come. A RULING UNDER THE OWNER'S DELEGATION, 2026-09-23: half, so it
	 * comes part-way through a clear rather than on a timer that runs regardless of
	 * play. Rounded up, so of five placed, three must fall.
	 */
	static constexpr int32 DivineResurgenceFallenPercent = 50;

	static_assert(
		DivineResurgenceHealthPercent > 0.0f && DivineResurgenceHealthPercent <= 100.0f
			&& DivineResurgenceFallenPercent > 0 && DivineResurgenceFallenPercent <= 100,
		"A creature rising with no health, or a revival that no number of deaths or "
		"none at all brings on, is not the row.");

	/**
	 * The chance a killed creature gets up again. THE ROW SAYS "a chance" AND GIVES NO
	 * FIGURE, so it is declared as `SporeCloudsChancePercentOnDeath`, the ten that
	 * constant's comment derives from the one row stating a chance on a death, rather
	 * than writing ten a third time. Ruled under the owner's delegation, 2026-09-23.
	 */
	static constexpr float DeadRisingChancePercent = SporeCloudsChancePercentOnDeath;

	static_assert(
		DeadRisingChancePercent > 0.0f && DeadRisingChancePercent < 100.0f,
		"A chance of nothing is not the row, and a certainty is not a chance.");

	static_assert(
		HallowedGroundfallCraters > 1,
		"The row says the artillery bombards AREAS, plural. One crater is not a "
		"bombardment.");

	static_assert(
		HallowedGroundfallFallsWithinCm > HallowedGroundfallCraterRadiusCm,
		"A crater can no longer fall anywhere the player is not already standing, "
		"so there would be nothing to walk out of.");

	static_assert(
		ArtilleryStrikeWarningSeconds < ArtilleryStrikeSecondsBetween,
		"A strike now takes longer to land than the gap between strikes, so the "
		"next would be called in before the last had landed. The rule keeps one "
		"circle at a time and would stall.");

	static_assert(
		ArtilleryStrikeWarningSeconds * 400.0f
			>= ArtilleryStrikeRadiusCm * 2.0f,
		"The warning is no longer twice the time it takes to walk out of the "
		"circle at the player's base speed of 400 cm per second. Either the "
		"radius grew or the warning shrank; re-derive the warning, and check it "
		"against the 40% slow Singularity Wells can be applying at the same "
		"time. docs/DECISIONS.md carries the derivation.");

	static_assert(
		ArtilleryStrikeMaxHealthPercent < 100.0f,
		"A strike now takes a player from full health to nothing in one hit, "
		"which is not what a lightest-weight-band row should do.");

	static_assert(
		ArtilleryStrikeLandsWithinCm > ArtilleryStrikeRadiusCm,
		"A strike can no longer be called in anywhere the player is not already "
		"standing, so the circle would always cover them and there would be "
		"nothing to walk out of.");

	static_assert(
		EdictOfSilenceLastsSeconds < EdictOfSilenceEverySeconds,
		"The Edict of Silence now lasts at least as long as the gap between "
		"silences, so the player is never able to use a skill. The row describes "
		"a silence that sweeps and passes, and 'every 90 seconds ... for 15' is "
		"a cycle with a quiet part.");

	static_assert(
		EdictOfSilenceMostLastsSeconds < EdictOfSilenceEverySeconds,
		"The Edict of Silence's cap now reaches the gap between silences, so an "
		"Ascendant deep enough silences every skill for good. The cap exists so "
		"that the strongest silence still has a quiet part.");

	static_assert(
		EdictOfSilenceLastsSeconds <= EdictOfSilenceMostLastsSeconds,
		"The Edict of Silence's cap is now below its own base length, so it "
		"would shorten a silence nothing made stronger.");

	static_assert(
		EdictOfSilenceLockValue > 0.0f,
		"The Edict of Silence's lock value is no longer above zero, so nothing "
		"is locked. Everything that reads the skill-lock stat asks only whether "
		"it is above zero.");

	static_assert(
		EdictOfTemperanceHealingLessPercent <= EdictOfTemperanceMostHealingLessPercent
			&& EdictOfTemperanceMostHealingLessPercent < 100.0f,
		"The Edict of Temperance's cap is below its base share, or withholds all healing. The cap exists so that the "
		"strongest Temperance still lets a tenth of healing through.");

	static_assert(
		EdictOfStillnessSlowPercent <= EdictOfStillnessMostSlowPercent && EdictOfStillnessMostSlowPercent < 100.0f,
		"The Edict of Stillness's cap is below its base slow, or stops the player outright.");

	static_assert(
		EdictOfStillnessSeconds > 0.0f && EdictOfPatienceCooldownLongerPercent > 0.0f,
		"The Edict of Stillness lasts no time, or the Edict of Patience lengthens nothing.");

	static_assert(
		EdictOfAbstinenceManaAlsoAsHealthPercent > 0.0f
			&& EdictOfAbstinenceManaAlsoAsHealthPercent <= EdictOfAbstinenceMostManaAlsoAsHealthPercent,
		"The Edict of Abstinence takes nothing, or its cap is below its base share.");

	static_assert(
		EdictOfHumilityValue > 0.0f,
		"The Edict of Humility's flag is read as above zero; a flag of nought would hold nothing.");

	static constexpr float GraspingTentaclesReachCm = 300.0f;
	static constexpr float GraspingTentaclesAppearWithinCm = 1200.0f;
	static constexpr int32 GraspingTentaclesMostOnAFloor = 5;
	static constexpr float GraspingTentaclesSecondsBetween = 8.0f;
	static constexpr float GraspingTentaclesGrabChancePercentPerBeat = 5.0f;
	static constexpr float GraspingTentaclesGrabSeconds = 1.5f;
	static constexpr float GraspingTentaclesGrabCooldownSeconds = 5.0f;
	static constexpr float GraspingTentaclesGrabMovementLessPercent = 99.0f;
	/** Its arms push out of the floor for so long before it can take hold. The coordinating session's order of 2026-12-24. */
	static constexpr float GraspingTentaclesComeOutSeconds = 0.8f;

	static_assert(
		GraspingTentaclesGrabMovementLessPercent
			<= -UCataclysmStatPipeline::LessMultiplierFloor,
		"A grab now asks for more speed than the stat pipeline will take. It "
		"floors a single Less at -99 and counts the clamp, so a larger figure "
		"would be silently reduced to 99 and this constant would stop saying "
		"what happens.");

	static_assert(
		GraspingTentaclesGrabMovementLessPercent < 100.0f,
		"A grab now stops the character dead rather than restricting their "
		"movement. The row says 'restricting their movement', and a character "
		"that cannot move at all is a stun -- which this rule deliberately is "
		"not, because a grabbed character can still act.");

	static_assert(
		GraspingTentaclesGrabCooldownSeconds > GraspingTentaclesGrabSeconds,
		"One tentacle can now grab again before its last grab has ended, so a "
		"player standing in a reach is held without a break. The cooldown being "
		"longer than the grab is what makes this repeated grabs rather than a "
		"permanent hold, which is the whole reading this rule was built to.");

	static_assert(
		GraspingTentaclesAppearWithinCm > GraspingTentaclesReachCm,
		"A tentacle can no longer appear clear of the player. It must be able "
		"to land outside its own reach, or it grabs the moment it appears and "
		"'careful of getting too close' describes nothing the player chose.");

	static constexpr float WastingSicknessChancePercentPerHit = 10.0f;
	static constexpr float WastingSicknessPercentPerStack = 3.0f;
	static constexpr int32 WastingSicknessMostStacks = 5;

	static_assert(
		WastingSicknessChancePercentPerHit > 0.0f
			&& WastingSicknessChancePercentPerHit < 100.0f,
		"Wasting Sickness no longer inflicts its debuff on a CHANCE. At 100 every "
		"landed blow inflicts a stack, which the row does not ask for -- it says "
		"'Enemies have a chance to inflict' -- and at 0 the row does nothing.");

	static_assert(
		WastingSicknessPercentPerStack
				* static_cast<float>(WastingSicknessMostStacks) < 100.0f,
		"Wasting Sickness at its cap now takes a character's entire maximum "
		"health and mana. The row describes a debuff to fight through and cure "
		"at a boss, not one that removes the character.");

	static constexpr float MortalDecayPercentPerSecondPerFloor = 0.1f;
	static constexpr float MortalDecayMostPercentPerSecond = 1.0f;
	static constexpr float MortalDecaySlowPercent = 50.0f;
	static constexpr float MortalDecaySlowSeconds = 5.0f;

	static_assert(
		MortalDecaySlowPercent > 0.0f && MortalDecaySlowPercent < 100.0f,
		"Mortal Decay's reward for a kill no longer slows the affliction. At 100 "
		"a kill stops it outright, which the row does not ask for -- it says "
		"'temporarily slow the effect' -- and at 0 the row's second sentence "
		"does nothing at all.");

	static_assert(
		MortalDecayMostPercentPerSecond <= SingularityWellsPercentPerSecond,
		"Mortal Decay now costs more per second than standing inside a "
		"Singularity Well. That was the whole argument for its ceiling: every "
		"other per-second cost in this file can be stopped by moving and this "
		"one cannot, so it sits at the bottom of the band. If it should cost "
		"more, say why beside the constant and delete this assertion rather "
		"than loosening it.");

	static_assert(
		MortalDecayPercentPerSecondPerFloor < MortalDecayMostPercentPerSecond,
		"Mortal Decay now reaches its ceiling on the first floor, so the row's "
		"'gradually ... as they progress through the dungeon' describes nothing "
		"a player could observe: every floor would sap at the same rate.");

	/**
	 * The shares of the player's maximum health and maximum mana that Suffering Aura
	 * takes each second. THE ROW SAYS "slow but constant" AND GIVES NO FIGURE.
	 *
	 * THE PROJECT OWNER DECIDED THE INTENT ON 2026-09-23: a drain the player notices,
	 * enough to beat every class's base regeneration. These two figures are the
	 * coordinating session's under that intent. Base regeneration as a share of the
	 * maximum, over every class of game/Data/ClassStats.csv and every level from 1 to
	 * 100, is at most 2.00% a second for health (the Masochist at level 1) and 2.50% for
	 * mana (the Ravager, at every level). So a pool with nothing else refilling it
	 * falls. REGENERATION FROM ATTRIBUTES AND GEAR CAN STILL OUTPACE THEM.
	 */
	static constexpr float SufferingAuraHealthPercentPerSecond = 2.5f;
	static constexpr float SufferingAuraManaPercentPerSecond = 3.0f;

	static_assert(
		SufferingAuraHealthPercentPerSecond > 2.0f && SufferingAuraManaPercentPerSecond > 2.5f,
		"Suffering Aura no longer beats every class's base regeneration, which is what the "
		"project owner asked of it on 2026-09-23. If the class table changed, re-measure "
		"the highest base regeneration share and move these figures, not this check.");

	static_assert(
		SufferingAuraHealthPercentPerSecond < 100.0f && SufferingAuraManaPercentPerSecond < 100.0f,
		"A drain of a whole pool each second is not slow.");

	/**
	 * The share of the creatures the floor placed that the player must slay before the
	 * stairs open. THE ROW SAYS "enough" AND GIVES NO FIGURE. Ruled under the owner's
	 * delegation on 2026-09-23 as half, rounded up -- Divine Resurgence's share, so the
	 * two rules that count a floor's dead count it the same way. Less than all, because
	 * `Celestial_Lightforged_Walls` is the row that forces a full clear.
	 */
	static constexpr int32 BloodGatesSlainPercent = 50;

	/** Infernal Seals' pieces, and so its bearers. STATED BY THE ROW: "all 4 pieces". */
	static constexpr int32 InfernalSealsPieces = 4;

	/** The rung a bearer is raised to when it is below it: Elite. A judgement; see `InfernalSealsKey`. */
	static constexpr int32 InfernalSealsBearerRung = 1;

	/** Sanctioned Passage's channel, in seconds within reach of the gate. STATED BY THE ROW: "a 10s channel". */
	static constexpr float SanctionedPassageChannelSeconds = 10.0f;

	/** Sanctioned Passage: the gate's one choice. */
	static constexpr const TCHAR* SanctionedPassageChannel = TEXT("Channel");

	static_assert(
		BloodGatesSlainPercent > 0 && BloodGatesSlainPercent < 100,
		"Stairs that open with nothing slain are not sealed, and stairs that need every "
		"creature slain are Lightforged Walls rather than this row.");

	/**
	 * How often the dirge crescendos. THE ROW GIVES NO FIGURE. Ruled under the owner's
	 * delegation on 2026-09-23 as the Edict of Silence's period, and declared as that
	 * constant rather than written a second time.
	 */
	static constexpr float DirgeResonanceEverySeconds = EdictOfSilenceEverySeconds;

	/** How long a crescendo's haste lasts. STATED BY THE ROW: "for 10 seconds". */
	static constexpr float DirgeResonanceHasteSeconds = 10.0f;

	/**
	 * What Scarcity's draw adds to the floor's seed, so it is not the stream that lays
	 * the floor out or the one that populates it. The same pattern as
	 * `FCataclysmDungeonFloorRules::ModifierSalt` and `FCataclysmFloorPopulator::
	 * PopulationSalt`; "sca" in ASCII.
	 */
	static constexpr int32 ScarcitySalt = 0x736361;

	/** A roll below this, of 0 to 100, takes the player down. STATED BY THE ROW: 50%. */
	static constexpr float UnstablePortalDescendPercent = 50.0f;

	/**
	 * A roll below this and at or above the last returns the player to the entrance; the
	 * rest raise a mini-boss. STATED BY THE ROW: 25% each.
	 */
	static constexpr float UnstablePortalReturnBelow = 75.0f;

	/**
	 * The mini-boss's rung. DECLARED AS `VolatileEvolutionHighestRung`, the Herald rung that
	 * Epidemic's Plague Lord and Blood-Forged Champions' ceiling already share as the
	 * mini-boss rung. Ruled under the owner's delegation, 2026-09-23.
	 */
	static constexpr int32 UnstablePortalMiniBossRung = VolatileEvolutionHighestRung;

	static_assert(
		UnstablePortalDescendPercent > 0.0f && UnstablePortalDescendPercent < UnstablePortalReturnBelow
			&& UnstablePortalReturnBelow < 100.0f,
		"Each of the row's three outcomes must keep some share of the roll.");

	/**
	 * The share of a killed creature's maximum health, and of its attack damage, that the
	 * void keeps for the final boss. THE ROW SAYS "a portion" AND GIVES NO FIGURE: five was
	 * a judgement, ruled under the owner's delegation on 2026-09-23, and 12.5 since the dungeons
	 * are short (2027-01-01).
	 */
	static constexpr float NothingIsForgottenPortionPercent = 12.5f;

	/**
	 * The most attack damage the void may add to the final boss, as a share of the boss's
	 * own: it hits at most twice as hard. Ruled under the owner's delegation, 2026-09-23.
	 * Its health has no cap.
	 */
	static constexpr float NothingIsForgottenMostDamagePercent = 100.0f;

	static_assert(
		NothingIsForgottenPortionPercent > 0.0f && NothingIsForgottenPortionPercent < 100.0f
			&& NothingIsForgottenMostDamagePercent > 0.0f,
		"A portion of nothing or of everything is not the row, and a cap of nothing feeds "
		"the boss no damage at all.");

	/**
	 * What one stack of the starvation curse takes, and how many of each kind it may hold:
	 * at most half the stat. Ruled under the owner's delegation, 2026-09-23; a play-test
	 * point. The row states no figure.
	 */
	static constexpr float StarvationCursePercentPerStack = 5.0f;
	static constexpr int32 StarvationCurseMostStacks = 10;

	/**
	 * The draw that decides which curse a floor adds: below this, slower movement; from it,
	 * less maximum health. Even odds between the row's two examples.
	 */
	static constexpr float StarvationCurseMovementBelow = 50.0f;

	/** The two curses, as `StarvationCurseKindFor` answers them. */
	static constexpr int32 StarvationCurseSlowsMovement = 0;
	static constexpr int32 StarvationCurseLowersHealth = 1;
	/** What `StarvationCurseKindToAdd` answers when both kinds are at their cap. */
	static constexpr int32 StarvationCurseAddsNothing = -1;

	static_assert(
		StarvationCursePercentPerStack > 0.0f && StarvationCurseMostStacks > 0
			&& StarvationCursePercentPerStack * StarvationCurseMostStacks < 100.0f,
		"A curse of nothing is not the row, and one that can take the whole stat would "
		"stop the player moving or leave them no health at all.");

	/** The draw below which a pickup raises creatures rather than hasting: even odds. */
	static constexpr float TrickOrTreatEnemiesBelow = 50.0f;

	/** How many creatures a trick raises. Ruled under the owner's delegation, 2026-09-23. */
	static constexpr int32 TrickOrTreatEnemies = 2;

	/**
	 * A treat: how much faster the player moves and attacks, and for how long. The figures
	 * Dirge Resonance gives creatures. Ruled under the owner's delegation; a play-test point.
	 */
	static constexpr float TrickOrTreatHastePercent = 20.0f;
	static constexpr float TrickOrTreatHasteSeconds = 10.0f;

	static_assert(
		TrickOrTreatEnemiesBelow > 0.0f && TrickOrTreatEnemiesBelow < 100.0f
			&& TrickOrTreatEnemies > 0 && TrickOrTreatHasteSeconds > 0.0f,
		"A roll that is always one side is not the row's \"or\", and a trick of nothing or a "
		"treat of no length is not a trick or a treat.");

	/** How far a soul reaches: the Blood-Forged radius, so a floor rule means one distance. */
	static constexpr float SoulHarvestRadiusMetres = BloodForgedChampionsRadiusMetres;

	/**
	 * What one soul gives, and how many a creature may hold. Ruled under the owner's
	 * delegation, 2026-09-24; a play-test point.
	 */
	static constexpr float SoulHarvestHealthPercentPerSoul = 10.0f;
	static constexpr float SoulHarvestDamagePercentPerSoul = 10.0f;
	static constexpr float SoulHarvestResistancePerSoul = 5.0f;
	static constexpr int32 SoulHarvestMostSouls = 5;

	static_assert(
		SoulHarvestMostSouls > 0 && SoulHarvestHealthPercentPerSoul > 0.0f
			&& SoulHarvestDamagePercentPerSoul > 0.0f && SoulHarvestResistancePerSoul > 0.0f,
		"A soul that gives nothing, or a cap of none, is not the row.");

	/**
	 * How a released soul floats to its demon. Issue #1671. RULED BY THE WORKER SESSION OF
	 * 2026-11-17 UNDER THE OWNER'S DELEGATION; judgements, and play-test points. No shipped
	 * game read for this states a travel speed for a soul (docs/DECISIONS.md, 2026-11-17).
	 *
	 * - EIGHT METRES A SECOND: faster than any designed creature walks (the Hellhound's 7.5,
	 *   `EnemyArchetypes.csv`), so a soul catches every creature no rule has hastened, and
	 *   slower than the slowest player projectile (the Succubus's Soulfire, 12 m/s), so it reads
	 *   as floating rather than fired. Across the whole 6 metre reach it takes 0.75 seconds.
	 * - IT ARRIVES WITHIN HALF A METRE of the creature's centre: about a designed creature's
	 *   body radius (0.48 m), so it arrives as it touches the body.
	 * - IT FADES AFTER FOUR SECONDS: over five times the longest straight flight.
	 *
	 * `tools/tests/test_dungeon_modifier_rules_are_the_rows.py` holds the speed above every
	 * designed creature's.
	 */
	static constexpr float SoulHarvestSoulSpeedMetresPerSecond = 8.0f;
	static constexpr float SoulHarvestSoulArrivalCm = 50.0f;
	static constexpr float SoulHarvestSoulLifetimeSeconds = 4.0f;

	static_assert(
		SoulHarvestSoulSpeedMetresPerSecond > 0.0f && SoulHarvestSoulArrivalCm > 0.0f
			&& SoulHarvestSoulLifetimeSeconds * SoulHarvestSoulSpeedMetresPerSecond
				> SoulHarvestRadiusMetres,
		"A soul that never moves, never arrives, or fades before it could cross its own reach "
		"is not a soul that floats to the nearest demon.");

	/**
	 * Chaos Touched's kinds, as `ChaosTouchedKindFor` answers them: the four buffs first, then
	 * the four debuffs of the same stats in the same order.
	 */
	static constexpr int32 ChaosTouchedHealthMore = 0;
	static constexpr int32 ChaosTouchedSpeedMore = 1;
	static constexpr int32 ChaosTouchedAttackSpeedMore = 2;
	static constexpr int32 ChaosTouchedResistanceMore = 3;
	static constexpr int32 ChaosTouchedHealthLess = 4;
	static constexpr int32 ChaosTouchedSpeedLess = 5;
	static constexpr int32 ChaosTouchedAttackSpeedLess = 6;
	static constexpr int32 ChaosTouchedResistanceLess = 7;
	static constexpr int32 ChaosTouchedKinds = 8;
	static constexpr int32 ChaosTouchedFirstDebuff = ChaosTouchedHealthLess;
	static constexpr int32 ChaosTouchedAddsNothing = -1;

	/** What one stack takes or gives, and how many of a kind there may be. A play-test point. */
	static constexpr float ChaosTouchedPercentPerStack = 10.0f;
	static constexpr int32 ChaosTouchedMostStacks = 5;

	/** How long into a floor The Reaper arrives. Ruled; a play-test point. */
	static constexpr float TheReaperDelaySeconds = 10.0f;

	/** The rung a Blood Bond takes: Elite. Ruled. */
	static constexpr int32 BloodBondRung = 1;

	/** Plague Convergence's figures. Ruled; every one a play-test value. See the key. */
	static constexpr float PlagueConvergenceBeginsAfterSeconds = 120.0f;
	static constexpr float PlagueConvergenceSecondsBetweenWaves = 10.0f;
	static constexpr int32 PlagueConvergenceCreaturesPerWave = 3;
	static constexpr int32 PlagueConvergenceMostAlive = 30;
	static constexpr float PlagueConvergenceDiseaseBasePercent = 0.5f;
	static constexpr int32 PlagueConvergenceMostStacks = 6;
	static constexpr float PlagueConvergenceSecondsBetweenBurns = 1.0f;

	/** Divine Wrath's figures. Ruled; every one a play-test value. See the key. */
	static constexpr float DivineWrathSecondsBetween = 30.0f;
	static constexpr float DivineWrathBeamSeconds = 10.0f;
	static constexpr float DivineWrathAppearsAwayCm = 1200.0f;
	static constexpr float DivineWrathSpeedCmPerSecond = 300.0f;
	static constexpr float DivineWrathRadiusCm = 300.0f;
	static constexpr float DivineWrathMaxHealthPercent = 20.0f;

	/**
	 * Echoes of the Past's figures. Ruled; every one a play-test value. See the key.
	 *
	 * `EchoesVanishAfterSeconds` and `EchoesMostAwayCm` are the 2026-09-24 figures, kept by R4 of issue #2740.
	 * `EchoesLeastFromArrivalCm` (R1) and `EchoesGiveUpAfterSeconds` (R4) are the coordinating session's of
	 * 2026-11-18. The 2026-09-24 figures for appearing five seconds in, striking a second later and keeping the last
	 * six went with the ruling that the dead stand across the floor from its start, each on its own clock, all of them.
	 */
	static constexpr float EchoesVanishAfterSeconds = 1.0f;
	static constexpr float EchoesMostAwayCm = 600.0f;
	static constexpr float EchoesLeastFromArrivalCm = 1500.0f;
	static constexpr float EchoesGiveUpAfterSeconds = 10.0f;

	static_assert(
		EchoesVanishAfterSeconds > 0.0f && EchoesMostAwayCm > 0.0f && EchoesLeastFromArrivalCm > 0.0f
			&& EchoesGiveUpAfterSeconds > 0.0f,
		"An echo that vanished as it struck, had no reach to move in to, could stand where the player arrives, or "
		"gave up as it noticed is not the ruling.");

	/**
	 * The salt of Echoes of the Past's draw of which of the floor's places each echo stands on (`EchoesPlaces`), mixed
	 * with the floor's seed and the floor number as `PlagueHarbingersChoiceSalt` is: a Horde wave keeps the first
	 * wave's plan, and so its seed, on every wave. Issue #2740. The next number after `PandorasBoxRollSalt`; NO OTHER
	 * SALT IN THE GAME'S SOURCE EQUALS IT (searched 2026-11-18, as 0x5D0A and as 23818).
	 */
	static constexpr int32 EchoesPlacesSalt = 0x5D0A;

	/** Plague Harbingers' figures. Ruled; every one a play-test value. See the key. */
	static constexpr int32 PlagueHarbingersCreaturesEach = 10;
	static constexpr float PlagueHarbingersPatchEveryCm = 200.0f;
	static constexpr float PlagueHarbingersPatchRadiusCm = 150.0f;
	static constexpr int32 PlagueHarbingersMostPatchesEach = 20;

	/** Necrotic Ground's figure, which is Singularity Wells'. */
	static constexpr float PlagueHarbingersMaxHealthPercentPerSecond = SingularityWellsPercentPerSecond;

	/** Commander's Aura's "nearby allies", the one such radius the floor rules have. */
	static constexpr float PlagueHarbingersWeakenRadiusCm = CommandersAuraRadiusCm;

	/** Refreshed every beat, as Hallowed Groundfall's craters refresh theirs. */
	static constexpr float PlagueHarbingersEmpowerSeconds = HallowedGroundfallEmpowerSeconds;

	static_assert(
		PlagueHarbingersCreaturesEach > 0 && PlagueHarbingersPatchRadiusCm > 0.0f
			&& PlagueHarbingersPatchEveryCm > 0.0f && PlagueHarbingersMostPatchesEach > 0
			&& PlagueHarbingersMaxHealthPercentPerSecond > 0.0f,
		"A Harbinger that was never chosen, laid nothing, or laid a trail that did nothing is not the row.");

	/** Wings of the Host's figures. Ruled; every one a play-test value. See the key. */
	static constexpr float WingsOfTheHostSecondsBetween = ArtilleryStrikeSecondsBetween;
	static constexpr float WingsOfTheHostWarningSeconds = ArtilleryStrikeWarningSeconds;
	static constexpr float WingsOfTheHostPassesWithinCm = ArtilleryStrikeLandsWithinCm;
	static constexpr float WingsOfTheHostFeatherEveryCm = 400.0f;
	static constexpr float WingsOfTheHostFeatherRadiusCm = 150.0f;

	/** Below Artillery Strike's 25%: a 150 cm mark is easier to step out of than a 600 cm one. */
	static constexpr float WingsOfTheHostMaxHealthPercent = 15.0f;

	/**
	 * AT MOST 12 ORBS ARE SEEN FALLING PER FLYOVER, onto marks spread evenly along its whole line (falling projectiles
	 * part 3b, the coordinating session's ruling of 2026-12-14). A judgement: a long line has more marks than that, and
	 * each orb carries a glow, which an enemy-side shot is never refused (#2808). Every mark keeps its own circle.
	 */
	static constexpr int32 WingsOfTheHostMostFallingOrbs = 12;

	/** How big each falling orb is drawn: the 40 cm radius every lob's glowing ball is drawn at. A judgement. */
	static constexpr float WingsOfTheHostOrbDrawnRadiusCm = 40.0f;

	static_assert(
		WingsOfTheHostFeatherEveryCm > 2.0f * WingsOfTheHostFeatherRadiusCm,
		"Feathers whose marks overlapped would strike a player standing between them twice.");
	static_assert(
		WingsOfTheHostMaxHealthPercent > 0.0f && WingsOfTheHostMaxHealthPercent < ArtilleryStrikeMaxHealthPercent,
		"A feather is ruled below Artillery Strike's single large circle.");

	/**
	 * The Edict of Vigil's figures. 2026-10-23, G7c. "Standing still for 3 seconds calls a smite on that spot for 10% of
	 * the player's maximum health, with the usual telegraph": 3 seconds, which do not scale; 10% of maximum health, the
	 * most an Ascendant makes it 50%, the coordinating session's cap of 2026-10-22; and "the usual telegraph", ruled
	 * 2026-10-23 to be Wings of the Host's, its mark's radius and its 3 second warning.
	 */
	static constexpr float EdictOfVigilStillSeconds = 3.0f;
	static constexpr float EdictOfVigilMaxHealthPercent = 10.0f;
	static constexpr float EdictOfVigilMostMaxHealthPercent = 50.0f;
	static constexpr float EdictOfVigilWarningSeconds = WingsOfTheHostWarningSeconds;
	static constexpr float EdictOfVigilMarkRadiusCm = WingsOfTheHostFeatherRadiusCm;

	static_assert(
		EdictOfVigilStillSeconds > 0.0f && EdictOfVigilMaxHealthPercent > 0.0f
			&& EdictOfVigilMaxHealthPercent <= EdictOfVigilMostMaxHealthPercent && EdictOfVigilMostMaxHealthPercent < 100.0f,
		"The Edict of Vigil calls its smite at once, smites for nothing, or its cap is below its base or kills outright.");

	/** Eternal Chorus's figures. "Halved" is the row's; the rest are play-test values. See the key. */
	static constexpr int32 EternalChorusSources = 2;
	static constexpr int32 EternalChorusHordeSources = 1;
	static constexpr float EternalChorusApartCm = 2000.0f;
	static constexpr float EternalChorusEarshotCm = 1000.0f;
	static constexpr float EternalChorusCooldownLongerPercent = 50.0f;
	static constexpr float EternalChorusRegenLessPercent = 50.0f;

	/**
	 * Rule of Chaos' two figures of its own. Issues #1820 and #41. Both are labelled judgements by the coordinating
	 * session under the owner's delegation, 2026-10-08, for the owner's play-check. Its third figure, the share of
	 * current health a skill costs, is `DesperateMeasuresHealthPercent`: Desperate Measures' own.
	 *
	 * `RuleOfChaosCooldownLongerPercent`: how much longer every cooldown is under the change to skill behaviour. A flat
	 * addition to `cooldown_lengthening`, whose 100 makes a cooldown twice as long: the existing lever doubled once.
	 *
	 * `RuleOfChaosStairsOpenAfterSeconds`: how long the stairs stay sealed under the change to the victory condition.
	 * Long enough that a fast character waits and must survive, short enough not to stall a slow one. NOT derived
	 * from any measured floor time.
	 */
	static constexpr float RuleOfChaosCooldownLongerPercent = 100.0f;
	static constexpr float RuleOfChaosStairsOpenAfterSeconds = 60.0f;
	static_assert(
		RuleOfChaosCooldownLongerPercent > 0.0f && RuleOfChaosStairsOpenAfterSeconds > 0.0f,
		"Rule of Chaos must lengthen cooldowns by something and seal the stairs for some time, or two of its three "
		"changes do nothing.");

	static_assert(EternalChorusRegenLessPercent == 50.0f, "The row says resource regeneration is halved.");
	static_assert(EternalChorusApartCm >= 2.0f * EternalChorusEarshotCm,
		"Two choruses far enough apart that their earshots do not overlap.");

	/** Necrotic Bloom's figures. "Every 20s" is the row's; the rest are play-test values. See the key. */
	static constexpr int32 NecroticBloomFlowers = 2;
	static constexpr int32 NecroticBloomHordeFlowers = 1;
	static constexpr float NecroticBloomSecondsBetween = 20.0f;
	static constexpr int32 NecroticBloomCreaturesPerWave = GraveTideFirstWaveCreatures;
	static constexpr int32 NecroticBloomMostWaves = GraveTideMostWaves;
	static constexpr float NecroticBloomWaveWithinCm = 600.0f;

	static_assert(NecroticBloomSecondsBetween == 20.0f, "The row says every 20s.");

	/**
	 * Golden Spires' figures, every one a play-test value. See the key. The radius is written here
	 * and checked against `UCataclysmEnemyModifiers::AuraRadiusCm`, the heal's own radius, by an
	 * automation test, for the reason `CommandersAuraRadiusCm` gives: this library does not include
	 * the creature headers.
	 */
	static constexpr int32 GoldenSpiresPerFloor = 2;
	static constexpr int32 GoldenSpiresPerHordeArena = 1;
	static constexpr float GoldenSpiresRadiusCm = 600.0f;
	static constexpr float GoldenSpiresDamageMorePercent = 20.0f;

	/**
	 * Pestilent Empowerment's figures, every one a play-test value. See the key. 10% a beacon is March
	 * of Progress's 10% a floor; the cap is the whole point of `PestilentEmpowermentMostPercent`, since
	 * a fifty-floor dungeon with two beacons a floor would otherwise reach +1000%.
	 */
	static constexpr int32 PestilentEmpowermentBeaconsPerFloor = 2;
	static constexpr int32 PestilentEmpowermentBeaconsPerHordeArena = 1;
	static constexpr float PestilentEmpowermentPercentPerBeacon = 10.0f;
	static constexpr float PestilentEmpowermentMostPercent = 100.0f;

	/**
	 * Portal Unleashing's figures, every one a play-test value. See the key. The count is Golden Spires'; the
	 * radius is Necrotic Bloom's wave radius, which the creatures' cells are chosen by.
	 */
	static constexpr int32 PortalUnleashingPerFloor = 2;
	static constexpr int32 PortalUnleashingPerHordeArena = 1;
	static constexpr float PortalUnleashingRadiusCm = NecroticBloomWaveWithinCm;
	static constexpr float PortalUnleashingSecondsBetween = 10.0f;
	static constexpr int32 PortalUnleashingMostAlivePerPortal = 4;

	/** Mind-Shattering Illusions' figures, every one a play-test value. See the key. */
	static constexpr float IllusionSecondsBetween = 30.0f;
	static constexpr int32 IllusionPhantasms = 2;

	/**
	 * At most this many of the rule's phantasms stand; a due pair is cut to what fits. Ruled by the coordinating
	 * session under the owner's delegation, 2026-09-26, a play-test value: phantasms pay nothing and come without end,
	 * so a player who walks away from them would otherwise meet forty after ten minutes. Portal Unleashing caps its
	 * creatures for the same reason. At five standing, one comes.
	 */
	static constexpr int32 IllusionMostStanding = 6;
	static constexpr float IllusionAppearsAwayCm = 800.0f;
	static constexpr float IllusionSlowLessPercent = 30.0f;
	static constexpr float IllusionSlowSeconds = 2.0f;

	/**
	 * Reality Rifts' figures, every one a play-test value. See the key. A rift's reach is the size of Void Parasite's
	 * light.
	 */
	static constexpr int32 RealityRiftPairs = 2;
	static constexpr float RealityRiftRadiusCm = 150.0f;
	static constexpr float RealityRiftRestSeconds = 20.0f;
	static constexpr float RealityGiftDamageMorePercent = 20.0f;
	static constexpr float RealityGiftSeconds = 20.0f;

	/**
	 * Reality Rifts' hidden chamber, the row's "access hidden areas". Issues #1820 and #41.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-10-08: the hidden area is a chamber of
	 * `RealityChamberSide` by `RealityChamberSide` cells that no walk reaches, and a rift is the only way in; its
	 * reward is one drop roll, as an Elite kill's drop roll, which is `RealityChamberRewardRung`, the rung Soul
	 * Chains' gate pays at; the player leaves by the same rift, and that rift has no rest.
	 *
	 * JUDGEMENTS OF THE WRITING SESSION, every figure a play-test value: one floor in `RealityChamberOneFloorIn`
	 * carrying the row has a chamber, by the floor's seed mixed with `RealityChamberSalt`; the chamber stands off the
	 * plan's grid with `RealityChamberGapCells` empty columns between the plan's last column and its first; and the
	 * reward's roll is made on a stream seeded from the floor's seed mixed with `RealityChamberRewardSalt`.
	 */
	static constexpr int32 RealityChamberSide = 3;
	static constexpr int32 RealityChamberGapCells = 3;
	static constexpr int32 RealityChamberOneFloorIn = 3;
	static constexpr int32 RealityChamberRewardRung = 1;
	static constexpr int32 RealityChamberSalt = 0x52C4;
	static constexpr int32 RealityChamberRewardSalt = 0x52C5;

	/**
	 * The salts of the shared cell picker, one for each rule that places its objects through it
	 * (`ACataclysmDungeonGameMode::FloorSourceCells`). Issue #2342.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-10-12, a labelled judgement: the picker
	 * shuffles its candidates on a stream seeded from the floor's seed mixed with the rule's salt, as
	 * `RealityChamberSalt` is mixed, and there is ONE SALT FOR EACH PLACING RULE, so the order a rule's cells are
	 * drawn in does not depend on which other rules the floor carries. The floor's seed already differs by dungeon
	 * and by floor, so the floor number is not mixed in again.
	 *
	 * NO TWO ARE EQUAL AND NONE EQUALS ANOTHER SALT IN THE GAME'S SOURCE. A new placing rule takes the next number
	 * and a line here; it never borrows another rule's.
	 */
	static constexpr int32 EternalChorusCellsSalt = 0x5CE1;
	static constexpr int32 NecroticBloomCellsSalt = 0x5CE2;
	static constexpr int32 GoldenSpiresCellsSalt = 0x5CE3;
	static constexpr int32 ObsidianSarcophagiCellsSalt = 0x5CE4;
	static constexpr int32 PestilentEmpowermentCellsSalt = 0x5CE5;
	static constexpr int32 PortalUnleashingCellsSalt = 0x5CE6;
	static constexpr int32 RawSewageCellsSalt = 0x5CE7;
	static constexpr int32 WarzoneControlPointsCellsSalt = 0x5CE8;
	static constexpr int32 AngelicWardensCellsSalt = 0x5CE9;
	static constexpr int32 SwarmOfLocustsCellsSalt = 0x5CEA;
	static constexpr int32 AbyssalRiftsCellsSalt = 0x5CEB;
	static constexpr int32 InfectionBloomCellsSalt = 0x5CEC;
	static constexpr int32 QuarantineBreachCellsSalt = 0x5CED;
	static constexpr int32 LuxuryHoardersCellsSalt = 0x5CEE;
	static constexpr int32 RealityRiftsCellsSalt = 0x5CEF;
	static constexpr int32 InfestedVeinsCellsSalt = 0x5CF0;
	static constexpr int32 VoidParasiteCellsSalt = 0x5CF2;
	static constexpr int32 CarrionFeastCellsSalt = 0x5CF3;
	static constexpr int32 BattlefieldRelicsCellsSalt = 0x5CF4;
	static constexpr int32 PandorasBoxCellsSalt = 0x5CF5;
	static constexpr int32 InfernalBeaconsCellsSalt = 0x5CF6;
	static constexpr int32 WarBannerCellsSalt = 0x5CF7;
	static constexpr int32 GrimTotemsCellsSalt = 0x5CF8;

	/**
	 * The salts of the seven draws that decide what a floor holds as it is populated, one for each function that
	 * draws: `PlaceTheRivers` (each river's heading), `PlaceTheQuarantine` (the kind held), `PlaceTheHoards` (each
	 * guard's kind and cell), `PlaceTheRelics` (each relic's kind), `PlaceThePactAltar` (the shuffle the offer is taken
	 * from), `ChooseThePlagueHarbingers` and `ChooseThePlaguebearer` (the creatures chosen). Each is mixed with the
	 * floor's seed as the picker's salts above are, so the same dungeon seed and floor hold the same. Issue #2381,
	 * ruled 2026-10-24 by the coordinating session; until then each drew on FMath's shared generator, and two builds
	 * of one floor differed.
	 *
	 * FROM 0x5D01, so the picker's run above keeps its next number for the next placing rule. NO TWO ARE EQUAL AND
	 * NONE EQUALS ANOTHER SALT IN THE GAME'S SOURCE (searched 2026-10-24, in hexadecimal and in decimal).
	 *
	 * THE LAST THREE ALSO MIX IN THE FLOOR NUMBER, a labelled judgement of the session that wrote them: those three
	 * functions run again for every wave of a Horde arena, whose plan, and so whose seed, is the first wave's on every
	 * wave. A wave is a floor of its own number, so each wave draws its own and the same wave of the same dungeon
	 * draws the same. The other four are placed once an arena and do not need it.
	 */
	static constexpr int32 RawSewageHeadingSalt = 0x5D01;
	static constexpr int32 QuarantineBreachKindSalt = 0x5D02;
	static constexpr int32 LuxuryHoardersGuardsSalt = 0x5D03;
	static constexpr int32 BattlefieldRelicsKindSalt = 0x5D04;
	static constexpr int32 PactOfTemptationOfferSalt = 0x5D05;
	static constexpr int32 PlagueHarbingersChoiceSalt = 0x5D06;
	static constexpr int32 PlaguebearerChoiceSalt = 0x5D07;

	/**
	 * And the eighth, ruled the same day: Illusory Enemies' roll for the creatures a floor is built with, drawn on
	 * `ACataclysmDungeonGameMode::IllusoryEnemiesStream`. Mixed with the floor number too, because a Horde wave is
	 * populated afresh into the first wave's plan. Issue #2381, ruled 2026-10-24.
	 */
	static constexpr int32 IllusoryEnemiesSalt = 0x5D08;

	/**
	 * And the ninth: Pandora's Box's roll, unleash or reward, drawn from the floor's seed mixed with this salt and the
	 * box's placement index, so reloading before a box is opened cannot roll it again. The same draw from 0 to 100 as
	 * before, so the odds are unchanged; `Cataclysm.PandorasBoxRoll` still pins it. Issue #753, Group 3b, ruled
	 * 2026-10-30.
	 */
	static constexpr int32 PandorasBoxRollSalt = 0x5D09;

	/** Whether a floor of this seed that carries Reality Rifts has a hidden chamber. The same seed, the same answer. */
	static bool RealityChamberOnFloor(int32 FloorSeed);

	/** The seed of the stream the hidden chamber's one drop roll is made on, for a floor of this seed. */
	static int32 RealityChamberRewardSeed(int32 FloorSeed);

	/**
	 * The hidden chamber's least cell for a plan this many cells across and down: `RealityChamberGapCells` columns
	 * beyond the plan's last column, and half way down. Every cell of the chamber is off the plan's grid.
	 */
	static FIntPoint RealityChamberOriginFor(int32 PlanWidth, int32 PlanHeight);

	/**
	 * What the hidden chamber adds to the end of the row's panel line: nothing on a floor without one, so that line
	 * is what it was; that a chamber waits; that its reward has been given; or, when the roll and the one extra drop
	 * both landed nothing, that the chamber held nothing. Ruled 2026-10-10: the line must not say "given" then.
	 */
	static FString RealityChamberPanelClause(bool bStands, bool bRewardGiven, bool bAnythingLanded = true);

	/**
	 * Luxury Hoarders' figures, every one a play-test value. See the key. The pile's rung is Legendary's step in
	 * `game/Data/EnemyDrops.csv`, 2; the guards' is the Elite rung Royal Guard summons at.
	 */
	static constexpr int32 LuxuryHoardersPerFloor = 2;
	static constexpr int32 LuxuryHoardersPileRolls = 3;
	static constexpr int32 LuxuryHoardersPileRung = 2;
	static constexpr int32 LuxuryHoardersGuards = 3;
	static constexpr int32 LuxuryHoardersGuardRung = RoyalGuardLowestRungThatSummons;

	/** Insanity Bursts' figures, every one a play-test value. See the key. */
	static constexpr float InsanityBurstsSecondsBetween = 40.0f;
	static constexpr float InsanityBurstsWarningSeconds = 3.0f;
	static constexpr float InsanityBurstsLockSeconds = 5.0f;
	static constexpr float InsanityBurstsStunSeconds = 1.5f;
	static constexpr float InsanityBurstsLockChancePercent = 50.0f;
	static constexpr float InsanityBurstsMadnessSeconds = 3.0f;

	/** The three kinds of burst, as `InsanityBurstsKindFor` answers them. */
	static constexpr int32 InsanityBurstLocks = 0;
	static constexpr int32 InsanityBurstStuns = 1;
	static constexpr int32 InsanityBurstMaddens = 2;

	/** Blood Debt's figures, every one a play-test value. See the key. */
	static constexpr int32 BloodDebtKillsPerFloor = 30;
	static constexpr int32 BloodDebtMostKills = 300;
	static constexpr int32 BloodDebtPercentPerBlessing = 25;
	static constexpr float BloodDebtDamageMorePerBlessing = 5.0f;
	static constexpr float BloodDebtCurseLessPercent = 30.0f;

	/**
	 * Infection Bloom's figures, every one a play-test value. See the key. A patch is Infernal Rain's in size, the
	 * figure this project uses for a thing at a point on the floor, and a later one stands one patch-width from one
	 * already there, so the two touch. Until issue #3026 both were read through Necrotic Ground's patch, which that
	 * issue removed; the figures did not change.
	 */
	static constexpr int32 InfectionBloomsPerFloor = 1;
	static constexpr float InfectionBloomPatchRadiusCm = InfernalRainRadiusCm;
	static constexpr float InfectionBloomSpreadCm = InfectionBloomPatchRadiusCm * 2.0f;
	static constexpr float InfectionBloomSecondsBetweenPatches = 20.0f;
	static constexpr int32 InfectionBloomMostPatches = 8;
	static constexpr float InfectionBloomDamageMorePercent = 20.0f;
	static constexpr float InfectionBloomSecondsBetweenWaves = 45.0f;
	static constexpr int32 InfectionBloomWaveCreatures = 3;
	static constexpr int32 InfectionBloomSurgeCreatures = 4;

	/** The Infested Hoard's figures, every one a play-test value. See the key. */
	static constexpr float InfestedHoardChancePercent = 10.0f;
	static constexpr float InfestedHoardChancePercentPerStack = 5.0f;
	static constexpr float InfestedHoardMostChancePercent = 60.0f;
	static constexpr int32 InfestedHoardMostStacks = 10;
	static constexpr float InfestedHoardPercentPerStack = 0.3f;

	static_assert(InfestedHoardChancePercent + InfestedHoardMostStacks * InfestedHoardChancePercentPerStack
					  >= InfestedHoardMostChancePercent,
		"The chance should reach its cap within the stacks a player can hold, or the cap is not the limit.");

	/**
	 * Abyssal Rifts' figures since the owner's redesign of 2026-11-23, issue #2864. See the key. The three seconds
	 * between hunters are the owner's; every other figure is A JUDGEMENT, `docs/DECISIONS.md` says why each.
	 *
	 * - TWO RIFTS A FLOOR, THREE ON A LARGE ONE: a floor's plan is 32 to 48 cells a side (`FCataclysmFloorGenerator`),
	 *   and a plan of 40 by 40, the middle of that range, or more holds a third, so the hunters a rift sends stay
	 *   about as thick on the ground on a large floor as on a small one. Portal Unleashing places two.
	 * - THE ZONE'S RADIUS is Necrotic Bloom's wave radius, which the hunters' cells are chosen by, as it was.
	 * - SIX HUNTERS OF ITS OWN STANDING AT MOST, the cap on what a rift keeps alive, for the frame and for the
	 *   player: half the twelve the rift of 2026-09-25 sent, so a floor of three rifts holds at most eighteen; reached
	 *   in eighteen seconds by a rift nobody answers. Portal Unleashing keeps four a portal at a third of the pace.
	 * - THE HUNTERS' SIGHT is the Vengeful Wraiths' figure, which covers the largest floor corner to corner, as The
	 *   Reaper's and the Corrupted Stalker's hunts do.
	 * - THE RIFT'S RUNG IS THE BOSS RUNG, the owner's "spawn as Bosses": `ACataclysmEnemyCharacter::
	 *   FirstBossRarityStep`, tied to it by a `static_assert` in `CataclysmDungeonGameMode.cpp`, because this file does
	 *   not include the creature class.
	 * - TWICE A BOSS'S HEALTH: a rift does not move, dodge or strike, so every blow the player aims at it lands; the
	 *   doubling stands in for the time a Boss that fights back takes away, for the owner's "much more health".
	 * - TEN PER CENT A STEP, A STEP EVERY FIFTEEN SECONDS, TEN STEPS: Ravenous Hoard's shape (a share of the creature's
	 *   own figure for each stretch of time, to a cap), stretched for the owner's "slowly", so a rift left standing for
	 *   two and a half minutes sends hunters of twice the health and damage, and never more.
	 * - TEN MAGIC FIND A SUCCESS, the ruling of 2026-09-25, AT MOST A HUNDRED: Infernal Beacons' cap, because two or
	 *   three rifts a floor would otherwise multiply a reward ruled for one; tied by a `static_assert` in
	 *   `CataclysmDungeonModifierEffects.cpp`.
	 */
	static constexpr int32 AbyssalRiftsPerFloor = 2;
	static constexpr int32 AbyssalRiftsPerLargeFloor = 3;
	static constexpr int32 AbyssalRiftsLargeFloorCells = 40 * 40;
	static constexpr float AbyssalRiftsZoneRadiusCm = NecroticBloomWaveWithinCm;
	static constexpr float AbyssalRiftsSecondsBetweenHunters = 3.0f;
	static constexpr int32 AbyssalRiftsMostHuntersPerRift = 6;
	static constexpr float AbyssalRiftsHunterSightMultiplier = VengefulWraithsSightMultiplier;
	static constexpr int32 AbyssalRiftsRiftRung = 4;
	static constexpr float AbyssalRiftsHealthMultiplier = 2.0f;
	static constexpr float AbyssalRiftsSecondsPerStrengthStep = 15.0f;
	static constexpr float AbyssalRiftsStrengthPercentPerStep = 10.0f;
	static constexpr int32 AbyssalRiftsMostStrengthSteps = 10;
	static constexpr float AbyssalRiftsMagicFindPerSuccess = 10.0f;
	static constexpr float AbyssalRiftsMostMagicFind = 100.0f;

	/** The archetype row a rift's health is built from: the average enemy, `game/Data/EnemyArchetypes.csv`. */
	static const TCHAR* AbyssalRiftsHealthArchetypeRow;

	static_assert(AbyssalRiftsPerFloor > 1 && AbyssalRiftsPerLargeFloor >= AbyssalRiftsPerFloor,
		"The owner's redesign puts more than one rift on a floor.");
	static_assert(AbyssalRiftsSecondsBetweenHunters > 0.0f && AbyssalRiftsMostHuntersPerRift > 0
			&& AbyssalRiftsHunterSightMultiplier > 1.0f,
		"A rift that sends nothing, or hunters that see no further than their kind, is not the row.");
	static_assert(AbyssalRiftsHealthMultiplier >= 1.0f,
		"A rift has much more health than a Boss of its floor, never less.");
	static_assert(AbyssalRiftsSecondsPerStrengthStep > 0.0f && AbyssalRiftsStrengthPercentPerStep > 0.0f
			&& AbyssalRiftsMostStrengthSteps > 0,
		"Hunters that never grow stronger, or grow without a cap, are not what was ruled.");
	static_assert(AbyssalRiftsMagicFindPerSuccess > 0.0f && AbyssalRiftsMostMagicFind >= AbyssalRiftsMagicFindPerSuccess,
		"A success that pays nothing, or a cap under one success, is not the row's rewards.");

	/**
	 * Swarm of Locusts' figures, every one a play-test value. See the key. The warning is Artillery Strike's; the
	 * speed is Divine Wrath's, slower than every class.
	 */
	static constexpr float SwarmOfLocustsSecondsBetween = 45.0f;
	static constexpr float SwarmOfLocustsWarningSeconds = ArtilleryStrikeWarningSeconds;
	static constexpr float SwarmOfLocustsRadiusCm = 800.0f;
	static constexpr float SwarmOfLocustsAppearsAwayCm = 2400.0f;
	static constexpr float SwarmOfLocustsSpeedCmPerSecond = DivineWrathSpeedCmPerSecond;
	static constexpr float SwarmOfLocustsTravelsCm = 4800.0f;
	static constexpr float SwarmOfLocustsPercentPerSecond = 3.0f;
	static constexpr int32 SwarmOfLocustsSheltersPerFloor = 2;
	static constexpr int32 SwarmOfLocustsSheltersPerHordeArena = 1;
	static constexpr float SwarmOfLocustsShelterRadiusCm = 300.0f;

	/**
	 * Warzone Control Points' figures, every one a play-test value. See the key. The first wave comes on the first
	 * beat inside a point, so a capture uninterrupted meets three waves. The capture was ruled at 10 s and raised to 30
	 * on 2026-09-26, because at 10 s the player could stand still through a single wave.
	 */
	static constexpr int32 WarzoneControlPointsPerFloor = 2;
	static constexpr float WarzoneControlPointRadiusCm = 400.0f;
	static constexpr float WarzoneCaptureSeconds = 30.0f;
	static constexpr float WarzoneWaveSeconds = 10.0f;
	static constexpr int32 WarzoneCreaturesPerWave = 3;
	static constexpr float WarzoneWaveAwayCm = 800.0f;
	static constexpr float WarzoneDamageMorePercentPerPoint = 10.0f;
	static constexpr float WarzoneResistancePercentPerPoint = 10.0f;

	/** Warzone's allied soldiers a captured point brings, and their rung: Common. Judgements; see the key's comment. */
	static constexpr int32 WarzoneAlliesPerPoint = 2;
	static constexpr int32 WarzoneAllyRung = 0;

	/**
	 * The runtime floor obstacles' figures, Heaven's Quake's and Cryptquake's. Each a judgement ruled 2026-10-02; see
	 * the keys' comments. The rows state no figure. Kept near Infernal Rain's (a patch every 5 s, cap 3) and Singularity
	 * Wells' (8 s, cap 3), with higher caps for the pillars because they last the floor.
	 */
	static constexpr float FloorObstacleNearestCm = 600.0f;
	static constexpr float FloorObstacleFurthestCm = 1200.0f;
	static constexpr float FloorObstacleWarningSeconds = 1.0f;
	static constexpr int32 FloorObstacleTriesABeat = 12;
	static constexpr float HeavensQuakeSecondsBetween = 6.0f;
	static constexpr int32 HeavensQuakeMostPillars = 6;
	static constexpr float CryptquakeSecondsBetween = 10.0f;
	static constexpr int32 CryptquakeMostSections = 3;
	static constexpr int32 CryptquakeSectionSide = 2;
	/**
	 * EIGHT, BY THE OWNER'S OWN KILLING: about sixty a minute, so a section's swarm is eight seconds' work and the three of a
	 * floor hold 24. Three were killed before they were seen to be a swarm.
	 */
	static constexpr int32 CryptquakeCreaturesPerSection = 8;
	static constexpr int32 CryptquakeCreatureRung = 0;
	/** A section is tried this near first: the picture ends about 800 cm to each side and before the player. */
	static constexpr float CryptquakeSeenWithinCm = 900.0f;
	/** How far outside the pit's square a skeleton stands, and the room it needs to each side: its capsule is 48 cm. */
	static constexpr float CryptquakeSwarmBeyondTheRimCm = 75.0f;
	static constexpr float CryptquakeSwarmRoomCm = 50.0f;

	/** The gated shortcuts' figures: Warzone's, Soul Chains' and The Labrynth's. Each ruled 2026-10-04; see the keys. */
	static constexpr int32 WarzoneShortcutNearCells = 8;
	static constexpr int32 SoulChainsGates = 2;
	static constexpr int32 SoulChainsBearersPerGate = 2;
	static constexpr int32 SoulChainsBearerRung = 1;
	static constexpr int32 SoulChainsRewardRung = 1;
	static constexpr int32 LabrynthMostGates = 4;
	static constexpr float LabrynthSecondsBetweenSwaps = 20.0f;

	/** Wild Magic's figures. The chance is the row's; the wait is ruled 2026-10-04. See `WildMagicKey`. */
	static constexpr float WildMagicChancePercent = 5.0f;
	static constexpr float WildMagicSecondsBetweenTriggers = 0.25f;

	/**
	 * Echo Chamber's figures, ruled 2026-10-05; the self hit's since issue #2749 (B3), ruled 2026-11-18: 5% of the
	 * player's maximum health per copy that reaches them, before their defences. It was 10% of the copy's hit on an
	 * enemy until then. The least distance is a use aimed at the player's own position.
	 */
	static constexpr float EchoChamberSelfHitShareOfMaximumHealthPercent = 5.0f;
	static constexpr float EchoChamberLeastAimCm = 100.0f;

	/** The player's sight while a travelling swarm covers them, a play-test value. */
	static constexpr float SwarmOfLocustsSightCm = 400.0f;

	static_assert(
		SwarmOfLocustsSecondsBetween > SwarmOfLocustsWarningSeconds + SwarmOfLocustsTravelsCm / SwarmOfLocustsSpeedCmPerSecond,
		"A swarm must have crossed before the next one is due, or two would stand at once.");
	static_assert(SwarmOfLocustsTravelsCm > SwarmOfLocustsAppearsAwayCm + SwarmOfLocustsRadiusCm,
		"A swarm must travel past the point it aimed at, or it would stop on top of the player.");

	/**
	 * Raw Sewage's figures, every one a play-test value. See the key. 2.5% a second at five stacks is the drain the
	 * owner chose for Suffering Aura (2026-09-23).
	 */
	static constexpr int32 RawSewageRiversPerFloor = 2;
	static constexpr int32 RawSewageRiversPerHordeArena = 1;
	static constexpr float RawSewageSecondsPerStack = 2.0f;
	static constexpr int32 RawSewageMostStacks = 5;
	static constexpr float RawSewagePercentPerStack = 0.5f;

	/**
	 * How far a river keeps from the entrance, so a player does not arrive standing in it. A judgement of this
	 * change: the river's own mark radius and the Imp's reach, 600 cm.
	 */
	static constexpr float RawSewageDryAroundTheEntranceCm = 600.0f;

	/**
	 * Demonic Guide's figures, every one a play-test value. See the key.
	 */
	static constexpr float DemonicGuideChainCm = 1200.0f;
	static constexpr float DemonicGuideWaitsBeyondCm = 1500.0f;
	static constexpr float DemonicGuideDamageTakenMorePercent = 25.0f;

	/**
	 * THE SHARE OF MAXIMUM HEALTH A STRAYED PLAYER LOSES EVERY SECOND, from the first full second beyond the chain, and
	 * none once back within it. The owner ruled the drain on 2026-12-02 and delegated the figure. WHAT THE RESEARCH
	 * SETTLES: shipped games that damage a player for leaving an area start low when straying is expected and brief --
	 * Path of Exile's Delve darkness at 2% of life a second a stack, Fortnite's first storms at 1 a second of 100 health
	 * -- and recovery is instant on the way back. THE FIGURE IS A JUDGEMENT: 2% a second, flat, just below the 2.5% a
	 * second the owner chose for Suffering Aura, which Raw Sewage also reaches at five stacks, so a full-health player
	 * who strays has 50 seconds before the drain alone would kill them, with the increased damage taken on top.
	 * Flat rather than rising, because the guide waits for a player beyond `DemonicGuideWaitsBeyondCm`: a player who
	 * strays is fighting, not lost, and a ramp would punish a long fight rather than the straying.
	 */
	static constexpr float DemonicGuideStrayHealthPercentPerSecond = 2.0f;

	/** The tether's colour, sRGB hex: the telegraph's red family, so it reads as a warning. A judgement. */
	static constexpr const TCHAR* DemonicGuideTetherColourHex = TEXT("E0301E");

	/**
	 * THE STEADY RING AT THE GUIDE'S FEET: its radius and the width of its band, in centimetres. A little wider than
	 * the Imp's body so it shows round it from the camera, and drawn in the footprints' yellow. Judgements.
	 */
	static constexpr float DemonicGuideMarkerRadiusCm = 90.0f;
	static constexpr float DemonicGuideMarkerWidthCm = 14.0f;

	/**
	 * THE GUIDE'S WALK, AS A SHARE OF THE PLAYER'S OWN WALK SPEED, read at every step: 320 cm/s against the player's
	 * default 400. Issue #2790, accepted by the coordinating session on 2026-11-20. Games that walk a companion beside
	 * the player set its speed from the player's (Ghost of Tsushima; the older Assassin's Creed games), which is what
	 * the research settles; THE SHARE IS A JUDGEMENT, below 1 so a player walking with it closes a gap -- 80 cm a
	 * second at the default speed.
	 */
	static constexpr float DemonicGuideWalkShareOfPlayer = 0.8f;

	static_assert(DemonicGuideStrayHealthPercentPerSecond > 0.0f && DemonicGuideStrayHealthPercentPerSecond < 100.0f,
		"A drain of nothing would not be felt, and one of everything would kill in a second.");
	static_assert(DemonicGuideMarkerWidthCm > 0.0f && DemonicGuideMarkerWidthCm < DemonicGuideMarkerRadiusCm,
		"The guide's ring must have a band, and one narrower than its radius, or it is a solid disc.");

	static_assert(DemonicGuideWaitsBeyondCm > DemonicGuideChainCm,
		"A guide that waited before the player was beyond its chain would never let the chain be felt.");

	static_assert(DemonicGuideWalkShareOfPlayer > 0.0f && DemonicGuideWalkShareOfPlayer < 1.0f,
		"A guide that walked at the player's own speed or faster could never be caught up with.");

	/**
	 * THE GUIDE'S FOOTPRINTS: yellow prints on the floor behind it, so a player who has lost sight of it can follow.
	 * Issue #2862, the owner's request of 2026-11-23: "I also think we should show like yellow footsteps or something
	 * pointing to where he's gone." The row states nothing; the yellow is the owner's and EVERY FIGURE BELOW IS A
	 * JUDGEMENT, recorded with its reason in `docs/DECISIONS.md`. Drawn by `ACataclysmGuideFootprints`.
	 *
	 * - ONE PRINT EVERY `DemonicGuideFootprintSpacingCm` WALKED, left and right in turn, each
	 *   `DemonicGuideFootprintSideCm` off the line it walked: 80 cm is one print a beat at the guide's default 320 cm/s.
	 * - EACH PRINT `DemonicGuideFootprintLengthCm` BY `DemonicGuideFootprintWidthCm`, about a third of the player's
	 *   width, which reads from the 8 m camera without standing out like a ground effect.
	 * - `DemonicGuideFootprintColourHex` AT `DemonicGuideFootprintOpacity`, FADING EVENLY TO NOTHING over
	 *   `DemonicGuideFootprintSeconds`, so the newest print is the brightest and the trail shows which way it went. A
	 *   saturated yellow, so it is told from Celestial's pale gold ground and from the red of a telegraph.
	 * - A PRINT AGES ONLY WHILE THE GUIDE IS NOT WAITING. The guide waits exactly when the player has fallen behind,
	 *   which is when the trail is wanted; a trail that faded while it waited would be gone when it was needed.
	 * - AT MOST `DemonicGuideFootprintsAtMost` PRINTS, a fixed pool: the oldest is taken for the next. 40 holds the
	 *   whole lifetime's trail at the guide's default walk; a faster guide's trail is cut short instead of growing.
	 * - A MOVE OF MORE THAN `DemonicGuideFootprintJumpCm` IN ONE BEAT IS NOT A WALK -- a guide put somewhere -- and the
	 *   trail starts again where it stands rather than printing the gap. A guide at 640 cm/s covers 160 cm in a beat.
	 */
	static constexpr float DemonicGuideFootprintSpacingCm = 80.0f;
	static constexpr float DemonicGuideFootprintSideCm = 14.0f;
	static constexpr float DemonicGuideFootprintLengthCm = 32.0f;
	static constexpr float DemonicGuideFootprintWidthCm = 16.0f;
	static constexpr float DemonicGuideFootprintSeconds = 10.0f;
	static constexpr float DemonicGuideFootprintOpacity = 0.9f;
	static constexpr const TCHAR* DemonicGuideFootprintColourHex = TEXT("FFD800");
	static constexpr int32 DemonicGuideFootprintsAtMost = 40;
	static constexpr float DemonicGuideFootprintJumpCm = 600.0f;

	// WITH A CENTIMETRE OF SLACK: the two sides are both 3200 cm, and an exact >= of the float products failed in the
	// packager's build (BuildCookRun, 2026-11-27) although the ordinary editor build passed. Why the two differ is not established.
	static_assert(DemonicGuideFootprintsAtMost * DemonicGuideFootprintSpacingCm + 1.0f
					  >= DemonicGuideFootprintSeconds * 400.0f * DemonicGuideWalkShareOfPlayer,
		"The pool must hold a whole lifetime's trail at the guide's default walk, 0.8 of the player's 400 cm/s.");

	static_assert(DemonicGuideFootprintJumpCm > DemonicGuideFootprintSpacingCm * 2.0f,
		"A jump shorter than two prints would cut a fast guide's walk into separate trails.");

	static_assert(
		RawSewageRiversPerFloor > 0 && RawSewageRiversPerHordeArena > 0 && RawSewageSecondsPerStack > 0.0f
			&& RawSewageMostStacks > 0 && RawSewagePercentPerStack > 0.0f,
		"A river that gave nothing, or a stack that burned nothing, is not the row.");

	static_assert(
		PortalUnleashingPerFloor > 0 && PortalUnleashingPerHordeArena > 0 && PortalUnleashingRadiusCm > 0.0f
			&& PortalUnleashingSecondsBetween > 0.0f && PortalUnleashingMostAlivePerPortal > 0,
		"A portal that sent nothing, or sent without a cap, is not the row as ruled.");

	/**
	 * Infested Veins' figures, every one a play-test value. See the key. The burn is Singularity Wells'
	 * 1% a second, which Necrotic Ground and the Harbingers' trail share; the guardians' rung is the
	 * Elite rung Royal Guard's constant names.
	 */
	static constexpr int32 InfestedVeinsPerFloor = 3;
	static constexpr int32 InfestedVeinsPerHordeArena = 1;
	static constexpr float InfestedVeinsRadiusCm = 600.0f;
	static constexpr float InfestedVeinsPercentPerSecond = SingularityWellsPercentPerSecond;
	static constexpr float InfestedVeinsRegrowSeconds = 60.0f;
	static constexpr int32 InfestedVeinsDestroyedBeforeGuardians = 3;
	static constexpr int32 InfestedVeinsGuardians = 2;
	static constexpr int32 InfestedVeinsGuardianRung = RoyalGuardLowestRungThatSummons;

	/** Carrion Feast's figures, every one a play-test value. See the key. */
	static constexpr float CarrionFeastEatenAfterSeconds = 10.0f;
	static constexpr float CarrionFeastStrongerPercentPerCarcass = 10.0f;
	static constexpr int32 CarrionFeastMostStacks = 10;
	static constexpr int32 CarrionFeastMostFeeders = 8;

	/** Carrion Feast: the carcasses eaten counted after one more, up to the most. */
	static int32 CarrionFeastStacksAfter(int32 Stacks)
	{
		return FMath::Clamp(Stacks + 1, 0, CarrionFeastMostStacks);
	}

	/** Carrion Feast's purification altars, every figure a play-test value. See the key. */
	static constexpr int32 CarrionFeastAltarsPerFloor = 1;
	static constexpr int32 CarrionFeastAltarsPerHordeArena = 1;
	static constexpr float CarrionFeastAltarRadiusCm = 1500.0f;

	/** Carrion Feast: whether a carcass eaten brings a feeder while this many stand. */
	static bool CarrionFeastFeederComes(int32 Standing) { return Standing < CarrionFeastMostFeeders; }

	/** Carrion Feast: what a feeder's damage and health are multiplied by at this many carcasses eaten. */
	static float CarrionFeastMultiplier(int32 Stacks)
	{
		return 1.0f + FMath::Clamp(Stacks, 0, CarrionFeastMostStacks) * CarrionFeastStrongerPercentPerCarcass / 100.0f;
	}

	/** Battlefield Relics' figures, every one a play-test value. See the key. */
	static constexpr int32 BattlefieldRelicsPerFloor = 2;
	static constexpr int32 BattlefieldRelicsPerHordeArena = 1;
	static constexpr float BattlefieldRelicsSeconds = 30.0f;
	static constexpr float BattlefieldRelicsFuryDamageMorePercent = 50.0f;
	static constexpr float BattlefieldRelicsHasteAttackSpeedMorePercent = 30.0f;
	static constexpr float BattlefieldRelicsHasteSpeedMorePercent = 30.0f;
	static constexpr float BattlefieldRelicsBulwarkResistance = 30.0f;
	static constexpr int32 BattlefieldRelicsSpiritCount = 5;
	static constexpr float BattlefieldRelicsSpiritAwayCm = 800.0f;
	static constexpr int32 BattlefieldRelicsSpiritRung = 0;

	/** Pandora's Box's figures, every one a play-test value. See the key. */
	static constexpr int32 PandorasBoxPerFloor = 3;
	static constexpr int32 PandorasBoxPerHordeArena = 1;
	static constexpr float PandorasBoxUnleashBelow = 50.0f;
	static constexpr int32 PandorasBoxRewardRung = 4;
	static constexpr int32 PandorasBoxWaveCount = 3;
	static constexpr int32 PandorasBoxWaveSize = 4;
	static constexpr float PandorasBoxWaveAwayCm = 600.0f;

	/** War Banner's figures, every one a play-test value. See the key. */
	static constexpr int32 WarBannerPerFloor = 1;
	static constexpr int32 WarBannerPerHordeArena = 1;
	static constexpr float WarBannerRadiusCm = 1200.0f;
	static constexpr float WarBannerDamageMorePercent = 20.0f;
	static constexpr float WarBannerResistance = 15.0f;
	static constexpr float WarBannerHeldDamageMorePercent = 40.0f;
	static constexpr float WarBannerHeldResistance = 30.0f;
	static constexpr float WarBannerHoldSeconds = 60.0f;
	static constexpr float WarBannerWaveEverySeconds = 15.0f;
	static constexpr int32 WarBannerWaveSize = 4;
	static constexpr float WarBannerWaveAwayCm = 1500.0f;

	/** Forced Tithes' figures, every one a play-test value. See the key. */
	static constexpr float ForcedTithesHealthPercent = 20.0f;
	static constexpr float ForcedTithesPotionCharges = 10.0f;
	static constexpr int32 ForcedTithesMaterials = 5;
	static constexpr int32 ForcedTithesAngelCount = 8;

	/**
	 * The most of maximum health Forced Tithes' health price takes however strong an Ascendant makes it: half. The
	 * coordinating session's, 2026-10-22, under the owner's delegation; the same cap as the Edict of Vigil's smite.
	 * See `ForcedTithesHealthPercentAt`.
	 */
	static constexpr float ForcedTithesMostHealthPercent = 50.0f;

	static_assert(ForcedTithesHealthPercent <= ForcedTithesMostHealthPercent,
				  "Forced Tithes' health cap is now below its own base price, so it would cut a tithe nothing made "
				  "stronger.");
	static_assert(ForcedTithesMostHealthPercent < 100.0f,
				  "Forced Tithes' health cap now takes all of maximum health, which no player could pay.");
	static constexpr int32 ForcedTithesAngelRung = 0;
	static constexpr float ForcedTithesAngelsAwayCm = 800.0f;

	/** Pact of Temptation's figures, the owner's as drafted. See the key. */
	static constexpr int32 PactsOffered = 3;
	static constexpr float PactWrathDamageMorePercent = 50.0f;
	static constexpr float PactWrathMaxHealthLessPercent = 10.0f;
	static constexpr float PactHasteSpeedMorePercent = 30.0f;
	static constexpr float PactHasteCurseResistance = 10.0f;
	static constexpr float PactBulwarkResistance = 30.0f;
	static constexpr float PactBulwarkSpeedLessPercent = 10.0f;
	static constexpr float PactGreedMagicFind = 50.0f;
	static constexpr float PactGreedCreatureDamagePercent = 10.0f;
	static constexpr float PactBloodDamageMorePercent = 50.0f;
	static constexpr float PactBloodHealingLessPercent = 25.0f;

	/** Blood Price's figures, every one a play-test value. See the key. */
	static constexpr float BloodPriceHealthPercent = 10.0f;
	static constexpr float BloodPricePercentPerStack = 0.25f;
	static constexpr int32 BloodPriceMostStacks = 10;

	/** Infernal Beacons' figures, every one a play-test value. See the key. */
	static constexpr int32 InfernalBeaconsPerFloor = 1;
	static constexpr int32 InfernalBeaconsPerHordeArena = 1;
	static constexpr float InfernalBeaconsDamagePercentPerStack = 10.0f;
	static constexpr float InfernalBeaconsMostDamagePercent = 100.0f;
	static constexpr float InfernalBeaconsMagicFindPerStack = 10.0f;
	static constexpr float InfernalBeaconsMostMagicFind = 100.0f;

	/** Infernal Beacons: what every creature's damage is multiplied by at this many stacks, added and capped. */
	static float InfernalBeaconsDamageMultiplier(int32 Stacks)
	{
		return 1.0f + FMath::Min(FMath::Max(Stacks, 0) * InfernalBeaconsDamagePercentPerStack,
								 InfernalBeaconsMostDamagePercent) / 100.0f;
	}

	/** Infernal Beacons: the magic find the player gains at this many stacks, added and capped. */
	static float InfernalBeaconsMagicFind(int32 Stacks)
	{
		return FMath::Min(FMath::Max(Stacks, 0) * InfernalBeaconsMagicFindPerStack, InfernalBeaconsMostMagicFind);
	}

	/** Pandora's Box: whether a box opened on this roll lets out its waves rather than giving its reward. */
	static bool PandorasBoxUnleashes(float Roll) { return Roll < PandorasBoxUnleashBelow; }

	/** Battlefield Relics' three kinds, in the order a pinned list names them. */
	static constexpr int32 BattlefieldRelicFury = 0;
	static constexpr int32 BattlefieldRelicHaste = 1;
	static constexpr int32 BattlefieldRelicBulwark = 2;
	static constexpr int32 BattlefieldRelicKinds = 3;

	/** A Battlefield Relic kind's name, as its tag and the panel say it: "Fury", "Haste", "the Bulwark". */
	static const TCHAR* BattlefieldRelicKindName(int32 Kind)
	{
		return Kind == BattlefieldRelicHaste ? TEXT("Haste")
			: Kind == BattlefieldRelicBulwark ? TEXT("the Bulwark")
			: TEXT("Fury");
	}

	/** Grim Totems' figures, every one a play-test value. See the key. The Elite rung is Royal Guard's. */
	static constexpr int32 GrimTotemsPerFloor = 2;
	static constexpr int32 GrimTotemsPerHordeArena = 1;
	static constexpr float GrimTotemsRadiusCm = 150.0f;
	static constexpr float GrimTotemsEmbraceDamageMorePercent = 25.0f;
	static constexpr float GrimTotemsEmbraceSeconds = 30.0f;
	static constexpr int32 GrimTotemsEliteCount = 3;
	static constexpr float GrimTotemsEliteAwayCm = 800.0f;
	static constexpr int32 GrimTotemsEliteRung = RoyalGuardLowestRungThatSummons;
	static constexpr float GrimTotemsCleanseRadiusCm = 1500.0f;
	static constexpr float GrimTotemsCleanseDamageLessPercent = 25.0f;

	/** The Plaguebearer's figures. The row states 5% and 10; the rest are play-test values. See the key. */
	static constexpr float PlaguebearerDamagePercentPerStack = 5.0f;
	static constexpr int32 PlaguebearerMostStacks = 10;
	static constexpr float PlaguebearerSecondsBetweenStacks = 3.0f;
	static constexpr float PlaguebearerFleeWithinCm = 1000.0f;
	static constexpr float PlaguebearerFleeSeconds = 2.0f;
	static constexpr int32 PlaguebearerRung = RoyalGuardLowestRungThatSummons;

	/** The Plaguebearer: the stacks after one more is added, up to the most. */
	static int32 PlaguebearerStacksAfter(int32 Stacks) { return FMath::Clamp(Stacks + 1, 0, PlaguebearerMostStacks); }

	/** The Plaguebearer: whether a stack is due this long after the last. */
	static bool PlaguebearerStackIsDue(float SecondsSinceLast)
	{
		return SecondsSinceLast >= PlaguebearerSecondsBetweenStacks - KINDA_SMALL_NUMBER;
	}

	/** The Plaguebearer: what every other creature's damage is multiplied by at this many stacks, added: 1 + 0.05n. */
	static float PlaguebearerMultiplier(int32 Stacks)
	{
		return 1.0f + FMath::Clamp(Stacks, 0, PlaguebearerMostStacks) * PlaguebearerDamagePercentPerStack / 100.0f;
	}

	/** Morale Break's figures, every one a play-test value. See the key. */
	static constexpr float MoraleBreakFleeSeconds = 8.0f;
	static constexpr float MoraleBreakEscapeBeyondCm = 1500.0f;
	static constexpr float MoraleBreakReturnSeconds = 30.0f;
	static constexpr int32 MoraleBreakReinforcementsPerEscapee = 1;
	static constexpr int32 MoraleBreakReinforcementRung = 0;
	static constexpr int32 MoraleBreakLeaderLowestRung = RoyalGuardLowestRungThatSummons;
	static constexpr int32 MoraleBreakFewestInAGroup = 2;

	/** Morale Break: whether a creature at this rung leads a group of this many. */
	static bool MoraleBreakLeads(int32 Rung, int32 InTheGroup)
	{
		return Rung >= MoraleBreakLeaderLowestRung && InTheGroup >= MoraleBreakFewestInAGroup;
	}

	/** Morale Break: whether the flight is over this long after the leader died. */
	static bool MoraleBreakFlightIsOver(float SecondsSinceTheLeaderDied)
	{
		return SecondsSinceTheLeaderDied >= MoraleBreakFleeSeconds - KINDA_SMALL_NUMBER;
	}

	/** Morale Break: whether a panicked creature this far from the player when the flight ends has escaped. */
	static bool MoraleBreakHasEscaped(float CmFromThePlayer) { return CmFromThePlayer > MoraleBreakEscapeBeyondCm; }

	/** Morale Break: whether the escaped come back this long after escaping. */
	static bool MoraleBreakReturnIsDue(float SecondsAway)
	{
		return SecondsAway >= MoraleBreakReturnSeconds - KINDA_SMALL_NUMBER;
	}

	/** Contagious Touch's figures, every one a play-test value. See the key. */
	static constexpr float ContagiousTouchPercentPerStack = 1.0f;
	static constexpr int32 ContagiousTouchMostStacks = 10;
	static constexpr int32 ContagiousTouchStacksPerTouch = 1;

	/** Contagious Touch: how many stacks one more touch adds when the player carries this many in total. */
	static int32 ContagiousTouchStacksAdded(int32 Carried)
	{
		return FMath::Clamp(ContagiousTouchMostStacks - Carried, 0, ContagiousTouchStacksPerTouch);
	}

	/** Contagious Touch: what one hit on a creature of this maximum health costs the player at this many stacks. */
	static float ContagiousTouchRetaliation(float StruckMaxHealth, int32 Stacks)
	{
		return FMath::Max(0.0f, StruckMaxHealth) * FMath::Clamp(Stacks, 0, ContagiousTouchMostStacks)
			* ContagiousTouchPercentPerStack / 100.0f;
	}

	/** Famished Beasts' figures, every one a play-test value: Carrion Feast's 10% and 10. See the key. */
	static constexpr float FamishedBeastsSeekWithinCm = 1000.0f;
	static constexpr float FamishedBeastsEatWithinCm = 50.0f;
	static constexpr float FamishedBeastsStrongerPercentPerDrop = CarrionFeastStrongerPercentPerCarcass;
	static constexpr int32 FamishedBeastsMostStacks = CarrionFeastMostStacks;

	/** Famished Beasts: what a creature's damage and maximum health are multiplied by after eating this many drops. */
	static float FamishedBeastsMultiplier(int32 DropsEaten)
	{
		return 1.0f + FMath::Clamp(DropsEaten, 0, FamishedBeastsMostStacks) * FamishedBeastsStrongerPercentPerDrop / 100.0f;
	}

	/** Famished Beasts: whether a creature eats this drop. Every drop but The Infested Hoard's. */
	static bool FamishedBeastsEats(const class ACataclysmDroppedItem* Drop);

	/** Famished Beasts: the nearest drop a creature eats within this many centimetres of `From`, measured flat. */
	static class ACataclysmDroppedItem* FamishedBeastsNearestDrop(const UWorld* World, const FVector& From, float WithinCm);

	/**
	 * Void Parasite's figures, every one a play-test value. See the key. The chance is Demon Prince's
	 * ten per cent; five stacks of six take 30%, the bottom of the enchantment "You deal 20%-35% less
	 * damage".
	 */
	static constexpr float VoidParasiteChancePercent = 10.0f;
	static constexpr float VoidParasiteAttachCm = 150.0f;
	static constexpr float VoidParasitePercentPerStack = 6.0f;
	static constexpr int32 VoidParasiteMostStacks = 5;
	static constexpr int32 VoidParasiteLightZonesPerFloor = 1;
	static constexpr float VoidParasiteLightRadiusCm = 300.0f;

	static_assert(
		VoidParasiteChancePercent > 0.0f && VoidParasiteChancePercent < 100.0f && VoidParasiteAttachCm > 0.0f
			&& VoidParasitePercentPerStack > 0.0f && VoidParasiteMostStacks > 0
			&& VoidParasitePercentPerStack * VoidParasiteMostStacks < 100.0f
			&& VoidParasiteLightZonesPerFloor > 0 && VoidParasiteLightRadiusCm > 0.0f,
		"A voidling that never came, took nothing or took everything, or no light to clear it, is not the row.");

	static_assert(
		InfestedVeinsPerFloor > 0 && InfestedVeinsPerHordeArena > 0 && InfestedVeinsRadiusCm > 0.0f
			&& InfestedVeinsPercentPerSecond > 0.0f && InfestedVeinsRegrowSeconds > 0.0f
			&& InfestedVeinsDestroyedBeforeGuardians > 1 && InfestedVeinsGuardians > 0,
		"A vein that hurt nothing or never grew back, or guardians on the first vein, is not the row.");

	/**
	 * Quarantine Breach's figures, every one a play-test value. See the key. The patch is Infernal Rain's in size
	 * (read through Necrotic Ground's patch until issue #3026 removed it; the figure did not change) and burns what
	 * Infested Veins' toxic ground burns.
	 */
	static constexpr int32 QuarantineBreachPerFloor = 1;
	static constexpr int32 QuarantineBreachHeld = 5;
	static constexpr int32 QuarantineBreachRung = 2;
	static constexpr float QuarantineBreachPatchRadiusCm = InfernalRainRadiusCm;
	static constexpr float QuarantineBreachPatchPercentPerSecond = InfestedVeinsPercentPerSecond;

	/**
	 * Trial of Endurance's figures. The two multipliers are the row's "doubled"; the time is a play-test
	 * value nobody has measured, which is why every floor's clear time is logged whether or not the row is
	 * on. See the key.
	 */
	static constexpr float TrialOfEnduranceSeconds = 300.0f;
	static constexpr float TrialOfEnduranceDamageMultiplier = 2.0f;
	static constexpr float TrialOfEnduranceResistanceMultiplier = 2.0f;

	/** Fog of War's sight, a play-test value. See the key. */
	static constexpr float FogOfWarSightCm = 1000.0f;

	/** The Blackest Shadow's figures: the light, a play-test value the row does not state, and the buff, as it does. */
	static constexpr float BlackestShadowLightCm = 600.0f;
	static constexpr float InvisibleStalkerDamageMorePercent = 100.0f;
	static constexpr float InvisibleStalkerAttackSpeedMorePercent = 50.0f;

	/** Shadowy Enemies' figure, as the row states it: the least evasion an enemy has. See the key. */
	static constexpr float ShadowyEnemiesEvasionPercent = 25.0f;

	/**
	 * How many light zones a Void dungeon's floor has of its own, for the voidlings its groups bring, and one more at the
	 * stairs where a boss stands. A FLOOR WITH VOID PARASITE KEEPS ITS ONE, because its words are that they are rare. The
	 * coordinating session's ruling of 2026-12-21 (step 5b of the Void plan); a play-test value.
	 */
	static constexpr int32 VoidFloorLightZonesPerFloor = 3;

	static_assert(VoidFloorLightZonesPerFloor > VoidParasiteLightZonesPerFloor,
		"Void Parasite calls its light rare, and a Void floor without it has no more.");

	static_assert(TrialOfEnduranceDamageMultiplier == 2.0f && TrialOfEnduranceResistanceMultiplier == 2.0f,
		"The row says doubled damage and resistances.");
	static_assert(TrialOfEnduranceSeconds > 0.0f, "A trial that has run out before it starts is not the row.");

	/**
	 * Obsidian Sarcophagi's figures, every one a play-test value. See the key. The count, the radius and the
	 * damage are Golden Spires'; the lord's rung is Demon Prince's.
	 */
	static constexpr int32 ObsidianSarcophagiPerFloor = GoldenSpiresPerFloor;
	static constexpr int32 ObsidianSarcophagiPerHordeArena = GoldenSpiresPerHordeArena;
	static constexpr float ObsidianSarcophagiRadiusCm = GoldenSpiresRadiusCm;
	static constexpr float ObsidianSarcophagiDamageMorePercent = GoldenSpiresDamageMorePercent;
	static constexpr float ObsidianSarcophagiResistancePoints = 15.0f;
	static constexpr int32 ObsidianSarcophagiDeathsForTheLord = 8;
	static constexpr int32 ObsidianSarcophagiLordRung = DemonPrinceRung;

	/** How far from a coffin a death counts toward its lord: about 20 m, the owner's ruling of 2026-11-28 (#2996). */
	static constexpr float ObsidianSarcophagiDeathCountRadiusCm = 2000.0f;

	/** The floor's creatures placed around each coffin, at Common: enough for its lord. Issue #2996, a judgement. */
	static constexpr int32 ObsidianSarcophagiGuardsPerCoffin = ObsidianSarcophagiDeathsForTheLord;
	static constexpr int32 ObsidianSarcophagiGuardRung = 0;

	static_assert(ObsidianSarcophagiDeathCountRadiusCm > ObsidianSarcophagiRadiusCm,
				  "The owner widened the reach a death counts in, beyond the zone the coffin grants in.");

	static_assert(
		ObsidianSarcophagiPerFloor > 0 && ObsidianSarcophagiPerHordeArena > 0 && ObsidianSarcophagiRadiusCm > 0.0f
			&& ObsidianSarcophagiDamageMorePercent > 0.0f && ObsidianSarcophagiResistancePoints > 0.0f
			&& ObsidianSarcophagiDeathsForTheLord > 1,
		"A coffin that granted nothing, or a lord on the first death, is not the row.");

	static_assert(
		PestilentEmpowermentBeaconsPerFloor > 0 && PestilentEmpowermentBeaconsPerHordeArena > 0
			&& PestilentEmpowermentPercentPerBeacon > 0.0f
			&& PestilentEmpowermentMostPercent >= PestilentEmpowermentPercentPerBeacon,
		"A beacon that added nothing, or a cap below one beacon, is not the row.");

	static_assert(
		GoldenSpiresPerFloor > 0 && GoldenSpiresPerHordeArena > 0 && GoldenSpiresRadiusCm > 0.0f
			&& GoldenSpiresDamageMorePercent > 0.0f,
		"A spire never placed, or one that strengthened nothing, is not the row.");
	static_assert(
		NecroticBloomFlowers > 0 && NecroticBloomHordeFlowers > 0 && NecroticBloomCreaturesPerWave > 0
			&& NecroticBloomMostWaves > 0 && NecroticBloomWaveWithinCm > 0.0f,
		"A flower never placed, or one that sent nothing, is not the row.");

	static_assert(
		DivineWrathSecondsBetween > DivineWrathBeamSeconds && DivineWrathBeamSeconds > 0.0f
			&& DivineWrathAppearsAwayCm > DivineWrathRadiusCm && DivineWrathSpeedCmPerSecond > 0.0f,
		"One beam at a time needs each to fade before the next, and a beam that appeared on the "
		"player or never moved is not the row.");

	static_assert(
		PlagueConvergenceBeginsAfterSeconds > 0.0f && PlagueConvergenceSecondsBetweenWaves > 0.0f
			&& PlagueConvergenceCreaturesPerWave > 0
			&& PlagueConvergenceMostAlive >= PlagueConvergenceCreaturesPerWave
			&& PlagueConvergenceMostStacks > 0,
		"A convergence that begins at once, never sends a wave, or has no room for one is not "
		"the row.");

	/**
	 * Angelic Wardens' figures. See the key. Each is a judged number for the owner's play-check, ruled by the
	 * coordinating session under the owner's delegation, 2026-10-08, with its reason:
	 * - THREE STATUES A FLOOR: the count of a Void floor's light zones, which the same picker places; the row's
	 *   danger is 10, the lowest band.
	 * - WOKEN FROM 5 METRES: a cell is 4 metres, so a statue against the wall of a hall two or more cells wide can be
	 *   passed along the far wall.
	 * - A SKILL WAKES FROM 12 METRES, three cells: a fight beside a statue wakes it and a fight in the next room does
	 *   not.
	 * - THE ELITE RUNG, step 1 of `game/Data/EnemyRarities.csv`.
	 */
	static constexpr int32 AngelicWardensStatuesPerFloor = 3;
	static constexpr float AngelicWardensWakeWithinCm = 500.0f;
	static constexpr float AngelicWardensSkillWakesWithinCm = 1200.0f;
	static constexpr int32 AngelicWardensRung = 1;

	/**
	 * What a woken warden notices the player from, times its own sight: the Vengeful Wraiths' figure, which covers
	 * the largest floor corner to corner, as `TheReaperSightMultiplier` is. It is the row's "relentlessly hunt them
	 * for the rest of the floor". A NEW CONSTANT FOR THIS ROW, as ruled, so the row's hunt can be tuned without
	 * moving the Reaper's or the wraiths'.
	 */
	static constexpr float AngelicWardensSightMultiplier = VengefulWraithsSightMultiplier;

	static_assert(
		AngelicWardensStatuesPerFloor > 0 && AngelicWardensWakeWithinCm > 0.0f
			&& AngelicWardensSkillWakesWithinCm > AngelicWardensWakeWithinCm,
		"A floor with no statue, a statue nothing wakes, or a skill that reaches no further than walking up to it is "
		"not the row.");

	/**
	 * Those in the Dark's figures, layer 1 of 2. Issues #1820 and #41. Each a judged number for the owner's
	 * play-check.
	 * - ONE CHASM FOR EVERY 60 WALKABLE CELLS, rounded down, ruled by the coordinating session on 2026-12-30, when a
	 *   chasm began to pull: at one for every 25, as it was since 2026-10-08, a third and more of a floor's ground lay
	 *   inside a pull.
	 * - NONE WITHIN 20 METRES OF THE ENTRANCE, ruled; measured flat from the middle of the entrance's cell to the
	 *   middle of the chasm's. A cell is 4 metres, so 20 metres is five cells in a straight line.
	 * - NONE WITHIN 12 METRES OF THE STAIRS, which is further than it pulls, and NO TWO WITHIN 20 METRES of each other,
	 *   so no place is within two pulls. Both ruled 2026-12-30.
	 * - THE MARK'S RADIUS IS 2 METRES, half a cell, AND THE SAME 2 METRES IS WHERE A PLAYER FALLS, ruled
	 *   2026-10-09: the drawn ring touches the four sides of the chasm's cell and reaches into no neighbour, and
	 *   the cell's four corners, which lie outside the ring, are safe ground. The reading not taken is 2.83
	 *   metres, half the cell's diagonal, which reaches 83 centimetres into each neighbouring cell.
	 */
	static constexpr int32 ThoseInTheDarkWalkableCellsPerChasm = 60;
	static constexpr float ThoseInTheDarkClearOfTheEntranceCm = 2000.0f;
	static constexpr float ThoseInTheDarkClearOfTheStairsCm = 1200.0f;
	static constexpr float ThoseInTheDarkApartCm = 2000.0f;
	static constexpr float ThoseInTheDarkMarkRadiusCm = 200.0f;

	/**
	 * A CHASM'S PULL, the owner's of 2026-12-26 (quoted at `ThoseInTheDarkKey`). WITHIN 8 METRES of a chasm's middle,
	 * flat, the player is drawn towards it. AT THE DEATH BOSS'S 3.5 METRES A SECOND WHERE IT BEGINS
	 * (`FCataclysmDeathBossAttacks::ReapingPullCmPerSecond`, which a test holds this to), GROWING EVENLY TO 6 METRES A
	 * SECOND AT THE HOLE'S EDGE (`ThoseInTheDarkPullCmPerSecondAt`), the coordinating session's ruling of 2026-12-30:
	 * at 3.5 everywhere, as it was first built, everybody walked out, only slowly. A character walks 4 metres a second,
	 * so whoever is nearer than 6.8 metres needs a movement skill to get out, and with 30% more speed nearer than 3.9.
	 * EVERY FRAME and not on the beat, by the one step every steady pull makes (`UCataclysmSkillEffects::DrawSteadily`):
	 * a wall holds the player, an immunity to crowd control stops it and resistance shortens it. THE PLAYER ONLY, as
	 * only the player falls. NOT THROUGH A WALL (`ThoseInTheDarkAWallIsBetween`): a chasm in the next room pulls nobody.
	 * NOT WHILE A MOVEMENT SKILL CARRIES THE PLAYER, and again the moment it ends. NOT ONCE THE FLOOR'S ONE FALL IS
	 * TAKEN, when a chasm takes nobody.
	 */
	static constexpr float ThoseInTheDarkPullWithinCm = 800.0f;
	static constexpr float ThoseInTheDarkPullCmPerSecond = 350.0f;
	static constexpr float ThoseInTheDarkPullAtTheHoleCmPerSecond = 600.0f;

	static_assert(
		ThoseInTheDarkWalkableCellsPerChasm > 1 && ThoseInTheDarkClearOfTheEntranceCm > 0.0f
			&& ThoseInTheDarkMarkRadiusCm > 0.0f && ThoseInTheDarkPullWithinCm > ThoseInTheDarkMarkRadiusCm
			&& ThoseInTheDarkPullCmPerSecond > 0.0f && ThoseInTheDarkPullAtTheHoleCmPerSecond >= ThoseInTheDarkPullCmPerSecond
			&& ThoseInTheDarkClearOfTheStairsCm > ThoseInTheDarkPullWithinCm
			&& ThoseInTheDarkApartCm >= 2.0f * ThoseInTheDarkPullWithinCm,
		"A chasm on every walkable cell, a chasm where the player arrives, a chasm with no mark, one that pulls "
		"nobody who is not already falling, one that pulls at the stairs, or a place within two pulls is not the row.");

	/** Mixed with the floor's seed for the stream the chasms are drawn on, as the gated shortcuts' salt is. */
	static constexpr int32 ThoseInTheDarkSalt = 0x7D4B;

	/** The placement's rules in the order they are asked. `ThoseInTheDarkChasmCellsOn` applies the first so many. */
	static constexpr int32 ThoseInTheDarkRuleEntranceAndStairs = 1;
	static constexpr int32 ThoseInTheDarkRuleHeldAndBarriers = 2;
	static constexpr int32 ThoseInTheDarkRuleApart = 3;
	static constexpr int32 ThoseInTheDarkRuleCrossable = 4;

	/** What the chasms' placement reads of a floor besides its plan. A bare plan has none of it. */
	struct FThoseInTheDarkGround
	{
		/** The cells the floor still has a use for. */
		TSet<FIntPoint> Held;
		/** Every section boundary's cells, closed or open. */
		TSet<FIntPoint> OnABarrier;
		/** The cells of every section barrier still closed, which are Solid in the plan. */
		TArray<FIntPoint> ClosedBarriers;
		/** Whether every way round the things that are as wide as they look stays open on this plan. Unset: yes. */
		TFunction<bool(const FCataclysmFloorPlan& Shut)> EveryWayRoundThingsStaysOpen;
	};

	/** The walkable cells among a chasm's own and the eight round it: what must be gone round to stay out of its reach. */
	static TArray<FIntPoint> ThoseInTheDarkBlockOf(const FCataclysmFloorPlan& Plan, FIntPoint Chasm);

	/**
	 * The chasm cells the seeded draw gives this plan with the first `RulesApplied` rules applied (see `ThoseInTheDarkKey`).
	 * Every walkable cell of the plan as it stands, row by row, shuffled on a stream made from the plan's seed and
	 * `ThoseInTheDarkSalt`; then taken in that order until one for every `ThoseInTheDarkWalkableCellsPerChasm` walkable
	 * cells is chosen or the cells run out. `OutWalkable` is how many walkable cells there were. `OutRefusedByRule`, when
	 * given, is set to four counts, one a rule in their order: the cells the draw came to and skipped for that rule.
	 * BY THE PLAN ALONE, so that many floors can be counted without building one.
	 */
	static TArray<FIntPoint> ThoseInTheDarkChasmCellsOn(const FCataclysmFloorPlan& Plan, const FThoseInTheDarkGround& Ground,
														int32 RulesApplied, int32& OutWalkable,
														TArray<int32>* OutRefusedByRule = nullptr);

	/** How fast a chasm pulls somebody this far, flat, from its middle: nought beyond `ThoseInTheDarkPullWithinCm`. */
	static float ThoseInTheDarkPullCmPerSecondAt(float CmFromTheMiddle);

	/**
	 * Whether rock lies on the straight line between two places of a plan, each in cells and fractions of one (a cell's
	 * middle is its own two numbers). Asked every eighth of a cell, 50 cm. Rock is what is Solid in the plan: a wall, and
	 * on a floor that is played a closed section barrier and a standing statue as well.
	 */
	static bool ThoseInTheDarkAWallIsBetween(const FCataclysmFloorPlan& Plan, FVector2D From, FVector2D To);

	/**
	 * Those in the Dark, layer 2 of 2: the dark floor a fall leads to. Issues #1820 and #41. The row and the owner's
	 * two quotations are at `ThoseInTheDarkKey`.
	 *
	 * RULED BY THE COORDINATING SESSION UNDER THE OWNER'S DELEGATION, 2026-10-08 AND 2026-10-09, each a labelled
	 * judgement resting on the owner's words. Every figure is a judged number for the owner's play-check:
	 * - ONE FLAG ON THE GAME MODE, "on the dark floor", with the floor fallen from kept beside it. Only a fall sets
	 *   it. It is cleared when the dark floor's stairs are taken and when the dungeon is left.
	 * - A FALL GOES TO THE DARK FLOOR, WHICH CARRIES THE NUMBER OF THE FLOOR ITS STAIRS LEAD TO: the floor fallen
	 *   from plus `ThoseInTheDarkFloorsDeeper` (two since 2027-01-01, ten until then), or the dungeon's final floor when that is nearer
	 *   (`ThoseInTheDarkDestinationFloor`). So every rule that scales by depth reads on the dark floor what it will
	 *   read on arrival. No walk time is charged for the fall, for the floors passed over or for arriving, and
	 *   neither is counted as a descent.
	 * - THE DARK FLOOR IS ITS OWN FLOOR, not a copy of the floor its number names: its seed is the dungeon's mixed
	 *   with `FCataclysmDungeonFloorRules::DarkFloorSalt`.
	 * - THE DUNGEON'S MODIFIERS APPLY ON IT: its rows are drawn for it as for any floor and every per-floor rule
	 *   runs on it. It has no chasm.
	 * - IT IS NOT THE LAST FLOOR AND HAS NO GATEKEEPER, even when its number is the final floor's. Its stairs lead
	 *   to the floor of its number and do not clear the dungeon.
	 * - ITS STAIRS ARE SEALED UNTIL EVERY CREATURE THE FLOOR PLACED IS SLAIN, counted as Lightforged Walls counts
	 *   them (`ACataclysmDungeonGameMode::IsOneOfTheFloorsOwnStanding`): a creature a rule raised does not hold
	 *   them. The dungeon's own sealing rows hold as well.
	 * - EVERY ENEMY THERE IS A HERALD, the owner after playing it, 2026-12-26: "every enemy in there should be a
	 *   Herald and we should increase the loot drops by a significant amount." Each enemy placed there, by the floor
	 *   or by a rule that adds one while it is played (`ACataclysmDungeonGameMode::SpawnPlacedCreature`), stands at
	 *   `ThoseInTheDarkHeraldRung`, the ceiling every floor rule that raises a rung holds to, and one built above it,
	 *   a boss, keeps its rung (`ThoseInTheDarkRungOnTheDarkFloor`). Not one on the player's side: a guide, an ally.
	 *   Until 2026-12-30 each of the floor's own was raised by one rung and what a rule added stayed as it was.
	 * - TWICE THE LOOT: what a creature killed on the dark floor drops is `ThoseInTheDarkLootMore` times as many, as
	 *   a city's Treasurer multiplies it. A JUDGEMENT OF 2026-12-30, the owner's word being "significant": a floor of
	 *   Heralds alone gives about what the ten floors it then passed over would have (a Herald's gear is 1.0 a kill, a
	 *   Common's 0.08, `game/Data/EnemyDrops.csv`), and the row promises "great rewards". Twice is what the Cow Level
	 *   gives over its own table. Gold and experience are not changed.
	 * - DARK: on the dark floor the player sees `ThoseInTheDarkSightCm`, Fog of War's distance, through the vision
	 *   system. Creatures beyond it are hidden and the camera is darkened. No creature is made stronger by it. AND
	 *   SINCE 2026-12-30 THE FLOOR LIES IN THICK, DEEP PURPLE FOG beyond that distance (`ACataclysmDarkFog`), the
	 *   owner: "it seems like you can see the entire floor until enemies just start appearing out of nowhere. I'm
	 *   thinking it should be like really thick, deeeep purple fog."
	 */
	static constexpr int32 ThoseInTheDarkFloorsDeeper = 2;
	static constexpr int32 ThoseInTheDarkHeraldRung = VolatileEvolutionHighestRung;
	static constexpr float ThoseInTheDarkLootMore = 2.0f;
	static constexpr float ThoseInTheDarkSightCm = FogOfWarSightCm;

	static_assert(
		ThoseInTheDarkFloorsDeeper > 0 && ThoseInTheDarkLootMore > 1.0f && ThoseInTheDarkSightCm > 0.0f,
		"A fall that leads no deeper, a dark floor that pays no more, or one with unlimited sight is not the ruling.");

	/**
	 * The number of the floor a fall from `FellFromFloor` leads to: `ThoseInTheDarkFloorsDeeper` deeper, or
	 * `FinalFloor` when that is nearer. `FinalFloor` is nought when no dungeon with a bottom is bound, and then
	 * the answer is `ThoseInTheDarkFloorsDeeper` deeper. Never shallower than the floor fallen from.
	 */
	static int32 ThoseInTheDarkDestinationFloor(int32 FellFromFloor, int32 FinalFloor);

	/** The rung a creature drawn at `DrawnRung` stands at on the dark floor. See the figures above. */
	static int32 ThoseInTheDarkRungOnTheDarkFloor(int32 DrawnRung);

	/** The Reaper's rung: Common, the rung that adds nothing to its body (a Wraith since 2026-11-26). Ruled. */
	static constexpr int32 TheReaperRung = 0;

	/**
	 * What The Reaper notices the player from, times its own sight: the Vengeful Wraiths'
	 * figure, which covers the largest floor corner to corner, so it hunts the player
	 * wherever they stand. A JUDGEMENT under the owner's delegation, reading "stalks".
	 */
	static constexpr float TheReaperSightMultiplier = VengefulWraithsSightMultiplier;

	/** Grave Tide's creatures notice from anywhere on the floor, the Reaper's figure, so they come for the player. #2990. */
	static constexpr float GraveTideSightMultiplier = TheReaperSightMultiplier;

	/** What the Corrupted Stalker notices the player from, times its own sight: The Reaper's figure, for "hunts you". */
	static constexpr float CorruptedStalkerSightMultiplier = VengefulWraithsSightMultiplier;

	/** Seconds into the first floor it hunts before it arrives. The coordinating session's, 2026-10-25. */
	static constexpr float CorruptedStalkerFirstFloorSeconds = 60.0f;

	/** Seconds after the player arrives on each later floor before it follows. The coordinating session's, 2026-10-25. */
	static constexpr float CorruptedStalkerFollowSeconds = 30.0f;

	/**
	 * The Fervour it is raised with, on every floor it hunts: its Ultimate's cost, so it can cast it once in an
	 * encounter. The project owner's answer of 2026-10-26, "Start with enough Fervour". It keeps them on its way to the
	 * player because `UCataclysmFervour::DecayStep` skips a creature holding a player build.
	 */
	static constexpr float CorruptedStalkerStartingFervour = 50.0f;

	/**
	 * Mixed into the dungeon's seed for which entry it raises, and into the floor's seed for its affixes' rolls. The
	 * letters "stlk". Which entry was drawn on the floor's seed until issue #2580; see `RaiseTheCorruptedStalker`.
	 */
	static constexpr int32 CorruptedStalkerSalt = 0x73746C6B;

	// THE CORRUPTED STALKER'S BRAIN, layer 2. The coordinating session's numbers, 2026-10-25, under the owner's
	// delegation; the order its choice pass asks in is aura, support, movement, ultimate, heavy, special, and its
	// weapon's basic attack when none of those is chosen. Issue #1308.

	// ITS AURA HAS NO MANA SHARE OF ITS OWN SINCE 2026-11-27: the 30% below which it was turned off and not turned on was
	// removed with the drain, ruled by the coordinating session ("Its aura reserves like the player's").

	/** It uses its movement skill when the player is farther than this. 15 m. */
	static constexpr float CorruptedStalkerMovementBeyondCm = 1500.0f;

	/** It uses its support skill below this share of its maximum health. */
	static constexpr float CorruptedStalkerSupportBelowHealthShare = 0.50f;

	/** It drinks a health potion below this share of its maximum health, under the player's potion rules. */
	static constexpr float CorruptedStalkerPotionBelowHealthShare = 0.40f;

	/** At least this long between two of its skill uses, its basic attack included. */
	static constexpr float CorruptedStalkerSecondsBetweenSkillUses = 0.75f;

	/**
	 * The chance each piece it wore drops when it dies: one in three, so six of its eighteen on average against a Boss's
	 * mean of five. The coordinating session's, 2026-10-25, under the owner's "All 18 pieces should have a chance to
	 * drop. Not guaranteed that everything will."
	 */
	static constexpr float CorruptedStalkerPieceDropChance = 1.0f / 3.0f;

	static_assert(CorruptedStalkerFirstFloorSeconds > CorruptedStalkerFollowSeconds
					  && CorruptedStalkerFollowSeconds > 0.0f,
				  "The Corrupted Stalker arrives later on its first floor than it follows on the next, and never with "
				  "the player.");

	static_assert(
		TheReaperDelaySeconds > 0.0f && TheReaperRung == 0,
		"The Reaper arriving with the player gives no warning, and a rung above Common "
		"was not ruled.");

	static_assert(
		ChaosTouchedPercentPerStack * ChaosTouchedMostStacks < 100.0f
			&& ChaosTouchedFirstDebuff * 2 == ChaosTouchedKinds,
		"A debuff that could take a whole stat would stop the player, and the kinds must be "
		"four buffs then the same four as debuffs.");

	static_assert(
		DirgeResonanceHasteSeconds > 0.0f
			&& DirgeResonanceHasteSeconds < DirgeResonanceEverySeconds,
		"A haste of no length is not the row, and one as long as the gap between "
		"crescendos never ends.");

	/**
	 * How much of what this row says has been built.
	 *
	 * NOT BUILT FOR EVERY KEY THIS FILE DOES NOT NAME, a key that is not a row
	 * included, because saying "built" of something that does nothing is the
	 * mistake the floor panel exists to stop a player making.
	 */
	static ECataclysmModifierBuilt BuiltStateOf(FName RowKey);

	/**
	 * Every row key that has a rule anywhere in the game, built or partly built.
	 *
	 * UNSTABLE DIMENSIONS IS HERE AND ITS RULE IS NOT IN THIS FILE. It lives in
	 * `FCataclysmDungeonFloorRules::ModifiersFor`, because it changes a floor's
	 * modifier list rather than the player, and it is only partly built: it draws
	 * another dungeon modifier where its row asks for "a new, random modifier to
	 * all enemies". Listing it here is what lets the panel say so.
	 */
	static TArray<FName> KeysWithARule();

	/**
	 * The share of a maximum a per-floor rule has taken by this floor.
	 *
	 * FLOOR 1 ALREADY COUNTS. "Each floor ... reduced by 1%" names every floor,
	 * the first included, so floor N carries N times the per-floor share. A
	 * judgement, recorded with the others.
	 *
	 * A HORDE DUNGEON TAKES IT PER WAVE, because a Horde dungeon's floors are its
	 * waves: floor 12 of one is its twelfth wave. The project owner chose that on
	 * 2026-09-11, answering question 4 of the modifier plan; the coordinating
	 * session relayed it.
	 *
	 * @param PercentPerFloor what one floor takes, in percent
	 * @param MostPercent     the most it takes, however deep
	 * @param FloorNumber     counted from 1. Zero or below takes nothing
	 */
	static float ShareTakenOnFloor(float PercentPerFloor, float MostPercent,
								   int32 FloorNumber);

	/**
	 * How many stacks of Forced March's damage a character has. Issue #41.
	 *
	 * NONE UNTIL THE ROW'S THREE SECONDS HAVE PASSED, then one a second, capped.
	 * Moving clears them, which needs no call of its own: the wait asked about is
	 * the seconds since the character last moved, and moving puts that back to
	 * nothing.
	 *
	 * @param SecondsStoodStill seconds since the character last moved. A negative
	 *        wait is "no character to read" and takes nothing, the same answer the
	 *        movement conditions give
	 */
	static int32 ForcedMarchStacksAfter(float SecondsStoodStill);

	/**
	 * Whether Infernal Rain should drop a patch now, and what it should deal.
	 *
	 * TWO PLAIN FUNCTIONS RATHER THAN ARITHMETIC INSIDE THE BEAT, which is the
	 * shape every rule in this file already takes: the decision can then be
	 * tested by passing numbers in, with no world, no floor and no player.
	 *
	 * @param SecondsSinceLastPatch  how long since one last fell
	 * @param PatchesAlive           how many of this modifier's patches are still
	 *                               burning
	 * @return whether one falls on this beat
	 */
	static bool InfernalRainPatchIsDue(float SecondsSinceLastPatch,
									   int32 PatchesAlive);

	/**
	 * What one second in an Infernal Rain patch costs a character.
	 *
	 * A SHARE OF THE CHARACTER'S OWN MAXIMUM HEALTH, so the figure means the same
	 * thing at every level. The patch actor sweeps once a second -- its own
	 * `TickSeconds` is 1 -- so this is both the per-second share and the
	 * per-sweep damage, with no conversion to get wrong.
	 *
	 * @param MaximumHealth  the character's maximum health
	 * @return the damage one sweep deals, or zero for a maximum of nothing
	 */
	static float InfernalRainDamagePerSecond(float MaximumHealth);

	/**
	 * Whether a floor carrying Singularity Wells should place another one now.
	 *
	 * THE CAP IS ASKED BEFORE THE CLOCK, so a floor already carrying its limit
	 * does no arithmetic and, more to the point, does not swallow the clock: the
	 * caller keeps counting, so the beat a well is destroyed on places the next
	 * one at once rather than waiting a further eight seconds.
	 *
	 * AT OR PAST THE CADENCE, NOT PAST IT. The beat is a quarter of a second, so
	 * insisting on strictly past would put every well one beat later than the
	 * figure says for no reason anybody could observe.
	 *
	 * @param SecondsSinceLastWell  how long since one was last placed
	 * @param WellsAlive            how many are on the floor now
	 */
	static bool SingularityWellIsDue(float SecondsSinceLastWell, int32 WellsAlive);

	/**
	 * What one second inside a Singularity Well costs a character.
	 *
	 * A SHARE OF THE CHARACTER'S OWN MAXIMUM HEALTH, so the figure means the same
	 * thing at every level, which is what every dungeon modifier here does. The
	 * well sweeps once a second -- `ACataclysmGroundZone::TickSeconds` is 1 -- so
	 * this is both the per-second share and the per-sweep damage.
	 *
	 * NOT A SHARE OF AN ORDINARY HIT, which is the other burning-ground rule in
	 * this project. A creature prices its patch from `WeaponDamageOf` its own
	 * ability system; a floor hazard carries no attribute sets at all, because
	 * the damage calculation reads the defender's attributes and not the
	 * source's, so there is no hit to take a share of.
	 *
	 * @param MaximumHealth  the character's maximum health
	 * @return the damage one sweep deals, or zero for a maximum of nothing
	 */
	static float SingularityWellDamagePerSecond(float MaximumHealth);

	/**
	 * What that many stacks cost a second, as a share of maximum health.
	 * Issue #41.
	 */
	static float ForcedMarchSharePerSecond(int32 Stacks);

	/**
	 * How much of every resistance The Nihil's Embrace has taken, in percent.
	 * Issue #41.
	 *
	 * WHOLE POINTS, COUNTED DOWN, because a resistance is shown to the player as a
	 * whole number and a rule that moves a number they are watching should move it
	 * in steps they can see.
	 *
	 * @param MetresWalked how far the character has walked since the last cleanse.
	 *        Nothing or less takes nothing
	 */
	static float NihilsEmbraceResistanceLost(float MetresWalked);

	/**
	 * How many stacks of Embrace of Death a player has. Issue #41, slice 5.
	 *
	 * NONE FOR THE FIRST TEN SECONDS OF A FLOOR, then one every ten, capped. A
	 * player who takes the stairs promptly never carries one, which is the row's
	 * "stacks reset when entering a new floor" read as a reward for moving on
	 * rather than only as a mercy.
	 *
	 * THE STAIRS CLEAR THEM WITHOUT A CALL OF THEIR OWN, the way moving clears
	 * Forced March: the figure asked about is the time spent on THIS floor, and a
	 * new floor puts that back to nothing.
	 *
	 * @param SecondsOnFloor seconds the player has spent on this floor. Nothing
	 *        or less carries no stacks
	 */
	static int32 DeathsEmbraceStacksAfter(float SecondsOnFloor);

	/**
	 * What that many stacks take off each amount of healing, in percentage
	 * points. Issue #41, slice 5.
	 */
	static float DeathsEmbraceHealingLessPercent(int32 Stacks);

	/**
	 * How fast Mortal Decay saps a player on this floor, as a share of their
	 * maximum health per second. Issues #1786 and #41.
	 *
	 * THE FLOOR NUMBER AND NOT THE WALK. See `MortalDecayKey` for the standing
	 * rule that settles which of the two "as they progress through the dungeon"
	 * means.
	 *
	 * FLOOR 1 ALREADY COUNTS, because this shares `ShareTakenOnFloor` with the
	 * two per-floor rules rather than repeating their arithmetic, and that
	 * function is where the judgement lives.
	 *
	 * THE CAP IS TAKEN FIRST AND THE KILL SLOW SECOND. The other order would let
	 * the cap swallow the slow on any floor deep enough for the uncapped rate to
	 * exceed twice the ceiling, so from floor 20 down reaping would change
	 * nothing -- which is where the row most needs it to.
	 *
	 * @param FloorNumber     counted from 1. Zero or below saps nothing
	 * @param bSlowedByAKill  whether a kill's window is still running
	 * @return the share of maximum health lost each second, in percent
	 */
	static float MortalDecayPercentPerSecond(int32 FloorNumber,
											 bool bSlowedByAKill);

	/**
	 * What that many stacks of Wasting Sickness take off each of the player's two
	 * maximums, in percent. Issues #1786 and #41.
	 *
	 * ONE FIGURE FOR BOTH MAXIMUMS, because the row states one: "reduces your max
	 * HP and max mana". `StatModifiersFor` turns it into two Less multipliers.
	 *
	 * CLAMPED HERE AS WELL AS WHERE STACKS ARE COUNTED, because this is public
	 * and a caller holding a count from somewhere else must not be able to ask
	 * for more than the cap. Death's Embrace's pair makes the same argument.
	 */
	static float WastingSicknessMaximumsLessPercent(int32 Stacks);

	/**
	 * How many stacks of Wasting Sickness a player carries after a blow lands,
	 * given what they carried and whether the chance came up.
	 *
	 * A PURE FUNCTION OF THE TWO, so the rule can be checked by passing numbers
	 * in and the caller keeps the random draw. That is what lets a test assert
	 * the cap and the refusal without making a roll come up.
	 *
	 * @param Stacks    what the player carried before the blow. Below nothing
	 *                  counts as nothing
	 * @param bInflicts whether this blow's chance came up
	 */
	static int32 WastingSicknessStacksAfterHit(int32 Stacks, bool bInflicts);

	/**
	 * Whether a floor carrying Grasping Tentacles should put another one down.
	 * Issues #1786 and #41.
	 *
	 * THE CAP IS ASKED BEFORE THE CLOCK, the shape `SingularityWellIsDue` uses
	 * and for its reason: a floor already carrying its limit does no arithmetic
	 * and does not swallow the clock, so the beat one is destroyed on places the
	 * next at once.
	 *
	 * @param SecondsSinceLast  how long since one was last placed
	 * @param Alive             how many are on the floor now
	 */
	static bool GraspingTentacleIsDue(float SecondsSinceLast, int32 Alive);

	/**
	 * Whether the Edict of Silence should begin now. Issues #1786 and #41.
	 *
	 * NO CAP TO ASK ABOUT, unlike the two hazard rules whose "is due" functions
	 * check one first: a silence is a state rather than an actor, so there is
	 * nothing to count.
	 *
	 * AT OR PAST THE CADENCE, NOT PAST IT, for the reason every other cadence
	 * here gives: the beat is a quarter of a second, so insisting on strictly
	 * past would put every silence one beat later than the row says for no reason
	 * anybody could observe.
	 *
	 * @param SecondsSinceLast  how long since the last silence BEGAN. A negative
	 *        wait is "no clock to read" and brings nothing
	 */
	static bool EdictOfSilenceIsDue(float SecondsSinceLast);

	/**
	 * How long a silence lasts at `Strength` times its base: the base length
	 * times it, and never past `EdictOfSilenceMostLastsSeconds`. Since
	 * 2026-10-22.
	 *
	 * THE ONE NUMBER THE EDICT OF SILENCE SCALES. The design: "An Edict's
	 * numbers are the ones its base effect states (Edict of Silence: how long
	 * the silence lasts)". The cadence of 90 seconds does not scale. Strength 1
	 * is the base, which every dungeon but an Ascendant gives; see
	 * `ACataclysmDungeonGameMode::EdictStrengthHere`. A strength below nought
	 * is read as nought.
	 */
	static float EdictOfSilenceLastsSecondsAt(float Strength);

	/**
	 * The share of healing the Edict of Temperance withholds at `Strength` times its base: 50 times it, never past
	 * `EdictOfTemperanceMostHealingLessPercent`. A strength below nought is read as nought. 2026-10-22, G7b.
	 */
	static float EdictOfTemperanceHealingLessPercentAt(float Strength);

	/**
	 * How much longer every cooldown is under the Edict of Patience at `Strength` times its base: 50 times it, with
	 * no cap. A strength below nought is read as nought. 2026-10-22, G7b.
	 */
	static float EdictOfPatienceCooldownLongerPercentAt(float Strength);

	/**
	 * How much the Edict of Stillness slows the player at `Strength` times its base, this long after their last
	 * movement skill: 40 times the strength, never past `EdictOfStillnessMostSlowPercent`, while fewer than
	 * `EdictOfStillnessSeconds` have passed, and nothing after. 2026-10-22, G7b.
	 *
	 * @param SecondsSinceMovementSkill  `UCataclysmAbilitySystemComponent::SecondsSinceMovementSkillUsed`; negative is
	 *        "never used one" and slows nothing
	 */
	static float EdictOfStillnessSlowPercentAt(float Strength, float SecondsSinceMovementSkill);

	/**
	 * The share of the mana a cast takes that the Edict of Abstinence also takes from health, at `Strength` times its
	 * base: 25 times it, never past `EdictOfAbstinenceMostManaAlsoAsHealthPercent`. A strength below nought is read as
	 * nought. 2026-10-23, G7c.
	 */
	static float EdictOfAbstinenceManaAlsoAsHealthPercentAt(float Strength);

	/**
	 * The share of maximum health the Edict of Vigil's smite deals at `Strength` times its base: 10 times it, never past
	 * `EdictOfVigilMostMaxHealthPercent`. A strength below nought is read as nought. 2026-10-23, G7c.
	 */
	static float EdictOfVigilSmitePercentAt(float Strength);

	/**
	 * Whether a player standing still this long calls the Edict of Vigil's smite: `EdictOfVigilStillSeconds` or more,
	 * which do not scale. Negative is "never sampled" and calls nothing. 2026-10-23, G7c.
	 */
	static bool EdictOfVigilIsDue(float SecondsStill);

	/** Whether the Edict of Vigil's smite has counted down its warning and lands. 2026-10-23, G7c. */
	static bool EdictOfVigilHasLanded(float WarningSoFar);

	/**
	 * What the skill-lock stat is worth while a silence is running, or nothing
	 * while it is not. Issues #1786 and #41.
	 *
	 * A FUNCTION OF WHETHER IT IS RUNNING AND NOTHING ELSE. Every silence is the
	 * same: the row describes one that prevents all skill usage, not one that
	 * prevents more of it at depth or after a while.
	 */
	static float SkillsLockedWhile(bool bSilenced);

	/**
	 * Whether to call in a strike this beat.
	 *
	 * ONE CIRCLE AT A TIME, ASKED BEFORE THE CLOCK, which is the shape
	 * `GraspingTentacleIsDue` uses and for the same reason: while one is in the
	 * air no arithmetic is done and the caller keeps counting, so the beat it
	 * lands on can place the next without waiting a further cadence.
	 *
	 * @param SecondsSinceLast  how long since the last circle was placed
	 * @param bOneInTheAir      whether a circle is on the ground now
	 */
	static bool ArtilleryStrikeIsDue(float SecondsSinceLast, bool bOneInTheAir);

	/** Whether the circle placed this long ago has been landed on yet. */
	static bool ArtilleryStrikeHasLanded(float SecondsSinceItAppeared);

	/**
	 * What one strike takes off something with this much maximum health.
	 *
	 * A SHARE AND NOT A FIGURE, for the reason `InfernalRainDamagePerSecond`
	 * gives where it does the same: a hazard the floor applies has no weapon and
	 * no level, so a flat number would be trivial at one depth and lethal at
	 * another.
	 *
	 * ANSWERS ZERO FOR A TARGET WHOSE MAXIMUM HEALTH IS UNKNOWN, so a caller
	 * that cannot read one does nothing rather than applying a damage of zero
	 * that still counts as a hit.
	 */
	static float ArtilleryStrikeDamage(float MaximumHealth);

	/** Whether a bombardment is due this beat. */
	static bool HallowedGroundfallIsDue(float SecondsSinceLast);

	/**
	 * What a crater takes per second from something with this much maximum
	 * health.
	 *
	 * A SHARE AND NOT A FIGURE, for the reason `InfernalRainDamagePerSecond`
	 * gives where it does the same: ground the floor lays has no weapon and no
	 * level, so a flat number would be trivial at one depth and lethal at
	 * another. ANSWERS ZERO FOR AN UNKNOWN MAXIMUM, so a caller that cannot read
	 * one lays no crater rather than one that burns for nothing.
	 */
	static float HallowedGroundfallBurnPerSecond(float MaximumHealth);

	/**
	 * Whether a death releases spores, given the roll it drew.
	 *
	 * BELOW AND NOT AT OR BELOW: a roll is drawn from 0 up to 100, so "below 10"
	 * is one chance in ten and "at or below" would be a hair more. Every other
	 * chance comparison in the built rules makes the same one --
	 * `ACataclysmDungeonGameMode::NoteHitForWastingSickness` writes
	 * `DungeonGameModeWastingSicknessRoll() < WastingSicknessChancePercentPerHit`,
	 * and `HellfireExplodes` below compares the same way.
	 *
	 * THIS SAID "The one other chance comparison" UNTIL `Demonic_Hellfire` MADE IT
	 * THREE. Corrected by the change that stopped it being true rather than left
	 * to be found.
	 */
	static bool SporeCloudsRelease(float Roll);

	/** Whether spores released this far from a target reach it. */
	static bool SporeCloudsReach(float DistanceCm);

	/**
	 * Whether a death explodes, given the roll it drew.
	 *
	 * BELOW AND NOT AT OR BELOW, for the reason `SporeCloudsRelease` above gives.
	 */
	static bool HellfireExplodes(float Roll);

	/**
	 * What the explosion deals, given the dying creature's own attack damage.
	 *
	 * ANSWERS ZERO FOR A CREATURE THAT DEALS NOTHING, rather than a negative or a
	 * tiny positive. `UCataclysmSkillEffects::ApplyDirectDamage` refuses an amount
	 * at or below zero anyway; answering zero here says so where it can be read.
	 */
	static float HellfireDamage(float CreatureAttackDamage);

	/**
	 * The brand count after a blow, given what it was and whether the blow
	 * branded.
	 *
	 * IT RETURNS TO ZERO ON THE STACK THAT ERUPTS rather than sitting at the
	 * threshold. "At 20 stacks, you erupt" describes something that happens once
	 * per twenty; left at twenty, every later blow would erupt again.
	 *
	 * THE SHAPE `WastingSicknessStacksAfterHit` ALREADY HAS -- a pure function of
	 * the old count and one boolean -- so the arithmetic can be tested without a
	 * world, which is what makes the boundary at twenty checkable at all.
	 */
	static int32 BrandStacksAfterHit(int32 Stacks, bool bBrands);

	/** Whether a count that has just been raised is the one that erupts. */
	static bool BrandErupts(int32 StacksBeforeThisBlow);

	/**
	 * What the nova deals, given the player's maximum health.
	 *
	 * ANSWERS ZERO FOR A PLAYER WHOSE MAXIMUM HEALTH IS UNKNOWN, which is the
	 * guard `ArtilleryStrikeDamage` above makes and for the same reason: a blow
	 * that deals nothing still announces itself and would read in a log as a nova
	 * that landed for nothing.
	 */
	static float BrandNovaDamage(float MaximumHealth);

	/**
	 * The delivery every blow a floor rule or a floor hazard sends starts from. Issue #3048.
	 *
	 * A FLOOR RULE'S BLOW CARRIES ONLY WHAT ITS ROW STATES, AND NOTHING OF THE CHARACTER IT IS DEALT IN THE NAME OF. A
	 * judgement of the coordinating session, 2026-12-03, extending the four flags it ruled for the Brand of the
	 * Aggressor nova on 2026-12-02 (issue #3017), which are the four `UCataclysmSkillEffects::ExplodeForOverkill` sets.
	 * So all eight exclusions are set: no critical strike, no retaliation answering it, no leech, no weapon sub-type,
	 * no penetration, no ailment chance of the dealer's, no target distance and no target state.
	 *
	 * WHICH OF THEM ACT TODAY. Most rule blows are dealt by `ACataclysmFloorHazardSource`, which has no attribute set,
	 * so it has nothing to crit, leech or penetrate with; for those the retaliation flag is the one that acts, because
	 * retaliation is paid to whoever caused the blow. A blow dealt in the player's name (the Brand nova, Echo Chamber's
	 * hit on its caster) or a creature's (the Holy Repercussions burst) is where the others act. Every rule blow goes
	 * through `UCataclysmSkillEffects::ApplyDirectDamage`, which fills no ailment chance and reads no target distance or
	 * state, so those three guard against a later change rather than act today.
	 *
	 * THE CALLER SETS WHAT ITS OWN ROW STATES: `bIsArea`, `bIsDamageOverTime` and `DamageType`. Nothing here removes a
	 * stated ailment: a rule that lays one (Blood Price's bleed) lays it as its own blow, not through the dealer's chance.
	 */
	static FCataclysmHitDelivery ARulesBlow();

	/**
	 * Whether a mushroom just created is the kind that helps.
	 *
	 * BELOW AND NOT AT OR BELOW, the same comparison `SporeCloudsRelease` and
	 * `HellfireExplodes` make, so a roll of exactly the chance falls on the
	 * other side and a pinned 0 always helps.
	 *
	 * IT DECIDES THE KIND AND NEVER WHETHER THERE IS A MUSHROOM. Every creature
	 * death leaves one; see `FungalOvergrowthBoostChancePercent`.
	 */
	static bool FungalOvergrowthBoosts(float Roll);

	/** Whether a creature just placed on the floor is an illusion. */
	static bool IllusoryEnemiesIsAnIllusion(float Roll);

	/** Whether a blow the player just landed is answered with a burst. */
	static bool HolyRepercussionsRetaliates(float Roll);

	/**
	 * The Judgment count after a burst, which stops at the cap.
	 *
	 * IT SATURATES RATHER THAN WRAPPING, which is the difference from
	 * `BrandStacksAfterHit`. That count clears itself at its threshold because
	 * its row erupts; this one is a debuff that stays, so the cap holds it.
	 */
	static int32 HolyRepercussionsStacksAfterBurst(int32 Stacks);

	/** What a Judgment count takes off the player's Celestial resistance. */
	static float HolyRepercussionsJudgmentLessPercent(int32 Stacks);

	/** What one cloud asks to drain from a player with this maximum health. */
	static float LeechSporesDrain(float MaximumHealth);

	/**
	 * What each creature is healed by when a drain is shared among them.
	 *
	 * EQUAL SHARES OF WHAT WAS ACTUALLY DRAINED, so the total healed never
	 * exceeds the total taken. Nothing for no creatures, and nothing for a drain
	 * that took nothing -- both are ordinary, not faults.
	 */
	static float LeechSporesHealEach(float Drained, int32 Creatures);

	/**
	 * What one pulse takes from a player with this maximum health, once the altar has
	 * counted this many deaths.
	 *
	 * NOTHING FOR NO DEATHS, and the share stops growing at
	 * `BloodAltarDeathsToCeiling`. Nothing for a maximum health that is not positive.
	 */
	static float BloodAltarPulseDamage(float MaximumHealth, int32 Deaths);

	/**
	 * The altar's count after one more death.
	 *
	 * IT SATURATES AT `BloodAltarDeathsToCeiling`, the shape
	 * `HolyRepercussionsStacksAfterBurst` has: a death past the ceiling changes
	 * nothing a pulse does, so the count stops where the damage stops.
	 */
	static int32 BloodAltarDeathsAfterOne(int32 Deaths);

	/** Whether the altar pulses this long after the floor's start or its last pulse. */
	static bool BloodAltarPulseIsDue(float SecondsSinceLastPulse);

	/** What one burn takes from a player with this maximum health; nothing for none. */
	static float NecroticGroundBurn(float MaximumHealth);

	/**
	 * What a creature in the fog regains in one beat of this many seconds, for a creature with this maximum health,
	 * at a boss's share when `bIsBoss`. Nothing for either figure not positive.
	 */
	static float NecroticGroundRegenPerBeat(float MaximumHealth, float BeatSeconds, bool bIsBoss);

	/**
	 * How many Ravenous Hoard stacks a creature alive this many seconds holds: one for
	 * each whole `RavenousHoardSecondsPerStack`, at most `RavenousHoardMostStacks`.
	 *
	 * THE CAP IS HERE AND NOWHERE ELSE, so there is one place it can be wrong.
	 */
	static int32 RavenousHoardStacksAfter(float SecondsAlive);

	/** What a creature holding this many stacks multiplies its attack damage by. */
	static float RavenousHoardDamageMultiplier(int32 Stacks);

	/**
	 * Whether Grave Tide's next wave is due: `GraveTideFirstWaveSeconds` into the floor for the first, and
	 * `GraveTideSecondsBetweenWaves` since the last for every one after it, and fewer than `GraveTideMostWaves` waves
	 * so far. The clock is put back to nought at the floor's start and at each wave.
	 *
	 * THE CEILING FIRST, so a floor at its limit does no arithmetic.
	 */
	static bool GraveTideWaveIsDue(float SecondsSinceLastWave, int32 WavesSoFar);

	/** How many creatures rise in the wave after this many waves. */
	static int32 GraveTideCreaturesInWave(int32 WavesSoFar);

	/**
	 * Whether a Necrotic Bloom flower's next wave is due: `NecroticBloomSecondsBetween` since it was
	 * placed or since its last wave, and fewer than `NecroticBloomMostWaves` waves so far.
	 */
	static bool NecroticBloomWaveIsDue(float SecondsSinceLastWave, int32 WavesSoFar);

	/**
	 * What the creatures of a floor multiply their damage by when this many plague beacons were left
	 * standing on the dungeon's earlier floors: `PestilentEmpowermentPercentPerBeacon` each, SUMMED and
	 * not compounded, capped at `PestilentEmpowermentMostPercent`. 1.0 for none.
	 */
	static float PestilentEmpowermentDamageMultiplier(int32 BeaconsLeftStanding);

	/**
	 * Whether a portal sends a creature now: its clock has reached `PortalUnleashingSecondsBetween` and fewer
	 * than `PortalUnleashingMostAlivePerPortal` of its own creatures stand.
	 */
	static bool PortalUnleashingSendsNow(float SecondsSinceLastSent, int32 OwnStanding);

	/** Whether phantasms appear now: their time has come and fewer than the most stand. */
	static bool IllusionPhantasmsAreDue(float SecondsSinceLast, int32 Standing);

	/** How many phantasms a due pair sends with this many standing: the pair cut to what fits under the most. */
	static int32 IllusionPhantasmsToSend(int32 Standing);

	/** Whether a burst's warning begins now. */
	static bool InsanityBurstsIsDue(float SecondsSinceLast);

	/** Whether a roll of 0 to 100 makes this burst the skill lock rather than the stun: below the lock's chance. */
	static bool InsanityBurstsLocksSkills(float Roll);

	/**
	 * Which burst a roll of 0 to 100 makes: with a minion of the player's standing, a third each of the lock, the stun
	 * and madness, in that order; without one, the lock or the stun half and half, as `InsanityBurstsLocksSkills`
	 * says, so a burst never falls on nothing.
	 */
	static int32 InsanityBurstsKindFor(float Roll, bool bAMinionStands);

	/** The kills a dungeon of this many floors owes. */
	static int32 BloodDebtOwedFor(int32 Floors);

	/** How many blessings this many kills of that debt has earned: one each quarter paid, at most four. */
	static int32 BloodDebtBlessingsFor(int32 Paid, int32 Owed);

	/** The more damage those blessings give, in percent. */
	static float BloodDebtDamageMorePercentFor(int32 Blessings);

	/** The less damage the curse takes, in percent: only on the final boss's floor with the debt unpaid. */
	static float BloodDebtCurseLessPercentFor(int32 Paid, int32 Owed, bool bOnTheFinalBossFloor);

	/** What a released creature's patch burns a second, from the player's maximum health. */
	static float QuarantineBreachPatchBurn(float MaximumHealth);

	/** Whether a standing bloom adds a patch now: its time has come and it has fewer than the most. */
	static bool InfectionBloomPatchIsDue(float SecondsSinceLastPatch, int32 Patches);

	/** Whether a standing bloom sends a wave now. */
	static bool InfectionBloomWaveIsDue(float SecondsSinceLastWave);

	/** What a creature's damage is multiplied by, on a patch or not. */
	static float InfectionBloomDamageMultiplier(bool bOnAPatch);

	/** The chance, 0 to 100, that a paying floor creature's death leaves an infested drop, at these stacks. */
	static float InfestedHoardChancePercentFor(int32 Stacks);

	/** Whether a roll of 0 to 100 leaves an infested drop at these stacks: below the chance. */
	static bool InfestedHoardDrops(float Roll, int32 Stacks);

	/** The stacks after one more infested pickup: one more, never past the most. */
	static int32 InfestedHoardStacksAfterAdding(int32 Stacks);

	/** The share of maximum health, in percent, these stacks drain a second. */
	static float InfestedHoardPercentPerSecond(int32 Stacks);

	/** How many rifts a floor whose plan holds this many cells (its width times its height) is given: 2, or 3. */
	static int32 AbyssalRiftsFor(int32 PlanCells);

	/** Whether a rift sends its next hunter now: its clock has reached three seconds and fewer than six of its own stand. */
	static bool AbyssalRiftsHunterIsDue(float SecondsSinceLastSent, int32 OwnStanding);

	/** The strength steps a hunter is sent with by a rift this many seconds old: one each fifteen, at most ten. */
	static int32 AbyssalRiftsStrengthStepsFor(float SecondsAlive);

	/** What a hunter sent by a rift this many seconds old has its health and its attack damage multiplied by. */
	static float AbyssalRiftsHunterMultiplierFor(float SecondsAlive);

	/** The magic find this many successes have earned, at most the cap. */
	static float AbyssalRiftsMagicFindFor(int32 Successes);

	/** Whether a swarm of locusts comes now: this long since the last one ended. */
	static bool SwarmOfLocustsIsDue(float SecondsSinceLast);

	/** How long a swarm lasts from its appearing: its warning, then its travel. */
	static float SwarmOfLocustsLastsSeconds();

	/** What a second under a swarm costs a player with this maximum health. */
	static float SwarmOfLocustsBurn(float MaximumHealth);

	/** The player's Raw Sewage stacks after one more is added: one more, never past the most. */
	static int32 RawSewageStacksAfterAdding(int32 Stacks);

	/** What this many Raw Sewage stacks burn, in percent of maximum health a second; nothing for none. */
	static float RawSewagePercentPerSecond(int32 Stacks);

	/** What a second in a living vein's zone costs a player with this maximum health. */
	static float InfestedVeinsBurn(float MaximumHealth);

	/** Whether a destroyed vein has been gone long enough to grow back. */
	static bool InfestedVeinRegrowIsDue(float SecondsSinceDestroyed);

	/**
	 * Whether the guardians come now: this many veins destroyed on the floor, and none have come yet.
	 * THE COUNT FIRST, AND ONCE: the guardians come at the threshold and never again that floor.
	 */
	static bool InfestedVeinsGuardiansAreDue(int32 VeinsDestroyed, bool bGuardiansCame);

	/** Whether a Trial of Endurance this many seconds old has run out. */
	static bool TrialOfEnduranceHasRunOut(float SecondsSincePlaced);

	/** Whether a kill of the player's leaves a voidling on this roll, 0 to 100: under the chance, not on it. */
	static bool VoidlingRises(float Roll);

	/** What this many stacks take, in percent, off each stat the row names; nothing for none. */
	static float VoidParasiteLessPercent(int32 Stacks);

	/**
	 * Whether a coffin's Vampire Lord comes now: this many paid deaths within its radius, and its lord has not
	 * come. THE COUNT FIRST, AND ONCE: a coffin's lord comes at the threshold and never again.
	 */
	static bool ObsidianSarcophagiLordIsDue(int32 DeathsNearby, bool bLordCame);

	/**
	 * What the creatures of the wave after this many waves are placed with, as a
	 * multiplier on their own attack damage, held to `GraveTideMostDamagePercent`.
	 */
	static float GraveTideDamageMultiplier(int32 WavesSoFar);

	/**
	 * Whether a creature at this health is wounded enough to mutate: below
	 * `VolatileEvolutionHealthPercentToMutate` of the maximum given.
	 *
	 * FALSE FOR A MAXIMUM OF ZERO OR LESS, which is a creature whose attributes have not
	 * been written yet rather than one at death's door.
	 */
	static bool VolatileEvolutionIsWounded(float Health, float MaxHealth);

	/**
	 * The rung a creature at this rung reaches when it mutates, held to
	 * `VolatileEvolutionHighestRung`.
	 *
	 * THE CEILING IS HERE AND NOWHERE ELSE, so there is one place it can be wrong, which
	 * is what `RavenousHoardStacksAfter` says about its own cap.
	 */
	static int32 VolatileEvolutionRungAfter(int32 RarityStep);

	/**
	 * Whether a creature at this health is hurt enough to call its guards: below
	 * `RoyalGuardHealthPercentToSummon` of the maximum given.
	 *
	 * FALSE FOR A MAXIMUM OF ZERO OR LESS, for the reason `VolatileEvolutionIsWounded`
	 * gives: that is a creature whose attributes have not been written yet.
	 */
	static bool RoyalGuardIsWounded(float Health, float MaxHealth);

	/** Whether a creature of this rung calls guards at all. */
	static bool RoyalGuardMaySummon(int32 RarityStep);

	/**
	 * The rung the guards of a creature at this rung arrive at: one higher, held to
	 * `RoyalGuardHighestRung`.
	 *
	 * THE CEILING IS HERE AND NOWHERE ELSE, so there is one place it can be wrong.
	 */
	static int32 RoyalGuardRungForGuards(int32 RarityStep);

	/** Whether a roll of 0 to 100 brings a greater creature out of a corpse. */
	static bool DemonPrinceRises(float Roll);

	/** Whether a roll of 0 to 100 passes the corpse's debuffs on. */
	static bool EpidemicSpreads(float Roll);

	/**
	 * Whether a chain of this many spreads is the one that kills everything nearby.
	 *
	 * THE CEILING IS HERE AND NOWHERE ELSE, so there is one place it can be wrong.
	 */
	static bool EpidemicChainIsComplete(int32 Spreads);

	/** The reach, in the centimetres Unreal works in. */
	static float EpidemicRadiusCm();

	/** The reach a death has to be inside to feed a champion, in centimetres. */
	static float BloodForgedChampionsRadiusCm();

	/**
	 * Whether a creature at this rung absorbs a death at all.
	 *
	 * BOTH ENDS ARE HERE AND NOWHERE ELSE, so there is one place either can be wrong. A
	 * Common is below the floor and absorbs nothing; a creature already at the ceiling is
	 * refused here rather than being fed and then found to have nowhere to rise.
	 */
	static bool BloodForgedChampionsAbsorbs(int32 RarityStep);

	/** Whether the deaths fed since a champion's last rung have earned another. */
	static bool BloodForgedChampionsRungIsEarned(int32 DeathsSinceItsLastRung);

	/** The rung after this one, never past the ceiling. */
	static int32 BloodForgedChampionsRungAfter(int32 RarityStep);

	/** Whether a roll of 0 to 100 leaves a wraith where a creature fell. */
	static bool VengefulWraithRises(float Roll);

	/**
	 * A figure raised by the row's one increase.
	 *
	 * ONE FUNCTION FOR ALL THREE STATS, because the row states one figure for all three
	 * and three call sites reading the same constant would be the same arithmetic written
	 * three times.
	 */
	static float VengefulWraithsIncreased(float Base);

	/** Whether another judgment zone is due, given the clock and how many stand now. */
	static bool JudgmentZoneIsDue(float SecondsSinceLastZone, int32 StandingNow);

	/**
	 * What a share of maximum health this second in a zone costs, as a percentage.
	 *
	 * THE RAMP IS HERE AND NOWHERE ELSE, so there is one place its shape can be wrong.
	 * `SecondsStoodIn` is how many ticks this rule has already dealt to the player in the
	 * zone they are standing in, so the first tick asks with nothing stood.
	 */
	static float JudgmentZonesPercentAfter(int32 SecondsStoodIn);

	/** What that share is of a real maximum health, or nothing for a character with none. */
	static float JudgmentZonesDamageFor(float MaxHealth, int32 SecondsStoodIn);

	/** Whether this many ticks have earned the floor's loot bonus. */
	static bool JudgmentZonesBonusIsEarned(int32 Triggers);

	/**
	 * What magic find a drop roll should use, given who died and what the floor grants.
	 *
	 * **SPLIT OUT SO THE READING CAN BE TESTED AT ALL**, which is the same split
	 * `UCataclysmEnemyScore::FloorFor` is written for and for the same reason. The caller
	 * is `ACataclysmEnemyCharacter::HandleDeath`, which finds the floor's bonus through
	 * `UWorld::GetAuthGameMode` -- and an automation world has no authority game mode, so
	 * a test can reach this arithmetic and cannot reach that lookup.
	 *
	 * THE BONUS IS FOR A BOSS AND NOTHING ELSE, which is what the row says: "increases
	 * BOSS loot quality".
	 */
	static float JudgmentZonesMagicFindFor(float PlayersMagicFind, bool bVictimIsBoss,
										   float FloorBonus);

	/**
	 * What every creature on this floor multiplies its designed attack damage by.
	 *
	 * ADDITIVE AND NOT COMPOUNDING, WHICH IS A JUDGEMENT ON A SENTENCE THAT COULD BE
	 * READ EITHER WAY. "Each floor, enemies damage increases by 10%" gives floor N a
	 * multiplier of (1 + 0.10 x N), so the tenth floor is twice. Read as compounding it
	 * would be 1.10^N, which is 2.59 times at ten floors and 117 times at fifty, and no
	 * amount of armour answers that. `docs/DECISIONS.md` records the rejected reading.
	 *
	 * A MULTIPLIER RATHER THAN A SHARE, because that is what the creature takes.
	 * `ACataclysmEnemyCharacter::SetFloorDepthDamageMultiplier` multiplies the creature's
	 * DESIGNED damage, so 1.0 means a creature dealing exactly what its kind deals.
	 *
	 * FLOOR 1 IS ALREADY 10% AND THAT IS THE ROW AS WRITTEN. "Each floor" includes the
	 * floor the rule is drawn on; a player who takes the row and sees nothing happen has
	 * been told the rule is running and shown that it is not.
	 *
	 * @param FloorNumber which floor, counted from 1. Below 1 is read as 1
	 */
	static float MarchOfProgressDamageMultiplierOnFloor(int32 FloorNumber);

	/**
	 * How much more armour the player carries for the commanders they have killed, as a
	 * percentage, or nothing for a player who has killed none.
	 *
	 * ONE FIGURE FOR THE WHOLE RUN AND NOT ONE PER FLOOR. The row pays for killing "the
	 * Commander in each level" and says nothing about the payment ending, so the count is
	 * cleared when the run ends and not when the floor changes.
	 *
	 * IT BECOMES ONE MODIFIER AND NOT ONE PER COMMANDER, which is what makes it additive.
	 * `StatModifiersFor` writes a single More multiplier of this value, so three
	 * commanders are x1.3; three separate 10% modifiers would have compounded to x1.331,
	 * because `UCataclysmStatPipeline` multiplies each source on its own.
	 *
	 * @param CommandersKilled how many of this run's commanders the player has killed.
	 *                         Below zero is read as none
	 */
	static float MarchOfProgressArmourMorePercentFor(int32 CommandersKilled);

	/**
	 * Whether a creature at this rung of the rarity ladder commands, for Commander's
	 * Aura.
	 *
	 * A FUNCTION OF THE RUNG AND NOTHING ELSE, so the reading of "certain elite enemies"
	 * can be checked by passing a number rather than by building a floor. Every creature
	 * at Elite or above commands; the row states no count, so there is none.
	 */
	static bool CommandersAuraCommandsAtRung(int32 RarityStep);

	/** Whether another anti-magic zone is due, given the clock and how many stand now. */
	static bool AntiMagicZoneIsDue(float SecondsSinceLastZone, int32 StandingNow);

	/**
	 * Whether Divine Resurgence is due: at least `DivineResurgenceFallenPercent` of
	 * `Placed` have fallen, rounded UP, and at least one was placed. Whole numbers
	 * throughout, so "half of five" is three and never a float that rounds the wrong way.
	 */
	static bool DivineResurgenceIsDue(int32 Fallen, int32 Placed);

	/** The health a creature rises with: `DivineResurgenceHealthPercent` of its maximum. */
	static float DivineResurgenceHealthFor(float MaxHealth);

	/** Whether a roll of 0 to 100 gets a killed creature up again under Dead Rising. */
	static bool DeadRisingRevives(float Roll);

	/**
	 * What Suffering Aura takes from a pool with this maximum over this many seconds, at
	 * this share of the maximum each second. Nothing from an empty maximum or a time of
	 * none or less.
	 */
	static float SufferingAuraLossFor(float Maximum, float PercentPerSecond, float Seconds);

	/**
	 * How many of `Placed` the player must have slain for the stairs to open:
	 * `BloodGatesSlainPercent` of them, rounded UP, in whole numbers. Nothing when nothing
	 * was placed.
	 */
	static int32 BloodGatesOpenAt(int32 Placed);

	/** Whether the stairs are open: `Slain` has reached `BloodGatesOpenAt(Placed)`. */
	static bool BloodGatesAreOpen(int32 Slain, int32 Placed);

	/** How many of Infernal Seals' pieces open the stairs: all four, or every bearer when fewer could be chosen. */
	static int32 InfernalSealsPiecesNeeded(int32 BearersChosen);

	/**
	 * Whether a crescendo is due: `DirgeResonanceEverySeconds` of the floor's beat have
	 * passed since the last one, or since the floor began. A negative wait brings none.
	 */
	static bool DirgeResonanceIsDue(float SecondsSinceLast);

	/**
	 * Which of `Candidates` worn slots Scarcity switches off on this floor of this
	 * dungeon, or `INDEX_NONE` when there are none. From a stream seeded by the dungeon's
	 * seed, the floor number and `ScarcitySalt`, so it is the same every time it is asked.
	 */
	static int32 ScarcityPick(int32 Candidates, int32 DungeonSeed, int32 FloorNumber);

	/** What one step through an unstable portal does: these three values. */
	static constexpr int32 UnstablePortalDescends = 0;
	static constexpr int32 UnstablePortalReturns = 1;
	static constexpr int32 UnstablePortalRaisesAMiniBoss = 2;

	/**
	 * What a step does, from a roll of 0 to 100: below 50 down, below 75 back to the
	 * entrance, otherwise a mini-boss. One of the three values above.
	 */
	static int32 UnstablePortalOutcomeFor(float Roll);

	/** What the void keeps of one killed creature's figure: the portion, never below none. */
	static float NothingIsForgottenPortionOf(float Figure);

	/**
	 * The attack damage the void adds to a boss whose own is `BossOwnDamage`, holding
	 * `Held`: all of it, up to `NothingIsForgottenMostDamagePercent` of the boss's own.
	 */
	static float NothingIsForgottenDamageAdded(float Held, float BossOwnDamage);

	/** Which curse a floor adds for this draw, 0 to 100: movement below the even split. */
	static int32 StarvationCurseKindFor(float Roll);

	/**
	 * The kind a floor actually adds: the drawn one, or the other when the drawn one is at
	 * its cap, or `StarvationCurseAddsNothing` when both are. THE ONLY CAP ON THE STACKS:
	 * nothing else holds them at `StarvationCurseMostStacks`. Ruled under the owner's
	 * delegation, 2026-09-23: "each new floor adds a starvation debuff" is broken by a floor
	 * that adds nothing while the other kind has room.
	 */
	static int32 StarvationCurseKindToAdd(int32 Drawn, int32 MovementStacks, int32 HealthStacks);

	/** What this many stacks take off their stat, in percent. Not capped here. */
	static float StarvationCurseLessPercent(int32 Stacks);

	/** Whether this draw, 0 to 100, is a trick: creatures rather than a haste. */
	static bool TrickOrTreatRaisesEnemies(float Roll);

	/** Whether this draw, 0 to 100, triggers Wild Magic. */
	static bool WildMagicTriggers(float Roll);

	/** Why Wild Magic leaves this skill out of its pool, or `InThePool`. The whole of the pool's rule. */
	static ECataclysmWildMagicLeftOut WildMagicLeavesOut(const FCataclysmWeaponSkill& Skill);

	/** The reason in words, for a log line or a test's message. */
	static const TCHAR* WildMagicLeftOutName(ECataclysmWildMagicLeftOut Why);

	/** Every skill of this damage type that Wild Magic may trigger, in table order. */
	static TArray<FCataclysmWeaponSkill> WildMagicPool(const UDataTable* Table, const FString& DamageType);

	/** Whether Echo Chamber fires a copy of this skill: Wild Magic may trigger it, and it is a strike, a projectile or a debuff. */
	static bool EchoChamberCopies(const FCataclysmWeaponSkill& Skill);

	/** Whether a copy aimed this far from the player, of a skill with this radius, hits the player: the aim is within the radius. */
	static bool EchoChamberHitsTheCaster(float AimDistanceCm, float RadiusCm);

	/** How far a soul reaches, in centimetres. */
	static float SoulHarvestRadiusCm();

	/** One more soul, up to `SoulHarvestMostSouls`. The only cap on the souls. */
	static int32 SoulHarvestSoulsAfterFeeding(int32 Held);

	/** What this many souls add to a maximum health or an attack damage of `Base`. */
	static float SoulHarvestHealthAdded(float Base, int32 Souls);
	static float SoulHarvestDamageAdded(float Base, int32 Souls);

	/** What this many souls add to a creature's all-resistance figure. */
	static float SoulHarvestResistanceAdded(int32 Souls);

	/**
	 * Whether a creature dealing this damage type is a demon a soul may float to. Issue #1671.
	 *
	 * THE ROW'S DEMONS ARE THE DUNGEON'S OWN CREATURES, WHATEVER CATACLYSM SENT IT: a creature of the type the dungeon's
	 * own creatures deal (`DungeonsOwnDamageType`, `FCataclysmDungeonFloorRules::CreatureDamageTypeFor` of the
	 * dungeon's sender). Ruled by the coordinating session on 2026-11-25 for slice B3: the row was written when every
	 * creature was Demonic, and #1671's "a demon is a creature whose damage type is Demonic" stays true everywhere but in
	 * this floor rule, so Soul Harvest keeps working in a Death or War dungeon.
	 *
	 * NAME_None, THE DEFAULT, IS A DUNGEON NOBODY SENT, whose own creatures are Demonic: then this is #1671's reading
	 * exactly. A creature of no type is never a demon.
	 */
	static bool SoulHarvestTakesAsADemon(FName CreatureDamageType, FName DungeonsOwnDamageType = NAME_None);

	/**
	 * One step of a soul's float, issue #1671: from `From` toward `To` for `Seconds` at
	 * `SoulHarvestSoulSpeedMetresPerSecond`. True when it arrives in the step, within
	 * `SoulHarvestSoulArrivalCm` of `To` at the end of it, and then `OutAt` is `To`; otherwise
	 * `OutAt` is where the step leaves it, never past `To`. No time, no move.
	 */
	static bool SoulHarvestSoulArrivesAfter(const FVector& From, const FVector& To, float Seconds,
											FVector& OutAt);

	/** Which kind a floor draws for this roll, 0 to 100: eight even bands, the lowest first. */
	static int32 ChaosTouchedKindFor(float Roll);

	/**
	 * The kind a floor actually adds: the drawn one, or the next kind with room when it is
	 * full, or `ChaosTouchedAddsNothing` when all eight are. The only cap on the stacks.
	 */
	static int32 ChaosTouchedKindToAdd(int32 Drawn, const TArray<int32>& Stacks);

	/** What this many stacks move their stat by, in percent. */
	static float ChaosTouchedPercentFor(int32 Stacks);

	/** Whether a kind is a debuff, which a floor's boss cleanses. */
	static bool ChaosTouchedIsDebuff(int32 Kind);

	/** Whether The Reaper is due after this long on a floor: at `TheReaperDelaySeconds`. */
	static bool TheReaperIsDue(float SecondsOnFloor);

	/**
	 * Whether the Corrupted Stalker is due this many seconds into a floor: `CorruptedStalkerFirstFloorSeconds` on the
	 * first floor it hunts, `CorruptedStalkerFollowSeconds` on each after it. At and not past.
	 */
	static bool CorruptedStalkerIsDue(float SecondsOnFloor, bool bHuntedAnEarlierFloor);

	/**
	 * What a Corrupted Stalker's maximum health is multiplied by at a tier, 1 to 8, held at the end above and below:
	 * 0.23, 0.38, 0.47, 0.50, 0.56, 0.56, 0.60, 0.62 since tiers 3 to 8 were re-fitted from the owner's play on 2026-12-30;
	 * those six were 0.36, 0.37, 0.38, 0.46, 0.49, 0.47 from 2026-12-21, when they were scaled from tier 2, and before that
	 * 0.42, 0.46, 0.45, 0.51, 0.49, 0.46 from the re-fit of 2026-11-25 for the whole-number affix ranges and the enemy
	 * rebalance (issues #2883 and #2884), from window ar-w1's measurement. It was 0.49, 0.77, 0.87, 1.01, 1.06, 1.04,
	 * 1.19, 1.15 until then, and 0.49, 0.76, 0.91, 1.07, 1.15, 1.15, 1.32, 1.33 until the re-fit of 2026-10-30 for issue
	 * #1569. Ruled by the coordinating session on 2026-10-26 from the fight model
	 * `sim/cataclysm_sim/fight.py` run against the game's measured build: the multiplier at which the tier's reference
	 * character takes as long to kill it, its potions counted, as to kill the simulation's Boss on the middle floor of a
	 * fifty-floor dungeon. Below 1 at tiers 1 to 3 is A JUDGEMENT, accepted: a player's peak build there is tougher than
	 * that Boss. Critical strikes are left out on both sides.
	 */
	static float CorruptedStalkerHealthMultiplier(int32 DifficultyTier);

	/**
	 * What a Corrupted Stalker's attack damage is multiplied by at a tier, 1 to 8, held at the end above and below:
	 * 0.05, 0.58, 0.58, 0.60, 0.66, 0.68, 0.93, 1.27 since 2026-12-30 (tier 8's was 1.26 from 2026-12-21, when tiers 3 to 8
	 * were scaled from tier 2; the Boss it is set beside keeps its blows in the re-fit of 2026-12-30). Tiers 3 to 8
	 * were 2.20, 3.43, 5.11, 6.93, 9.80, 13.43 until then; tier 2 was 1.00 until 2026-12-19, then 0.07 and 0.05, and 0.58
	 * since 2026-12-20. 0.05, 1.00, 2.20, ... since the re-fit of 2026-11-25 (issues #2883 and #2884), and 0.06, 0.58, 1.01, 1.39,
	 * 1.68, 1.86, 2.40, 2.97 before it. It was 1.12, 2.12, 2.76, 3.04, 3.08, 2.95, 3.32, 3.68 until the
	 * re-fit of 2026-10-30 for issue #1569, and 0.22 at tier 1 until issue #2749 cut tier 1's damage scale from 0.20 to
	 * 0.05 on 2026-11-19. Ruled with the health multiplier: the multiplier at which it deals
	 * that Boss's damage per second to the reference character, the Boss's hit every 1.5 seconds against its own blow
	 * every 0.75. Critical strikes are left out on both sides.
	 *
	 * ON THE RING THE DUNGEON WAS ROLLED ON, SINCE ISSUE #2749'S RING SLICE: the table was fitted on an Outpost's damage
	 * scale, and the result is multiplied by `UCataclysmEnemyScore::DamageScale(Tier, Ring)` over the Outpost's, because
	 * the Boss it is set beside hits that much harder there and the fit is linear in the Boss's damage. At tier 1: 0.05
	 * on an Outpost, 0.10 on a Bulwark, 0.12 on a Sanctuary, 0.07 on the Pillar since the re-fit of 2026-11-25 (0.06,
	 * 0.12, 0.144 and 0.084 before it); the same ratios at tier 2 since 2026-12-19, when tier 2 began to rise by
	 * ring, and at tiers 3 to 8 since 2026-12-21 (the same on every ring until then). Ruled by the coordinating session on
	 * those three days. `sim/cataclysm_sim/fight.py`'s `damage_multiplier` is the
	 * same arithmetic.
	 */
	static float CorruptedStalkerDamageMultiplier(int32 DifficultyTier,
												  ECataclysmCityTier Ring = ECataclysmCityTier::Outpost);

	/**
	 * Whether a creature may take the Blood Bond: at `RungAsked`, not a floor's boss, and
	 * with the player within the distance it notices from. `RungAsked` is `BloodBondRung`, and on the dark floor of
	 * Those in the Dark what that rung was raised to there (`ACataclysmDungeonGameMode::RankAskedOnThisFloor`).
	 */
	static bool BloodBondMayBond(int32 Rung, bool bIsAFloorsBoss, float DistanceCm,
								 float NoticesFromCm, int32 RungAsked = BloodBondRung);

	/** Whether Plague Convergence has begun after this long on a floor. */
	static bool PlagueConvergenceHasBegun(float SecondsOnFloor);

	/** How many creatures a wave brings with this many already alive: a full wave, or what fits. */
	static int32 PlagueConvergenceWaveSize(int32 Alive);

	/** The disease's stacks after one more landed blow, up to `PlagueConvergenceMostStacks`. */
	static int32 PlagueConvergenceStacksAfterHit(int32 Held);

	/**
	 * What the disease takes a second, in percent of maximum health: nothing at no stacks, the
	 * base at one, and twice the last for each further stack up to the cap.
	 */
	static float PlagueConvergenceDiseasePercentPerSecond(int32 Stacks);

	/** Whether a Divine Wrath beam is due after this long since the last. */
	static bool DivineWrathIsDue(float SecondsSinceLast);

	/**
	 * The velocity that aims a beam at `Toward` from `From`, level and at
	 * `DivineWrathSpeedCmPerSecond`; nothing when the two are within a centimetre.
	 */
	static FVector DivineWrathVelocity(const FVector& From, const FVector& Toward);

	/** What one sweep of a beam burns, from this maximum health. */
	static float DivineWrathBurn(float MaximumHealth);

	/** How close to the player an echo moves in before it strikes: its attack reach, at most `EchoesMostAwayCm`. */
	static float EchoesDistanceCm(float AttackReachCm);

	/**
	 * How close to the player an echo strikes from, given its reach against them and whether it can walk. Issue #2740.
	 *
	 * AN ECHO THAT WALKS MOVES IN TO ITS REACH HELD TO `EchoesMostAwayCm` (R4). AN ECHO THAT CANNOT WALK STRIKES FROM
	 * ITS KIND'S OWN FULL REACH: ruled by the coordinating session on 2026-11-18, a labelled judgement, because "moves
	 * in" cannot apply to a creature that cannot walk, and the six-metre hold existed only to keep the old ring of
	 * echoes close to the player. Never below nought. KEPT AS A GUARD: no creature uses it today. It was for the
	 * Corrupted Sentinel, which walks since 2026-11-27, so its echo moves in like any walker's (ruled that day).
	 */
	static float EchoesStrikeWithinCm(float ReachAgainstCm, bool bWalks);

	/**
	 * Which of `Places` each of `Count` echoes stands on, as indices into `Places`, in the order the echoes are raised.
	 * Issue #2740, R1.
	 *
	 * `Places` ARE WHERE THE FLOOR PUTS ITS OWN CREATURES, in the world: the cells of
	 * `ACataclysmDungeonGameMode::FloorPopulationNow`, which Grave Tide draws its waves' cells from too. So the echoes
	 * stand where the floor's own creatures stand, spread over the floor as they are.
	 *
	 * NONE WITHIN `EchoesLeastFromArrivalCm` OF `Arrival`, measured along the floor; those places are left out. The
	 * rest are shuffled on a stream seeded with `Seed`, and the echoes take them in that order. NO TWO SHARE A PLACE
	 * WHILE THERE ARE ENOUGH: only with more echoes than places does the order begin again from its first place.
	 * Empty when `Count` is not above nought or no place is far enough; the same `Seed` gives the same answer.
	 */
	static TArray<int32> EchoesPlaces(const TArray<FVector>& Places, const FVector& Arrival, int32 Count, int32 Seed);

	/** How many Harbingers a floor or wave of `Placed` creatures has: one per ten, rounded up. */
	static int32 PlagueHarbingersFor(int32 Placed);

	/** What one trail patch burns the player for, a second. */
	static float PlagueHarbingersBurn(float MaximumHealth);

	/** Whether a Harbinger that has moved `MovedCm` since its last patch lays another. */
	static bool PlagueHarbingersPatchIsDue(float MovedCm);

	/** Whether a flyover is due, `SecondsSinceLast` after the last one landed. */
	static bool WingsOfTheHostIsDue(float SecondsSinceLast);

	/** Whether the feathers have landed, `WarningSoFar` after their marks appeared. */
	static bool WingsOfTheHostHasLanded(float WarningSoFar);

	/** What one feather deals to a player of `MaximumHealth`. */
	static float WingsOfTheHostDamage(float MaximumHealth);

	/**
	 * What `skill_locked` on the player's spells should be, given whether they stand in
	 * an anti-magic zone: `AntiMagicZonesLockValue` inside, nothing outside.
	 */
	static float SpellsLockedWhile(bool bInsideAZone);

	/**
	 * What a grab takes off the character's speed, in percent, or nothing when
	 * no grab is holding. Issues #1786 and #41.
	 *
	 * A FUNCTION OF WHETHER A GRAB IS RUNNING AND NOTHING ELSE, so the rule can
	 * be checked by passing a bool rather than by building a world. Every grab is
	 * worth the same: the row describes being grabbed, not being grabbed harder.
	 */
	static float GraspMovementLessPercentWhile(bool bGrabbed);

	/**
	 * What the modifiers in force on a floor do to the player.
	 *
	 * @param FloorModifiers the row keys in force on this floor, which is
	 *                       `FCataclysmFloorBrief::Modifiers` -- the FLOOR's list
	 *                       and not the dungeon's, so a Volatile dungeon that
	 *                       re-draws Starvation onto floor 9 starves the player
	 *                       on floor 9 and not on floor 8
	 * @param FloorNumber    counted from 1
	 * @param RuleOfChaosChange the rule change Rule of Chaos drew for this floor, which is
	 *                       `FCataclysmFloorBrief::RuleOfChaosChange`; nought, the default, is none. It is
	 *                       believed as given: the brief holds a change only for a floor carrying the row
	 * @param EdictStrength  what a Divine Edict's numbers are multiplied by on this floor, which is
	 *                       `ACataclysmDungeonGameMode::EdictStrengthHere`; 1, the default, is the base strength every
	 *                       dungeon but an Ascendant gives. Since 2026-10-22 (G7b): the Edicts of Temperance and
	 *                       Patience read it; since 2026-10-23 (G7c), the Edict of Abstinence too
	 */
	static FCataclysmPlayerFloorEffects PlayerEffectsFor(
		const TArray<FName>& FloorModifiers, int32 FloorNumber, int32 RuleOfChaosChange = 0,
		float EdictStrength = 1.0f);

	/**
	 * The same effects as the stat pipeline's modifiers, keyed by stat name.
	 *
	 * LESS MULTIPLIERS ON THE FINISHED MAXIMUM, from `ECataclysmModifierSource::
	 * DungeonRule`. A 10% Starvation is a More of -10 on `max_health`, so it takes
	 * a tenth of whatever the character's gear and passive tree built. A negative
	 * increase would instead take ten points out of the sum of increases, and a
	 * character carrying +200% increased health would then lose about 3% rather
	 * than the 10% the row states. `docs/DECISIONS.md` has the genre precedent.
	 *
	 * NOTHING AT ALL FOR AN EMPTY EFFECT, rather than a modifier of zero, so a
	 * floor with no such modifiers leaves the stat line exactly as it was.
	 */
	static TMap<FName, TArray<FCataclysmStatModifier>> StatModifiersFor(
		const FCataclysmPlayerFloorEffects& Effects);

	/**
	 * Puts these effects on a character and works its stats out again.
	 *
	 * HELD ON THE ABILITY SYSTEM AND READ BY THE EQUIPMENT COMPONENT'S REFRESH,
	 * which is the one place every source of a character's stats is gathered.
	 * Every later refresh -- a helmet changed, a level gained -- therefore keeps
	 * them rather than dropping them, and nothing here writes an attribute
	 * directly.
	 *
	 * THE POOLS ARE LEFT WHERE THEY ARE, which is the refresh's own default. A
	 * lower maximum clamps what is above it and heals nobody; a higher one, on
	 * leaving, restores nothing that was lost.
	 *
	 * @return whether the character's stats were worked out again. False with no
	 *         ability system, and with no equipment component, in which case the
	 *         effects are still held and the next refresh applies them
	 */
	static bool ApplyToCharacter(const FCataclysmPlayerFloorEffects& Effects,
								 UCataclysmAbilitySystemComponent* AbilitySystem,
								 UCataclysmEquipmentComponent* Equipment);

	/**
	 * What these effects take, in words, for the log.
	 *
	 * EMPTY FOR AN EMPTY EFFECT, so a caller can leave the clause out.
	 */
	static FString Describe(const FCataclysmPlayerFloorEffects& Effects);
};
