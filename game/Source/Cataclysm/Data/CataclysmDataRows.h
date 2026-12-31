// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "CataclysmDataRows.generated.h"

/**
 * Row types for the DataTables generated from the design workbook.
 *
 * Each struct here matches one CSV in game/Data/, produced by
 * tools/generate_datatables.py from docs/All_Things_Cataclysm.xlsx.
 *
 * The property names ARE the CSV column headers. Renaming one here without
 * renaming it in the generator makes the column import as its default value --
 * silently, with no error. An automation test loads every CSV through its struct
 * so that mismatch fails the build instead.
 *
 * Several fields are FString where a number or an enum would be nicer. That is
 * deliberate: the source data is not yet consistent enough to be typed, and
 * coercing it would mean inventing values. Each case is commented and tracked.
 */

/** One dungeon modifier, weighted per Cataclysm. Source: Dungeon Modifiers. */
USTRUCT(BlueprintType)
struct FCataclysmDungeonModifierRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon Modifier")
	FString CataclysmType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon Modifier")
	FString ModifierName;

	/**
	 * How dangerous the modifier is. Higher is more dangerous.
	 *
	 * NOT a selection weight, which this comment said until issue #1298. The
	 * sum of the weights on a dungeon IS its Modifier Score in the Enemy Score
	 * formula, which is how a dungeon modifier makes the enemies inside it
	 * harder -- section VIII of docs/Cataclysm_GDD_v2.md. Nothing reads this
	 * field to decide how often a modifier appears.
	 *
	 * The data agrees: the 13 rows at 20 include instant death on contact, an
	 * outright lose condition and an enemy that cannot die unless you do, while
	 * 4 of the 25 rows at 5 carry an upside, one of them enemies that "do no
	 * damage". Read as a frequency the table would make the harmless modifier
	 * the rarest and instant death the commonest.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon Modifier")
	float Weight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon Modifier")
	FString Description;
};

/**
 * One cell of the weapon-and-damage-type skill matrix. Source: Weapon Skills.
 *
 * Most rows currently have an empty SkillName and SkillDescription: only the War
 * damage type has been designed. The rows exist so the matrix's shape is
 * explicit, and so an undesigned combination is visible rather than absent.
 */
USTRUCT(BlueprintType)
struct FCataclysmWeaponSkillRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill")
	FString WeaponType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill")
	FString DamageType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill")
	FString Slot;

	/** Empty until the skill is designed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill")
	FString SkillName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill")
	FString SkillDescription;

	/** Comma-separated gameplay tags. Every one is checked at generation time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill")
	FString Tags;

	/**
	 * Which shared template runs this skill: Strike, Projectile, SelfBuff,
	 * Movement, Summon, Aura or Debuff. Empty means the skill has a name and a
	 * description but no behaviour yet.
	 *
	 * DELIBERATELY NOT READ OFF Tags, which already carries Type.Projectile and
	 * the rest. Two reasons. The tags do not decide it -- Molten Cleave carries
	 * Type.AOE.PointBlank, Type.Strike and Type.AOE.Persistent at once, and
	 * Infernal Plunge is a leap and carries no tag saying so. And the tags have
	 * a job already: UCataclysmStatPipeline::ModifierApplies scopes every gear
	 * increase by the tags of the skill in hand, so dispatching on them too
	 * would mean adding a tag to fix a shape silently changed which gear
	 * applied to it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill")
	FString Shape;

	/**
	 * The template's numbers, as `Key=Value` separated by semicolons.
	 *
	 * A bag rather than a column each, because the seven shapes read different
	 * numbers and the union of them is over a dozen, of which a row fills two or
	 * three. Path of Exile stores per-skill numbers the same way, as named stat
	 * entries rather than columns. The generator refuses a key the shape does
	 * not read, so a misspelling fails generation instead of reading as zero.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill")
	FString ShapeParams;

	/**
	 * This skill's own base critical strike chance, or -1 to take the default.
	 *
	 * THE DESIGN PUTS THIS ON THE SKILL. Its stat source table says "the skill
	 * being used" supplies critical strike chance, and the sentence after it is
	 * "A character has no critical strike chance in the abstract."
	 * Both are in `docs/Cataclysm_GDD_v2.md`: the table row, and the
	 * "Critical strike chance belongs to the skill, not the character"
	 * paragraph under it.
	 *
	 * -1 MEANS THE ROW SAYS NOTHING, and that is the ordinary case: every one of
	 * the 398 rows is blank today, so every skill in the game takes the 5%
	 * default in `UCataclysmWeaponSlotsComponent::DefaultSkillCritChancePercent`.
	 *
	 * ZERO CANNOT MEAN THAT, which is the whole reason a sentinel is needed. The
	 * decision of 2026-08-04 recorded in `docs/DECISIONS.md` says the 5% is "a
	 * default and not a floor: a skill that states 1% gets 1%, which is what lets
	 * a skill be designed to crit less than average". A skill built never to
	 * critically strike states 0, so 0 has to be a real answer. Issue #657.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill")
	float CritChancePercent = -1.0f;

	/**
	 * What one use of this skill deals, as a percentage of weapon damage.
	 * -1 takes the figure for whichever slot it is in.
	 *
	 * A SLOT IS A KEY AND A SKILL IS WORTH WHAT IT IS WORTH. The project
	 * owner decided on 2026-08-22 that any skill may go in any slot. Damage,
	 * cooldown and mana cost used to come only from the slot, so the same
	 * skill would have been worth 250% of weapon damage on the right mouse
	 * button and 400% on R -- its power following the key rather than the
	 * skill. `docs/DECISIONS.md` has the reasoning.
	 *
	 * EVERY ROW IS -1 TODAY AND THAT IS DELIBERATE. The mechanism landed
	 * before the numbers so that nothing changed until one is written; -1
	 * falls back to the slot's figure, which is what the game did before.
	 * Writing the 112 designed skills' numbers is the rest of issue #836.
	 *
	 * ZERO CANNOT MEAN "SAYS NOTHING", which is why the sentinel is -1 here
	 * as it is for CritChancePercent above. A Support skill deals 0% of
	 * weapon damage by design; the slot's own table says so.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill")
	float DamagePercent = -1.0f;

	/** Seconds before this skill may be used again. -1 takes the slot's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill")
	float Cooldown = -1.0f;

	/** Mana one use costs at character level 100. -1 takes the slot's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill")
	float ManaCost = -1.0f;

	/**
	 * Fervour one use costs. -1 takes the slot's (`SkillSlots`' Fervour Cost, 50 on the Ultimate). Issue #2801: the
	 * owner ruled on 2026-11-21 that Subjugate costs 30, "I think we should actually change it to cost 30 fervor", and
	 * the workbook's Weapon Skills sheet states it on that row alone.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill")
	float FervourCost = -1.0f;

	/**
	 * The time one use takes, as a multiple of the weapon's swing. -1 takes the slot's (`FCataclysmSkillSlotRow::UseTime`).
	 * Ruled 2026-12-16 with the Heavy's cooldown taken away, the owner: "No cooldown, slower swing (Recommended)". A
	 * Heavy states its own, 1.2 to 2.2 ("Make sure not every heavy attack has the same speed please."). Attack speed
	 * shortens it, as it shortens the swing it multiplies (`UCataclysmSkillTemplate::SecondsOfTheWholeSwing`).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Skill", meta = (DataTableImportOptional))
	float UseTime = -1.0f;
};

/**
 * One enchantment roll. Source: Enchantments.
 *
 * Positives and negatives are separate tables because they roll independently:
 * a strong positive is not guaranteed to arrive with a weak negative. IsNegative
 * records which table a row came from, so both can be searched as one set.
 */
USTRUCT(BlueprintType)
struct FCataclysmEnchantmentRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment")
	FString Effect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment")
	FString EnchantmentType;

	/**
	 * 1 is rare and powerful, 4 is common and modest; 0 retires an ordinary row, which is then never drawn. A set row
	 * carries an ordinary weight too, 1 by the owner's 2026-09-08 "same bucket as t1" ruling, since issue #1443 moved
	 * its set number into `SetId`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment")
	float Weight = 0.0f;

	/** Comma-separated tags deciding which items this can appear on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment")
	FString Tags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment")
	bool IsNegative = false;

	/**
	 * Which of this sentence's ranges roll from their second number to their
	 * first, by their place in the sentence counted from 1: empty, `1`, `2` or
	 * `1,2`. Ruled 2026-10-05: a better roll gives the better outcome, so a roll
	 * of 1 gives a benefit its best figure and a drawback its harshest. For
	 * "re-summons after 3-6 seconds" that is 3, the first number.
	 *
	 * ONE SOURCE, TWO READERS. `UCataclysmItemValues::EnchantmentTextFor` rolls
	 * a marked range downward for the hover text, and
	 * `tools/generate_datatables.py` writes that range's effect pair the other
	 * way round, so what is read and what is received cannot disagree.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment")
	FString RollsDown;

	/**
	 * The named set this row belongs to, 5 to 18, or 0 for a row in no set. Read only on a row typed `Set`
	 * (`UCataclysmDropRoll::EnchantmentSetId`). Issue #1443, the project owner's ruling of 2026-09-07: until then the
	 * number sat in `Weight`, which then meant two things. The generator refuses a set row without a number and an
	 * ordinary row with one.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment")
	int32 SetId = 0;

	/**
	 * Whether this benefit's rule is in the game and its picture is not, ruled by the coordinating session 2026-12-23: a
	 * line that adds something to be seen reaches a player only when that can be seen. NO DROP, NO LESSON AND NO FORGE
	 * OFFERS IT: `UCataclysmDropRoll::EnchantmentCandidatesFor` and `EnchantmentRowsPerBand`, and
	 * `UCataclysmForge::IsLearnableEnchantment`, leave it out. One already worn works. From the workbook's column "Waits For Its
	 * Look"; False on every drawback.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment")
	bool WaitsForItsLook = false;
};

/** One enemy modifier. Source: Enemy Modifiers, which is stored as a matrix. */
USTRUCT(BlueprintType)
struct FCataclysmEnemyModifierRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Modifier")
	FString CataclysmType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Modifier")
	FString ModifierName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Modifier")
	FString Description;
};

/** A buff, debuff or damage-over-time effect. Source: Buffs, Debuffs, DoTs. */
USTRUCT(BlueprintType)
struct FCataclysmStatusEffectRow : public FTableRowBase
{
	GENERATED_BODY()

	/** "Buff", "Debuff" or "DoT". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect")
	FString EffectKind;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect")
	FString EffectName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect")
	FString Description;

	/**
	 * Seconds the effect lasts. Zero means the design has not stated one.
	 *
	 * It was added because every one of the sixteen designed Demonic skills
	 * applies burn and the design stated neither how long it lasts nor what it
	 * deals, so "sets each one alight" applied an effect made of nothing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect")
	float DurationSeconds = 0.0f;

	/**
	 * What ONE TICK deals, as a plain amount.
	 *
	 * The base of five of the six damage over time effects: Bleed, Poison,
	 * Disease, Burn and Necrosis. The base tick is one second, so Burn's 4
	 * seconds and 25 is 25 damage every second for four seconds, which is 100
	 * altogether before the attacker's three damage over time stats.
	 *
	 * A FLAT AMOUNT RATHER THAN A PERCENT OF THE HIT, chosen by the project
	 * owner on 2026-08-24. A percent of the hit multiplies twice: the hit itself
	 * grows about fifteenfold across the eight difficulty tiers, and the three
	 * damage over time stats multiply on top of that, so a percent-of-hit burn
	 * reaches thirteen times a Common enemy's health from one application at
	 * twelve affix slots at tier 8. A flat amount grows only with those stats,
	 * which very nearly track enemy health on their own, so it stays level.
	 * `docs/DECISIONS.md` carries the measurements.
	 *
	 * Zero means the design has not stated one, and an effect worth zero
	 * applies nothing rather than applying silently for no damage.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect")
	float FlatDamagePerTick = 0.0f;

	/**
	 * What ONE TICK deals, as a percent of the hit that applied it.
	 *
	 * NOTHING STATES ONE AS OF 2026-08-24. This was Burn's base until the
	 * decision recorded on FlatDamagePerTick above moved it to a flat amount.
	 * It is kept rather than removed because a skill stating its own effect is
	 * the obvious future caller, and because removing it would churn this
	 * struct, the generator and two automation tests to no purpose.
	 *
	 * NOT A TOTAL SPREAD ACROSS THE DURATION, which is what this said and what
	 * the engine did until 2026-08-24. Under that reading raising the tick rate
	 * divided the same total into more, smaller ticks, so Damage over Time
	 * Frequency could not be worth anything -- and the design's stated reason
	 * for having three separate damage over time stats is that all three
	 * multiply. `docs/DECISIONS.md` carries that decision too.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect")
	float PercentOfHit = 0.0f;

	/**
	 * The effect's own magnitude, in whatever unit its description names.
	 *
	 * Cripple's 30% slow, Weaken's 20% damage reduction, Shred's 10 resistance,
	 * Necrosis's 100% denial of healing. Zero means the effect has no strength
	 * axis at all, which is true of five of the six damage over time effects and
	 * of Madness and Stun.
	 *
	 * Added for issue #904, along with the three fields below. Before it, four
	 * player-applied debuffs stated their strength only in prose in Description
	 * and everything reading the table saw zero.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect")
	float Strength = 0.0f;

	/**
	 * Where Strength stops rising and the magnitude extends the duration
	 * instead. Cripple and Weaken cap at 80, Necrosis at 100 -- and Necrosis
	 * starts at its cap, so its magnitude extends the duration from the first
	 * point rather than ever raising the strength.
	 *
	 * ZERO MEANS NO NUMERIC CAP, NOT A CAP OF ZERO. Shred is the reason the
	 * distinction matters: its cap is the target's own resistance reaching zero,
	 * which is a property of whatever it is applied to rather than a number
	 * belonging to the effect, so it cannot be written here at all.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect")
	float StrengthCap = 0.0f;

	/**
	 * Where DurationSeconds stops rising. Zero means no cap.
	 *
	 * Only Stun has one, at 3 seconds, and Stun is the one effect whose scaling
	 * stops dead rather than rolling over into something else: its magnitude IS
	 * its duration, so there is nothing left to roll into. The design gives the
	 * reason -- a stun as long as the 5 second immunity window would hold a
	 * target for ever.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect")
	float DurationCap = 0.0f;

	/**
	 * What one tick deals as a percent of the target's CURRENT health, for an
	 * effect measured against what it is applied to rather than against the hit.
	 *
	 * Only Void Splinter uses it, at 1% a second over 4 seconds. Because it is
	 * a share of current rather than maximum health it falls as the target does
	 * and can never finish anything off on its own.
	 *
	 * IT CANNOT GO THROUGH THE ORDINARY DAMAGE OVER TIME PATH, which computes one
	 * fixed amount per tick up front. A share of current health is a different
	 * amount every tick because current health changes between them, so
	 * `UCataclysmSkillEffects::ApplyShareOfHealthOverTime` applies it and the
	 * target works out each tick. Issue #915 recorded that the damage over time
	 * stats would multiply this percentage, which at twelve affix slots would
	 * remove about three quarters of a boss's health from one application. The
	 * project owner's answer: the damage stat does not raise it, frequency and
	 * duration still apply, and bosses are protected.
	 *
	 * A SEPARATE FIELD RATHER THAN A STRING NAMING WHICH BASIS APPLIES. A
	 * misspelled basis would silently read as one of the other two and apply the
	 * wrong arithmetic with nothing reporting an error; a number cannot be
	 * misspelled. An effect states exactly one of FlatDamagePerTick,
	 * PercentOfHit and this.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect")
	float PercentOfCurrentHealth = 0.0f;

	/**
	 * Which character sheet stat this effect's `Strength` moves.
	 *
	 * WHY IT EXISTS. Issue #1144. `Strength` said 10, 25 or 30 and nothing
	 * anywhere said what the number was OF. That pairing lived in C++ and
	 * exactly one effect was in it; the issue said the second effect needing
	 * one is the point at which it becomes a column, and Abyssal Aura -- which
	 * cuts a player's Demonic and War resistances by 25% -- is that second
	 * effect.
	 *
	 * A COMMA-SEPARATED LIST, because an effect may move more than one. Abyssal
	 * Aura names two resistances. Names are the character sheet's own, matching
	 * `sim/cataclysm_sim/character.py`: `resistance_demonic`, `armor`,
	 * `movement_speed`.
	 *
	 * ONE VALUE IS NOT A STAT NAME. `resistance_of_source_element` means the
	 * resistance matching whoever applied the effect, which is Shred's rule and
	 * cannot be written as a fixed stat: a Shred from a Demonic skill cuts
	 * Demonic resistance and one from a Death skill cuts Death resistance. An
	 * untyped source cuts the generic All Resistance.
	 *
	 * EMPTY IS THE ORDINARY ANSWER, and it means one of two things: the effect
	 * moves no stat at all, or its own code applies it. Cripple is the second
	 * case: an enemy's speed reads its tag (issue #1152), because no enemy
	 * attribute is read for speed at all.
	 *
	 * EVERY NAME IS CHECKED WHEN THE TABLE IS GENERATED, so a misspelling stops
	 * `tools/generate_datatables.py` with the sheet and row rather than reaching
	 * the game as an effect that quietly moves nothing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect")
	FString MovesStat;

	/**
	 * What `Strength` is measured in, for the stats `MovesStat` names.
	 *
	 * `points`, or empty, means subtract that many points from the stat. That is
	 * every row that named a stat before Weaken: Shred takes 10 off a resistance
	 * and Abyssal Aura takes 25 off two of them.
	 *
	 * `proportion` means the strength is a share of the stat in per cent, so
	 * Weaken's 20 leaves the enemy four fifths of its damage.
	 *
	 * WHY A SEPARATE COLUMN RATHER THAN READING THE DESCRIPTION. Shred and
	 * Abyssal Aura both say "%" in their descriptions and both subtract points,
	 * because a resistance is measured in per cent already. The description
	 * cannot tell the two apart and neither can a reader who has not been told.
	 *
	 * WHY NOT INFER IT FROM `StrengthCap`. Cripple, Weaken and Necrosis all carry
	 * one and Necrosis's strength is not moving any stat at all, so the cap
	 * answers a different question and using it here would be true today by
	 * coincidence.
	 *
	 * A PROPORTION IS NOT CLAMPED TO THE STAT'S OWN VALUE, which is the whole
	 * reason the two cannot share one path. Subtracting points stops at zero, so
	 * `ApplyNamedEffect` clamps the figure to what the target holds, and
	 * subtracting a clamped figure reduces the stat by
	 * `min(Strength, Current) / Current`. **That equals the intended
	 * `Strength / 100` only when the stat happens to be exactly 100.**
	 *
	 * NO ENEMY'S ATTACK DAMAGE IS ANYWHERE NEAR 100. The eight designed figures
	 * run from 9 to 42, so Weaken's 20 would take an Imp at 9 and a Hellhound at
	 * 19 to ZERO damage, and a Gatekeeper at 42 down by 48%. It would be
	 * strongest against the weakest creature, and at the 80 cap it would take
	 * every one of them to zero -- which the design forbids in as many words:
	 * "an enemy that deals no damage is harmless, which is a stun by another
	 * name".
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect")
	FString MovesStatBy;
};

/**
 * A gem and its value at each of the eight rarity tiers. Source: Gems.
 *
 * All eight tiers have a value. In the sheet the Everyday value is written into
 * the effect text -- "10% chance to apply void splinter" means Everyday is 10%
 * -- and the seven numeric columns continue the series from there. The generator
 * extracts it, so all eight arrive here as numbers.
 *
 * Values are fractions: 0.3 is 30%.
 */
USTRUCT(BlueprintType)
struct FCataclysmGemRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gem")
	FString GemName;

