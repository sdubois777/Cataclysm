// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmNamedTag.h"
// For asking the defender for a stat instead of reading its attribute. #1022.
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
// For UCataclysmDebuffs::BleedTag, which `TagsOfTick` adds for a tick marked as a bleed.
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
// For the share of its summoner's armour and resistances a minion takes: who
// the minion is, whose it is, and whether that character still lives.
#include "AbilitySystem/CataclysmMinion.h"
// For a commanded defender's damage taken from its commander, Called to Heel. The Death trees' slice C6d1.
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Player/CataclysmGameMode.h"
// For the name of a damage type's resistance stat, which `TypedResistanceOf`
// asks the defender for beside the attribute. Ruled 2026-10-18.
#include "Items/CataclysmItem.h"
// For the multiplier a hold puts on everything one character takes, at step 6. Ruled 2026-10-19.
#include "AbilitySystem/CataclysmDamageTakenMultiplier.h"
// For the evasion, critical strike and block rolls, drawn below 100. Issue #2201.
#include "AbilitySystem/CataclysmPercentDraw.h"
#include "AbilitySystemComponent.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"

// The two stats saying what share of a hit a character takes. Issue #1026.
// `UCataclysmPlayerClassStats` names both, in two maps, so a literal here and a
// literal there could drift apart with nothing to notice.
const TCHAR* UCataclysmDamageCalculation::DamageTakenStat =
	TEXT("damage_taken");
const TCHAR* UCataclysmDamageCalculation::DamageOverTimeTakenStat =
	TEXT("damage_over_time_taken");
const TCHAR* UCataclysmDamageCalculation::MinionDamageTakenReductionStat =
	TEXT("minion_damage_taken_reduction");
const TCHAR* UCataclysmDamageCalculation::MinionAllResistancesStat =
	TEXT("minion_all_resistances");
const TCHAR* UCataclysmDamageCalculation::BlockDamageReductionStat =
	TEXT("block_damage_reduction");
const TCHAR* UCataclysmDamageCalculation::BlockNegationChanceStat =
	TEXT("block_negation_chance");
const TCHAR* UCataclysmDamageCalculation::EveryBlockNegatesStat = TEXT("every_block_negates");
const TCHAR* UCataclysmDamageCalculation::BlockChanceFloorStat = TEXT("block_chance_floor");
const TCHAR* UCataclysmDamageCalculation::SpellAbsorbChanceStat = TEXT("spell_absorb_chance");
const TCHAR* UCataclysmDamageCalculation::MinionDefencesPercentOfYoursStat =
	TEXT("minion_defences_percent_of_yours");
const TCHAR* UCataclysmDamageCalculation::MeleeReflectChanceStat = TEXT("melee_reflect_chance");

/** Pin the two rolls a defender makes against an incoming spell or melee hit, for tests. Ruled 2026-10-06. */
static TAutoConsoleVariable<float> CVarSpellAbsorbRoll(
	TEXT("Cataclysm.SpellAbsorbRoll"), -1.0f,
	TEXT("Pins the 0-100 roll a defender makes against its chance to absorb a spell. Negative rolls for real."),
	ECVF_Default);
static TAutoConsoleVariable<float> CVarMeleeReflectRoll(
	TEXT("Cataclysm.MeleeReflectRoll"), -1.0f,
	TEXT("Pins the 0-100 roll a defender makes against its chance to reflect a melee hit. Negative rolls for real."),
	ECVF_Default);

/**
 * Pins the roll a block makes against its chance to negate the whole hit, 0 to
 * 100, for tests. Negative, the default, rolls for real. Issue #1833 group E
 * part 2.
 */
static TAutoConsoleVariable<float> CVarBlockNegationRoll(
	TEXT("Cataclysm.BlockNegationRoll"), -1.0f,
	TEXT("Pins the 0-100 roll a block makes against its chance to negate all of a hit. "
		 "Negative rolls for real."),
	ECVF_Default);

const TCHAR* UCataclysmDamageCalculation::NonCriticalDamageStat =
	TEXT("non_critical_damage");
const TCHAR* UCataclysmDamageCalculation::CriticalStrikesDealNoExtraDamageStat =
	TEXT("critical_strikes_deal_no_extra_damage");
const TCHAR* UCataclysmDamageCalculation::ProjectileLaterHitDamageStat =
	TEXT("projectile_later_hit_damage");
const TCHAR* UCataclysmDamageCalculation::ZoneFirstSweepDamageStat =
	TEXT("zone_first_sweep_damage");
const TCHAR* UCataclysmDamageCalculation::PersistentAreaDurationStat = TEXT("persistent_area_duration");
const TCHAR* UCataclysmDamageCalculation::ZoneDamagePerEnemyInsideStat = TEXT("zone_damage_per_enemy_inside");
const TCHAR* UCataclysmDamageCalculation::ZoneSlowPercentStat = TEXT("zone_slow_percent");
const TCHAR* UCataclysmDamageCalculation::OnlyOnePersistentAreaStat = TEXT("only_one_persistent_area");
const TCHAR* UCataclysmDamageCalculation::ZoneStaggersOnEntryStat = TEXT("zone_staggers_on_entry");
const TCHAR* UCataclysmDamageCalculation::ZoneAppliesOwnAilmentStat = TEXT("zone_applies_own_ailment");
const TCHAR* UCataclysmDamageCalculation::ZoneAtStartAndEndSecondsStat = TEXT("zone_at_start_and_end_seconds");
const TCHAR* UCataclysmDamageCalculation::ZoneAtImpactSecondsStat = TEXT("zone_at_impact_seconds");
const TCHAR* UCataclysmDamageCalculation::GroundStarFissuresStat = TEXT("ground_star_fissures");
const TCHAR* UCataclysmDamageCalculation::GroundStarLengthMetresStat = TEXT("ground_star_length_metres");
const TCHAR* UCataclysmDamageCalculation::ZoneDamagesItsOwnerStat = TEXT("zone_damages_its_owner");
const TCHAR* UCataclysmDamageCalculation::ZoneAppliesEffectsToOwnerStat = TEXT("zone_applies_effects_to_owner");
const TCHAR* UCataclysmDamageCalculation::ZoneFollowsOwnerPercentStat = TEXT("zone_follows_owner_percent");
const TCHAR* UCataclysmDamageCalculation::MinionsLeaveChaosPoolsStat = TEXT("minions_leave_chaos_pools");
// Two about damage over time on the character who carries them. Ruled 2026-10-06. See the header.
const TCHAR* UCataclysmDamageCalculation::AilmentImmunityStat = TEXT("ailment_immunity");
// And one about every blow the energy shield takes. Ruled 2026-10-07. See the header.
const TCHAR* UCataclysmDamageCalculation::EnergyShieldDamageTakenStat =
	TEXT("energy_shield_damage_taken");
const TCHAR* UCataclysmDamageCalculation::DamageOverTimeTakenFromManaFirstStat =
	TEXT("damage_over_time_taken_from_mana_first");
const TCHAR* UCataclysmDamageCalculation::DebuffDamageSuppressedStat =
	TEXT("debuff_damage_suppressed");
const TCHAR* UCataclysmDamageCalculation::BleedDrainsEnergyShieldStat =
	TEXT("bleed_drains_energy_shield");
const TCHAR* UCataclysmDamageCalculation::ShieldAbsorbsWhatBypassesItStat =
	TEXT("shield_absorbs_what_bypasses_it");
const TCHAR* UCataclysmDamageCalculation::ArmorPenetrationSuppressedStat =
	TEXT("armor_penetration_suppressed");
const TCHAR* UCataclysmDamageCalculation::ArmorOverwhelmHalvedStat =
	TEXT("armor_overwhelm_halved");
const TCHAR* UCataclysmDamageCalculation::CriticalArmorPenetrationStat =
	TEXT("critical_armor_penetration");
const TCHAR* UCataclysmDamageCalculation::CriticalPenetrationStat = TEXT("critical_penetration");
const TCHAR* UCataclysmDamageCalculation::MeleeEvasionSuppressedStat =
	TEXT("melee_evasion_suppressed");
const TCHAR* UCataclysmDamageCalculation::HitEvasionSuppressedStat = TEXT("hit_evasion_suppressed");
const TCHAR* UCataclysmDamageCalculation::EvasionAgainstAreaPercentStat =
	TEXT("evasion_against_area_percent");

namespace
{
	/**
	 * One of the defender's own stats, asked for rather than read.
	 *
	 * WHY ASKING IS NOT THE SAME AS READING. Issue #1022. A modifier that
	 * carries a condition or a scale is never folded into a gameplay attribute:
	 * `UCataclysmPlayerClassStats::ApplyTo` evaluates the pipeline with a default
	 * `FCataclysmStatConditions`, in which every reading is unknown, so a
	 * conditional row answers false and a scaling row answers nothing. That is
	 * deliberate -- a bonus whose size depends on where health is must not be
	 * written onto an attribute where it would be stale the moment the next blow
	 * landed -- but it means a plain attribute read throws such a row away, and
	 * nothing reports it. The arithmetic runs and the number is simply the
	 * unmodified one.
	 *
	 * TWO MASOCHIST NODES ARE WHY THIS EXISTS. Battle-Scarred grants "+2%
	 * increased Armor per point for each unique debuff on you" and Endurance in
	 * Suffering grants damage reduction the same way. Every conditioned or
	 * scaled row authored before them sat on a stat that was already asked for.
	 *
	 * THE ATTRIBUTE IS THE FALLBACK AND NOT THE ANSWER. `StatForSkill` returns
	 * the fallback when no stat line was recorded for this character at all,
	 * which is ordinary rather than a fault: every enemy is in that case, because
	 * `ACataclysmEnemyCharacter` writes its armour straight onto the attribute.
	 * A player with a stat line re-evaluates the same base and the same modifier
	 * list the attribute was built from, so the two agree except on the rows this
	 * exists to rescue.
	 *
	 * NO SKILL TAGS, BECAUSE THIS IS THE DEFENDER'S STAT. `RequiredTags` scopes a
	 * modifier to the skill in the CHARACTER'S OWN hand, and the character here
	 * is being hit rather than swinging. An empty container is the honest reading
	 * and it is what the character sheet passes for the same stat.
	 *
	 * EXCEPT THE TAGS OF WHAT IS ARRIVING, FOR A DAMAGE OVER TIME TICK. Ruled
	 * 2026-10-06. `Tags` is empty for every step about a hit. The steps about a
	 * tick pass what `TagsOfTick` below gives: the ailment's own tag and the
	 * damage over time parent. They are the tick's tags and not a skill's, so
	 * "Bleed effects applied to you deal 30%-50% increased damage" is a row
	 * requiring the bleed tag. A row with no required tags applies whatever is
	 * passed, so every row that existed before reads as it did.
	 *
	 * A BLOW, FOR A STEP WHOSE MODIFIERS MAY ASK ABOUT THE HIT. Issue #666, then
	 * #947. Pass `BlowOf(Hit)` wherever a row conditioned on the arriving hit
	 * ought to reach the stat -- "you take 20% less damage from spells", "your
	 * armor is doubled against melee attacks". Pass nothing where such a row
	 * would be meaningless, or where none is authored, and say which at that
	 * call site.
	 *
	 * THIS NAMES NO CALLERS AND COUNTS NONE, DELIBERATELY. It twice listed which
	 * steps passed a blow and which passed nothing, and a later commit falsified
	 * the list both times -- the second time four minutes after the correction,
	 * written by the same author who had just made it. A reader who trusts a
	 * stale list concludes the mechanism is narrower than it is, which is the
	 * harm worth avoiding; the list is the part that goes stale, so there is no
	 * list. Each call site carries its own reason instead, where adding a caller
	 * cannot make somebody else's sentence false.
	 */
	float DefenderStat(const UAbilitySystemComponent* Defender,
					   const TCHAR* Stat, float FromAttribute,
					   const FCataclysmBlowContext& Blow = FCataclysmBlowContext(),
					   const FGameplayTagContainer& Tags = FGameplayTagContainer())
	{
		const UCataclysmAbilitySystemComponent* Asking =
			Cast<const UCataclysmAbilitySystemComponent>(Defender);
		return Asking
			? Asking->StatForSkill(FName(Stat), Tags,
								   FromAttribute,
								   /*SkillHealthCostPercent=*/-1.0f, Blow)
			: FromAttribute;
	}

