// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AttributeSet.h"
#include "CataclysmRegeneration.generated.h"

class AActor;
class UAbilitySystemComponent;

/**
 * One heal held back by the drawback "Healing you receive arrives over 4 seconds instead of at once" (D3-5, the
 * new-code drawbacks' slice 4, 2026-12-18) and paid out evenly over `UCataclysmRegeneration::DelayedHealSeconds`.
 *
 * ITS OWN LIST AND NOT THE LEECH LIST. Every entry in `UCataclysmAbilitySystemComponent::LeechPayments` counts as
 * leeching for the conditions that ask it, and a delayed heal is not leech.
 */
USTRUCT()
struct CATACLYSM_API FCataclysmDelayedHeal
{
	GENERATED_BODY()

	/** What is still to be offered, before the healing multipliers, which apply as each share arrives. */
	UPROPERTY()
	float Remaining = 0.0f;

	/** The seconds of the payout still to run. */
	UPROPERTY()
	float SecondsLeft = 0.0f;

	/** The tags the heal carried, handed back to `UCataclysmRegeneration::TopUp` with each share. */
	UPROPERTY()
	FGameplayTagContainer Healing;
};

/**
 * Health, mana and energy shield coming back over time.
 *
 * THE THREE ATTRIBUTES ALREADY EXISTED AND NOTHING READ THEM. HealthRegen,
 * ManaRegen and EnergyShieldRegen are declared on UCataclysmVitalAttributeSet,
 * initialised, clamped and replicated, and before this class no code anywhere
 * added anything to a pool. Mana therefore only ever went down: every ability
 * subtracts its cost and refuses to activate without it, so a play session
 * ended with every ability permanently refused. The only thing that restored
 * mana was dying, because ACataclysmPlayerCharacter::Revive fills all three
 * pools. Issue #653, reported from play.
 *
 * A FLAT AMOUNT PER SECOND, WHICH IS THE DESIGN'S OWN SHAPE rather than a
 * choice made here. docs/Cataclysm_GDD_v2.md, under Stat Calculation: "The base
 * regeneration rate is a small flat value per second, supplied the same way
 * base health is. This applies to health, mana and energy shield regeneration
 * alike." The percentages players collect are increases to that base --
 * `Final = Base x (1 + increases)` -- and not percentages of the maximum, which
 * the same passage spells out because reading them the other way would have 50
 * points of Vitality returning half a character's health every second.
 *
 * The design's own check on the figures: a Heavy attack used the moment it
 * returns costs 10 mana per second against the 10.9 per second a character
 * regenerates at level 100, so the primary damage button is affordable from
 * regeneration alone. That still holds at the level the sandbox runs at. It is
 * the cost at skill level 1: a skill's level raises it (issue #3021), and from
 * skill level 4 a level 100 character that never stops using it spends more than it regenerates.
 *
 * THE ENERGY SHIELD IS THE ONE WITH A DELAY, and it is the design's number
 * rather than a guess. Its section says the shield "refills 3 seconds after the
 * character last took damage", that taking damage again inside that window
 * restarts the wait, and that damage over time restarts it as well. That last
 * part is load-bearing: the shield does not absorb a bleed (issue #2014; until
 * then it absorbed no damage over time at all), so without it a bleeding
 * character would refill their shield freely and the shield would be strongest
 * against the one thing it ignores.
 *
 * Health and mana have no such delay. Nothing in the design gives them one, and
 * the enchantment that proves the shield's delay exists -- "regeneration begins
 * immediately after taking damage with no delay" -- names only the shield.
 */