	/** States the Everyday value in prose; also carried as Everyday below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gem")
	FString Effect;

	/** "Attack", "Defense" and so on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gem")
	FString GemType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gem") float Everyday = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gem") float Quality = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gem") float Superb = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gem") float Masterful = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gem") float Legendary = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gem") float Mythical = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gem") float Ascendant = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gem") float Cataclysmic = 0.0f;

	/**
	 * The stat the gem's modifier goes to, as `UCataclysmPlayerClassStats` names stats: "max_health", "poison_chance".
	 * The Gems sheet's Stat column, ruled 2026-11-21 (issue #46, slice G1).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gem")
	FString Stat;

	/** "flat" or "increased": the bucket the sheet value goes into (`UCataclysmGems::BucketNamed`). Slice G1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gem")
	FString ValueKind;
};

/**
 * How a city upgrade tier value should be read.
 *
 * The source sheet has no column saying which kind a cell is; the generator
 * infers it from the cell's notation and the effect text. See parse_tier in
 * tools/generate_datatables.py.
 */
UENUM(BlueprintType)
enum class ECataclysmTierValueKind : uint8
{
	/** Empty cell: the upgrade has no value at this tier. */
	None			UMETA(DisplayName = "None"),

	/** A percentage increase, stored as a fraction. 0.3 means 30%. */
	Percent			UMETA(DisplayName = "Percent"),

	/** A flat improvement in whatever unit the effect names: days, floors,
	 *  a count of dungeons. */
	Flat			UMETA(DisplayName = "Flat"),

	/** Multiplies the effect. 3 means three times. */
	Multiplier		UMETA(DisplayName = "Multiplier"),

	/** Two values at once. The effect reads "every X days ... Y%", and the tier
	 *  improves both: IntervalDays falls and Value rises. */
	IntervalPercent	UMETA(DisplayName = "Interval and Percent"),
};

/**
 * One city upgrade and its tier 2 and tier 3 scaling. Source: City Upgrades.
 *
 * Each tier carries the raw cell text alongside the parsed values, so nothing is
 * lost if the generator's inference is ever wrong for a row.
 */
USTRUCT(BlueprintType)
struct FCataclysmCityUpgradeRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Architect, Explorer, Treasurer or Artisan. Empty when undecided; see
	 *  BranchUndecided. The trailing asterisk used in the source sheet is
	 *  stripped here and carried as IsOneTimeUse instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade")
	FString Branch;

	/** True for the one upgrade whose branch has not been chosen yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade")
	bool BranchUndecided = false;

	/**
	 * Fires once and is spent, rather than being a standing improvement.
	 *
	 * These do not scale, so their tier fields are usually empty. The one
	 * upgrade with no branch is the extreme case: no tiers at all, and intended
	 * as a last resort rather than a city improvement.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade")
	bool IsOneTimeUse = false;

	/**
	 * What the upgrade does, in words. Also tier 1's raw cell.
	 *
	 * THE SOURCE SHEET'S `Tier 1` COLUMN IS THIS SENTENCE. Tiers 2 and 3 are
	 * bare numbers in columns of their own, so they carry a Raw field; tier 1's
	 * source is this, which is why there is no Tier1Raw to duplicate it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade")
	FString Effect;

	/**
	 * What the upgrade is worth when first bought, read out of Effect.
	 *
	 * WITHOUT THESE THREE, AN UPGRADE'S STARTING MAGNITUDE WAS UNREADABLE. The
	 * sheet publishes what tier 2 and tier 3 improve a number to and never
	 * published what the number starts at, because tier 1 was only ever an
	 * English sentence. Issue #1262; parse_tier_one in
	 * tools/generate_datatables.py does the reading.
	 *
	 * EMPTY ON A ROW WITH NO TIER LADDER AT ALL, which today is the one
	 * unbranched upgrade. Its sentence states two magnitudes, one of them the
	 * word "half", so no single number describes it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Tier 1")
	FString Tier1Kind;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Tier 1")
	float Tier1Value = 0.0f;

	/** Only meaningful when Tier1Kind is IntervalPercent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Tier 1")
	float Tier1IntervalDays = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Tier 2")
	FString Tier2Raw;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Tier 2")
	FString Tier2Kind;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Tier 2")
	float Tier2Value = 0.0f;

	/** Only meaningful when Tier2Kind is IntervalPercent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Tier 2")
	float Tier2IntervalDays = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Tier 3")
	FString Tier3Raw;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Tier 3")
	FString Tier3Kind;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Tier 3")
	float Tier3Value = 0.0f;

	/** Only meaningful when Tier3Kind is IntervalPercent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Tier 3")
	float Tier3IntervalDays = 0.0f;

	/**
	 * Gold to buy it at upgrade tier 1, at difficulty tier 1. Issue #2742's second slice, ruled 2026-11-18 (G4).
	 *
	 * THE PRICE A CITY IS CHARGED IS THIS SCALED TO THE RUN'S DIFFICULTY TIER, by the Gold sheet's pile column:
	 * `UCataclysmCityUpgradeMapping::PriceFor`. Nought on the one row with no tier ladder, which is not built.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Gold")
	int32 Tier1Gold = 0;

	/** The same at upgrade tier 2. NOT READ: nothing raises a bought upgrade above tier 1 (issue #1265). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Gold")
	int32 Tier2Gold = 0;

	/** The same at upgrade tier 3. Not read, for the same reason. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "City Upgrade|Gold")
	int32 Tier3Gold = 0;
};

/**
 * One item base within a slot, and what it inherently grants. Source: Item Bases.
 *
 * THE IMPLICIT BELONGS TO THE BASE, NOT THE SLOT. A chest built for armour and
 * one built for evasion are different bases in the same slot, and choosing
 * between them is a defensive layer committed to before any affix is involved.
 *
 * VALUES ARE THE STATED ONES: the fully upgraded (+10) figures the design
 * document quotes. For a two-handed weapon that is the figure BEFORE the
 * two-handed multiplier doubles it, so a Greatsword reads 78 here and supplies
 * 156 in play. Anything reading these must apply ValueMultiplier itself; see
 * TWO_HANDED_MULTIPLIER in sim/cataclysm_sim/affixes.py for why it is 2.
 */
USTRUCT(BlueprintType)
struct FCataclysmItemBaseRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base")
	FString BaseName;

	/** Head, Chest, Shoulders, Gloves, Pants, Boots, Belt, Ring, Necklace,
	 *  Relic or Weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base")
	FString Slot;

	/** 1 or 2 for a weapon, 0 for anything else. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base|Weapon")
	int32 Hands = 0;

	/** Piercing, Slashing, Blunt or Magic. Empty for anything but a weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base|Weapon")
	FString SubType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base|Weapon")
	FString WeaponType;

	/** THE MOST damage types this weapon can ever hold, not how many it holds.
	 *  Four for a one-hander, eight for a two-hander. How many a particular
	 *  weapon holds, and which ones, is rolled when the item drops, from one up
	 *  to the lower of this number and the difficulty tier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base|Weapon")
	int32 MaxDamageTypes = 0;

	/**
	 * How many cells wide and high the piece is in the carried bag.
	 *
	 * From the footprint table in `docs/Inventory_Screen_Design.md`, which
	 * #854 settled: a ring is 1 by 1, a chest 2 by 3, a two-handed weapon 2 by
	 * 6. Issue #855.
	 *
	 * EVERY BASE HAS ONE, and tools/generate_datatables.py refuses to write
	 * the file if any is missing or below one. A zero would read as a piece
	 * that takes no room rather than as a base somebody forgot.
	 *
	 * NOTHING READS THESE YET. The carried bag is still a flat array of 48
	 * slots where every item takes one, and rebuilding it to pack rectangles
	 * is the rest of #855. These are the data that has to exist first.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base")
	int32 CellsWide = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base")
	int32 CellsHigh = 1;

	/**
	 * Attacks per second before any increase. Zero on anything that is not a
	 * weapon.
	 *
	 * The design document says the equipped weapon is where this base comes
	 * from. Without it every increased attack speed affix in the game multiplies
	 * zero and is worth nothing, which was issue #120.
	 *
	 * DELIBERATELY NOT AN IMPLICIT. A two-handed weapon doubles every implicit
	 * it carries, which is correct for damage and would be nonsense here: a
	 * Greatsword would swing twice as fast as a Sword. Path of Exile and Last
	 * Epoch both treat a weapon's rate as an intrinsic property listed apart
	 * from its modifiers.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base|Weapon")
	float AttackSpeed = 0.0f;

	/**
	 * The basic attack's shape -- "Strike" for a melee weapon, "Projectile" for a
	 * ranged one -- with that shape's parameters in the cell beside it.
	 *
	 * THE BASIC ATTACK LIVES ON THE WEAPON, NOT IN THE SKILL MATRIX. Every other
	 * slot names a designed skill per weapon type AND damage type, which is what
	 * the 398 rows of game/Data/WeaponSkills.csv are. The basic attack does not
	 * vary by damage type -- the design document calls it weapon damage itself --
	 * so it sits here as 13 entries rather than 75 near-identical matrix rows.
	 * Decided 2026-08-15 on issue #524, and putting it here keeps the design
	 * document's statement that the matrix holds one skill per NON-BASIC slot
	 * true.
	 *
	 * EMPTY ON A WEAPON THAT GRANTS NO ATTACK DAMAGE, which is the Shield: there
	 * is no hit to compose from it. Issue #619. tools/generate_datatables.py
	 * refuses both mistakes that matter -- an armed weapon with no basic attack,
	 * and an unarmed one that states one.
	 *
	 * NO RIDERS IN THE PARAMETERS. A basic attack is 100% weapon damage and
	 * nothing else, which is what makes it the anchor every other slot's
	 * percentage is measured against. A burn or a patch of ground here would move
	 * the anchor and quietly change what every other slot's percentage means.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base|Weapon")
	FString BasicShape;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base|Weapon")
	FString BasicShapeParams;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base") FString Implicit1Stat;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base") FString Implicit1Kind;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base") float Implicit1Value = 0.0f;

	/** Empty when the base grants only one implicit, which most do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base") FString Implicit2Stat;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base") FString Implicit2Kind;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base") float Implicit2Value = 0.0f;

	/**
	 * Each implicit's value on an un-upgraded piece, a whole number. Zero for an
	 * implicit the base does not have.
	 *
	 * WHAT THE GAME UPGRADES, since issue #2883 (D9 of the approved proposal;
	 * the owner, 2026-11-24: "Approve as written (Recommended)"). It is the
	 * stated +10 figure above over 2.5, rounded half up, at least 1, and
	 * UCataclysmItemValues::ImplicitValue upgrades it the way an affix's range
	 * is upgraded, so an implicit is a whole number at every level. The +10
	 * figure stays as the design's statement of the top; the game no longer
	 * divides it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base") int32 Implicit1AtZero = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Base") int32 Implicit2AtZero = 0;
};

/**
 * Which mesh is drawn in the hand for one weapon base. Source: Weapon Meshes.
 *
 * WHY THIS IS A TABLE OF ITS OWN AND NOT COLUMNS ON FCataclysmItemBaseRow.
 * Issue #1125. A mesh path is an art binding rather than a design decision: it
 * changes when the art changes and says nothing about how the weapon plays.
 * Keeping third-party asset paths out of the design's own sheet means a new
 * weapons pack moves one table instead of editing the design. This is the same
 * shape and the same reasoning as FCataclysmElementVisualRow.
 *
 * THE ROW NAME IS THE ITEM BASE'S ROW NAME, so `FCataclysmItem::Base` finds the
 * mesh with one lookup and no translation. Both are built by the same
 * `row_name("Weapon", name)` in tools/generate_datatables.py, and
 * tools/tests/test_a_weapon_is_drawn_in_the_hand.py holds the two tables to
 * each other.
 */
USTRUCT(BlueprintType)
struct FCataclysmWeaponMeshRow : public FTableRowBase
{
	GENERATED_BODY()

	/** The base's readable name, for a log line that a person can act on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Mesh")
	FString BaseName;

	/**
	 * The static mesh to draw, or empty to draw nothing.
	 *
	 * EMPTY IS A DECISION AND NOT AN OMISSION. The generator refuses a blank
	 * cell in the workbook: a base that should draw nothing writes the word
	 * "None" there, and only then does this arrive empty. The Fist is the
	 * designed case, because unarmed should show no weapon. The Wand and the
	 * Whip are here because the weapons pack has nothing suitable, which is a
	 * gap in the art rather than a decision about the design.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Mesh")
	FString Mesh;

	/**
	 * What to multiply the mesh by when drawing it. 1 draws it as authored.
	 *
	 * IT EXISTS BECAUSE THE PACK HAS NO TWO-HANDED MELEE WEAPON. Measured on
	 * 2026-09-01: the three swords are 84 to 93 cm, the axe 91 and the mace 83,
	 * against a character 180.5 cm tall, so all of them are one-handed sizes.
	 * Only the spear at 244 cm and the staff at 106 are two-handed as authored.
	 * The Greatsword, Greataxe and Warhammer therefore draw a one-handed mesh
	 * scaled up.
	 *
	 * A JUDGEMENT, AND IN THE DATA SO IT COSTS NO REBUILD TO CHANGE. Uniform
	 * scaling thickens the grip as well as lengthening the blade, so the figures
	 * are deliberately short of what the real weapons' proportions would ask
	 * for. They are expected to be tuned by looking at the game.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Mesh")
	float Scale = 1.0f;

	/**
	 * The point of the mesh the hand holds, in centimetres along the mesh's own
	 * axes and before `Scale`. All three nought hold the mesh at its origin.
	 *
	 * WHY IT EXISTS. The owner, 2026-11-27: "he's holding the greatsword by the
	 * tip.. instead of the handle". The hand socket holds a mesh's origin, and
	 * the pack's swords and dagger put their origin at the blade's tip. Measured
	 * from each mesh's own vertices on 2026-11-27; game/docs/weapon-source-assets.md
	 * has the figures. `UCataclysmWeaponMeshes::GripFor` puts this point on the
	 * socket.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Mesh")
	float GripX = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Mesh")
	float GripY = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Mesh")
	float GripZ = 0.0f;

	/**
	 * How the mesh is turned about its grip point, in degrees. 180 of roll turns
	 * a mesh whose blade runs from the hand toward -Z so that it runs toward +Z,
	 * the way every mesh held as authored points.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Mesh")
	float GripPitch = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Mesh")
	float GripYaw = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Mesh")
	float GripRoll = 0.0f;

	/**
	 * How many times as thick the mesh is drawn in the hand ACROSS ITS LENGTH, which lies along the mesh's Z; its length stays. 1 draws it as authored.
	 *
	 * THE PACK'S SPEAR IS 244 cm LONG AND AS THIN AS A FINGER, and from the game's camera its shaft was a hair (the films of War's Spear, 2026-12-30).
	 * A grip that lies on the mesh's own Z is not moved by it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Mesh")
	float Thickness = 1.0f;
};

/**
 * One rollable affix. Source: Affixes.
 *
 * FOUR KINDS SHARE ONE TABLE, distinguished by AffixKind, because they are one
 * pool as far as a drop is concerned:
 *
 *   Stat        one stat, flat or increased, worth TopValue at tier 7
 *   Resistance  a family covering Breadth damage types at TopValue each
 *   Ailment     a TopValue% chance to apply Ailment, which Gem also applies
 *   Hybrid      HybridPart1 and HybridPart2 at a reduced share each
 *
 * Fields that do not apply to a kind are empty or zero. That is deliberate
 * rather than untidy: splitting into four tables would mean a drop had to roll
 * against four pools and know their relative weights.
 *
 * PREFIXES AND SUFFIXES ARE SEPARATE POOLS, two of each per piece. A stat that
 * appears as a prefix never appears as a suffix, which is what stops one item
 * carrying four of whatever is strongest.
 */
USTRUCT(BlueprintType)
struct FCataclysmAffixRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	FString AffixName;