	/**
	 * The facts about a hit that a damage taken modifier may ask about.
	 * Issue #666.
	 *
	 * ONLY A HIT HAS THEM. A damage over time tick is not a hit -- the reason it
	 * can neither be evaded nor critically strike -- so it answers no to every
	 * one, and "you take 20% less damage from spells" does not shrink a burn a
	 * spell left behind. The project owner's words: "used only for hits from
	 * that source".
	 */
	FCataclysmBlowContext BlowOf(const FCataclysmIncomingHit& Hit)
	{
		return UCataclysmDamageCalculation::BlowContextFor(Hit);
	}

	/**
	 * The tags a defender's stat about a damage over time tick is asked with.
	 * Ruled 2026-10-06.
	 *
	 * THE AILMENT'S OWN TAGS, which the hit carries, AND THE PARENT EVERY DAMAGE
	 * OVER TIME HAS, so a row requiring `Keyword.DoT` reaches a tick with no
	 * ailment: a ground zone's, a dungeon hazard's.
	 *
	 * AND THE BLEED TAG WHERE THE HIT IS MARKED A BLEED, so the boolean and the
	 * tags cannot disagree for a hit somebody built with the boolean alone.
	 *
	 * ONLY FOR A TICK. A hit is asked with no tags, as before.
	 */
	FGameplayTagContainer TagsOfTick(const FCataclysmIncomingHit& Hit)
	{
		FGameplayTagContainer Tags = Hit.DamageOverTimeTags;
		const FGameplayTag Parent = UCataclysmDamageCalculation::DamageOverTimeTag();
		if (Parent.IsValid())
		{
			Tags.AddTag(Parent);
		}
		const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
		if (Hit.bIsBleed && Bleed.IsValid())
		{
			Tags.AddTag(Bleed);
		}
		return Tags;
	}

	/**
	 * How much of a hit of this type the defender resists.
	 *
	 * IT ASKS THE DEFENDER WHICH KIND OF RESISTANCE IT HAS, because the two sides
	 * of a fight hold different attribute sets and never both. The project owner
	 * ruled it on 2026-08-12:
	 *
	 *     an ENEMY holds UCataclysmAllResistanceAttributeSet: one figure, met by
	 *     a hit of any type including an untyped one
	 *
	 *     a PLAYER holds UCataclysmResistanceAttributeSet: eight figures, and the
	 *     hit's own damage type selects which one applies
	 *
	 * The two are added rather than one winning, so a character that somehow held
	 * both would get a defined answer instead of an accidental one. Nothing holds
	 * both today.
	 *
	 * AN UNTYPED HIT STILL MEETS THE GENERIC FIGURE. That is what the generic
	 * figure is for. Player damage carries no type -- the enemy resists everything
	 * equally, so a type would be choosing between copies of one number -- and
	 * before issue #486 an untyped hit found no slot to read, so every resistance
	 * on either side did nothing at all.
	 */
	float ResistanceFor(const UAbilitySystemComponent* Defender,
						FName DamageType, int32 DifficultyTier)
	{
		if (!Defender)
		{
			return 0.0f;
		}

		float Total = 0.0f;
		if (const UCataclysmAllResistanceAttributeSet* Generic =
				Defender->GetSet<UCataclysmAllResistanceAttributeSet>())
		{
			Total += Generic->GetAllResistance();
		}

		// THE PAIRING OF A DAMAGE TYPE WITH ITS RESISTANCE SLOT MOVED ONTO THE
		// CLASS ON 2026-09-01, because the Wand's Shred writes the same slot this
		// reads. It was a lambda table here, and a second copy of it beside the
		// debuff is how the two would have come to disagree.
		//
		// A damage type nobody has heard of adds nothing, and the generic figure
		// still applies, because it applies to everything by definition.
		//
		// READ THROUGH `TypedResistanceOf` SINCE 2026-10-12, which is where a
		// resistance a worn row is holding at nought reads as nought.
		Total += UCataclysmDamageCalculation::TypedResistanceOf(Defender, DamageType);

		// AND THE DIFFICULTY TIER TAKES ITS SHARE, FOR A PLAYER ONLY. Issue
		// #1229. Subtracted here rather than clamped, because
		// `EffectiveResistance` below is what bounds the result and a
		// penalised character IS meant to be able to go negative: at
		// difficulty tier 8 one wearing no resistance at all sits at -75 and
		// takes 75% more of every damage type. That is what makes the penalty
		// a difficulty lever rather than a tax.
		Total -= UCataclysmDamageCalculation::ResistancePenaltyFor(
			Defender, DifficultyTier);

		return Total;
	}

	/**
	 * Whose defences a minion takes a share of, and how large a share. Ruled
	 * 2026-10-08 under the owner's delegation: "Summoned minions inherit
	 * 10%-25% of your armor and resistances".
	 *
	 * NOTHING FOR ANY DEFENDER BUT A MINION WITH A LIVING SUMMONER WHOSE ROWS
	 * ANSWER ABOVE NOUGHT. `Summoner` is null and `Percent` nought for every
	 * other, and both steps below then read exactly what they read before.
	 *
	 * ASKED OF THE SUMMONER, WITH THE MINION'S OWN TYPE TAGS, so a row scoped
	 * to one kind of minion reaches that kind. Every minion: a machine holds
	 * type tags as a creature does and is not told apart here.
	 *
	 * ASKED AT EACH BLOW. Nothing is written onto the minion, so a summoner
	 * that changes its gear changes what its minions take from the next blow.
	 *
	 * HELD TO 0 TO 100. A share of the summoner's defences is at most the whole
	 * of them; a judgement of the writing session, since no row asks for more.
	 */
	struct FInheritedDefences
	{
		const UAbilitySystemComponent* Summoner = nullptr;
		float Percent = 0.0f;
	};

	FInheritedDefences InheritedDefencesOf(const UAbilitySystemComponent* Defender)
	{
		FInheritedDefences Inherited;
		const ACataclysmMinion* Minion =
			Defender ? Cast<const ACataclysmMinion>(Defender->GetAvatarActor()) : nullptr;
		const AActor* Whose = Minion ? Minion->Summoner.Get() : nullptr;
		if (!IsValid(Whose) || UCataclysmSkillEffects::IsDead(Whose))
		{
			return Inherited;
		}

		const UCataclysmAbilitySystemComponent* Theirs =
			Cast<const UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Whose));
		if (!Theirs)
		{
			return Inherited;
		}

		const float Percent = Theirs->StatForSkill(
			FName(UCataclysmDamageCalculation::MinionDefencesPercentOfYoursStat),
			Minion->TypeTags, 0.0f);
		if (Percent > 0.0f)
		{
			Inherited.Summoner = Theirs;
			Inherited.Percent = FMath::Min(Percent, 100.0f);
		}
		return Inherited;
	}

	/**
	 * WHOSE EVASION MEETS A BLOW ON `Defender`: its own, or, for a gadget of a player who holds Mechanical Familiar, that
	 * PLAYER'S. Line 3 of the Saboteur's changes, approved by the owner on 2026-12-21: "Your gadgets evade hits with your own
	 * evasion chance."
	 *
	 * THE PLAYER'S WHOLE EVASION STEP AND NOT ONE NUMBER, so a gadget evades what the player would evade of that same blow:
	 * the rows about the blow ("Cannot evade melee attacks"), the rows about the player ("while you are moving"), the share
	 * of it that area damage meets, the overwhelm and the cap of 60. A minion has no combat attribute set, so a gadget has
	 * no evasion of its own that this could replace, and without the row it evades nothing, as before.
	 */
	const UAbilitySystemComponent* EvaderOf(const UAbilitySystemComponent* Defender)
	{
		const ACataclysmMinion* Gadget =
			Defender ? Cast<const ACataclysmMinion>(Defender->GetAvatarActor()) : nullptr;
		const UCataclysmAbilitySystemComponent* Players = Gadget ? Gadget->PlayerItEvadesAs() : nullptr;
		return Players ? Players : Defender;
	}

	/**
	 * What a commanded defender takes of a blow, from its commander's `minion_damage_taken`: Called to Heel, "Your
	 * permanent minions take 3% reduced damage per point while they are within 8 metres of you" (built for Grave Pact in
	 * the Death trees' slice C6d1, 2026-11-25, which has no such row since 2026-12-21). One plus its increases, times its
	 * more rows, with the follower's own tags, as every minion stat is read; 1 for anything nobody commands.
	 */
	float MinionDamageTakenFactor(const UAbilitySystemComponent* Defender)
	{
		const AActor* Body = Defender ? Defender->GetAvatarActor() : nullptr;
		const AActor* Commander = Body ? UCataclysmCommand::CommanderOf(Body) : nullptr;
		if (!IsValid(Commander))
		{
			return 1.0f;
		}
		const ACataclysmMinion* Minion = Cast<const ACataclysmMinion>(Body);
		// AS THE FOLLOWER ASKING, since the Death line's finishing slice B (2026-11-26), so Called to Heel's "while they are
		// within 8 metres of you" is judged for the follower taking the blow.
		// AND THE MINION DAMAGE TAKEN REDUCTION AFFIX, a factor of its own, summed and capped (2026-12-19).
		return FMath::Max(0.0f, UCataclysmCommand::SummonerMultiplierFor(
			Commander, TEXT("minion_damage_taken"), Minion ? Minion->TypeTags : UCataclysmCommand::ThrallMinionTags(),
			/*AskingMinion=*/Body))
			* (1.0f - UCataclysmDamageCalculation::MinionDamageTakenReductionPercent(Body) / 100.0f);
	}

	/**
	 * The armour a minion takes from its summoner for this blow: the summoner's
	 * armour AS THIS FORMULA WOULD READ IT FOR THE SUMMONER AS DEFENDER OF THE
	 * BLOW, times the share. So a row of the summoner's about the blow arriving,
	 * "your armor is doubled against melee attacks", is judged against the blow
	 * the minion is taking. Nought when nothing is inherited or the summoner
	 * holds no combat set.
	 *
	 * BEFORE WHAT THE ATTACKER IGNORES AND WHAT HAS BEEN REMOVED. Those are
	 * applied by the armour step to the minion's figure, as to any defender's;
	 * armour removed from the SUMMONER is not read, because it is not part of
	 * how the formula reads the stat.
	 */
	float InheritedArmour(const FInheritedDefences& Inherited, const FCataclysmIncomingHit& Hit)
	{
		const UCataclysmCombatAttributeSet* Theirs = Inherited.Summoner
			? Inherited.Summoner->GetSet<UCataclysmCombatAttributeSet>()
			: nullptr;
		if (!Theirs)
		{
			return 0.0f;
		}
		return FMath::Max(0.0f, DefenderStat(Inherited.Summoner, TEXT("armor"),
											 Theirs->GetArmor(), BlowOf(Hit)))
			* Inherited.Percent / 100.0f;
	}

	/**
	 * The resistance to this damage type a minion takes from its summoner: the
	 * summoner's resistance to it AFTER THE SUMMONER'S OWN CAP, times the share.
	 * A summoner at 90 under a cap of 70 hands over a share of 70.
	 *
	 * BEFORE PENETRATION. The attacker's penetration is applied by the
	 * resistance step to the minion's figure, as to any defender's.
	 *
	 * NEVER BELOW NOUGHT, a judgement of the writing session: the sentence gives
	 * minions a share of a defence, and a summoner whose resistance a difficulty
	 * tier or a row has taken under nought hands over nothing rather than a
	 * weakness.
	 */
	float InheritedResistance(const FInheritedDefences& Inherited, FName DamageType,
							  int32 DifficultyTier)
	{
		if (!Inherited.Summoner)
		{
			return 0.0f;
		}
		const float Capped = FMath::Min(
			ResistanceFor(Inherited.Summoner, DamageType, DifficultyTier),
			UCataclysmDamageCalculation::ResistanceCapOf(Inherited.Summoner));
		return FMath::Max(0.0f, Capped) * Inherited.Percent / 100.0f;
	}
}

