// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmAilments.generated.h"

class AActor;
class UAbilitySystemComponent;
class UGameplayAbility;
struct FGameplayEffectSpec;
struct FGameplayTag;
struct FGameplayTagContainer;

/**
 * What an ailment does when its chance lands. Issue #899.
 *
 * SIX SHAPES FOR ELEVEN AILMENTS, because the ailments differ in what their rows
 * say and not in how they are applied. Every shape is one call into
 * `UCataclysmSkillEffects`, which is where every lasting effect in the game is
 * applied, so an ailment from gear is the same effect a skill applies and the
 * same one `UCataclysmDebuffs` counts.
 */
enum class ECataclysmAilmentShape : uint8
{
	/** Bleed, Poison, Disease, Necrosis and Burn: the row's damage a tick times
	 *  the magnitude, for the row's duration. Every row says "Magnitude scales
	 *  the damage". */
	DamageOverTime,

	/** Shred: the row's strength times the magnitude, for the row's duration.
	 *  Its row says magnitude raises the reduction. */
	StrongerWithMagnitude,

	/**
	 * Madness: the row's duration, whatever the chance was. The owner's answer of 2026-12-22 to "May gear make madness
	 * longer than 3 seconds?": no. Until then a chance above 100% lengthened it.
	 */
	AtItsRowsDuration,

	/**
	 * Weaken: the same division as Cripple below -- the reduction up to the
	 * row's cap and the surplus into the duration -- applied to the stat the
	 * row names rather than carried on the tag. Issue #1256.
	 *
	 * WHY IT IS A SEPARATE CASE FROM CRIPPLE'S. The arithmetic is identical and
	 * shared, in `CapThenExtend` below. What differs is where the figure goes,
	 * and that is not a detail: Cripple's reduction has no attribute to move,
	 * because an enemy's walk speed is `DesignedWalkSpeedCmPerSecond *
	 * SpeedMultiplier()` and its attack interval divides by the same, while
	 * Weaken's does -- `WeaponDamageOf` reads `attack_damage` live on every
	 * blow.
	 *
	 * THE CASE THIS REPLACED WAS `AtItsRowsFigures`, which passed the row's
	 * duration and no strength at all, so a chance above 100% changed nothing
	 * about Weaken: not its reduction, not its duration. Weaken was the only
	 * ailment using it, so the case went with it.
	 */
	StrongerThenLongerOnAStat,

	/**
	 * Cripple: the row's strength times the magnitude up to the row's cap, and
	 * the magnitude left over extends the duration instead. Issue #1256.
	 *
	 * THE DESIGN DOCUMENT STATES THIS SHAPE, twice. `docs/Cataclysm_GDD_v2.md`
	 * gives the general rule -- "A strength with a cap, such as a slow: the
	 * strength up to that cap, then the duration instead" -- and again per
	 * effect, "Cripple: the reduction, to a cap of 80%, then the duration". It
	 * also says magnitude "is never wasted", and names Stun as the one effect
	 * where it is.
	 *
	 * THE DIVISION AT THE CAP IS A JUDGEMENT THE DOCUMENT DOES NOT MAKE. It
	 * fixes that surplus becomes duration and not how much. The multiplier is
	 * split rather than a rate applied, so that the whole of it is spent and
	 * the two sides meet: `Scale / CapScale` is exactly 1 at the cap, which
	 * leaves the duration at the row's own figure there. `docs/DECISIONS.md`
	 * carries the reasoning and the alternative it was chosen over.
	 *
	 * IT NEEDS NO CONSTANT NOBODY HAS, which is the argument that decided it.
	 * A rate in seconds per surplus point would be a number the design states
	 * nowhere, and the project owner declined to invent one.
	 */
	StrongerThenLongerWithMagnitude,

	/** Stun, which shares one roll with a blunt weapon's own 10%. */
	Stun,

	/** Void Splinter: the row's share of the target's current health on each
	 *  tick, times the magnitude, for the row's duration. Issue #915. */
	ShareOfCurrentHealth,
};

/**
 * One ailment a blow can carry a chance to apply. Issue #899.
 *
 * EVERY NAME ONE AILMENT IS KNOWN BY IS ON ONE ROW, so the affix sheet, the stat
 * pipeline, the damage effect and the status effect table are joined in one
 * place rather than by four lists that could drift apart.
 */
struct FCataclysmAilmentKind
{
	/** The `Ailment` column of `game/Data/Affixes.csv`: "Bleed", "Void Splinter". */
	const TCHAR* Ailment;

	/** The stat holding the chance, in percent: "bleed_chance". The eleven names
	 *  were agreed with the session building enchantments, whose rows add to
	 *  the same stats. */
	const TCHAR* Stat;