	/** "Stat", "Resistance", "Ailment" or "Hybrid". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	FString AffixKind;

	/** "prefix" or "suffix". Two of each per piece, from separate pools. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	FString Position;

	/** The character sheet stat this grants. Empty for Resistance and Hybrid. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	FString Stat;

	/** "flat" or "increased", deciding which bucket of the stat pipeline this
	 *  enters. An affix is never a "more" multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	FString ValueKind;

	/** The tier 7 value at gear level +10. Lower tiers are N/7 of it, and every
	 *  tier is a range reaching 25% below its top. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	float TopValue = 0.0f;

	/** The worst value a player can be handed: tier 1, the bottom of the
	 *  roll band, on an un-upgraded piece. Zero means none was stated.
	 *
	 *  DERIVED FROM THE TOP UNTIL 2026-09-04, as tier 1's share times the
	 *  bottom of the band times an un-upgraded piece, which comes to
	 *  exactly a tenth of the top for every affix in the game. On an affix
	 *  whose top is itself small that made the bottom of the ladder
	 *  worthless: flat evasion's worst roll was 0.40% evasion on a
	 *  character who had none. Issue #1230.
	 *
	 *  ZERO LEAVES AN AFFIX EXACTLY AS IT WAS. UCataclysmItemValues::
	 *  AffixValue derives the same tenth when none is stated, and the
	 *  remap it applies is the identity at that value, so an affix with no
	 *  floor here produces the number it always did.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	float Floor = 0.0f;

	/** How many damage types a Resistance family covers: 1, 2 or all 8. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	int32 Breadth = 0;

	/** Which effect an Ailment affix applies. Empty for the other kinds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	FString Ailment;

	/** The gem that applies the same effect, and more strongly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	FString Gem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix") FString HybridPart1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix") FString HybridPart2;

	/** Comma-separated slot names. Every one is checked at generation time
	 *  against the slots the item bases actually occupy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	FString AllowedSlots;

	/** The word this affix gives an item's name, for a suffix only.
	 *
	 *  An item is called `<rarity> <base> of <word>`, and the word comes from
	 *  its own strongest suffix affix, so "of the Leech" says the piece really
	 *  carries life leech. The first word is the rarity, so a prefix has nowhere
	 *  in the name to appear and carries none. The generator refuses a suffix
	 *  without a word, a prefix with one, and two affixes sharing a word. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	FString NameWord;

	/** Whether the stat this grants is measured in percentage points.
	 *
	 *  A DIFFERENT QUESTION FROM ValueKind, which says which bucket of the
	 *  pipeline the modifier joins. A flat addition to a stat that is itself a
	 *  percentage is exactly the case that printed no percent sign, so
	 *  "+0.2 to life leech" did not say whether that was 0.2 per cent or 0.2
	 *  health. Issue #1224.
	 *
	 *  IT IS A FACT ABOUT THE STAT, NOT ABOUT THE AFFIX, and it is recorded per
	 *  row because the affix table is the only table that lists the stats.
	 *  `validate_affix_percent_agrees` in tools/generate_datatables.py refuses a
	 *  workbook where two rows granting one stat disagree, so the repetition
	 *  cannot drift. The item tool tip reads an IMPLICIT's answer out of these
	 *  rows too, which `validate_implicit_stats_have_an_affix` keeps possible.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix")
	bool Percent = false;

	/**
	 * THE SEVEN TIER RANGES ON AN UN-UPGRADED PIECE, whole numbers, tier 1
	 * first: T1Min to T1Max is everything a tier 1 roll can give at +0.
	 *
	 * WHAT AN AFFIX ROLLS, since issue #2883 (the owner, 2026-11-24: "Approve
	 * as written (Recommended)"). TopValue and Floor above are no longer read
	 * for a value; issue #2904 retires them. UCataclysmItemValues::AffixValue
	 * upgrades both ends of the tier's range, then the roll picks one of the
	 * whole numbers in it, each equally likely.
	 *
	 * tools/generate_datatables.py refuses a range that is not whole numbers of
	 * at least 1, a tier holding fewer than two values, and a tier starting at
	 * or below where the tier beneath it ends. All fourteen are zero on a
	 * Hybrid, whose halves are other rows carrying their own.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T1Min = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T1Max = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T2Min = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T2Max = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T3Min = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T3Max = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T4Min = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T4Max = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T5Min = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T5Max = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T6Min = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T6Max = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T7Min = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix|Tiers") int32 T7Max = 0;

	/** A tier's range at +0, tier clamped to 1..7. Zero to zero on a Hybrid. */
	void TierRange(int32 Tier, int32& OutMin, int32& OutMax) const
	{
		const int32 Mins[7] = { T1Min, T2Min, T3Min, T4Min, T5Min, T6Min, T7Min };
		const int32 Maxes[7] = { T1Max, T2Max, T3Max, T4Max, T5Max, T6Max, T7Max };
		const int32 Index = FMath::Clamp(Tier, 1, 7) - 1;
		OutMin = Mins[Index];
		OutMax = Maxes[Index];
	}
};

/**
 * One of the eight gear rarities: how often it drops, and what a drop of it
 * arrives carrying. Source: Gear Rarity.
 *
 * THE ROW KEY IS THE RARITY'S OWN NAME, and it is also the name of the matching
 * ECataclysmRarity entry. That is deliberate and it is the whole join between
 * this table and the engine. A DataTable is a map with no inherent row order, so
 * the ladder has to come from somewhere: FCataclysmEnemyRarityRow carries a Step
 * column for exactly that reason. Gear rarity does not need one, because
 * ECataclysmRarity already states the order and RarityComposition in
 * CataclysmItem.cpp is already indexed by it. A second copy of the ladder here
 * would be a number to keep in step rather than a fact.
 *
 * `tools/tests/test_generated_loot_tables_match_the_model.py` asserts the eight
 * row names are exactly the eight enum entries, in order, so a renamed rarity
 * fails on a pull request rather than silently looking up nothing.
 *
 * RARITY IS STILL NOT A FIELD ON AN ITEM. This table says what a rarity means
 * for a DROP. What an item that already exists IS remains computed from what
 * it carries; see UCataclysmItemValues::RarityOf.
 */
USTRUCT(BlueprintType)
struct FCataclysmGearRarityRow : public FTableRowBase
{
	GENERATED_BODY()

	/** "Everyday" through "Cataclysmic". The same text as the row key, so the
	 *  table reads on its own without resolving the key against the enum. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear Rarity")
	FString Rarity;

	/** This rarity's share of every reachable rung when a drop rolls. Falls as
	 *  rarity rises: 15625 for Everyday down to 1 for Cataclysmic, summing to
	 *  25,531, so one drop in 25,531 is Cataclysmic with no magic find. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear Rarity")
	float DropWeight = 0.0f;

	/** The upgrade level a piece must be before it can be this rarity: +4 for
	 *  Legendary, +6 Mythical, +8 Ascendant, +10 Cataclysmic, and 0 for the four
	 *  below them.
	 *
	 *  A FLOOR ON A DROP, NOT A FILTER. A drop that rolls Legendary arrives at
	 *  +4 or better rather than being downgraded, which is what lets magic find
	 *  do its job at a low difficulty tier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear Rarity")
	int32 GearLevelGate = 0;

	/** The least Cataclysmic Residue a drop of this rarity carries. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear Rarity")
	float ResidueOnDropLowest = 0.0f;

	/** The most. The bands of neighbouring rarities overlap on purpose: a lucky
	 *  Superb piece arrives cheaper to improve than an unlucky Masterful one,
	 *  and residue is a cost rather than a reward. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear Rarity")
	float ResidueOnDropHighest = 0.0f;

	/**
	 * The colour an item of this rarity has its name drawn in.
	 *
	 * THIS IS HOW A PLAYER READS A RARITY OFF THE FLOOR. A drop is shown as its
	 * own name rather than as a model, so the colour is doing the work an item
	 * silhouette does in other games.
	 *
	 * LINEAR, CONVERTED FROM THE sRGB THE WORKBOOK HOLDS, the same way
	 * FCataclysmElementVisualRow's colours are. A colour picker shows sRGB and
	 * an FLinearColor is linear, so feeding the raw figures through would render
	 * a visibly different colour from the one that was chosen.
	 *
	 * COLOUR IS NOT ALLOWED TO BE THE ONLY CHANNEL. The Interface Colour section
	 * of docs/Cataclysm_GDD_v2.md requires the drop marker to differ by shape or
	 * motion as well, so that a player who cannot separate two hues can still
	 * separate two rarities.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear Rarity")
	FLinearColor Colour = FLinearColor::White;
};

/**
 * The most gem sockets a piece in one gear slot can have. Source: Item Sockets.
 *
 * TWO ROWS FOR A WEAPON, keyed Weapon_1H and Weapon_2H, because its maximum
 * depends on how many hands it takes: three for a one-hander and six for a
 * two-hander, so two one-handed weapons match one two-hander exactly. Every
 * other slot has one row and a Hands of 0, which is how the item base table
 * writes a non-weapon too.
 *
 * POTION SLOTS ARE NOT IN THIS TABLE. Four of them carry one socket each, but
 * they are consumables rather than gear and nothing rolls one as a drop. They
 * are the difference between the 41 sockets here and the 45 the design states
 * across all equipment.
 */
USTRUCT(BlueprintType)
struct FCataclysmItemSocketRow : public FTableRowBase
{
	GENERATED_BODY()

	/** "Head", "Chest", ... or "Weapon". Matches FCataclysmItemBaseRow::Slot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Sockets")
	FString Slot;

	/** 1 or 2 for a weapon, 0 for everything else. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Sockets")
	int32 Hands = 0;

	/** The ceiling, not the count. A drop rolls uniformly from no sockets up to
	 *  this, so a tier 1 Chest can arrive with all six and an Add Socket craft
	 *  has something to do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item Sockets")
	int32 MaxSockets = 0;
};

/**
 * How heavily one affix tier is weighted when a drop rolls an affix.
 * Source: Affix Tiers.
 *
 * EACH TIER IS HALF AS LIKELY AS THE ONE BELOW: 64, 32, 16, 8, 4, 2, 1. So a T7
 * affix is one in 127 at difficulty tier 8, where all seven are reachable, and
 * half of every affix that drops is a T1.
 *
 * WHICH TIERS ARE REACHABLE is a separate question, decided by the difficulty
 * tier plus one and capped at T7. This table only says how the reachable ones
 * are weighted against each other.
 *
 * AND CRAFTING HAS NO TIER GATE, which is why a rare high tier is not punishing:
 * a drop is the raw material and the Potency Crystal is how a build reaches T7.
 */
USTRUCT(BlueprintType)
struct FCataclysmAffixTierRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 1 to 7. Also the row key, written "T1" through "T7". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix Tier")
	int32 Tier = 0;

	/** This tier's share of every reachable tier's weight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affix Tier")
	float DropWeight = 0.0f;
};

/**
 * One class's value for one stat: its level 1 base and its per-level gain.
 * Source: Class Stats.
 *
 * THE DEFAULT LINE IS A ROW SET, NOT A SPECIAL CASE. A class named "Default"
 * carries the stat line every class inherits, and each real class overrides only
 * the stats that express its identity. There are 33 stats and 24 classes
 * planned, so writing every class out in full would be 792 rows of which almost
 * all would repeat.
 *
 * That shape is also what the design means by a class: the three War trees each
 * commit to three or four stats and ignore the rest, so a class is defined as
 * much by what it refuses as by what it takes.
 *
 * Resolve a class's value for a stat by looking for that class's row, then the
 * Default row, then zero. UCataclysmClassStats does it.
 */
USTRUCT(BlueprintType)
struct FCataclysmClassStatRow : public FTableRowBase
{
	GENERATED_BODY()

	/** "Default", or a class name such as "Ravager". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class Stats")
	FString ClassName;

	/** A character sheet stat name, such as "max_health". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class Stats")
	FString Stat;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class Stats")
	float Base = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class Stats")
	float PerLevel = 0.0f;
};

/**
 * One minion type's own stat block. Source: Minion Types.
 *
 * A MINION IS NOT A PERCENTAGE OF ITS SUMMONER. Each named type carries its own
 * health, damage, attack interval, movement, reach and threat, and the summoner's
 * LEVEL is the only thing that raises them. Gear does not cross unless a modifier
 * names minions.
 *
 * WHY THIS IS A TABLE AND NOT NUMBERS IN THE SKILL ROW. Two skills can produce
 * the same creature -- Summon Imp and Open the Rift both make a lesser imp -- so
 * numbers held on the skill would exist twice and drift apart. One skill can also
 * produce two kinds, as Iron Fortress deploys ballistae and spike traps, which a
 * flat list of skill parameters cannot express at all. A skill decides how many,
 * how often and how long; this decides what the thing is.
 *
 * Health and damage read Base + PerLevel * SummonerLevel, the same shape
 * FCataclysmClassStatRow uses for character stats.
 */
USTRUCT(BlueprintType)
struct FCataclysmMinionTypeRow : public FTableRowBase
{
	GENERATED_BODY()

	/** "Creature" or "Machine". Decides which attribute scales its damage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	FString Family;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	float BaseHealth = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	float HealthPerLevel = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	float BaseDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	float DamagePerLevel = 0.0f;

	/**
	 * What this kind's death explodes for, as a share of its own blow.
	 *
	 * THE OWNER'S FIGURE OF 2026-09-17, three of the minion's own blows for
	 * every type. Until then an explosion was 150% of the SUMMONER'S weapon
	 * damage, through the Special slot, which the owner ruled a bug: a
	 * minion's blow carries the minion's own numbers and not its summoner's.
	 *
	 * ZERO MEANS THIS KIND LEAVES NO EXPLOSION. `ACataclysmMinion::Explode`
	 * refuses a damage of nothing, so a type saying zero simply never bursts.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	float ExplosionPercentOfOwnDamage = 0.0f;

	/** Seconds between this minion's attacks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	float AttackIntervalSeconds = 0.0f;

	/** Metres per second, matching movement_speed on the character sheet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	float MoveSpeed = 0.0f;

	/**
	 * How much attention this minion draws, as a percentage. A turret sits near
	 * zero and an imp at 100.
	 *
	 * WHAT READS IT, AND IT IS TWO THINGS, NOT A WEIGHT ON EVERY CHOICE. The
	 * owner's decision of 2026-11-01, issue #2553: "Nearest; threat 0 untargeted".
	 *  - NOUGHT: no creature's search for the nearest seeks this minion.
	 *    `ACataclysmMinion::Spawn` sets `bDrawsNoAttention`, and
	 *    `UCataclysmTargetCandidates::NearestHostile` passes over it. Area blows
	 *    still hurt it. Today the Spike Trap's and the Skill Trap's.
	 *  - ABOVE NOUGHT: it weighs nothing in an ordinary choice, which is the
	 *    nearest by distance alone. Behind the Veil ranks a summoner's minions by
	 *    it (`UCataclysmCommand::MinionDrawingEnemyFrom`), and that is its only
	 *    reader. Drawing an enemy onto a minion otherwise is a taunt's work.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	float ThreatPercent = 0.0f;

	/** How far it can hit, in centimetres. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	float ReachCm = 0.0f;

	/** How far it notices an enemy, in centimetres. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	float NoticeRadiusCm = 0.0f;

	/**
	 * "Nearest" or "Furthest". The Ballista's says "Furthest", and it takes the furthest enemy within its reach:
	 * `ACataclysmMinion::Spawn` reads this into `bTargetsTheFurthest`, anything else being nearest, and
	 * `ACataclysmEnemyController::ChooseTarget` asks `ACataclysmMinion::FurthestWithinReach` after a taunt, a Quarry
	 * mark and the gadgets' most-health row. Nothing read it until issues #2397 and #1712.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	FString TargetMode;

	/**
	 * What this minion answers to, comma separated. Every row carries
	 * Type.Minion, exactly one of Minion.Creature or Minion.Machine, and
	 * whatever narrower tags describe how it fights.
	 *
	 * SCALING IS LOOKED UP BY TAG, not written here. FCataclysmMinionScalingRow
	 * says what one point of an attribute grants a minion carrying a tag, so a
	 * minion can answer to more than one attribute and to more than one stat
	 * without this row changing shape.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	FString Tags;

	/**
	 * How fast this minion's ordinary shot flies, as a bolt, in centimetres a second. NOUGHT, OR AN EMPTY CELL, IS A
	 * BLOW THAT LANDS AT ONCE, as every minion's did before Ballista's fan (WAR-SPR-S-1, 2026-12-10). The Ballista's, the
	 * Bolt Turret's and the Skeletal Mage's rows state one; any family may, since 2026-12-16.
	 * `ACataclysmMinion::Spawn` reads it into `ACataclysmMinion::BoltSpeedCmPerSecond`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Types")
	float BoltSpeedCmPerSecond = 0.0f;
};

/**
 * What one point of an attribute grants a minion carrying a tag.
 * Source: Minion Scaling.
 *
 * WHY NOT ROWS IN THE ATTRIBUTES TABLE. That one is (attribute, stat, percent
 * per point) with no tag, and everything reading it sums every attribute that
 * names a stat. One shared "minion damage" entry would let a summoner's Agility
 * raise a summoned creature, which the design forbids: the attribute is declared
 * per minion type. The tag is what makes the scoping real.
 *
 * It is the same shape a tag-scoped modifier already uses -- a stat, an amount,
 * and the tags it requires -- so the minion gear affixes need no new machinery.
 */
USTRUCT(BlueprintType)
struct FCataclysmMinionScalingRow : public FTableRowBase
{
	GENERATED_BODY()

	/** A primary attribute name, such as "spirit". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Scaling")
	FString Attribute;

	/** Only minions carrying this tag are raised by it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Scaling")
	FString RequiresTag;

	/** Which of the minion's own stats this raises: "damage" or "health". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Scaling")
	FString Stat;

	/** Percent per point. 1.0 means 100 points doubles the stat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minion Scaling")
	float PercentPerPoint = 0.0f;
};

/**
 * What one point of an attribute is worth. Source: Attributes.
 *
 * ATTRIBUTES ONLY EVER SCALE. A point adds to a stat's sum of increases and the
 * sum multiplies the base, so a point does nothing on a stat with no base. That
 * is the design working rather than failing: it is why a class that wants to
 * scale a stat with attributes has to be given a base for it first.
 *
 * Values are PERCENT PER POINT, matching the stat pipeline: Vitality reads 2,
 * meaning 60 points of it contribute 120 percentage points of increase.
 */
USTRUCT(BlueprintType)
struct FCataclysmAttributeEffectRow : public FTableRowBase
{
	GENERATED_BODY()

	/** One of the eight: Agility, Ferocity, Constitution, Vitality, Mind,
	 *  Spirit, Efficacy or Luck. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attributes")
	FString Attribute;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attributes")
	FString Stat;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attributes")
	float PercentPerPoint = 0.0f;
};

/**
 * What a skill in one of the seven slots is worth, waits, and costs.
 * Source: Skill Slots.
 *
 * PER SLOT RATHER THAN PER SKILL, and that is deliberate. No designed skill
 * states its own cooldown or mana cost, so a column on the Weapon Skills sheet
 * would be 77 copies of seven values. A skill states its own figure only when
 * it differs, which is what Skull Splitter does at 500% weapon damage.
 *
 * WHY IT EXISTS AT ALL. These numbers lived only in the Python model, where
 * nothing in the game could reach them, so no ability could honour a cooldown
 * or a cost. Meanwhile the design already had a cooldown reduction formula, an
 * attribute scaling it, an affix granting it and 41 enchantments mentioning it,
 * all dividing zero. That is issue #155.
 *
 * MANA COST IS QUOTED AT LEVEL 100, as every other figure in this project is,
 * and scales down with character level along the default mana progression. It
 * is the same number for every class, which is what makes a larger mana pool
 * buy more casts rather than a proportionally larger price per cast.
 */
USTRUCT(BlueprintType)
struct FCataclysmSkillSlotRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Basic, Heavy, Special, Support, Aura, Ultimate or Movement. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Slot")
	FString Slot;