float UCataclysmDamageCalculation::MinionDamageTakenReductionPercent(const AActor* Body)
{
	const AActor* Commander = Body ? UCataclysmCommand::CommanderOf(Body) : nullptr;
	const UCataclysmAbilitySystemComponent* Theirs = IsValid(Commander)
		? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Commander))
		: nullptr;
	if (!Theirs)
	{
		return 0.0f;
	}
	// THE MINION'S OWN TAGS, as every minion stat is asked, so a row could scope it to one family; none does today.
	const ACataclysmMinion* Minion = Cast<const ACataclysmMinion>(Body);
	const float Summed = Theirs->StatForSkill(FName(MinionDamageTakenReductionStat),
											  Minion ? Minion->TypeTags : UCataclysmCommand::ThrallMinionTags(), 0.0f);
	return FMath::Clamp(Summed, 0.0f, MinionDamageTakenReductionCap);
}

float UCataclysmDamageCalculation::MinionAllResistancesFromCommander(const AActor* Body)
{
	const AActor* Commander = Body ? UCataclysmCommand::CommanderOf(Body) : nullptr;
	const UCataclysmAbilitySystemComponent* Theirs = IsValid(Commander)
		? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Commander))
		: nullptr;
	if (!Theirs)
	{
		return 0.0f;
	}
	// WITH THE MINION'S OWN TAGS, or a thrall's, as `MinionDamageTakenReductionPercent` asks. NEVER BELOW NOUGHT: the
	// row only adds, and a negative sum would be a weakness no row grants.
	const ACataclysmMinion* Minion = Cast<const ACataclysmMinion>(Body);
	return FMath::Max(0.0f, Theirs->StatForSkill(FName(MinionAllResistancesStat),
												 Minion ? Minion->TypeTags : UCataclysmCommand::ThrallMinionTags(),
												 0.0f));
}

float UCataclysmDamageCalculation::BlockShareOf(const UAbilitySystemComponent* Defender,
												const FCataclysmBlowContext& Blow)
{
	// ASKED THROUGH THE PIPELINE ON ITS ENGINE-SUPPLIED BASE, so a worn row adds
	// its points and a creature, which carries no stat line, reads the base.
	return FMath::Clamp(DefenderStat(Defender, BlockDamageReductionStat,
									 BlockDamageReduction, Blow),
						0.0f, MaxBlockDamageReduction);
}

FCataclysmBlowContext UCataclysmDamageCalculation::BlowContextFor(
	const FCataclysmIncomingHit& Hit)
{
	FCataclysmBlowContext Blow;
	if (Hit.bIsDamageOverTime)
	{
		return Blow;
	}
	Blow.bIsMelee = Hit.bIsMelee;
	Blow.bIsRanged = Hit.bIsRanged;
	Blow.bIsSpell = Hit.bIsSpell;
	Blow.bOpponentIsBoss = Hit.bFromBoss;
	Blow.OpponentRarityStep = Hit.AttackerRarityStep;
	Blow.OpponentHealthPercent = Hit.AttackerHealthPercent;
	Blow.bOpponentIsStaggered = Hit.bFromStaggered;
	Blow.bOpponentIsCrowdControlled = Hit.bFromCrowdControlled;
	Blow.bOpponentIsMad = Hit.bFromMad;
	Blow.SecondsSinceOpponentStruckByAnEnemy = Hit.SecondsSinceAttackerStruckByAnEnemy;

	// AND HOW FAR APART THE TWO STOOD. A tick returned above with everything at
	// its default, so it keeps -1 here and every predicate reading a distance
	// refuses it. That is a judgement rather than a limitation -- the creature
	// that applied the effect usually still has a position, and
	// `UCataclysmCombatEvents` reports one for ticks -- and `docs/DECISIONS.md`
	// carries it with what it costs the player.
	Blow.OpponentDistanceMetres = Hit.OpponentDistanceMetres;

	// AND WHICH DEBUFFS WHOEVER THREW IT IS CARRYING. Issue #1515. Copied across
	// like every fact above, and a tick returned before reaching this line keeps
	// an empty container, which is what `OpponentCarriesWeaken` refuses on.
	Blow.OpponentDebuffs = Hit.AttackerDebuffs;

	// AND HOW LONG AGO THE CHARACTER TAKING IT FIRST STRUCK WHOEVER THREW IT.
	// Ruled 2026-10-12. Copied across like every fact above. A tick returned
	// before reaching this line keeps -1, which
	// `OpponentFirstStruckByYouSecondsAgo` refuses whatever its value.
	Blow.SecondsSinceYouFirstStruckOpponent = Hit.SecondsSinceDefenderFirstStruckAttacker;
	return Blow;
}

const TCHAR* UCataclysmDamageCalculation::ElementTagPrefix = TEXT("Element.");
const TCHAR* UCataclysmDamageCalculation::AreaDamageTagName = TEXT("Type.AOE");
const TCHAR* UCataclysmDamageCalculation::DamageOverTimeTagName = TEXT("Keyword.DoT");
const TCHAR* UCataclysmDamageCalculation::MeleeTagName = TEXT("Type.Melee");
const TCHAR* UCataclysmDamageCalculation::RangedTagName = TEXT("Type.Ranged");
const TCHAR* UCataclysmDamageCalculation::ProjectileTagName =
	TEXT("Type.Projectile");
const TCHAR* UCataclysmDamageCalculation::NoCriticalStrikeTagName =
	TEXT("Keyword.NoCrit");
const TCHAR* UCataclysmDamageCalculation::NoPenetrationTagName =
	TEXT("Keyword.NoPenetration");
const TCHAR* UCataclysmDamageCalculation::NoWeaponSubTypeTagName =
	TEXT("Keyword.NoWeaponSubType");
const TCHAR* UCataclysmDamageCalculation::NoLeechTagName =
	TEXT("Keyword.NoLeech");
const TCHAR* UCataclysmDamageCalculation::NoRetaliationTagName =
	TEXT("Keyword.NoRetaliation");
const TCHAR* UCataclysmDamageCalculation::SkillCritChanceDataTagName =
	TEXT("Data.SkillCritChance");
const TCHAR* UCataclysmDamageCalculation::ElementIsForColourOnlyTagName =
	TEXT("Data.ElementIsForColourOnly");

// THE TWELVE TAGS BELOW ARE REQUESTED BY NAME RATHER THAN DECLARED NATIVELY, for
// the same reason UCataclysmSkillEffects::BurnTag is: a native declaration would
// create the tag whether or not the vocabulary still lists it, which hides
// exactly the disagreement worth catching. `CataclysmDamageTypeTests.cpp` checks
// each of these is valid, because an invalid one would silently stop a property
// travelling and every test that did not look would still pass. Each is searched
// for once and then kept (`FCataclysmNamedTag`).

FGameplayTag UCataclysmDamageCalculation::AreaDamageTag()
{
	static const FCataclysmNamedTag Named(AreaDamageTagName);
	return Named.Get();
}

FGameplayTag UCataclysmDamageCalculation::DamageOverTimeTag()
{
	static const FCataclysmNamedTag Named(DamageOverTimeTagName);
	return Named.Get();
}

FGameplayTag UCataclysmDamageCalculation::MeleeTag()
{
	static const FCataclysmNamedTag Named(MeleeTagName);
	return Named.Get();
}

FGameplayTag UCataclysmDamageCalculation::RangedTag()
{
	static const FCataclysmNamedTag Named(RangedTagName);
	return Named.Get();
}

FGameplayTag UCataclysmDamageCalculation::ProjectileTag()
{
	static const FCataclysmNamedTag Named(ProjectileTagName);
	return Named.Get();
}

FGameplayTag UCataclysmDamageCalculation::NoCriticalStrikeTag()
{
	static const FCataclysmNamedTag Named(NoCriticalStrikeTagName);
	return Named.Get();
}

FGameplayTag UCataclysmDamageCalculation::NoPenetrationTag()
{
	static const FCataclysmNamedTag Named(NoPenetrationTagName);
	return Named.Get();
}

FGameplayTag UCataclysmDamageCalculation::NoWeaponSubTypeTag()
{
	static const FCataclysmNamedTag Named(NoWeaponSubTypeTagName);
	return Named.Get();
}

FGameplayTag UCataclysmDamageCalculation::NoLeechTag()
{
	static const FCataclysmNamedTag Named(NoLeechTagName);
	return Named.Get();
}

FGameplayTag UCataclysmDamageCalculation::NoRetaliationTag()
{
	static const FCataclysmNamedTag Named(NoRetaliationTagName);
	return Named.Get();
}

FGameplayTag UCataclysmDamageCalculation::ElementIsForColourOnlyTag()
{
	static const FCataclysmNamedTag Named(ElementIsForColourOnlyTagName);
	return Named.Get();
}

FGameplayTag UCataclysmDamageCalculation::SkillCritChanceDataTag()
{
	static const FCataclysmNamedTag Named(SkillCritChanceDataTagName);
	return Named.Get();
}

FGameplayAttribute UCataclysmDamageCalculation::ResistanceAttributeFor(
	FName DamageType)
{
	if (DamageType.IsNone())
	{
		// An untyped hit has no slot to read, which is what the mitigation order
		// above already means by falling back to the generic figure alone.
		return FGameplayAttribute();
	}

	// BUILT ONCE ON FIRST USE RATHER THAN AS A FILE-SCOPE STATIC, for the reason
	// UCataclysmPlayerClassStats::StatToAttribute gives: an FGameplayAttribute
	// wraps an FProperty found by reflection, and that data is not ready during
	// static initialisation.
	static const TMap<FName, FGameplayAttribute> Slots = []
	{
		using Resist = UCataclysmResistanceAttributeSet;
		return TMap<FName, FGameplayAttribute>{
			{TEXT("War"),        Resist::GetWarResistanceAttribute()},
			{TEXT("Demonic"),    Resist::GetDemonicResistanceAttribute()},
			{TEXT("Death"),      Resist::GetDeathResistanceAttribute()},
			{TEXT("Pestilence"), Resist::GetPestilenceResistanceAttribute()},
			{TEXT("Famine"),     Resist::GetFamineResistanceAttribute()},
			{TEXT("Celestial"),  Resist::GetCelestialResistanceAttribute()},
			{TEXT("Chaos"),      Resist::GetChaosResistanceAttribute()},
			{TEXT("Void"),       Resist::GetVoidResistanceAttribute()},
		};
	}();

	const FGameplayAttribute* Found = Slots.Find(DamageType);
	return Found ? *Found : FGameplayAttribute();
}

float UCataclysmDamageCalculation::TypedResistanceOf(
	const UAbilitySystemComponent* Defender, FName DamageType)
{
	const FGameplayAttribute Typed = ResistanceAttributeFor(DamageType);
	if (!Defender || !Typed.IsValid() || !Defender->HasAttributeSetForAttribute(Typed))
	{
		return 0.0f;
	}

	// THE ATTRIBUTE, PLUS ONLY WHAT THE STAT REFRESH COULD NOT FOLD INTO IT.
	// Ruled 2026-10-18, for Brute's Heart's six-piece "increases your armor and
	// resistances by 50%" below half health. The refresh works the attribute out
	// with every condition refused, so a row under a condition or a scale is not
	// in it; `AttributeWithWhatWasNotFolded` adds the difference that row makes
	// now and nothing else. A character whose rows are all unconditioned and
	// unscaled gets a difference of exactly nothing, so every figure read before
	// this is read unchanged, and a character with no line for the stat, every
	// enemy among them, gets the attribute itself.
	//
	// THE ATTRIBUTE STAYS THE STARTING POINT, so a Shred or a debuff written onto
	// it is kept. NOT THE ARMOUR STEP'S `DefenderStat`, which asks `StatForSkill`
	// with the attribute only as the fallback: for a character with a line it
	// answers the line's own figure and drops the Shred.
	const UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<const UCataclysmAbilitySystemComponent>(Defender);
	const float Attribute = Defender->GetNumericAttribute(Typed);
	const float Held = Cataclysm
		? Cataclysm->AttributeWithWhatWasNotFolded(
			  UCataclysmItemModifiers::ResistanceStatFor(DamageType), Attribute)
		: Attribute;

	// A RESISTANCE A WORN ROW IS HOLDING AT NOUGHT READS AS NOUGHT WHEN IT IS
	// ABOVE NOUGHT, AND AS ITSELF WHEN IT IS NOT. Ruled 2026-10-12, for "Every 5
	// seconds, one of your resistances is reduced to 0 until this triggers
	// again": a resistance above nought is held at nought, and a negative one is
	// left as it is.
	//
	// THE ATTRIBUTE'S CURRENT VALUE IS WHAT IS HELD DOWN, so a Shred already on
	// the character is part of the figure compared with nought, and nothing that
	// raises the attribute while the hold lasts raises what a blow meets.
	//
	// AND SINCE 2026-10-18 IT IS THE SUM THAT IS COMPARED WITH NOUGHT, the
	// attribute and a conditioned or scaled row's difference together: a sum
	// above nought is held at nought, however much the row adds, and a sum under
	// nought is left as it is, so a negative attribute a smaller row lifts reads
	// as the two together. Ruled by the coordinating session when brief 49 was
	// read.
	if (Cataclysm && Cataclysm->ResistanceHeldAtNought() == DamageType)
	{
		return FMath::Min(Held, 0.0f);
	}
	return Held;
}

