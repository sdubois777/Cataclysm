// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
// For ECataclysmStatBucket, the bucket a self buff's `Grants` entry joins (W6, issue #2972).
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "CataclysmSkillShape.generated.h"

/**
 * Which shared template runs a skill.
 *
 * EIGHT SHAPES FOR 398 ROWS. Issue #37 asks for shared templates rather than
 * sixteen one-off implementations, because the full weapon-and-damage-type
 * matrix is 398 rows and bespoke work on the first sixteen would make the other
 * 382 unaffordable.
 *
 * THIS LIST AND `SHAPE_PARAMS` IN `tools/generate_datatables.py` MUST AGREE. When
 * they did not, the consequence was silent: `Deployable` was added to the
 * generator on issue #338 and not here, so the three skills naming it read as
 * None, were granted the placeholder ability, and filled their slot doing
 * nothing for as long as nobody ran the full automation suite. Issue #621.
 *
 * THE LIST IS NOT INVENTED. Path of Exile's own `active_skill_types` list, which
 * ships in its data files, carves the same joints: Projectile, Melee,
 * MeleeSingleTarget, Movement, Blink, Travel, Aura, Buff, Minion, CreatesMinion,
 * Channel and AppliesCurse are all separate entries in it. Seven is that list
 * collapsed to what the sixteen designed Demonic skills actually need.
 *
 * WHAT IS NOT A SHAPE: the persistent burning ground zone. Eight of the sixteen
 * leave one behind whatever else they do -- Molten Cleave is a strike that also
 * leaves slag, Emberhurl is a projectile that also leaves a burning flight path
 * -- so it is a rider every shape can carry, not a shape of its own. Issue #37's
 * own table hints at this: every other entry names skills, and that one says
 * "used by most of the above".
 */
UENUM(BlueprintType)
enum class ECataclysmSkillShape : uint8
{
	/** No behaviour designed yet. The slot is filled and nothing happens. */
	None			UMETA(DisplayName = "None"),

	/** Hits everything in a cone or ring around the caster, once or repeatedly. */
	Strike			UMETA(DisplayName = "Strike"),

	/** Travels out from the caster, hitting what it passes or where it lands. */
	Projectile		UMETA(DisplayName = "Projectile"),

	/** Grants an effect to the caster for a duration. */
	SelfBuff		UMETA(DisplayName = "Self Buff"),

	/** Moves the caster: a leap, a charge or a blink. */
	Movement		UMETA(DisplayName = "Movement"),

	/** Spawns minions that fight for the caster. They walk to the enemy. */
	Summon			UMETA(DisplayName = "Summon"),

	/**
	 * Places machines that stay where they are put. A turret, a ballista, a
	 * spike trap.
	 *
	 * THE SPLIT FROM Summon IS BEHAVIOURAL, not a naming preference: a summon
	 * spawns things that walk to the enemy, a deployable places things that do
	 * not move. The data already carried it as a tag -- Bolt Turret, Ballista
	 * and Iron Fortress all have Type.Deployable -- before it was a shape.
	 */
	Deployable		UMETA(DisplayName = "Deployable"),

	/** A radius around the caster, held as a toggle or for a duration. */
	Aura			UMETA(DisplayName = "Aura"),

	/** Applies an effect to enemies at range without necessarily damaging them. */
	Debuff			UMETA(DisplayName = "Debuff"),
};

/** How a Movement skill travels. */
UENUM(BlueprintType)
enum class ECataclysmMovementMode : uint8
{
	/** An arc to the destination, hitting on landing. Infernal Plunge. */
	Leap			UMETA(DisplayName = "Leap"),

	/** A run along the ground, hitting everything on the way. Cinder Rush. */
	Charge			UMETA(DisplayName = "Charge"),

	/** Instant, hitting at both ends and nothing between. Emberstep. */
	Blink			UMETA(DisplayName = "Blink"),

	/**
	 * The caster and one of its own minions exchange places. Vesselstep.
	 *
	 * THE ONLY MOVEMENT THAT COSTS SOMETHING THE PLAYER OWNS. A blink needs
	 * only a destination; this needs a creature standing somewhere useful, so
	 * the Staff's minions become a mobility resource as well as a damage one.
	 *
	 * WITH `SwapsWithEnemy=1` IT IS AN ENEMY INSTEAD of a minion (`bSwapsWithEnemy` below): the Void Dagger's Trade
	 * Places, 2026-12-22.
	 */
	Swap			UMETA(DisplayName = "Swap"),

	/**
	 * A return to a mark left earlier rather than a departure. Echo.
	 *
	 * WHAT SEPARATES IT FROM Blink is which end the player chooses. Ashwalk
	 * picks where to arrive; Echo picked that when it left, and chooses only
	 * when to go back.
	 */
	Recall			UMETA(DisplayName = "Recall"),

	/**
	 * Repeats, arriving at one enemy after another for as long as it runs.
	 * Everywhere at Once.
	 *
	 * A MOVEMENT THAT IS ALSO AN ULTIMATE, and the only one. It is why Movement
	 * reads Duration and Interval, which until 2026-09-01 only Strike, Summon
	 * and Deployable did.
	 */
	Flicker			UMETA(DisplayName = "Flicker"),

	/**
	 * Into an enemy's body, where nothing can touch the caster, and out through its back when the key is let go or the
	 * row's `Duration` is up. Under Its Skin, 2026-12-22 (`UCataclysmMovementSkill::StepInside`).
	 */
	Inside			UMETA(DisplayName = "Inside"),
};

/**
 * One kind of minion a skill produces, and how many of it.
 *
 * A LIST RATHER THAN ONE NAME, because Iron Fortress deploys two ballistae AND
 * three spike traps, which no single key and value can say. The Shape Params
 * cell writes it as `Ballista:2, SpikeTrap:3`.
 *
 * THE NAME IS NOT VALIDATED HERE. `validate_minion_references` in
 * `tools/generate_datatables.py` refuses a name the Minion Types sheet does not
 * have, so a generated table cannot carry one. Repeating that check in C++ would
 * be a second copy of the list that could go stale.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmMinionSpawn
{
	GENERATED_BODY()

	/** The row name in the Minion Types sheet, such as "Ballista". */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString Type;

	/** How many of that type. Always one or more; the generator refuses zero. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	int32 Count = 0;
};

/**
 * One stat a self buff grants its caster while it runs: one entry of a `Grants=stat:kind:value, ...` cell. The War
 * weapon skills' W6 (issue #2972, ruled by the coordinating session 2026-11-28): Battle Rage writes
 * `Grants=damage:increased:15,attack_speed:increased:20`.
 *
 * THE STAT IS THE PIPELINE'S OWN NAME and the kind is the passive table's `ValueKind` word (flat, increased, more), read
 * here into the bucket it names. `UCataclysmSkillShapes::ParseParams` refuses any other stat or kind, and a value that
 * is not a number; `parse_grants` in `tools/generate_datatables.py` refuses the same, so a generated table carries none.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSkillGrant
{
	GENERATED_BODY()

	/** The stat-line name: `damage` (the skill-scoped damage modifiers) or an attribute's line, such as `armor`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FName Stat;

	/** The bucket the figure joins: flat, increased or more. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	ECataclysmStatBucket Bucket = ECataclysmStatBucket::Flat;

	/** The figure as written, before the caster's `buff_potency`. May be below nought (`damage_taken:more:-20`). */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float Value = 0.0f;

	/**
	 * THE OPTIONAL FOURTH PART OF AN ENTRY (the War weapon skills' slice WS4a, issue #2972, the WS4 plan's P2), one of
	 * three, each in the stat pipeline's own words and copied onto the modifier `UCataclysmSelfBuffSkill::LayGrants`
	 * builds:
	 *
	 * - `per=<scale>`: the figure is worth that much for each whole point of the scale, a step of 1. Combat Stance's
	 *   `damage:increased:1:per=block_chance`, "bonus damage equal to your current block chance percentage". On `damage`
	 *   alone, the one grant priced at the blow with the character's whole state; elsewhere it is refused.
	 * - `when=<condition>[/<value>]`: the figure holds only while the condition does, judged where the stat is asked.
	 * - `scope=<tag>`: the figure reaches only what carries the tag. Fortify's `damage:increased:20:scope=Element.War`
	 *   (War skills' blows), and Iron Skin's `debuff_duration_taken:increased:-60:scope=State.Staggered` (staggers laid
	 *   on the caster). On `damage` and `debuff_duration_taken` alone, the two whose askers pass a tag container: the
	 *   skill's tags, and the tag of the effect being laid.
	 *
	 * `Fixed`, `Always` and an invalid tag for an entry of three parts, which lays what it laid before WS4a.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	ECataclysmStatScale Scale = ECataclysmStatScale::Fixed;

	/** The scale's step, 1 for `per=`; nought for an entry with no scale. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float ScaleStep = 0.0f;

	/** The condition `when=` names, or `Always`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	ECataclysmStatCondition Condition = ECataclysmStatCondition::Always;

	/** What the condition compares against: the figure after the slash, nought when none is written. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float ConditionValue = 0.0f;

	/** The tag `scope=` names, or an invalid tag for none. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FGameplayTag Scope;

	/**
	 * Whether `AllySharePercent` shares this grant with allies (the War weapon skills' slice WS4b, issue #2972, P7): a
	 * `damage` or an `armor` entry of kind `increased`, above nought, with no fourth part. War Shout's
	 * `damage:increased:20` and `armor:increased:15`. THE SAME TEST AS `grant_is_shared_with_allies` IN
	 * `tools/generate_datatables.py`.
	 */
	bool IsSharedWithAllies() const
	{
		return (Stat == FName(TEXT("damage")) || Stat == FName(TEXT("armor"))) && Bucket == ECataclysmStatBucket::Increased
			&& Value > 0.0f && Scale == ECataclysmStatScale::Fixed && Condition == ECataclysmStatCondition::Always
			&& !Scope.IsValid();
	}
};