	/** Percent of weapon damage one use deals. For the Aura, per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Slot")
	float DamagePercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Slot")
	float DamageLowest = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Slot")
	float DamageHighest = 0.0f;

	/** Seconds before the skill can be used again, before any reduction.
	 *  Zero only for the Basic Attack, which is automatic, and the Aura,
	 *  which is a toggle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Slot")
	float Cooldown = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Slot")
	float CooldownLowest = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Slot")
	float CooldownHighest = 0.0f;

	/** Mana one use costs at level 100. The Aura's is nought since 2026-11-27: switching it on is free. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Slot")
	float ManaCost = 0.0f;

	/**
	 * The PERCENT of its holder's maximum mana a skill of this slot holds while it is on, at skill level 1. 25 on the
	 * Aura and nought elsewhere. Points of mana, 50, until 2026-12-21 (issue #3021, the owner's "% of your maximum
	 * mana"). Reserved since 2026-11-27 under the owner's choice "Reserve, don't drain"; until then the
	 * Aura drained 20 mana a second. Lowered by the skill's own level and the holder's reductions
	 * (`UCataclysmCommand::ManaReserveFor`).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Slot")
	float ManaReserved = 0.0f;

	/** Mana restored per hit, at level 100. Only the Basic Attack has any:
	 *  it is automatic, so this is income for being in a fight rather than a
	 *  generator the player has to press. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Slot")
	float ManaOnHit = 0.0f;

	/** Fervour one use costs, on top of its mana. Issue #1478: the Ultimate
	 *  slot costs 50, ruled 2026-09-09, and no other slot costs any. Not
	 *  scaled by level: the ruling states one number. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Slot")
	float FervourCost = 0.0f;

	/**
	 * The time one use of a skill of this slot takes, as a multiple of its weapon's swing, when its row states none.
	 * Ruled 2026-12-16: the Heavy 1.5, which has no cooldown since then; every other slot 1, one swing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Slot", meta = (DataTableImportOptional))
	float UseTime = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Slot")
	FString Note;
};

/**
 * One forge operation: what it consumes, its residue, its base days and its base gold. Source: Crafting, the
 * operations table under its own header row "Action". Issue #2830, slice G7 of the gems work.
 *
 * READ BY `UCataclysmForge::BaseGoldOf` for the operations the forge has built. Base Days and CR Impact are prose in
 * the sheet ("1 day per tier. (Max of 10)", "25 CR per tier") and stay prose here; the forge holds the rules they state,
 * and `tools/tests` holds the two together.
 */
USTRUCT(BlueprintType)
struct FCataclysmForgeOperationRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Forge") FString Action;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Forge") FString Materials;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Forge") FString CRImpact;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Forge") FString BaseDays;

	/**
	 * The gold the operation costs at difficulty tier 1 before the residue multiplier: the sheet's Gold Per Craft Day
	 * times its base days (at least once), or once for each tier where its days are "per tier"; the Combine row's is the
	 * lowest rung's price. Checked against that one cell when it is generated.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Forge") float BaseGold = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Forge") FString Note;
};

/** A crafting material. Source: Crafting. */
USTRUCT(BlueprintType)
struct FCataclysmCraftingMaterialRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting") FString MaterialName;

	/**
	 * Which material tier this belongs to, 1 to 5, or 0 for a crafting action.
	 *
	 * THE CRAFTING SHEET HOLDS TWO KINDS OF ROW. Twenty-seven are materials a
	 * player can hold and the rest are actions a player can take -- "Reroll
	 * Affix Value", "Add Socket" -- which have no tier because they are not
	 * things that drop. Zero is what says so, and it is what stops a drop
	 * rolling an action.
	 *
	 * READ OFF TierAndSource AT GENERATION rather than here. That cell is prose
	 * -- "Tier 3 (Rare). Drop from Dungeon Bosses/Elites." -- and the generator
	 * already parses it to check each tier's material count, so publishing the
	 * number costs nothing and saves the engine parsing English at runtime.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting") int32 Tier = 0;

	/**
	 * How far this stone upgrades a piece of gear, 1 to 10, or 0 for anything
	 * that is not an upgrade stone.
	 *
	 * THIS IS NOT THE TIER. The tier above is the rarity band the stone drops
	 * in; this is what it does when it is used. The ten stones were spread two
	 * to a band, so a band holds two different levels and neither number can be
	 * worked out from the other.
	 *
	 * READ OFF THE NAME AT GENERATION, like the tier and for the same reason.
	 * The stones are named "Upgrade Stone +1" through "+10", so the level is
	 * already stated and the engine would otherwise parse a name for every
	 * material that drops.
	 *
	 * WHAT READS IT: UCataclysmDropRoll::RollMaterial, which will not drop a
	 * stone above what the difficulty tier being played allows.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting") int32 UpgradeLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting") FString TierAndSource;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting") FString PrimaryUse;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting") FString Functions;

	/** Which cost the material affects, for example "Gold Cost Multiplier". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting") FString CRMetric;

	/** Written as a human-readable expression, for example "(CR / 50) + 1".
	 *  Not machine-evaluated; the Forge implementation must encode it in code. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting") FString Formula;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting") FString Outcome;
};

/**
 * What one damage type's effects look like. Source: Element Visuals.
 *
 * EIGHT ROWS INSTEAD OF EIGHT COPIES OF EVERY EFFECT. Section 5 of
 * docs/Niagara_Conventions.md is the reason this table exists: there are eight
 * effect shapes and eight damage types, and authoring one asset per pair is 64
 * assets that all have to be changed together. Authoring one asset per shape and
 * reading its colours from here is 8 assets and these 8 rows. A Niagara system
 * looks up the row for the damage type it was spawned with and takes its colours
 * from it, so nothing in the system knows which damage type it is drawing.
 *
 * THE ROW KEY IS THE TAG'S LEAF. `Element.Demonic` keys the row `Demonic`, so
 * anything holding the tag can reach the row with FGameplayTag::GetTagLeafName
 * and no second lookup table.
 *
 * THE COLOURS ARE LINEAR AND THE DESIGN DOCUMENT'S ARE sRGB. Section XIII of
 * docs/Cataclysm_GDD_v2.md writes `#FF7A2E` because that is what a colour picker
 * shows. tools/generate_datatables.py converts each one on the way into the CSV,
 * the same conversion ACataclysmTelegraphMarker::ResolveColour does with
 * FLinearColor::FromSRGBColor. Feeding a material the sRGB figures directly
 * renders a visibly different colour from the one that was designed.
 *
 * WHY THE SECONDARY IS NOT DECORATION. Each damage type's effects are seen most
 * often against that damage type's own environment -- Demonic effects on lava,
 * Celestial effects on gold. An effect coloured like its damage type is at its
 * least readable in the environment that damage type generates, so the dark
 * anchor is what carries the contrast when the primary matches the floor. The
 * design's rule behind both figures is that a world surface may not exceed 30%
 * brightness and an effect's primary may not fall below 60%.
 */
USTRUCT(BlueprintType)
struct FCataclysmElementVisualRow : public FTableRowBase
{
	GENERATED_BODY()

	/** One of the eight Element.* tags declared in
	 *  game/Config/Tags/CataclysmTags.ini. It is the key, and every declared
	 *  damage type has exactly one row: tools/generate_datatables.py refuses to
	 *  generate this table if one is missing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Element Visuals")
	FGameplayTag ElementTag;

	/**
	 * EVERY DEFAULT BELOW IS A VALUE THE TABLE NEVER CARRIES, deliberately.
	 *
	 * A CSV column whose name does not match a property imports as that
	 * property's default with no error at all, so a default equal to the real
	 * data makes a test asserting the real data vacuous. No designed primary is
	 * pure white, no designed secondary is pure black, and the generator refuses
	 * a scale of zero outright -- so a row showing any of these did not import,
	 * and Cataclysm.Data.ElementVisualsCarryTheDesignedValues says so.
	 */

	/** The hue the effect reads as. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Element Visuals")
	FLinearColor PrimaryColour = FLinearColor::White;

	/** The dark anchor that stays legible when the primary matches the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Element Visuals")
	FLinearColor SecondaryColour = FLinearColor::Black;

	/**
	 * How far above the system's own value the effect glows.
	 *
	 * Gameplay-critical effects break physically based rendering and ambient
	 * ones do not, and this column is where that break is quantified per damage
	 * type. All eight rows read 1.0 today, meaning the Niagara system's authored
	 * value is used unchanged; they are tuned once the first system exists.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Element Visuals")
	float EmissiveMultiplier = 0.0f;

	/** Denser for Pestilence, sparser for Void, once these are tuned. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Element Visuals")
	float SpawnRateScale = 0.0f;

	/** Fast for War, slow-drifting for Famine, once these are tuned. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Element Visuals")
	float VelocityScale = 0.0f;
};

/**
 * What KIND of creature an enemy is. Source: sim/cataclysm_sim/enemy_stats.py.
 *
 * NOT THE WORKBOOK, unlike every struct above. The enemy stat block is designed
 * in the simulation package, where its own self-checks live, and
 * tools/generate_datatables.py builds this table straight out of it. Editing
 * EnemyArchetypes.csv by hand achieves nothing: the next run overwrites it and
 * continuous integration fails in the meantime.
 *
 * TWO LAYERS, AND THEY OWN DIFFERENT THINGS. This struct is the profile, which
 * does not change with rarity: how fast the creature is, what it resists, how
 * often it crits, how wide its body is. FCataclysmEnemyRarityRow is the other
 * layer and scales magnitude only. A Legendary Imp is a bigger Imp; it is not a
 * different creature.
 *
 * THE THREE SHARE FIELDS ARE MULTIPLIERS ON A SCORE-SCALED BASE, not values. An
 * enemy's health is the encounter's Power Score times the rarity's HealthPerScore
 * times this archetype's HealthShare. A share is meaningless on its own, which is
 * why nothing here is a health figure.
 *
 * DISTANCES AND SPEEDS ARE IN METRES, as the model states them and as
 * ClassStats.csv already states the player's movement speed. Multiply by
 * ACataclysmPlayerCharacter's CentimetresPerMetre before giving one to the
 * movement component.
 *
 * ONE RESISTANCE FIGURE COVERS ALL EIGHT DAMAGE TYPES. That is deliberate and
 * the model's header explains it: player damage is adaptive, so a per-type enemy
 * profile changes no outcome. The PLAYER still has all eight defensively.
 */
USTRUCT(BlueprintType)
struct FCataclysmEnemyArchetypeRow : public FTableRowBase
{
	GENERATED_BODY()

	/** "Brute", "Imp", and so on. "Baseline" is not a creature anyone fights:
	 *  it exists so the rarity ladder can be read with every share at 1. Its
	 *  Role column says so. Do not spawn it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	FString ArchetypeName;

	/** The design document's own words for what this creature is for. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	FString Role;

	/** Which Cataclysm this enemy belongs to, and also the damage type it
	 *  deals, which decides which of the player's eight resistances applies
	 *  when it lands a hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	FString Cataclysm;

	/** Multiplier on the rarity's health per point of score. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	float HealthShare = 1.0f;

	/** Multiplier on the rarity's damage per point of score. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	float DamageShare = 1.0f;

	/** Multiplier on the rarity's armour per point of score. Zero means the
	 *  creature is unarmoured whatever its rarity, which is the Imp. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	float ArmorShare = 1.0f;

	/** Seconds between attacks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	float AttackIntervalSeconds = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	float CritChancePercent = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	float CritMultiplierPercent = 150.0f;

	/** How fast it moves before it has noticed the player. Zero is a creature
	 *  that never moves; none is designed so today (the Corrupted Sentinel was, until 2026-11-27). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	float MoveSpeedMetresPerSecond = 4.5f;

	/** How fast it moves once it has noticed the player. ZERO IS A SENTINEL
	 *  MEANING "the same as MoveSpeed", not a creature that stops when it sees
	 *  you. Every enemy but the Brute reads zero here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	float ChaseSpeedMetresPerSecond = 0.0f;

	/** Chance to avoid a direct attack outright. Direct attacks only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	float EvasionPercent = 0.0f;

	/** Energy shield as a fraction of this enemy's own health, so it scales
	 *  with rarity through health rather than carrying a figure of its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	float EnergyShieldFraction = 0.0f;

	/** How wide the creature is. It decides how many of a swarm can stand
	 *  around one player at once, which is the whole of the Imp's design. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	float BodyRadiusMetres = 0.48f;

	/** How fast it can turn on the spot. This, not footspeed, is what the
	 *  design means when it says a creature can be outmanoeuvred: a player
	 *  circling at the Brute's reach sweeps 223 degrees per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	float TurnRateDegreesPerSecond = 480.0f;

	/** Percent of all incoming damage resisted, whatever its type. Held below
	 *  70 by the model, because everything above the cap in
	 *  UCataclysmDamageCalculation::EffectiveResistance would change no outcome.
	 *
	 *  THAT IS NOT WHAT STOPS A CREATURE REACHING IMMUNITY, and this comment
	 *  used to say it was. The rule "no combination of defensive layers reaches
	 *  immunity" is about the combination, and armour at its own 75% cap times
	 *  resistance just under 70% already stops 92.5% of a hit with neither field
	 *  over its limit. The model checks the combination separately, against a
	 *  ceiling of what a geared player stops. See ENEMY_MITIGATION_CEILING in
	 *  sim/cataclysm_sim/enemy_stats.py. Issue #483. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Archetype")
	float ResistancePercent = 0.0f;
};

/**
 * How much of an encounter's Power Score each stat is worth, per rarity.
 * Source: sim/cataclysm_sim/enemy_stats.py, the same as the archetype table.
 *
 * RARITY SCALES MAGNITUDE AND NOTHING ELSE. Attack interval, criticals,
 * movement and resistance are on FCataclysmEnemyArchetypeRow instead, because
 * they say what kind of creature this is rather than how big it is.
 *
 * HOW TO READ ONE. An enemy's health is
 *
 *     Score * Rarity.HealthPerScore * Archetype.HealthShare
 *
 * and damage and armour follow the same shape. The multiplier is already raised
 * to the power of the rarity's step, so nothing needs an exponent at runtime.
 *
 * NOTE THE LIST IS SIX RARITIES WITH NO "Rare". It has Herald and Cataclysm
 * Boss, matching scoring.RARITY_WEIGHTS, which is authoritative. The design
 * document's older list is superseded; see issue #30.
 */
/**
 * What a kill of one enemy rarity drops. Source: Enemy Drops.
 *
 * THE ROW KEY IS THE SAME AS FCataclysmEnemyRarityRow's, so the two tables join
 * on it: "Common" through "Cataclysm_Boss". That one carries what the creature
 * IS -- how much health and damage its score buys -- and this one carries what
 * killing it gives.
 *
 * ITEMS DROP FROM ENEMIES RATHER THAN FROM FLOORS, decided by the project owner
 * on 2026-08-18. A floor's total is therefore whatever its enemies happened to
 * be, which the dungeon generator decides rather than this table.
 */
USTRUCT(BlueprintType)
struct FCataclysmEnemyDropRow : public FTableRowBase
{
	GENERATED_BODY()

	/** "Common", "Elite", "Legendary", "Herald", "Boss", "Cataclysm Boss". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Drops")
	FString EnemyRarity;

	/** How far above Common this rarity sits. 0 for Common, 5 for Cataclysm
	 *  Boss, matching the Step on FCataclysmEnemyRarityRow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Drops")
	int32 Step = 0;

	/**
	 * How many gear items this kill is EXPECTED to drop, before loot quantity.
	 *
	 * AN EXPECTED COUNT RATHER THAN A CHANCE, which matters at both ends. A
	 * chance cannot exceed one and a Cataclysm Boss drops six; and 0.08 for a
	 * Common enemy rounds to nothing, so the fraction is rolled as a probability
	 * instead. See UCataclysmDropRoll::RollDropCount. The column was halved on
	 * 2026-11-24 (issue #2853).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Drops")
	float GearDrops = 0.0f;

	/** The same, for crafting materials, which drop on a separate roll. Twice
	 *  the gear figure: a craft consumes a material and gear is kept. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Drops")
	float MaterialDrops = 0.0f;

	/**
	 * How much magic find this kill adds to its own drops, as an added
	 * percentage. It is ADDED to the player's own rather than multiplied by it.
	 *
	 * THIS IS HOW A RARER ENEMY DROPS BETTER GEAR. Expressing it as magic find
	 * means no new mechanic: the rarity cascade already multiplies every rung by
	 * magic find. A direct mapping was considered and has no form, because there
	 * are six enemy rarities and eight gear rarities.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Drops")
	float MagicFind = 0.0f;

	/**
	 * How many gold PILES this kill is expected to drop: an expected count, rolled as the two above are. Issue #2742.
	 *
	 * THE GEAR LADDER, ruled 2026-11-18 (G1) from the owner's words, "larger for rarer creatures ... as gear and
	 * materials drop today". How much a pile holds is `FCataclysmGoldRow`'s, by difficulty tier and floor, and not
	 * this rarity's. NEITHER LOOT QUANTITY NOR MAGIC FIND MOVES IT (G2): Diablo II and III keep gold apart from magic
	 * find, and the design has gold modifiers of its own.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Drops")
	float GoldDrops = 0.0f;

	/**
	 * How many gems this kill is expected to drop, before loot quantity: the gear column times the share
	 * `sim/analyse_gem_drops.py` measured (`loot.GEM_DROPS_PER_GEAR_DROP`). Issue #46, slice G5.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Drops")
	float GemDrops = 0.0f;
};

/**
 * How much a gold pile holds at one difficulty tier. Source: Gold. Issue #2742.
 *
 * A PILE ON FLOOR f HOLDS `GoldPerPile x (1 + MorePerFloor x (f - 1))`, times a spread of 0.8 to 1.2 rolled per pile
 * (`UCataclysmDropRoll::RollGoldPile`). So a deeper floor pays more, and depth and reward stay the same axis.
 *
 * EIGHT ROWS, ONE PER DIFFICULTY TIER, keyed "Tier_1" to "Tier_8". The tier scale 1, 3, 6, 10, 14, 19, 24, 30 is the
 * midpoints of the eight Power Score bands over tier 1's. Every figure is a judgement, ruled 2026-11-18 (G1).
 */
USTRUCT(BlueprintType)
struct FCataclysmGoldRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 1 to 8. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gold")
	int32 DifficultyTier = 0;