FGameplayTag UCataclysmDamageCalculation::ElementTagFor(FName DamageType)
{
	if (DamageType.IsNone())
	{
		return FGameplayTag();
	}

	// Requested by name rather than declared natively, for the same reason
	// UCataclysmSkillEffects::BurnTag is: a native declaration would create the
	// tag whether or not the vocabulary still lists it, which hides exactly the
	// disagreement worth catching.
	return UGameplayTagsManager::Get().RequestGameplayTag(
		FName(*FString::Printf(TEXT("%s%s"), ElementTagPrefix, *DamageType.ToString())),
		/*ErrorIfNotFound=*/false);
}

FName UCataclysmDamageCalculation::DamageTypeFromTags(const FGameplayTagContainer& Tags)
{
	for (const FGameplayTag& Tag : Tags)
	{
		const FString Name = Tag.ToString();
		if (Name.StartsWith(ElementTagPrefix))
		{
			// The leaf, so `Element.Demonic` gives `Demonic`, which is what the
			// resistance lookup above is keyed by.
			return FName(*Name.RightChop(FCString::Strlen(ElementTagPrefix)));
		}
	}
	return NAME_None;
}

float UCataclysmDamageCalculation::ArmorReduction(float Armor, int32 Tier)
{
	if (Armor <= 0.0f)
	{
		return 0.0f;
	}
	const float K = ArmorConstantPerTier * static_cast<float>(FMath::Max(1, Tier));
	return FMath::Min(ArmorReductionCap, 100.0f * Armor / (Armor + K));
}

float UCataclysmDamageCalculation::EffectiveResistance(float Resistance,
													   float Penetration)
{
	return EffectiveResistanceUnderCap(Resistance, Penetration, ResistanceCap);
}

const TCHAR* UCataclysmDamageCalculation::ResistanceCapStat = TEXT("resistance_cap");

float UCataclysmDamageCalculation::ResistanceCapOf(const UAbilitySystemComponent* Defender)
{
	const UCataclysmAbilitySystemComponent* Asking =
		Cast<const UCataclysmAbilitySystemComponent>(Defender);
	const float Cap = Asking
		? Asking->StatAppliedTo(FName(ResistanceCapStat), FGameplayTagContainer(),
								ResistanceCap)
		: ResistanceCap;
	return FMath::Clamp(Cap, 0.0f, ResistanceCapCeiling);
}

float UCataclysmDamageCalculation::EvasionChanceMet(float EvasionHeld, float Overwhelm)
{
	return FMath::Min(UCataclysmCombatAttributeSet::EvasionCap, FMath::Max(0.0f, EvasionHeld - Overwhelm));
}

float UCataclysmDamageCalculation::EffectiveResistanceUnderCap(float Resistance,
															   float Penetration,
															   float Cap)
{
	// Penetration stops at zero. Anything past the target's own resistance is
	// wasted rather than pushing the figure negative, or over-stacking becomes a
	// damage multiplier against the targets that resist least. A resistance that
	// is ALREADY negative is left where it is: that state is inflicted
	// deliberately by enchantments and penetration must not manufacture it.
	// Issue #482, and `effective_resistance` in `sim/cataclysm_sim/damage.py`
	// carries the same rule.
	const float ReachableByPenetration = FMath::Min(Resistance, 0.0f);
	const float Penetrated =
		FMath::Max(Resistance - Penetration, ReachableByPenetration);
	return FMath::Clamp(Penetrated, ResistanceFloor, Cap);
}

float UCataclysmDamageCalculation::ResistancePenaltyAt(int32 DifficultyTier)
{
	// FLOORED AT ZERO RATHER THAN ALLOWED TO GO NEGATIVE. A tier below the
	// first penalised one takes nothing off; it does not hand resistance out.
	const int32 Penalised = DifficultyTier - FirstPenalisedDifficultyTier + 1;
	return FMath::Max(0, Penalised) * ResistancePenaltyPerTier;
}

float UCataclysmDamageCalculation::ResistancePenaltyFor(
	const UAbilitySystemComponent* Defender, int32 DifficultyTier)
{
	if (!Defender)
	{
		return 0.0f;
	}

	// THE AVATAR AND NOT THE OWNER. A player's ability system is owned by the
	// player state, which is not in the world and is not the character. The
	// same distinction is why retaliation and the hit effect both reach for
	// the avatar; issues #562 and #565.
	if (!Cast<const ACataclysmPlayerCharacter>(Defender->GetAvatarActor()))
	{
		// EVERY ENEMY IN THE GAME TAKES THIS BRANCH, which is the ordinary
		// case rather than a fault.
		return 0.0f;
	}

	return ResistancePenaltyAt(DifficultyTier);
}

float UCataclysmDamageCalculation::ResistancePenaltyFor(
	const UAbilitySystemComponent* Defender)
{
	// ASKS THE WORLD, AND ONLY THE CONSOLE COMMAND NEEDS THAT.
	// `Cataclysm.ShowResistances` is printing what the player has right now
	// and has no hit to read a tier off. Every hit uses the form above,
	// because `Resolve` already knows which tier it is resolving at.
	const AActor* Avatar = Defender ? Defender->GetAvatarActor() : nullptr;
	return ResistancePenaltyFor(
		Defender, ACataclysmGameMode::DifficultyTierIn(Avatar));
}

float UCataclysmDamageCalculation::EffectiveDamageReduction(float Reduction)
{
	return FMath::Clamp(Reduction, 0.0f, DamageReductionCap);
}

float UCataclysmDamageCalculation::CombinedMoreDamageReduction(
	const TArray<float>& Factors)
{
	float Remaining = 1.0f;
	for (const float Factor : Factors)
	{
		Remaining *=
			1.0f - FMath::Clamp(Factor, 0.0f, MoreDamageReductionCap) / 100.0f;
	}

	// BOUNDED AT THE END AS WELL AS PER SOURCE, AND THAT IS NOT BELT AND BRACES.
	// "Multiplicative stacking cannot reach 100%" is true of exact arithmetic and
	// FALSE of the arithmetic this actually runs in. A float carries about seven
	// decimal digits, so forty sources of 50% leave 9.1e-13 of the damage, and
	// `100 * (1 - 9.1e-13)` rounds to exactly 100.0f. That is immunity, reached
	// by the layer the design says cannot reach it.
	//
	// FOUND BY THE TEST BELOW RATHER THAN BY READING. The Python model computes
	// the same expression in double precision, where it comes out at
	// 99.99999999999991 and stays under, so the two languages disagreed and only
	// the engine was wrong. The model is bounded the same way now, so the two
	// agree by construction rather than by both being far from the edge.
	return FMath::Min(100.0f * (1.0f - Remaining), MoreDamageReductionCap);
}

void UCataclysmDamageCalculation::StunApplication(float TotalChance,
												  float& OutChance,
												  float& OutSeconds)
{
	const float Chance = FMath::Max(0.0f, TotalChance);
	OutChance = FMath::Min(StunChanceCap, Chance);

	// EVERYTHING PAST CERTAINTY BECOMES DURATION rather than being wasted, which
	// is what stops a stun build hitting a ceiling and every point past it being
	// dead. The multiplier is never below one, so chance under 100% shortens
	// nothing.
	const float Multiplier = FMath::Max(1.0f, Chance / StunChanceCap);
	OutSeconds = FMath::Min(LongestStunSeconds,
							IncidentalStunSeconds * Multiplier);
}