	/** The name the chance travels under on a damage effect, as a set-by-caller
	 *  number: "Cataclysm.AilmentChance.Bleed". A plain name and not a gameplay
	 *  tag, for the reason `UCataclysmSkillEffects::StatedMagnitudeDataName`
	 *  gives: gameplay tags are generated from the workbook. */
	const TCHAR* DataName;

	/** The row of `game/Data/StatusEffects.csv` that says what the ailment does. */
	const TCHAR* StatusRow;

	/** The tag the applied effect grants. */
	const TCHAR* TagName;

	/** The gameplay attribute holding the chance. */
	FGameplayAttribute (*Attribute)();

	/**
	 * The stat scaling how LARGE this ailment is, in per cent, where 100 is the
	 * effect's own designed figure: "cripple_magnitude". Null for an ailment
	 * nothing scales.
	 *
	 * NULL FOR NINE OF THE ELEVEN, AND THAT IS CORRECT AUTHORING. Two passive
	 * nodes ask for this -- the Ravager's `Dragging Weight` and `Sapped` -- and
	 * no row anywhere asks for the other nine. A stat added for an ailment
	 * nothing scales would be a name in the map with nothing behind it, which
	 * `Cataclysm.StatExemption.EveryStatWithNoAttributeIsActuallyRead` exists to
	 * refuse for the exempt list and which is no better here. Issue #1767.
	 *
	 * IT MULTIPLIES THE MAGNITUDE RATHER THAN REPLACING IT. Magnitude's other
	 * source is chance overflow, and this scales whatever that produced.
	 */
	const TCHAR* MagnitudeStat;

	/** The gameplay attribute behind `MagnitudeStat`, or null with it. */
	FGameplayAttribute (*MagnitudeAttribute)();

	ECataclysmAilmentShape Shape;
};

/**
 * How an ailment a minion's own chance lays is priced, handed to `UCataclysmAilments::RollChancesOn` and `Apply`.
 * Issue #3098, Part 6: the pricing ruled by the coordinating session on 2026-12-06, "the same as the imp's burn".
 *
 * AS THE SUMMONED IMP SETS ITS BURN (`ACataclysmMinion::AttackTarget`, `bBurnsWhatItHits`; ruled 2026-09-17 and issue
 * #2784, Q4): the minion lays it, a damage over time deals the status row's flat figure times the magnitude, NOT SCALED
 * BY EITHER SIDE'S DAMAGE OVER TIME STATS, times the summoning skill's level factor on a creature, and every tick
 * credits the row that summoned the minion. A share of health takes no level factor, as `ApplyShareOfHealthOverTime`
 * takes none. The other kinds are laid by the minion as they are today, with nothing of its own to scale them.
 */
struct FCataclysmLaidByAMinion
{
	/** What a damage over time is multiplied by on this target: the summoning skill's level factor on a creature, 1
	 *  otherwise (`ACataclysmMinion::LevelFactorOnCreatures`). */
	float LevelFactor = 1.0f;

	/** The row every tick credits: the skill that summoned the minion, or None (`ACataclysmMinion::SummoningSkillRow`). */
	FName SkillRowToCredit;

	/**
	 * UNDER CONDUIT, THE COMMANDER WHOSE AILMENT THIS IS; null otherwise. Ruled by the coordinating session on 2026-12-20
	 * under the project owner's rulings of that day: every ailment a follower's blow lays from a chance roll is priced as
	 * the commander's own, scaled by the commander's damage over time stats ONLY (not `minion_damage`, which the blow
	 * already took), and applied in the commander's name. `LevelFactor` is then not read: the summoning skill's level
	 * comes through `SkillRowToCredit`, as a skill's own ailment's does. Every shape, not only damage over time.
	 */
	AActor* PricedAsTheirs = nullptr;

	/** The follower that dealt the blow, named as what deals each tick when `PricedAsTheirs` is set. */
	AActor* DealtBy = nullptr;
};

/** What a skill's own sentence says of the ailment it lays, and for whom: `UCataclysmAilments::LayStated`. */
struct FCataclysmStatedAilment
{
	/** The row's own chance, 100 where it states none. The applier's own chance is added to it. */
	float ChancePercent = 100.0f;

	/** The strength the row states, 1 where it states none. */
	float Magnitude = 1.0f;

	/** The tags the applier's own chance is asked with. Null asks with none. */
	const FGameplayTagContainer* SkillTags = nullptr;

	/** What the skill cost, as a percent of maximum health, for a chance that asks; below nought when not known. */
	float SkillHealthCostPercent = -1.0f;

	/** The applier's own chance where it was asked before, as a ground zone asks when it is left. */
	TOptional<float> OwnChancePercent;

	/** Whether a blow lays it, which then takes what a skill set on the enemy too (`AddChancesSetOn`: Hemlock). */
	bool bOfABlow = true;

	/** Whether that blow was a critical strike, for Lethal Dose. */
	bool bCritical = false;