	/** A pile on floor 1 of a dungeon at this tier, before the spread. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gold")
	float GoldPerPile = 0.0f;

	/** The share of the floor 1 pile each floor deeper adds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gold")
	float MorePerFloor = 0.0f;
};

/**
 * How heavily one crafting material tier is weighted on a drop.
 * Source: Material Tiers.
 *
 * EACH TIER IS FOUR TIMES RARER THAN THE ONE BELOW: 256, 64, 16, 4, 1. So an
 * Extremely Rare material is one material drop in 341.
 *
 * NO DIFFICULTY TIER CAP, UNLIKE GEAR RARITY. The design gates gear rarity, gem
 * rarity, upgrade stones and weapon damage types on the difficulty tier and says
 * nothing about materials, so a shallow dungeon can produce an Extremely Rare
 * one. Rarely, and that is a windfall.
 */
USTRUCT(BlueprintType)
struct FCataclysmMaterialTierRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 1 to 5. Also the row key, written "T1" through "T5". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material Tier")
	int32 Tier = 0;

	/** "Common", "Uncommon", "Rare", "Very Rare", "Extremely Rare", as the
	 *  Crafting sheet names them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material Tier")
	FString TierName;

	/** This tier's share of every tier's weight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material Tier")
	float DropWeight = 0.0f;

	/**
	 * How many crafting materials share this tier.
	 *
	 * NOT DECORATION. How often a NAMED material drops is the tier's share
	 * divided by this, and Purified Essence -- the only thing that clears the
	 * Consumption Threshold -- is one of the five in the top tier, which puts
	 * it at one material drop in 1,705. 1,023 is what the weights above were
	 * chosen against, when three shared the top tier; the ten upgrade stones
	 * added on 2026-08-23 for issue #852 are what changed it.
	 *
	 * AND IT IS NO LONGER A SINGLE FIGURE, because two of those five are the +9
	 * and +10 stones and the difficulty tier caps which stones may drop. See
	 * UCataclysmDropRoll::RollMaterial, which works it through tier by tier.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material Tier")
	int32 Materials = 0;

	/**
	 * The colour this tier's name is drawn in on the dungeon floor.
	 *
	 * ITS OWN HUE FAMILY, NOT FIVE OF THE GEAR COLOURS. A material's name and a
	 * gear item's name lie on the same floor, so borrowing five of the eight
	 * gear rarity colours would put a Rare material and a Masterful sword on
	 * screen in the same blue. All five tiers sit in a cyan family the gear
	 * ramp does not use, which is how Path of Exile separates its currency from
	 * its equipment -- one tan for the whole category. Decided by the project
	 * owner on 2026-08-19; docs/DECISIONS.md carries the measurements.
	 *
	 * STATED AS sRGB IN THE WORKBOOK and converted to linear when
	 * game/Data/MaterialTiers.csv is generated, the same way the gear rarity
	 * colours and the damage-type colours are.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material Tier")
	FLinearColor Colour = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct FCataclysmEnemyRarityRow : public FTableRowBase
{
	GENERATED_BODY()

	/** "Common", "Elite", "Legendary", "Herald", "Boss", "Cataclysm Boss". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Rarity")
	FString RarityName;

	/** How far above Common this rarity sits. Common is 0, Cataclysm Boss 5.
	 *  Carried so the ladder's order survives into the engine: a DataTable is
	 *  a map and its rows have no inherent order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Rarity")
	int32 Step = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Rarity")
	float HealthPerScore = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Rarity")
	float DamagePerScore = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Rarity")
	float ArmorPerScore = 0.0f;

	/**
	 * How much bigger this rarity's body is than a Common one. Issue #849.
	 *
	 * NOT A SHARE OF ANYTHING, unlike the three figures above. Those are parts
	 * of an encounter's Power Score and have to be divided by Common's to give
	 * a multiplier; this one already is one, and Common is 1.
	 *
	 * A FIFTH BIGGER EACH STEP, so a Cataclysm Boss is 2.49 times a Common.
	 * `BODY_SCALE_PER_STEP` in `sim/cataclysm_sim/enemy_stats.py` states the
	 * rule and its comment carries the arithmetic against the dungeon's
	 * narrowest corridor. It was half as big again a step until issue #885:
	 * at 20% every rung fits that corridor, and at 50% the top one did not.
	 *
	 * DEFAULTS TO 1 AND NOT 0. A row that failed to load must leave a creature
	 * its own size rather than shrinking it to nothing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Rarity")
	float BodyScale = 1.0f;

	/**
	 * How common this rarity is among the enemies on one dungeon floor.
	 *
	 * A SHARE OF A FLOOR'S POPULATION, NOT AN INDEPENDENT CHANCE. The four that
	 * spawn sum to exactly 1: Common 0.59, Elite 0.2, Legendary 0.15, Herald 0.06.
	 *
	 * BOSS AND CATACLYSM BOSS ARE 0 AND ARE NOT ROLLED. Each is placed: a Boss at
	 * the exit of a floor that has one (issue #3047, ruled 2026-12-02), a
	 * Cataclysm Boss at the end of a Cataclysm dungeon.
	 *
	 * NOT THE DUNGEON SCORE'S WEIGHTS SINCE ISSUE #3047, though they keep the
	 * same danger: the Boss rung's 0.01 went to Herald and 0.01 came from Common,
	 * so a rolled creature's average rarity weight is unchanged. The score keeps
	 * the upstream mix (`UCataclysmEnemyScore::DungeonScoreWeightForStep`). From
	 * issue #508 until then the two were one set of numbers.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Rarity")
	float SpawnWeight = 0.0f;
};

/**
 * One node of one class passive tree.
 *
 * WHERE IT COMES FROM. `docs/Berserker_Class_Tree_Final.json` and its three
 * siblings, which are exported from `C:\Projects\PassiveTreeCreator` and are the
 * design. `tools/generate_datatables.py` turns all four into this one table, and
 * `tools/tests/test_class_passive_trees.py` checks the source files against the
 * design document's stated rules.
 *
 * WHY A ROW NAME IS A TREE AND A NODE TOGETHER. A node identifier is unique
 * only within its tree. Fourteen are shared by more than one of the four --
 * `capstone_25` is in all of them -- so `Berserker_capstone_25` is the key and
 * `capstone_25` is kept separately as `NodeId` for anyone comparing against the
 * source file.
 *
 * WHAT A NODE DOES IS NOT HERE, IT IS IN `FCataclysmPassiveEffectRow`.
 * `Description` is the sentence a player reads: "Damage taken from damage over
 * time effects is reduced by 1% per point." It carries no stat name and no
 * number, so the effect rows naming it are what a machine reads. The project
 * owner chose that split on 2026-08-25; `docs/DECISIONS.md` has the reasoning
 * and the cost, which is that a node's words and its numbers can drift.
 * `tools/tests/test_passive_effects_match_the_node_text.py` is what stops them.
 *
 * A MINORITY OF THE 293 NODES HAVE AN EFFECT ROW, and that is the honest measure
 * of how much of the passive tree does anything. The rest need machinery that
 * does not exist rather than more typing. Issue #939, and
 * `tools/tests/test_passive_effects_match_the_node_text.py` pins the count.
 */
USTRUCT(BlueprintType)
struct FCataclysmPassiveNodeRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Berserker, Bulwark, Saboteur or Masochist. The other twenty class trees
	 *  do not exist yet; issue #24. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree")
	FString Tree;

	/** The identifier the source file gives this node, without the tree. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree")
	FString NodeId;

	/**
	 * `basic`, `keystone` or `capstone`.
	 *
	 * THE THREE BEHAVE DIFFERENTLY AND NOT ONLY COSMETICALLY. A basic node holds
	 * several points and gives a per-point bonus. A keystone holds one point,
	 * changes a rule, and needs its parent node filled completely rather than
	 * partly. A capstone holds one point, opens at a number of points spent in
	 * the whole tree rather than by any path, and is a choice between three
	 * options rather than a bonus.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree")
	FString Kind;

	/** What the node is called. Unique within its tree. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree")
	FString NodeName;

	/** What it does, in words. See the note above about there being no numbers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree")
	FString Description;

	/** The most points this node can hold. One for a keystone and a capstone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree")
	int32 MaxPoints = 0;

	/**
	 * How many points must be spent anywhere in this tree before a capstone
	 * opens: 25, 50, 100 or 200.
	 *
	 * ZERO FOR A BASIC NODE AND A KEYSTONE, and that is not a missing value.
	 * Those open when the edges leading to them allow, which is a question about
	 * a path rather than about a total.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree")
	int32 Threshold = 0;

	/**
	 * Where the node sits on the authoring tool's canvas.
	 *
	 * CARRIED ACROSS SO A SCREEN CAN DRAW THE TREE IN ITS AUTHORED SHAPE, which
	 * is the only reason it is here. The layout is a design decision made in the
	 * authoring tool -- which limb a node is on says as much about the tree as
	 * the node's own words -- so a screen that laid the nodes out again would be
	 * discarding that.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree")
	float PositionX = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree")
	float PositionY = 0.0f;

	/**
	 * The three choices a capstone offers, as three pairs.
	 *
	 * THREE PAIRS OF COLUMNS RATHER THAN A SECOND TABLE, because the design
	 * fixes the count: "Player chooses one of three options per tier." A table
	 * would be the right shape for a number that could change and the wrong one
	 * for a number that cannot.
	 *
	 * EMPTY FOR EVERY NODE THAT IS NOT A CAPSTONE, and empty for a capstone whose
	 * source file names no options, as the Saboteur's four did until their
	 * options were written on 2026-11-25 even though each said to choose one of
	 * three. Issue #935. A capstone with no options cannot be taken and the
	 * screen says so, rather than offering a choice between nothing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree|Capstone")
	FString Option1Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree|Capstone")
	FString Option1Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree|Capstone")
	FString Option2Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree|Capstone")
	FString Option2Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree|Capstone")
	FString Option3Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree|Capstone")
	FString Option3Description;
};

/**
 * One dependency between two nodes of the same class passive tree.
 *
 * AN EDGE IS A REQUIREMENT AND NOT A LINE. An edge from A to B carrying
 * `RequiredPoints: 6` means B cannot take its first point until A holds six.
 * Where the two nodes sit is on the node rows; nothing here is about drawing.
 *
 * A KEYSTONE'S EDGE ASKS FOR ITS PARENT IN FULL. The design document states it
 * as a rule of its own: keystones "require full investment in a parent node", so
 * a keystone's incoming edge requires exactly its source's MaxPoints.
 * `tools/tests/test_class_passive_trees.py` holds the source files to that.
 *
 * CAPSTONES HAVE NO EDGES AT ALL, deliberately, and the same test asserts it. A
 * capstone tier is reached by total points spent in the tree rather than along
 * any path, so wiring one into the web would be a second, contradictory rule
 * about when it opens.
 */
USTRUCT(BlueprintType)
struct FCataclysmPassiveEdgeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree")
	FString Tree;

	/** The node that must be invested in. A row name in the node table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree")
	FString Source;

	/** The node that opens once it is. A row name in the node table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree")
	FString Target;

	/** How many points the source must hold before the target opens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Tree")
	int32 RequiredPoints = 0;
};

/**
 * One node of the empire upgrade tree: the permanent tree an account buys with the empire upgrade points a defeated
 * dungeon awards. Issue #2741.
 *
 * WHERE IT COMES FROM. `docs/Empire_Development_Tree_Final.json`, which the owner ruled on 2026-08-05 (#260) is the
 * tree, exported from the same authoring tool as the class trees. `tools/generate_datatables.py` (`empire_tree_nodes`)
 * turns it into `game/Data/EmpireTreeNodes.csv`, and `tools/tests/test_empire_tree_tables_match_the_tree_file.py`
 * holds the two equal.
 *
 * THE SAME SHAPE AS `FCataclysmPassiveNodeRow`, with three differences. There is one tree, so the row name is the node
 * identifier and there is no tree column. A node carries its BRANCH, which the source file does not state and the
 * generator reads from where the node sits. And a node, or a centre capstone's option, carries what it WAITS ON when
 * the game does not have the system it acts on.
 *
 * WHAT A NODE DOES IS NOT HERE YET. Slices 3 to 5 of #2741 add it. Until then a node that can be bought does nothing.
 */
USTRUCT(BlueprintType)
struct FCataclysmEmpireTreeNodeRow : public FTableRowBase
{
	GENERATED_BODY()

	/**
	 * `Architect`, `Explorer`, `Treasury` or `Artisan`, or `Centre` for the four tier-milestone capstones.
	 *
	 * NOT IN THE SOURCE FILE. Its metadata names the quadrants -- "Architect (NE), Explorer (SE), Treasury (SW),
	 * Artisan (NW)" -- and the generator puts each node in the quadrant it sits in. Four nodes grow with the points
	 * spent in another branch, and a branch capstone opens at a number of points spent in its own, so the game needs it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	FString Branch;

	/** `basic`, `keystone` or `capstone`, as on a class tree. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	FString Kind;

	/** What the node is called. Unique in the tree. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	FString NodeName;

	/** What it does, in the words a player reads. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	FString Description;

	/** The most points this node can hold. One for a keystone and a capstone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	int32 MaxPoints = 0;

	/**
	 * When a capstone opens, in points spent; zero for every other node.
	 *
	 * A CENTRE CAPSTONE COUNTS THE WHOLE TREE: 25, 50, 100 and 200, from the source file. A BRANCH CAPSTONE COUNTS ITS
	 * OWN BRANCH: 200, which the source file does not give (the coordinating session, 2026-11-18, Q2).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	int32 Threshold = 0;

	/** Where the node sits on the authoring tool's canvas, for drawing the tree in its authored shape. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	float PositionX = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	float PositionY = 0.0f;

	/**
	 * THE TIER OF A RUN FROM WHICH THE NODE WORKS, 1 to 4: its circle on the tree. The owner's yes of 2026-12-30, "I
	 * completely forgot abut the circles on the tree": a node works only while the run's open tier
	 * (`UCataclysmEmpireRun::OpenTier`) is at least this. Below it the node SLEEPS: it keeps its points, counts for
	 * buying, and does nothing (`UCataclysmEmpireTree::WakingAllocation`).
	 *
	 * NOT IN THE SOURCE FILE. The generator reads it from where the node sits against the file's rings at 280, 410 and
	 * 540 -- nearer the centre than 280 is 1, than 410 is 2, than 540 is 3, else 4 -- and for the four centre capstones
	 * from their text, "as you enter Tier 2" (`tools/generate_datatables.py`, `_empire_works_from_tier`).
	 *
	 * 1 WHEN THE TABLE HOLDS NO SUCH COLUMN, so a table made before the column existed leaves every node awake.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	int32 WorksFromTier = 1;

	/**
	 * Empty when the node can be bought; otherwise what it needs that the game does not have, in words that follow
	 * "it needs" -- "crafting, which the game does not have yet (issue #47)".
	 *
	 * THE OWNER'S SCOPE RULING OF 2026-11-18: "The other nodes are shown but cannot be bought until their system is
	 * built, as unbuilt city upgrades are refused today." EMPTY FOR A CENTRE CAPSTONE, whose options carry it instead.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	FString WaitsOn;

	/**
	 * A node's choices: each one's name, what it does, and what it waits on, as `WaitsOn` above.
	 *
	 * THREE FOR A CENTRE CAPSTONE, one of which is chosen before its point is bought. TWO FOR AUTO-LOOT, a keystone
	 * (2026-12-30), bought first and chosen after. Empty for every other node.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree|Capstone")
	FString Option1Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree|Capstone")
	FString Option1Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree|Capstone")
	FString Option1WaitsOn;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree|Capstone")
	FString Option2Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree|Capstone")
	FString Option2Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree|Capstone")
	FString Option2WaitsOn;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree|Capstone")
	FString Option3Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree|Capstone")
	FString Option3Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree|Capstone")
	FString Option3WaitsOn;
};

/**
 * One dependency between two nodes of the empire upgrade tree. Issue #2741.
 *
 * THE SAME MEANING AS `FCataclysmPassiveEdgeRow`: the target cannot take its first point until the source holds
 * `RequiredPoints`, and a node with several incoming edges opens when ANY one is satisfied (the coordinating session's
 * C2, 2026-11-18, which is the class trees' rule of 2026-08-25). A keystone's edge asks for its source in full, which
 * the source file already writes.
 *
 * THREE EDGES CHAIN THE FOUR CENTRE CAPSTONES WITH A REQUIREMENT OF 0, and they are carried as they are. They require
 * nothing; a capstone opens at its threshold.
 */
USTRUCT(BlueprintType)
struct FCataclysmEmpireTreeEdgeRow : public FTableRowBase
{
	GENERATED_BODY()

	/** The node that must be invested in. A row name in the node table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	FString Source;

	/** The node that opens once it is. A row name in the node table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	FString Target;

	/** How many points the source must hold before the target opens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	int32 RequiredPoints = 0;
};

/**
 * One drawn shape or label of the empire upgrade tree's canvas: a ring, a line or a word, as the owner placed it in the
 * tree builder (`docs/Empire_Development_Tree_Final.json`, its `uiElements`). Issue: the empire tree drawn as built.
 *
 * WHY THEY ARE CARRIED. The rings around the centre, the four lines between the quadrants and the quadrant and tier
 * names are what draw the tree as a circle in four quadrants; the nodes alone do not. The game cannot read `docs/`, so
 * they reach it as this table, as the nodes and edges do.
 *
 * IN THE TREE FILE'S UNITS, THE NODES' OWN, centred rather than cornered: the builder places a shape by the top-left
 * corner of its box, and the generator turns that into the point the screen draws around. A ring's centre and radius; a
 * line's start, length, angle and thickness; a label's centre, words and size.
 */
USTRUCT(BlueprintType)
struct FCataclysmEmpireTreeDecorationRow : public FTableRowBase
{
	GENERATED_BODY()