FCataclysmDamageResult UCataclysmDamageCalculation::Resolve(
	const FCataclysmIncomingHit& Hit,
	const UAbilitySystemComponent* Defender,
	int32 Tier,
	float EvasionRoll,
	float BlockRoll,
	float CritRoll)
{
	FCataclysmDamageResult Result;
	if (!Defender || Hit.Damage <= 0.0f)
	{
		return Result;
	}

	const UCataclysmVitalAttributeSet* Vitals =
		Defender->GetSet<UCataclysmVitalAttributeSet>();
	const UCataclysmCombatAttributeSet* Combat =
		Defender->GetSet<UCataclysmCombatAttributeSet>();

	if (!Vitals)
	{
		// Nothing to damage. Better to do nothing than to guess.
		return Result;
	}

	// 1. Evasion. Direct attacks only; area damage lands regardless, and so does
	// every tick of damage over time.
	//
	// A TICK IS NOT A DIRECT ATTACK, AND USED TO BE ROLLED AGAINST LIKE ONE.
	// Issue #1584. The design's damage table gives evasion to "Direct attacks
	// only", and its paragraph on critical strikes cites Last Epoch that a
	// damage over time effect is not a hit and so cannot be dodged. Until this,
	// an Imp's 25% evasion stopped about a quarter of the bleed, burn, poison,
	// disease and necrosis ticks on it, and a player's evasion did the same to
	// an enemy's.
	//
	// AND A BLOW MAY REFUSE TO BE DODGED. The Perfect Aim enemy modifier
	// reads "Attacks cannot be dodged", and evasion is rolled here on the
	// target, so the only place an attacker can refuse it is on the blow.
	//
	// AND A BLOW THE DEFENDER CANNOT MITIGATE SKIPS THIS STEP AND FIVE MORE BELOW. Ruled
	// 2026-10-12, for "Retaliation damage cannot be reduced or mitigated by the
	// attacker". See `FCataclysmIncomingHit::bCannotBeMitigated`, which lists the
	// six and what is not among them. Each of the six reads the flag where it
	// stands; no roll is made for a step that is skipped.
	//
	// AND AREA DAMAGE IS EVADED BY A DEFENDER WHOSE ROW SAYS SO, at the row's share of the chance a direct attack meets:
	// Ever Moving, "While you are moving, your Evasion chance also applies to area damage, at half its value" (the Death
	// line's finishing slice E, 2026-11-26). Its row is `evasion_against_area_percent` 50 under `while_moving`, asked of
	// the defender with the blow as evasion is, so the condition is the row's. Asked only for an area hit the step would
	// otherwise refuse, so no roll is drawn for one without the row, and every other blow is as it was.
	//
	// AND BOTH FIGURES ARE THE PLAYER'S FOR A GADGET OF A PLAYER WHO HOLDS MECHANICAL FAMILIAR (2026-12-21). See `EvaderOf`.
	const UAbilitySystemComponent* const Evader = EvaderOf(Defender);
	const UCataclysmCombatAttributeSet* const EvadersCombat =
		Evader == Defender ? Combat : Evader->GetSet<UCataclysmCombatAttributeSet>();
	const float AreaShare =
		Hit.bIsArea && !Hit.bIsDamageOverTime && !Hit.bCannotBeEvaded && !Hit.bCannotBeMitigated && EvadersCombat
		? FMath::Clamp(DefenderStat(Evader, EvasionAgainstAreaPercentStat, 0.0f, BlowOf(Hit)), 0.0f, 100.0f)
		: 0.0f;
	if ((!Hit.bIsArea || AreaShare > 0.0f) && !Hit.bIsDamageOverTime && !Hit.bCannotBeEvaded && !Hit.bCannotBeMitigated
		&& EvadersCombat)
	{
		const float Roll = EvasionRoll >= 0.0f ? EvasionRoll
											   : CataclysmPercentDraw::Draw();
		// ASKED FOR, WITH THE BLOW, for the reason the armour step above gives.
		// Issue #947. Evasion was the last defensive stat still read straight
		// off the attribute, so a modifier carrying a condition was dropped in
		// silence -- both one about the character, "While moving, your evasion
		// chance is increased by 10%-20%", and one about the hit, "Cannot evade
		// melee attacks".
		//
		// THE ROLL IS STILL THE CALLER'S. Only the number it is compared against
		// changes, so every test that pins a roll is unaffected.
		//
		// LESS THE OVERWHELM, held at nought. Issue #2824, slice b, ruling Q7.
		// AND THEN AT MOST 60, the hard cap the project owner ruled on 2026-12-16; see `EvasionChanceMet`. Until then
		// nothing capped this figure, so gear could take a character past 90.
		// AN AREA HIT MEETS THE ROW'S SHARE OF THE WHOLE CHANCE, after the overwhelm and the cap: half of what a direct
		// attack meets, so never above 30.
		const float AreaFraction = Hit.bIsArea ? AreaShare / 100.0f : 1.0f;
		if (Roll < AreaFraction * EvasionChanceMet(DefenderStat(Evader, TEXT("evasion"), EvadersCombat->GetEvasion(), BlowOf(Hit)),
												   Hit.OverwhelmPoints))
		{
			Result.bEvaded = true;
			return Result;
		}
	}

	float Damage = Hit.Damage;

	// THE PART OF IT THAT NEITHER OF THE TWO STEPS BELOW CHANGES, set aside until after them: what Shield Bash adds after a
	// block. A figure of its own, added after the critical and the non-critical step and before every defence (ruled
	// 2026-12-23). Nought for every other hit.
	const float NoCriticalChanges = Damage * FMath::Clamp(Hit.ShareNoCriticalChanges, 0.0f, 1.0f);
	Damage -= NoCriticalChanges;

	// THE CRITICAL STRIKE, WHICH IS NOT ONE OF THE DESIGN'S EIGHT STEPS. Those
	// eight are what the defender does to a hit. A critical strike belongs to
	// whoever is swinging, and it multiplies the whole finished hit before any
	// mitigation touches it. That is what the model does:
	// `average_damage_per_hit` in `sim/cataclysm_sim/enemy_stats.py` scales the
	// per-hit damage, and `sim/cataclysm_sim/reference_build.py` hands the scaled
	// figure to the mitigation code as the raw hit.
	//
	// IT IS ROLLED HERE AND AVERAGED THERE, and that difference is deliberate.
	// The model has no use for a single hit, so it multiplies every hit by
	// (1 - chance + chance x multiplier), the long-run average. A game cannot do
	// that: a hit that is 15.8% larger than usual is not a critical strike and
	// cannot be drawn as one. Over many hits the two agree, which is what keeps
	// the model's damage targets true of the game.
	//
	// AFTER EVASION AND NOT BEFORE IT. Every step below is a multiplication or a
	// minimum against what is left, so where the multiplier sits among them does
	// not change the number by a fraction. It sits after the evasion step's early
	// return so that a hit which never landed is never reported as a critical
	// strike, which would put an exclamation mark on the word "Evaded".
	// A HIT MADE CRITICAL WHERE IT WAS PRICED IS REPORTED CRITICAL AND NOT MULTIPLIED AGAIN: Master's Edge on a raised
	// minion's blow, ruled by the coordinating session 2026-12-20. Here, after evasion, so an evaded one is not.
	if (Hit.bPricedCritical)
	{
		Result.bWasCritical = true;
	}
	else if ((Hit.CritChance > 0.0f || Hit.bCertainCritical) && Hit.CritMultiplier > 0.0f)
	{
		const float Roll = CritRoll >= 0.0f ? CritRoll
											: CataclysmPercentDraw::Draw();
		if (Hit.bCertainCritical || Roll < Hit.CritChance)
		{
			Result.bWasCritical = true;
			Damage *= Hit.CritMultiplier / 100.0f;
		}
	}

	// AND A HIT WHOSE ROLL FAILED KEEPS ONLY ITS NON-CRITICAL SHARE. Issue #1686:
	// "Non-critical strikes deal 20%-35% less damage". Path of Exile's "Non-
	// Critical Strike" is a hit whose roll failed, judged per hit, and this is
	// the first place a roll exists. The share is 100 for every hit whose
	// attacker never asked for it, so a creature, a minion, retaliation and a
	// tick are untouched.
	if (!Result.bWasCritical)
	{
		Damage *= FMath::Max(0.0f, Hit.NonCriticalDamagePercent) / 100.0f;
	}

	Damage += NoCriticalChanges;

	// AND THE HIT AS IT WAS STRUCK, KEPT BEFORE ANY DEFENCE MEETS IT, for the Army of One (2026-12-21).
	Result.Struck = Damage;

	// A TICK OF CONVERTED DAMAGE MEETS NONE OF STEPS 2 TO 6, NOR THE SLASHING BONUS AT STEP 9. Ruled by the
	// coordinating session 2026-11-01, and by the project owner the same day: "No: stored total is fixed". The blow
	// met every defence below before The Breaking Point converted it, so meeting them again would mitigate it twice;
	// and no "debuffs on you" or "damage over time taken" row changes it, Vessel Unbroken's suppression included. It
	// still meets the temporary absorb, the mana a row puts first and the energy shield (6b to 8), which decide who
	// pays and not how much. One flag, read at each step it skips. See `FCataclysmIncomingHit::bIsConvertedDamage`.
	const bool bMeetsDefences = !Hit.bIsConvertedDamage;

	// 2. Block. Applies to area damage too, and removes half rather than all.
	// Not to a blow the defender cannot mitigate, which is never blocked.
	//
	// AND ONLY TO A HIT: never a damage-over-time tick and never an aura's pulse. The owner, 2026-12-21: "block
	// chance has no cap. And doesn't stop dots", read under the owner's ruling of 2026-12-16 that whatever answers
	// being struck answers hits only. Until then a tick reached this step and could be blocked. So a block event, and
	// every on-block row it feeds, comes from a hit alone.
	if (Combat && !Hit.bCannotBeMitigated && bMeetsDefences && !Hit.bIsDamageOverTime && !Hit.bIsAnAurasPulse)
	{
		const float Roll = BlockRoll >= 0.0f ? BlockRoll
											 : CataclysmPercentDraw::Draw();
		// ASKED FOR, WITH THE BLOW, the same as evasion above and armour below.
		// Issue #947. One authored enchantment needs it -- "You cannot evade or
		// block melee attacks" -- and that row needs BOTH this and the evasion
		// step, which is why the two are separate commits for one sentence.
		//
		// THE SHARE A BLOCK REMOVES IS A DEFENDER STAT since issue #1833 group E
		// part 2, ruled 2026-10-02: "You block for 65%-75% of damage instead of
		// the normal 50%". `BlockShareOf` reads it on its base of
		// `BlockDamageReduction` and caps it at `MaxBlockDamageReduction`.
		//
		// AND A BLOCK MAY REMOVE ALL OF IT, on a second roll: "Blocking an attack
		// has a 20%-40% chance to fully negate all damage". Inside the block, so
		// it covers exactly what a block covers, which is a hit and never a tick:
		// the owner answered the held question on 2026-12-21 (see the step's head).
		//
		// LESS THE OVERWHELM, held at nought. Issue #2824, slice b, ruling Q7.
		//
		// AND NO LOWER THAN EYE OF THE STORM'S FLOOR (the War trees' engine slice E3, 2026-11-27): the floor, or what the
		// chance was before anything reduced it -- the larger of the asked chance and the attribute -- whichever is less.
		const float AskedBlockChance =
			DefenderStat(Defender, TEXT("block_chance"), Combat->GetBlockChance(), BlowOf(Hit));
		float BlockChance = FMath::Max(0.0f, AskedBlockChance - Hit.OverwhelmPoints);
		const float BlockFloor = DefenderStat(Defender, BlockChanceFloorStat, 0.0f, BlowOf(Hit));
		if (BlockFloor > 0.0f)
		{
			BlockChance = FMath::Max(
				BlockChance, FMath::Min(BlockFloor, FMath::Max(AskedBlockChance, Combat->GetBlockChance())));
		}
		if (Roll < BlockChance)
		{
			Result.bBlocked = true;
			const float Pinned = CVarBlockNegationRoll.GetValueOnAnyThread();
			const float NegationRoll =
				Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f);
			const float NegationChance =
				DefenderStat(Defender, BlockNegationChanceStat, 0.0f, BlowOf(Hit));
			// A CHANCE OF 100 ALWAYS NEGATES, compared as at most rather than
			// rolled, because `FRandRange` can return 100 itself. Issue #2201: the
			// block roll above and the other percentage rolls still compare
			// strictly and wait on that issue's shared fix.
			// SINCE #2201 evasion, the critical strike roll and the block roll
			// above are drawn by `CataclysmPercentDraw::Draw`, which is below 100,
			// so they still compare strictly and a chance of 100 succeeds on every
			// roll; this roll keeps `FRandRange` and its guard.
			// AND WHAT IT REMOVED, which the block event carries. Issue #1833
			// group E part 3.
			const float BeforeBlock = Damage;
			// AND EVERY BLOCK FOR A DEFENDER HOLDING THE UNBREAKABLE WALL'S FLAG, whatever was rolled. The owner's ruling
			// of 2026-11-25. Recorded apart, so Iron Will does not charge for a block the flag negated.
			Result.bNegatedByEveryBlock =
				DefenderStat(Defender, EveryBlockNegatesStat, 0.0f, BlowOf(Hit)) > 0.0f;
			Result.bNegated = Result.bNegatedByEveryBlock
				|| NegationChance >= 100.0f || NegationRoll < NegationChance;
			Damage *= Result.bNegated
				? 0.0f
				: 1.0f - BlockShareOf(Defender, BlowOf(Hit)) / 100.0f;
			Result.DamageBlocked = BeforeBlock - Damage;
		}
	}

	// WHAT A MINION TAKES OF ITS SUMMONER'S ARMOUR AND RESISTANCES, asked once
	// for both steps below. Ruled 2026-10-08. Nothing for every defender that is
	// not a minion whose summoner wears the row.
	const FInheritedDefences Inherited = InheritedDefencesOf(Defender);
	const float ArmourFromSummoner = InheritedArmour(Inherited, Hit);

	// 3. Armor, after whatever share of it the attacker ignores.
	//
	// AND FOR A MINION WITH ARMOUR FROM ITS SUMMONER, since 2026-10-08. A minion
	// holds no combat set, so until then it never entered this step and took
	// every blow with no armour at all.
	//
	// NOT FOR A BLOW THE DEFENDER CANNOT MITIGATE: neither its own armour nor
	// what it takes from its summoner is applied, and nothing is recorded as
	// removed by armour.
	if (!Hit.bCannotBeMitigated && bMeetsDefences && (Combat || ArmourFromSummoner > 0.0f))
	{
		// THE ATTACKER'S OWN STAT PLUS WHAT THE WEAPON IGNORES, clamped once at the
		// end. Mirrors `Attacker.total_armor_ignored` in
		// `sim/cataclysm_sim/damage.py`: gear and sub-type add, and the sum is what
		// the armour step sees. Issue #639 gave the sub-type half somewhere to
		// arrive from; issue #520 gave the gear half an attribute to come from.
		const float FromWeapon = Hit.bIsPiercing ? PiercingArmorIgnored : 0.0f;

		// UNLESS THIS CHARACTER BOUGHT THE KEYSTONE THAT FORBIDS IT. Issue
		// #1515. `Ravager_keystone_spine_001` Ironhide: "Your Armor cannot be
		// ignored: armor penetration and piercing weapons remove none of it."
		//
		// READ ON THE DEFENDER, which is the opposite of the stat it cancels.
		// Penetration belongs to whoever is swinging; this belongs to whoever is
		// being hit, and the node protects the armour of the character that
		// bought it.
		//
		// HERE, AFTER BOTH HALVES ARE SUMMED, so one read covers both things the
		// row names. The stat and the piercing weapon reach this sum by
		// different routes -- one is an attribute on the attacker, the other is
		// the weapon's sub-type read off the effect causer -- and a flag placed
		// on either alone would leave half the sentence false.
		//
		// ZERO FOR EVERY CHARACTER THAT HAS NOT BOUGHT IT, so the clamp below is
		// unchanged for all of them.
		// THE DEFENDER'S OWN, AND NOT ITS SUMMONER'S: a minion takes a share of
		// armour and resistances, which is what the sentence names, and not the
		// keystone.
		const bool bArmorCannotBeIgnored =
			DefenderStat(Defender, ArmorPenetrationSuppressedStat,
						 Combat ? Combat->GetArmorPenetrationSuppressed() : 0.0f, BlowOf(Hit))
				> 0.0f;

		const float Ignored = bArmorCannotBeIgnored
			? 0.0f
			: FMath::Clamp(Hit.ArmorPenetration + FromWeapon
							   // AND A CRITICAL STRIKE'S OWN SHARE, known only now. Issue
							   // #1833, ruled 2026-09-30. Inside the same clamp and
							   // after the same suppression, so Ironhide still wins.
							   + (Result.bWasCritical ? Hit.CriticalArmorPenetration : 0.0f),
						   0.0f, 100.0f);
		// THE BLOW IS PASSED NOW, WHICH IS THE WHOLE OF THIS CHANGE. Issue #947.
		// `DefenderStat` already asked for this stat through the pipeline, so a
		// modifier conditioned on the DEFENDER's own state -- the Masochist's
		// Battle-Scarred, scaled per debuff carried -- already reached it. What
		// it passed was an empty blow, so a modifier conditioned on the INCOMING
		// HIT was judged against a record in which nothing is true, and refused
		// every time.
		//
		// TWO AUTHORED ENCHANTMENTS NEED IT, and both are about the hit rather
		// than the character: "Armor is halved against ranged attacks" and "Your
		// armor is doubled against melee attacks".
		//
		// THE DAMAGE TAKEN STEP ALREADY DOES THIS, at step 8 below, and
		// `DefenderStat`'s own header said why only that one did: "A BLOW, FOR
		// THE ONE STEP THAT ASKS ABOUT THE HIT... Every other step passes
		// nothing." That sentence is now out of date by one step, and its
		// comment is corrected in this change rather than left to mislead.
		// AND RENDING BLOWS' SHARE, WHILE IT RUNS. Issue #1515. Read here rather
		// than written onto the attribute, so nothing has to be put back when it
		// ends. Both it and the ignored share multiply, so their order does not
		// matter.
		const UCataclysmAbilitySystemComponent* Rended =
			Cast<UCataclysmAbilitySystemComponent>(Defender);
		const float Removed = Rended ? Rended->ArmourRemovedPercentNow() : 0.0f;

		// THE DEFENDER'S OWN ARMOUR, AND WHAT A MINION TAKES FROM ITS SUMMONER
		// ADDED TO IT. A minion has none of its own today, so its armour is the
		// inherited figure. What the attacker ignores and what has been removed
		// from this defender apply to the sum, as to any defender's armour.
		const float OwnArmor = Combat
			? DefenderStat(Defender, TEXT("armor"), Combat->GetArmor(), BlowOf(Hit))
			: 0.0f;
		// AND WHAT A SELF BUFF OF AN ALLY'S LAID ON THIS DEFENDER AT ITS CAST: War Shout's share of "your armor by 15%"
		// (the War weapon skills' slice WS4b, issue #2972, P7), a placed stack because a minion has no stat line to lay an
		// increase on. A multiplier on the armour the defender has, its summoner's share included, before what is ignored
		// and removed; nought for every other defender. A judgement: it multiplies the finished armour, where the caster's
		// own grant joins the increases on its armour line, because a minion's armour has no increases to join.
		const float IncreasedByAnAlly = UCataclysmAbilitySystemComponent::PlacedArmourIncreasedPercentOn(Defender);
		const float Armor =
			(OwnArmor + ArmourFromSummoner)
			* (1.0f + IncreasedByAnAlly / 100.0f)
			* (1.0f - Ignored / 100.0f)
			* (1.0f - Removed / 100.0f);
		const float BeforeArmour = Damage;
		// HALF THE OVERWHELM FOR A DEFENDER HOLDING IRONHIDE'S SECOND ROW. The Ravager tree rework, ruled by the
		// project owner on 2026-11-24: Ironhide is an exception to "Overwhelm strips every kind of mitigation", and
		// only halves what it takes from armour. Read here and at no other step, so the resistance, block and evasion
		// steps above and below still meet the whole of it. The defender's own, as the penetration flag above is.
		const bool bOverwhelmHalvedOnArmour =
			DefenderStat(Defender, ArmorOverwhelmHalvedStat, 0.0f, BlowOf(Hit)) > 0.0f;
		const float OverwhelmOnArmour =
			bOverwhelmHalvedOnArmour ? Hit.OverwhelmPoints * 0.5f : Hit.OverwhelmPoints;
		// LESS THE OVERWHELM, in points off the reduction percentage, held at nought. Issue #2824, slice b, ruling Q7.
		Damage *= 1.0f - FMath::Max(0.0f, ArmorReduction(Armor, Tier) - OverwhelmOnArmour) / 100.0f;
		Result.RemovedByArmour = BeforeArmour - Damage;
	}

	// 4. Resistance, penetrated first and capped second.
	//
	// UNDER THE DEFENDER'S OWN CAP, which is 70 unless a row moves it. Issue
	// #1833.
	//
	// AND WHAT A MINION TAKES FROM ITS SUMMONER ADDED BEFORE BOTH, since
	// 2026-10-08: the summoner's resistance to this type after the summoner's own
	// cap, times the share. The attacker's penetration and the minion's own cap
	// then apply to it as to any defender's resistance.
	//
	// THE FIGURE THE BLOW MEETS IS ONE NUMBER HERE: the defender's own
	// resistance less the difficulty tier's penalty, what a minion takes from
	// its summoner, the attacker's penetration, the floor and the cap are all
	// inside `ResistanceMet`.
	//
	// A BLOW THE DEFENDER CANNOT MITIGATE MEETS IT ONLY WHEN IT IS BELOW NOUGHT.
	// Ruled 2026-10-12: the flag must never lower a payment. A resistance above
	// nought would lower the blow and is skipped. One below nought, the tier's
	// penalty included, raises the blow and is applied as to any blow. So the
	// smaller of the figure and nought is what a flagged blow meets.
	const float ResistanceMet = EffectiveResistanceUnderCap(
		ResistanceFor(Defender, Hit.DamageType, Tier)
			+ InheritedResistance(Inherited, Hit.DamageType, Tier)
			// AND THE COMMANDER'S MINION ALL RESISTANCES AFFIX, beside the inherited share and under the same cap (minion
			// gear step 2, 2026-12-19).
			+ MinionAllResistancesFromCommander(Defender ? Defender->GetAvatarActor() : nullptr),
		// AND THE OVERWHELM BESIDE THE PENETRATION, before the cap, which is where the design's damage order puts it "at
		// the same point and for the same reason". Issue #2824, slice b.
		Hit.ResistancePenetration + Hit.OverwhelmPoints
			// AND A CRITICAL STRIKE'S OWN, Glass Cannon (the War trees' engine slice E2, 2026-11-27).
			+ (Result.bWasCritical ? Hit.CriticalResistancePenetration : 0.0f),
		ResistanceCapOf(Defender));
	const float Resist = Hit.bCannotBeMitigated ? FMath::Min(ResistanceMet, 0.0f) : ResistanceMet;
	if (bMeetsDefences)
	{
		Damage *= 1.0f - Resist / 100.0f;
	}

	// 5. Flat damage reduction, capped. Until issue #644 this was the one step
	// that read a defender's attribute straight into the arithmetic with nothing
	// bounding it, so at 100 a character was exactly immune.
	//
	// AND THIS BLOCK HOLDS STEP 6 TOO, `damage_taken`, the Nth hit's share, a hold's multiplier and the damage over
	// time branch, so a converted tick skips all of them here, at one flag (see `bMeetsDefences` above).
	if (Combat && bMeetsDefences)
	{
		// WHAT THE TWO DAMAGE REDUCTION LINES REMOVE, measured across both. Issue
		// #1515, Nothing Wasted.
		const float BeforeReduction = Damage;

		// THE BLOW IS PASSED, AND UNTIL NOW IT WAS NOT. This comment used to read
		// "NO BLOW HERE, AND NOTHING AUTHORED ASKS FOR ONE", and said that if a
		// row were ever authored conditioning damage reduction on the hit
		// arriving, "pass `BlowOf(Hit)` and it works; nothing else is needed".
		// That row is the Ravager's Wearing Them Down -- "+2% increased Damage
		// Reduction per point against enemies you have Weakened" -- and this is
		// that one argument. Issue #1748, which the project owner ruled on
		// 2026-09-14: the row grants increased damage reduction rather than less
		// damage taken.
		//
		// THE FAILURE WITHOUT IT IS SILENT, WHICH IS WHY THE ROW IS GUARD-PROVED.
		// `opponent_carries_weaken` is answered from `Blow.OpponentDebuffs`, so a
		// row carrying it against a lookup passed no blow finds an empty
		// container and refuses -- the row validates, the generator writes it,
		// every count agrees, and the node grants nothing in play.
		//
		// FOUR OF THE SEVEN DEFENDER-SIDE LOOKUPS ALREADY PASSED ONE -- evasion,
		// block chance, armour and damage taken -- and this change makes it five.
		//
		// TWO STILL PASS NONE, AND THAT IS A WARNING RATHER THAN A NOTE.
		// `debuff_damage_suppressed` and `damage_over_time_taken` receive no blow
		// record, so a row conditioned on the arriving hit that lands on either is
		// dropped in silence, exactly as this one was. Pass `BlowOf(Hit)` there
		// too when such a row is authored; nothing else is needed.
		//
		// THIS COMMENT SAID "SIX OF THE SEVEN" AND THEN NAMED FOUR, and called
		// this the only lookup a conditioned row could be dropped by. Both were
		// false. The count was measured correctly and then transcribed wrongly,
		// which is why the figure is now written beside the names it counts.
		// LESS WHAT REND'S STACKS PLACED ON THE DEFENDER TAKE AWAY, before the cap and floored at nought by it: "Each
		// melee hit reduces the target's damage reduction by 1% per point" (the War trees' engine slice E2, 2026-11-27).
		Damage *= 1.0f
			- EffectiveDamageReduction(
				  DefenderStat(Defender, TEXT("damage_reduction"),
							   Combat->GetDamageReduction(), BlowOf(Hit))
				  - UCataclysmAbilitySystemComponent::PlacedDamageReductionRemovedOn(Defender))
				  / 100.0f;

		// AND THE MULTIPLICATIVE BUCKET, WHICH THAT CAP DOES NOT REACH. Twelve
		// passive tree nodes grant damage reduction and call it
		// "(multiplicative)". The project owner confirmed on 2026-08-17 that
		// multiplicative means "more", the same word Path of Exile and Last Epoch
		// use, so each source removes a share of what the ones before it left
		// rather than joining the pool above. The 75% cap binds that pool only,
		// and this bucket cannot reach 100% however many sources feed it.
		//
		// ONE ATTRIBUTE HOLDING THE PRODUCT, because an attribute is one number.
		// CombinedMoreDamageReduction is where several sources are multiplied
		// together, and it is what whoever writes the attribute must use.
		//
		// EVERY CHARACTER SITS AT ZERO TODAY, so this changes nothing yet:
		// nothing in game/Source loads a passive tree, so there is no source for
		// it. Issue #665.
		Damage *= 1.0f - FMath::Clamp(Combat->GetDamageReductionMore(),
									  0.0f, MoreDamageReductionCap) / 100.0f;
		Result.RemovedByDamageReduction = BeforeReduction - Damage;

		// 6. HOW MUCH DAMAGE THIS CHARACTER TAKES, as a percentage where 100 is
		// normal. Issue #1026. Three Masochist nodes move it and issue #964
		// counts five more across the other trees.
		//
		// A NINTH STEP RATHER THAN A SIXTH BUCKET ON ONE OF THE LAYERS ABOVE.
		// Those are each a named defence with a cap of its own; this is a plain
		// multiplier on the finished blow, and the design decision of 2026-08-14
		// under issue #600 says it multiplies against what the attacker's own
		// increases produced rather than joining anybody's pool.
		//
		// HERE AND NOT AMONG THE LAYERS ABOVE, THOUGH THE NUMBER IS THE SAME
		// EITHER WAY. Steps 2 to 5 are all multiplications, so a further one
		// placed anywhere among them gives an identical answer. The boundary that
		// is real is the energy shield below, which is a minimum: before it means
		// a bigger blow spends more shield, which is what "you take 20% more
		// damage" says, and after it would make a shield a partial immunity to a
		// damage-taken debuff. Path of Exile resolves a hit in this order.
		// `docs/DECISIONS.md` carries the sources.
		//
		// TWO STATS, AND A DAMAGE OVER TIME TICK MEETS BOTH. A modifier cannot be
		// scoped to the kind of blow arriving -- `RequiredTags` means the skill in
		// the DEFENDER'S own hand, as `DefenderStat` above explains -- so the
		// hit's own nature picks which stats are read, exactly as `ResistanceFor`
		// picks a resistance slot from the hit's damage type.
		//
		// SINCE 2026-10-06 THE TICK'S OWN STAT IS ASKED WITH THE TICK'S TAGS, so
		// a row on `damage_over_time_taken` may require the bleed tag or the
		// damage over time parent. See `TagsOfTick`. The stat every hit meets is
		// still asked with none.
		//
		// FLOORED AT NOTHING RATHER THAN CLAMPED AT BOTH ENDS. There is no
		// ceiling: taking more damage is a real thing for a row to grant, and
		// drawbacks grant it. A NEGATIVE would turn a hit into healing,
		// which no sentence in the design asks for, so the floor is here rather
		// than left to the sum of a future set of reductions.
		//
		// THE HIT'S OWN FACTS GO WITH IT, for a modifier that asks about the hit:
		// "you take 20% less damage from spells". Issue #666. A row that says
		// "less" or "more" is a multiplier of its own, so the 75% cap on damage
		// reduction above does not reach it, and like every "less" it removes at
		// most 99% of the hit.
		//
		// AND WHAT RIDES ON THE AILMENTS IT CARRIES IS ADDED, as a pin's increase
		// is added to the attribute read here. Issue #1833, ruled 2026-10-06:
		// "Bleeding enemies take 20%-40% increased damage from all sources".
		//
		// HELD IN A LOCAL SINCE 2026-10-12, so the lines below can ask whether
		// this step raised the blow or lowered it. One is normal. The
		// multiplication is the one that was written here before.
		const float DamageTakenFactor = FMath::Max(0.0f,
			DefenderStat(Defender, DamageTakenStat,
						 Combat->GetDamageTaken(), BlowOf(Hit))
			+ UCataclysmAbilitySystemComponent::AilmentRiderPercentOn(
				  Defender, ECataclysmAilmentRider::DamageTaken)
			// AND A DEATHMARK'S PERCENT, "Marked enemies take +3% increased damage per point from all sources" (the
			// Berserker's Deathmark, 2026-11-25): from every attacker, minions and allies included (question 3), as the
			// rider beside it is.
			+ UCataclysmAbilitySystemComponent::DeathmarkPercentOn(Defender)
			// AND ISSUE #964'S MARK, "the target takes +3% increased damage per point from all sources" (Gash,
			// Marked Territory), the stacks placed on it summed, the same way (the War trees' engine slice E2).
			+ UCataclysmAbilitySystemComponent::PlacedDamageTakenPercentOn(Defender)) / 100.0f;
		Damage *= DamageTakenFactor;

		// AND A BLOW THE DEFENDER CANNOT MITIGATE IS PUT BACK TO WHAT IT WAS
		// BEFORE STEP 5, AND THEN MEETS STEP 6 ONLY IF STEP 6 RAISES IT. Ruled
		// 2026-10-12, twice. First: the blow skips damage reduction, both lines,
		// and `damage_taken`. Then, the same day: THE FLAG MUST NEVER LOWER A
		// PAYMENT, so `damage_taken` is skipped only when its net effect on this
		// blow is a reduction.
		//
		// DAMAGE REDUCTION IS UNDONE WHOLE, BECAUSE NEITHER LINE OF IT CAN RAISE A
		// BLOW. Read: the capped line multiplies by one less a figure
		// `EffectiveDamageReduction` holds between nought and
		// `DamageReductionCap`, and the multiplicative line by one less a figure
		// clamped between nought and `MoreDamageReductionCap`. Each factor is at
		// most one. `BeforeReduction` is the blow as it arrived at step 5.
		//
		// `damage_taken` IS JUDGED ON ITS OWN FIGURE, WHICH IS IN HAND. The factor
		// above is the whole of step 6 for this blow: the defender's stat with
		// what rides on its ailments added, floored at nought. Above one it is a
		// net increase and is applied; at one or below it is a reduction or
		// nothing and is not. So the larger of the factor and one multiplies the
		// blow, and nothing is computed twice.
		//
		// BEFORE THE Nth HIT'S SHARE BELOW, WHICH IS KEPT: it is not one of the
		// six, and it raises the blow and never lowers it.
		if (Hit.bCannotBeMitigated)
		{
			Damage = BeforeReduction * FMath::Max(1.0f, DamageTakenFactor);
			Result.RemovedByDamageReduction = 0.0f;
		}

		// AND THE Nth HIT OF AN "EVERY Nth HIT YOU TAKE" ROW TAKES ITS SHARE ON
		// TOP. Issue #1833, phase 2. Nought on every other hit.
		Damage *= 1.0f + FMath::Max(0.0f, Hit.BonusDamagePercent) / 100.0f;

		// AND WHAT A HOLD ON THIS CHARACTER MULTIPLIES EVERYTHING IT TAKES BY, FROM EVERY SOURCE: one for every
		// character but an enemy frozen by Chronomancer's Time-Lock's temporal rift, which is six. Ruled 2026-10-19
		// (K7). A multiplier of its own on the finished blow, as "500% more" is; after `damage_taken` and the
		// cannot-be-mitigated rule, so neither undoes it, and before the absorb and the pools, so a bigger blow spends
		// more of each. A tick meets it as a hit does. See `UCataclysmDamageTakenMultiplier`.
		Damage *= UCataclysmDamageTakenMultiplier::On(Defender);

		if (Hit.bIsDamageOverTime)
		{
			// NEITHER STAT IN THIS BRANCH TAKES A BLOW, BECAUSE A TICK IS NOT A
			// HIT. `BlowOf` above says so and carries the project owner's words for
			// it: those facts are "used only for hits from that source". Every one
			// of them answers no here, so passing a blow would invite a row that
			// could never be true rather than enabling one.
			//
			// AND ONE CHARACTER IN THE GAME TAKES NONE OF IT AT ALL. Issue
			// #1039. The Masochist's Vessel Unbroken capstone option reads
			// "Debuffs on you deal no damage at all", which cannot be written as
			// a multiplier: `UCataclysmStatPipeline::LessMultiplierFloor` clamps
			// a Less multiplier to -99 on purpose, and 99% less is not none.
			//
			// IT ZEROES THE DAMAGE AND LEAVES THE EFFECT RUNNING, which the rest
			// of that option depends on. Its other two clauses count the debuffs
			// the character carries, so an effect removed rather than silenced
			// would make the option cancel itself. Nothing here touches the
			// effect; only the number it would have dealt.
			//
			// INSTEAD OF THE MULTIPLICATION RATHER THAN BEFORE IT, so no stat
			// that multiplies can bring the figure back above zero afterwards.
			if (DefenderStat(Defender, DebuffDamageSuppressedStat,
							 Combat->GetDebuffDamageSuppressed()) > 0.0f)
			{
				Damage = 0.0f;
			}
			else
			{
				// WITH THE TICK'S TAGS AND NO BLOW. Ruled 2026-10-06. The tags
				// let a row name the ailment; the character's own conditions,
				// `while_moving` among them, are read whatever is passed.
				Damage *= FMath::Max(0.0f,
					DefenderStat(Defender, DamageOverTimeTakenStat,
								 Combat->GetDamageOverTimeTaken(),
								 FCataclysmBlowContext(), TagsOfTick(Hit))) / 100.0f;

				// AND THE APPLIER'S `dot_damage` ROWS JUDGED AGAINST THIS CHARACTER AT THIS TICK. Ruled 2026-10-23
				// (#2235, Q2 (a)): "While the enemy is moving, your DoTs on them deal 20%-40% more damage". 1 for every
				// tick but one its applier's stats priced; see `FCataclysmIncomingHit::TargetConditionedDotDamageMultiplier`.
				Damage *= FMath::Max(0.0f, Hit.TargetConditionedDotDamageMultiplier);
			}
		}
	}

	// 6a. A COMMANDED DEFENDER'S SHARE FROM ITS COMMANDER (the Death trees' slice C6d1): Called to Heel, "Your permanent
	// minions take 3% reduced damage per point". A STEP OF ITS OWN AND NOT INSIDE STEP 6, which runs only for a defender with a combat set: an
	// Imp has none, and window death3-w2 found the share never applied to one. The same two rules as step 6: only a blow
	// that meets defences, and a blow that cannot be mitigated is not lowered by it (ruled 2026-10-12).
	if (bMeetsDefences)
	{
		const float CommandersShare = MinionDamageTakenFactor(Defender);
		if (!Hit.bCannotBeMitigated || CommandersShare > 1.0f)
		{
			Damage *= CommandersShare;
		}

		// 6a3. WHAT A SELF BUFF OF AN ALLY'S LAID ON THIS DEFENDER AT ITS CAST: Fortress's "nearby allies within 6 meters
		// take 30% less damage" (the War weapon skills' slice WS4b, issue #2972, P7). A "less" of its own, for every
		// defender, an Imp with no combat set included, which is why it is here beside step 6a and not inside step 6. It
		// only lowers, so a blow that cannot be mitigated is not lowered by it (ruled 2026-10-12).
		const float LessFromAnAlly = UCataclysmAbilitySystemComponent::PlacedDamageTakenLessPercentOn(Defender);
		if (!Hit.bCannotBeMitigated && LessFromAnAlly > 0.0f)
		{
			Damage *= 1.0f - LessFromAnAlly / 100.0f;
		}

		// 6a4. A WALL THAT SHELTERS THIS DEFENDER FROM THE SIDE THE BLOW CAME FROM: the War Shield's Shield Wall, "reduces
		// incoming damage from the front by 50% for all allies behind it" (the War weapon skills' slice WS4d, issue #2972,
		// P13). A "less" of its own, for every defender, an Imp included, beside 6a3 and for its reasons; the vital set
		// works out the share, which only it can (`FCataclysmIncomingHit::ShelteredLessPercent`). Held below 100.
		const float Sheltered = FMath::Clamp(Hit.ShelteredLessPercent, 0.0f, 99.0f);
		if (!Hit.bCannotBeMitigated && Sheltered > 0.0f)
		{
			Damage *= 1.0f - Sheltered / 100.0f;
		}

		// 6a5. WHAT THE DEFENDER'S OWN FIGHT LETS THROUGH: a creature changing phase takes 90% less, and the Psyker
		// takes less while its Soul Anchors stand (issue #3037, slice S4). ONE "LESS" MULTIPLIER, beside 6a3 and 6a4
		// and for their reasons: "A source that says "more" or "less" damage taken is a separate multiplier"
		// (`docs/Cataclysm_GDD_v2.md`), so these multiply with every other step and never add to one. Not for a blow
		// that cannot be mitigated (ruled 2026-10-12), which retaliation and Blood for Blood's reflection are. Held
		// above nought here as well as by the character, because no boss may be wholly immune.
		const AActor* DefenderBody = Defender ? Defender->GetAvatarActor() : nullptr;
		const ACataclysmCharacterBase* DefenderCharacter = Cast<const ACataclysmCharacterBase>(DefenderBody);
		const float OwnMechanicsShare =
			DefenderCharacter ? FMath::Clamp(DefenderCharacter->DamageTakenShareFromItsOwnMechanics(), 0.01f, 1.0f)
							  : 1.0f;
		if (!Hit.bCannotBeMitigated && OwnMechanicsShare < 1.0f)
		{
			Damage *= OwnMechanicsShare;
		}
	}

	// 6a2. A BLEED AGAINST A STANDING ENERGY SHIELD DEALS NOTHING, AND USES NOTHING UP. The project owner,
	// 2026-11-26: "Bleed deals no damage while the target has energy shield." Decided here, before the temporary
	// absorb and the mana of step 7 and not at step 8, by the coordinating session's ruling of the same day: such a
	// bleed "must not use anything up either", so neither the absorb nor the mana pays for a tick that does nothing.
	// Step 8 says which bleeds the shield does take.
	//
	// ONLY THE PLAIN BLEED: not one on a defender carrying `bleed_drains_energy_shield` (the drawback, whose bleed
	// meets the absorb, the shield and health in that order as any tick does), not the Masochist's converted damage
	// (damage already taken and deferred), and not a tick that ignores the shield.
	if (Hit.bIsBleed && !Hit.bIsConvertedDamage && !Hit.bIgnoresEnergyShield
		&& Vitals->GetEnergyShield() > 0.0f
		&& DefenderStat(Defender, BleedDrainsEnergyShieldStat,
						Combat ? Combat->GetBleedDrainsEnergyShield() : 0.0f)
			<= 0.0f)
	{
		Damage = 0.0f;
	}

	// 6b. THE TEMPORARY ABSORB, BEFORE EVERY POOL. The project owner, 2026-10-07:
	// it is separate from the energy shield. Ruled the same day under the owner's
	// delegation: it is taken before the energy shield, and it absorbs every kind
	// of damage, a bleed and every other tick included. So nothing here asks what
	// kind of blow this is. A bleed that a standing shield holds off arrives here
	// as nought (step 6a2), so it takes nothing from the absorb.
	//
	// ONE POINT FOR ONE POINT OF WHAT IS LEFT AFTER EVERY MULTIPLIER ABOVE. The
	// magic sub-type's bonus below is against the energy shield and the slashing
	// one is against health, so neither reaches it.
	//
	// BEFORE THE MANA OF STEP 7 AS WELL, a judgement by the writing session: the
	// ruling says arriving damage meets it first, and names no pool before it.
	//
	// ONLY THE FIGURE IS DECIDED HERE. `UCataclysmVitalAttributeSet` takes it
	// from the amount held, beside the line that takes the shield's share. A
	// defender whose ability system is not this project's holds none.
	if (Damage > 0.0f)
	{
		if (const UCataclysmAbilitySystemComponent* Absorbing =
				Cast<const UCataclysmAbilitySystemComponent>(Defender))
		{
			Result.AbsorbedByTemporary =
				FMath::Min(FMath::Max(0.0f, Absorbing->TemporaryAbsorbHeld()), Damage);
			Damage -= Result.AbsorbedByTemporary;
		}
	}

	// 7. Mana, but only for damage over time and only for a character carrying
	// `damage_over_time_taken_from_mana_first`: "DoTs deal damage to your mana
	// pool first". Ruled 2026-10-06. One point of mana for one point of damage,
	// as far as the mana held goes. What is left carries on to the shield and to
	// health exactly as the whole tick would have. A bleed that a standing shield
	// holds off arrives as nought (step 6a2) and takes no mana.
	//
	// AFTER EVERY MULTIPLIER ABOVE, so the mana pays for the damage the character
	// would really have taken and not for what was sent.
	//
	// ONLY THE FIGURE IS DECIDED HERE. `UCataclysmVitalAttributeSet` takes it
	// from the mana, beside the line that takes the shield's share.
	//
	// ASKED WITH THE TICK'S TAGS, as the tick's own stat above is, so a row may
	// name one ailment. A creature carries no stat line and answers nought.
	if (Hit.bIsDamageOverTime && Damage > 0.0f
		&& DefenderStat(Defender, DamageOverTimeTakenFromManaFirstStat, 0.0f,
						FCataclysmBlowContext(), TagsOfTick(Hit)) > 0.0f)
	{
		Result.AbsorbedByMana =
			FMath::Min(FMath::Max(0.0f, Vitals->GetMana()), Damage);
		Damage -= Result.AbsorbedByMana;
	}

	// 8. Energy shield. It absorbs every hit and every kind of damage over time,
	// with three exceptions the project owner ruled on 2026-11-26.
	//
	// A BLEED DEALS NOTHING AT ALL WHILE THE SHIELD HOLDS, neither to the shield
	// nor to health (set to nought at step 6a2, before the temporary absorb, so it
	// uses nothing up), and deals to health again once the shield is gone: "Bleed
	// deals no damage while the target has energy shield. Can bleed a magical
	// barrier after all, so you'd need to hit actual health." Until then a bleed
	// passed straight to health (2026-09-18, issue #2014), and before that no
	// tick of any kind reached the shield (2026-08-02).
	//
	// UNLESS THE DEFENDER CARRIES `bleed_drains_energy_shield`, the drawback
	// "Energy shield can now be effected by bleed": its bleed is not stopped by
	// the shield, and its ticks come off the shield one for one, then off health.
	// Ruled by the coordinating session on 2026-11-26, so the row stays a
	// drawback. Until then the stat was `shield_absorbs_damage_over_time` and the
	// Warded keystone granted it too.
	//
	// A BLOW OR TICK THAT IGNORES THE SHIELD (`bIgnoresEnergyShield`: a Void
	// Splinter's tick, ruled 2026-11-26, and a blow of a creature carrying Soul
	// Eater, 2026-11-24) goes past it to health, UNLESS THE DEFENDER CARRIES
	// `shield_absorbs_what_bypasses_it`, the Warded keystone: "Your Energy Shield
	// absorbs damage that would bypass it." The owner's choice of 2026-11-26.
	// Then the shield takes it like any other blow. A bleed is not among them:
	// Warded must not turn a bleed, which does nothing against a shield, into a
	// cost (the coordinating session, relaying the owner).
	//
	// AND THE MASOCHIST'S CONVERTED DAMAGE, laid as a bleed by The Breaking
	// Point, is not held off: it is damage already taken and deferred, and it met
	// every defence when it was converted. It goes to health, as before. Ruled by
	// the coordinating session on 2026-11-26.
	//
	// A TICK WITH NO AILMENT -- a ground zone's, a dungeon hazard's -- IS NOT A
	// BLEED, so the shield takes it. `FCataclysmIncomingHit::bIsBleed` says
	// where the answer comes from.
	//
	// READ FROM THE DEFENDER, like every other defence in this function. It is
	// the shield being hit that decides, not the thing swinging.
	const bool bBleedDrainsShield = Hit.bIsBleed
		&& DefenderStat(Defender, BleedDrainsEnergyShieldStat,
						Combat ? Combat->GetBleedDrainsEnergyShield() : 0.0f)
			> 0.0f;
	const bool bShieldApplies = !Hit.bIsBleed || bBleedDrainsShield;
	const bool bShieldTakesWhatBypassesIt = !Hit.bIsBleed
		&& DefenderStat(Defender, ShieldAbsorbsWhatBypassesItStat,
						Combat ? Combat->GetShieldAbsorbsWhatBypassesIt() : 0.0f)
			> 0.0f;
	const bool bBypassesShield = Hit.bIgnoresEnergyShield && !bShieldTakesWhatBypassesIt;

	// THE WHOLE OF A BLOW THE SHIELD APPLIES TO, and none of one that bypasses it
	// or of a bleed it does not take.
	//
	// AND NONE OF ANY BLOW FOR A SHIELD THAT PROTECTS MANA INSTEAD OF HEALTH. "Your energy shield protects your mana
	// instead of your health" (D1-5, the new-code drawbacks' slice 4, 2026-12-18): health takes the blow and the
	// shield is left whole. The blow is still damage taken, so the shield's wait restarts as before (Q10).
	const float ShieldShare = !bBypassesShield && bShieldApplies
			&& !UCataclysmRegeneration::EnergyShieldProtectsMana(Defender)
		? 1.0f : 0.0f;
	if (ShieldShare > 0.0f && Vitals->GetEnergyShield() > 0.0f)
	{
		const float Magic = Hit.bIsMagic ? 1.0f + SubtypeBonus / 100.0f : 1.0f;

		// AND THE DEFENDER'S OWN SHIELD MAY TAKE MORE FOR EACH POINT IT STOPS.
		// Ruled 2026-10-07: "Your energy shield takes 30%-50% increased damage".
		// The same shape as the magic bonus beside it: the shield loses more
		// points for the same blow, and the line below turns what it lost back
		// into raw damage, so health is never sent more than the blow held.
		//
		// MULTIPLIED WITH THE MAGIC BONUS, a judgement by the writing session:
		// one is the attacker's damage sub-type and the other the defender's
		// own stat, and there is no one bracket two characters' figures add in.
		//
		// NO BLOW AND NO TAGS: the row is about the shield, whatever arrives. A
		// creature carries no stat line and answers nought. Never below nought,
		// so no sum of rows makes a shield take less than the blow.
		const float ShieldTakes = Magic
			* (1.0f + FMath::Max(0.0f, DefenderStat(Defender, EnergyShieldDamageTakenStat, 0.0f)) / 100.0f);
		Result.AbsorbedByShield =
			FMath::Min(Vitals->GetEnergyShield(), Damage * ShieldShare * ShieldTakes);
		// Convert what the shield stopped back into raw damage, so neither the
		// magic bonus nor the defender's stat destroys more raw damage than the
		// hit contained.
		Result.StoppedByShield = Result.AbsorbedByShield / ShieldTakes;
		Damage = FMath::Max(0.0f, Damage - Result.StoppedByShield);
	}

	// 9. Health takes the remainder.
	//
	// NOT A TICK OF CONVERTED DAMAGE, whose causer is the converting character itself, so the sub-type read was its
	// own weapon's. See `bMeetsDefences` above.
	if (Hit.bIsSlashing && bMeetsDefences)
	{
		Damage *= 1.0f + SubtypeBonus / 100.0f;
	}
	Result.DealtToHealth = FMath::Min(Damage, Vitals->GetHealth());
	// AND HOW FAR IT WENT PAST THAT HEALTH. Ruled 2026-10-07. See `FCataclysmDamageResult::Overkill`. Nothing
	// above or below reads it, and a blow on a character already at nought has none.
	Result.Overkill = Vitals->GetHealth() > 0.0f
		? FMath::Max(0.0f, Damage - Vitals->GetHealth())
		: 0.0f;
	return Result;
}