/**
 * One skill's numbers, read from the Shape Params cell of the Weapon Skills sheet.
 *
 * DISTANCES ARE HELD IN CENTIMETRES AND THE SHEET WRITES METRES. Unreal's world
 * unit is the centimetre and every design document in this project speaks in
 * metres, so a conversion has to happen somewhere. It happens once, here, at the
 * parse; the fields are named for the unit they hold so that a later reader
 * cannot mistake which side of the conversion they are on. A skill that hit a
 * hundredth of its written radius would still run, still spend mana and still
 * look almost right, which is the kind of failure this project keeps finding.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSkillShapeParams
{
	GENERATED_BODY()

	/** Metres per Unreal world unit is 1/100. Written once. */
	static constexpr float CentimetresPerMetre = 100.0f;

	// --- Reach ------------------------------------------------------------

	/** How wide the effect is, in centimetres. Zero hits nothing. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float RadiusCm = 0.0f;

	/** How far from the caster it reaches, in centimetres. Zero means at self. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float RangeCm = 0.0f;

	/** Full width of a Strike's cone, in degrees. 360 is a ring. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float AngleDegrees = 0.0f;

	/** How many enemies one use may affect. Zero means no limit. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	int32 MaxTargets = 0;

	// --- Time -------------------------------------------------------------

	/** Seconds the skill's own effect lasts. Zero is instant. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float Duration = 0.0f;

	/** Seconds between repeats while it lasts. Zero means it does not repeat. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float Interval = 0.0f;

	// --- Projectile -------------------------------------------------------

	/** How many enemies a projectile passes through. Zero stops at the first. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	int32 Pierce = 0;

	/** True when the projectile comes back, hitting a second time. Emberhurl. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bReturns = false;

	/** Centimetres per second. Zero means it arrives instantly, like a beam. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float SpeedCmPerSecond = 0.0f;

	/**
	 * How high a lobbed projectile rises above the straight line to where it
	 * lands, as a fraction of the distance thrown. Zero means it travels flat.
	 *
	 * A SHAPE RATHER THAN A SPEED, which is why it is not one. A lob follows real
	 * projectile motion, so there is no single speed to state: it is slowest at
	 * the top of its arc and fastest as it lands. The figure is not chosen
	 * either -- a projectile launched at 45 degrees, the angle that throws
	 * furthest, reaches an apex of one quarter of its range, which is why the
	 * Brute's thrown rock states 0.25.
	 *
	 * NO PLAYER SKILL STATES IT TODAY, AND ONE NOW CAN. Issue #1140. The word
	 * "read" used to do two jobs in this comment: the `Arc=` cell was parsed and
	 * the value it produced was used by nothing, so a designer could write
	 * `Arc=0.25`, watch it validate through `tools/generate_datatables.py`, and
	 * get a flat projectile with no error anywhere. `UCataclysmProjectileSkill`
	 * now hands it to `ACataclysmProjectile::LobFlightSecondsFor`, which is the
	 * same conversion the Corrupted Sentinel's Brimstone Mortar and the
	 * Gatekeeper's Soulfall use.
	 *
	 * ZERO MEANS FLAT AND EVERY ROW IS ZERO, so nothing in the game behaves
	 * differently until a row states an arc.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float ArcHeightFraction = 0.0f;

	// --- Movement ---------------------------------------------------------

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	ECataclysmMovementMode MovementMode = ECataclysmMovementMode::Blink;

	/** How far a hit enemy is pushed, in centimetres. Zero pushes nobody. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float KnockbackCm = 0.0f;

	// --- Summon -----------------------------------------------------------

	/** How many minions one use spawns. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	int32 Count = 1;

	/** The cap on minions alive at once. Zero means no cap. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	int32 MaxActive = 0;

	/**
	 * What the skill produces, and how many of each. Empty when it produces
	 * nothing.
	 *
	 * WITHOUT THIS EVERY SUMMON SPAWNED THE SAME THING. The parameter was
	 * written in the sheet from issue #338 and this parser rejected the whole
	 * cell as unreadable, so a skill naming a Ballista and one naming an Imp
	 * arrived here identical. Issue #622.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	TArray<FCataclysmMinionSpawn> Minions;

	/**
	 * Percent of its own type's health each thing produced is given, when the
	 * skill raises it. Zero means the type's own health, unchanged.
	 *
	 * NOT `HealthCostPercent`, WHICH IS A DIFFERENT NUMBER ENTIRELY. That one is
	 * a cost in the caster's own health, which Blood Pyre charges. This one
	 * makes what a skill deploys tougher than the same machine deployed by
	 * something else, and Iron Fortress is the only skill that states it, at
	 * 150.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float MinionHealthPercent = 0.0f;

	// --- Scaling ----------------------------------------------------------

	/**
	 * Percentage points of MORE damage per unit of ScalingSource -- the
	 * multiplicative bucket, which applies separately from every additive
	 * source on the character.
	 *
	 * REPLACED `IncreasePerBurning` ON 2026-09-01. That key said one thing in
	 * two ways at once: what the number was per, and which bucket it joined.
	 * Burning Wrath was the only skill that wrote it, and it was written into
	 * the additive bucket where it competed with every gear affix the character
	 * wore. The project owner's reading is that a skill is chosen the way a
	 * passive node is chosen, so it may use the wording section VI reserves for
	 * things a drop cannot hand you by accident.
	 *
	 * Burning Wrath is now "4% more damage for every enemy currently
	 * burning within 15 meters": this is 4, ScalingSource is Burning, and the
	 * count is taken once when the buff goes up.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float MoreDamagePer = 0.0f;

	/**
	 * A self buff whose bonus grows with time and falls while its holder moves: the Greatsword's Unbroken, "While you stand
	 * still you gain 12.5% more damage every second, up to 50% ... While you move, the bonus falls by 10% every second."
	 * `MoreDamagePer` with `ScalingSource=Second` is what a second standing adds, `MostMoreDamage` the most it reaches, and
	 * `MovingLosesMoreDamage` what a second of moving takes, all in percentage points of more damage. A row states both or
	 * neither. Counted in steps of a tenth of a second (`UCataclysmSelfBuffSkill::StandingBeat`). Issue #1171, the owner,
	 * 2026-12-23.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float MostMoreDamage = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float MovingLosesMoreDamage = 0.0f;

	/**
	 * Percentage points of MORE damage on a blow landed from behind.
	 *
	 * ONE ROW STATES IT: the Dagger's Emberpierce, "the strike deals 40% more
	 * damage from behind". Its sentence had no parameter at all until 2026-09-02,
	 * so the row read as finished and dealt the same damage from every side.
	 *
	 * `PER`-LESS, UNLIKE `MoreDamagePer` ABOVE, AND THAT IS THE DIFFERENCE. That
	 * one is a rate multiplied by a count of something, so it needs a
	 * `ScalingSource` to say what it counts. This is a flat multiplier applied
	 * once when a condition holds, and the condition is geometric rather than
	 * countable.
	 *
	 * IT IS THE `more` BUCKET AND NOT THE `increased` ONE, which is why the name
	 * says so. `UCataclysmSkillTemplate::HitTargets` multiplies the skill's own
	 * damage percent by it, and everything else the design's pipeline applies --
	 * the character's increases, its other more multipliers, the target's
	 * mitigation -- is applied to that result.
	 *
	 * WHICH BLOWS COUNT IS `UCataclysmSkillEffects::IsBehind`, or the whole skill
	 * when its row states `RearHits=1`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float MoreDamageFromBehind = 0.0f;

	/**
	 * Percentage points of INCREASED damage per unit of ScalingSource -- the
	 * additive bucket, summed and applied once.
	 *
	 * TWO KEYS RATHER THAN ONE WITH A BUCKET BESIDE IT, deliberately. Which
	 * bucket a number joins is the single most important thing about a damage
	 * number in this design, and a shared key would have put the two one typo
	 * apart. Searing Hook writes this one, at 1 per percent of maximum health
	 * missing.
	 *
	 * WHAT IT MOVES IS THE SKILL'S OWN DAMAGE PERCENT, not the character's
	 * increases sum. `UCataclysmSkillTemplate::ScaledDamagePercent` is where it
	 * is applied and its comment carries the reasoning: every row using this
	 * describes the result as a percentage of weapon damage, and
	 * `MaxDamagePercent` below is written in that same unit, so a bonus put into
	 * the character's sum could not be capped by it at all. What the bucket
	 * still decides is how this combines with `MoreDamagePer` on one skill --
	 * summed against multiplied.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float IncreasedDamagePer = 0.0f;

	/** Seconds added to the skill's own duration per unit of ScalingSource. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float DurationPer = 0.0f;

	/**
	 * The most a skill `DurationPer` lengthens may run in all, in seconds, or nought for no ceiling. `MaxDuration=8`,
	 * the Death draft's N10, slice DS3: the Sword's Danse Macabre, "adds half a second to it, up to 8 seconds in all",
	 * read by `UCataclysmMovementSkill::NoteADeathWhileItRuns`. The generator refuses it beside no `DurationPer` or
	 * below the skill's own `Duration`. Butcher's Heat states none: "the bonus has no ceiling".
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float MaxDuration = 0.0f;

	/**
	 * What the three keys above count, as written in the sheet.
	 *
	 * One of Kill, Burning, Second, Meter, HitTaken, Consume, Consumed, Bounce,
	 * Pierced, Pinned or HealthMissing. The generator holds that closed list and
	 * refuses anything else, so this is stored rather than validated again here.
	 *
	 * EIGHT OF THE ELEVEN ARE ACTED ON. `Burning`, `Kill` and `Pinned` by
	 * UCataclysmSelfBuffSkill -- the first and third counted once when the buff
	 * goes up, the second counted forward as kills happen; `HealthMissing`,
	 * `Consumed` and `Consume` by UCataclysmSkillTemplate::ScalingUnits, which is
	 * asked once per blow; and `Bounce` by UCataclysmProjectileSkill, which
	 * counts how far along a chain of glances a hit is.
	 *
	 * AND `Pierced` BY THE SHOT ITSELF SINCE 2026-12-21: each contact counts the enemies the shot has already landed on
	 * (`UCataclysmProjectileSkill::FireOneOfTheUse`, `ACataclysmProjectile::HitOne`), the Void Spear's Lance of Nothing.
	 *
	 * THE REMAINING THREE -- Second, Meter and HitTaken -- are read so the
	 * design can state them and scale by nothing, which is the state
	 * StunSeconds is in and is recorded rather than hidden. A skill naming one
	 * deals its plain damage. All three belong to the Greatsword and issue
	 * #1141 carries them. (That paragraph predates the counts some of them
	 * since gained, and but for `Pierced` is kept as written.)
	 *
	 * `Fervour` IS A TWELFTH, issue #2885 slice DS3, the Death draft's N7: the
	 * Fervour held, read by a Strike's blow (`UCataclysmSkillTemplate::
	 * ScalingUnits`, Grim Swath) and by a self buff's bonus as it changes
	 * (`UCataclysmSelfBuffSkill::ScalingCount`, Cold Blood). The generator
	 * refuses it on any other shape.
	 *
	 * `FervourSpent` IS A THIRTEENTH, slice DS4, the Death draft's N13: the
	 * Fervour this use spent, its cost and everything else held, when its row
	 * states `SpendsAllFervour=1` (`UCataclysmSkillTemplate::
	 * FervourSpentThisUse`, the Wand's Requiem). The generator refuses it
	 * without that key.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString ScalingSource;

	/**
	 * Ceiling on a skill whose damage scales, as percent of weapon damage.
	 *
	 * APPLIED AFTER THE SKILL'S OWN SCALING AND BEFORE THE CHARACTER'S, by
	 * UCataclysmSkillTemplate::ScaledDamagePercent. Extinction states 500 and
	 * the Sword's Ultimate slot supplies its base, so what this caps is how far
	 * consuming many fires at once can carry one blow -- not what a character's
	 * gear and passive tree then multiply it by. Capping after those would put a
	 * ceiling on the whole character, which no row asks for.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float MaxDamagePercent = 0.0f;

	/**
	 * Floor for a charged skill released at once, as percent of weapon damage.
	 *
	 * READ BY `UCataclysmStrikeSkill::ChargedDamagePercent`, which runs the
	 * swing's percent from here up to MaxDamagePercent across ChargeTime. The
	 * Greatsword's Backswing is the only row that states one: "the swing lands
	 * for 175% weapon damage at once, rising to 350% if you hold the full 2
	 * seconds."
	 *
	 * AND STATING ONE IS WHAT MAKES A HELD SKILL RELEASABLE EARLY AT ALL, which
	 * is the part that is not obvious from the name. A floor is what an early
	 * release lands for, so a charged row without one has no answer for being
	 * let go early and does not accept the key coming up: The Whole Weight says
	 * "hold it for 3 seconds" and names being killed as the only escape.
	 * `UCataclysmStrikeSkill::InputReleased` is where that is decided.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float MinDamagePercent = 0.0f;

	// --- Self buff --------------------------------------------------------

	/** Percentage points added to the caster's attack range. Coil of Embers. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float RangeIncrease = 0.0f;

	/**
	 * Centimetres a running self buff adds to its holder's melee reach; nought for none. `MeleeReachMetres=3`, on a
	 * SelfBuff. Issue #2885, the Death draft's N21, slice DS4: the Spear's Grim Reach, "your attacks reach 3 meters
	 * farther". NOT `RangeIncrease`, a percentage that lengthens no strike carrying an area tag: this is added beside
	 * the flat `melee_reach_metres` stat in `UCataclysmSkillTemplate::MeleeReachBonusCm`, after area of effect and a
	 * range increase, to every melee strike, the basic attack among them.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float MeleeReachCm = 0.0f;

	/**
	 * True when a self buff's `Ailment`, `Effect` and `ForcedMovement` are laid by every blow its holder lands while it
	 * runs, and its `Effect` is not granted to its holder. `EveryBlow=1`, on a SelfBuff. Issue #2885, the Death draft's
	 * N17, slice DS4: the Fist's Hemlock ("every blow you land while it lasts Poisons what it hits"), the Whip's Death
	 * Grip ("every blow you land drags what it hits 1 meter toward you") and the Spear's Grim Reach ("every hit you land
	 * Cripples what it hits"). `UCataclysmSelfBuffSkill::NoteBlowLanded` lays them, as Groundbreaker's fissure is laid.
	 * `PullsNeighboursWithin` below turns the row's Pull from the enemy struck onto the enemies near it (2026-12-21).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bEveryBlow = false;

	/**
	 * True when, while a self buff runs, each critical strike its holder lands strikes again for the row's Damage
	 * Percent: at the enemy struck, or the nearest within the row's `Radius` of it if that blow killed it; at most one a
	 * quarter second; a strike of the buff's own calls no other. `StrikesOnCritical=1`, on a SelfBuff. Issue #2885, the
	 * Death Crossbow draft's C2, slice DS5: the Crossbow's Carrion Crows, "each time you land a critical strike, a crow
	 * dives at the enemy you struck for 40% weapon damage ... At most four crows dive each second, and a crow's own
	 * critical strike calls no other". `UCataclysmSelfBuffSkill::CriticalStrikeHeard`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bStrikesOnCritical = false;

	// --- Riders every shape may carry -------------------------------------

	/** True when the skill sets what it hits alight. Fifteen of sixteen do. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bBurns = false;

	/**
	 * True when a running buff sets alight whatever strikes its holder in melee.
	 *
	 * ONE ROW STATES IT: the Greataxe's Burning Wrath, "while it lasts, any enemy
	 * that strikes you in melee is set alight". That sentence had no parameter at
	 * all until 2026-09-02, and the row's `Burn=1` beside it was not enough on its
	 * own -- a self buff's `Burn` says the skill burns and not WHOM, and the
	 * Spear's Held Fast states the same flag while meaning "the pinned enemies
	 * inside my radius, once a second".
	 *
	 * A SEPARATE KEY RATHER THAN A READING OF `Burn`, because the two rows would
	 * otherwise be indistinguishable and a third would have no way to say which it
	 * meant. It is the same argument that split `EffectDuration` from `Duration`.
	 *
	 * NOT READ OFF `Trigger.OnHit` IN THE TAGS CELL EITHER, though five rows carry
	 * it. That tag does not say which direction the hit went: Slipstream and
	 * Groundbreaker carry it for blows their holder LANDS, and this row and
	 * Martyr's Ember carry it for blows their holder TAKES. A parameter that meant
	 * two opposite things depending on the row would be worse than none.
	 *
	 * MELEE ONLY, WHICH THE ROW SAYS AND WHICH MATTERS. A character shot from
	 * across the room, or standing in a fire somebody else lit, sets nothing
	 * alight. `UCataclysmSkillTemplate::NoteBlowTaken` is told about every blow
	 * and the buff refuses the ones that were not melee.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bBurnsAttackers = false;

	/**
	 * What the caster cannot be subjected to while this skill runs, as written
	 * in the sheet. More than one may be named, comma separated.
	 *
	 * THE DESIGN ALREADY SANCTIONS THIS AND ALREADY NAMES FIVE SKILLS THAT USE
	 * IT. Section VI: "outright immunity to displacement still exists, as a skill
	 * effect rather than as a rule. Living Pyre, Unstoppable Force and Forge
	 * Stance each state that their user cannot be knocked back, and Bull Rush and
	 * Cinder Rush grant immunity to all crowd control while charging." Two more
	 * arrived with the Greatsword -- Unbroken's "cannot be staggered" and
	 * Inexorable's "immune to crowd control" -- and none of the seven had a
	 * parameter until 2026-09-02.
	 *
	 * THE VALUES ARE THE DESIGN'S OWN WORDS, from the table in section VI that
	 * says which effects the anti-stun-lock rule covers: `Stun`, `Knockdown`,
	 * `Slow`, `Displacement`, `Pin` and `Madness`. `CrowdControl` names all six
	 * at once, which is what "immunity to all crowd control" says and what saves
	 * a row from listing six things to mean one.
	 *
	 * "CANNOT BE STAGGERED" IS `Displacement`, AND THAT READING IS NOT OBVIOUS.
	 * The design's table has no row for stagger, and this project's own tag
	 * vocabulary settles it: `Keyword.Stagger` is described as "stagger and
	 * knockback effects", so the two are one category here.
	 *
	 * IMMUNITY RATHER THAN RESISTANCE, WHICH THE DESIGN CHOSE AFTER A SURVEY IT
	 * RECORDS. Section VI: none of Path of Exile, Last Epoch or Diablo IV uses
	 * plain immunity for stunning -- they use a conditional window, a health
	 * multiplier and a stagger meter -- and "outright immunity is the simplest of
	 * the four and it is what was chosen". That decision was made for boss
	 * immunity and this is the same shape, so it is followed rather than
	 * re-argued.
	 *
	 * IT DOES NOT COVER DAMAGE. Living Pyre's "your own fire does you no harm"
	 * and Blood Pyre's "standing in your own pyre does you no harm" are immunity
	 * to a source of damage rather than to an effect, which is a different axis
	 * and a different parameter. Issue #1162.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString Immune;

	/** Radius of the burning ground left behind, in centimetres. Zero leaves none. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float GroundRadiusCm = 0.0f;

	/** Seconds that ground burns. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float GroundDuration = 0.0f;

	/**
	 * True when that ground burns everything standing in it whatever side it is
	 * on, including whatever left it.
	 *
	 * FALSE IS WHAT EVERY PLAYER SKILL WANTS, and none states this. The
	 * Hellhound's fire trail is the only thing in the design that sets it, which
	 * is what makes its own trail dangerous to the pack behind it. It is read
	 * here so a player skill could state it rather than being silently refused.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bGroundHitsAllies = false;

	/**
	 * True when a Strike lays its burning ground as a line ACROSS ITS ARC rather than a patch at the caster's feet: from
	 * one end of the swing's arc to the other, at its reach, `GroundRadiusCm` either side of that line. Molten Cleave's
	 * own sentence, "The arc drags a line of molten slag across the ground behind it" (`GroundAcrossArc=1`). Added
	 * 2026-12-18, when the coordinating session ruled that the description wins over the round patch the skill had left
	 * since it was built. Read by Strikes only.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bGroundAcrossArc = false;

	/**
	 * Percent of the skill's own damage that ground deals per second.
	 *
	 * THE RULE IT CARRIES, decided on issue #361: standing in a patch for its
	 * whole GroundDuration costs one hit of the skill that left it, so this is
	 * 100 divided by GroundDuration, UNLESS THE ROW STATES OTHERWISE. That
	 * keeps burning ground area denial rather than a second damage source, and
	 * stops a longer patch being automatically a bigger one. The exception was
	 * ruled on 2026-09-14 under the owner's delegation (issue #1167) for Buried
	 * Fire, whose row says the fire "grows hotter every second it stands" and
	 * whose ten seconds therefore cost 1.66 hits: a row that states a growth is
	 * read as written, and the flat figure is the default for rows that do not.
	 *
	 * BEFORE ISSUE #590 THE ENGINE DID NOT READ IT. It derived the figure from
	 * the Burn status effect instead -- 20% of a hit spread over 4 seconds, so
	 * 5% per second whatever the patch's own duration was. A three second patch
	 * was therefore worth 15% of a hit and a ten second one 50%, which is
	 * exactly the "longer means bigger" property the rule was chosen to remove.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float GroundPercent = 0.0f;

	/**
	 * Seconds the skill holds its target still, if it stuns.
	 *
	 * THE DURATION, NOT A PROMISE THAT A STUN LANDS. The anti-stun-lock rule
	 * still applies: a stunned target cannot be stunned again for 5 seconds and
	 * a boss cannot be stunned at all. The one rule this exempts a skill from is
	 * the damage threshold, and only because the skill also states `Effect=Stun`,
	 * which is what "the skill states stunning as its effect" means.
	 *
	 * FOUR PLAYER SKILLS STATE IT and none could until issue #588, because all
	 * four had an empty Shape cell and the generator refuses parameters on a row
	 * with no shape. Shield Bash 1.5, Shockwave Leap 1.0, Lunge 0.75, Whip Swing
	 * 0.75. The Brute's stomp states 1.5 on the enemy side.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float StunSeconds = 0.0f;

	/**
	 * `StunRadius=<metres>` beside `StunSeconds` on a Movement: only the enemies this near the place the move ends are
	 * stunned; the rest of what it strikes is hurt and shoved as before. Shockwave Leap's "stuns enemies directly beneath
	 * you" and Whip Swing's hooked enemy. In centimetres, NOT widened by area of effect. Nought for a row that states
	 * none, which stuns everyone it strikes. The parser refuses nought or less, and a radius with no `StunSeconds`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float StunRadiusCm = 0.0f;

	/**
	 * `StunTargets=<count>` beside `StunRadius`: only an enemy the move was AIMED AT is stunned, when it stands that near the
	 * place the move ends; a move aimed at the ground or at a wall stuns nobody, whoever stands near. Whip Swing's one, "if
	 * hooked to an enemy" (ruled 2026-12-23). An aim is at one enemy, so a count above 1 stuns one as well. Nought for a row
	 * that states none, which stuns everyone within the radius.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	int32 StunTargets = 0;

	/**
	 * `BlockedDamageWithin=<seconds>` on a Strike: each of the row's own blows deals, on top, the largest amount its user
	 * blocked in so many seconds. Shield Bash: "If you have blocked an attack in the last 3 seconds, the bash also deals
	 * bonus damage equal to the largest amount you blocked in that time." Nought for every other row. Read
	 * by `UCataclysmSkillEffects::ApplyHit`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float BlockedDamageWithinSeconds = 0.0f;

	/** Percent of weapon damage a closing hit deals. Pyroclasm states 300. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float FinalHitPercent = 0.0f;

	/** Percent of current health one use costs. Blood Pyre states 8. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float HealthCostPercent = 0.0f;

	/**
	 * The named status effect this skill applies, if it applies one.
	 *
	 * A name from the Buffs, Debuffs or DoTs sheets, such as "Madness". Empty
	 * when the skill applies no named effect, which is true of the two designed
	 * self buffs: the design gives them a duration and a magnitude but never
	 * names the buff itself.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString Effect;

	/**
	 * Seconds an applied Effect lasts.
	 *
	 * NOT `Duration`, WHICH IS THE SKILL'S OWN LENGTH. Anathema runs for an
	 * instant and leaves a curse for ten seconds; Butcher's Bill runs for ten
	 * seconds and leaves nothing. Both wrote "10" against the same key until
	 * this was split out on 2026-09-01, and no reader could tell which was meant.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float EffectDuration = 0.0f;

	/**
	 * Size of the applied Effect, in whatever unit that effect is measured in.
	 *
	 * TWO READERS SINCE 2026-09-01, AND ONE OF THEM NEEDS NO NAMED EFFECT.
	 * `UCataclysmSkillEffects::ApplyNamedEffect` uses it as the size of the
	 * status the row's `Effect` names, and `ApplyPin` uses it as the percentage
	 * points a pinned target adds to its Damage Taken. The Spear's Impale is the
	 * only row in the sheet that states a magnitude without naming an effect --
	 * "while a target is pinned it takes 30% more damage from every source" --
	 * and no row states both a named effect and forced movement, so there is
	 * nothing today for which the two readings could disagree.
	 *
	 * A ROW THAT EVER STATED BOTH WOULD APPLY ONE NUMBER TWICE, and that is the
	 * thing to notice here rather than to guard against now: splitting the key in
	 * two before a row needs it would be a second name one typo away from the
	 * first, which is the mistake `MoreDamagePer` and `IncreasedDamagePer` above
	 * were deliberately kept apart to avoid making cheaply.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float EffectMagnitude = 0.0f;

	/**
	 * Whether `Effect` lays ONE of the effects it names on each application, drawn at random, rather than all of them.
	 * "Random" or empty. Issue #2580, [N4], for the Chaos aura Unreason: "each second every enemy within it suffers one
	 * curse drawn at random". The draw is among the effects `NamedEffectTags` keeps, so a stun or a damage over time
	 * named beside them is not in it; the generator refuses such a row. `Cataclysm.SkillEffectPick` pins the draw.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString EffectPick;

	/**
	 * The ailment a landed blow of this skill has 100% chance to apply, or empty; the character's own chance is added, and
	 * what is above 100 is strength (`UCataclysmAilments::LayStated`, 2026-12-30). Issue #2580, [N1], ruled
	 * by the owner 2026-11-17: `Poison`, `Disease`, `Necrosis` or `VoidSplinter`,
	 * the way `Burn=1` applies burn through `ApplyBurn`. A STATED AILMENT, so the damage threshold an incidental one
	 * must clear is not asked (#917); an evaded blow applies nothing (#1156). AND `Bleed` SINCE 2026-11-24, issue #2885,
	 * the Death draft's N16, for the Fist's Gravetouch and Severing Rush: the owner accepted the Death and War plan's Q22
	 * that day. Nothing here changed for it; the generator's closed set did.
	 *
	 * NOT `Effect`, WHICH DROPS EVERY DAMAGE OVER TIME IT NAMES, and keeps doing so: `NamedEffectTags` would grant the
	 * tag with no per-tick amount behind it, a target bleeding for nothing. This key is the route that prices one.
	 *
	 * BURN IS NOT ONE OF THE VALUES. `Burn=1` already applies it through `ApplyBurn`, which carries burn's own rules;
	 * two keys for one ailment would let a row state it twice. The generator refuses it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString Ailment;

	/**
	 * THE WAR WEAPON SKILLS' ON-HIT KEYS, slice WS1 (issue #2972, 2026-11-28), each laid on a landed blow beside the
	 * stated `Ailment` by `UCataclysmSkillTemplate::ApplyStatedHitMarksTo`:
	 * - `AilmentChance` (W1), the per cent chance the stated ailment lands, 100 for always: Cleaving Blow's "a 30%
	 *   chance to cause a deep bleed". The character's own chance is added to it. Rolled per blow, pinned by
	 *   `Cataclysm.SkillAilmentRoll`.
	 * - `AilmentMagnitude` (W2), the stated ailment at that many times its normal damage, 1 for normal: Gut Wire's
	 *   "applies bleed at double its normal damage" (ruled 2026-11-28: the damage, not extra stacks). What the
	 *   character's own chance gives above 100 is added to it: 2 and 45% are 2.45.
	 * - `ArmourRemoved` and `ArmourRemovedDuration` (W3), a placed stack of that per cent of armour removed for that
	 *   many seconds; `ArmourRemovedCap` stacks of it from one skill, 1 by default, 0 for none (Annihilator's "each
	 *   revolution ... reduces enemy armor by 5%").
	 * - `DamageTakenIncreased` and `DamageTakenIncreasedDuration` (W4), a placed stack of that per cent more damage
	 *   taken from all sources for that many seconds: Warlord's Decree's "take 40% increased damage from all sources".
	 * - `Stagger` (W5), the Staggered state for that many seconds (ruled 2026-11-28: the state, not a stun).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float AilmentChancePercent = 100.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float AilmentMagnitude = 1.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float ArmourRemovedPercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float ArmourRemovedSeconds = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	int32 ArmourRemovedCap = 1;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float DamageTakenIncreasedPercent = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float DamageTakenIncreasedSeconds = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float StaggerSeconds = 0.0f;

	/**
	 * The ends of a skill's damage percent when it is drawn on each use, uniformly between them. Issue #2580, [N3], for
	 * the Chaos Whip's Wild Lash and Pandemonium. Both nought when the skill states no roll; `RollsItsDamage` asks.
	 *
	 * NOT `MinDamagePercent` AND `MaxDamagePercent`, which already mean a charged swing's floor and a scaling ceiling.
	 * A ROLL REPLACES THE ROW'S DAMAGE PERCENT, and the generator refuses a row stating both, so the two cannot
	 * disagree. `Cataclysm.SkillDamageRoll` pins the draw.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float DamageRollMin = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float DamageRollMax = 0.0f;

	/** Whether this skill draws its damage percent on each use. See `DamageRollMin`. */
	bool RollsItsDamage() const { return DamageRollMax > 0.0f && DamageRollMax >= DamageRollMin; }

	/**
	 * Percentage points of INCREASED damage an aura grants everyone on the
	 * caster's side who is standing inside it.
	 *
	 * FIVE ROWS STATE ONE, each 8: Exposing Light, Miasma, Unreason, Gnawing Want
	 * and Undertow, which is a Corrupted Stalker's own since 2026-12-22.
	 * Conflagration stated it from issue #1182 until 2026-11-25, when the owner
	 * replaced its ally half ("Go with A") and Pall of Ending's became `AllyMoreDamage`; War's Blood and Iron never
	 * stated it.
	 *
	 * THE ADDITIVE BUCKET, BECAUSE THE ROW SAYS `increased`. That word is not
	 * decoration in this project: section VI of the design document reserves it
	 * for the sum every gear affix and passive node joins, against `more` for a
	 * multiplier that applies on its own. `UCataclysmSelfBuffSkill::GrantIncrease`
	 * reads `MoreDamagePer` and takes the other bucket for the opposite reason,
	 * and both are doing what their row's own word says.
	 *
	 * NOT `IncreasedDamagePer`, WHICH IS A DIFFERENT NUMBER. That one is per unit
	 * of a `ScalingSource` and sizes one blow; this is a flat grant to somebody
	 * else, for as long as they stand in the ring.
	 *
	 * SCOPED TO NOTHING, SO IT RAISES ALL DAMAGE. Ruled 2026-10-25 (Q-P2) on the
	 * owner's "Make them generic": until then the bonus required the aura's own
	 * element, so Conflagration's reached Demonic blows only.
	 *
	 * IT REACHES ALLIES AND NOT THE CASTER.
	 * `UCataclysmTargeting::FindAlliesInSphere` excludes the caster, and its
	 * header gives the reason: the design writes a benefit for the caster as a
	 * separate clause where it means one.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float AllyIncreasedDamage = 0.0f;

	/**
	 * Percentage points of MORE damage an aura grants its caster AND everyone on the caster's side inside it, minions
	 * included: a separate multiplier, not added to the increases. Death's Pall of Ending, the owner's ruling of
	 * 2026-11-25, verbatim: "make it 10% more and I'm good with it", and "you, your minions and your allies within it
	 * deal 10% more damage".
	 *
	 * A NEW KEY AND NOT A NEW MEANING FOR `AllyIncreasedDamage`, which five other auras keep as an increase reaching
	 * allies only. A row states one or the other; `UCataclysmAuraSkill::HelpAlliesInside` reads this one first.
	 *
	 * THE CASTER IS INCLUDED, which `AllyIncreasedDamage` never was: the owner named "you". Raised by the aura effect
	 * and buff potency rows as the increase is (the coordinating session's ruling of 2026-11-25).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float AllyMoreDamage = 0.0f;

	/**
	 * Metres. While the aura runs, a burning enemy that dies inside its ring passes its strongest running burn -- the
	 * rate and the seconds it had left -- to the nearest other living enemy within this many metres of the body,
	 * credited to the aura's caster. Demonic's Conflagration, the owner's ruling of 2026-11-25 ("Go with A"). The
	 * receiver takes it by the ordinary stacking rule for burns (`UCataclysmSkillEffects::ApplySpreadCopy`). 0 passes
	 * nothing. Raised by the aura effect row as the aura's other figures are.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float BurnPassesOnDeath = 0.0f;

	/**
	 * Percent of armour an aura removes from every enemy inside it, through the armour-removed share damage already
	 * reads (`UCataclysmAbilitySystemComponent::NoteArmourRemoved`), held for two pulses so an enemy that walks out
	 * loses it two seconds later. War's Blood and Iron: "Enemies within the aura have their armor reduced by 10%".
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float EnemyArmourRemoved = 0.0f;

	/**
	 * Percent an aura slows every enemy inside it, MOVEMENT ONLY (Cripple also slows attacks, which this does not),
	 * held for two pulses. War's Blood and Iron: "their movement speed reduced by 15%". An enemy immune to Slow
	 * ignores it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float EnemyMovementSpeedReduced = 0.0f;

	/**
	 * Percent faster the caster and every ally inside move, held for two pulses. War's Blood and Iron, the owner's
	 * ruling of 2026-11-25: "you and your allies within it cannot be slowed and move 15% faster".
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float AllyMovementSpeed = 0.0f;

	/**
	 * Immunities, a comma list in `Immune`'s words, the aura grants every ally inside for two pulses, WHATEVER THE
	 * CASTER WEARS: `Immune` covers the caster, and the stat-gated sharing in `ShareImmunitiesWithAlliesInside` covers
	 * the rest only for a caster wearing `aura_shares_immunities_with_allies`. War's Blood and Iron states
	 * `Immune=Slow; AllyImmune=Slow`: "you and your allies within it cannot be slowed".
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString AllyImmune;

	/**
	 * Percent of a blow taken that is returned to the caster as health, while
	 * the skill runs.
	 *
	 * ONE ROW STATES ONE. The Fist's Living Pyre: "returns health equal to 25%
	 * of the damage that hit dealt." Issue #1162.
	 *
	 * OF WHAT REACHED HEALTH, NOT OF WHAT WAS SENT.
	 * `UCataclysmSkillTemplate::NoteBlowTaken` carries that figure and its
	 * header says why: it is the same one the design defines leech against, "the
	 * damage the target really took, after its resistances, armour and block".
	 * A share of what was sent would pay out on a blow that was entirely
	 * stopped.
	 *
	 * IT IS NOT LEECH, THOUGH THE ROW CARRIES `Stat.Recovery.Leech`. Leech in
	 * this project is what a hit gives back to whoever LANDED it, paid out over
	 * three seconds; this is what a hit gives back to whoever TOOK it, paid at
	 * once. The row says "returns health" with no duration, against a design
	 * section that states one for leech. `UCataclysmLeech` is untouched by this.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float HealthFromHitTaken = 0.0f;

	/**
	 * Percent of a blow taken that is put into the skill's store instead of
	 * being paid straight back.
	 *
	 * ONE ROW STATES ONE. The Fist's Martyr's Ember: "40% of all damage you take
	 * while it lasts is stored." Issue #1162.
	 *
	 * THE OPPOSITE END OF THE SAME EVENT `HealthFromHitTaken` ABOVE READS, and
	 * the two rows are written as opposites on purpose. Living Pyre turns the
	 * blow into health at once; Martyr's Ember holds it as damage to give back.
	 * A row could state both; none does.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float StoresFromHitTaken = 0.0f;

	/**
	 * Ceiling on that store, as percent of the caster's weapon damage.
	 *
	 * "THE STORE IS CAPPED AT 200% WEAPON DAMAGE", which is the row's own
	 * sentence and its own unit. A store with no ceiling would grow for as long
	 * as the holder could survive being hit.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float StoreCapPercent = 0.0f;

	/**
	 * Percent of the caster's weapon damage one landed blow takes out of the
	 * store and adds to what it hit.
	 *
	 * THE ROW DOES NOT STATE THIS NUMBER AND THAT IS WHY IT IS WORTH READING
	 * TWICE. "Each hit you land spends PART of the store as bonus fire damage
	 * until it is empty" says that a part is spent and never says how much. The
	 * 50 is a judgement recorded in `docs/DECISIONS.md` for 2026-09-02, chosen so
	 * that a full store -- 200% of weapon damage -- is emptied by four landed
	 * blows. It is a constant to tune against real play.
	 *
	 * IN WEAPON DAMAGE AND NOT IN A SHARE OF THE STORE, so that "until it is
	 * empty" can happen. A share of the store halves it for ever and never
	 * empties it, and the row's own ceiling is written in weapon damage too.
	 *
	 * ONCE PER ENEMY HIT, NOT ONCE PER USE. A blow that catches four enemies
	 * lands four hits, so a wide skill empties the store faster and gives every
	 * one of the four the bonus. That follows from the row's own words and is
	 * the largest thing about this parameter to know before tuning it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float StoreSpentPerHit = 0.0f;

	/**
	 * What the caster's health regeneration becomes, as a percent of normal,
	 * while it stands in the burning ground this skill left.
	 *
	 * ONE ROW STATES ONE. The Fist's Blood Pyre: "standing in your own pyre does
	 * you no harm and DOUBLES YOUR HEALTH REGENERATION", so 200. Issue #1162.
	 *
	 * A PERCENT OF NORMAL RATHER THAN A MULTIPLIER, because every other scale in
	 * the sheet is written that way and 200 reads as "twice" to anybody who has
	 * read one of the others. 100 or less changes nothing.
	 *
	 * IT SCALES A RATE AND IS NOT A SECOND SOURCE OF HEALING, so a character
	 * with no regeneration still gets none. "Doubles your health regeneration"
	 * is a multiplier and reads as one.
	 *
	 * THE OTHER HALF OF THAT SENTENCE NEEDED NOTHING. "Does you no harm" was
	 * already true: `ACataclysmGroundZone::Sweep` searches for the owner's
	 * enemies unless its `bBurnsEveryone` flag is set, and nothing in the
	 * project sets it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float OwnGroundRegenPercent = 0.0f;

	/**
	 * What the caster may not do while this skill is held, as written in the
	 * sheet: `Acting`, `Healing`, or both, comma separated.
	 *
	 * ONE ROW STATES ANY OF THEM. The Greatsword's The Whole Weight: "you cannot
	 * move, act or be healed." Issue #1162.
	 *
	 * MOVING IS NOT ONE OF THE VALUES, AND THAT IS DELIBERATE. Every held swing
	 * roots its caster, because both charged rows say so -- Backswing "you cannot
	 * move while holding" and this one -- so it is refused by
	 * `ACataclysmPlayerController::PawnCannotWalk` for all of them and needs no
	 * key. These are the two extra restrictions only one row asks for.
	 *
	 *   `Acting`   every other skill is refused, INCLUDING the basic attack.
	 *              "Cannot act" is stronger than Buried Fire's "you fight
	 *              unarmed", which deliberately leaves the basic attack alone.
	 *              The held swing's own release is not an activation and is
	 *              untouched.
	 *   `Healing`  health regeneration and life leech both restore nothing.
	 *              `UCataclysmRegeneration::TopUp` is the one place both land.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString HoldForbids;

	// --- Forced movement ---------------------------------------------------

	/**
	 * What the skill does to a target beyond pushing it, as written in the
	 * sheet: one or more of Knockdown, Launch, Pull, Drag or Pin.
	 *
	 * `Knockback` ABOVE IS NOT ONE OF THESE. That key is metres away from the
	 * caster and stays exactly what issue #626 made it; three enemy abilities
	 * write it. This carries the verbs a distance cannot express.
	 *
	 * ALL FIVE ARE READ, by `UCataclysmSkillTemplate::ApplyForcedMovementTo`,
	 * which rides every blow the way the knockback above does. Two of the five
	 * hold a target and three move it, and section VI of the design document
	 * treats those two groups completely differently: a Knockdown takes all
	 * three anti-stun-lock rules, a Pin takes none of them, and Pull, Drag and
	 * Launch are displacements limited only by halving on repeat. Issue #1149
	 * carries the open question of whether a Pin should be covered after all.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString ForcedMovement;

	/**
	 * Centimetres a pull, drag or launch carries the target.
	 *
	 * ZERO MEANS ALL THE WAY FOR A PULL OR A DRAG, which is what both rows that
	 * haul ask for and neither states: The Gathering brings its catch "into a
	 * burning heap at your feet" and Reel dumps them "at your feet", and a
	 * distance in a cell could only repeat the skill's own range.
	 *
	 * ZERO MEANS NOTHING AT ALL FOR A LAUNCH, deliberately, because there is no
	 * height a launch obviously means. Upthrust states 3.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float ForcedMovementDistanceCm = 0.0f;

	/**
	 * Seconds the target is held where it was put.
	 *
	 * READ BY A PIN AND A KNOCKDOWN AND BY NOTHING ELSE. A displacement is over
	 * the moment it lands, so the three rows that only displace state no
	 * duration and none is wanted.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float ForcedMovementDuration = 0.0f;

	// --- Terrain -----------------------------------------------------------

	/**
	 * Persistent geometry the skill leaves: Pit, Wall, Fissure or Thicket.
	 *
	 * DISTINCT FROM THE BURNING GROUND ABOVE. That is a damage patch and this
	 * changes where a fight can happen -- one burns you for standing there, the
	 * other decides where "there" is. The Warhammer's whole verb is this one.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString Terrain;

	/** Centimetres: radius for a pit, fissure or thicket, length for a wall. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float TerrainSizeCm = 0.0f;

	/** Seconds the geometry persists. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float TerrainDuration = 0.0f;

	// --- Conditions and commitment -----------------------------------------

	/**
	 * A condition the skill needs, as written: Burning, Target, Stationary or
	 * RearHit. More than one may be named, comma separated.
	 *
	 * IT REFUSES THE CAST, from `UCataclysmSkillTemplate::CanActivateAbility`,
	 * so a skill whose condition fails costs no mana and starts no cooldown.
	 * `Burning` and `Target` also decide where a Movement skill arrives, which
	 * is Flashpoint's "only something already alight can be reached".
	 *
	 * `RearHit` GATES NOTHING, and that is deliberate rather than missing.
	 * Slipstream is a support buff that reacts to blows landed from behind while
	 * it runs; refusing to cast it until the player was already behind something
	 * would be a different skill. `RequirementsAreMet` says so at more length.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString Requires;

	/**
	 * Seconds of hold before a full release. Backswing states 2.
	 *
	 * STATING ONE IS WHAT MAKES A STRIKE A HELD SKILL. `UCataclysmStrikeSkill::
	 * ActivateAbility` draws the swing back instead of swinging when this is
	 * above zero, and lets it go by itself after this many seconds. Two rows in
	 * the sheet state one: Backswing at 2 and The Whole Weight at 3, both
	 * Greatsword Demonic. Issue #1141.
	 *
	 * IT IS A CEILING AND NOT A WAIT. Neither row offers anything for holding
	 * longer, so the hold releases itself when it gets here rather than waiting
	 * for the key -- which also means a player who never lets go still swings
	 * rather than standing rooted.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float ChargeTime = 0.0f;

	/**
	 * What cancels a hold and loses the skill: Stagger, Death, Movement, or
	 * None when nothing can. Inexorable is the one that writes None, because
	 * the player cannot stop it either.
	 *
	 * READ BY `UCataclysmStrikeSkill::HoldBreaksOn`. A break deals nothing and
	 * refunds nothing, which is what "loses the swing entirely" means.
	 *
	 *   `Stagger`    a displacement that actually lands breaks it. Backswing.
	 *                Hooked in `CataclysmDisplace`, the one body every knockback,
	 *                pull, drag and launch in the game passes through.
	 *   `Movement`   the same event. A character holding a swing cannot walk, so
	 *                being shoved is the only way it moves. No row states it.
	 *   `Death`      the caster dying breaks it. The Whole Weight. Hooked in
	 *                `UCataclysmSkillEffects::MarkDead`.
	 *   `None`       nothing named here breaks it.
	 *
	 * DEATH BREAKS A HOLD WHETHER OR NOT THE ROW NAMES IT, and that is worth
	 * knowing before writing a row that says otherwise. A corpse cannot swing;
	 * what `Death` adds is that the row says so out loud.
	 *
	 * INEXORABLE STATES `None` AND LOSES NOTHING BY THIS. It is a Movement skill
	 * with no `ChargeTime`, so it is never held and there is nothing to break.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString ChargeBreaksOn;

	// --- Consumption -------------------------------------------------------

	/**
	 * True when the skill spends the target's burn rather than only applying it.
	 *
	 * THE SWORD'S WHOLE VERB, and all five of its skills state it.
	 * `docs/DECISIONS.md` gives each Demonic weapon one mechanical verb no other
	 * weapon may use.
	 *
	 * IT TAKES THE FIRE OUT AND DEALS NOTHING BY ITSELF.
	 * `UCataclysmSkillTemplate::ConsumeBurnFrom` removes the burn; what it was
	 * worth is decided by the skill that spent it, through ScalingSource's
	 * `Consume` and `Consumed` and through ConsumeRadius below.
	 *
	 * AND THE BLOW THAT FOLLOWS LIGHTS THEM AGAIN, when the skill also states
	 * `Burn`, which every Sword row does. Quench's "the whole arc is set alight
	 * anew behind the blade" is that ordering rather than a separate mechanic.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bConsumeBurn = false;

	/**
	 * Centimetres the fire spreads from an enemy whose burn was consumed.
	 *
	 * TWO ROWS STATE IT AND THEY USE IT DIFFERENTLY. Touch Off consumes and
	 * spreads three metres in the same use. Ashen Edge consumes nothing at all
	 * -- it is a ten second self buff stating four metres, which is how a row
	 * says "while this is up, what my OTHER skills consume also spreads".
	 * `UCataclysmSkillTemplate::IgniteAroundConsumed` adds the two.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float ConsumeRadiusCm = 0.0f;

	// --- Spreading fire from a target that already carries something --------

	/**
	 * What a target must already carry for the skill to spread fire from it, as
	 * written in the sheet. Only `Burning` today.
	 *
	 * ONE ROW STATES IT: the Wand's Hex of Cinders, "hexing an enemy that is
	 * ALREADY BURNING also sets alight everything within 4 meters of them". The
	 * condition is half the sentence and is the point of the skill -- it makes
	 * Hex of Cinders a follow-up to something else rather than a stand-alone
	 * curse.
	 *
	 * NOT `Requires` ABOVE, WHICH IS A DIFFERENT QUESTION. That one refuses the
	 * whole cast before anything is spent, and asks about the caster's situation.
	 * This one is asked of each TARGET after the skill has already landed, and a
	 * target failing it simply gets no spread while the curse still lands. A
	 * Hex of Cinders cast at an enemy that is not burning is a working cast.
	 *
	 * NOT `ConsumeRadius` ABOVE EITHER, and the difference is what happens to
	 * the fire. Consuming takes the burn OUT of the target and spends it; this
	 * leaves it burning and lights its neighbours as well. Issue #1146 records
	 * the choice between the two.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString SpreadWhen;

	/**
	 * Centimetres the fire spreads from a target that met `SpreadWhen`.
	 *
	 * ZERO SPREADS NOTHING, so a row stating the condition and no radius does
	 * nothing rather than spreading everywhere. Hex of Cinders states 4 metres.
	 *
	 * IT SETS ALIGHT WHAT IS INSIDE IT ONCE, at the moment the skill lands, and
	 * leaves nothing behind. That is what "sets alight everything within 4
	 * meters of them" says, and it is why this is not `GroundRadius`: a patch of
	 * burning ground would keep lighting whatever walked in a second later.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float SpreadRadiusCm = 0.0f;

	// --- On death ----------------------------------------------------------

	/**
	 * What happens when an affected enemy dies: Leap, SpreadDebuff, Release or, since issue #2885 (N5), Rise, and since
	 * slice DS5 (N14) Burst, a wound that bursts as its bearer dies (`BurstPercentOfMaximumHealth`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString OnDeath;

	/** Centimetres the on-death effect reaches for its next target. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float OnDeathRangeCm = 0.0f;

	/**
	 * The kind that rises from a creature dying under this curse, a Minion Types row, beside `OnDeath=Rise`; empty for
	 * none. Issue #2885, the Death draft's N5, slice DS3: the Greataxe's Death Rattle, `RisesAs=Husk`, "rises at once as
	 * a husk, the same husk Shallow Graves raises". Every figure of what rises is read from the Summon row of the curse's
	 * damage type that raises the kind (`UCataclysmRisingCurse`); the generator refuses a kind no such row raises.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString RisesAs;

	/**
	 * The share of its own maximum health, in per cent, a creature bursts for when it dies while the ailment this skill
	 * laid on it still runs, dealt to every enemy of the skill's caster within `OnDeathRangeCm` of it; nought for none.
	 * `OnDeath=Burst; BurstPercentOfMaximumHealth=10`, beside the row's `Ailment`. Issue #2885, the Death draft's N14,
	 * slice DS5: the Fist's Gravetouch, "if it dies while the wound still bleeds, it bursts, dealing 10% of its maximum
	 * health to every enemy within 4 meters". `UCataclysmWoundBurst::BurstFromDying`, from
	 * `UCataclysmSkillEffects::MarkDead`, reads it off the skill the running ailment names.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float BurstPercentOfMaximumHealth = 0.0f;

	// --- Fervour a skill pays and holds (the Death skills, issue #2885) ----

	/**
	 * Extra Fervour for each enemy this skill kills, or that dies carrying its mark. `KillFervour=N`, the Death draft's
	 * N6, slice DS3: Grim Swath, Last Toll, Pale Rider and Restless Spirits pay for what their own blow kills
	 * (`UCataclysmKillFervour::PayForTheKillingBlow`); Death Warrant pays for a death while its curse holds, through the
	 * mark `OnDeath=SpreadDebuff` leaves (`UCataclysmCurseSpread`); Hungering Soul for each host its soul leaves dead,
	 * through the weapon `OnDeath=Leap` buries (`UCataclysmBuriedWeapon`); and Danse Macabre, a flicker counting kills,
	 * for each death during the dance (`UCataclysmMovementSkill::NoteADeathWhileItRuns`). One death pays one skill once.
	 * Scaled by how fast the class resource generates, as every gain is (`UCataclysmFervour::GainStated`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float KillFervour = 0.0f;

	/**
	 * True when the holder's Fervour does not decay while this self buff runs. `HoldsFervour=1`, the Death draft's N8,
	 * slice DS3: the Sword's Cold Blood, "while it lasts your Fervour does not decay". Every decay asks
	 * `UCataclysmSkillTemplate::ARunningBuffHoldsFervour`: the Ravager's (`UCataclysmFervour::DecayStep`), and since the
	 * Death skills merge the Death classes' after a kill (`KillDecayStep`) and the War classes' out of combat
	 * (`FCataclysmWarFervour::OutOfCombatDecayStep`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bHoldsFervour = false;

	/**
	 * True when a use spends every Fervour its caster holds, its own cost among it. `SpendsAllFervour=1`, on a Strike.
	 * Issue #2885, the Death draft's N13, slice DS4: the Wand's Requiem, "spend every Fervour you hold, the Ultimate's 50
	 * among it". What was spent is `UCataclysmSkillTemplate::FervourSpentThisUse`, which `ScalingSource=FervourSpent`
	 * counts ("1% more for every Fervour spent"); the pool is emptied by `UCataclysmFervour::SpendAll`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bSpendsAllFervour = false;

	/**
	 * Centimetres around the caster within which its own Poison, Bleed and Necrosis deal all the damage they had left,
	 * and end, as the strike lands; nought for none. `CashInRadius=10`, on a Strike. Issue #2885, the Death draft's N15,
	 * slice DS4: the Fist's Quietus, "every Poison, Bleed and Necrosis you have laid on enemies within 10 meters deals
	 * all the damage it had left, and ends". `UCataclysmSkillTemplate::CashInOwnAilmentsAround`. Times area of effect since
	 * 2026-12-23.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float CashInRadiusCm = 0.0f;

	/**
	 * The Fervour each enemy a flying shot of this skill lands on pays its firer; nought for none. `HitFervour=1`, on a
	 * Projectile with a speed. Issue #2885, the Death draft's N19, slice DS5: the Spear's Soul Lance, "each enemy it
	 * hits gives you 1 Fervour, at most 4 a throw". Paid at each landed contact carrying damage
	 * (`UCataclysmSkillTemplate::PayHitFervourFor`, from `ACataclysmProjectile::HitOne`), scaled by how fast the class
	 * resource generates, as every gain is (`UCataclysmFervour::GainStated`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float HitFervour = 0.0f;

	/**
	 * The most `HitFervour` one use of this skill pays, in the row's own figures, before the generation rate; nought for
	 * no cap. `HitFervourPerCast=4`, Soul Lance's "at most 4 a throw". Counted across every projectile the use puts in
	 * the air, through the record the use hands each of them (`ACataclysmProjectile::HitFervourStatedInItsUse`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float HitFervourPerCast = 0.0f;

	/**
	 * Percentage points of critical strike chance each nail a flying shot of this skill drives into what it lands on
	 * gives its firer's blows at that creature; nought for none. `CritChanceAgainst=5`, on a Projectile with a speed,
	 * beside `CritChanceAgainstMax` and `EffectDuration`, how long the nails stay without a new one. Issue #2885, the
	 * Death Crossbow draft's C1, slice DS5: the Crossbow's Coffin Nail, "for every nail an enemy carries, your critical
	 * strike chance against it is 5% higher, up to 4 nails, and they stay until 4 seconds pass without a new one".
	 * Driven by `UCataclysmSkillTemplate::LayWhatALandedShotCarries` (`UCataclysmCoffinNails`), added to a blow's chance
	 * by `UCataclysmVitalAttributeSet`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float CritChanceAgainst = 0.0f;

	/** The most the nails together give, in percentage points; nought for no ceiling. `CritChanceAgainstMax=20`, C1. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float CritChanceAgainstMax = 0.0f;

	// --- Projectile extras -------------------------------------------------

	/** How many times a thrown weapon glances onward. Carom states 3. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	int32 Bounces = 0;

	/** How many nearby enemies the target's debuffs are copied onto. Malefice. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	int32 SpreadCurses = 0;

	/**
	 * Who a repeating projectile picks: All, Nearest or Furthest.
	 *
	 * THE SAME WORD AND THE SAME VALUES as the TargetMode column in the Minion
	 * Types sheet, which is where a turret already says who it shoots.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString TargetMode;

	/**
	 * True when attack speed moves a rack: more throws, each sooner, in the same `Duration`
	 * (`UCataclysmProjectileSkill::RackAttackSpeedRatio`). `ScalesWithAttackSpeed=0` keeps the stated interval and
	 * count.
	 *
	 * TRUE UNLESS A ROW SAYS OTHERWISE, since 2026-12-14 (attack speed's intervals, ruled that day: every rack scales).
	 * Until then it was false, Butcher's Bill's row alone set it, and it raised the rate and never the count, on the
	 * reasoning that a count that grew would take the skill out of the 300-500% Ultimate band. The owner's ruling of
	 * 2026-12-13, "More hits, same length", chose the opposite: a faster character deals more in the same time.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bScalesWithAttackSpeed = true;

	/** True when the skill orders every active minion onto its target. Compel. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bCommandStrike = false;

	/** How many enemies a tether binds. Tether states 2. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	int32 TetherTargets = 0;

	/** Centimetres a tether lets those enemies get from one another. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float TetherLengthCm = 0.0f;

	/** Seconds a tether holds. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float TetherDuration = 0.0f;

	// --- Summon extras -----------------------------------------------------

	/**
	 * True when the skill converts an enemy into a permanent minion of the
	 * caster's rather than spawning one. Subjugate is the only skill that does.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bPossess = false;

	/**
	 * Class resource held out of use for as long as what it paid for lives.
	 *
	 * THE ARMY CAP IS THE POOL, NOT A COUNT. Each thrall reserves 30 of the
	 * Ritualist's 150 Fervour, so it holds five, and every point of maximum
	 * Fervour a passive tree grants is progress toward a sixth. A separate
	 * maximum would have made the tree's Fervour nodes worthless to a summoner.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float FervourReserve = 0.0f;

	/**
	 * What each TRAP a Deployable row places reserves, where `FervourReserve` is what each gadget reserves; 0 when the
	 * row states none, and its traps then reserve `FervourReserve` as before. The Saboteur rework's slice (a), approved
	 * 2026-12-02: Iron Fortress's ballistas stand until destroyed and reserve 20 each, while its spike traps keep a
	 * trap's life and reserve 5 each (`UCataclysmDeployableSkill::FervourReserveOfKind`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float TrapFervourReserve = 0.0f;

	/** Percent of maximum health the target must be under, checked after the hit. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float HealthThresholdPercent = 0.0f;

	/**
	 * True when what the row raises or places taunts the enemies near it. `Taunts=1`, on a Summon or a Deployable.
	 * Issue #2885, the Death Crossbow draft's C3, approved by the owner on 2026-11-24 for the Greataxe's Shallow Graves.
	 * Each minion taunts every enemy within the row's `Radius` of it when it appears and once a beat after
	 * (`ACataclysmMinion::BeginTaunting`); a taunt is `UCataclysmTaunt`'s, which refuses a boss.
	 *
	 * AND ON A SELF BUFF, since 2026-11-28 (the War Warhammer's Warcry, issue #2972): `Taunts=<seconds>`. At the cast,
	 * every enemy within the row's `Radius` of the caster is taunted toward the caster for that many seconds, through the
	 * same `UCataclysmTaunt::ApplyTaunt` (`UCataclysmSelfBuffSkill::TauntWhatIsNear`). The figure is `TauntSeconds`.
	 * The parser refuses a `Taunts` stated with no `Radius` above nought, which would taunt nobody, on any shape.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bTaunts = false;

	/**
	 * The figure `Taunts` states. A Summon or a Deployable reads only whether it is stated (`Taunts=1`, `bTaunts`); a
	 * self buff reads it as the seconds its taunt lasts (Warcry's `Taunts=5`, issue #2972). Nought for a row stating none.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float TauntSeconds = 0.0f;

	/**
	 * True when what the row places widens its placer's Siphon: `SiphonsAround=1`, on a Deployable. The Death Crossbow
	 * draft's C4, built by the Death finish slice A (2026-11-26) for the Effigy, "If you have the Siphon keystone, the
	 * effigy siphons the enemies around it too": while the machine stands, every enemy within the placer's Siphon radius
	 * of it is in the placer's Siphon (`FCataclysmSiphon::Step`). A placer with no Siphon has nothing widened.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bSiphonsAround = false;

	/**
	 * True when what the row raises stands until it is destroyed. `Permanent=1`, on a Summon. Issue #2885, the Death
	 * draft's N1, for the three permanent raises: Barrow Guard, Exhume and Bone Choir. Without it a summon lasts its
	 * `Duration`, or twenty seconds when the row states none (`UCataclysmSummonSkill::SummonOne`). Its reserve is what
	 * limits the army, as a thrall's is; the generator refuses it beside a `Duration` or a possession.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bPermanent = false;

	/**
	 * True when every minion the row raises lays the row's `Effect` with each blow it lands. `MinionsLayEffect=1`, on
	 * a Summon. Issue #2885, the Death draft's N11, for Bone Choir: "the burst and every bolt they throw Cripple what
	 * they hit". The way `Burn=1` makes Summon Imp's imps set alight what they strike, for a named effect.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bMinionsLayEffect = false;

	/**
	 * True when what a rift raised bursts as the rift closes, rather than being destroyed. `CollapseBursts=1`, on a
	 * Summon that spawns over time (an `Interval` and a `Duration`). Issue #2885, the Death draft's N12, slice DS4: the
	 * Staff's Grave Mouth, "when the grave closes, every wisp still out bursts at once". Each living one explodes as
	 * `ACataclysmMinion::Explode` explodes, for its own blow in the row's `Radius` (`UCataclysmSummonSkill::Collapse`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bCollapseBursts = false;

	// --- Other riders ------------------------------------------------------

	/**
	 * True when every minion of the caster's inside the skill's area explodes. `Detonates=1`, on a Strike, a
	 * Projectile or a Movement. Issue #2885, the Death draft's N3, for Gravebell, Barrow Leap, Open Grave, Marrow Lance
	 * and Grave Return. WHATEVER KIND IT IS, by the owner's ruling of 2026-11-24 that "pop minion" is a playstyle and
	 * not a distinction; `UCataclysmSkillTemplate::DetonateOwnMinionsWhere` says which minions count.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bDetonates = false;

	/**
	 * Which cooldown the skill returns: Self or Movement. Empty returns none. A movement's arrival returns it when it
	 * kills (Emberhaul), a self buff on a blow from behind (Slipstream), and since issue #2885, the Death draft's N9,
	 * slice DS4, a STRIKE when its swing kills what it struck (`UCataclysmStrikeSkill::SwingOnce`). The Sword's Mercy
	 * Stroke was that strike, "if the stroke kills, the sword is ready to strike again at once", until 2026-12-16, when
	 * Heavy skills lost their cooldowns; it refunds its mana cost on a kill instead (`bRefundsMana`). No strike row states
	 * this field since then, and the strike's half of it is kept.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString RefundsCooldown;

	/**
	 * True when a kill by the skill's own blow returns the mana its use took. `RefundsMana=1`, on a Strike: the Sword's
	 * Mercy Stroke since 2026-12-16, "If the stroke kills, its mana cost is refunded", when Heavy skills lost the
	 * cooldown its `RefundsCooldown=Self` used to return (`UCataclysmStrikeSkill::SwingOnce`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bRefundsMana = false;

	/**
	 * True when the caster cannot be hit while the skill runs. Read by a flicker for its whole `Duration` (the Dagger's
	 * Everywhere at Once, the Sword's Danse Macabre) and, since issue #2885 slice DS5, the Death draft's N18, by a walked
	 * charge for its `Duration` (`UCataclysmMovementSkill::BeginAdvance`): the Staff's Wraithwalk, "nothing can touch
	 * you while you drift". The generator refuses it on any other move or shape, which would end in the frame it began.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bUntargetable = false;

	/**
	 * True when a charge passes through enemy bodies for its move: `PassesThroughEnemies=1`, the Staff's Wraithwalk,
	 * "straight through anything in the way". The same passing Hollow Step's `movement_passes_through_enemies` gives a
	 * charge, stated by the row instead of worn. The Death skills merge, 2026-11-26, for a walked charge
	 * (`UCataclysmMovementSkill::BeginAdvance`); SINCE 2026-12-02 an instant charge reads it too, so Grapple, Reel, Retch
	 * Rush and Severing Rush arrive where they were sent rather than against the first enemy body on the line (the
	 * owner's report: "Grapple doesn't let you move past enemies"). The generator refuses it on anything but a charge.
	 *
	 * BESIDE `Requires=Target` THE RUN GOES ON PAST ITS ENEMY to the full range along the same line, and the enemy is
	 * carried along by the row's Drag: Nail Down, 2026-12-23 (`UCataclysmMovementSkill::EnemyItRunsOnWith`). BESIDE A
	 * Drag AND A MaxTargets, with nothing required, the run to the aim carries on whom it reaches first: Cavalry Charge.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bPassesThroughEnemies = false;

	/**
	 * True when a projectile that flies straight still ends at the point it was aimed at, as it did for every
	 * projectile before 2026-12-02: `LandsAtAim=1`. The owner ruled that day that every straight-flying player
	 * projectile flies its whole range along the aim, and that placed areas still land at the cursor; the five rows whose
	 * sentences send them "at a point" or "at a target location" -- Dark Star, Bile Flask, Nightshade, Blood Pyre and
	 * Sundering Throw -- state this. See `FliesItsWholeRange`. The generator refuses it where it would change nothing.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bLandsAtAim = false;

	/**
	 * Whether a projectile shot of these parameters flies its whole range along the aim, ruled by the owner on
	 * 2026-12-02, rather than ending at the point aimed at. True for a shot that flies straight: a speed above nought,
	 * no arc, no trap placed in its stead, no delay before it resolves, no scatter, and no `LandsAtAim`. A lob, a beam
	 * (no speed), a trap, a delayed cast, a scattered rack and a placed area keep ending at the aimed point.
	 */
	bool FliesItsWholeRange() const
	{
		return SpeedCmPerSecond > 0.0f && ArcHeightFraction <= 0.0f && !bPlacesTrap && CastDelaySeconds <= 0.0f
			&& ScatterRadiusCm <= 0.0f && !bLandsAtAim;
	}

	/**
	 * True when the player fights unarmed until the weapon is retrieved. On a Strike (the Demonic Greatsword's Buried
	 * Fire) the weapon stands where the caster stands until a second press pulls it free or `GroundDuration` runs out.
	 * ON A PROJECTILE SINCE 2026-11-28 (the War Greatsword's Sundering Throw, issue #2972, the plan's reading 10: "It
	 * returns by itself at 5 s"): the weapon embeds where the throw lands, the skill's own ground is left there rather
	 * than along the flight, and the weapon comes back by itself after `GroundDuration`
	 * (`UCataclysmProjectileSkill::EmbedTheWeaponAt`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bDisarmsUntilRecalled = false;

	/**
	 * `SetsOffTrapsWithin=<metres>` on a Movement row that arrives at once (a charge with no `Duration`, a leap, a
	 * blink): on arrival every skill trap of the caster's standing within that many metres of the first enemy the move
	 * struck, or of the arrival point when it struck none, is set off through the existing forced set-off
	 * (`ACataclysmMinion::SetOffSkillTrapsNear`). The War weapon skills' W11 (issue #2972), for the Spear's Cavalry
	 * Charge: "any active trap within 3 meters of the landing point is immediately triggered centered on the slammed
	 * enemy"; the plan's reading 11, accepted 2026-11-28: skill traps only, through the existing set-off. Centimetres;
	 * nought for every row that states none. THE ROW'S OWN FIGURE, not widened by area of effect: it says
	 * which traps go off.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float SetsOffTrapsWithinCm = 0.0f;

	/**
	 * `WallImpactPercent=<percent>`: when the knockback this skill's blow applies is stopped by a wall or another
	 * obstacle before its full distance, the target takes a further hit of that percent of weapon damage. The War Fist's
	 * Haymaker (issue #2972): "If the target hits a wall or obstacle they take an additional 100% weapon damage from the
	 * impact." Stopped means the swept move covered less ground than it was asked to
	 * (`UCataclysmSkillEffects::ApplyKnockbackFrom`'s `bOutStoppedShort`). Nought for every row that states none.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float WallImpactPercent = 0.0f;

	/**
	 * `MoreAgainstHeavilyArmoured=<percent>` on a Strike: each blow of this skill that lands on a heavily armoured target
	 * is worth that percent more, a `more` multiplier of its own, applied to the blow's percent as `MoreDamageFromBehind`
	 * is (`UCataclysmSkillTemplate::HitTargets`). The War Greataxe's Sundering Arc (issue #2972, ruled by the coordinating
	 * session 2026-11-28): "Heavily armored enemies take 20% more damage from this attack." WHAT "HEAVILY ARMOURED"
	 * MEANS IS `UCataclysmEnemyStrength::IsHeavilyArmoured`'s: the target's archetype row's `ArmorShare` above 1.0, not its
	 * live armour. Nought for every row that states none; the parser refuses nought or less.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float MoreAgainstHeavilyArmouredPercent = 0.0f;

	/**
	 * `GroundAilment=<name>`: the ailment the skill's own ground lays on whoever stands in it, each sweep, at that
	 * ailment's ordinary figures, through the zone's `OwnAilment`. One of the names `Ailment` takes. The War Greatsword's
	 * Sundering Throw (issue #2972): "Enemies that walk over the embedded sword take bleed damage", where the throw's own
	 * line of blows lays nothing, so `Ailment` (which every landed blow lays) cannot say it. Empty for every row that
	 * states none; the parser refuses a name no ailment has.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString GroundAilment;

	/**
	 * `Backward=1` on a Blink: the move goes its full range AWAY from where the player aims, not toward it. The War
	 * weapon skills' W12 (issue #2972, accepted 2026-11-28): Recoil Dash's "propel yourself backward 6 meters". A blink
	 * toward the aim would be a 6 m gap-closer, shorter than every movement skill the enemy designs are measured against.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bBackward = false;

	/**
	 * What a self buff grants its caster while it runs, one entry per stat and kind: `Grants=stat:kind:value, ...`. The
	 * War weapon skills' W6 (issue #2972). Empty for every row that states none. `UCataclysmSelfBuffSkill` lays each
	 * entry when the buff goes up and takes it off in `EndAbility`, however the buff ends.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	TArray<FCataclysmSkillGrant> Grants;

	/**
	 * `KillRefreshesDuration=1` on a self buff: each kill its caster makes while it runs puts its time left back to the
	 * whole of its duration. The War Axe's Battle Rage, "Each kill during the rage resets the duration" (issue #2972).
	 * Heard where Butcher's Heat's kills are heard, `UCataclysmSelfBuffSkill::NoteKill`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bKillRefreshesDuration = false;

	/**
	 * W8, A TRAP THAT CASTS ITS OWN ROW (the War weapon skills, issue #2972, slice WS3): `PlacesTrap=1` on a Strike or a
	 * Projectile. A use of the skill does not swing or throw: it places a skill trap at the caster's feet
	 * (`ACataclysmMinion::PlaceRowTrap`), with the existing trap machinery's own type row, arming and trigger step. When
	 * an enemy comes within its trigger radius once it has armed, the trap casts THIS ROW, with this flag taken off, once
	 * (`ACataclysmMinion::TriggerSkillTrap`), and is used up. Bolt Trap, Proximity Mine, Snare Line, Impaler, Gut Wire.
	 * False for every row that states none; the parser refuses any figure but 1.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bPlacesTrap = false;

	/**
	 * `TriggerRadius=<metres>` beside `PlacesTrap=1`: how near an enemy must come to set the row's trap off, in place of
	 * the machinery's `ACataclysmMinion::SkillTrapTriggerRadiusCm` (3 m). Widened by the player's trigger-radius rows as
	 * that constant is. Centimetres; nought for a row that states none, which keeps the machinery's. Bolt Trap's "3 meter
	 * detection radius". The parser refuses nought or less, and a radius on a row that places no trap.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float TrapTriggerRadiusCm = 0.0f;

	/**
	 * `ArmingSeconds=<seconds>` beside `PlacesTrap=1`: the seconds from placing to armed, in place of the machinery's
	 * `ACataclysmMinion::SkillTrapArmSeconds` (1 s), shortened by the player's arming-speed rows as that constant is.
	 * Nought arms at once (Gut Wire's "instantly arming"). Minus one for a row that states none, which keeps the
	 * machinery's. Proximity Mine's "arms after 0.5 seconds". The parser refuses below nought, and a time on a row that
	 * places no trap.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float TrapArmingSeconds = -1.0f;

	/**
	 * `LaidAsWire=1` beside `PlacesTrap=1` and a `TriggerRadius`: the trap is a wire across the way its user aims, reaching
	 * `TriggerRadius` to each side of its middle, and an enemy sets it off by touching or crossing that line rather than by
	 * coming within a circle (`ACataclysmMinion::HostilesThatWouldSetItOff`). Gut Wire's "tripwire ... the next enemy to
	 * cross it". A row that widens a trap's trigger radius lengthens it. False for every row that states none.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bTrapIsAWire = false;

	/**
	 * `LaidAhead=<metres>` beside `PlacesTrap=1`: the trap is placed this far along the aim rather than at the user's feet,
	 * and short of a wall that stands nearer. Gut Wire's "across the ground directly in front of you". In centimetres;
	 * nought for a row that states none. Neither a thrown nor a worn trap reads it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float TrapLaidAheadCm = 0.0f;

	/**
	 * THE WAR WEAPON SKILLS' SHARED PIECE A, A TRAP LEFT AT A MOVE'S DEPARTURE POINT (issue #2972, slice WS3):
	 * `LeavesTrapAtDeparture=1` on a Movement row that arrives once. When the move is made, a W8 row trap
	 * (`ACataclysmMinion::PlaceRowTrap`) is placed at the point the caster left, not where it arrived. The trap's cast is
	 * the row's own small blast, not the move (`UCataclysmSkillTemplate::RowForALeftTrap`): a Strike of
	 * `TrapBlastRadius` metres all round, centred on the enemy that set it off, at this row's own damage figure and with
	 * its tags. Grapple's "leaving a trip mine at your departure point". The parser refuses any figure but 1.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bLeavesTrapAtDeparture = false;

	/**
	 * `LeavesTrapWhereItLands=1` on a Projectile row that scatters a rack over a marked area (`ScatterRadius`): each shot
	 * of the rack places a W8 row trap where it lands, casting the same small blast `bLeavesTrapAtDeparture`'s trap casts.
	 * Artillery Barrage's "each bolt deploying a proximity mine on landing" (issue #2972, slice WS3). The parser refuses
	 * any figure but 1, and the key on a row with no `ScatterRadius`, whose shots are the only landings it reads.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bLeavesTrapWhereItLands = false;

	/**
	 * `TrapBlastRadius=<metres>` beside `LeavesTrapAtDeparture=1` or `LeavesTrapWhereItLands=1`: the radius of the strike
	 * the left trap casts. Centimetres; nought for a row that states none. The parser refuses nought or less, a left trap
	 * stating none, and a radius on a row that leaves no trap. Its trigger radius and arming time are W8's
	 * `TriggerRadius` and `ArmingSeconds`, read beside a left trap as beside `PlacesTrap=1`, and the machinery's 3 m and
	 * 1 s where the row states neither.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float TrapBlastRadiusCm = 0.0f;

	/**
	 * THE WAR WEAPON SKILLS' SHARED PIECE B, A DELAYED CAST AT A DISTANT POINT (issue #2972, slice WS3):
	 * `CastDelay=<seconds>` on a Projectile. The point is MARKED WHEN THE SKILL IS USED -- the aim, clamped to the row's
	 * `Range` as every ranged row's aim is (`UCataclysmSkillTemplate::AimedPointWithin`) -- and nothing more happens
	 * until this many seconds after the throw would have been released; then the row's effect resolves at the marked point
	 * as a throw released then would (`UCataclysmProjectileSkill::ActivateAbility`). The use is paid for at once, and the
	 * skill is running for the whole delay. Artillery Barrage's "After a 1 second delay". Nought for every row that
	 * states none; the parser refuses nought or less.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float CastDelaySeconds = 0.0f;

	/**
	 * `ScatterRadius=<metres>` on a Projectile rack (`Count` above 1 beside an `Interval`): each throw of the rack lands at
	 * once at its own point of a circle this wide round the marked point (`UCataclysmProjectileSkill::ScatterPoint`), and
	 * strikes in the row's `Radius` there, instead of being thrown at an enemy. Thrown whether or not an enemy is near.
	 * Artillery Barrage's "rain down 18 explosive bolts on the marked area over 3 seconds" (issue #2972, slice WS3).
	 * Centimetres, the row's own figure and not widened by area of effect; nought for every row that states none. The
	 * parser refuses nought or less, and the key on a row that throws no rack.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float ScatterRadiusCm = 0.0f;

	/**
	 * THE WAR WEAPON SKILLS' SLICE WS4a (issue #2972, the WS4 plan's P11): `ArmourIgnored=<percent>` on a Strike or a
	 * Projectile. Each blow of the skill ignores that share of the target's armour, carried on the blow as
	 * `FCataclysmHitDelivery::NamedArmorPenetrationPercent` (`UCataclysmSkillTemplate::HitTargets`, and a flying shot's
	 * `ACataclysmProjectile::HitOne`), so the damage calculation's clamp to 100 and a defender whose armour cannot be
	 * ignored both hold. The Crossbow's Armor Piercing Bolt, "ignores 40% of the target's armor". Nought for every row
	 * that states none; the parser refuses nought or less, and above 100.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float ArmourIgnoredPercent = 0.0f;

	/**
	 * `KillsBelowPercent=<percent>` on a Strike (slice WS4a, the WS4 plan's P10), or on a SelfBuff beside `EveryBlow=1`
	 * for every blow its holder lands (the Void Fist's Appetite, 2026-12-21): a landed blow that leaves its target
	 * alive and STRICTLY below that share of its maximum health kills it, through
	 * `UCataclysmAbilitySystemComponent::KillIfLeftBelow`, which never kills a Boss or a Cataclysm Boss (reading 9,
	 * ruled 2026-11-28: "Bosses are exempt, as they are from stun"). Judged AFTER the blow, as Path of Exile's Culling
	 * Strike kills an enemy the hit left low. The Greatsword's Executioner's Arc, "Enemies below 5% HP are instantly
	 * killed". Nought for every row that states none; the parser refuses nought or less, and 100 or more.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float KillsBelowPercent = 0.0f;

	/**
	 * `StaggerAbovePercent=<percent>` beside W5's `Stagger` (slice WS4a, P10): the stagger is laid only on a target whose
	 * health was STRICTLY above that share of its maximum BEFORE the blow, so the arc's own damage does not decide
	 * whether a fresh enemy is staggered. Executioner's Arc's "Enemies above 90% HP are staggered for 1.5 seconds". Nought
	 * for every row that states none, which staggers whatever the row's `Stagger` reaches; the parser refuses nought or
	 * less, 100 or more, and the key on a row with no `Stagger`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float StaggerAbovePercent = 0.0f;

	/**
	 * `StaggerBecomesDamage=<percent>` and `StaggerBecomesDamageSeconds=<seconds>` on a self buff (slice WS4a, the WS4
	 * plan's P4). While the buff runs, a stagger that would land on its caster is turned into that percent of increased
	 * damage for those seconds, and does not land -- ONLY WHILE THAT BONUS IS NOT ALREADY RUNNING: a stagger arriving
	 * during it lands, and does not refresh it (the coordinating session's ruling of 2026-11-29 on Iron Skin's two
	 * stagger clauses). `UCataclysmSelfBuffSkill::TurnAStaggerIntoDamage`, asked by `UCataclysmSkillEffects::ApplyStagger`.
	 * Iron Skin, "taking a hit that would stagger you instead grants you 10% bonus damage for 3 seconds". Nought for every
	 * row that states none; the parser refuses nought or less, and either key without the other.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float StaggerBecomesDamagePercent = 0.0f;

	/** The seconds the bonus `StaggerBecomesDamagePercent` grants lasts. See there. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float StaggerBecomesDamageSeconds = 0.0f;

	/**
	 * THE WAR WEAPON SKILLS' SLICE WS4b (issue #2972, the WS4 plan's P7): A SELF BUFF LAYS FIGURES ON ALLIES NEAR IT, AT
	 * THE CAST, FOR ITS DURATION. `AllyRadius=<metres>` is how far from where the use is cast an ally is found, judged
	 * ONCE, at the cast (a judgement of the plan, accepted: not followed like an aura). The caster is never among them,
	 * and an ally refusing buffs from allies is passed over. THE OWNER'S "minions=allies" (2026-11-28): the player's
	 * minions are allies. What each ally receives is stated by the keys beside it -- `AllySharePercent`,
	 * `AllyIncreasedDamage`, `AllyDamageTakenLess`, `GadgetHealthPercent` -- and `UCataclysmSelfBuffSkill::
	 * HelpAlliesAtTheCast` lays it; `EndAbility` takes it back, however the buff ends. Area of effect widens it
	 * (`UCataclysmSelfBuffSkill::HelpsWithinCm`, 2026-12-23). Nought for every row that states none; the parser refuses nought or less, and an
	 * `AllyRadius` that gives its allies nothing.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float AllyRadiusCm = 0.0f;

	/**
	 * `AllySharePercent=<percent>` (slice WS4b, P7): each ally found receives that share of the row's own `damage` and
	 * `armor` grants of kind `increased` with no fourth part: the damage on its own ability system
	 * (`UCataclysmAbilitySystemComponent::AddStatModifier`, which a minion's blow reads), the armour as a placed stack of
	 * `ArmourIncreased`, read at the armour step, because a minion has no stat line to lay a grant on. The War
	 * Greatsword's War Shout, "Nearby allies within 10 meters also receive half the bonus": 50. Nought for every row that
	 * states none; the parser refuses nought or less, above 100, and a share of a row whose `Grants` hold nothing to share.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float AllySharePercent = 0.0f;

	/**
	 * `AllyDamageTakenLess=<percent>` (slice WS4b, P7): each ally found takes that much less damage, a "less" multiplier
	 * of its own read for every defender (a placed stack of `DamageTakenLess`, step 6a3 of the damage calculation). The
	 * War Shield's Fortress, "nearby allies within 6 meters take 30% less damage". Nought for every row that states none;
	 * the parser refuses nought or less, and 100 or more.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float AllyDamageTakenLess = 0.0f;

	/**
	 * `AllyGadgetsOnly=1` (slice WS4b, P7 and P8): the allies are the caster's own gadgets within `AllyRadius`
	 * (`ACataclysmMinion::IsGadget`, a placed machine that is not a trap) and nobody else. The War Spear's Phalanx Stance,
	 * "all active gadgets within 10 meters".
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bAllyGadgetsOnly = false;

	/**
	 * `GadgetHealthPercent=<percent>` beside `AllyGadgetsOnly=1` (slice WS4b, P8, the coordinating session's ruled
	 * reading of Phalanx Stance's "+20% HP"): at the cast each gadget found has its own maximum health raised by that
	 * percent and its current health raised by the same amount; when the buff ends the maximum goes back down by what was
	 * added and current health is held at no more than it, never killing the gadget. Nought for every row that states
	 * none; the parser refuses nought or less, and the key without `AllyGadgetsOnly=1`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float GadgetHealthPercent = 0.0f;

	/**
	 * `StoresBlockedDamage=1` beside `StoreCapPercent` (slice WS4b, P5): while the buff runs, what each block of its
	 * caster's removes is added to a store on the caster's ability system, held at `StoreCapPercent` of weapon damage, and
	 * the whole store is added to the caster's next hit that is not a spell and not a tick, after the buff has ended as
	 * well (`UCataclysmAbilitySystemComponent::SpendStoredAbsorbedDamage`). The War Shield's Braced Guard, "Damage blocked
	 * during this time is stored and added to your next attack as bonus damage up to a cap of 200% weapon damage". NOT
	 * Martyr's Ember's `StoresFromHitTaken`, which fills from damage that reached health and is spent only while its buff
	 * runs. The parser refuses it with no `StoreCapPercent` above nought.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bStoresBlockedDamage = false;

	/**
	 * `ReflectsBlockedPercent=<percent>` (slice WS4b, P6): while the buff runs, every block of its caster's deals that
	 * percent of what the block removed to the attacker, as the worn row "Reflect 20%-100% of damage blocked back at
	 * attackers" deals its share: a blow returned for one taken, which cannot be retaliated against, cannot critically
	 * strike and cannot leech. The War Shield's Fortress, "every blocked hit is reflected back at the attacker for 500% of
	 * the blocked damage". Nought for every row that states none; the parser refuses nought or less.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float ReflectsBlockedPercent = 0.0f;

	/**
	 * `HitBonusOfMaximumHealth=<percent>` (slice WS4b, P12): while the buff runs, every hit of its caster's that is not a
	 * tick and not a share struck at an ally deals bonus damage equal to that percent of the caster's maximum health,
	 * added whole to the finished figure, as a next-attack bonus is. The War Fist's Unchained Fury, "Every hit deals
	 * bonus damage equal to 10% of your maximum HP". Nought for every row that states none; the parser refuses nought
	 * or less.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float HitBonusOfMaximumHealthPercent = 0.0f;

	/**
	 * THE WAR WEAPON SKILLS' SLICE WS4c (issue #2972, the WS4 plan's P9): `OnDeathAilment=<name>` beside
	 * `OnDeath=Gore` and `OnDeathRange` on a Strike. When THIS SKILL'S BLOW kills -- the dying creature's killing-blow
	 * record names this skill, and the blow was not a tick (`UCataclysmWoundBurst::GoreFromDying`, called from
	 * `UCataclysmSkillEffects::MarkDead` beside `UCataclysmKillFervour::PayForTheKillingBlow`) -- the named ailment is
	 * laid at `OnDeathAilmentMagnitude` times its normal damage on every enemy of the caster within `OnDeathRange` of
	 * where it fell, the dying creature excluded. The War Axe's Skull Splitter, "If the blow kills the target it explodes
	 * in a shower of gore that applies bleed at 15 times its normal damage to all enemies within 5 meters". Empty for
	 * every row that states none; the parser refuses a name no ailment has, and the key without `OnDeath=Gore`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString OnDeathAilment;

	/**
	 * `OnDeathAilmentMagnitude=<times>` beside `OnDeathAilment` (slice WS4c, P9): the gore's ailment at that many times
	 * its normal damage. Nought for a row that states none, which lays it at its normal damage; the parser refuses nought
	 * or less, and the key with no `OnDeathAilment`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float OnDeathAilmentMagnitude = 0.0f;

	/**
	 * `DepartureTrapNeedsEnemyWithin=<metres>` beside `LeavesTrapAtDeparture=1` (slice WS4c, P15): the trap is left only
	 * when an enemy of the caster's stood within that many metres of the line from the departure point to where the move
	 * arrived, measured as `UCataclysmTargeting::FindEnemiesInLine` measures a charge's line. The War Dagger's Vanishing
	 * Trap, "If you teleport through or past an enemy" (the coordinating session's ruled reading: within 1.5 m of the
	 * line). Centimetres; nought for every row that states none, whose trap is always left. The parser refuses nought or
	 * less, and the key without `LeavesTrapAtDeparture=1`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float DepartureTrapNeedsEnemyWithinCm = 0.0f;

	/**
	 * `TrapLifeSeconds=<seconds>` beside a trap the row leaves (slice WS4c, P16): the trap stands that long from being
	 * placed, in place of the machinery's `ACataclysmMinion::SkillTrapSeconds`, lengthened by the player's
	 * `minion_duration` rows as every skill trap's life is and NOT made endless by "Traps do not expire" (a judgement:
	 * the sentence states the window). Vanishing Trap's "for 4 seconds" (ruled: from placement, armed at once). Nought for
	 * every row that states none; the parser refuses nought or less, and the key on a row that leaves no trap.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float TrapLifeSeconds = 0.0f;

	/**
	 * `TrapStrikesEach=1` beside a trap the row leaves and its `TrapLifeSeconds` (slice WS4c, P16): the trap is NOT used
	 * up when it goes off. It strikes each enemy that comes within its trigger radius ONCE, by its blast centred on that
	 * enemy and capped to it (one target), keeps the enemies it has struck, and stands until its life ends. Vanishing
	 * Trap's "triggers on any enemy that walks over it" (the ruled reading). The parser refuses any figure but 1, the key
	 * with no `TrapLifeSeconds` (a trap that is never spent ends only by its life), and the key on a row that leaves no
	 * trap.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bTrapStrikesEach = false;

	/**
	 * `TrapAilment=<name>` beside a trap the row leaves (slice WS4c, P17): the ailment the left trap's blast lays on what
	 * it strikes, copied by `UCataclysmSkillTemplate::RowForALeftTrap` into the blast's own `Ailment`, which copies only
	 * the blast's numbers otherwise. A key of its own, so the row's `Ailment` is laid by nothing else and Grapple and
	 * Artillery Barrage are unchanged. Vanishing Trap's "The trap deals physical damage and applies bleed" and Death by a
	 * Thousand Cuts' mines. Empty for every row that states none; the parser refuses a name no ailment has, and the key
	 * on a row that leaves no trap.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	FString TrapAilment;

	/**
	 * `TrapAilmentMagnitude=<times>` beside `TrapAilment` (slice WS4c, P17): copied into the blast's `AilmentMagnitude`.
	 * Death by a Thousand Cuts' "bleed at double its normal damage": 2. Nought for a row that states none, which lays it
	 * at its normal damage; the parser refuses nought or less, and the key with no `TrapAilment`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float TrapAilmentMagnitude = 0.0f;

	/**
	 * `LeavesTrapsInARing=<count>` beside `RingRadius` and `TrapBlastRadius` on a self buff (slice WS4c, P18): at the cast
	 * the buff leaves that many traps of the row's own blast (`RowForALeftTrap`), evenly spaced on a circle of
	 * `RingRadius` round where the use is cast, the first along the aim. Death by a Thousand Cuts' "Scatter 5 proximity
	 * mines in a ring around yourself". Nought for every row that states none; the parser refuses anything but a whole
	 * number of 2 or more.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	int32 LeavesTrapsInARing = 0;

	/**
	 * `RingRadius=<metres>` beside `LeavesTrapsInARing` (slice WS4c, P18), in centimetres; refused at nought or less. OR
	 * beside `Minions` on a Deployable (2026-12-23): what a use places stands evenly round the place it is put down, on a
	 * circle of this radius, the row's first kind to the front. Iron Fortress, "arranged around your position".
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float RingRadiusCm = 0.0f;

	/**
	 * `TrapMagnitudeWhileBuffRuns=1` beside `LeavesTrapsInARing` and `TrapAilmentMagnitude` (slice WS4c, P19): the ring's
	 * traps lay their ailment at `TrapAilmentMagnitude` only while the buff that left them runs; when it ends, every one
	 * still standing is set back to the ailment's normal damage, before `TrapsGoOffAtEnd` sets them off
	 * (`UCataclysmSelfBuffSkill::EndAbility`). Death by a Thousand Cuts' "Each mine that detonates during the frenzy
	 * applies bleed at double its normal damage". The parser refuses any figure but 1, and the key without both partners.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bTrapMagnitudeWhileBuffRuns = false;

	/**
	 * `TrapsGoOffAtEnd=1` beside `LeavesTrapsInARing` (slice WS4c, P20): when the buff ends, a cancel included, every trap
	 * this cast left that still stands goes off once where it stands, with no enemy setting it off, and is gone
	 * (`ACataclysmMinion::GoOffWhereItStands`). Death by a Thousand Cuts' "When the frenzy ends, any remaining mines
	 * detonate simultaneously". The parser refuses any figure but 1, and the key without `LeavesTrapsInARing`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bTrapsGoOffAtEnd = false;

	/**
	 * THE WAR WEAPON SKILLS' SLICE WS4d (issue #2972, the WS4 plan's P21): `HoldsDuringDelay=1` beside `CastDelay` on a
	 * Projectile. While the use waits out its delay the caster cannot walk, as a held swing roots its caster:
	 * `UCataclysmProjectileSkill::IsHoldingACast`, which `ACataclysmPlayerController::PawnCannotWalk` asks beside
	 * `UCataclysmStrikeSkill::HoldStopsWalking`. Other skills are not refused (Warlord's Decree's channel refuses none),
	 * and a death breaks the hold and resolves nothing (`UCataclysmSkillEffects::MarkDead`), as a cancel does. The War
	 * Warhammer's Worldbreaker, "Channel for 1.5 seconds then bring your hammer down ... at a target location up to 8
	 * meters away", as the coordinating session ruled on 2026-11-29. The parser refuses any figure but 1, and the key with
	 * no `CastDelay`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bHoldsDuringDelay = false;

	/**
	 * `WallSheltersPercent=<percent>` beside `Terrain=Wall`, `TerrainSize` and `TerrainDuration` on a self buff (slice
	 * WS4d, P13): at the cast the buff raises its wall across its aim in front of the caster
	 * (`UCataclysmSelfBuffSkill::RaiseItsWall`), and for as long as the wall stands, the caster and every ally of the
	 * caster's standing BEHIND it take this much less damage from a blow struck from IN FRONT of it
	 * (`ACataclysmTerrain::ShelterLessPercentFor`, step 6a4 of the damage calculation). The War Shield's Shield Wall,
	 * "reduces incoming damage from the front by 50% for all allies behind it", with the owner's ruling that minions are
	 * allies and the player behind it is sheltered too. Nought for every row that states none; the parser refuses nought
	 * or less, 100 or more, and the key with no `Terrain=Wall`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float WallSheltersPercent = 0.0f;

	/**
	 * THE FIRST VOID WEAPON SKILLS (2026-12-21), five keys. `PullsToLandingPoint=1` on a Projectile that lands at once at
	 * its aim (no `Speed`, no `Pierce`), beside a `ForcedMovement` naming Pull: the Pull draws what the landing struck
	 * toward THE POINT IT LANDED AT, not toward the caster. The Void Staff's No Way Out and the Void Warhammer's Fallen
	 * Moon. The parser refuses any figure but 1, and the key with no Pull or with a Speed or a Pierce.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bPullsToLandingPoint = false;

	/**
	 * `PullsAtDelayStart=1` beside `PullsToLandingPoint=1` and a `CastDelay`: every enemy within the row's `Radius` of the
	 * marked point is drawn to it WHEN THE DELAY BEGINS, by a pull that strikes nobody
	 * (`UCataclysmProjectileSkill::PullToTheMarkedPoint`), and the landing then lays the row's other verbs and not the
	 * Pull again. Fallen Moon: "drags every enemy near the point to it", and the moon lands 1.5 seconds later.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bPullsAtDelayStart = false;

	/**
	 * `PullsNeighboursWithin=<metres>` beside `EveryBlow=1` and a `ForcedMovement` naming Pull on a self buff: each blow
	 * the buff's holder lands draws every OTHER enemy within this distance of the enemy struck toward that enemy, by the
	 * row's `ForcedMovementDistance`, and leaves the enemy struck where it is
	 * (`UCataclysmSelfBuffSkill::PullTheNeighboursOf`). The Void Warhammer's Weight. Centimetres; nought for every row
	 * that states none.
	 *
	 * AND BESIDE A `Speed` ON A PROJECTILE: each enemy the shot lands on is where every OTHER enemy within this distance
	 * is drawn to, and is itself not pulled (`UCataclysmSkillTemplate::LayWhatALandedShotCarries`). The Void Spear's
	 * Anchor.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float PullsNeighboursWithinCm = 0.0f;

	/**
	 * `StrikesAgainAfter=<seconds>` on a Strike: the same blow lands once more, in the same place, this long after it
	 * first landed, wherever its user has gone since (`UCataclysmStrikeSkill::StrikeAgainLater`). The Void Warhammer's
	 * Fault. Nought for every row that states none. The parser refuses it beside a spin, a held swing, a placed trap and
	 * a planted weapon, none of which lands one blow.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float StrikesAgainAfterSeconds = 0.0f;

	/**
	 * `GroundPullSpeed=<metres a second>` beside the Ground riders: the ground the skill leaves draws every enemy inside
	 * it toward its centre at this speed for as long as it lasts (`ACataclysmGroundZone::PullStep`), as a well in a Void
	 * dungeon draws the player. A STEADY DRAW IS NOT A SHOVE: the rule that halves each displacement inside 5 seconds
	 * does not apply to it, the owner's ruling of 2026-12-21 ("your rec"). The Void Staff's Gravity Well. Centimetres a
	 * second; nought for every row that states none.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float GroundPullCmPerSecond = 0.0f;

	/**
	 * THE LAST VOID WEAPON SKILLS (2026-12-21). `PullsToStart=1` on a Movement skill of `Mode=Blink`, beside a
	 * `ForcedMovement` naming Pull: the Pull draws what the blink struck, at both its ends, to THE POINT IT BEGAN AT, and
	 * not to its user, who has left that point (`UCataclysmSkillTemplate::PullsThisUseToward`). The Void Spear's Vanishing
	 * Point. The parser refuses any figure but 1, and the key with another mode or with no Pull.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bPullsToStart = false;

	/**
	 * `LifeLeech=<percent>` on a Strike: that percent of the damage the target of each of its blows takes comes back to
	 * its user as life leech, beside what the user's own `life_leech` gives (`UCataclysmLeech::NoteHit`). The Void Fist's
	 * Rip Away. Nought for every row that states none; the parser refuses nought or less, and above 100.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float LifeLeechPercent = 0.0f;

	/**
	 * THE VOID WAND'S AND THE VOID WHIP'S (2026-12-21), four keys. `SilenceSeconds=<seconds>` on a Strike or a Movement
	 * skill: each enemy its blow lands on is silenced for this long, its basic attack left to it, a boss too
	 * (`UCataclysmSilence::ApplySilence`, laid by `UCataclysmSkillTemplate::ApplyStatedHitMarksTo`). The Void Wand's
	 * Silence and Step Between. Nought for every row that states none; the parser refuses nought or less.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float SilenceSeconds = 0.0f;

	/**
	 * `FearSeconds=<seconds>` on a Debuff: each enemy its blow lands on runs from the skill's user for this long
	 * (`UCataclysmFear::ApplyFear`, laid by the same function). Refused as every other fear is: by a boss, and by an
	 * enemy stunned, knocked down or frightened in the last 5 seconds. The Void Wand's Dread Whisper. Nought for every
	 * row that states none; the parser refuses nought or less.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float FearSeconds = 0.0f;

	/**
	 * `PullsToFarthest=1` on a Strike, beside a `ForcedMovement` naming Pull: every enemy the swing landed on is drawn
	 * to where the farthest of them stood as the swing struck, and that one stays
	 * (`UCataclysmStrikeSkill::DragToTheFarthestOf`), in place of the blow's own Pull toward its user. The Void Whip's
	 * Crack Together. The parser refuses any figure but 1, and the key with no Pull or with one target alone.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bPullsToFarthest = false;

	/**
	 * WHAT A TRAP'S OR A GADGET'S COPY OF AN ULTIMATE THAT MOVES ITS USER STRIKES AS, 2026-12-23. No row of the sheet states
	 * either: only `ACataclysmMinion::AsADeviceCasts` writes them, so neither is a property the parser or a tool reads.
	 *
	 * `bStrikesOneInTurn`: each swing strikes one enemy within reach that nothing hides, the one this use has struck the
	 * fewest times, and the nearest of those. `StrikeLineCm`: the swing strikes everything along a line this long from where
	 * it is cast, `RadiusCm` to each side, instead of a circle. Nought strikes no line.
	 */
	bool bStrikesOneInTurn = false;
	float StrikeLineCm = 0.0f;

	/**
	 * THE LEAST A TRAP'S STRIKE REACHES FROM THE TRAP, 2026-12-23: the trap's own trigger radius, so the enemy that set it
	 * off is struck. Written by `ACataclysmMinion` alone and by no row, as the two above. Read by `ScaledRadiusCm`, last.
	 */
	float LeastReachCm = 0.0f;

	/**
	 * WHAT A GADGET HOLDS ROUND ITSELF AS AN AURA, 2026-12-23. The owner of the specials that a trap or a gadget could not
	 * cast: "Maybe for specials that get turned into traps/gadgets they become more of an aura on that gadget?" Written by
	 * `ACataclysmMinion::AsItsAura` alone and by no row, as the three above.
	 *
	 * `bOnlyItsGround`, on a Strike: the use lays its ground where it is cast from and swings at nobody. `bHeldByItsGadget`,
	 * on a self buff: it has no end of its own, and runs for as long as its gadget holds the player
	 * (`ACataclysmMinion::HoldsInItsAura`).
	 */
	bool bOnlyItsGround = false;
	bool bHeldByItsGadget = false;

	/**
	 * On a Strike: it is the burst of a burning image (Echo's, as a trap or a gadget's further shot casts it), so what is drawn
	 * is the burst where the image stood and no swing. Written by `ACataclysmMinion::AsADeviceCasts` alone.
	 */
	bool bBurstsAsAnImage = false;

	/**
	 * `TakesEnemiesAlong=1` on a Movement skill of `Mode=Blink`: every enemy within the row's `Radius` of the point the
	 * blink left goes with its user and is put down round where the user arrived
	 * (`UCataclysmMovementSkill::CarryEnemiesTo`), before the blow, which strikes them there. Never a boss, nor an
	 * enemy immune to being moved: the blow strikes those where they stand. The Void Whip's Dragged Under. The parser
	 * refuses any figure but 1, and the key with another mode or with no Radius.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bTakesEnemiesAlong = false;

	/**
	 * `GroundAtStartOnly=1` on a Movement skill of `Mode=Blink` with a ground of its own: the ground is left where the blink
	 * began and none where it arrives. Foul Wake, "The ground you fled burns" (2026-12-23); Ashwalk, "Both points burn",
	 * states none. The parser refuses any figure but 1, and the key with another mode or with no ground.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bGroundAtStartOnly = false;

	/**
	 * THE VOID DAGGER'S (2026-12-22), three keys. `HitsAgainPercent=<percent>` and `HitsAgainAfter=<seconds>` on a
	 * SelfBuff, stated together: while the buff runs, every hit its holder lands is dealt to the same enemy again this
	 * many seconds later, at this share of what it sent (`UCataclysmAbilitySystemComponent::RepeatThisHitLater`). The
	 * second hit is not repeated. Hollow Edge. Nought for every row that states none; the parser refuses nought or
	 * less.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float HitsAgainPercent = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float HitsAgainAfterSeconds = 0.0f;

	/**
	 * THE VOID'S FEEDING DARK (2026-12-22), three keys of an aura, stated together. "When an enemy dies within it, you
	 * recover 2% of your maximum health and the remaining cooldowns of your skills become 0.5 seconds shorter. The same
	 * happens each time a Boss within it has lost 2% of its maximum health."
	 *
	 * `DeathHealthPercent=<percent>` of the caster's maximum health and `DeathCooldownSeconds=<seconds>` off every
	 * running cooldown are what one death pays. `BossHealthStepPercent=<percent>` is how much of its maximum health a
	 * Boss loses for each further payment. A row making the caster's auras more effective raises the first two and not
	 * the third. `UCataclysmAuraSkill::Feed`. The parser refuses nought or less, and one of the three without the rest.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float DeathHealthPercent = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float DeathCooldownSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float BossHealthStepPercent = 0.0f;

	/**
	 * `SwapsWithEnemy=1` on a Movement skill of `Mode=Swap`: the caster changes places with the enemy nearest the aim
	 * that it can see within `Range`, and not with a minion, and the move's blow strikes that enemy alone. Never a
	 * boss, nor an enemy immune to being moved. Trade Places. The parser refuses any figure but 1, and the key with
	 * another mode.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bSwapsWithEnemy = false;

	/**
	 * Whether this row leaves a trap of its own blast: at a move's departure point, where each scattered shot lands, or
	 * in a ring round a self buff's caster (slice WS4c).
	 */
	bool LeavesATrap() const
	{
		return bLeavesTrapAtDeparture || bLeavesTrapWhereItLands || LeavesTrapsInARing > 0;
	}

	/** True when every blow the skill lands counts as struck from behind. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bRearHits = false;

	/**
	 * `RearHitsSeconds=<seconds>` on an aura (issue #2885): for that long from its start, every hit its holder lands counts
	 * as from behind, of any skill and wherever the holder stands. Grave Shroud's "For the first 5 seconds every hit you
	 * land counts as from behind." `RearHits` above is about that skill's own blows. Nought for every row that states none;
	 * the parser refuses nought or less. `UCataclysmAuraSkill::StrikesFromBehindAsItBegins`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	float RearHitsSeconds = 0.0f;

	/** True when the cell parsed with no unreadable entry. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill Shape")
	bool bValid = true;

	/** Leaves a burning patch of ground behind. Both halves are needed. */
	bool LeavesGround() const
	{
		return GroundRadiusCm > 0.0f && GroundDuration > 0.0f;
	}
};