	/** "circle", "line" or "label". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	FString Kind;

	/** A ring's or a label's centre; a line's start. In the tree file's units, y growing downwards. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	float CentreX = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	float CentreY = 0.0f;

	/** A ring's radius. Nought for a line or a label. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	float Radius = 0.0f;

	/** A line's length. Nought for a ring or a label. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	float Length = 0.0f;

	/** A line's direction in degrees, clockwise from pointing right, as the builder states it (-90 points up). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	float AngleDegrees = 0.0f;

	/** A line's thickness in the tree file's units. A ring is drawn at the builder's own 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	float Thickness = 0.0f;

	/** A label's words. Empty for a ring or a line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	FString Text;

	/** A label's size in the tree file's units, as the builder states it. Nought for a ring or a line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	float FontSize = 0.0f;

	/** The colour, "#RRGGBB" as the builder writes it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	FString Colour;

	/** How opaque, 0 to 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	float Opacity = 1.0f;

	/** Which side of the nodes it is drawn on, the builder's `zIndex`: below them when negative (the rings and lines),
	 *  over them otherwise (the labels), as the builder draws it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	int32 Layer = 0;
};

/**
 * What one effect of an empire upgrade tree node changes. Issue #2741 slice 3a, the city nodes; slices 3b to 5 add more.
 *
 * ONE VALUE PER NUMBER THE EMPIRE LAYER READS AND PER WAY IT COMBINES, so `UCataclysmEmpireTree::CityBonusesFor` is one
 * switch with no node named in it. "Compounded" is a node whose text says its points multiply, each point a factor (the
 * simulation's reading of the same words, `TREE_ARCHITECT_AS_DESIGNED`); every other percentage is an increase, summed.
 */
UENUM(BlueprintType)
enum class ECataclysmEmpireTreeEffect : uint8
{
	None,

	/** Maximum defence, an increase: every city; Outposts; Bulwarks and Sanctuaries; Sanctuaries; rings 0 to 2. */
	MaxDefenceAll,
	MaxDefenceOutposts,
	MaxDefenceBulwarksAndSanctuaries,
	MaxDefenceSanctuaries,
	MaxDefenceNearPillar,

	/** Maximum defence of every city, an increase for each standing city holding a defensive upgrade. */
	MaxDefencePerDefendedCity,

	/** Base population, an increase: every city; Outposts; Bulwarks. */
	BasePopulationAll,
	BasePopulationOutposts,
	BasePopulationBulwarks,

	/** Total empire population: compounded per point; or a factor that counts whole steps of a branch's points. */
	TotalPopulationCompounded,
	TotalPopulationPerBranchStep,

	/** Damage a dungeon does to a city, compounded per point: defence and population; population only. */
	DamageTakenCompounded,
	PopulationDamageTakenCompounded,

	/** The same, for cities adjacent to the Pillar; population only, for cities within two rings of it. */
	DamageTakenAdjacentToPillarCompounded,
	PopulationDamageTakenNearPillarCompounded,

	/** The same, compounded once more for every Cataclysm type the run faces. */
	DamageTakenPerActiveTypeCompounded,

	/** The same, each point's reduction scaled by the empire's living share of its population. */
	DamageTakenByLivingShare,

	/** More upgrade slots on every city: Imperial Command, 2, since the owner's text of 2026-12-17. Until then this
	 *  ordinal was `DamageTakenWithUpgrades`, its old 40% for a city holding two upgrades; renamed in place. */
	UpgradeSlotsMore,

	/** A reduction against a dungeon of the Cataclysm type with the most dungeons on the city. */
	DamageTakenFromCommonestType,

	/** Days on a dungeon's resolve timer: every dungeon; on Outposts; whole steps of a branch's points; below a tenth. */
	ResolveDaysAll,
	ResolveDaysOutposts,
	ResolveDaysPerBranchStep,
	ResolveDaysBelowTenPercent,

	/** Days on every gap between surges. */
	SurgeGapDays,

	// Slice 3b: the rules that act at an event. Issue #2741.

	/** The share of its maximum defence and population a retaken city comes back with. */
	RetakeFraction,

	/** A share of an Outpost's CURRENT defence it regains every `CivilOrderIntervalDays`, per point. */
	OutpostDefenceRegeneration,

	/** Every `MasonsGuildIntervalDays`, the most damaged Outpost or Bulwark regains these shares of its maxima. */
	LowestCityRestoresDefence,
	LowestCityRestoresPopulation,

	/** Damage taken by every city, compounded per point for each dungeon cleared since the last surge, to a cap. */
	DamageTakenPerClearThisSurge,

	/** Damage taken by every city, compounded per point for each city reclaimed in the run, to a cap. */
	DamageTakenPerCityReclaimed,

	/** The defence a Sanctuary is left at by the run's first ordinary resolve or Quest timer hit that would fell one. */
	SanctuarySurvivesAt,

	/** How much stronger a city upgrade held `EnduringFoundationsDays` or more makes its effect, per point. */
	UpgradeEffectAfterDays,

	// Slice 4: a dungeon's walk and depth, and what a clear brings. Issue #2741.

	/** A share off a dungeon's walk, compounded per point. */
	WalkTimeCompounded,

	/** A dungeon rolled with this many floors or more is made with half of them, before every floor modifier; never the
	 *  Cataclysm boss dungeon (Tactical Entry, the owner's text and answer "50 and above" of 2026-12-17). Until then a
	 *  dungeon of more than this many floors walked in half the days. */
	FloorsHalvedFrom,

	/** Days off a dungeon's walk: every dungeon; one alone on its city; per active Cataclysm type, to a cap; on Fallen City
	 *  dungeons. Rapid Descent was a fifth, days off for each floor cleared, until the owner ruled it a share off on
	 *  2026-12-04; it is `WalkTimeCompounded` now. */
	WalkDaysFewer,
	WalkDaysFewerWhenAlone,
	WalkDaysFewerPerActiveType,
	WalkDaysFewerOnFallenCities,

	/** A dungeon on a city the hits scheduled over this many days would fell walks in one day. */
	WalkOneDayWithinDaysOfFalling,

	/** Floors added to a dungeon when it is made: every dungeon, the boss's count too; per active Cataclysm type, not the
	 *  boss; for whole steps of a branch's points, to a cap. */
	FloorsAdded,
	FloorsAddedPerActiveType,
	FloorsPerBranchStep,

	/** The chance a clear removes another dungeon on the same city. */
	RemoveAnotherDungeonChance,

	/** More empire upgrade points from a clear, per point. */
	EmpirePointsFromClears,

	// Slice 5a: the player inside a dungeon. Issue #2741. Read by `UCataclysmEmpireTree::PlayerBonusesFor`, not by
	// `CityBonusesFor`; every share is a fraction, and magic find becomes a flat number of percentage points.

	/** Magic find, and loot quantity as an increase, per point; movement speed inside a dungeon, an increase. */
	MagicFindAdded,
	LootQuantityIncreased,
	MovementSpeedInDungeons,

	/** Loot quantity per point for each active Cataclysm type; for each whole two days, and each whole day, a dungeon's
	 *  walk is shorter than its default, each to a cap. */
	LootQuantityPerActiveType,
	LootQuantityPerTwoDaysRemoved,
	LootQuantityPerDayRemoved,

	/** Magic find per point: for each floor added to a dungeon's default depth (Quality over Quantity, the owner's text
	 *  of 2026-12-17; until then each floor removed); each distinct modifier on the floor being walked; each floor
	 *  cleared in this dungeon; each whole five dungeons cleared this run. */
	MagicFindPerFloorAdded,
	MagicFindPerModifierActive,
	MagicFindPerFloorCleared,
	MagicFindPerFiveClears,

	/** Loot quantity and magic find for each standing city holding a bought Explorer city upgrade. */
	LootQuantityPerExplorerCity,
	MagicFindPerExplorerCity,

	/** Loot quantity for whole steps of a branch's points, to a cap. */
	LootQuantityPerBranchStep,

	/** The Explorer branch's loot figures doubled while a dungeon's walk is at its minimum, half its base depth, and was
	 *  longer by default (One-Day Specialist, the owner's text of 2026-12-17; a walk of one day until then). */
	ExplorerLootDoubledAtMinimumWalk,

	/** Attack and spell damage inside a dungeon, an increase, per point for each dungeon kind defeated this run. */
	DamagePerKindDefeated,

	// Slice 5b: Relentless Pursuit and the four drop rules. Issue #2741. Read by `UCataclysmEmpireTree::PlayerBonusesFor`.

	/** Loot quantity per point for each dungeon cleared since the last death, to a cap. */
	LootQuantityPerCleanClear,

	/** The chance per point a kill rolls for one more drop: an Elite's gear item; any creature's crafting material. */
	EliteExtraItemChance,
	ExtraMaterialChance,

	/** The chance per point a tier 1 to 3 crafting material a kill drops is a stack of two. */
	LowTierMaterialExtraChance,

	/** The chance a Boss or Cataclysm Boss drops one more gear item of Legendary or rarer, per whole ten floors added to
	 *  the dungeon. */
	BossLegendaryChancePerTenFloorsAdded,

	// ---- Slice 6a: the gold a kill drops, and a city upgrade's price. The coordinating session's rulings of
	// 2026-11-20 (G1 to G3, P1, P2).

	/** Increased gold a kill drops, per point: added into the one increase every "+X% Gold" adds to. */
	GoldIncreased,

	/** More gold a kill drops: its own multiplier, after the increase. */
	GoldMore,

	/** Increased gold a kill drops, per point, for each city not fallen. */
	GoldPerStandingCity,

	/** Increased gold a kill drops, per point, for each active Cataclysm type. */
	GoldPerActiveType,

	/** Increased gold a kill drops, per point, for each fallen city not erased. */
	GoldPerFallenCity,

	/** Increased gold a kill drops, per point, for each whole 10,000 citizens of the standing cities. */
	GoldPerTenThousandCitizens,

	/** Increased gold a kill drops, per point, for each whole 5 upgrades the standing cities hold. */
	GoldPerFiveCityUpgrades,

	/** A city upgrade's price reduced, per point: added into the one reduction, which is held at 75%. */
	UpgradePriceReduced,

	/** The same, for an upgrade bought on a city that holds none. */
	FirstUpgradePriceReduced,

	// ---- Slice 6b: the run record's five. The coordinating session's B1 to B5 of 2026-11-20.

	/** The same, for an upgrade bought on a city a dungeon has damaged this run (Price Controls, B1). */
	SurgeDamagedCityUpgradePriceReduced,

	/** More gold a kill drops while the run's population has fallen below half since the last reclaim (Stimulus
	 *  Package, B2): 1 is doubled. */
	GoldDoubledBelowHalfPopulation,

	/** The share of the gold a walk dropped and did not pick up, paid at its clear (Cleanup Crew, B3). */
	UnpickedGoldShareAtClear,

	/** Tier 1 gold per point for every floor of a dungeon cleared, paid at its clear (Salvage Rights, B4). */
	GoldPerFloorAtClear,

	/** Increased gold paid at a clear, per point (Investment Funds, B5). */
	ClearPayoutIncreased,

	// ---- Slice 6c: the gold held and the day's income. The coordinating session's B6 to B8 of 2026-11-20.

	/** Magic find a kill gets, per point, for each whole 50,000 tier 1 gold held, to a cap (Venture Capital, B6). The
	 *  Gilded Path's 10,000 step went with the owner's text of 2026-12-17, which gave it the 50,000 damage reduction. */
	MagicFindPerFiftyThousandGoldHeld,

	/** Every city's damage reduced, per point, for each whole 100,000 tier 1 gold held, compounded, to a cap (Imperial
	 *  Reserve, B7). */
	DamageTakenPerHundredThousandGold,

	/** Tier 1 gold paid every day for each whole 1,000 citizens of the standing cities (Pax Imperialis, B8). */
	GoldPerThousandCitizensDaily,

	/** The share of the gold held paid as interest every 20th day, per point, to a tier 1 cap a payment (Wealth
	 *  Interest, B8). */
	GoldInterestEveryTwentyDays,

	// ---- Slice 6d: the owner's rulings of 2026-11-20 on Treasury Guard and Tax Collection.

	/** Every city's damage reduced, per point, for each whole 50,000 tier 1 gold held, compounded, to its own cap: The
	 *  Gilded Path since the owner's text of 2026-12-17, which moved Treasury Guard's old words to it (D9). */
	DamageTakenPerFiftyThousandGold,

	/** The share of the standing cities' citizens paid as tier 1 gold every 20th day, per point (Tax Collection, D8;
	 *  every 10th day until the owner's text of 2026-12-17). */
	GoldShareOfPopulationEveryTwentyDays,

	// ---- Slice 6e: the gold debt the owner allowed through the tree's own options for one, 2026-11-20.

	/** The share of a city upgrade's price that may be owed, per point (Global Credit, D2). */
	UpgradeShortfallAllowed,

	/** The same, repaid by a tenth a day (Sovereign Loans, D2, D4). */
	UpgradeShortfallAllowedRepaidDaily,

	// ---- Slice 7: the four nodes that read a Treasurer city upgrade (R1 to R4). A "Treasurer city" is a standing city
	// holding at least one upgrade of the Treasurer branch; readings T1 to T4, ruled 2026-11-21.

	/** The gold a kill drops increased, while the dungeon's city is a Treasurer city (Commercial Hubs, R1). */
	GoldIncreasedOnTreasurerCity,

	/** "More" gold, per point, from every source tied to a Treasurer city (Economic Zones, R2). */
	GoldMoreFromTreasurerCities,

	/** Tier 1 gold paid every 20th day for each Treasurer city, per point (Trade Routes, R3). */
	GoldEveryTwentyDaysPerTreasurerCity,

	/** The gold and crafting materials a kill drops increased, for each Treasurer city (The Golden Touch, R4). */
	GoldAndMaterialsPerTreasurerCity,

	// ---- Slice 8: Imperial Prowess, the project owner's ruling of 2026-11-21 and the coordinating session's J1 to J5.

	/** How many extra options may be taken from earlier tiers' centre milestones (Imperial Prowess: one, J2). */
	ExtraEarlierMilestoneOption,

	// ---- The three build nodes, issue #2832, ruled by the coordinating session on 2026-11-21. ----

	/** Scaffolding's "cost 50% less gold": the share a city upgrade's price loses, a multiplier of its own after the
	 *  reductions are held at their cap. */
	UpgradePriceLess,

	/** Scaffolding's "take 2x longer to build": what a city upgrade's days are multiplied by, before any are taken
	 *  off. */
	UpgradeBuildDaysMultiplied,

	/** Rapid Renovation's days fewer to build a city upgrade, per point, to at least 1. */
	UpgradeBuildDaysFewer,

	/** Rapid Funding's Rush: its price, as a share of the price after every discount. A Rush is finished at once ("to
	 *  instantly complete it", the owner's text of 2026-12-17; until then 2 days fewer, the removed
	 *  `UpgradeRushDaysFewer`). */
	UpgradeRushPriceShare,

	// ---- Slice 9: the five nodes the coordinating session ruled under the owner's delegation on 2026-11-21, and V1 to
	// V19 of 2026-11-22.

	/** How much larger each of the four population restores is (Civic Pride, 5% a point, V11). */
	PopulationRestoreIncrease,

	/**
	 * The increase on the empire points a clear pays for each 25,000 tier 1 gold spent on city upgrades, across runs,
	 * held at the row's cap (Reinvestment: 1% a step, capped at 30%, V2 to V5 and V20).
	 */
	EmpirePointsPerSpendingStep,

	/** A city whose defence reaches 0 is saved from falling, once a run, when the balance pays its fee (Economic
	 *  Bailout, V6 to V10). The fees are in C++ (`UCataclysmEmpireTree::BailoutFeeAtTierOneFor`). */
	CityBailout,

	/** The player may reset one resolving dungeon's timer to its start, once a surge, for a fee (Bribery, V12 to V14).
	 *  The fee is in C++ (`UCataclysmEmpireTree::BribeFeeAtTierOne`). */
	DungeonBribe,

	/** The chance a clear discovers a bonus dungeon on the same city (Scout Parties, 10% a point, V15 to V19). */
	BonusDungeonChance,

	/** A dismantle's drawn yields increased: fragments, Dust and base stones, never the refund (Salvage Protocol, 2.5% a
	 *  point, N6). Issue #2848, slice S2. */
	DismantleMaterialsIncreased,

	/** The same, for a piece of Masterful or above (Disassembly Expert, 20%, N7; "Masterful and above", the owner's
	 *  text of 2026-12-17, which replaced O4's reading of "Rare" as Superb). Issue #2848, slice S2. */
	DismantleMaterialsIncreasedMasterfulAndAbove,

	/** The chance an item's upgrade adds two levels instead of one, up to +10 (The Soul Forge, 15%). #47 slice F6, read
	 *  by `UCataclysmForge::SoulForgeLevels` through `UCataclysmEmpireTree::PlayerBonusesFor`. */
	UpgradeExtraLevelChance,

	/** The chance an enchantment craft is a critical success: its rolls drawn twice with the better kept, and no days
	 *  (The Master Tinkerer, 5%). #47 slice F6, read by `UCataclysmForge::EnchantCritical`. */
	EnchantCriticalChance,

	/** Off every forge gold price, 1.5% a point (Workshop Upgrades). #47 slice F6a, read by
	 *  `UCataclysmEmpireTree::CraftGoldFactorFor` through `UCataclysmEmpireTree::PlayerBonusesFor`. */
	CraftGoldReduced,

	/** Off a forge gold price whose material is tier 1 or 2, 20% (Apprentice Oversight, Q3). #47 slice F6a. */
	LowTierCraftGoldReduced,

	/** Off every forge gold price, 1% a point for each 10 points in the Treasury branch, capped at 30% (Architectural
	 *  Synergy; the owner's cap of 2026-11-22). #47 slice F6a. */
	CraftGoldReducedPerBranchStep,

	/** Off every forge gold price, 1% for each 50,000 tier 1 gold spent at the forge, capped at 30% (Treasury Synergy,
	 *  Q5 to Q7). #47 slice F6a, read by `UCataclysmEmpireTree::CraftGoldFromSpendingFor`. */
	CraftGoldReducedPerSpendingStep,

	/** The chance a forge craft costs a tenth less, 1% a point (Forge Upgrades, Q8 to Q10). #47 slice F6a. */
	CraftGoldTenthOffChance,

	/** The chance a forge item craft keeps its tier 1 and 2 crafting materials, 2% a point (Material Conservation).
	 *  #47 slice F6b, drawn by `UCataclysmForge::KeepingOn`. */
	LowTierMaterialKeptChance,

	/** The chance a forge item craft keeps its tier 3 to 5 crafting materials, 1% a point (Resource Management: "Rare"
	 *  is tier 3 and above, Q14). #47 slice F6b. */
	RareMaterialKeptChance,

	/** The chance a forge item craft returns every crafting material it used, on an item whose residue before the craft
	 *  is above `UCataclysmForge::TemptingFateResidueAbove` (Tempting Fate, Q15, N5). #47 slice F6b. */
	HighResidueMaterialsReturnedChance,