namespace
{
	/** One roll of a defender's chance stat against this blow. A chance of 100 always passes, as block negation's. */
	bool DefenderChancePasses(const UAbilitySystemComponent* Defender, const TCHAR* Stat,
							  const FCataclysmIncomingHit& Hit, float Pinned)
	{
		const float Chance = DefenderStat(Defender, Stat, 0.0f, BlowOf(Hit));
		if (Chance <= 0.0f)
		{
			return false;
		}
		const float Roll = Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f);
		return Chance >= 100.0f || Roll < Chance;
	}
}

bool UCataclysmDamageCalculation::SpellIsAbsorbed(const UAbilitySystemComponent* Defender,
												  const FCataclysmIncomingHit& Hit)
{
	return Hit.bIsSpell && !Hit.bIsDamageOverTime
		&& DefenderChancePasses(Defender, SpellAbsorbChanceStat, Hit, CVarSpellAbsorbRoll.GetValueOnAnyThread());
}

bool UCataclysmDamageCalculation::MeleeIsReflected(const UAbilitySystemComponent* Defender,
												   const FCataclysmIncomingHit& Hit)
{
	return Hit.bIsMelee && !Hit.bIsDamageOverTime
		&& DefenderChancePasses(Defender, MeleeReflectChanceStat, Hit, CVarMeleeReflectRoll.GetValueOnAnyThread());
}

float UCataclysmDamageCalculation::ResistanceBeforeTheCapFor(const UAbilitySystemComponent* Defender, FName DamageType,
															 int32 DifficultyTier)
{
	// THE FUNCTION A HIT USES, so the score and the hit cannot read two resistances. Issue #2824.
	return ResistanceFor(Defender, DamageType, DifficultyTier);
}

bool UCataclysmDamageCalculation::HitsCannotBeEvadedFor(const UAbilitySystemComponent* Instigator,
														const FGameplayTagContainer& HitTags)
{
	// NO ATTRIBUTE, so the stat line is the only place its value lives and the fallback is nought.
	const UCataclysmAbilitySystemComponent* Striking = Cast<const UCataclysmAbilitySystemComponent>(Instigator);
	return Striking && Striking->StatForSkill(FName(HitEvasionSuppressedStat), HitTags, 0.0f) > 0.0f;
}