/**
 * Reading a skill's shape and numbers out of the two generated columns.
 *
 * Static functions over strings, like UCataclysmDamageCalculation is static
 * functions over numbers, so the whole of it can be tested by passing text in
 * without constructing an ability or a world.
 *
 * THE GENERATOR ALREADY REFUSED A BAD CELL. tools/generate_datatables.py rejects
 * an unknown shape, an unknown parameter, a repeated one and a non-numeric
 * value, so anything reaching here has been checked once. This parser is
 * deliberately not a second validator of the same rules -- it is the reader --
 * but it does record that it failed rather than returning zeros, because a
 * radius of zero and a radius nobody wrote look identical at the point of use.
 */
UCLASS()
class CATACLYSM_API UCataclysmSkillShapes : public UObject
{
	GENERATED_BODY()

public:
	/** The shape a Shape column value names, or None if it names no shape. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Shape")
	static ECataclysmSkillShape ShapeFromName(const FString& ShapeName);

	/** The name a shape is written as in the sheet. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Shape")
	static FString NameOfShape(ECataclysmSkillShape Shape);

	/**
	 * Read a `Key=Value; Key=Value` cell.
	 *
	 * @param Text      the Shape Params cell
	 * @param OutError  set to the first unreadable entry, empty when all read
	 */
	static FCataclysmSkillShapeParams ParseParams(const FString& Text,
												  FString* OutError = nullptr);