	/** The residue every forge item craft adds, kept at 0.95 to the power of the points (Tool Maintenance, "-5% CR gained
	 *  from all crafting actions per point (multiplicative)"). #2741's crafting group, slice C1. */
	CraftResidueKept,

	/** The same at 0.975 a point, on an item below +6 before the craft (Limited Knowledge). Slice C1. */
	LowLevelCraftResidueKept,

	/** The same at 0.975 a point, on a craft whose own material is tier 3 or above (Heat Shielding). Slice C1. */
	RareMaterialCraftResidueKept,

	/** Off the Chaos Stabilizer's share of the residue a craft adds, 0.025 a point (Stable Compounds). Slice C1. */
	StabilizerShareReduced,

	/** The chance, for each whole 100 of an item's residue before a craft, that the craft leaves it at 0 (Master's
	 *  Touch). Slice C1. */
	ResidueResetChancePerHundred,

	/** Days off every forge item craft, one a point (Master Craftsman), after the multipliers. Slice C2. */
	CraftDaysOff,

	/** Off a forge item craft's days, 1% a point (Industrial Speed). Slice C2. */
	CraftDaysReduced,

	/** Off a forge item craft's days again, multiplied with the above, 50% (Sovereign's Assembly). Slice C2. */
	CraftDaysReducedMore,

	/** The chance an affix roll the forge draws is drawn from the top tenth of its band, 3% a point (Precision
	 *  Crafting). #2741's crafting group, slice C3. */
	AffixRollTopTenthChance,

	/** The floor of an affix roll the forge draws, 0.02 a point (Master's Workshop). Slice C3. */
	AffixRollFloor,

	/** The chance a forge item craft makes one random affix's roll its best, 10% a point (Quality Materials). Slice C3. */
	AffixRollMaxedChance,

	/** The chance a forge item craft raises one random affix a tier, 1% a point (Apprentice Smith). Slice C4. */
	AffixTierRaisedChance,

	/** The chance a forge item craft gives a piece with none its Rough Draft affix, in its own slot beside the four, 2%
	 *  a point (Rough Draft, the owner's text of 2026-12-17). Slice C4; its own slot since empire tree slices 6 and
	 *  7. */
	AffixAddedChance,

	/** Days off a forge craft on an item with four affixes or more before it, 1 a point (Ancient Techniques). #2741's
	 *  crafting group, slice C6. */
	CraftDaysOffOnFullItems,

	/** The share of Worn Residue the Consumption Threshold does not count, 0.05 a point (Residue Protocols). Slice C6. */
	WornResidueIgnored,

	/** The share of its maximum defence the living city with the lowest defence below its maximum regains every 30
	 *  days, when 100,000 tier 1 gold is paid: Treasury Guard, 0.05 a point. The owner's text of 2026-12-17. */
	LowestDefenceRestoredEveryThirtyDays,

	/** Increased character experience, inside a dungeon, for each floor added to the dungeon being walked, to the row's
	 *  cap: Exclusionary Mapping, 0.05 a point to +100%. The owner's text of 2026-12-17 and the coordinating session's
	 *  F4, F5 and Q1. */
	ExperiencePerFloorAdded,

	/** Increased character experience, inside a dungeon, for each active Cataclysm, with no cap: Sovereign's Haste,
	 *  0.02 a point. The owner's text of 2026-12-17 and the coordinating session's Q2. */
	ExperiencePerActiveType,

	/** The chance a forge item craft makes a piece that is not Exalted Exalted, 1% a point (Flawless Production, the
	 *  owner's text of 2026-12-17). Empire tree slices 6 and 7. */
	ExaltedChance,

	/** The same chance, for each whole 500 residue on the worn equipment as the craft begins, 0.5% a point, held at the
	 *  row's cap of 20% (Residue Mastery, the owner's text of 2026-12-17), by
	 *  `UCataclysmEmpireTree::ExaltedChanceFromResidueFor`. Empire tree slices 6 and 7. */
	ExaltedChancePerResidueStep,

	/** Auto-Loot's two options, issue #2846: Auto-Seller sells each drop the loot filter hides, as it drops, for this share
	 *  of what the merchant pays (0.25), and Auto-Shatter dismantles it. `FCataclysmAutoLoot`. */
	HiddenDropsSold,
	HiddenDropsDismantled,

	/** The share of a dungeon's Common enemies that are rolled as a higher rank instead, 0.025 a point: Hunting
	 *  Grounds, the owner, 2026-12-30. The higher ranks take it in the rarity table's own proportion
	 *  (`UCataclysmEnemyRarity::SpawnWeightsWithCommonsRaised`). LAST, so no earlier value's number moves. */
	CommonEnemiesRaised,
};

/**
 * One effect of a node, or of a centre capstone's option, of the empire upgrade tree. Issue #2741 slice 3a.
 *
 * GENERATED FROM `EMPIRE_TREE_EFFECTS` in `tools/generate_datatables.py`, which names each node and states its effect,
 * and `tools/tests/test_empire_tree_effects_match_their_texts.py` checks every value against the node's own words. A
 * node with two effects -- Imperial Decree raises defence and lowers population -- has two rows.
 *
 * WHICH NODE IS THE `Node` FIELD, NOT THE ROW NAME, as on `FCataclysmPassiveGrantRow`: the row name is the node's
 * identifier with `#1`, `#2` after it, and nothing reads it.
 */
USTRUCT(BlueprintType)
struct FCataclysmEmpireTreeEffectRow : public FTableRowBase
{
	GENERATED_BODY()

	/** The node, a row name in the node table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	FString Node;

	/**
	 * 0 for the node's own points. 1 to 3 for a centre capstone's option, which acts while it is the one chosen and the
	 * capstone's point is bought.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	int32 Option = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	ECataclysmEmpireTreeEffect Effect = ECataclysmEmpireTreeEffect::None;

	/**
	 * The amount per point bought, as a fraction for a percentage (0.05 is 5%) and in days for days; a one-point node
	 * or an option has all of it on its one point. A reduction is written as the share it takes off, positive.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	float PerPoint = 0.0f;

	/**
	 * For a node whose amount counts "per 20 points spent in" a branch: the 20. The amount is then multiplied by the
	 * whole steps of that many points the allocation holds in `StepBranch` (C3). 0 for every other node.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	int32 StepPoints = 0;

	/** The branch `StepPoints` counts. Empty when `StepPoints` is 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	FString StepBranch;

	/**
	 * The most the effect gives in total, in `PerPoint`'s units; 0 is no cap. The owner's ruling 2 of 2026-11-18, "Cap
	 * each one", and the coordinating session's Q1: Golden Age and Bastion Spirit, chosen in slice 3a.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Empire Tree")
	float Cap = 0.0f;
};

/**
 * What one passive node grants, as a stat modifier the pipeline understands.
 *
 * WHICH NODE IT IS ABOUT IS THE `Node` FIELD, NOT THE ROW NAME. It was the row
 * name until issue #953, which made a DataTable key do two jobs: identify the
 * row, and say which node it belonged to. That is the same string only while a
 * node grants exactly one stat, and several do not. The Masochist's starting
 * node grants three Fervour rates at once, and two more nodes say
 * "+1% increased Maximum Health and +0.5% increased Armor". The row name is now
 * the node name with `#1`, `#2` and so on after it, and nothing reads it.
 *
 * A NODE WITH NO ROW GRANTS NOTHING, and that is the ordinary case rather than
 * an error. Most nodes are not stat modifiers at all -- they change a rule,
 * generate a class resource, or apply only in a condition the three buckets
 * cannot express -- and issue #939 measures that gap exactly and lists what each
 * group would need.
 *
 * AUTHORED IN THE DESIGN WORKBOOK, which the project owner chose on 2026-08-25
 * over adding fields to the separate tree authoring tool's schema. The `Passive
 * Effects` sheet of `docs/All_Things_Cataclysm.xlsx` is where a person edits
 * them, and `tools/generate_datatables.py` refuses to write the file when a row
 * names a node that does not exist, a stat nothing supplies, or an undeclared
 * tag.
 */
USTRUCT(BlueprintType)
struct FCataclysmPassiveEffectRow : public FTableRowBase
{
	GENERATED_BODY()

	/**
	 * The node this is about: a row name in `game/Data/PassiveNodes.csv`.
	 *
	 * SEVERAL ROWS MAY NAME THE SAME NODE and all of them apply. Issue #953.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect")
	FString Node;

	/** A stat name as `game/Data/ClassStats.csv` and `Attributes.csv` spell it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect")
	FString Stat;

	/**
	 * Which of the three buckets the value lands in: `flat`, `increased` or
	 * `more`.
	 *
	 * READ OFF THE NODE'S OWN WORDING RATHER THAN CHOSEN. A percentage of a
	 * stat is an increase; a description that says "(multiplicative)" is a more
	 * multiplier, which the design permits on a passive node since issue #344.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect")
	FString ValueKind;

	/**
	 * How much one point in this node is worth.
	 *
	 * PER POINT, NOT IN TOTAL. A node holding ten points grants ten times this,
	 * which is what "per point" means in every description that has one.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect")
	float ValuePerPoint = 0.0f;

	/**
	 * Tags a skill must carry for this to apply to it. Empty applies to
	 * everything.
	 *
	 * FEW ROWS USE IT, AND THE TAGS THEY USE ALL EXIST. Measured on 2026-09-14:
	 * 7 of the 263 rows of `game/Data/PassiveEffects.csv` carry a tag, across
	 * `Keyword.Regeneration`, `Type.Melee`, `Keyword.DoT`, `Keyword.Leech` and
	 * `Type.Trap`. This said the vocabulary had no tag for melee; `Type.Melee`
	 * is declared in `game/Config/Tags/CataclysmTags.ini` and two authored rows
	 * carry it. What is thin is not the vocabulary but its application: most
	 * skills do not carry the element or weapon tag their own row states, so a
	 * scoped row reaches a fraction of what it names. Issues #939, #944, #1753
	 * and #1506.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect")
	FString RequiredTags;

	/**
	 * A state of the CHARACTER this only applies in, or empty for always.
	 *
	 * A DIFFERENT QUESTION FROM `RequiredTags` ABOVE, which asks about the skill
	 * in hand. This asks about the character: "While at or below 20% health,
	 * +3% increased Critical Strike Chance per point". A row may carry both and
	 * both then have to hold. Issue #959.
	 *
	 * WHICH NAMES ARE ALLOWED IS DELIBERATELY NOT LISTED HERE. This comment used
	 * to say "one value today: `health_at_or_below`" and there were seven by the
	 * time anybody noticed. `CONDITIONS` in `tools/generate_datatables.py` is
	 * the list; it carries the units and the allowed range for each and refuses
	 * any other name. `ECataclysmStatCondition` in `CataclysmStatPipeline.h` is
	 * the engine's side of the same list, reached through
	 * `UCataclysmStatPipeline::ConditionNamed`.
	 *
	 * "THE GENERATOR REFUSES IT, SO IT CANNOT REACH THE GAME" WAS WRITTEN HERE
	 * AND IT WAS NOT TRUE. Issue #1581. It held only while THREE lists agreed,
	 * and the third was `UCataclysmPassiveTree::AccumulateInto`'s own chain of
	 * `Equals` comparisons, which nothing compared against the other two. Four
	 * names added to the generator and to the engine's table in #1578 were
	 * missing from that chain, and a row naming one would have been applied with
	 * no condition at all. The chain is gone and the passive tree reads this
	 * list, so there are two lists again and one test holds them together.
	 *
	 * TWO OF THEM ARE THE SAME THRESHOLD READ DIFFERENTLY, which is worth
	 * knowing before adding a third: `health_at_or_below` and `health_below`
	 * differ only in whether a character sitting exactly on the number is
	 * included. Issue #1051.
	 *
	 * THERE ARE NOW TWO SUCH PAIRS, since issues #1653 and #41.
	 * `health_above` and `health_at_or_above` are the same distinction pointing
	 * the other way, so four of the health predicates are two thresholds each
	 * read two ways. **A row naming the wrong one of a pair is delivered
	 * differently from how its sentence reads for exactly one value of health**,
	 * and nothing reports that: both names are valid, both apply, and the
	 * character simply gets the modifier at a moment the words do not promise.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect")
	FString Condition;

	/** What the condition compares against. A percentage for the health one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect")
	float ConditionValue = 0.0f;

	/**
	 * A state of the CHARACTER this bonus's SIZE grows with, or empty for a
	 * fixed one.
	 *
	 * A THIRD QUESTION, BESIDE THE OTHER TWO. `RequiredTags` asks about the
	 * skill in hand, `Condition` asks whether the character is in a state, and
	 * this asks how much of that state the character has. Vicious Onslaught is
	 * the node: "+1% increased Attack Damage per point for every 5% of your
	 * maximum health that is missing". Issue #968.
	 *
	 * ONE VALUE TODAY: `health_missing`, whose `ScaleStep` is a percentage of
	 * maximum health. `tools/generate_datatables.py` refuses any other, so a
	 * scale this build cannot judge cannot reach the game.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect")
	FString Scale;

	/**
	 * How large one whole step of that state is, in the state's own units.
	 *
	 * `ValuePerPoint` IS WHAT ONE STEP IS WORTH, so a node reading "+1% per
	 * point for every 5% missing" is a value of 1 and a step of 5. Steps are
	 * counted whole and rounded down.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect")
	float ScaleStep = 0.0f;

	/**
	 * Which of a capstone's three options this row belongs to, or 0 for a row
	 * that is not a capstone option at all. Issue #1029.
	 *
	 * NEARLY EVERY ROW LEAVES IT AT ZERO. A capstone offers three choices and the
	 * player keeps one for ever, so the rows belonging to the two not taken must
	 * grant nothing. `UCataclysmPassiveTree::AccumulateInto` is what skips them,
	 * reading the choice out of `FCataclysmPassiveAllocation::ChosenOptionIn`.
	 *
	 * A COLUMN AND NOT THE `Condition` COLUMN, and the reason is concrete rather
	 * than stylistic. A row may need an option AND a real condition at once: the
	 * Second Vow's second option reads "Dropping below 50% health grants immunity
	 * to all damage for 5 seconds", which is option 2 and a health trigger
	 * together. One column cannot hold both.
	 *
	 * A CAPSTONE WITH NO CHOICE MADE YET GRANTS NOTHING, and that falls out
	 * rather than being written. Zero means "this row is not an option", and it
	 * is also what `ChosenOptionIn` answers for a node nobody has chosen on, so a
	 * row carrying an option can never match it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect")
	int32 Option = 0;

	/**
	 * How far away an enemy may stand and still be counted, in metres, for
	 * the two readings that count nearby enemies. Issue #1597.
	 *
	 * -1 ON EVERY OTHER ROW, AND THAT IS NOT A DEFAULT TO BE TIDIED AWAY. A
	 * row that does not count enemies has no radius, and a modifier whose
	 * reach is negative counts nobody rather than everybody. The generator
	 * refuses a row that states one without naming a reading, and refuses a
	 * row that names a reading without stating one.
	 *
	 * A COLUMN OF ITS OWN BECAUSE NEITHER NEIGHBOUR CAN HOLD IT.
	 * `ConditionValue` holds the COUNT for `enemies_in_reach_at_least` --
	 * "three or more enemies within four metres" is two numbers -- and
	 * `ScaleStep` holds how many enemies one step is worth for
	 * `enemies_in_reach`.
	 *
	 * PER ROW RATHER THAN ONE CONSTANT FOR THE GAME. The authored rows need
	 * 3, 4 and 8 metres, and `docs/DECISIONS.md` of 2026-09-12 records Path
	 * of Exile's developers stating that "nearby" is set per effect.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect")
	float ReachMetres = -1.0f;

	/**
	 * From how many points in its own node the row applies, and then once.
	 * Issue #1755.
	 *
	 * 0 ON EVERY ROW BUT A NODE SENTENCE'S "AT N POINTS" CLAUSE, and 0 is the
	 * rule every row followed before this column: from the first point, and
	 * `ValuePerPoint` times the points. Above 0 the row grants nothing below
	 * that many points and `ValuePerPoint` once from there, however many more
	 * are spent: "+1.5% increased Armor per point. At 4 points: +5% increased
	 * Crowd Control Resistance" is 5 at four points and still 5 at eight.
	 *
	 * A COLUMN RATHER THAN A CONDITION, because nothing a condition reads knows
	 * the node the row came from; `UCataclysmPassiveTree::AccumulateInto` does,
	 * and it is where the points become a value. The generator refuses a
	 * threshold the node cannot reach.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect")
	int32 MinPoints = 0;

	/**
	 * The most whole steps the row's scale counts, or 0 for no cap. Copied onto the modifier's
	 * `FCataclysmStatModifier::ScaleMaxSteps`, which `UCataclysmStatPipeline::ScaledValue` caps by, as an enchantment
	 * row's is.
	 *
	 * SINCE THE DEMONIC TREE REWORK OF 2026-11-24. Issue #1815 kept this sheet without the column, because a passive
	 * modifier carried no cap and one written here would have been dropped. The Ritualist's Wall of Servants needs one,
	 * "You take 1% less damage for each minion you have, up to 20% less", and the owner answered that day that the
	 * per-minion damage reduction is capped at 20%: a cap of 20 steps of 1. The generator refuses a cap on a row with
	 * no scale, as `ValidateModifier` does.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect")
	int32 ScaleMaxSteps = 0;

	//~ THE PASSIVE ROW PORT OF 2026-11-24 (`plan_death_and_war.md`, slice B28).
	//
	// THE THIRTEEN FIELDS BELOW ARE `FCataclysmEnchantmentEffectRow`'S, SAME NAMES AND SAME MEANINGS, read there; this
	// comment does not restate them. They let a node DO something when an event happens -- restore health on a block,
	// gain a stack when hit, apply a bleed when retaliation is paid -- and carry a second condition and an offset on
	// its scale. A row stating `Action`, or scaled by `own_stacks` or `consecutive_hits`, is not read by
	// `UCataclysmPassiveTree::AccumulateInto`: `UCataclysmPassiveTree::EnchantmentRowsFor` copies it into an
	// enchantment row and the equipment's refresh hands that to `UCataclysmItemModifiers::AccumulateEnchantmentsInto`,
	// the builder every worn row goes through, so a passive action and a worn one are built by one piece of code.
	//
	// THE ROLL'S COLUMNS ARE NOT HERE (`ValueHigh`, `ScaleStepHigh`, `StackSecondsHigh`, `ConditionValueHigh`): a
	// passive row is paid per point and rolls nothing. Only `ValuePerPoint` is multiplied by the points; every field
	// below is the row's whatever the points.
	//
	// MARKED `DataTableImportOptional`, the engine's own metadata for a column a CSV may leave out: the importer
	// (`UDataTable::GetTablePropertyArray`, UE 5.8 DataTable.cpp, under WITH_EDITOR) reports every other struct field
	// missing from a CSV's header as a problem. The generator always writes all fourteen, and
	// `tools/tests/test_passive_rows_carry_the_action_columns.py` holds the written header to them; the mark lets a
	// test build a table from a CSV naming only the columns it uses, as the tables written before the port do.

	/** See `FCataclysmEnchantmentEffectRow::Action`. Empty on a row that changes a stat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	FString Action;

	/** See `FCataclysmEnchantmentEffectRow::ActionEvent`. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	FString ActionEvent;

	/** See `FCataclysmEnchantmentEffectRow::FractionOf`. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	FString FractionOf;

	/** See `FCataclysmEnchantmentEffectRow::StackSeconds`. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	float StackSeconds = 0.0f;

	/** See `FCataclysmEnchantmentEffectRow::ScaleOffset`. Read on a stat row too, by `AccumulateInto`. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	float ScaleOffset = 0.0f;

	/** See `FCataclysmEnchantmentEffectRow::EverySeconds`. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	float EverySeconds = 0.0f;

	/** See `FCataclysmEnchantmentEffectRow::EveryNth`. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	int32 EveryNth = 0;

	/** See `FCataclysmEnchantmentEffectRow::Condition2`. Read on a stat row too, by `AccumulateInto`. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	FString Condition2;

	/** See `FCataclysmEnchantmentEffectRow::ConditionValue2`. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	float ConditionValue2 = 0.0f;

	/** See `FCataclysmEnchantmentEffectRow::TriggerCooldown`. The generator writes its default, as there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	float TriggerCooldown = 0.0f;

	/** See `FCataclysmEnchantmentEffectRow::EventValue`. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	float EventValue = 0.0f;

	/** See `FCataclysmEnchantmentEffectRow::Ailment`. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	FString Ailment;

	/** See `FCataclysmEnchantmentEffectRow::DamageShare`. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	float DamageShare = 0.0f;

	/**
	 * From which point a row with `MinPoints` is paid per point, or 0 for once. The passive row port of 2026-11-24,
	 * for a node sentence's "per point" inside an "At N points" clause.
	 *
	 * 0 KEEPS THE RULE OF ISSUE #1755: from `MinPoints`, `ValuePerPoint` once. A number from 1 up pays `ValuePerPoint`
	 * for every point from that one on: Tempered Steel's "At 6 points: These bonuses are doubled while at maximum
	 * Fervour" is `MinPoints` 6 and 1 here (all its points), and Tinkerer's "From 6 points: Your gadgets have 8%
	 * increased HP for the sixth point and each one after it" is `MinPoints` 6 and 6 here. The generator refuses
	 * it on a row with no `MinPoints`, and above it. `UCataclysmPassiveTree::PointsPaid` reads it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	int32 PerPointFrom = 0;

	/**
	 * The chance per point, in percent, that a class resource row pays when its event happens, or 0 for every time.
	 * The Death trees' slice C6b3 (2026-11-25), ruled for Tear Loose: "a 2% chance per point to give you 1 Fervour".
	 * A ROW WITH A CHANCE IS PAID PER POINT IN ITS CHANCE AND NOT IN ITS AMOUNT: `UCataclysmPassiveTree::
	 * EnchantmentRowsFor` multiplies this by the points and leaves `ValuePerPoint` as the amount each success pays. The
	 * generator refuses it on any row whose `Action` is not `class_resource`, and outside 0 to 100.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	float ChancePercent = 0.0f;

	/**
	 * The number of points from which a row stops applying, or 0 for no upper limit. The Saboteur's rows of 2026-11-25,
	 * on the coordinating session's ruling for Durable Modifications' "+3% damage reduction per point
	 * (multiplicative). At 4 points: This damage reduction is doubled while above 50% maximum Fervour": its 3% a point
	 * above 50% holds at 1 to 3 points and stops at 4, where 6% a point takes over, so the two never multiply together.
	 *
	 * EXCLUSIVE: a row with `MaxPoints` 4 applies at 3 points and not at 4. The generator keeps it above `MinPoints` and
	 * from 2 up. `UCataclysmPassiveTree::PointsPaid` reads it. AN EMPTY CELL IS NO LIMIT, so a row written by a script
	 * that does not know the column is paid as before.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	int32 MaxPoints = 0;

	/**
	 * The stat whose seconds lengthen this row's own stacks, or empty for none. The Soul Collector tree's slice 5
	 * (2026-12-20), as the coordinating session ruled for Unbroken Chain, "Kills in a chain may be 0.25 seconds further
	 * apart per point": `kill_chain_seconds` on the four chain nodes' kill-stack rows, so the selection is in the data.
	 * `UCataclysmPassiveTree::EnchantmentRowsFor` hands the stack keys of these rows over, and a stack granted on a kill
	 * under one of them lasts `UCataclysmAbilitySystemComponent::KillChainSecondsHeld` longer. A PASSIVE ROW ONLY: the
	 * Enchantment Effects table has no such column. AN EMPTY CELL IS NONE, so a row written by a script that does not
	 * know the column is not lengthened.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive Effect", meta = (DataTableImportOptional))
	FString StackSecondsFrom;
};

/**
 * What one enchantment grants: one stat, one bucket, one value. Source: the
 * Enchantment Effects sheet of `docs/All_Things_Cataclysm.xlsx`. Issue #45.
 *
 * THE SHAPE OF FCataclysmPassiveEffectRow ABOVE, AND FOR THE SAME REASON. An
 * enchantment says what it does in a sentence written for a player and carries
 * no stat, no bucket and no number a machine can read, so those are written in
 * a sheet beside it. The passive trees' numbers are written the same way, which
 * the project owner chose on 2026-08-25.
 *
 * AN ENCHANTMENT WITH NO ROW GRANTS NOTHING, and that is the ordinary case. A
 * row is written for an enchantment once the game has what its sentence needs.
 *
 * SEVERAL ROWS MAY NAME THE SAME ENCHANTMENT, and all of them apply, so one
 * sentence can move two stats. The row name is the enchantment with `#1`, `#2`
 * and so on after it.
 *
 * `tools/generate_datatables.py` REFUSES THREE KINDS OF ROW when it writes the
 * file: one naming an enchantment that does not exist or whose words it does
 * not repeat exactly, one stating a RANGE on a set row (each of a set's rows
 * states one number, because an item records only the set's lowest threshold
 * row), and one stating a range that its enchantment's words do not state. A
 * row naming a set row is accepted: set bonuses are authored here like any
 * other and granted by piece count in `CataclysmItem.cpp`. This said the
 * generator refused any row naming a set, and it never did. Issue #1621.
 */
USTRUCT(BlueprintType)
struct FCataclysmEnchantmentEffectRow : public FTableRowBase
{
	GENERATED_BODY()