	/** What the strength is multiplied by at the end: a Necrosis torn out and laid elsewhere at twice what it is. */
	float Times = 1.0f;

	/** As `UCataclysmAilments::Apply` takes them. */
	const UGameplayAbility* Skill = nullptr;
	const FGameplayTagContainer* SkillTagsWithNoSkill = nullptr;
	FName SkillRowWithNoSkill;
};

/**
 * A chance to apply an ailment on a hit, worked out where the blow is struck and
 * rolled where it lands. Issue #899.
 *
 * WHAT WAS MISSING. Eleven gear affixes read "Chance to bleed", "Chance to stun"
 * and so on, and none of them did anything. `UCataclysmItemModifiers` skipped
 * them with a comment saying they were applied where the hit is resolved, and
 * nothing applied them there or anywhere else.
 *
 * THE CHANCE BELONGS TO THE ATTACKER AND IS WORKED OUT ON THE ATTACKER'S SIDE.
 * `UCataclysmSkillEffects::ApplyHit` is the only place that holds the skill's
 * full tags, and it asks `ChancesFor` for each chance with them, so a row scoped
 * to melee or carrying a condition counts when it holds. Each chance above zero
 * travels on the damage effect as a set-by-caller number.
 *
 * THE ROLL IS MADE ON THE DEFENDER'S SIDE, because only the defender knows what
 * the blow did. `UCataclysmVitalAttributeSet` calls `RollOnLandedBlow` once the
 * blow has resolved.
 */