UCLASS()
class CATACLYSM_API UCataclysmRegeneration : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Seconds a character must go without taking damage before its energy
	 * shield begins to refill. docs/Cataclysm_GDD_v2.md, Energy Shield.
	 */
	static constexpr float ShieldRefillDelaySeconds = 3.0f;

	/**
	 * Seconds between one application and the next.
	 *
	 * FINER THAN THE RATE IT APPLIES, deliberately. The rate is stated per
	 * second and this is a quarter of a second, so each application adds a
	 * quarter of the rate. A whole second per step is what the damage over time
	 * effect uses, and it is right there because a burn tick is an event a
	 * player should see land; a pool coming back is not an event, and a bar
	 * that jumps once a second reads as broken rather than as recovering.
	 */
	static constexpr float StepSeconds = 0.25f;

	/**
	 * The three rates, by the names the design sheet gives them. Issue #1038.
	 *
	 * WHY NAMES AND NOT JUST ATTRIBUTES. `ApplyStep` used to read each rate
	 * straight off its gameplay attribute, and a bonus carrying a CONDITION or a
	 * SCALE is never folded into an attribute: `UCataclysmPlayerClassStats::ApplyTo`
	 * resolves every stat with the default `FCataclysmStatConditions`, which
	 * refuses every condition and reads every count as zero, because a bonus that
	 * grows with the character's state would be stale the moment the state moved.
	 * So such a bonus was dropped in silence -- the character regenerated its base
	 * rate, the arithmetic ran, and nothing reported it. `ApplyStep` now ASKS for
	 * each rate instead, which is what `UCataclysmFervour::GainPerSecondStep`
	 * already did for its own per-second stat under issue #1008.
	 *
	 * SHARED WITH `UCataclysmPlayerClassStats::StatToAttribute`, which records
	 * each stat under exactly this key. A second spelling would fall back to the
	 * attribute silently and read as a character with no bonus rather than as a
	 * fault, which is the argument `UCataclysmItemModifiers::AttackDamageStat`
	 * makes for the same shape.
	 */
	static const TCHAR* HealthRegenStat;
	static const TCHAR* ManaRegenStat;
	static const TCHAR* EnergyShieldRegenStat;

	/**
	 * `relentless_regeneration_held`: a flag, held while Wearer of the Dead lends the character Relentless. The Soul
	 * Collector's 200 vow, option 1, row `SoulCollector_capstone_200#7`, under `wearing_enemy_modifier` at place 5.
	 *
	 * A FLAG AND NOT A RATE, ruled by the coordinating session on 2026-12-16 under the owner's consistency rule ("Players
	 * shouldn't have to test and figure out every little thing"): a borrowed modifier does for the player what it did
	 * for the creature. Relentless regenerates a share of its wearer's maximum health a second,
	 * `UCataclysmEnemyModifiers::RelentlessHealthPerSecondShare`, and the row lent 2 health a second flat until then. The
	 * data now holds no rate, so the player's figure and the creature's are one constant and cannot drift apart.
	 * No gameplay attribute. Read by `WornRelentlessRatePerSecond`.
	 */
	static const TCHAR* RelentlessRegenerationHeldStat;

	/**
	 * The health a second a borrowed Relentless adds to `AbilitySystem`'s regeneration: its LIVE maximum health times
	 * `UCataclysmEnemyModifiers::RelentlessHealthPerSecondShare` while `RelentlessRegenerationHeldStat` is above nought,
	 * and nought otherwise. The maximum is the live one, so a worn Titanic Resolve raises it, as a creature carrying
	 * both regenerates a share of its raised maximum.
	 *
	 * ADDED TO THE HEALTH RATE IN `ApplyStep`, so it is health regeneration like any other: Blood Pyre's doubling, the
	 * healing a character receives and a row that stops regeneration act on it as on the rest. The character sheet's
	 * health regeneration line adds it too (`UCataclysmCharacterSheetLayout`), a judgement of 2026-12-16 under the same
	 * consistency rule: the sheet counted the lent 2 a second while it was worn.
	 *
	 * A CREATURE IS NOT PAID TWICE. A creature's own Relentless is written into its `HealthRegen` attribute when its
	 * modifiers are applied (`ACataclysmEnemyCharacter`), and no creature holds a passive row, so this answers nought for
	 * every creature.
	 */
	static float WornRelentlessRatePerSecond(const UAbilitySystemComponent* AbilitySystem);

	/**
	 * Flesh Oath (`Bulwark_capstone_25`, option 2), the owner's Bulwark tree edit of 2026-12-21: "Every second,
	 * regenerate health equal to 2% of the damage your Armor and damage reduction prevented from hits in the last 10
	 * seconds." The share, in per cent. No gameplay attribute. Read by `MitigationRegenerationRatePerSecond`, and by
	 * `UCataclysmAbilitySystemComponent::NoteMitigatedFromHit`, which keeps no record for a character without it.
	 */
	static const TCHAR* RegenerationOfMitigatedFromHitsStat;

	/** How far back Flesh Oath's record reaches: "in the last 10 seconds". Fixed by the sentence, not a stat. */
	static constexpr float MitigatedFromHitsWindowSeconds = 10.0f;

	/**
	 * The health a second Flesh Oath adds to `AbilitySystem`'s regeneration: `RegenerationOfMitigatedFromHitsStat`'s
	 * share of what armour and damage reduction removed from hits on it in the last `MitigatedFromHitsWindowSeconds`
	 * (`UCataclysmAbilitySystemComponent::MitigatedFromHitsInWindow`), and nought without the stat.
	 *
	 * REAL REGENERATION, ruled by the coordinating session on 2026-12-21: ADDED TO THE HEALTH RATE IN `ApplyStep`, as
	 * `WornRelentlessRatePerSecond` is, so Blood Pyre's doubling, the healing a character receives and a row that stops
	 * regeneration act on it as on the rest, and the character sheet's health regeneration line counts it.
	 */
	static float MitigationRegenerationRatePerSecond(const UAbilitySystemComponent* AbilitySystem);

	/**
	 * What a row does to the HEALTH every heal restores, up or down, as its own
	 * multiplier. Ruled 2026-10-06 for "Reaper's Embrace (2-Piece Bonus): You
	 * gain 10% more life from all sources", read as healing by the set's own
	 * drawback: `healing_received` more 10.
	 *
	 * APPLIED IN `TopUp`, TO THE AMOUNT OFFERED, BEFORE `healing_received_reduction`
	 * takes its share, and separate from it: that stat is a share from 0 to 100
	 * that can only lower, is clamped as one, and is untouched by this. So 10%
	 * more under a 50% reduction is 100 x 1.1 x 0.5.
	 *
	 * ASKED OF THE STAT PIPELINE WITH THE CHARACTER'S STATE, so a condition on a
	 * row is judged at each heal. It has no gameplay attribute. HEALTH ONLY, as
	 * the reduction is; and only what passes through `TopUp`.
	 */
	static const TCHAR* HealingReceivedStat;

	/**
	 * The drawback "You recover health only through leech" (D1-3), a flag read in `TopUp`. The new-code drawbacks'
	 * slice 4, 2026-12-18. A character holding it above nought gains health only from a payment that carries the
	 * leech tag. Regeneration, potions, kill heals and every other restore of health give nothing. Health only: mana
	 * and the energy shield recover as before.
	 *
	 * NOT THE LETHAL SAVES, ruled (Q8): Undying Will and Phylactery set health directly and do not come through
	 * `TopUp`, and neither do a respawn, a first fill, a save load or a floor change. No gameplay attribute.
	 */
	static const TCHAR* HealthRecoveredOnlyFromLeechStat;

	/**
	 * The drawback "Healing you receive arrives over 4 seconds instead of at once" (D3-5), a flag read in `TopUp`.
	 * The new-code drawbacks' slice 4, 2026-12-18. For a character holding it above nought, a heal of health that
	 * would arrive at once is held back and paid evenly over `DelayedHealSeconds` by `PayDelayedHealsStep`.
	 *
	 * "AT ONCE" IS EVERYTHING BUT THREE (Q9): a regeneration step, a leech payment and a potion's step already arrive
	 * over time and are left alone. A flag: a second row adds nothing, and the time stays 4 seconds. No gameplay
	 * attribute.
	 */
	static const TCHAR* HealingReceivedOverTimeStat;

	/** How long a heal held back by `HealingReceivedOverTimeStat` takes to arrive: the row's "over 4 seconds". */
	static constexpr float DelayedHealSeconds = 4.0f;

	/**
	 * The drawback "Your energy shield protects your mana instead of your health" (D1-5), a flag. The new-code
	 * drawbacks' slice 4, 2026-12-18; the shape of Path of Exile's Eldritch Battery.
	 *
	 * READ IN THREE PLACES. `UCataclysmDamageCalculation::Resolve` gives the shield no share of a blow, so health takes
	 * it all. `UCataclysmGameplayAbility::PoolPaying` and `ApplyCost` let the shield pay a mana cost first, and mana
	 * the rest. `LoseMana` takes a drain from the shield first, and mana the rest (Q10: costs and drains, not
	 * reservations). The shield's wait after damage is unchanged. No gameplay attribute.
	 */
	static const TCHAR* EnergyShieldProtectsManaStat;

	/** Whether this character holds `EnergyShieldProtectsManaStat` above nought. False for anything with no stat line. */
	static bool EnergyShieldProtectsMana(const UAbilitySystemComponent* AbilitySystem);

	/**
	 * Takes `Loss` of mana, from the energy shield first for a character holding `EnergyShieldProtectsManaStat`, and
	 * from mana for the rest. Neither pool goes below nought. Returns the mana taken, and sets `OutFromShield` to
	 * what the shield paid when given.
	 *
	 * ONE HELPER FOR A COST AND A DRAIN (H2), so the two cannot come to split a loss differently. NOT DAMAGE: it
	 * writes the pools and nothing else, as a cost paid from the shield always has (issue #1515), so the shield's
	 * wait does not restart and nothing that answers a broken shield hears of it.
	 */
	static float LoseMana(UAbilitySystemComponent& AbilitySystem, float Loss, float* OutFromShield = nullptr);

	/**
	 * Pays one step of every heal held back by `HealingReceivedOverTimeStat`: each its share of `SecondsInStep`,
	 * through `TopUp` marked as a delayed payment so it is not held back again. Drops a heal whose time is paid.
	 * Nothing for a corpse, as `UCataclysmLeech::PayOutStep` does nothing for one.
	 */
	static void PayDelayedHealsStep(AActor* Character, float SecondsInStep);

	/**
	 * `healing_skill_health_restored`: what a row does to the health a healing
	 * skill restores, as its own multiplier. Ruled 2026-10-09 for "Healing skills
	 * restore 30%-60% more HP": a `more` row of 30 to 60.
	 *
	 * THE HEALING SKILLS ARE LIVING PYRE AND BLOOD PYRE, the owner's decision of
	 * 2026-10-09, and they are the two skills tagged under `Stat.Recovery`.
	 *
	 * READ BY `HealingSkillAmount` AND BY NOTHING ELSE, and that function is
	 * called at two places: `UCataclysmAuraSkill::NoteBlowTaken`, for the health
	 * Living Pyre returns from a blow, and `ApplyStep`, for the EXTRA health
	 * regeneration a character gets from standing in its own Blood Pyre. The
	 * character's base regeneration is not multiplied.
	 *
	 * ASKED OF THE CHARACTER WHOSE SKILL IT IS, WITH NO TAGS: the aura's holder,
	 * and the patch's owner. A row on this stat therefore carries no Required
	 * Tags; one that did would match nothing at either place. It has no gameplay
	 * attribute and no base, so it is in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* HealingSkillHealthRestoredStat;

	/**
	 * `healing_skill_health_as_energy_shield`: the percentage of the health a
	 * healing skill restored that the character also gains as energy shield.
	 * Ruled 2026-10-09 for "Healing skills also restore 10%-20% of the healed
	 * amount as energy shield": a `flat` row of 10 to 20.
	 *
	 * READ BY `GiveHealingSkillShield` AND BY NOTHING ELSE, called at the same
	 * two places as `HealingSkillAmount` above, with the health that ARRIVED.
	 * Asked with no tags, as that stat is. No gameplay attribute and no base.
	 */
	static const TCHAR* HealingSkillHealthAsEnergyShieldStat;

	/**
	 * An amount of health a healing skill is about to restore, after the rows
	 * on `HealingSkillHealthRestoredStat` this character carries. 100 with a
	 * `more` row of 50 is 150.
	 *
	 * THE AMOUNT IS HANDED BACK UNCHANGED for a character with no such row, and
	 * for an ability system that is not this project's own. Never below nought.
	 * An amount of nought or less is answered with nought and asks nothing.
	 *
	 * THE CALLER PAYS THE RESULT THROUGH `TopUp`, which then applies every rule
	 * a heal of health obeys. This function restores nothing itself.
	 */
	static float HealingSkillAmount(const UAbilitySystemComponent& AbilitySystem,
									float Amount);

	/**
	 * Gives this character energy shield equal to its
	 * `HealingSkillHealthAsEnergyShieldStat` percentage of `HealthArrived`, and
	 * answers how much shield was added. Nought when the character carries no
	 * such row, when `HealthArrived` is nought or less, or when the shield is
	 * already at its maximum.
	 *
	 * `HealthArrived` IS THE HEALTH THAT REALLY ROSE, read off the health
	 * attribute by the caller after `TopUp`, and not what was offered. So a heal
	 * cut by the healing ceiling, by reserved health or by a reduction of
	 * healing received gives a smaller shield, and a heal on a character at full
	 * health gives none.
	 *
	 * INTO THE ORDINARY ENERGY SHIELD, through `TopUp`, which stops at the
	 * maximum the shield's clamp and its bar use. It is not the temporary absorb
	 * `UCataclysmAbilitySystemComponent::NoteOverheal` keeps.
	 *
	 * THE SHIELD'S RECHARGE WAIT IS NEITHER READ NOR RESTARTED. That wait is the
	 * time since the character last took damage, and only taking damage writes
	 * it. This gift arrives inside the wait as well as outside it.
	 *
	 * THE RECHARGE CEILING DOES NOT BIND IT. `EnergyShieldRechargeCeilingReductionStat`
	 * is ruled to cover regeneration only, and this is not regeneration.
	 */
	static float GiveHealingSkillShield(UAbilitySystemComponent& AbilitySystem,
										float HealthArrived);

	/**
	 * `energy_shield_on_minion_death_percent`: the percentage of its maximum energy shield a character regains each
	 * time one of its minions dies. Warded Flesh, the Ritualist's First Pact's second option since the demonic tree
	 * rework of 2026-11-24: "Each time one of your minions dies, you regain 10% of your Maximum Energy Shield", a
	 * `flat` row of 10. Asked with no tags. No gameplay attribute and no base.
	 */
	static const TCHAR* ShieldOnMinionDeathStat;

	/**
	 * Gives a commander that has just lost a minion its `ShieldOnMinionDeathStat` share of its maximum energy shield,
	 * and answers how much was added. Nought when it carries no such row, has no energy shield, or is already full.
	 *
	 * CALLED FROM THE ONE PLACE A COMMANDED DEATH IS HEARD, beside the Fervour the Ritualist's starting node grants
	 * for the same death (`UCataclysmVitalAttributeSet`'s death hook), so it answers exactly the deaths that grant
	 * that Fervour: a summoned or risen imp, a thrall, and every other follower. A lifetime running out writes no
	 * health and is no death, so an imp that expires gives nothing.
	 *
	 * THE MAXIMUM IS `UCataclysmAbilitySystemComponent::MaximumEnergyShield`, the one the bar and the clamp read, so
	 * Hollow Crown's scaled shield counts. INTO THE ORDINARY SHIELD THROUGH `TopUp`, which stops at that maximum.
	 * THE RECHARGE WAIT IS NEITHER READ NOR RESTARTED, as for `GiveHealingSkillShield`: this is not regeneration.
	 */
	static float GiveShieldOnMinionDeath(AActor* Commander);

	/**
	 * The stat saying this character's energy shield recharges before the
	 * wait after being damaged has run out, at a reduced rate. Issue #1515.
	 *
	 * `Ritualist_keystone_c_kB` Ablative is the only source, and its row is
	 * a flag: above zero or not, with nothing in between meaning anything.
	 * How much the rate is reduced by is `AblativeRechargeFraction` below,
	 * not this stat.
	 */
	static const TCHAR* ShieldRechargesWhileDamagedStat;

	/**
	 * The stat saying this character's energy shield recharges at its full
	 * rate inside the wait after being damaged. Issue #1833, the small engine
	 * halves.
	 *
	 * "Energy shield regeneration begins immediately after taking damage with
	 * no delay" is the only source, and its row is a flag, like Ablative's
	 * above. Ablative gives half the rate inside the wait; this gives the whole.
	 */
	static const TCHAR* ShieldRechargeHasNoDelayStat;

	/**
	 * The stat saying this character's mana regeneration also restores its
	 * energy shield. Issue #1515.
	 *
	 * `Ritualist_keystone_d_kA` The Long Game is the only source, and its
	 * row is a flag. What share of the mana rate the shield gets is
	 * `ManaRegenToShieldFraction` below, not this stat.
	 */
	static const TCHAR* ManaRegenRestoresShieldStat;

	/**
	 * How many percentage points of its maximum the energy shield may NOT
	 * regenerate into; the shield regenerates to what is left of 100. Issue
	 * #1833: "Your energy shield cannot recharge above 50% of its maximum" is
	 * flat 50, the shape `healing_ceiling_reduction` has, so nothing reaching
	 * it means no ceiling. Read in the regeneration step alone; no attribute,
	 * so it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* EnergyShieldRechargeCeilingReductionStat;

	/**
	 * What share of its usual rate an energy shield recharges at during the
	 * wait, for a character holding Ablative.
	 *
	 * A CONSTANT AND NOT A STAT, because the design row states the number
	 * itself -- "at half its usual rate" -- and nothing else in the project
	 * grants it. A stat would be a second place to write a figure the row
	 * already fixes, and the two could then disagree.
	 */
	static constexpr float AblativeRechargeFraction = 0.5f;

	/**
	 * What share of its mana regeneration a character holding The Long Game
	 * also puts into its energy shield.
	 *
	 * A CONSTANT AND NOT A STAT, for the same reason as the fraction above:
	 * the design row says "at half its rate" and nothing else grants it.
	 */
	static constexpr float ManaRegenToShieldFraction = 0.5f;

	/**
	 * How much a pool gains in one step, given its per-second rate.
	 *
	 * Zero for a rate of zero or below. A negative regeneration rate is not a
	 * drain in this design -- nothing states one -- so it is treated as none.
	 */
	static float GainPerStep(float RatePerSecond, float SecondsInStep);

	/**
	 * Whether an energy shield may refill yet, given how long since its owner
	 * last took damage.
	 *
	 * A CHARACTER THAT HAS NEVER BEEN HURT MAY REFILL. Callers that have no
	 * record of any damage should pass a large number rather than zero, which
	 * is what ACataclysmCharacterBase::SecondsSinceLastDamage does.
	 */
	static bool ShieldMayRefill(float SecondsSinceLastDamage);

	/**
	 * Adds one step of health, mana and energy shield to a character.
	 *
	 * NOTHING FOR THE DEAD. A corpse healing back up is the obvious failure,
	 * and an enemy is destroyed on the tick after it dies, so without this a
	 * creature could be pulled off zero health in the frame between the two.
	 *
	 * NOTHING WHEN A POOL IS ALREADY FULL either, which matters because
	 * PreAttributeChange clamps rather than refuses: without the check every
	 * step would write the maximum back over itself and fire an attribute
	 * change for a value that did not change.
	 *
	 * Does nothing at all when the actor has no ability system or no vital
	 * attribute set, which includes every actor before its ability system has
	 * been initialised.
	 */
	static void ApplyStep(AActor* Character, float SecondsInStep,
						  float SecondsSinceLastDamage);

	/**
	 * Shared Blood, the Ritualist's `Ritualist_capstone_50` option 1. Issue
	 * #1515: "Your minions each have 20% of your Maximum Energy Shield as their
	 * own, and it recharges when yours does." The row will carry the 20 on this
	 * stat, held by the summoner.
	 */
	static const TCHAR* SharedBloodStat;

	/**
	 * Give `Character`, if it is a minion whose summoner holds Shared Blood, its
	 * share of the summoner's maximum energy shield, and refill it. Does nothing
	 * for anything else. Ruled 2026-09-24:
	 *
	 *   THE MAXIMUM FOLLOWS THE SUMMONER LIVE, re-read every step from the
	 *   summoner's scaled maximum -- the figure its own bar shows -- and the
	 *   current shield is clamped down when it falls. The owner's wish that
	 *   "minions update live" is recorded in CataclysmMinion.h.
	 *
	 *   IT REFILLS WHEN THE SUMMONER'S DOES, at the same share of its maximum
	 *   per second: the summoner's own rate as its last step computed it, over
	 *   the summoner's maximum. So the summoner's wait, Ablative and The Long
	 *   Game all carry over, and the minion's own hits do not delay it.
	 *
	 *   MINIONS ONLY. A thrall is not one.
	 *
	 * @param bFill  start the shield full, which a summoning does
	 */
	static void SharedBloodStep(AActor* Character, float SecondsInStep, bool bFill);

	/**
	 * Bound Bones, the Necromancer's Third Rite (option 3): "Each minion gains 5% of your maximum health for every other
	 * minion alive." The Death trees' slice C6d2 (2026-11-25), on Shared Blood's pattern, as ruled (Q4). Each step, a
	 * follower of a commander holding `BoundBonesStat` is given that share of the commander's maximum health for each
	 * OTHER follower alive -- a minion, an imp or a thrall, not a gadget or a trap -- recounted as they come and go.
	 * What it last added is kept on the follower (`UCataclysmAbilitySystemComponent::BoundBonesHealthAdded`), so only
	 * the difference is written: a rise is added to its maximum and to its health, a fall comes off the maximum and
	 * health is held at the new maximum. Nothing for anything that follows nobody, or a commander with no such row.
	 * Called at the end of every character's regeneration step, beside `SharedBloodStep`.
	 */
	static void BoundBonesStep(AActor* Character);

	/** The stat Bound Bones states on the commander: the per cent of its maximum health per other follower alive. */
	static const TCHAR* BoundBonesStat;

	/**
	 * The most health healing may bring this character to. Issue #1607: maximum
	 * health times `CeilingShare`, less the healing ceiling's reduction (Point of
	 * No Return, and the enchantments that say "cannot be healed above"), and
	 * never above what reservation leaves (issue #1833).
	 *
	 * `TopUp` ASKS IT FOR EVERY HEAL OF HEALTH, and every heal of a player's
	 * health goes through `TopUp`; Living Pyre's was the last that did not, until
	 * issue #1608. A caller that must know whether healing could do anything
	 * before paying for it asks it too: Wrung Out, issue #1607. A full refill on
	 * a new life is not healing and does not ask it.
	 */
	static float HealthHealingCeiling(const UAbilitySystemComponent& AbilitySystem,
									  float CeilingShare = 1.0f);

	/**
	 * Adds to one pool, stopping at its maximum.
	 *
	 * ASKED AND ANSWERED IN ONE PLACE because all three pools behave the same
	 * way and writing it three times is how the third one ends up subtly
	 * different from the first two.
	 *
	 * PUBLIC SINCE ISSUE #895, so leech can pay into a pool through the same
	 * function rather than through a second copy of it. A private copy in a
	 * second file compiles under the Unreal unity build and collides the moment
	 * both files are clean, which has cost this project a broken build once.
	 *
	 * IT IS ALSO WHERE HEALING EMPTIES FERVOUR, since issue #954. Being the one
	 * place all three pools are refilled through is exactly what makes it the
	 * right place: the design says healing removes Fervour "at the same rate",
	 * without naming a source, so regeneration and leech both have to count and
	 * both arrive here.
	 *
	 * AND IT IS WHERE NECROSIS DENIES HEALING, since issue #920, for the same
	 * reason: a carrier of `Keyword.DoT.Necrosis` gains no health here, and what
	 * it would have gained is added to
	 * `UCataclysmAbilitySystemComponent::NecrosisDeniedHealing`, to be dealt as
	 * damage over the 5 seconds after the Necrosis ends. Health only.
	 *
	 * @param Gain     how much to add before the maximum is considered. A gain
	 *                 that overflows the pool restores only what fits, and only
	 *                 what fits removes Fervour
	 * @param Healing  what this restoration carries, so a passive node can be
	 *                 scoped to one source of it. `Keyword.Regeneration` for a
	 *                 regeneration step, nothing for leech. Ignored for every
	 *                 pool except health, which is the only one Fervour reads
	 * @param CeilingShare  the share of the maximum this restoration may fill to,
	 *                 1 for all of it. Issue #1833: the shield's regeneration
	 *                 step passes its recharge ceiling; everything else passes 1
	 * @param bFromAPotion  whether this is a potion's heal, which a Corrupted
	 *                 Stalker's Necrosis does not deny. `UCataclysmPotions::
	 *                 HealStep` alone passes true. See `NecrosisSparesPotions`
	 * @param bDelayedPayment  whether this is a share of a heal held back by
	 *                 `HealingReceivedOverTimeStat`, which is not held back a
	 *                 second time. `PayDelayedHealsStep` alone passes true
	 */
	static void TopUp(UAbilitySystemComponent& AbilitySystem,
					  const FGameplayAttribute& Pool,
					  const FGameplayAttribute& Maximum, float Gain,
					  const FGameplayTagContainer& Healing =
						  FGameplayTagContainer(),
					  float CeilingShare = 1.0f,
					  bool bFromAPotion = false,
					  bool bDelayedPayment = false);

	/**
	 * Whether the Necrosis this character carries lets a potion's heal through. The owner, 2026-11-17, issue #2580:
	 * "A Stalker's Necrosis spares potions. It blocks regeneration and leech, but not potions."
	 *
	 * TRUE ONLY WHEN EVERY NECROSIS RUNNING ON IT WAS LAID BY A CORRUPTED STALKER: the instigator its effect's context
	 * credits is an `ACataclysmCorruptedStalkerCharacter`. Read off the running effect rather than marked on it, so
	 * nothing new travels with the ailment and no Necrosis from any other source changes. A carrier holds one Necrosis
	 * at a time (a stronger one replaces the running one, #1503), so this asks of the one running. False for a
	 * carrier with none.
	 *
	 * THE CORRUPTED DOUBLE COUNTS AS A STALKER HERE: `ACataclysmConsumptionDoubleCharacter` is a subclass, "a
	 * Corrupted Stalker in every way but three", and the potion is not one of the three. The game mode's other rules
	 * asking `IsA<ACataclysmCorruptedStalkerCharacter>` spare it the same way. Recorded in `docs/DECISIONS.md`,
	 * 2026-11-17, as a reading for the coordinating session to confirm (issue #2580).
	 */
	static bool NecrosisSparesPotions(const UAbilitySystemComponent& AbilitySystem);
};