	/**
	 * The enchantment: a row name in `game/Data/EnchantmentsPositive.csv` or
	 * `EnchantmentsNegative.csv`, which is what an item stores.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	FString Enchantment;

	/** A stat name as `game/Data/ClassStats.csv` and `Attributes.csv` spell it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	FString Stat;

	/**
	 * Which of the three buckets the value lands in: `flat`, `increased` or
	 * `more`, read off the sentence's own wording. A "less" is a negative
	 * `more`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	FString ValueKind;

	/**
	 * The value at the lowest roll: percentage points for `increased` and
	 * `more`, and the stat's own units for `flat`.
	 *
	 * THE TWO COLUMNS ARE THE TWO ENDS OF THE RANGE THE SENTENCE STATES, IN THE
	 * SENTENCE'S ORDER AND WITH THIS ROW'S SIGN. "Reduced by 30%-50%" is
	 * ValueLow -30 and ValueHigh -50, so the highest roll gives the larger
	 * reduction, which is what the hover text reads. "Low" and "high" name the
	 * roll, not the size of the number. A row whose sentence states one number
	 * carries it in both. Where each item's roll landed is on
	 * FCataclysmRolledEnchantment, and `UCataclysmItemValues::EnchantmentValue`
	 * turns the two ends and the roll into one number.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float ValueLow = 0.0f;

	/** The value at the highest roll. See ValueLow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float ValueHigh = 0.0f;

	/** Tags a skill must carry for this to apply to it. Empty applies to all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	FString RequiredTags;

	/**
	 * A state of the character this only applies in, or empty for always.
	 * The names are `CONDITIONS` in `tools/generate_datatables.py`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	FString Condition;

	/** What the condition compares against. A percentage for health. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float ConditionValue = 0.0f;

	/**
	 * A state of the character this bonus's size grows with, or empty for a
	 * fixed one. The names are `SCALES` in `tools/generate_datatables.py`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	FString Scale;

	/** How large one whole step of that state is, in the state's own units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float ScaleStep = 0.0f;

	/**
	 * The pool this row MOVES when its event happens, or empty for a row that
	 * changes a stat instead. `POOL_ACTIONS` in `tools/generate_datatables.py`
	 * is the list, and `UCataclysmAbilitySystemComponent::PoolAttributesFor`
	 * turns a name into the two attributes it needs -- what is held and the most
	 * that can be.
	 *
	 * A ROW DOES ONE OR THE OTHER. A stat row changes a number the pipeline
	 * reads when something asks for it; an action row moves a pool at the moment
	 * an event happens and then is over. The generator refuses a row naming
	 * both, and refuses one naming neither.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	FString Action;

	/**
	 * The event that moves the pool, without the `seconds_after_` a condition
	 * name carries: `block`, `dodge`, `hit_taken` and the rest.
	 *
	 * THE SAME EVENTS THE CLOCK CONDITIONS ASK ABOUT, and deliberately so: a
	 * clock asks "within N seconds of X" and an action happens AT X, which is
	 * two questions about one list. Every one of them is already a `NoteX()` on
	 * `UCataclysmAbilitySystemComponent`, called at the event's own site, so an
	 * action needs no subscription of its own.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	FString ActionEvent;

	/**
	 * What the percentage is a percentage OF: `maximum` or `current`. Empty
	 * means maximum.
	 *
	 * BOTH ARE AUTHORED AND THEY DIFFER ON A HURT CHARACTER. "Restore 5% of
	 * your maximum HP" and "drain 3% of your current HP" are different amounts
	 * at half health, and the second can never empty the pool by itself.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	FString FractionOf;

	/**
	 * The most whole steps the scale counts, or 0 for no cap. Issue #1815:
	 * "up to 10 stacks" is 10. Copied onto the modifier's `ScaleMaxSteps`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	int32 ScaleMaxSteps = 0;

	/**
	 * How long a row's own stacks last after the last one was granted, for a
	 * row scaled by `own_stacks`; 0 otherwise. Issue #1833: "for 5 seconds,
	 * up to 5 stacks" is 5 here and 5 in `ScaleMaxSteps`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float StackSeconds = 0.0f;

	/**
	 * How much of the scale's reading is not counted, or 0 for none. Issue
	 * #1686: "for every 10 class points spent above 100" is 100. Copied onto
	 * the modifier's `ScaleOffset`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float ScaleOffset = 0.0f;

	/**
	 * The period of a row granting on a clock, in seconds, or 0 for a row that
	 * grants on an event. Issue #1833: "Every 10 seconds gain a stack of
	 * momentum" is 10, with `ActionEvent` `every_seconds`. Counted only while
	 * the character is in combat, ruled 2026-09-24.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float EverySeconds = 0.0f;

	/**
	 * N for an "every Nth" action row, or 0. Issue #1833, phase 2: "Every
	 * third cast of your spells cost 20%-80% of your current mana" is 3, with
	 * the action `nth_spell_mana_cost`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	int32 EveryNth = 0;

	/**
	 * The step's highest end when the step rolls with the value, or 0 when
	 * `ScaleStep` is the one step. Issue #1833, the kill counter: "for every
	 * 100,000-500,000 kills" is 100,000 to 500,000, and the item's roll picks
	 * the step where it picks the value, so the hover text, which shows both
	 * numbers at that roll, and the effect agree. See
	 * `UCataclysmItemModifiers::RolledScaleStep`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float ScaleStepHigh = 0.0f;

	/**
	 * The stacks' longest time when how long they last rolls with the value, or
	 * 0 when `StackSeconds` is the one time. Issue #1833, ruled 2026-09-30:
	 * "Killing an enemy triggers a 1-2 second global cooldown on all your
	 * skills" is 1 to 2, and the item's roll picks the time where it picks the
	 * value, as `ScaleStepHigh` does for a step. See
	 * `UCataclysmItemModifiers::RolledStackSeconds`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float StackSecondsHigh = 0.0f;

	/**
	 * A second state the character must be in as well, or empty for none.
	 * Issue #1833, ruled 2026-09-30 under the owner's delegation: "While
	 * stationary you take 20%-35% increased damage from ranged attacks" is
	 * `while_stationary` in `Condition` and `hit_is_ranged_attack` here. BOTH
	 * MUST HOLD, the literal reading of every sentence that names two.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	FString Condition2;

	/** What the second condition compares against, as `ConditionValue` does. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float ConditionValue2 = 0.0f;

	/**
	 * The first condition's threshold at the highest roll when it rolls with the
	 * value, or 0 when `ConditionValue` is the one threshold. Issue #1833, ruled
	 * 2026-09-30: "Your abilities are free when above 80%-95% hp" is 80 to 95,
	 * and the item's roll picks the threshold where it picks the value, as
	 * `ScaleStepHigh` does for a step, so the hover text and the effect agree.
	 * See `UCataclysmItemModifiers::RolledConditionValue`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float ConditionValueHigh = 0.0f;

	/**
	 * The seconds an action row waits after it fires before it may fire again,
	 * or 0 for none. Issue #1833 group D, ruled 2026-09-30 under the owner's
	 * delegation, building the judgement of 2026-09-11: a trigger that states no
	 * cooldown waits 0.25 s when a hit dealt or taken fires it.
	 *
	 * THE DEFAULT IS WRITTEN BY THE GENERATOR, not applied here, so the table
	 * says what each row does: `tools/generate_datatables.py` writes 0.25 for a
	 * row that moves a pool, resets or reduces a cooldown or applies a random
	 * damage over time on a hit-fired event when the cell is empty, and an
	 * explicit 0 stays 0. See `FCataclysmPoolAction::TriggerCooldownSeconds`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float TriggerCooldown = 0.0f;

	/**
	 * A threshold the row's Action Event needs, or 0. Issue #1833 group D part
	 * 2, ruled 2026-09-30: `health_falls_below` reads it as the share of
	 * maximum health, in percent, that health must fall from at or above to
	 * below. "When your health falls below 10%" is 10. SOME OTHER EVENTS AND
	 * ACTIONS GIVE IT A MEANING OF THEIR OWN, and the generator refuses it where
	 * nothing reads it: see `FCataclysmPoolAction::EventValue`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float EventValue = 0.0f;

	/**
	 * The ailment a remaining damage action is limited to, or empty. Issue #1833
	 * group D part 4, ruled 2026-10-01: one of Bleed, Poison, Disease, Necrosis
	 * and Burn, required on `dot_remaining_target` and refused on every other
	 * action. "Necrosis effects deal 20%-40% of their remaining damage" is
	 * Necrosis.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	FString Ailment;

	/**
	 * The share of its damage a repeated skill deals, in percent, or 0 for the
	 * whole. Mechanism B2, ruled 2026-10-05: "Each skill has a 20%-40% chance to
	 * cast a duplicate at 50% damage" is 50. Read by the `repeat_skill` action
	 * alone; `tools/generate_datatables.py` refuses it on every other row and
	 * writes 0 for an empty cell. See `FCataclysmPoolAction::RepeatSharePercent`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect")
	float DamageShare = 0.0f;

	/**
	 * The chance, in percent, that a class resource row pays, or 0 for every time. The Death trees' slice C6b3
	 * (2026-11-25). NOT A COLUMN OF THE ENCHANTMENT EFFECTS SHEET: only a passive row states one, and
	 * `UCataclysmPassiveTree::EnchantmentRowsFor` copies it here, sized by the points. `tools/generate_datatables.py`
	 * writes 0, every time, on every row of `game/Data/EnchantmentEffects.csv`, so the table has the column as every
	 * property of this struct must. See `FCataclysmPoolAction::ChancePercent`.
	 *
	 * MARKED `DataTableImportOptional`, as the passive row's copy is: the generated CSV always writes it, and a table a
	 * test builds from a CSV naming only the columns it uses reads without it, at 0, every time. Window death3-w3 found 45
	 * such tests refused with "Expected column 'ChancePercent' not found in input" while it was not.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect", meta = (DataTableImportOptional))
	float ChancePercent = 0.0f;

	/**
	 * A TAG ROW: the tags it puts on the skills its `RequiredTags` reach, as a comma list. Ruled by the owner 2026-12-09:
	 * an enchantment can add or remove a skill's tags. A row with this or `RemovesTags` written is neither a stat row nor
	 * an action row; the generator refuses one that also names a stat, an action, a condition or a value. Shield Bash's
	 * throw is the first. `UCataclysmItemModifiers::AccumulateEnchantmentsInto` makes it an `FCataclysmSkillTagChange`.
	 * Optional on import, as `ChancePercent` is, for a test table that names only the columns it uses.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect", meta = (DataTableImportOptional))
	FString AddsTags;

	/** The tags a tag row takes off the skills it reaches. See `AddsTags`. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect", meta = (DataTableImportOptional))
	FString RemovesTags;

	/**
	 * THE TAGS THE EVENT THAT GRANTS AN OWN STACK MUST CARRY, as a comma list, apart from `RequiredTags`, which scope
	 * the stat the stack raises and never the grant. 2026-12-16, the Heavy cooldown rows: "Using Recoil Dash grants
	 * your heavy skills 30% increased attack speed for 3 seconds" is granted by Recoil Dash's use and raises Heavy
	 * skills' speed. `UCataclysmItemModifiers::AccumulateEnchantmentsInto` copies these into the stack action's own
	 * `RequiredTags`, which `PoolActionAllowed` judges against the event's tags. The generator refuses them on any row
	 * but a stat row scaled by `own_stacks`. Optional on import, as `ChancePercent` is.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment Effect", meta = (DataTableImportOptional))
	FString EventTags;
};