UCLASS()
class CATACLYSM_API UCataclysmAilments : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Every ailment, in the order `AILMENT_AFFIXES` lists them in
	 *  `sim/cataclysm_sim/affixes.py`. Eleven. */
	static TArrayView<const FCataclysmAilmentKind> Kinds();

	/**
	 * The ailment an `Ailment` cell of `game/Data/Affixes.csv` names, compared
	 * without regard to case, or null for a name no ailment has.
	 */
	static const FCataclysmAilmentKind* KindNamed(const FString& Ailment);

	/** Rolls one chance to madden `Target`, as a hit's chance is rolled, in the name of `By`. Whether it went mad. */
	static bool MaddenByChance(AActor* By, AActor* Target, float Chance);

	/**
	 * The ailment a skill row's `Ailment=` key names, or null. Issue #2580, [N1]. A key's value cannot carry a space,
	 * so the row writes `VoidSplinter` where the affix sheet writes "Void Splinter": compared with every space taken out
	 * of both, and without regard to case. Which names a row may write is the generator's closed set.
	 */
	static const FCataclysmAilmentKind* KindNamedInASkillRow(const FString& Written);

	/**
	 * THE AILMENT THAT BELONGS TO A DAMAGE TYPE, or none. THE ONE PLACE THIS IS STATED IN CODE.
	 *
	 * DEMONIC IS BURN AND WAR IS BLEED, which the design document states: "how every War skill applies bleed and
	 * every Demonic skill applies burn", and "burn, which is Demonic's damage over time effect in the same way bleed
	 * is War's". EVERY OTHER TYPE HAS NONE: a labelled judgement by the coordinating session under the owner's
	 * delegation, 2026-10-06. The design names no ailment for them, and a caller is to apply nothing rather than
	 * pick one.
	 */
	static FName AilmentOfDamageType(FName DamageType);

	/**
	 * Where a chance to apply stops being a chance. Mirrors `AILMENT_CHANCE_CAP`
	 * in `sim/cataclysm_sim/affixes.py`.
	 */
	static constexpr float ChanceCap = 100.0f;

	/**
	 * The stat that lengthens a Cripple or a Weaken its holder applies, in the
	 * increases bucket. Issue #1515, the Deeper Hurt node. Read only by `Apply`,
	 * where a character creates one; a spread that copies one keeps the status
	 * row's duration. `UCataclysmPlayerClassStats::StatsWithNoAttribute` lists it.
	 */
	static const TCHAR* CrippleAndWeakenDurationStat;

	/**
	 * What a magnitude stat holds for a character with none of it, in per cent.
	 *
	 * A HUNDRED MEANS UNCHANGED, following `UCataclysmDebuffs::NormalDuration`,
	 * which is the same shape for the nearest existing stat. Issue #1767.
	 */
	static constexpr float NormalMagnitude = 100.0f;

	/**
	 * A total chance, split into the chance that is rolled and the magnitude
	 * the ailment lands at. Mirrors `ailment_application` in
	 * `sim/cataclysm_sim/affixes.py`.
	 *
	 * THE PROJECT OWNER'S RULE OF 2026-08-03, which the design document tabulates
	 * under "Chance to apply caps at 100%": 60% applies on 60% of hits at the
	 * normal magnitude, 250% on every hit at 2.5 times it, and 800% on every hit
	 * at 8 times it.
	 *
	 * A NEGATIVE TOTAL IS NO CHANCE AT ALL, where the model raises an error,
	 * because a running game should not stop over one bad row.
	 */
	static void Application(float TotalChance, float& OutChance,
							float& OutMagnitude,
							float MagnitudePercent = NormalMagnitude);

	/**
	 * What the attacker has a chance to apply with a skill carrying these tags,
	 * keyed by the name each chance travels under. A chance of zero is left out,
	 * so a blow from anything holding no chance carries nothing.
	 *
	 * ASKED FOR RATHER THAN READ, through `StatForSkill`, so a row requiring a
	 * tag or a state counts when it holds. The attribute is the fallback, which
	 * is what an enemy and a character before its first refresh answer.
	 *
	 * @param Target  the enemy the blow strikes, for a row that asks about it (Bad Company and Wear It Down of the Avatar of
	 *                Madness); null counts none of those rows
	 */
	static TMap<FName, float> ChancesFor(const UAbilitySystemComponent* Attacker,
										 const FGameplayTagContainer& SkillTags,
										 float SkillHealthCostPercent = -1.0f,
										 const AActor* Target = nullptr);

	/** One ailment's chance of `ChancesFor`'s: what the attacker's own rows give it with these tags, nought with none. */
	static float OwnChance(const UAbilitySystemComponent* Attacker, const FCataclysmAilmentKind& Kind,
						   const FGameplayTagContainer& SkillTags, float SkillHealthCostPercent = -1.0f,
						   const AActor* Target = nullptr);

	/**
	 * THE CHANCE AND THE STRENGTH OF AN AILMENT A SKILL'S OWN SENTENCE LAYS: the row's chance (100 where it states none)
	 * and the character's own for that ailment are ONE sum, which `Application` turns into a chance and a magnitude. So
	 * 100% and 45% from gear lay it at 1.45 times its strength, and 30% and 45% at a chance of 75%. The project owner,
	 * 2026-12-03: "should be 'has 100% bleed chance'. This way the players own bleed chance counts towards it as well and
	 * it scales appropriately with the magnitude and such"; from play on 2026-12-28.
	 *
	 * A ROW THAT STATES A STRENGTH ADDS IT TO THE SUM RATHER THAN MULTIPLYING IT: twice its strength is 200% on the scale
	 * above, so with 45% from gear it is 2.45. `RowMagnitude` is 1 for a row that states none.
	 */
	static void StatedApplication(float RowChancePercent, float OwnChancePercent, float RowMagnitude, float& OutChance,
								  float& OutMagnitude);

	/**
	 * Lay the ailment a skill's own sentence lays, once, at what `StatedApplication` comes to: ask the applier's own
	 * chance, roll what is below 100, and `Apply` it. THE ONE PLACE EVERY SKILL, TRAP, GADGET, SHOT, WAITING WEAPON AND
	 * ZONE DOES IT; a stated burn takes the same strength in `UCataclysmSkillEffects::ApplyBurn`.
	 *
	 * IT IS THE BLOW'S ONLY APPLICATION OF THAT AILMENT: the blow says which ailments its skill lays
	 * (`FCataclysmHitDelivery::AilmentsItsSkillLays`), and `RollOnLandedBlow` does not roll those again.
	 *
	 * THE CALLER HAS ASKED WHETHER THE BLOW MAY: that it landed, "Non-critical hits cannot inflict ailments", and a
	 * bleed's need of health (`BlowCanCarryABleed`).
	 *
	 * @return whether it was laid
	 */
	static bool LayStated(AActor* By, AActor* Target, const FCataclysmAilmentKind& Kind,
						  const FCataclysmStatedAilment& Stated);

	/** This ailment's bit in `FCataclysmHitDelivery::AilmentsItsSkillLays`. */
	static int32 BitOf(const FCataclysmAilmentKind& Kind);

	/**
	 * Adds to chances that were asked with no enemy in hand what the rows that ask about `Target` give against it: a ground
	 * zone takes its chances when it is laid, before anybody stands in it.
	 */
	static void AddWhatTheTargetGives(const UAbilitySystemComponent* Attacker, const FGameplayTagContainer& SkillTags,
									  const AActor* Target, TMap<FName, float>& Chances);

	/**
	 * What a summoner's minion has a chance to apply with its own blow, keyed as `ChancesFor` keys them, so
	 * `RollChancesOn` takes it unchanged. Issue #3098, Part 6, ruled 2026-12-06: per-ailment stats, asked with the
	 * minion's tags.
	 *
	 * THE SUMMONER'S `minion_<ailment>_chance` STATS, AND NOT ITS OWN CHANCES. The design document: "Everything else is
	 * blocked unless a modifier says "minion"", and its list names "chance to apply an ailment". So a summoner's own
	 * `bleed_chance` never reaches here, and `ACataclysmMinion`'s blow still carries none of it
	 * (`bCarriesNoAilmentChance`). WITHOUT CONDUIT; under Conduit `RollForAFollowersBlow` adds the summoner's own chances
	 * to this map's roll (the project owner's rulings of 2026-12-20). A magnitude is added beside a chance above nought, as `ChancesFor` adds one, from
	 * `minion_cripple_magnitude` or `minion_weaken_magnitude`, `NormalMagnitude` with none.
	 *
	 * ASKED WITH THE MINION'S TYPE TAGS, so a row can scope a chance to `Minion.Melee`, `Minion.Machine` or one family.
	 * Empty for a summoner with no stat line, which every enemy summoner is.
	 */
	static TMap<FName, float> MinionChancesFor(const AActor* Summoner, const FGameplayTagContainer& MinionTags);

	/**
	 * The one roll a follower's landed blow makes, through `RollChancesOn`. Ruled by the coordinating session on
	 * 2026-12-20, under the project owner's rulings that day ("ailment chance counts as on-hit"):
	 * - `MinionChancesOf`'s `minion_<ailment>_chance` stats, asked with `MinionTags`, as before; none when it is null;
	 * - AND, UNDER CONDUIT, the commander's own chances (`ChancesFor`), asked with `MinionTags` and the tags of what
	 *   the blow physically is (`UCataclysmCombatEvents::FollowerBlowTags`), added key by key into the same map, so
	 *   one roll is made. A magnitude's increases are added: two magnitudes A and B make A + B - 100, so two normal
	 *   ones stay normal;
	 * - under Conduit, held to the commander's "Non-critical hits cannot inflict ailments" and its two-rolls drawback,
	 *   since the commander's chances ride on it; and priced as the commander's (`FCataclysmLaidByAMinion::PricedAsTheirs`).
	 * Without Conduit, and with `bOnlyUnderConduit`, nothing is rolled: the Chorus repeat and the explosions roll
	 * only under Conduit, as before they rolled nothing. Hemlock's chance set on the defender is added when
	 * `bAddChancesSetOnTheDefender` and the follower is a minion with damage of its own; `RollOnLandedBlow` adds it for
	 * every other blow. A blow that was evaded, refused, or landed nothing on a living target rolls nothing.
	 *
	 * @return how many ailments were applied
	 */
	static int32 RollForAFollowersBlow(AActor* Follower, AActor* Defender, float Landed, float DealtToHealth,
									   bool bCritical, bool bEvadedOrRefused, const AActor* MinionChancesOf,
									   const FGameplayTagContainer& MinionTags, bool bArea, float LevelFactor,
									   FName SkillRowToCredit, bool bAddChancesSetOnTheDefender,
									   bool bOnlyUnderConduit);

	/**
	 * The minion's stat beside one of the player's: "minion_" and the player's own name, so the two cannot drift
	 * apart. `minion_bleed_chance` beside `bleed_chance`, `minion_cripple_magnitude` beside `cripple_magnitude`.
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute` writes each out, and a test holds them alike.
	 */
	static FString MinionStatFor(const TCHAR* PlayersStat);

	/**
	 * Roll every chance a blow carried, now that it has landed, and apply what
	 * the rolls give.
	 *
	 * THE BLOW MUST HAVE DEALT MORE THAN NOUGHT, its shield's part counted
	 * (`BlowCanCarryAnAilment` with `Landed`), the project owner's ruling of
	 * 2026-11-26 for an ailment that does not come from the skill's own row. A
	 * bleed asks for health reached as well (`BlowCanCarryABleed`). The stun and
	 * the knockdown keep their tenth of maximum health. So an evaded blow and a
	 * blow mitigated to nought apply nothing. Until that ruling every ailment
	 * asked the stun's tenth of maximum health, dealt to health (#917).
	 *
	 * A BLOW THAT KILLED APPLIES NOTHING, as `UCataclysmSkillEffects::ApplyBurn`
	 * already refuses to set a corpse alight.
	 *
	 * STUN IS ONE POOL. A blunt weapon's own 10% is added to the chance to stun
	 * the blow carried, and `UCataclysmDamageCalculation::StunApplication` turns
	 * the total into a chance and a length. The project owner, 2026-08-16.
	 *
	 * WHOEVER THE BLOW IS CREDITED TO APPLIES WHAT LANDS: the effect context's
	 * instigator, whose chances these are. For every blow sent through
	 * `ApplyHit` that is also the actor that struck.
	 *
	 * A NON-CRITICAL HIT OF A HOLDER OF "Non-critical hits cannot inflict ailments" (D2-4) APPLIES NOTHING, and each
	 * chance a holder of "Chance rolls on your hits are made twice and the worse result kept" (D2-5) rolls is drawn
	 * twice. Both are asked of `HitOf`, which the caller passes only when the blow is a hit of that actor's
	 * (`CataclysmChanceRolls`). The new-code drawbacks' slice 5, 2026-12-18.
	 *
	 * @param bIsBlunt  whether the blow came from a blunt weapon
	 * @param HitOf     whose hit the blow is, or null when it is no one's hit as ruled (see `CataclysmChanceRolls`)
	 * @return how many ailments were applied
	 */
	static int32 RollOnLandedBlow(const FGameplayEffectSpec& Spec, AActor* Defender,
								  float DealtToHealth, float Landed, bool bIsBlunt, bool bCritical = false,
								  const AActor* HitOf = nullptr);

	/**
	 * THE CHANCE A SKILL SETS ON AN ENEMY, rolled by every blow that lands on it, whoever strikes. Hemlock's skill
	 * enchantment, DTH-FST-P-3, accepted by the coordinating session 2026-12-19: "Hemlock can be flicked onto an enemy
	 * within 8 meters instead: for 6 seconds every blow that lands on it, from you, your minions or your allies, rolls
	 * 100% Poison chance on it". `UCataclysmSelfBuffSkill::SetOnTheAimedEnemy` sets it and the buff's `EndAbility`
	 * clears it.
	 *
	 * THE STRIKER'S AILMENT, FROM THAT BLOW, as any chance on a blow is (a judgement, 2026-12-19): the chance joins the
	 * blow's own chances before the one roll, so a blow that already carried some of it rolls the sum. A player's or an
	 * ally's blow reads it in `RollOnLandedBlow`; a minion's blow reads it with the minion's own chances
	 * (`ACataclysmMinion`, priced as those are), and `RollOnLandedBlow` leaves it out for a minion's blow so it is not
	 * rolled twice.
	 */
	static constexpr float ChanceSetOnAnEnemyPercent = 100.0f;

	/**
	 * Lay a Bleed and a Poison of `Applier`'s on `Defender` FOR CERTAIN, after a blow of `Applier`'s that landed
	 * `Landed` on it and `DealtToHealth` of that on its health: Relentless's burst, "Enemies hit by the explosion are
	 * bleeding and poisoned" (the Shadow tree's slice S6, 2026-12-20). As if the blow rolled 100% chance for each,
	 * through `RollChancesOn`, so each is the size any of `Applier`'s Bleeds and Poisons is, and their rules hold: the
	 * blow must have landed on a living defender (`BlowCanCarryAnAilment`), a Bleed needs health reached
	 * (`BlowCanCarryABleed`), and under "Non-critical hits cannot inflict ailments" a blow that is never a critical
	 * strike lays neither (`CataclysmChanceRolls::HitMayInflictAilments`, J9).
	 *
	 * @return how many ailments were applied
	 */
	static int32 LayBleedAndPoisonCertainly(AActor* Applier, AActor* Defender, float DealtToHealth, float Landed);

	/** Set `Ailment`'s chance on `Defender` for `By`, replacing what `By` set before. */
	static void SetChanceOn(AActor* Defender, const UObject* By, const FString& Ailment);

	/**
	 * Set `Ailment`'s chance on `Defender` for `By` to AT LEAST `AtLeastPercent`, replacing what `By` set before: the
	 * blow's own chance is raised to the figure and is kept if it is already higher, so the ailment is certain at 100
	 * and its magnitude is not raised by the setting. Blade Echo on an enemy the wearer has marked, "If they are also
	 * Deathmarked it has 100% chance to bleed" (the Shadow tree's slice S5, 2026-12-20). A floor is applied after every
	 * chance `SetChanceOn` adds.
	 */
	static void SetChanceAtLeastOn(AActor* Defender, const UObject* By, const FString& Ailment, float AtLeastPercent);

	/** Clear whatever `By` set. */
	static void ClearChanceSetBy(const UObject* By);

	/** Add to `Chances` every chance set on `Defender` by something still setting it. */
	static void AddChancesSetOn(const AActor* Defender, TMap<FName, float>& Chances);

	/**
	 * Roll a set of chances, as `ChancesFor` returns them, on `Defender`, and apply what the rolls give. The core of
	 * `RollOnLandedBlow`, shared since issue #3098 Part 4 with the two rolls that have no blow's effect to read: a
	 * ground zone's sweep (the chances asked when the zone was left) and the pool action `roll_skill_ailments`.
	 *
	 * IT ASKS NOTHING OF THE BLOW. The caller decides whether one is needed: `RollOnLandedBlow` asks
	 * `BlowCanCarryAnAilment` first. A BLEED still asks `BlowCanCarryABleed` here, with `DealtToHealth`, so a caller
	 * with no blow passes a negative figure and a bleed lands only on a target with no energy shield left.
	 *
	 * @param Chances        each kind's chance under its `DataName`, and a magnitude under `<DataName>.Magnitude`
	 * @param Applier        whose ailments these are
	 * @param DealtToHealth  what reached health, or negative for no blow
	 * @param bIsBlunt       whether a blunt weapon's own stun chance is added
	 * @param Skill          the skill each ailment names, so its ticks name it
	 * @param LaidByAMinion  how a minion's ailment is priced, for a minion's own chances (`MinionChancesFor`), or null
	 *                       for every other roll; see `FCataclysmLaidByAMinion`
	 * @param RolledForAHitOf  the actor whose hit these rolls are for, so a holder of "Chance rolls on your hits are
	 *                       made twice and the worse result kept" draws each twice; null for a roll that is no one's
	 *                       hit (a ground zone's sweep, a minion's or a thrall's blow). The new-code drawbacks' slice 5
	 * @return how many ailments were applied
	 */
	static int32 RollChancesOn(const TMap<FName, float>& Chances, AActor* Applier, AActor* Defender,
							   float DealtToHealth, bool bIsBlunt, bool bCritical, const UGameplayAbility* Skill,
							   const FCataclysmLaidByAMinion* LaidByAMinion = nullptr,
							   const AActor* RolledForAHitOf = nullptr);

	/**
	 * Whether a blow that landed this much on this defender may leave an ailment that is not the skill's own on it:
	 * the defender is still alive, and the blow dealt more than nought.
	 *
	 * `Landed` IS EVERYTHING THE BLOW DEALT AFTER EVERY MITIGATION STEP: what its energy shield, its mana and a
	 * temporary barrier absorbed, and what reached its health (`FCataclysmDamageResult::Landed`). So a blow the shield
	 * absorbed whole may poison, burn or curse, and a blow armour or resistance took to nought applies nothing.
	 *
	 * THE OWNER'S RULING OF 2026-11-26: "I agree, fix it", to dropping the tenth of maximum health that #917
	 * (2026-09-02) asked of these ailments and keeping "the hit landed and dealt more than 0 damage". THE STUN AND THE
	 * KNOCKDOWN KEEP THEIR TENTH (`UCataclysmSkillEffects::StunDamageThresholdPercent`): they are hard stops, and the
	 * design states the tenth for the stun. A BLEED ASKS MORE: see `BlowCanCarryABleed`.
	 *
	 * `RollOnLandedBlow` asks it, and so does every row action that lays an ailment, so they cannot hold different
	 * rules.
	 */
	static bool BlowCanCarryAnAilment(const AActor* Defender, float Landed);

	/**
	 * Whether a blow may leave a BLEED on this defender: it is alive and the blow dealt damage to its HEALTH. The
	 * owner, 2026-11-26: "bleed should be the only ailment that doesn't apply against energy shield", and of a shielded
	 * target "you'd need to hit actual health". So a blow the shield absorbed whole lays no bleed, stated or not.
	 *
	 * `DealtToHealth` BELOW NOUGHT MEANS THE CALLER DOES NOT KNOW IT, and the defender's energy shield answers instead:
	 * a shield absorbs before health, so a blow that reached health left it empty. Every caller that has the blow's
	 * result passes its figure.
	 */
	static bool BlowCanCarryABleed(const AActor* Defender, float DealtToHealth);

	/** Whether this kind is Bleed, the one ailment a shield keeps out. */
	static bool IsBleed(const FCataclysmAilmentKind& Kind);

	/**
	 * The ailments an enchantment row's random damage over time chooses among,
	 * equally likely: Bleed, Poison, Disease, Necrosis and Burn. Issue #1833
	 * group D, ruled 2026-09-30. Void Splinter is left out, because it takes a
	 * share of current health rather than dealing damage over time.
	 */
	static TArray<const FCataclysmAilmentKind*> RandomDamageOverTimePool();

	/**
	 * Apply one ailment from `RandomDamageOverTimePool` at its normal
	 * magnitude. The console variable `Cataclysm.RandomDotPick` pins which,
	 * by its place in the pool, for tests; below nought, each is equally
	 * likely.
	 *
	 * @return the ailment applied, or null when none was
	 */
	static const FCataclysmAilmentKind* ApplyRandomDamageOverTime(AActor* Instigator,
																  AActor* Target, bool bBleedMayBeChosen = true);

	/**
	 * The debuffs an enchantment row's random debuff chooses among, equally
	 * likely: Madness, Cripple, Weaken, Shred and Stun. Issue #1833 group E part
	 * 1, ruled 2026-10-01, reading the judgement of 2026-09-11 ("Every buff and
	 * debuff in `game/Data/StatusEffects.csv` that the game can apply") as the
	 * Debuff rows a character can apply to an enemy with a duration of their own.
	 * `docs/DECISIONS.md` lists the rows left out and why.
	 */
	static TArray<const FCataclysmAilmentKind*> RandomDebuffPool();

	/**
	 * Apply one debuff from `RandomDebuffPool` at its normal magnitude: Stun
	 * through `UCataclysmSkillEffects::ApplyStun` for its row's seconds, so its
	 * immunity window, a boss's immunity and its own rule of a tenth apply, and
	 * the others through `Apply`. The console variable
	 * `Cataclysm.RandomDebuffPick` pins which, by its place in the pool, for
	 * tests; below nought, each is equally likely.
	 *
	 * @param DealtToHealth  what the blow took from the target's health, which
	 *                       the stun's own rule reads
	 * @return the debuff applied, or null when none was
	 * @param bWithoutABlow  true for a debuff no blow carries, such as one a row lays on its own wearer on a
	 *                       timer. Ruled 2026-10-06: the stun is then a designed one, which skips its threshold
	 *                       of damage and keeps its immunity window.
	 */
	static const FCataclysmAilmentKind* ApplyRandomDebuff(AActor* Instigator,
														  AActor* Target,
														  float DealtToHealth,
														  bool bWithoutABlow = false);

	/** The ailment whose tag this is, or null. For naming what a damage over time just applied was. */
	static const FCataclysmAilmentKind* KindWithTag(const FGameplayTag& Tag);

	/**
	 * Apply one ailment at a magnitude, as its row of
	 * `game/Data/StatusEffects.csv` says. Stun applies nothing here, because
	 * `RollOnLandedBlow`'s pool applies it.
	 *
	 * @param Magnitude  one for a chance up to 100%, and the chance divided by
	 *                   100 past it
	 * @param Skill      the skill whose blow rolled it, if a skill's blow
	 *                   did. Carried on the effect context, so that the
	 *                   notice of each tick names it. Issue #41, slice 4
	 * @param DamageType the type a damage-over-time ailment's ticks are met by,
	 *                   or NAME_None for the instigator's. A dungeon floor rule
	 *                   passes its row's, because its instigator is the floor's
	 *                   shared hazard source. The other shapes do not read it.
	 *                   Issue #1924
	 * @param Seconds    the duration in place of the row's, or 0 for the
	 *                   row's: for Cripple, Weaken, Madness and Shred. The
	 *                   magnitude still scales or extends it as it scales the
	 *                   row's, and the applier's increases to Cripple's and
	 *                   Weaken's duration still apply. Issue #1833 group E part
	 *                   1, "a 2-4 second slow", for Cripple; Plague Pit's "for
	 *                   the time it had left" for the other three (2026-12-03).
	 *                   The damage over time shapes do not read it
	 * @param SkillTagsWithNoSkill  the tags of the skill a damage-over-time ailment's ticks are ticks of, when no
	 *                   skill object is handed in: a ground zone's own ailment, which carries its zone's skill's tags
	 *                   and no skill name (ruled 2026-11-01, J2). Handed to
	 *                   `UCataclysmSkillEffects::ApplyDamageOverTime`, which keeps them as identity only. Issue #2683.
	 *                   The other shapes do not read it
	 * @param SkillRowWithNoSkill  the row of that skill, captured while it was there, for the same ailments: handed to
	 *                   `ApplyDamageOverTime` and to `ApplyShareOfHealthOverTime`, which credit each tick to it, and
	 *                   the first scales the ticks by its level. Issue #2764, slice 2a
	 * @param LaidByAMinion  for an ailment a minion's own chance lays, how it is priced, and null for every other: the
	 *                   two damage over time shapes then ignore `SkillRowWithNoSkill` for the minion's own row. See
	 *                   `FCataclysmLaidByAMinion`. Issue #3098, Part 6
	 * @return whether anything was applied
	 */
	static bool Apply(AActor* Instigator, AActor* Target,
					  const FCataclysmAilmentKind& Kind, float Magnitude,
					  const UGameplayAbility* Skill = nullptr,
					  FName DamageType = NAME_None, float Seconds = 0.0f,
					  const FGameplayTagContainer* SkillTagsWithNoSkill = nullptr,
					  FName SkillRowWithNoSkill = NAME_None,
					  const FCataclysmLaidByAMinion* LaidByAMinion = nullptr);

	/**
	 * Lay Cripple's slow on `Target` AT A STATED STRENGTH, in per cent (30 is 30% slower), for `Seconds`. Ruled
	 * 2026-10-21 (traps layer 3, M3), for "Traps apply a 20%-35% slow to triggered enemies for 2-4 seconds": a strength
	 * BELOW Cripple's own 30, which `Apply` cannot lay, since its magnitude only raises the strength. Capped at Cripple's
	 * row's cap; the seconds are lengthened by the instigator's Cripple duration rows, as a stated Cripple's are, and
	 * `ApplyTagForDuration` does the rest, as for every Cripple. Nothing for a strength or seconds of nought.
	 *
	 * @return whether anything was applied
	 */
	static bool ApplySlowOfStrength(AActor* Instigator, AActor* Target, float StrengthPercent, float Seconds);
};