	/**
	 * The Status.* tag for a named effect, or an invalid tag for none.
	 *
	 * The tags are generated from the Buffs, Debuffs and DoTs sheets by
	 * tools/generate_gameplay_tags.py, so an effect the design lists has a tag
	 * and one it does not, does not. Punctuation is dropped, because a tag
	 * segment allows only letters, digits and underscores: "Void Splinter"
	 * becomes Status.DoT.VoidSplinter.
	 *
	 * THE SHEET AN EFFECT CAME FROM IS THE MIDDLE SEGMENT, so the tag says
	 * whether the effect harms: Status.Buff.Commander, Status.Debuff.Cripple,
	 * Status.DoT.Bleed. Issue #1145. This takes only a name and finds the branch
	 * by asking the tag vocabulary for each of the three in turn, so a caller
	 * writing Effect=Cripple in a skill cell does not have to know the kind and
	 * the sheet stays the single place it is decided.
	 *
	 * A TAG ONCE FOUND IS REMEMBERED, so a caller may ask for the same one in every frame. Issue #3032.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill Shape")
	static FGameplayTag StatusTagFor(const FString& EffectName);

	/** How many times `StatusTagFor` has searched the tag list, which a name it remembers does not make it do. */
	static int32 StatusTagSearchesForTests();

	/**
	 * Read a comma-separated Tags cell into a container.
	 *
	 * WHAT THE TAGS ARE FOR. Scoping. UCataclysmStatPipeline::ModifierApplies
	 * asks whether the skill in hand carries every tag a modifier requires, so
	 * an increase scoped to Element.Demonic reaches a Demonic skill and no
	 * other.
	 *
	 * A NAME THAT IS NOT A REGISTERED TAG IS SKIPPED, not treated as an error.
	 * tools/generate_datatables.py already checks every tag in every Tags cell
	 * against the generated tag list and refuses the row otherwise, so a name
	 * arriving here that the manager does not know means the table was edited
	 * in the editor rather than generated. Skipping narrows what that skill
	 * scales with; failing would stop it running at all, which is worse.
	 */
	static FGameplayTagContainer TagsFromCell(const FString& Cell);
};
