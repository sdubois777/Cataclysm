// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmStatPipeline.h"
// For the Cripple and Weaken tags the three ailment conditions name. Issue
// #1515. The tag names live there beside the other debuff vocabulary rather
// than being spelled again here; this is a .cpp include, so it adds no header
// dependency and the pipeline's own header stays free of it.
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "Cataclysm.h"

FGameplayTag UCataclysmStatPipeline::GlobalScopeTag()
{
	// Requested rather than constructed, so that a typo here fails as an
	// invalid tag instead of silently matching nothing. The tag is declared in
	// game/Config/Tags/CataclysmTags.ini, generated from the design workbook.
	static const FGameplayTag Tag =
		FGameplayTag::RequestGameplayTag(FName(TEXT("Scope.Global")),
										 /*ErrorIfNotFound=*/false);
	return Tag;
}

bool UCataclysmStatPipeline::CanGrantMore(ECataclysmModifierSource Source)
{
	switch (Source)
	{
	case ECataclysmModifierSource::Gem:
	case ECataclysmModifierSource::PassiveKeystone:
	case ECataclysmModifierSource::Enchantment:

	// A skill's own buff is authored the way those three are, not rolled, so
	// the readability rule below does not apply to it.
	case ECataclysmModifierSource::SkillBuff:

	// So is a dungeon modifier's rule, and Starvation's share of a maximum is a
	// Less multiplier on the finished figure. Issue #41.
	case ECataclysmModifierSource::DungeonRule:
		return true;

	// An ordinary affix is flat or increased and never more. That is what keeps
	// a rare drop readable, and it is the reason an enchantment is worth a slot
	// that an affix could have taken.
	case ECataclysmModifierSource::GearAffix:
	case ECataclysmModifierSource::GearImplicit:
	case ECataclysmModifierSource::Attribute:

	// An empire tree node states every player bonus as "+N%", so it has no use
	// for More. Issue #2741 slice 5a.
	case ECataclysmModifierSource::EmpireTree:
	default:
		return false;
	}
}

namespace
{
	/**
	 * Every condition and scale name a data sheet may use. Issue #45.
	 *
	 * THE SPELLINGS ARE `CONDITIONS` AND `SCALES` IN
	 * `tools/generate_datatables.py`, and
	 * `tools/tests/test_stat_condition_names_match_the_engine.py` reads these
	 * two tables out of this file and fails if either differs from the
	 * generator's. Keep one entry per line in this shape, which is what that test
	 * reads.
	 */
	struct FNamedStatCondition
	{
		const TCHAR* Name;
		ECataclysmStatCondition Condition;
	};

	const FNamedStatCondition NamedStatConditions[] = {
		{ TEXT("health_at_or_below"),           ECataclysmStatCondition::HealthAtOrBelowPercent },
		{ TEXT("health_below"),                 ECataclysmStatCondition::HealthBelowPercent },
		{ TEXT("health_above"),                 ECataclysmStatCondition::HealthAbovePercent },
		{ TEXT("health_at_or_above"),           ECataclysmStatCondition::HealthAtOrAbovePercent },
		{ TEXT("seconds_after_health_cost"),    ECataclysmStatCondition::WithinSecondsOfHealthCost },
		{ TEXT("seconds_after_charge_skill"),   ECataclysmStatCondition::WithinSecondsOfChargeSkill },
		{ TEXT("seconds_after_basic_attack"),   ECataclysmStatCondition::WithinSecondsOfBasicAttack },
		{ TEXT("seconds_after_block"),          ECataclysmStatCondition::WithinSecondsOfBlock },
		{ TEXT("seconds_after_summon"),         ECataclysmStatCondition::WithinSecondsOfSummon },
		{ TEXT("seconds_after_dodge"),          ECataclysmStatCondition::WithinSecondsOfEvade },
		{ TEXT("seconds_after_hit_taken"),      ECataclysmStatCondition::WithinSecondsOfHitTaken },
		{ TEXT("two_hits_taken_within_seconds"), ECataclysmStatCondition::TwoHitsTakenWithinSeconds },
		{ TEXT("seconds_after_resource_full"),  ECataclysmStatCondition::WithinSecondsOfClassResourceFull },
		{ TEXT("seconds_after_resource_empty"), ECataclysmStatCondition::WithinSecondsOfClassResourceEmpty },
		{ TEXT("seconds_after_striking_a_boss"), ECataclysmStatCondition::WithinSecondsOfStrikingABoss },
		{ TEXT("seconds_after_support_skill"), ECataclysmStatCondition::WithinSecondsOfSupportSkill },
		{ TEXT("seconds_after_movement_skill"), ECataclysmStatCondition::WithinSecondsOfMovementSkill },
		{ TEXT("seconds_after_spell"), ECataclysmStatCondition::WithinSecondsOfSpell },
		{ TEXT("seconds_after_melee_hit_taken"), ECataclysmStatCondition::WithinSecondsOfMeleeHitTaken },
		{ TEXT("seconds_after_crowd_control"), ECataclysmStatCondition::WithinSecondsOfCrowdControl },
		{ TEXT("target_not_yet_struck_by_you"), ECataclysmStatCondition::TargetNotYetStruckByYou },
		{ TEXT("target_not_yet_crit_by_you"),   ECataclysmStatCondition::TargetNotYetCritByYou },
		{ TEXT("in_combat"),                    ECataclysmStatCondition::InCombat },
		{ TEXT("out_of_combat"),                ECataclysmStatCondition::OutOfCombat },
		{ TEXT("target_carries_any_debuff"),    ECataclysmStatCondition::TargetCarriesAnyDebuff },
		{ TEXT("target_carries_a_dot"),         ECataclysmStatCondition::TargetCarriesADot },
		{ TEXT("wielding_two_handed_weapon"),   ECataclysmStatCondition::WieldingTwoHandedWeapon },
		{ TEXT("target_damaged_by_you_within_seconds"), ECataclysmStatCondition::TargetDamagedByYouWithinSeconds },
		{ TEXT("skill_health_cost_above"),      ECataclysmStatCondition::SkillHealthCostAbovePercent },
		{ TEXT("class_resource_at_maximum"),    ECataclysmStatCondition::ClassResourceAtMaximum },
		{ TEXT("hit_is_melee_attack"),          ECataclysmStatCondition::HitIsMeleeAttack },
		{ TEXT("hit_is_ranged_attack"),         ECataclysmStatCondition::HitIsRangedAttack },
		{ TEXT("hit_is_spell"),                 ECataclysmStatCondition::HitIsSpell },
		{ TEXT("opponent_is_boss"),             ECataclysmStatCondition::OpponentIsBoss },
		{ TEXT("opponent_is_staggered"),        ECataclysmStatCondition::OpponentIsStaggered },
		{ TEXT("opponent_is_crowd_controlled"), ECataclysmStatCondition::OpponentIsCrowdControlled },
		{ TEXT("melee_hit_while_moving"),       ECataclysmStatCondition::MeleeHitWhileMoving },
		{ TEXT("target_is_staggered"),          ECataclysmStatCondition::TargetIsStaggered },
		{ TEXT("target_in_your_zone"),          ECataclysmStatCondition::TargetStandsInYourZone },
		{ TEXT("target_is_boss"),               ECataclysmStatCondition::TargetIsBoss },
		{ TEXT("target_is_not_boss"),           ECataclysmStatCondition::TargetIsNotBoss },
		{ TEXT("while_moving"),                 ECataclysmStatCondition::WhileMoving },
		{ TEXT("while_stationary"),             ECataclysmStatCondition::WhileStationary },
		{ TEXT("stationary_for_seconds"),       ECataclysmStatCondition::StationaryForSeconds },
		{ TEXT("player_stationary_for_seconds"), ECataclysmStatCondition::PlayerStationaryForSeconds },
		{ TEXT("not_attacked_for_seconds"),     ECataclysmStatCondition::NotAttackedForSeconds },
		{ TEXT("attacker_beyond_metres"),       ECataclysmStatCondition::OpponentBeyondMetres },
		{ TEXT("target_within_metres"),         ECataclysmStatCondition::TargetWithinMetres },
		{ TEXT("enemies_in_reach_at_least"),    ECataclysmStatCondition::EnemiesInReachAtLeast },
		{ TEXT("target_carries_cripple"),       ECataclysmStatCondition::TargetCarriesCripple },
		{ TEXT("target_carries_cripple_and_weaken"),
												ECataclysmStatCondition::TargetCarriesCrippleAndWeaken },
		{ TEXT("target_carries_void_splinter"),
												ECataclysmStatCondition::TargetCarriesVoidSplinter },
		{ TEXT("can_cripple_or_weaken"),        ECataclysmStatCondition::CanCrippleOrWeaken },
		{ TEXT("opponent_carries_weaken"),      ECataclysmStatCondition::OpponentCarriesWeaken },
		{ TEXT("target_health_below"),          ECataclysmStatCondition::TargetHealthBelowPercent },
		{ TEXT("energy_shield_at_maximum"),     ECataclysmStatCondition::EnergyShieldAtMaximum },
		{ TEXT("enemies_hit_at_least"),         ECataclysmStatCondition::EnemiesStruckTogetherAtLeast },
		{ TEXT("enemies_hit_at_most"),          ECataclysmStatCondition::EnemiesStruckTogetherAtMost },
		{ TEXT("opponent_within_metres"),       ECataclysmStatCondition::OpponentWithinMetres },
		{ TEXT("moved_within_seconds"),         ECataclysmStatCondition::MovedWithinSeconds },
		{ TEXT("class_resource_above"),         ECataclysmStatCondition::ClassResourceAbovePercent },
		{ TEXT("class_resource_points_at_least"),
										ECataclysmStatCondition::ClassResourcePointsAtLeast },
		{ TEXT("energy_shield_above_zero"),     ECataclysmStatCondition::EnergyShieldAboveZero },
		{ TEXT("mana_below"),                   ECataclysmStatCondition::ManaBelowPercent },
		{ TEXT("while_under_damage_over_time"), ECataclysmStatCondition::WhileUnderDamageOverTime },
		{ TEXT("in_combat_for_seconds"),        ECataclysmStatCondition::InCombatForSeconds },
		{ TEXT("while_channelling"),            ECataclysmStatCondition::WhileChannelling },
		{ TEXT("channelling_for_under_seconds"),
												ECataclysmStatCondition::ChannellingForUnderSeconds },
		{ TEXT("opponent_first_struck_by_you_seconds_ago"),
												ECataclysmStatCondition::OpponentFirstStruckByYouSecondsAgo },
		{ TEXT("hit_dealt_is_not_spell"),       ECataclysmStatCondition::HitDealtIsNotSpell },
		{ TEXT("target_is_silenced"),           ECataclysmStatCondition::TargetIsSilenced },
		{ TEXT("target_is_moving"),             ECataclysmStatCondition::TargetIsMoving },
		{ TEXT("target_carries_your_curse"),    ECataclysmStatCondition::TargetCarriesYourCurse },
		{ TEXT("target_rarity_at_least"),       ECataclysmStatCondition::TargetRarityAtLeast },
		{ TEXT("target_rarity_is"),             ECataclysmStatCondition::TargetRarityIs },
		{ TEXT("seconds_after_kill"),           ECataclysmStatCondition::WithinSecondsOfKill },
		{ TEXT("target_in_your_siphon"),        ECataclysmStatCondition::TargetInYourSiphon },
		{ TEXT("seconds_after_fervour_spent"),  ECataclysmStatCondition::WithinSecondsOfFervourSpent },
		{ TEXT("fervour_threshold_reached"),    ECataclysmStatCondition::FervourThresholdReached },
		{ TEXT("class_resource_points_below"),  ECataclysmStatCondition::ClassResourcePointsBelow },
		{ TEXT("class_resource_points_above"),  ECataclysmStatCondition::ClassResourcePointsAbove },
		{ TEXT("target_carries_your_poison_or_bleed"), ECataclysmStatCondition::TargetCarriesYourPoisonOrBleed },
		{ TEXT("killing_blow_was_a_hit"), ECataclysmStatCondition::KillingBlowWasAHit },
		{ TEXT("killing_blow_was_bleed_or_poison"), ECataclysmStatCondition::KillingBlowWasBleedOrPoison },
		{ TEXT("target_near_your_kill_within_seconds"), ECataclysmStatCondition::TargetNearYourKillWithinSeconds },
		{ TEXT("kill_was_an_execute"), ECataclysmStatCondition::KillWasAnExecute },
		{ TEXT("wearing_enemy_modifier"), ECataclysmStatCondition::WearingEnemyModifier },
		{ TEXT("next_hit_is_critical"), ECataclysmStatCondition::NextHitIsCritical },
		{ TEXT("target_struck_from_behind"), ECataclysmStatCondition::TargetStruckFromBehind },
		{ TEXT("target_at_full_health"), ECataclysmStatCondition::TargetAtFullHealth },
		{ TEXT("target_carries_your_poison"), ECataclysmStatCondition::TargetCarriesYourPoison },
		{ TEXT("target_beyond_metres"), ECataclysmStatCondition::TargetBeyondMetres },
		{ TEXT("seconds_after_movement_skill_ends"), ECataclysmStatCondition::WithinSecondsOfMovementSkillEnd },
		{ TEXT("target_struck_by_your_movement_skill_within_seconds"),
		  ECataclysmStatCondition::TargetStruckByYourMovementSkillWithinSeconds },
		{ TEXT("opponent_rarity_at_least"), ECataclysmStatCondition::OpponentRarityAtLeast },
		{ TEXT("enemy_of_rarity_in_reach"), ECataclysmStatCondition::EnemyOfRarityInReach },
		{ TEXT("minions_in_reach_at_least"), ECataclysmStatCondition::MinionsInReachAtLeast },
		{ TEXT("target_carries_necrosis"), ECataclysmStatCondition::TargetCarriesNecrosis },
		{ TEXT("seconds_after_minion_death"), ECataclysmStatCondition::WithinSecondsOfMinionDeath },
		{ TEXT("minion_death_in_reach_within_seconds"), ECataclysmStatCondition::MinionDeathInReachWithinSeconds },
		{ TEXT("hit_took_at_least_percent_of_max_health"), ECataclysmStatCondition::HitTookAtLeastPercentOfMaxHealth },
		{ TEXT("minion_within_metres_of_you"), ECataclysmStatCondition::MinionWithinMetresOfYou },
		{ TEXT("minion_has_your_most_maximum_health"), ECataclysmStatCondition::MinionHasYourMostMaximumHealth },
		{ TEXT("fervour_held_adds_damage"),     ECataclysmStatCondition::FervourHeldAddsDamage },
		{ TEXT("target_marked_by_you"), ECataclysmStatCondition::TargetMarkedByYou },
		{ TEXT("target_has_threat_against_you"), ECataclysmStatCondition::TargetHasThreatAgainstYou },
		{ TEXT("dual_wielding"),                ECataclysmStatCondition::DualWielding },
		// THE WAR TREES' SLICE E1 (2026-11-27).
		{ TEXT("target_carries_bleed"),         ECataclysmStatCondition::TargetCarriesBleed },
		{ TEXT("holding_shield"),               ECataclysmStatCondition::HoldingShield },
		{ TEXT("not_holding_shield"),           ECataclysmStatCondition::NotHoldingShield },
		{ TEXT("attack_at_full_fervour"),       ECataclysmStatCondition::AttackAtFullFervour },
		{ TEXT("blow_was_critical"),              ECataclysmStatCondition::HitIsCritical },
		{ TEXT("blow_was_not_critical"),          ECataclysmStatCondition::HitIsNotCritical },
		{ TEXT("while_crowd_controlled"),       ECataclysmStatCondition::WhileCrowdControlled },
		{ TEXT("leeching_life"),                ECataclysmStatCondition::LeechingLife },
		{ TEXT("dual_wielding_outside_frenzy"),                ECataclysmStatCondition::DualWieldingOutsideFrenzy },
		{ TEXT("hit_taken_was_unblocked"),      ECataclysmStatCondition::HitTakenWasUnblocked },
		{ TEXT("gadget_reprieved_below_full_health"), ECataclysmStatCondition::GadgetReprievedBelowFullHealth },
		{ TEXT("gadget_fell_below_quarter_within_seconds"), ECataclysmStatCondition::GadgetFellBelowQuarterWithinSeconds },
		{ TEXT("in_wrath"),                     ECataclysmStatCondition::InWrath },
		{ TEXT("in_frenzy"),                    ECataclysmStatCondition::InFrenzy },
		// THE SABOTEUR'S DEVICE CONDITIONS, 2026-11-25.
		{ TEXT("own_gadget_within_metres"),     ECataclysmStatCondition::OwnGadgetWithinMetres },
		{ TEXT("target_not_yet_triggered_your_trap"), ECataclysmStatCondition::TargetNotYetTriggeredYourTrap },
		{ TEXT("seconds_after_gadget_struck"),  ECataclysmStatCondition::WithinSecondsOfGadgetStruck },
		// THE SABOTEUR'S ROWS, 2026-11-25: Durable Modifications' 3% a point at or below half the pool.
		{ TEXT("class_resource_at_or_below"),   ECataclysmStatCondition::ClassResourceAtOrBelowPercent },
		// THE SINGULARITY'S CLOCK, 2026-12-21.
		{ TEXT("seconds_after_enemy_moved"),    ECataclysmStatCondition::WithinSecondsOfEnemyMoved },
		// AND WHO STANDS NEAR THE ENEMY STRUCK, AND WHERE IN THE AREA IT STANDS, its tree's stage 2.
		{ TEXT("target_neighbours_at_least"),   ECataclysmStatCondition::TargetNeighboursAtLeast },
		{ TEXT("target_stands_alone"),          ECataclysmStatCondition::TargetStandsAlone },
		{ TEXT("target_in_inner_half_of_area"), ECataclysmStatCondition::TargetInInnerHalfOfArea },
		// THE MAW'S FOUR, 2026-12-22: its two clocks, the health of whoever strikes, and an enemy that cannot move.
		{ TEXT("seconds_after_enemy_eaten"),    ECataclysmStatCondition::WithinSecondsOfEnemyEaten },
		{ TEXT("ate_an_elite_within_seconds"),  ECataclysmStatCondition::WithinSecondsOfEliteEaten },
		{ TEXT("opponent_health_below"),        ECataclysmStatCondition::OpponentHealthBelowPercent },
		{ TEXT("target_cannot_move"),           ECataclysmStatCondition::TargetCannotMove },
		// THE AVATAR OF MADNESS, 2026-12-22.
		{ TEXT("target_is_mad_or_frightened"),  ECataclysmStatCondition::TargetIsMadOrFrightened },
		{ TEXT("target_is_frightened"),         ECataclysmStatCondition::TargetIsFrightened },
		{ TEXT("opponent_is_mad"),              ECataclysmStatCondition::OpponentIsMad },
		{ TEXT("target_struck_by_an_enemy_within_seconds"), ECataclysmStatCondition::TargetStruckByAnEnemyWithinSeconds },
		{ TEXT("opponent_struck_by_an_enemy_within_seconds"), ECataclysmStatCondition::OpponentStruckByAnEnemyWithinSeconds },
		{ TEXT("target_madness_or_fear_ended_within_seconds"), ECataclysmStatCondition::TargetMadnessOrFearEndedWithinSeconds },
		{ TEXT("seconds_after_enemy_maddened"), ECataclysmStatCondition::WithinSecondsOfEnemyMaddened },
		{ TEXT("mad_enemy_near"),               ECataclysmStatCondition::MadEnemyNear },
		{ TEXT("target_has_another_enemy_within_metres"), ECataclysmStatCondition::TargetHasAnotherEnemyWithinMetres },
		{ TEXT("not_hit_for_seconds"),          ECataclysmStatCondition::NotHitForSeconds },
		// AND ITS BELLY'S THREE.
		{ TEXT("seconds_after_meal_digested"),  ECataclysmStatCondition::WithinSecondsOfMealDigested },
		{ TEXT("meals_held_at_least"),          ECataclysmStatCondition::MealsHeldAtLeast },
		{ TEXT("belly_empty"),                  ECataclysmStatCondition::BellyEmpty },
	};

	struct FNamedStatScale
	{
		const TCHAR* Name;
		ECataclysmStatScale Scale;
	};

	const FNamedStatScale NamedStatScales[] = {
		{ TEXT("health_missing"),      ECataclysmStatScale::PerPercentOfMaximumHealthMissing },
		{ TEXT("class_resource_held"), ECataclysmStatScale::PerPointOfClassResourceHeld },
		{ TEXT("health_owed"),         ECataclysmStatScale::PerPercentOfMaximumHealthOwed },
		{ TEXT("life_leech"),          ECataclysmStatScale::PerPercentOfLifeLeech },
		{ TEXT("momentum_stacks"),     ECataclysmStatScale::PerStackOfSanguineMomentum },
		{ TEXT("bloodlust_stacks"),    ECataclysmStatScale::PerStackOfBloodlust },
		{ TEXT("carnage_stacks"),      ECataclysmStatScale::PerStackOfCarnage },
		{ TEXT("debuffs_carried"),     ECataclysmStatScale::PerDebuffCarried },
		{ TEXT("minions_held"),        ECataclysmStatScale::PerMinionHeld },
		{ TEXT("minions_held_besides_devices"), ECataclysmStatScale::PerMinionHeldBesidesDevices },
		{ TEXT("target_neighbours"),   ECataclysmStatScale::PerTargetNeighbour },
		{ TEXT("percent_nearer_the_centre_of_area"), ECataclysmStatScale::PerPercentNearerTheCentreOfArea },
		{ TEXT("mad_enemies_near"),    ECataclysmStatScale::PerMadEnemyNear },
		{ TEXT("target_madness_stacks"), ECataclysmStatScale::PerTargetMadnessStack },
		{ TEXT("minion_kinds_beyond_the_first"), ECataclysmStatScale::PerMinionKindBeyondTheFirst },
		{ TEXT("enemies_in_siphon"),   ECataclysmStatScale::PerEnemyInSiphon },
		{ TEXT("enemies_in_reach"),    ECataclysmStatScale::PerEnemyInReach },
		{ TEXT("crippled_enemies_in_reach"), ECataclysmStatScale::PerCrippledEnemyInReach },
		// THE WAR TREES' SLICE E1 (2026-11-27).
		{ TEXT("bleeding_enemies_in_reach"), ECataclysmStatScale::PerBleedingEnemyInReach },
		{ TEXT("target_health_missing"), ECataclysmStatScale::PerPercentOfTargetHealthMissing },
		{ TEXT("max_health_from_other_sources"), ECataclysmStatScale::PerPointOfMaximumHealthFromOtherSources },
		{ TEXT("combat_seconds_held"), ECataclysmStatScale::PerSecondOfCombatHeld },
		{ TEXT("class_resource_spent_recently"), ECataclysmStatScale::PerPointOfClassResourceSpentRecently },
		{ TEXT("class_resource_above_half"), ECataclysmStatScale::PerPointOfClassResourceAboveHalf },
		{ TEXT("evasion"), ECataclysmStatScale::PerPercentOfEvasion },
		{ TEXT("evasion_before_removal"), ECataclysmStatScale::PerPercentOfEvasionBeforeRemoval },
		{ TEXT("energy_shield_before_removal"), ECataclysmStatScale::PerPointOfEnergyShieldBeforeRemoval },
		{ TEXT("trap_kinds_active"), ECataclysmStatScale::PerTrapKindActive },
		{ TEXT("player_seconds_stationary"), ECataclysmStatScale::PerSecondPlayerStationary },
		{ TEXT("gadget_empowered_fervour"), ECataclysmStatScale::PerFervourGadgetEmpowered },
		{ TEXT("gadget_overclock_fervour"), ECataclysmStatScale::PerFervourGadgetOverclocked },
		{ TEXT("traps_maximum_fervour_could_hold"), ECataclysmStatScale::PerTrapMaximumFervourCouldHold },
		// THE SABOTEUR REWORK'S SLICE (B), 2026-12-03: Hot Deploy.
		{ TEXT("gadget_reserved_fervour"), ECataclysmStatScale::PerFervourGadgetsReserve },
		{ TEXT("enemies_struck_recently"), ECataclysmStatScale::PerEnemyStruckRecently },
		{ TEXT("enemies_that_struck_you_recently"), ECataclysmStatScale::PerEnemyThatStruckYouRecently },
		{ TEXT("remains_in_reach"),    ECataclysmStatScale::PerOwnRemainsInReach },
		{ TEXT("enemies_hit_beyond_the_first"), ECataclysmStatScale::PerEnemyStruckTogetherBeyondTheFirst },
		{ TEXT("damage_reduction"),    ECataclysmStatScale::PerPercentOfDamageReduction },
		{ TEXT("max_mana"),            ECataclysmStatScale::PerPointOfMaximumMana },
		{ TEXT("max_health"),          ECataclysmStatScale::PerPointOfMaximumHealth },
		{ TEXT("metres_to_target"),    ECataclysmStatScale::PerMetreToTarget },
		{ TEXT("seconds_stationary"),  ECataclysmStatScale::PerSecondStationary },
		{ TEXT("seconds_in_combat"),   ECataclysmStatScale::PerSecondInCombat },
		{ TEXT("seconds_out_of_combat"), ECataclysmStatScale::PerSecondOutOfCombat },
		{ TEXT("target_debuffs"),      ECataclysmStatScale::PerTargetDebuff },
		{ TEXT("buffs_held"),          ECataclysmStatScale::PerBuffHeld },
		{ TEXT("own_stacks"),          ECataclysmStatScale::PerOwnStack },
		{ TEXT("consecutive_hits"),    ECataclysmStatScale::PerConsecutiveHit },
		{ TEXT("seconds_poisoned_by_you"), ECataclysmStatScale::PerSecondPoisonedByYou },
		{ TEXT("fervour_overflow_stacks"), ECataclysmStatScale::PerFervourOverflowStack },
		{ TEXT("auras_held"),          ECataclysmStatScale::PerAuraHeld },
		{ TEXT("skills_ready"),        ECataclysmStatScale::PerSkillReady },
		{ TEXT("class_points_spent"),  ECataclysmStatScale::PerClassPointSpent },
		{ TEXT("mana_held_percent"),   ECataclysmStatScale::PercentOfManaHeld },
		{ TEXT("run_kills"),           ECataclysmStatScale::PerKillThisRun },
		{ TEXT("character_kills"),     ECataclysmStatScale::PerKillOfTheCharacter },
		{ TEXT("weapon_kills"),        ECataclysmStatScale::PerKillOfThisWeapon },
		{ TEXT("minion_seconds_active"), ECataclysmStatScale::PerSecondTheMinionHasBeenActive },
		{ TEXT("deployables_active"),  ECataclysmStatScale::PerDeployableActive },
		{ TEXT("traps_active"),        ECataclysmStatScale::PerTrapActive },
		{ TEXT("gadgets_active"),      ECataclysmStatScale::PerGadgetActive },
		{ TEXT("fervour_thresholds_reached"), ECataclysmStatScale::PerFervourThresholdReached },
		{ TEXT("seconds_on_floor"),    ECataclysmStatScale::PerSecondOnThisFloor },
		{ TEXT("floors_cleared"),      ECataclysmStatScale::PerFloorClearedThisRun },
		{ TEXT("armor"),               ECataclysmStatScale::PerPointOfArmor },
		{ TEXT("cataclysm_bosses_defeated"), ECataclysmStatScale::PerUniqueCataclysmBossDefeated },
		{ TEXT("leech_pools_in_flight"), ECataclysmStatScale::PerLeechPoolInFlight },
		{ TEXT("seconds_leeching"),    ECataclysmStatScale::PerSecondLeeching },
		{ TEXT("share_of_range_moved"), ECataclysmStatScale::ShareOfRangeMoved },
		{ TEXT("enemies_in_reach_while_own_stack"), ECataclysmStatScale::PerEnemyInReachWhileOwnStackHeld },
		{ TEXT("increased_movement_speed"), ECataclysmStatScale::PerPercentOfIncreasedMovementSpeed },
		{ TEXT("max_class_resource"),  ECataclysmStatScale::PerPointOfMaximumClassResource },
		{ TEXT("block_chance"),        ECataclysmStatScale::PerPercentOfBlockChance },
		{ TEXT("current_health"),      ECataclysmStatScale::PerPointOfCurrentHealth },
		{ TEXT("minions_near_the_minion"), ECataclysmStatScale::PerOtherMinionNearTheMinion },
		// THE RAVAGER'S CAPSTONES, 2026-12-22: Headlong.
		{ TEXT("metres_moved_since_melee_attack"), ECataclysmStatScale::PerMetreMovedSinceMeleeAttack },
		// AND RENDERING BLOWS'.
		{ TEXT("armour_taken_from_enemies"), ECataclysmStatScale::PerPointOfArmourTaken },
		// THE MAW'S BELLY, 2026-12-22.
		{ TEXT("meals_held"), ECataclysmStatScale::PerMealHeld },
		{ TEXT("meals_digested_by_ultimate"), ECataclysmStatScale::PerMealDigestedByUltimate },
	};

	/**
	 * How many hostile characters stand within this many metres.
	 *
	 * ONE COPY, READ BY BOTH THE CONDITION AND THE SCALE. They ask the same
	 * question of the same list and a second loop would be a second answer.
	 *
	 * A NEGATIVE REACH COUNTS NOTHING, which is what a row that is not about
	 * anything nearby carries, and what a row whose radius was never authored
	 * carries too. Both should grant nothing rather than count everybody.
	 */
	int32 CountWithin(const TArray<float>& Distances, float ReachMetres)
	{
		if (ReachMetres < 0.0f)
		{
			return 0;
		}

		int32 Counted = 0;
		for (const float Metres : Distances)
		{
			if (Metres <= ReachMetres)
			{
				++Counted;
			}
		}
		return Counted;
	}

	int32 EnemiesInReach(const FCataclysmStatConditions& State, float ReachMetres)
	{
		return CountWithin(State.HostileDistancesMetres, ReachMetres);
	}

	/**
	 * How many CRIPPLED hostile characters stand within this many metres.
	 * Issue #1515.
	 *
	 * THE SAME LOOP AS `EnemiesInReach`, ON THE OTHER LIST. Both call
	 * `CountWithin`, so "within this many metres" has one definition however
	 * many lists there are -- the rule `EnemiesInReach`'s comment states for
	 * the condition and the scale, carried one step further.
	 */
	int32 CrippledEnemiesInReach(const FCataclysmStatConditions& State,
								 float ReachMetres)
	{
		return CountWithin(State.CrippledHostileDistancesMetres, ReachMetres);
	}

	/**
	 * How many whole steps of `Step` a reading holds, rounded down: "for every 5% missing" at 12% is two. `Step` is above
	 * nought; every caller has refused one that is not.
	 *
	 * A READING THAT IS A HAIR UNDER A WHOLE STEP COUNTS AS ON IT. Issue #2905: the readings are worked out in floats, so a
	 * fifth of a maximum health can read 19.999998%, and steps of 2 then gave 9 and not 10. The hair is a ten-thousandth of
	 * a step, far more than a float is out by and far less than any player could see.
	 *
	 * AND NEVER MORE THAN HALF A UNIT of what is counted: a row that counts kills has steps of 100,000, a ten-thousandth of
	 * that is 10 kills, and 99,999 kills then paid the step. The division is made in doubles, so that half a unit is not
	 * lost on a large count.
	 */
	float CataclysmWholeSteps(float Reading, float Step)
	{
		const double Hair = FMath::Min(0.0001 * static_cast<double>(Step), 0.5);
		return static_cast<float>(
			FMath::FloorToDouble((static_cast<double>(Reading) + Hair) / static_cast<double>(Step)));
	}
}

bool UCataclysmStatPipeline::ConditionNamed(const FString& Name,
											ECataclysmStatCondition& OutCondition)
{
	// IGNORING CASE, as the passive tree's own reading does, so the two answer
	// alike for a sheet cell typed with a capital.
	for (const FNamedStatCondition& Each : NamedStatConditions)
	{
		if (Name.Equals(Each.Name, ESearchCase::IgnoreCase))
		{
			OutCondition = Each.Condition;
			return true;
		}
	}
	return false;
}

void UCataclysmStatPipeline::AllConditionNames(TArray<FString>& OutNames)
{
	OutNames.Reset();
	OutNames.Reserve(UE_ARRAY_COUNT(NamedStatConditions));
	for (const FNamedStatCondition& Each : NamedStatConditions)
	{
		OutNames.Add(Each.Name);
	}
}

float UCataclysmStatPipeline::FervourHeldCounted(const FCataclysmStatConditions& State)
{
	return State.ClassResourceHeld < 0.0f
		? State.ClassResourceHeld
		: State.ClassResourceHeld + FMath::Max(0.0f, State.ClassResourceCountedAsHeld);
}

int32 CataclysmFervourThresholds::Count()
{
	return 4;
}

float CataclysmFervourThresholds::Figure(int32 Index)
{
	switch (Index)
	{
	case 0: return 20.0f;
	case 1: return 40.0f;
	case 2: return 60.0f;
	case 3: return 100.0f;
	default: return -1.0f;
	}
}

int32 CataclysmFervourThresholds::OpensAtPoints(int32 Index)
{
	switch (Index)
	{
	case 0: return 25;
	case 1: return 50;
	case 2: return 100;
	case 3: return 200;
	default: return -1;
	}
}

int32 CataclysmFervourThresholds::IndexOf(float FigureAskedFor)
{
	for (int32 Index = 0; Index < Count(); ++Index)
	{
		if (FMath::IsNearlyEqual(Figure(Index), FigureAskedFor))
		{
			return Index;
		}
	}
	return -1;
}

bool UCataclysmStatPipeline::IsJudgedAtItsEvent(ECataclysmStatCondition Condition)
{
	return Condition == ECataclysmStatCondition::HitTookAtLeastPercentOfMaxHealth;
}

bool UCataclysmStatPipeline::ConditionTakesAValue(
	ECataclysmStatCondition Condition)
{
	switch (Condition)
	{
	case ECataclysmStatCondition::ClassResourceAtMaximum:
	case ECataclysmStatCondition::EnergyShieldAtMaximum:
	case ECataclysmStatCondition::HitIsMeleeAttack:
	case ECataclysmStatCondition::HitIsRangedAttack:
	case ECataclysmStatCondition::HitIsSpell:
	case ECataclysmStatCondition::OpponentIsBoss:
	case ECataclysmStatCondition::OpponentIsStaggered:
	case ECataclysmStatCondition::OpponentIsCrowdControlled:
	case ECataclysmStatCondition::MeleeHitWhileMoving:
	case ECataclysmStatCondition::TargetIsStaggered:
	case ECataclysmStatCondition::TargetIsBoss:
	case ECataclysmStatCondition::TargetIsNotBoss:
	case ECataclysmStatCondition::WhileMoving:
	case ECataclysmStatCondition::WhileStationary:
	case ECataclysmStatCondition::TargetCarriesCripple:
	case ECataclysmStatCondition::TargetCarriesCrippleAndWeaken:
	case ECataclysmStatCondition::TargetCarriesVoidSplinter:
	case ECataclysmStatCondition::CanCrippleOrWeaken:
	case ECataclysmStatCondition::OpponentCarriesWeaken:
	case ECataclysmStatCondition::EnergyShieldAboveZero:
	case ECataclysmStatCondition::TargetNotYetStruckByYou:
	case ECataclysmStatCondition::TargetNotYetCritByYou:
	case ECataclysmStatCondition::InCombat:
	case ECataclysmStatCondition::OutOfCombat:
	case ECataclysmStatCondition::TargetCarriesAnyDebuff:
	case ECataclysmStatCondition::TargetCarriesADot:
	case ECataclysmStatCondition::WieldingTwoHandedWeapon:
	case ECataclysmStatCondition::TargetStandsInYourZone:
	case ECataclysmStatCondition::TargetInYourSiphon:
	case ECataclysmStatCondition::WhileUnderDamageOverTime:
	case ECataclysmStatCondition::WhileChannelling:
	case ECataclysmStatCondition::HitDealtIsNotSpell:
	case ECataclysmStatCondition::TargetIsSilenced:
	case ECataclysmStatCondition::TargetIsMoving:
	case ECataclysmStatCondition::TargetCarriesYourCurse:
	case ECataclysmStatCondition::TargetCarriesYourPoisonOrBleed:
	case ECataclysmStatCondition::KillingBlowWasAHit:
	case ECataclysmStatCondition::KillingBlowWasBleedOrPoison:
	case ECataclysmStatCondition::KillWasAnExecute:
	case ECataclysmStatCondition::NextHitIsCritical:
	case ECataclysmStatCondition::TargetStruckFromBehind:
	case ECataclysmStatCondition::TargetAtFullHealth:
	case ECataclysmStatCondition::TargetCarriesYourPoison:
	case ECataclysmStatCondition::TargetCarriesNecrosis:
	case ECataclysmStatCondition::TargetMarkedByYou:
	case ECataclysmStatCondition::TargetHasThreatAgainstYou:
	case ECataclysmStatCondition::MinionHasYourMostMaximumHealth:
	case ECataclysmStatCondition::FervourHeldAddsDamage:
	case ECataclysmStatCondition::DualWielding:
	case ECataclysmStatCondition::InWrath:
	case ECataclysmStatCondition::InFrenzy:
	case ECataclysmStatCondition::TargetNotYetTriggeredYourTrap:
	// AND THE WAR TREES' SLICE E1'S THREE (2026-11-27): an ailment the target carries, and whether a Shield is held.
	case ECataclysmStatCondition::TargetCarriesBleed:
	case ECataclysmStatCondition::HoldingShield:
	case ECataclysmStatCondition::NotHoldingShield:
	// AND THREE FACTS OF THE ATTACK OR HIT IN HAND, the same slice.
	case ECataclysmStatCondition::AttackAtFullFervour:
	case ECataclysmStatCondition::HitIsCritical:
	case ECataclysmStatCondition::HitIsNotCritical:
	case ECataclysmStatCondition::WhileCrowdControlled:
	case ECataclysmStatCondition::DualWieldingOutsideFrenzy:
	case ECataclysmStatCondition::HitTakenWasUnblocked:
	case ECataclysmStatCondition::GadgetReprievedBelowFullHealth:
	case ECataclysmStatCondition::LeechingLife:
	case ECataclysmStatCondition::TargetStandsAlone:
	case ECataclysmStatCondition::TargetInInnerHalfOfArea:
	case ECataclysmStatCondition::TargetCannotMove:
	case ECataclysmStatCondition::TargetIsMadOrFrightened:
	case ECataclysmStatCondition::TargetIsFrightened:
	case ECataclysmStatCondition::OpponentIsMad:
	case ECataclysmStatCondition::MadEnemyNear:
	case ECataclysmStatCondition::BellyEmpty:
		// NAMES A STATE OR A KIND OF BLOW RATHER THAN A THRESHOLD, so there is
		// nothing for a number to be compared against. Each of the seventy-one says
		// so in its own comment in the header, and
		// `tools/tests/test_the_condition_count_sentences_agree_with_the_code.py`
		// holds this count and the header's to the case labels (issue #1640).
		//
		// THE COUNT IN THAT SENTENCE SAID "TEN" FOR THREE NAMES. It is written
		// out because a list nobody counts is a list somebody extends without
		// reading, and `test_condition_lists_agree_with_the_code.py` holds this
		// list against two others rather than against this number.
		//
		// IT FAILED ON ITS OWN AUTHOR, IN THE COMMIT THAT WROTE IT. Issue #1750
		// added the three ailment conditions above, corrected THIS count from
		// ten to thirteen, wrote the sentence about a list nobody counts, added
		// 131 lines to the header -- and left the header's own count reading
		// "TEN OF THE TWENTY-ONE", which is the sentence the line above points
		// at. Writing the rule down and breaking it were the same commit.
		//
		// AND THE PARAGRAPH BELOW WENT STALE THE SAME WAY, having said "the
		// last two" while those two were last. Two records of drift, in one
		// comment, about itself.
		//
		// THE SUCCESS IS THE CHANGE THAT ADDED `EnergyShieldAtMaximum`. Issue
		// #1515. Somebody reading this switch for an unrelated reason saw the
		// number, counted the case labels, got thirteen, and noticed their own
		// change made it fourteen -- before publishing. That is the job this
		// sentence was written for, and it is the first time it has done it.
		//
		// SO THE HONEST ACCOUNT IS ONE FAILURE AND ONE SUCCESS, AND NEITHER HALF
		// ALONE IS FAIR. Quoting only the failure argues for deleting a defence
		// that has since worked; quoting only the success hides that it failed
		// immediately, on the person who wrote it.
		//
		// SO DO NOT DELETE THE NUMBER ON THE STRENGTH OF THE FAILURE ALONE.
		// A defence is easiest to remove at the moment its record looks worst,
		// which is usually just before anybody has tried using it as intended.
		// Membership is enforced elsewhere --
		// `test_condition_lists_agree_with_the_code.py` holds this list against
		// two others -- so the number protects nothing a test covers, and is
		// kept for the reader rather than for the suite.
		//
		// `WhileMoving` AND `WhileStationary` ARE ISSUE #41'S SLICE 2: whether the
		// character moved in the last sample, and whether it did not. Its other
		// three movement conditions DO compare a number -- a wait in seconds or a
		// distance in metres -- so they belong under the default below and not
		// here. That sentence said "the last two" while they were last, and the
		// three ailment conditions below have since been added after them.
		//
		// THE THREE AILMENT CONDITIONS NAME THEIR AILMENTS, so there is nothing
		// for a number to say. Issue #1515. A condition asking "carries at least
		// N debuffs" would compare one, and is a different question nothing has
		// asked for.
		return false;

	case ECataclysmStatCondition::Always:
		// NO CONDITION AT ALL, SO NO VALUE EITHER. A modifier that applies
		// always compares nothing by definition, and saying so here keeps a
		// caller from copying a stray number onto an unconditional modifier.
		return false;

	default:
		// EVERY THRESHOLD AND EVERY TIMED WINDOW. The default is this way round
		// deliberately: a condition added to the enumerator and forgotten here
		// keeps its value rather than silently losing it, and a value on a
		// predicate that ignores it is the harmless direction of the two.
		return true;
	}
}

ECataclysmConditionDependsOn UCataclysmStatPipeline::WhatConditionDependsOn(
	ECataclysmStatCondition Condition)
{
	using EOn = ECataclysmConditionDependsOn;
	using C = ECataclysmStatCondition;

	// NO DEFAULT, ON PURPOSE. Every condition is named once below, and
	// `tools/tests/test_every_condition_says_what_it_depends_on.py` reads this
	// body and fails if one is missing or named twice.
	switch (Condition)
	{
	case C::Always:
		return EOn::Nothing;

	case C::HealthAtOrBelowPercent:
	case C::HealthBelowPercent:
	case C::HealthAbovePercent:
	case C::HealthAtOrAbovePercent:
		return EOn::Health;

	case C::ClassResourceAtMaximum:
	case C::ClassResourceAbovePercent:
	case C::ClassResourcePointsAtLeast:
	case C::ClassResourcePointsBelow:
	case C::ClassResourcePointsAbove:
	// AND ITS COMPLEMENT, the Saboteur's rows of 2026-11-25.
	case C::ClassResourceAtOrBelowPercent:
		return EOn::ClassResource;

	case C::EnergyShieldAtMaximum:
	case C::EnergyShieldAboveZero:
	case C::CanCrippleOrWeaken:
	// MANA IS AN ATTRIBUTE THAT MOVES WITH NO NOTICE THIS PIPELINE HEARS, as the
	// energy shield does: casting, regeneration and leech all write it.
	case C::ManaBelowPercent:
	// THE WEAPON IN HAND IS NOT AN ATTRIBUTE, BUT IT IS CLASSED WITH THEM. Issue
	// #1515. A weapon swap rewrites the character's attributes, and the speed
	// reader re-asks only when the speed attribute itself changes, which a swap
	// that leaves speed alone does not do. Classed here, the reader re-asks as
	// time passes, which is the answer this category gives.
	case C::WieldingTwoHandedWeapon:
	// AND HOW MANY ITEMS THE WEAPON SLOTS HOLD, for the same reason: a weapon swap. The Berserker's states, 2026-11-25.
	case C::DualWielding:
	// AND WHETHER A SHIELD IS HELD, for the same reason: a weapon swap. The War trees' slice E1 (2026-11-27).
	case C::HoldingShield:
	case C::NotHoldingShield:
	// AND WHETHER THE FERVOUR HELD ADDS DAMAGE, which a passive point taken or refunded changes, and a point rewrites the
	// character's attributes. Death Made Flesh, issue #2951.
	case C::FervourHeldAddsDamage:
		return EOn::OtherAttributes;

	// THE BERSERKER'S STATES BEGIN AT A FULL POOL AND END AT AN EMPTY ONE, so they move when the class resource moves.
	// 2026-11-25. `ACataclysmPlayerCharacter::OnClassResourceChanged` judges the state before it works out the walking
	// speed again, so a speed row under either reads the new state.
	case C::InWrath:
	case C::InFrenzy:
	case C::DualWieldingOutsideFrenzy:
		return EOn::ClassResource;

	// THE SABOTEUR'S DEVICE CONDITIONS, 2026-11-25. The nearest gadget's distance moves as the character walks, which
	// nothing announces; and a gadget's hit is a window that closes on time.
	case C::OwnGadgetWithinMetres:
		return EOn::Surroundings;
	case C::WithinSecondsOfGadgetStruck:
		return EOn::Time;

	// EVERY WINDOW AFTER AN EVENT, and the three that measure how long
	// something has or has not happened.
	case C::WithinSecondsOfHealthCost:
	case C::WithinSecondsOfChargeSkill:
	case C::WithinSecondsOfBasicAttack:
	case C::WithinSecondsOfBlock:
	case C::WithinSecondsOfSummon:
	case C::WithinSecondsOfEvade:
	case C::WithinSecondsOfHitTaken:
	case C::TwoHitsTakenWithinSeconds:
	case C::WithinSecondsOfClassResourceFull:
	case C::WithinSecondsOfClassResourceEmpty:
	case C::WithinSecondsOfStrikingABoss:
	case C::WithinSecondsOfSupportSkill:
	case C::WithinSecondsOfMovementSkill:
	case C::WithinSecondsOfMovementSkillEnd:
	case C::WithinSecondsOfMinionDeath:
	case C::MinionDeathInReachWithinSeconds:
	case C::HitTookAtLeastPercentOfMaxHealth:
	case C::WithinSecondsOfSpell:
	case C::WithinSecondsOfMeleeHitTaken:
	case C::WithinSecondsOfCrowdControl:
	case C::WithinSecondsOfEnemyMoved:
	case C::WithinSecondsOfEnemyEaten:
	case C::WithinSecondsOfEliteEaten:
	case C::WithinSecondsOfEnemyMaddened:
	// AND THE BELLY, whose meals end on timers of their own.
	case C::WithinSecondsOfMealDigested:
	case C::MealsHeldAtLeast:
	case C::BellyEmpty:
	case C::StationaryForSeconds:
	case C::PlayerStationaryForSeconds:
	// AND A GADGET'S OWN HEALTH AND ITS FALL BELOW A QUARTER, which change with no notice this pipeline hears (window 2).
	case C::GadgetReprievedBelowFullHealth:
	case C::GadgetFellBelowQuarterWithinSeconds:
	case C::NotAttackedForSeconds:
	case C::NotHitForSeconds:
	case C::MovedWithinSeconds:
	case C::InCombat:
	case C::OutOfCombat:
	// AND THE TWO OF 2026-10-07. Any damage over time ends when it wears off,
	// with nothing written to the character; a combat's length is a clock.
	case C::WhileUnderDamageOverTime:
	case C::InCombatForSeconds:
	// AND THE WINDOW AT THE START OF A CHANNEL, ruled 2026-10-08. It opens when
	// a channelled skill begins, which is announced, and closes when its seconds
	// run out, which nothing announces; the closing edge is what puts it here.
	case C::ChannellingForUnderSeconds:
	// AND THE WINDOW AFTER A KILL, the Death trees of 2026-11-24: it opens at a kill and closes when its seconds run
	// out, which nothing announces.
	case C::WithinSecondsOfKill:
	case C::WithinSecondsOfFervourSpent:
	// AND A WORN ENEMY MODIFIER, the Death trees' slice C4d3 (2026-11-25): it runs out after its seconds with nothing
	// announcing it, as the kill's clock does.
	case C::WearingEnemyModifier:
	// AND A NEXT-HIT CRITICAL CHARGE, the Death trees' slice C6a (2026-11-25): it runs out after its seconds with nothing
	// announcing it, as the two above do.
	case C::NextHitIsCritical:
	// AND A FERVOUR THRESHOLD, the Death trees' slice C3d (2026-11-25): it moves with the Fervour held. It was put here
	// for Long Shadow's seconds after a fall, which ran out with nothing announcing them; Long Shadow was retired by
	// issue #2951, and time is the broader of the two answers, so it stays.
	case C::FervourThresholdReached:
		return EOn::Time;

	// WHETHER THE CHARACTER IS CHANNELLING AT ALL. Ruled 2026-10-08. Both of its
	// edges are announced by `UCataclysmAbilitySystemComponent::OnChannellingChanged`.
	case C::WhileChannelling:
		return EOn::Channelling;

	case C::WhileMoving:
	case C::WhileStationary:
		return EOn::Motion;

	case C::EnemiesInReachAtLeast:
	case C::EnemyOfRarityInReach:
	case C::MinionsInReachAtLeast:
	case C::MadEnemyNear:
		return EOn::Surroundings;

	// THE LAST LABEL OF THIS GROUP, `OpponentFirstStruckByYouSecondsAgo`, IS A
	// FACT OF THE BLOW BEING TAKEN, ruled 2026-10-12: how long ago its taker
	// first struck whoever threw it. It moves with time as well, and it is
	// classed here because it is only ever read with a blow in hand. THE
	// COMMENT IS ABOVE THE LABELS AND NOT AMONG THEM:
	// `tools/tests/test_a_minion_row_asks_only_what_its_read_can_answer.py`
	// reads this group as an unbroken run of labels ending at its `return`.
	case C::SkillHealthCostAbovePercent:
	case C::HitIsMeleeAttack:
	case C::HitIsRangedAttack:
	case C::HitIsSpell:
	case C::OpponentIsBoss:
	case C::OpponentRarityAtLeast:
	case C::OpponentBeyondMetres:
	case C::TargetWithinMetres:
	case C::TargetBeyondMetres:
	case C::OpponentIsStaggered:
	case C::OpponentIsCrowdControlled:
	case C::MeleeHitWhileMoving:
	case C::TargetIsStaggered:
	case C::TargetIsBoss:
	case C::TargetIsNotBoss:
	case C::TargetCarriesCripple:
	case C::TargetCarriesCrippleAndWeaken:
	case C::TargetCarriesVoidSplinter:
	case C::TargetCarriesBleed:
	case C::OpponentCarriesWeaken:
	case C::TargetHealthBelowPercent:
	case C::TargetAtFullHealth:
	case C::EnemiesStruckTogetherAtLeast:
	case C::EnemiesStruckTogetherAtMost:
	case C::OpponentWithinMetres:
	case C::TargetNotYetStruckByYou:
	case C::TargetNotYetCritByYou:
	case C::TargetCarriesAnyDebuff:
	case C::TargetCarriesADot:
	case C::TargetDamagedByYouWithinSeconds:
	case C::TargetNearYourKillWithinSeconds:
	case C::TargetStruckByYourMovementSkillWithinSeconds:
	case C::TargetStandsInYourZone:
	case C::TargetInYourSiphon:
	case C::OpponentFirstStruckByYouSecondsAgo:
		return EOn::TheBlowOrSkill;

	// THE KIND OF HIT AN ACTION ROW FIRES ON, ruled 2026-10-17. Only an action row carries it, judged at its event, so
	// no caching reader ever asks it; it is classed with the blow, which is what it reads.
	case C::HitDealtIsNotSpell:
		return EOn::TheBlowOrSkill;

	// THE STRUCK CHARACTER'S SILENCE, ruled 2026-10-17: a fact of the target in hand, as `TargetIsBoss` is.
	case C::TargetIsSilenced:
		return EOn::TheBlowOrSkill;

	// WHETHER THE STRUCK CHARACTER IS MOVING, ruled 2026-10-23 (#2235, Q1): a fact of the target in hand, after
	// `TargetIsSilenced`.
	case C::TargetIsMoving:
		return EOn::TheBlowOrSkill;

	// WHETHER THE STRUCK CHARACTER CARRIES A CURSE THE ASKER LAID, the demonic tree rework of 2026-11-24: a fact of the
	// target in hand, after `TargetIsMoving`.
	case C::TargetCarriesYourCurse:
		return EOn::TheBlowOrSkill;

	// WHETHER THE STRUCK OR SLAIN CREATURE CARRIES THE ASKER'S POISON OR BLEED, the Death trees' slice C4a: a fact of the
	// target in hand, as the curse above is.
	// AND, AFTER IT, THE DEATH TREES' SLICE C6b1'S POISON ALONE AND HIT FROM BEHIND (2026-11-25), each a fact of the
	// target in hand and the blow. (Its full health and its beyond metres sit with the health and distance labels.) NO
	// COMMENT BETWEEN THE LABELS: `tools/tests/test_a_minion_row_asks_only_what_its_read_can_answer.py` reads each run
	// of labels up to its `return`.
	case C::TargetCarriesYourPoisonOrBleed:
	case C::TargetCarriesYourPoison:
	case C::TargetStruckFromBehind:
	case C::TargetCarriesNecrosis:
	case C::MinionWithinMetresOfYou:
	case C::MinionHasYourMostMaximumHealth:
	case C::TargetMarkedByYou:
	case C::TargetHasThreatAgainstYou:
	case C::AttackAtFullFervour:
	case C::HitIsCritical:
	case C::HitIsNotCritical:
	case C::HitTakenWasUnblocked:
	case C::TargetNeighboursAtLeast:
	case C::TargetStandsAlone:
	case C::TargetInInnerHalfOfArea:
	case C::OpponentHealthBelowPercent:
	case C::TargetCannotMove:
	case C::TargetIsMadOrFrightened:
	case C::TargetIsFrightened:
	case C::OpponentIsMad:
	case C::TargetStruckByAnEnemyWithinSeconds:
	case C::OpponentStruckByAnEnemyWithinSeconds:
	case C::TargetMadnessOrFearEndedWithinSeconds:
	case C::TargetHasAnotherEnemyWithinMetres:
		return EOn::TheBlowOrSkill;

	// WHETHER THE CHARACTER IS HELD BY CROWD CONTROL, which ends on a timer nothing tells a cached stat about. The War
	// trees' slice E1 (2026-11-27).
	case C::WhileCrowdControlled:
		return EOn::Time;

	// WHETHER THE CHARACTER IS LEECHING LIFE, which ends a second after the last payment with nothing told. The
	// Berserker tree edit, 2026-12-21.
	case C::LeechingLife:
		return EOn::Time;

	// WHETHER THE KILL BEING ACTED ON WAS MADE BY A HIT, the Death trees' slice C4c1 (2026-11-25): a fact of the kill in
	// hand, set only while the player's kill handler acts on it.
	case C::KillingBlowWasAHit:
		return EOn::TheBlowOrSkill;

	// AND WHETHER IT WAS MADE BY A TICK OF A BLEED OR A POISON, the Shadow tree's slice S6 (2026-12-20), as the one
	// above.
	case C::KillingBlowWasBleedOrPoison:
		return EOn::TheBlowOrSkill;

	// WHETHER THE KILL BEING ACTED ON WAS AN EXECUTE, the Death trees' slice C4d1 (2026-11-25): a fact of the kill in
	// hand, as the one above, set only while the player's kill handler pays for and acts on it.
	case C::KillWasAnExecute:
		return EOn::TheBlowOrSkill;

	// THE STRUCK OR SLAIN CREATURE'S RARITY RUNG, the Death trees of 2026-11-24: a fact of the target in hand, after
	// `TargetCarriesYourCurse`.
	case C::TargetRarityAtLeast:
	case C::TargetRarityIs:
		return EOn::TheBlowOrSkill;

	// WHETHER THE STRUCK CHARACTER HAS SET OFF A TRAP OF THE ASKER'S, the Saboteur's device conditions of 2026-11-25: a
	// fact of the target in hand, after `TargetCarriesYourCurse`.
	case C::TargetNotYetTriggeredYourTrap:
		return EOn::TheBlowOrSkill;
	}

	// ONLY A CONDITION MISSING ABOVE GETS HERE. `Time` makes a caching reader
	// ask again on its timer, which is late rather than never.
	UE_LOG(LogCataclysm, Error,
		   TEXT("WhatConditionDependsOn: condition %d is not classified; "
				"treating it as depending on time."),
		   static_cast<int32>(Condition));
	return EOn::Time;
}

bool UCataclysmStatPipeline::ScaleNamed(const FString& Name,
										ECataclysmStatScale& OutScale)
{
	for (const FNamedStatScale& Each : NamedStatScales)
	{
		if (Name.Equals(Each.Name, ESearchCase::IgnoreCase))
		{
			OutScale = Each.Scale;
			return true;
		}
	}
	return false;
}

bool UCataclysmStatPipeline::ConditionHolds(ECataclysmStatCondition Condition,
										   float Value,
										   const FCataclysmStatConditions& State,
										   float ReachMetres)
{
	switch (Condition)
	{
	case ECataclysmStatCondition::Always:
		return true;

	case ECataclysmStatCondition::HealthAtOrBelowPercent:
		// AN UNKNOWN STATE REFUSES. A caller with no character in hand -- the
		// character sheet, or a test passing plain numbers -- must not be handed
		// a bonus that depends on where the character's health is. Issue #959.
		//
		// AT OR BELOW, NOT BELOW. The seven nodes that take this predicate are
		// all written "While at or below 20% health", so a character sitting
		// exactly on the number gets the bonus.
		//
		// THIS COMMENT USED TO SAY EVERY NODE STATING A HEALTH THRESHOLD WAS
		// WRITTEN THAT WAY, and issue #1051 is where that stopped being true.
		// The Final Vow's first option says "While below 20% health" and takes
		// the predicate below instead. A comment claiming a shape is universal
		// is read as a reason not to look for the exception.
		return State.HealthPercent >= 0.0f && State.HealthPercent <= Value;

	case ECataclysmStatCondition::HealthBelowPercent:
		// STRICTLY BELOW, WHICH IS THE WHOLE DIFFERENCE FROM THE PREDICATE
		// ABOVE. Issue #1051. A character on exactly 20% health gets nothing
		// from The Last Drop and does get the bonus from every "at or below 20%"
		// node, which is what the two sentences say.
		//
		// AN UNKNOWN STATE REFUSES, the same as above and for the same reason.
		// Note that this cannot be folded into the comparison the way "at or
		// below" nearly could: an unknown health reads -1, which IS strictly
		// below every threshold, so dropping the first half here would hand the
		// bonus to the character sheet and to every caller with no character.
		return State.HealthPercent >= 0.0f && State.HealthPercent < Value;

	case ECataclysmStatCondition::HealthAbovePercent:
		// STRICTLY ABOVE, AND THE ONLY HEALTH PREDICATE THAT POINTS UPWARDS.
		// Issue #1070. Ceaseless Penance reads "while you are above 50% health",
		// so a character sitting exactly on half health is not above it and its
		// debuffs expire normally.
		//
		// AN UNKNOWN STATE REFUSES, and the guard is written out rather than
		// left to the comparison. An unknown health reads -1, which is not above
		// any threshold, so the second half alone would already answer no -- by
		// accident. The character sheet has to be refused on purpose, the same
		// way the two predicates above refuse it.
		return State.HealthPercent >= 0.0f && State.HealthPercent > Value;

	case ECataclysmStatCondition::HealthAtOrAbovePercent:
		// AT OR ABOVE, WHICH IS THE WHOLE DIFFERENCE FROM THE PREDICATE ABOVE.
		// Issues #1653 and #41. "Your ultimate ability cannot be used unless you
		// are below 50% HP" locks the skill at exactly half health, where
		// `HealthAbovePercent` would release it.
		//
		// AN UNKNOWN STATE REFUSES, the same as the three above. An unknown
		// health reads -1, which is not at or above any threshold the validator
		// allows, so the comparison alone would already answer no -- by accident,
		// exactly as `HealthAbovePercent` says of itself, and only while the
		// 0-to-100 bound holds.
		//
		// MEASURED, BECAUSE THE FIRST VERSION OF THIS COMMENT CLAIMED THE
		// OPPOSITE. With a reading of -1 the comparison alone answers yes for
		// `HealthAtOrBelowPercent` and `HealthBelowPercent` at every allowed
		// threshold, and no for both upward predicates. So the guard changes an
		// answer for the two that point down and for neither that points up. It
		// is written out in all four so that none depends on a bound enforced in
		// another function.
		return State.HealthPercent >= 0.0f && State.HealthPercent >= Value;

	case ECataclysmStatCondition::WithinSecondsOfHealthCost:
		// A NEGATIVE READING IS "NEVER PAID ONE, OR NOT KNOWN", and both answer
		// no, so they do not have to be told apart. Issue #962.
		//
		// THE WINDOW INCLUDES ITS LAST INSTANT, matching "at or below" above. A
		// node saying "for 2 seconds after" covers the moment exactly two
		// seconds later, which no player can time and which keeps the two
		// predicates from disagreeing about their own boundaries.
		return State.SecondsSinceHealthCost >= 0.0f
			&& State.SecondsSinceHealthCost <= Value;

	case ECataclysmStatCondition::WithinSecondsOfChargeSkill:
		// THE SAME TWO RULES AS THE WINDOW ABOVE: a negative reading means
		// never or not known, and the window includes its last instant.
		// Issue #1826.
		return State.SecondsSinceChargeSkill >= 0.0f
			&& State.SecondsSinceChargeSkill <= Value;

	case ECataclysmStatCondition::WithinSecondsOfBasicAttack:
		// The same two rules again. Issue #1826.
		return State.SecondsSinceBasicAttack >= 0.0f
			&& State.SecondsSinceBasicAttack <= Value;

	case ECataclysmStatCondition::WithinSecondsOfBlock:
		// The same two rules again. Issue #1826.
		return State.SecondsSinceBlock >= 0.0f
			&& State.SecondsSinceBlock <= Value;

	case ECataclysmStatCondition::WithinSecondsOfSummon:
		// The same two rules again. Issue #1815.
		return State.SecondsSinceSummon >= 0.0f
			&& State.SecondsSinceSummon <= Value;

	case ECataclysmStatCondition::WithinSecondsOfEvade:
		// The same two rules again. Issue #1815.
		return State.SecondsSinceEvade >= 0.0f
			&& State.SecondsSinceEvade <= Value;

	case ECataclysmStatCondition::WithinSecondsOfHitTaken:
		// The same two rules again. Issue #1815.
		return State.SecondsSinceHitTaken >= 0.0f
			&& State.SecondsSinceHitTaken <= Value;

	case ECataclysmStatCondition::TwoHitsTakenWithinSeconds:
		// The same two rules, on the gap between the last two hits. The War trees' engine slice E2 (Counter Stance).
		return State.SecondsBetweenLastTwoHitsTaken >= 0.0f
			&& State.SecondsBetweenLastTwoHitsTaken <= Value;

	case ECataclysmStatCondition::WithinSecondsOfClassResourceFull:
		// The same two rules again. Issue #1815.
		return State.SecondsSinceClassResourceFull >= 0.0f
			&& State.SecondsSinceClassResourceFull <= Value;

	case ECataclysmStatCondition::WithinSecondsOfClassResourceEmpty:
		// The same two rules again. Issue #1815.
		return State.SecondsSinceClassResourceEmpty >= 0.0f
			&& State.SecondsSinceClassResourceEmpty <= Value;

	case ECataclysmStatCondition::WithinSecondsOfStrikingABoss:
		// The same two rules again, and the same reason for the first: a
		// character that has never struck a Boss reads -1, which is at or
		// within every threshold a sheet may write.
		//
		// THE ONLY CLOCK HERE THAT TURNS ON WHAT WAS STRUCK. The stamp is made
		// on whoever the blow belongs to, which
		// `UCataclysmCombatEvents::AttackerOf` decides once for the whole game,
		// so nothing in this file has to know about minions or Conduit.
		return State.SecondsSinceStruckABoss >= 0.0f
			&& State.SecondsSinceStruckABoss <= Value;

	case ECataclysmStatCondition::WithinSecondsOfSupportSkill:
		// The same two rules as every clock. Issue #1815.
		return State.SecondsSinceSupportSkill >= 0.0f
			&& State.SecondsSinceSupportSkill <= Value;

	case ECataclysmStatCondition::WithinSecondsOfMovementSkill:
		// The same two rules as every clock. Issue #1815.
		return State.SecondsSinceMovementSkill >= 0.0f
			&& State.SecondsSinceMovementSkill <= Value;

	case ECataclysmStatCondition::WithinSecondsOfSpell:
		// The same two rules as every clock. Issue #1815.
		return State.SecondsSinceSpell >= 0.0f
			&& State.SecondsSinceSpell <= Value;

	case ECataclysmStatCondition::WithinSecondsOfMeleeHitTaken:
		// The same two rules as every clock. Issue #1815.
		return State.SecondsSinceMeleeHitTaken >= 0.0f
			&& State.SecondsSinceMeleeHitTaken <= Value;

	case ECataclysmStatCondition::WithinSecondsOfCrowdControl:
		// The same two rules as every clock. Issue #1815.
		return State.SecondsSinceCrowdControl >= 0.0f
			&& State.SecondsSinceCrowdControl <= Value;

	case ECataclysmStatCondition::WithinSecondsOfEnemyMoved:
		// The same two rules as every clock.
		return State.SecondsSinceEnemyMoved >= 0.0f
			&& State.SecondsSinceEnemyMoved <= Value;

	case ECataclysmStatCondition::WithinSecondsOfEnemyEaten:
		// The same two rules as every clock.
		return State.SecondsSinceEnemyEaten >= 0.0f
			&& State.SecondsSinceEnemyEaten <= Value;

	case ECataclysmStatCondition::WithinSecondsOfEliteEaten:
		// The same two rules as every clock.
		return State.SecondsSinceEliteEaten >= 0.0f
			&& State.SecondsSinceEliteEaten <= Value;

	case ECataclysmStatCondition::WithinSecondsOfMealDigested:
		// The same two rules as every clock.
		return State.SecondsSinceMealDigested >= 0.0f
			&& State.SecondsSinceMealDigested <= Value;

	case ECataclysmStatCondition::MealsHeldAtLeast:
		return static_cast<float>(State.MealsHeld) >= Value;

	case ECataclysmStatCondition::BellyEmpty:
		return State.MealsHeld <= 0;

	case ECataclysmStatCondition::OpponentHealthBelowPercent:
		// STRICTLY BELOW, as `TargetHealthBelowPercent` is; not known refuses.
		return State.Blow.OpponentHealthPercent >= 0.0f
			&& State.Blow.OpponentHealthPercent < Value;

	case ECataclysmStatCondition::SkillHealthCostAbovePercent:
		// STRICTLY ABOVE, WHICH IS THE OPPOSITE BOUNDARY FROM EVERY OTHER
		// PREDICATE HERE, and it is read straight off the design's own words:
		// "A skill whose health cost is above 10% of your maximum health".
		// Issue #983.
		//
		// THE BOUNDARY IS REACHABLE RATHER THAN THEORETICAL. Deeper Cuts at its
		// full ten points adds exactly 10% of maximum health to every skill, so
		// a character with that node and no skill of its own cost sits precisely
		// on the number. Copying the "at or below" form from the neighbouring
		// case would hand that character the bonus the design withholds.
		//
		// A NEGATIVE READING IS "NO SKILL IN HAND" AND REFUSES, the same as
		// every other unknown here. It cannot be confused with a real answer:
		// a cost is never negative, and a threshold is never below zero.
		return State.SkillHealthCostPercent >= 0.0f
			&& State.SkillHealthCostPercent > Value;

	case ECataclysmStatCondition::WhileUnderDamageOverTime:
		// NO THRESHOLD, SO `Value` IS NOT READ. Ruled 2026-10-07. This asks
		// whether the character is carrying a kind of effect, and the kind is the
		// enumerator. `tools/generate_datatables.py` refuses to write a value on
		// a row carrying this, so ignoring it here cannot hide one.
		//
		// NOTHING TO REFUSE AS UNKNOWN, WHICH IS WHY THERE IS NO NEGATIVE GUARD.
		// A caller with no character in hand is not under damage over time and
		// neither is an unhurt character, and a bonus that applies while under
		// one is correctly withheld from both. The readings above need the
		// distinction because a health percentage of zero is a corpse and an
		// unknown one is the character sheet; there is no such pair here.
		//
		// Read on the character itself; `TargetCarriesADot` below asks the same
		// of the character struck.
		return State.bIsUnderDamageOverTime;

	case ECataclysmStatCondition::WhileChannelling:
		// NO THRESHOLD, SO `Value` IS NOT READ, and nothing to refuse as unknown,
		// for the reasons `WhileUnderDamageOverTime` gives above. Ruled 2026-10-08. The
		// field is written in one place, `CurrentConditions`, from the count of
		// channelled skills the character's ability system keeps.
		return State.bIsChannelling;

	case ECataclysmStatCondition::ClassResourceAtMaximum:
		// NO THRESHOLD, SO `Value` IS NOT READ, the same as the predicate above.
		// Issue #1026. "While your Fervour is at maximum" names the top of the
		// bar rather than a number, and the tool refuses a value on a row
		// carrying this.
		//
		// BOTH READINGS HAVE TO BE KNOWN, AND THAT IS WHAT REFUSES AN ENEMY. An
		// ability system with no class resource attribute set leaves both
		// negative, and every pool asking whether it is full has to tell "there
		// is no bar" apart from "the bar is empty": an unknown pair would
		// otherwise compare -1 against -1 and answer yes, handing every enemy in
		// the game a bonus written for a full Masochist.
		//
		// THE POOLS THAT ASK IT ARE THIS ONE, `ClassResourceAbovePercent` AND
		// `EnergyShieldAtMaximum` BELOW. `EnergyShieldAboveZero` deliberately
		// does NOT: its threshold is a fixed zero rather than one a sheet
		// writes, so an unknown reading of -1 refuses by the comparison itself
		// and a separate clause would be dead code. Its own comment says so.
		// A third belongs on that list rather than in a fresh claim about which
		// place is the only one. This sentence read "this is the one place"
		// while that was true, and adding the second pool is what made it false
		// -- with nothing able to notice, because it is prose no test reads and
		// a reviewer comparing the two conditions sees two matching comments
		// rather than one gone stale.
		//
		// A MAXIMUM OF NOTHING REFUSES TOO. A pool that cannot hold anything is
		// not at its maximum in any sense a node means, and answering yes would
		// give the bonus to a character that has never generated a point.
		//
		// AND THE TOP IS THE MAXIMUM LESS WHAT MINIONS HOLD BACK. Ruled by the
		// coordinating session on 2026-11-25 (the Death trees' slice C). Every
		// gain stops there, so a character with a minion out never reached the
		// gross maximum and this never held for it. A reserve taking the whole
		// pool leaves nothing to fill, which refuses, as a maximum of nothing
		// does. The full-bar crossing in `ACataclysmPlayerCharacter::
		// OnClassResourceChanged` applies the same rule.
		{
			const float Fillable =
				State.ClassResourceMaximum - FMath::Max(0.0f, State.ClassResourceReserved);
			return State.ClassResourceHeld >= 0.0f
				&& State.ClassResourceMaximum > 0.0f
				&& Fillable > 0.0f
				&& State.ClassResourceHeld >= Fillable;
		}

	case ECataclysmStatCondition::EnergyShieldAtMaximum:
		// NO THRESHOLD, SO `Value` IS NOT READ, the same as the predicate above.
		// Issue #1515. Cold Reading is the node: "+2% increased Spell Damage per
		// point while your Energy Shield is full."
		//
		// THE SAME THREE CLAUSES AS THE CLASS RESOURCE ABOVE, IN THE SAME ORDER.
		// The reading has to be known, the bar has to be able to hold something,
		// and then the shield has to be at the top of it.
		//
		// THE FIRST CLAUSE IS REDUNDANT TODAY AND IS KEPT ANYWAY. Say so rather
		// than let a reader assume all three do work. `CurrentConditions` writes
		// both readings together inside one block or writes neither, so a shield
		// reading below zero always comes with a maximum below zero -- and the
		// middle clause refuses that already. Whenever the middle clause passes,
		// the first has passed too. It cannot be broken in a way any test
		// distinguishes, and no guard proof for it exists, because there is no
		// reachable state where it is the clause doing the refusing.
		//
		// IT IS KEPT FOR TWO REASONS. `ClassResourceAtMaximum` above carries the
		// identical redundancy for the identical reason, and a reader comparing
		// the two should find the same shape rather than wonder which is wrong.
		// And the redundancy is a property of the FILL, not of this predicate: a
		// future fill that wrote the maximum from one attribute set and the
		// shield from another would make the two readings disagree about being
		// known, and this clause is what would refuse the half-read state.
		//
		// THE MIDDLE CLAUSE CARRIES MORE WEIGHT HERE THAN IT DOES ABOVE. Only
		// the Ritualist has a `max_energy_shield` line in
		// `game/Data/ClassStats.csv`, so a maximum of zero is the ordinary state
		// of every other class and every enemy rather than a corner case, and
		// each of them holds zero of zero. Without this clause all of them would
		// satisfy a node written for a full shield.
		//
		// GREATER-OR-EQUAL RATHER THAN EQUAL, AND THE DIFFERENCE IS REACHABLE IN
		// ORDINARY PLAY RATHER THAN DEFENSIVE. `UCataclysmVitalAttributeSet`
		// clamps the shield to its maximum whenever the SHIELD changes -- in
		// `PreAttributeChange`, in `PostGameplayEffectExecute`, and where a blow
		// is absorbed -- and never when the MAXIMUM changes. There is no
		// proportional adjustment on the maximum the way some attribute sets
		// carry one. So lowering `MaxEnergyShield` leaves the current shield
		// standing above it: raise the maximum, fill the shield, lower the
		// maximum, and the character holds more shield than its bar now has.
		// Any effect or item that grants maximum energy shield and then ends
		// produces exactly that.
		//
		// SUCH A CHARACTER IS FULL, AND `==` WOULD ANSWER NO. Its shield is at
		// the top of its bar and over it, which is what the node's sentence
		// means by full, so the test that pins this writes the state the way the
		// game reaches it rather than by writing a raw number.
		return State.EnergyShieldHeld >= 0.0f
			&& State.EnergyShieldMaximum > 0.0f
			&& State.EnergyShieldHeld >= State.EnergyShieldMaximum;

	case ECataclysmStatCondition::HitIsMeleeAttack:
		// NO THRESHOLD, SO `Value` IS NOT READ, and nothing to refuse as unknown.
		// Issue #666. A caller with no blow in hand leaves every fact false, and
		// a bonus for being hit in melee is correctly withheld from it, the same
		// argument `WhileUnderDamageOverTime` makes. An attack is a hit that is not a spell.
		return State.Blow.bIsMelee && !State.Blow.bIsSpell;

	case ECataclysmStatCondition::HitIsRangedAttack:
		// THE SAME TWO RULES AS ABOVE. A projectile has already been counted as
		// ranged where the blow was built, so this reads one fact rather than two.
		return State.Blow.bIsRanged && !State.Blow.bIsSpell;

	case ECataclysmStatCondition::HitIsSpell:
		return State.Blow.bIsSpell;

	case ECataclysmStatCondition::OpponentIsBoss:
		return State.Blow.bOpponentIsBoss;

	case ECataclysmStatCondition::OpponentIsStaggered:
		// THE SAME TWO RULES AS THE BLOW PREDICATES ABOVE. Issue #45. A caller
		// with no blow in hand leaves this false, and a drawback that costs the
		// character something only while its attacker is staggered is correctly
		// withheld from a character sheet that has no attacker at all.
		return State.Blow.bOpponentIsStaggered;

	case ECataclysmStatCondition::OpponentIsCrowdControlled:
		// THE SAME TWO RULES AS THE CASE ABOVE. Issue #1686. A caller with no
		// blow in hand, and a damage over time tick, leave this false.
		return State.Blow.bOpponentIsCrowdControlled;

	case ECataclysmStatCondition::MeleeHitWhileMoving:
		// BOTH HALVES, EACH EXACTLY AS ITS OWN CONDITION READS IT. Issue #1686,
		// ruled on #1697. A caller with no blow, or no character in motion,
		// refuses, for the reasons those two give.
		return State.Blow.bIsMelee && !State.Blow.bIsSpell && State.bIsMoving;

	case ECataclysmStatCondition::TargetIsStaggered:
		// THE MIRROR OF THE CASE ABOVE, READING A DIFFERENT FIELD, and that is the
		// whole safeguard. `Blow` is filled only on the defender's damage taken
		// lookup and `bTargetIsStaggered` only on the attacker's own lookups, so a
		// row carrying the wrong one of this pair reads a field nothing filled and
		// grants nothing. It cannot read the staggered state of the character at
		// the other end of the blow and quietly answer with it.
		//
		// FALSE IS ALSO "NO TARGET IN HAND", and both meanings refuse together. A
		// character sheet built with no blow and no target answers false here, so
		// a bonus conditioned on a staggered target is correctly withheld from it.
		return State.bTargetIsStaggered;

	case ECataclysmStatCondition::TargetStandsInYourZone:
		// FILLED ONLY WHEN A ROW ASKS, by `WithTargetState`. Ruled 2026-10-06. False is also "no target in
		// hand" and "nothing asked", and all refuse together.
		return State.bTargetStandsInYourZone;

	case ECataclysmStatCondition::TargetIsBoss:
		// THE MIRROR OF `OpponentIsBoss`, READING A DIFFERENT FIELD, for exactly
		// the reason the staggered pair above gives. `Blow.bOpponentIsBoss` is
		// filled from `Hit.bFromBoss` on the defender's damage taken lookup and
		// answers "a boss hit me"; this one is filled from the target on the
		// attacker's own lookup and answers "I am hitting a boss". A row carrying
		// the wrong half of the pair reads a field nothing filled and grants
		// nothing. Issue #1815.
		//
		// FALSE IS ALSO "NO TARGET IN HAND" OR "NOTHING ASKED", and all three
		// meanings refuse together, which is the safe direction: a bonus meant
		// for bosses that fails to read grants nothing rather than applying to
		// every character in the game.
		return State.bTargetIsBossKnown && State.bTargetIsBoss;

	case ECataclysmStatCondition::TargetIsNotBoss:
		// NOT THE PLAIN NEGATION OF THE CASE ABOVE, and that is deliberate.
		// Issue #1815. Both halves ask `bTargetIsBossKnown` first, so both
		// refuse when nothing read the target. Written as `!bTargetIsBoss`
		// alone this would answer TRUE for a character sheet with no target in
		// hand, and for every lookup whose rows asked about something else, so
		// "you deal less damage to non-Boss enemies" would apply to bosses,
		// to sheets, and to blows with no target at all.
		//
		// THREE STATES, NOT TWO: a boss, not a boss, and nothing looked at. One
		// flag cannot carry three, which is why there are two.
		return State.bTargetIsBossKnown && !State.bTargetIsBoss;

	case ECataclysmStatCondition::TargetNotYetStruckByYou:
		// Issue #1815. Known first, as for every target reading, so a lookup
		// with no target in hand refuses rather than finding everyone unstruck.
		return State.bTargetStrikeHistoryKnown && !State.bTargetStruckByYou;

	case ECataclysmStatCondition::TargetNotYetCritByYou:
		// Issue #1815. The same rule, counting critical strikes only.
		return State.bTargetStrikeHistoryKnown && !State.bTargetCritByYou;

	case ECataclysmStatCondition::WieldingTwoHandedWeapon:
		// TWO HANDS BY THE BASE ROW'S OWN COLUMN, and nothing else. Issue #1515.
		// An unknown reading is -1, so a missing weapon, table or row refuses
		// rather than being guessed either way.
		return State.WeaponHands == 2;

	case ECataclysmStatCondition::DualWielding:
		// TWO ITEMS IN THE WEAPON SLOTS, a shield among them. The Berserker's states, 2026-11-25. -1 is "no equipment"
		// and refuses.
		return State.WeaponsWorn == 2;

	case ECataclysmStatCondition::HoldingShield:
		// A SHIELD IN EITHER WEAPON SLOT. The War trees' slice E1 (2026-11-27). -1 is "no equipment" and refuses.
		return State.ShieldsHeld > 0;

	case ECataclysmStatCondition::NotHoldingShield:
		// NONE IN EITHER, AND NOT UNKNOWN: -1 refuses here too, so a character with no equipment is neither.
		return State.ShieldsHeld == 0;

	case ECataclysmStatCondition::AttackAtFullFervour:
		// THE SNAPSHOT `BeginAttackOn` TOOK. The War trees' slice E1 (2026-11-27).
		return State.bAttackBeganAtFullFervour;

	case ECataclysmStatCondition::HitIsCritical:
		// 1 IS A CRITICAL HIT IN HAND; -1, NO HIT, REFUSES. The War trees' slice E1 (2026-11-27).
		return State.HitInHandCritical == 1;

	case ECataclysmStatCondition::HitIsNotCritical:
		// 0 IS A HIT IN HAND THAT WAS NOT CRITICAL; -1 REFUSES HERE TOO.
		return State.HitInHandCritical == 0;

	case ECataclysmStatCondition::WhileCrowdControlled:
		// THE READING `CurrentConditions` TOOK. The War trees' slice E1 (2026-11-27).
		return State.bSelfCrowdControlled;

	case ECataclysmStatCondition::LeechingLife:
		// THE READING `CurrentConditions` TOOK. The Berserker tree edit, 2026-12-21.
		return State.bLeechingLife;

	case ECataclysmStatCondition::HitTakenWasUnblocked:
		// 0 IS A HIT TAKEN IN HAND THAT WAS NOT BLOCKED; -1, NONE, REFUSES. The War trees' engine slice E2.
		return State.HitTakenBlocked == 0;

	case ECataclysmStatCondition::GadgetReprievedBelowFullHealth:
		// SAVED BY JURY RIGGED AND BELOW FULL HEALTH; NO GADGET NAMED REFUSES. The War trees' window 2.
		return State.bGadgetReprieved && State.GadgetHealthPercent >= 0.0f && State.GadgetHealthPercent < 100.0f;

	case ECataclysmStatCondition::GadgetFellBelowQuarterWithinSeconds:
		// THE SAME TWO RULES AS EVERY WINDOW: never fallen, or no gadget named, refuses. The War trees' window 2.
		return State.SecondsSinceGadgetFellBelowQuarter >= 0.0f && State.SecondsSinceGadgetFellBelowQuarter <= Value;

	case ECataclysmStatCondition::TargetCarriesBleed:
		// THE SAME WALK AS THE VOID SPLINTER'S, ON THE BLEED'S TAG. The War trees' slice E1 (2026-11-27).
		// `HasTagExact`, for the reason given there: `Keyword.DoT` itself must not count.
		return State.TargetDebuffs.HasTagExact(UCataclysmDebuffs::BleedTag());

	case ECataclysmStatCondition::InWrath:
		// THE STATE THE ABILITY SYSTEM COMPONENT HOLDS. The Berserker's states, 2026-11-25.
		return State.bInWrath;

	case ECataclysmStatCondition::DualWieldingOutsideFrenzy:
		// TWO ITEMS IN THE WEAPON SLOTS AND NOT IN FRENZY, the War trees' engine slice E2 (2026-11-27). -1, no equipment,
		// refuses as `DualWielding` does.
		return State.WeaponsWorn == 2 && !State.bInFrenzy;

	case ECataclysmStatCondition::InFrenzy:
		return State.bInFrenzy;

	// THE SABOTEUR'S DEVICE CONDITIONS, 2026-11-25. Each refuses an unknown reading: no gadget (-1), no gadget struck
	// (-1), no record read.
	case ECataclysmStatCondition::OwnGadgetWithinMetres:
		return State.MetresToNearestOwnGadget >= 0.0f && State.MetresToNearestOwnGadget <= Value;

	case ECataclysmStatCondition::TargetNotYetTriggeredYourTrap:
		return State.bTargetTrapHistoryKnown && !State.bTargetTriggeredAnotherTrapOfYours;

	case ECataclysmStatCondition::WithinSecondsOfGadgetStruck:
		return State.SecondsSinceGadgetStruck >= 0.0f && State.SecondsSinceGadgetStruck <= Value;

	case ECataclysmStatCondition::TargetDamagedByYouWithinSeconds:
		// Issue #1515. Known first, as above, then the two rules of every
		// clock: never reads -1 and refuses, and the window is inclusive.
		return State.bTargetStrikeHistoryKnown
			&& State.SecondsSinceStruckByYou >= 0.0f
			&& State.SecondsSinceStruckByYou <= Value;

	case ECataclysmStatCondition::TargetNearYourKillWithinSeconds:
		// THE DEATH TREES' SLICE C4c2 (2026-11-25), GRIM WAKE: the target stood within reach of a kill of the asker's
		// at most `Value` seconds ago. Never read, -1, refuses; the window is inclusive, as every clock's is.
		return State.SecondsSinceNearYourKill >= 0.0f && State.SecondsSinceNearYourKill <= Value;

	case ECataclysmStatCondition::TargetNeighboursAtLeast:
		// THE SINGULARITY'S TREE, STAGE 2 (2026-12-21). NOUGHT NEVER HOLDS, so a target nobody read refuses whatever the
		// row's figure is.
		return State.TargetNeighbours > 0 && static_cast<float>(State.TargetNeighbours) >= Value;

	case ECataclysmStatCondition::TargetStandsAlone:
		return State.bTargetStandsAlone;

	case ECataclysmStatCondition::TargetInInnerHalfOfArea:
		return State.bTargetInInnerHalfOfArea;

	case ECataclysmStatCondition::TargetCannotMove:
		return State.bTargetCannotMove;

	// THE AVATAR OF MADNESS, 2026-12-22. Every reading's "no" and "never" refuses, and so does a target nobody read; each
	// window includes its last instant, as every clock's does.
	case ECataclysmStatCondition::TargetIsMadOrFrightened:
		return State.bTargetIsMad || State.bTargetIsFrightened;

	case ECataclysmStatCondition::TargetIsFrightened:
		return State.bTargetIsFrightened;

	case ECataclysmStatCondition::OpponentIsMad:
		return State.Blow.bOpponentIsMad;

	case ECataclysmStatCondition::TargetStruckByAnEnemyWithinSeconds:
		return State.SecondsSinceTargetStruckByAnEnemy >= 0.0f && State.SecondsSinceTargetStruckByAnEnemy <= Value;

	case ECataclysmStatCondition::OpponentStruckByAnEnemyWithinSeconds:
		return State.Blow.SecondsSinceOpponentStruckByAnEnemy >= 0.0f
			&& State.Blow.SecondsSinceOpponentStruckByAnEnemy <= Value;

	case ECataclysmStatCondition::TargetMadnessOrFearEndedWithinSeconds:
		return State.SecondsSinceTargetMadnessEnded >= 0.0f && State.SecondsSinceTargetMadnessEnded <= Value;

	case ECataclysmStatCondition::WithinSecondsOfEnemyMaddened:
		return State.SecondsSinceEnemyMaddened >= 0.0f && State.SecondsSinceEnemyMaddened <= Value;

	case ECataclysmStatCondition::NotHitForSeconds:
		// NEGATIVE IS "NEVER HIT", which is not hit in the last seconds either.
		return State.SecondsSinceHitTaken < 0.0f || State.SecondsSinceHitTaken >= Value;

	case ECataclysmStatCondition::MadEnemyNear:
		return State.MadEnemiesNear > 0;

	case ECataclysmStatCondition::TargetHasAnotherEnemyWithinMetres:
		return State.NearestOtherEnemyToTargetMetres >= 0.0f && State.NearestOtherEnemyToTargetMetres <= Value;

	case ECataclysmStatCondition::TargetCarriesCripple:
		// THE EXPLICIT TAG AND NOT AN IMPLIED PARENT. Issue #1515.
		// `UCataclysmDebuffs::TagsOnActor` fills this with what was really
		// applied, one entry per effect, and `HasTagExact` compares those.
		// `HasTag` would also answer yes to a child tag nobody applied, the day
		// the Debuffs branch grows one.
		//
		// AN INVALID TAG REFUSES RATHER THAN MATCHING EVERYTHING. The vocabulary
		// is generated from the workbook, so an effect removed from the sheet
		// leaves `CrippleTag` invalid; `HasTagExact` on an invalid tag is false,
		// which withholds the bonus instead of granting it unconditionally.
		//
		// AN EMPTY CONTAINER REFUSES, AND IT HAS THREE MEANINGS. No target in
		// hand, a target carrying nothing, or no row in this lookup asking about
		// an ailment so the walk was skipped. All three mean no bonus.
		return State.TargetDebuffs.HasTagExact(UCataclysmDebuffs::CrippleTag());

	case ECataclysmStatCondition::TargetCarriesCrippleAndWeaken:
		// BOTH, WHICH IS WHY THIS IS ONE CONDITION AND NOT TWO ROWS. Issue
		// #1515. `Accumulate` sums increases, so a row per ailment would pay on
		// either and pay twice on both; `Ravager_basic_c_c1` Nothing Left In Them
		// pays on both and not otherwise, and a modifier carries one condition.
		return State.TargetDebuffs.HasTagExact(UCataclysmDebuffs::CrippleTag())
			&& State.TargetDebuffs.HasTagExact(UCataclysmDebuffs::WeakenTag());

	case ECataclysmStatCondition::TargetCarriesVoidSplinter:
		// THE SAME WALK AS CRIPPLE ABOVE, READING A TAG ON A DIFFERENT BRANCH.
		// Issue #1642. A void splinter is `Keyword.DoT.VoidSplinter` rather than
		// `Status.Debuff.*`, because it deals damage over time; `DebuffRootNames`
		// names `Keyword.DoT` as a root, so `TagsOn` collects it and this reads
		// it exactly as the three conditions above read theirs.
		//
		// `HasTagExact` AND NOT `HasTag`, for the reason given above: the walk
		// stores one entry per effect, and asking inexactly would answer yes to
		// `Keyword.DoT` itself and pay on any damage over time at all. That is
		// not a hypothetical here -- six other ailments hang off the same
		// parent, so the loose form would make this condition mean "bleeding, or
		// poisoned, or burning, or ...".
		return State.TargetDebuffs.HasTagExact(
			UCataclysmDebuffs::VoidSplinterTag());

	case ECataclysmStatCondition::TargetCarriesAnyDebuff:
		// Issue #1815. Every entry is a debuff, because only debuffs are
		// collected; an unread target's container is empty and refuses.
		return !State.TargetDebuffs.IsEmpty();

	case ECataclysmStatCondition::TargetCarriesADot:
		// Issue #1815. `HasTag` AND NOT `HasTagExact`, ON PURPOSE: the entries
		// are the children (`Keyword.DoT.Bleed`), and the question is whether any
		// of them sits under the parent. The void splinter case above asks the
		// opposite question and says why it is exact.
		return State.TargetDebuffs.HasTag(UCataclysmDebuffs::DamageOverTimeTag());

	case ECataclysmStatCondition::CanCrippleOrWeaken:
		// THIS CHARACTER'S OWN CHANCES, NOT THE TARGET'S STATE. Issue #1718.
		// Spreading Hurt widens attacks that cripple or weaken, and an area of
		// effect shapes an attack before it lands, so the only knowable reading
		// is whether this character's attacks are ones that do.
		//
		// THE READING IS TAKEN IN `CurrentConditions` AND NOT HERE, the same as
		// every other fact about the character. The pipeline is handed facts and
		// judges them; it has no attribute set to ask.
		//
		// FALSE COVERS BOTH "NO CHANCE" AND "NOTHING TO READ", which is right
		// here and would be wrong for a threshold. A character with no combat
		// attribute set cannot apply either ailment any more than one with two
		// zeroes can, so there is no pair to tell apart -- unlike the health
		// readings above, where a percentage of zero is a corpse and an unknown
		// one is the character sheet.
		return State.bCanCrippleOrWeaken;

	case ECataclysmStatCondition::TargetHealthBelowPercent:
		// STRICTLY BELOW, so a target sitting exactly on the threshold is not
		// below it and earns nothing. Issue #1515. That is the whole reason this
		// is one name rather than a strict-and-inclusive pair: both node
		// sentences say "below".
		//
		// NEGATIVE IS "NOT READ" AND REFUSES, which covers no target in hand, a
		// target whose health cannot be read, and no row in this lookup asking.
		// A bonus granted on an unknown would be worth more than its sentence
		// says; the stagger ceiling refuses in the opposite direction for the
		// same reason, because it is a drawback. See the header.
		//
		// THE VALUE IS A PERCENTAGE OF THE TARGET'S OWN MAXIMUM, bounded 0 to
		// 100 by `ValidateModifier` below.
		return State.TargetHealthPercent >= 0.0f
			&& State.TargetHealthPercent < Value;

	case ECataclysmStatCondition::OpponentCarriesWeaken:
		// THE MIRROR OF THE TWO ABOVE, READING A DIFFERENT FIELD, and that is the
		// safeguard `OpponentIsStaggered` and `TargetIsStaggered` rely on. The
		// blow record is filled only on the defender's damage taken lookup and
		// `TargetDebuffs` only on the attacker's own lookups, so a row carrying
		// the wrong condition of this pair reads a field nothing filled and
		// grants nothing rather than reading the ailments on the character at the
		// other end of the blow.
		return State.Blow.OpponentDebuffs.HasTagExact(
			UCataclysmDebuffs::WeakenTag());

	case ECataclysmStatCondition::WhileMoving:
		// NO THRESHOLD, SO `Value` IS NOT READ. A caller with no character leaves
		// this false and is refused, the argument `WhileUnderDamageOverTime` makes.
		return State.bIsMoving;

	case ECataclysmStatCondition::WhileStationary:
		// THE OPPOSITE OF THE ABOVE WITHOUT BEING ITS NEGATION. A caller with no
		// character must be refused by both, so this asks for a character first:
		// a negative clock is no character to read.
		return State.SecondsSinceMoved >= 0.0f && !State.bIsMoving;

	case ECataclysmStatCondition::StationaryForSeconds:
		// AT LEAST THAT LONG, so three seconds of standing still meets a threshold
		// of three. A negative clock is no character to read and refuses.
		return State.SecondsSinceMoved >= 0.0f && State.SecondsSinceMoved >= Value;

	case ECataclysmStatCondition::PlayerStationaryForSeconds:
		// THE SAME, ON THE CHARACTER'S OWN CLOCK. The War trees' window 2 (Siege Mode).
		return State.PlayerSecondsSinceMoved >= 0.0f && State.PlayerSecondsSinceMoved >= Value;

	case ECataclysmStatCondition::NotAttackedForSeconds:
		// AT LEAST THAT LONG SINCE THE CHARACTER'S OWN ATTACK. Negative is no
		// character to read and refuses.
		return State.SecondsSinceOwnAttack >= 0.0f
			&& State.SecondsSinceOwnAttack >= Value;

	case ECataclysmStatCondition::InCombat:
		// Issue #1815. Negative is out of combat, or no character to read.
		return State.SecondsInCombat >= 0.0f;

	case ECataclysmStatCondition::InCombatForSeconds:
		// AT LEAST THAT LONG IN THE CURRENT COMBAT, the comparison
		// `StationaryForSeconds` makes. Ruled 2026-10-07. Negative is out of
		// combat, or no character to read, and refuses whatever the value.
		return State.SecondsInCombat >= 0.0f && State.SecondsInCombat >= Value;

	case ECataclysmStatCondition::ChannellingForUnderSeconds:
		// CHANNELLING, AND FOR STRICTLY LESS THAN THAT LONG. Ruled 2026-10-08:
		// "during the first 2 seconds" is under 2, so exactly 2 seconds in refuses
		// and a blow landing on the mark is whole. The other seconds conditions
		// compare AT LEAST; this one is a window that closes.
		//
		// `bIsChannelling` IS ASKED FIRST AND IS NOT REDUNDANT. A state built by
		// hand may hold seconds with the flag clear, and a character that is not
		// channelling holds nothing whatever that figure says. A negative reading
		// refuses as well, the way every unread clock does.
		return State.bIsChannelling && State.SecondsChannelling >= 0.0f
			&& State.SecondsChannelling < Value;

	case ECataclysmStatCondition::OutOfCombat:
		// Issue #1815. Its own reading rather than `!InCombat`, so a lookup with
		// no character in hand refuses both rather than granting this one.
		return State.SecondsOutOfCombat >= 0.0f;

	case ECataclysmStatCondition::OpponentBeyondMetres:
		// STRICTLY MORE THAN, BECAUSE THE NODE WRITES "more than". Standing
		// Apart reads "You take 25% less damage from enemies more than 6 metres
		// away from you", so a character standing at exactly 6 metres takes full
		// damage. The same boundary `SkillHealthCostAbovePercent` draws above.
		//
		// A NEGATIVE READING IS "NOT KNOWN" AND REFUSES, and unlike the health
		// readings this one really can be zero: two characters can stand on the
		// same spot, so zero is a real distance and cannot also mean "no
		// answer". A damage over time tick reports -1 deliberately, which is why
		// this grants nothing for a tick; `docs/DECISIONS.md` carries that
		// judgement.
		//
		// THE GUARD CANNOT BE FOLDED INTO THE COMPARISON, for the reason
		// `HealthAbovePercent` gives: -1 is below every threshold a sheet may
		// write, so it would refuse by accident rather than on purpose, and a
		// threshold of -2 would then pass. Saying it outright is what keeps this
		// correct whatever the sheet holds.
		return State.Blow.OpponentDistanceMetres >= 0.0f
			&& State.Blow.OpponentDistanceMetres > Value;

	case ECataclysmStatCondition::TargetWithinMetres:
		// AT OR WITHIN, BECAUSE BOTH ROWS WRITE "within 5 meters". A target
		// standing at exactly 5 metres IS within 5 metres and earns the bonus.
		// That is the OPPOSITE boundary from `OpponentBeyondMetres` directly
		// above, whose node writes "more than", and the two are next to each
		// other on purpose so the difference is read rather than assumed.
		//
		// A DIFFERENT FIELD FROM THE ONE ABOVE, AND THAT IS THE WHOLE SAFEGUARD.
		// The blow context is filled only on the defender's damage taken lookup;
		// `TargetDistanceMetres` is filled only on the attacker's own lookups. So
		// a row that used the wrong one of these two conditions reads -1 and
		// grants nothing, rather than reading a plausible number from the wrong
		// end of the blow.
		//
		// A NEGATIVE READING IS "NOT KNOWN" AND REFUSES, and zero is a real
		// distance here for the same reason it is above: two characters can stand
		// on one spot. So the guard cannot be folded into the comparison -- and
		// folding it would be worse here than above, because -1 is at or within
		// every threshold a sheet may write, so every row would hold on every
		// blow that knew nothing.
		//
		// A MINION'S BLOW REPORTS -1 DELIBERATELY, so this grants nothing for
		// one. `docs/DECISIONS.md` carries that with the genre sources behind it.
		return State.TargetDistanceMetres >= 0.0f
			&& State.TargetDistanceMetres <= Value;

	case ECataclysmStatCondition::EnemiesInReachAtLeast:
		// AT LEAST `Value` OF THEM, WITHIN THE ROW'S OWN REACH. Issue #1597.
		// "While an enemy is within 4 metres" is this with a value of one;
		// "while three or more enemies are within 4 metres" is the same
		// condition with three. One name serves both because the first is a
		// special case of the second.
		//
		// A VALUE BELOW ONE REFUSES RATHER THAN HOLDING ALWAYS. "At least
		// nought enemies" is true of an empty room, so a row whose count was
		// never authored would grant its bonus everywhere. Refusing makes
		// that visible as a row granting nothing instead of invisible as a
		// row granting everything. The generator refuses it on import; this
		// is what happens if one reaches the game anyway.
		return Value >= 1.0f
			&& static_cast<float>(EnemiesInReach(State, ReachMetres)) >= Value;

	case ECataclysmStatCondition::EnemiesStruckTogetherAtLeast:
		// AT LEAST `Value` ENEMIES STRUCK BY THE ATTACK IN HAND. Issue #1515.
		// Sundering's "three or more enemies at once" is this with three.
		//
		// A NEGATIVE COUNT IS NO ATTACK IN HAND AND REFUSES, and a value below
		// one refuses for the reason the reach condition above gives: "at
		// least nought enemies" would hold for every blow in the game.
		return Value >= 1.0f && State.EnemiesStruckTogether >= 0
			&& static_cast<float>(State.EnemiesStruckTogether) >= Value;

	case ECataclysmStatCondition::EnemiesStruckTogetherAtMost:
		// AT MOST `Value` ENEMIES STRUCK BY THE ATTACK IN HAND. Issue #1686.
		// "To a single target" is this with one.
		//
		// THE SAME TWO REFUSALS AS THE CASE ABOVE, AND HERE THEY MATTER MORE.
		// An unknown count is -1, which is "at most one" by arithmetic, so
		// without the second test every creature's blow and every character
		// sheet would carry the drawback.
		return Value >= 1.0f && State.EnemiesStruckTogether >= 0
			&& static_cast<float>(State.EnemiesStruckTogether) <= Value;

	case ECataclysmStatCondition::OpponentWithinMetres:
		// AT OR WITHIN, BECAUSE "WITHIN" IS INCLUSIVE. Issue #1981. "Nearby
		// enemies deal 10%-30% less damage to you" is the row, at 5 metres --
		// the one figure every near row in the game already uses, measured
		// rather than chosen. `TargetWithinMetres` draws the same boundary from
		// the same word, and `OpponentBeyondMetres` directly below reads THIS
		// SAME FIELD with the opposite one, because its node writes "more than".
		//
		// THE BLOW'S DISTANCE AND NOT THE ATTACKER-SIDE ONE. The blow context is
		// filled only on the defender's damage taken lookup, which is where a
		// row about enemies hitting you is asked, and `TargetDistanceMetres`
		// only on the attacker's own. A row using the wrong one reads -1 and
		// grants nothing rather than a plausible number from the wrong end.
		//
		// A NEGATIVE READING IS "NOT KNOWN" AND REFUSES, and zero is a real
		// distance because two characters can stand on one spot. The guard
		// cannot be folded into the comparison: -1 is at or within every
		// threshold a sheet may write, so folding it would let every blow that
		// knew nothing satisfy the row -- the trap `TargetWithinMetres` spells
		// out, and it is worse on this side of the pair than on the other.
		return State.Blow.OpponentDistanceMetres >= 0.0f
			&& State.Blow.OpponentDistanceMetres <= Value;

	case ECataclysmStatCondition::OpponentFirstStruckByYouSecondsAgo:
		// AT LEAST THAT LONG SINCE THIS CHARACTER'S FIRST BLOW GOT THROUGH TO
		// WHOEVER THREW THE BLOW IN HAND. Ruled 2026-10-12, for "Enemies that
		// survive more than 5 seconds after first being hit gain 20%-40%
		// increased damage". The comparison `InCombatForSeconds` and
		// `NotAttackedForSeconds` make, so exactly 5 seconds holds a value of 5.
		//
		// A NEGATIVE READING REFUSES AND IS ASKED OUTRIGHT: never struck, no blow
		// in hand, or a damage over time tick. It cannot be folded into the
		// comparison, because a row whose value is nought would then hold for
		// an opponent never struck.
		return State.Blow.SecondsSinceYouFirstStruckOpponent >= 0.0f
			&& State.Blow.SecondsSinceYouFirstStruckOpponent >= Value;

	case ECataclysmStatCondition::HitDealtIsNotSpell:
		// NEVER JUDGED HERE. Ruled 2026-10-17. An action row's condition, judged from its event's tags in
		// `UCataclysmAbilitySystemComponent::PoolActionAllowed` before this could be reached, and the generator refuses
		// it on every stat row. A modifier that reached here some other way is refused rather than granted on every
		// hit.
		return false;

	case ECataclysmStatCondition::TargetIsSilenced:
		// FILLED ONLY WHEN A ROW ASKS, by `WithTargetState`. Ruled 2026-10-17. False is also "no target in hand" and
		// "nothing asked", and all refuse together.
		return State.bTargetIsSilenced;

	case ECataclysmStatCondition::TargetIsMoving:
		// FILLED ONLY WHEN A ROW ASKS, by `WithTargetState`. Ruled 2026-10-23 (#2235). False is also "no target in
		// hand" and "nothing asked", and all refuse together.
		return State.bTargetIsMoving;

	case ECataclysmStatCondition::TargetCarriesYourCurse:
		// FILLED ONLY WHEN A ROW ASKS AND AN ASKER IS IN HAND, by `WithTargetState`. The demonic tree rework of
		// 2026-11-24. False is also "no target in hand", "no asker" and "nothing asked", and all refuse together.
		return State.bTargetCarriesYourCurse;

	case ECataclysmStatCondition::TargetCarriesYourPoisonOrBleed:
		// FILLED ONLY WHEN A ROW ASKS AND AN ASKER IS IN HAND, by `WithTargetState`, as the curse above is. The Death
		// trees' slice C4a (2026-11-25).
		return State.bTargetCarriesYourPoisonOrBleed;

	case ECataclysmStatCondition::KillingBlowWasAHit:
		// FILLED BY `CurrentConditions` FROM THE MARK THE KILL HANDLER SETS while it acts on a kill made by a hit, the
		// Death trees' slice C4c1 (2026-11-25). False outside such a kill, which refuses.
		return State.bKillingBlowWasAHit;

	case ECataclysmStatCondition::KillingBlowWasBleedOrPoison:
		// FILLED BY `CurrentConditions` FROM THE MARK THE KILL HANDLER SETS while it acts on a kill made by a tick of a
		// Bleed or a Poison, the Shadow tree's slice S6 (2026-12-20). False outside such a kill, which refuses.
		return State.bKillingBlowWasBleedOrPoison;

	case ECataclysmStatCondition::KillWasAnExecute:
		// FILLED BY `CurrentConditions` FROM THE MARK THE KILL HANDLER SETS while it pays for and acts on a kill made by
		// an execute, the Death trees' slice C4d1 (2026-11-25). False outside such a kill, which refuses.
		return State.bKillWasAnExecute;

	case ECataclysmStatCondition::WearingEnemyModifier:
	{
		// THE PLACE IN THE LIST, COUNTED FROM 1, as a whole number. The Death trees' slice C4d3 (2026-11-25).
		const int32 Place = FMath::RoundToInt(Value);
		return Place >= 1 && State.WornEnemyModifierPlaces.Contains(Place);
	}

	case ECataclysmStatCondition::NextHitIsCritical:
		// FILLED BY `CurrentConditions` FROM THE CHARGE, the Death trees' slice C6a (2026-11-25).
		return State.bHoldsNextHitCritical;

	// THE FOUR OF THE DEATH TREES' SLICE C6b1 (2026-11-25).
	case ECataclysmStatCondition::TargetStruckFromBehind:
		return State.bTargetStruckFromBehind;

	case ECataclysmStatCondition::TargetAtFullHealth:
		// NOT READ (negative) REFUSES; FULL IS THE WHOLE SHARE, a thousandth allowed for rounding.
		return State.TargetHealthPercent >= 0.0f && State.TargetHealthPercent >= 100.0f - 1.0e-3f;

	case ECataclysmStatCondition::TargetCarriesYourPoison:
		return State.bTargetCarriesYourPoison;

	case ECataclysmStatCondition::TargetBeyondMetres:
		// STRICTLY MORE THAN, "more than 4 metres", the boundary `OpponentBeyondMetres` keeps; not known refuses.
		return State.TargetDistanceMetres >= 0.0f && State.TargetDistanceMetres > Value;

	// THE TWO OF THE DEATH TREES' SLICE C6b2 (2026-11-25), each a clock: never reads -1 and refuses, and the window is
	// inclusive, as every clock's is.
	case ECataclysmStatCondition::WithinSecondsOfMovementSkillEnd:
		return State.SecondsSinceMovementSkillEnded >= 0.0f && State.SecondsSinceMovementSkillEnded <= Value;

	case ECataclysmStatCondition::TargetStruckByYourMovementSkillWithinSeconds:
		return State.SecondsSinceStruckByYourMovementSkill >= 0.0f
			&& State.SecondsSinceStruckByYourMovementSkill <= Value;

	// THE THREE OF THE DEATH TREES' SLICE C6b3 (2026-11-25).
	case ECataclysmStatCondition::OpponentRarityAtLeast:
		// THE ATTACKER'S RUNG, -1 REFUSING, the rung compared a whole number, as `TargetRarityAtLeast` compares it.
		return State.Blow.OpponentRarityStep >= 0 && State.Blow.OpponentRarityStep >= FMath::RoundToInt(Value);

	case ECataclysmStatCondition::EnemyOfRarityInReach:
	{
		// ANY ONE ENEMY OF THE RUNG WITHIN THE ROW'S OWN REACH. A row with no reach counts nobody.
		const int32 Rung = FMath::RoundToInt(Value);
		for (int32 Index = 0; Index < State.HostileRarityDistancesMetres.Num(); ++Index)
		{
			if (ReachMetres > 0.0f && State.HostileRarityDistancesMetres[Index] <= ReachMetres
				&& State.HostileRarityRungs.IsValidIndex(Index) && State.HostileRarityRungs[Index] >= Rung)
			{
				return true;
			}
		}
		return false;
	}

	case ECataclysmStatCondition::TargetRarityAtLeast:
		// FILLED ONLY WHEN A ROW ASKS, by `WithTargetState`. The Death trees of 2026-11-24. -1 is "not a creature",
		// "no target in hand" and "nothing asked", and all refuse together; the rung compared is a whole number.
		return State.TargetRarityStep >= 0
			&& State.TargetRarityStep >= FMath::RoundToInt(Value);

	case ECataclysmStatCondition::TargetRarityIs:
		// THE SAME READING, EXACTLY ONE RUNG. The Death trees of 2026-11-24.
		return State.TargetRarityStep >= 0
			&& State.TargetRarityStep == FMath::RoundToInt(Value);

	case ECataclysmStatCondition::WithinSecondsOfKill:
		// THE SAME TWO RULES AS EVERY CLOCK: never killed reads -1 and refuses, and "within" is inclusive. The Death
		// trees of 2026-11-24.
		return State.SecondsSinceOwnKill >= 0.0f
			&& State.SecondsSinceOwnKill <= Value;

	// THE TWO OF THE DEATH TREES' SLICE C6d1 (2026-11-25).
	case ECataclysmStatCondition::MinionsInReachAtLeast:
	{
		// AT LEAST `Value` OF THE CHARACTER'S OWN FOLLOWERS WITHIN THE ROW'S REACH. Below one refuses, and a row with no
		// reach counts nobody, as `EnemiesInReachAtLeast` does.
		if (Value < 1.0f || ReachMetres <= 0.0f)
		{
			return false;
		}
		int32 Near = 0;
		for (const float Metres : State.OwnMinionDistancesMetres)
		{
			Near += Metres <= ReachMetres ? 1 : 0;
		}
		return static_cast<float>(Near) >= Value;
	}

	case ECataclysmStatCondition::TargetCarriesNecrosis:
		return State.bTargetCarriesNecrosis;

	case ECataclysmStatCondition::TargetMarkedByYou:
		return State.bTargetMarkedByYou;

	case ECataclysmStatCondition::TargetHasThreatAgainstYou:
		return State.bTargetHasThreatAgainstYou;

	// THE DEATH TREES' SLICE C6d2 (2026-11-25): a clock, as every clock is, never reads -1 and refuses, inclusive.
	case ECataclysmStatCondition::WithinSecondsOfMinionDeath:
		return State.SecondsSinceMinionDied >= 0.0f && State.SecondsSinceMinionDied <= Value;

	// THE MINION BEING ASKED ABOUT STANDS WITHIN THIS MANY METRES OF ITS SUMMONER: Marshal. -1, no minion named, refuses.
	case ECataclysmStatCondition::MinionWithinMetresOfYou:
		return State.AskingMinionMetres >= 0.0f && State.AskingMinionMetres <= Value;

	// FIRST AMONG THE DEAD, the Death line's finishing slice B (2026-11-26): filled only when the caller names the minion.
	case ECataclysmStatCondition::MinionHasYourMostMaximumHealth:
		return State.bAskingMinionHasTheMostMaximumHealth;

	// DEATH MADE FLESH TAKES THE STARTING NODE'S DAMAGE AWAY, issue #2951: false while the keystone is held.
	case ECataclysmStatCondition::FervourHeldAddsDamage:
		return State.bFervourHeldAddsDamage;

	// THE HIT BEING ANNOUNCED TOOK AT LEAST THIS SHARE OF MAXIMUM HEALTH. -1, outside the announcement, refuses.
	case ECataclysmStatCondition::HitTookAtLeastPercentOfMaxHealth:
		return State.HitTakenPercentOfMaxHealth >= 0.0f && State.HitTakenPercentOfMaxHealth >= Value;

	// AND ONE THAT FELL WITHIN THE ROW'S REACH: any recorded death recent enough and near enough. No reach counts nothing.
	case ECataclysmStatCondition::MinionDeathInReachWithinSeconds:
	{
		if (ReachMetres <= 0.0f)
		{
			return false;
		}
		const int32 Known = FMath::Min(State.RecentMinionDeathSecondsAgo.Num(), State.RecentMinionDeathMetres.Num());
		for (int32 Index = 0; Index < Known; ++Index)
		{
			const float Ago = State.RecentMinionDeathSecondsAgo[Index];
			const float Metres = State.RecentMinionDeathMetres[Index];
			if (Ago >= 0.0f && Ago <= Value && Metres >= 0.0f && Metres <= ReachMetres)
			{
				return true;
			}
		}
		return false;
	}

	case ECataclysmStatCondition::TargetInYourSiphon:
		// FILLED ONLY WHEN A ROW ASKS, by `WithTargetState`, as `TargetStandsInYourZone` is. The Death trees' slice C2
		// (2026-11-25). False is also "no target in hand" and "nothing asked".
		return State.bTargetInYourSiphon;

	case ECataclysmStatCondition::WithinSecondsOfFervourSpent:
		// THE SAME TWO RULES AS EVERY CLOCK: never spent reads -1 and refuses, and "within" is inclusive. The Death
		// trees' slice C3a (2026-11-25).
		return State.SecondsSinceFervourSpent >= 0.0f
			&& State.SecondsSinceFervourSpent <= Value;

	case ECataclysmStatCondition::FervourThresholdReached:
	{
		// THE BIT THE CONDITIONS FILL SET for this figure. Unknown (-1) and a figure that is none of the four both
		// refuse. The Death trees' slice C3d (2026-11-25).
		const int32 Index = CataclysmFervourThresholds::IndexOf(Value);
		return State.FervourThresholdsReached >= 0 && Index >= 0
			&& (State.FervourThresholdsReached & (1 << Index)) != 0;
	}

	case ECataclysmStatCondition::MovedWithinSeconds:
		// AT OR WITHIN THE LAST `Value` SECONDS. Issue #1981. "Strike skills
		// deal 25%-40% less damage if you have moved in the last 2 seconds" is
		// the row.
		//
		// THE SAME FIELD `StationaryForSeconds` READS, COMPARED THE OTHER WAY,
		// and at exactly the threshold BOTH HOLD. A character whose last
		// movement was two seconds ago has been stationary for two seconds and
		// has moved within the last two; both readings of the English are right
		// and the overlap is one instant wide. Said here rather than left for
		// somebody to find in play.
		//
		// A NEGATIVE READING MEANS NO MOVEMENT SAMPLE HAS LOOKED AT THIS
		// CHARACTER AND REFUSES. It has not moved recently in any sense a row
		// means. The guard is separate for the reason the distance above gives:
		// -1 is at or within every threshold a sheet may write.
		return State.SecondsSinceMoved >= 0.0f
			&& State.SecondsSinceMoved <= Value;

	case ECataclysmStatCondition::ClassResourceAbovePercent:
		// STRICTLY ABOVE, the boundary `HealthAbovePercent` draws for the same
		// word. Issue #1981. "When your class resource is above 75%, all skills
		// cost 20%-40% less mana" is the row.
		//
		// THE SAME THREE CLAUSES AS `ClassResourceAtMaximum` ABOVE, IN THE SAME
		// ORDER AND FOR ITS REASONS. The reading has to be known, the bar has to
		// be able to hold something, and only then is the share worth working
		// out. An unknown pair would compare -1 against -1 and hand every enemy
		// a bonus written for a Masochist; a maximum of nothing would divide by
		// it.
		//
		// A SHARE AND NOT A COUNT OF POINTS, unlike the scale that reads the
		// same pool. Classes do not share a maximum, so "above 75%" is the only
		// way to mean the same thing for each of them.
		//
		// THE FERVOUR COUNTED AS HELD, Chained Souls' share included (the Death trees' slice C3e). The guard still
		// reads the pool, so an unknown reading refuses.
		return State.ClassResourceHeld >= 0.0f
			&& State.ClassResourceMaximum > 0.0f
			&& (UCataclysmStatPipeline::FervourHeldCounted(State) / State.ClassResourceMaximum) * 100.0f
				   > Value;

	case ECataclysmStatCondition::ClassResourceAtOrBelowPercent:
		// THE COMPLEMENT OF THE ONE ABOVE, WITH ITS THREE CLAUSES. The Saboteur's rows, 2026-11-25. Known, able to hold
		// something, and then at or below: with the one above, every known share is exactly one of the two. THE FERVOUR
		// COUNTED AS HELD, as the one above reads, since 2026-12-21: reading the pool alone, both held for a share between.
		return State.ClassResourceHeld >= 0.0f
			&& State.ClassResourceMaximum > 0.0f
			&& (UCataclysmStatPipeline::FervourHeldCounted(State) / State.ClassResourceMaximum) * 100.0f
				   <= Value;

	case ECataclysmStatCondition::ClassResourcePointsAtLeast:
		// AT OR ABOVE, for "50 or more" -- the boundary `HealthAtOrAbovePercent`
		// draws for the same words, and the opposite of the strictly-above
		// neighbour that reads the same pool. Issue #1515. At exactly fifty this
		// holds and a strictly-above row written at fifty does not; that is what
		// "or more" asks for, and it is said here rather than left for somebody
		// to find in play.
		//
		// TWO CLAUSES AND NOT THE NEIGHBOUR'S THREE. A count of points needs no
		// maximum, so there is no bar-of-nothing to refuse and nothing to divide
		// by. What survives is the first clause, and it is the important one: an
		// ability system with no class resource attribute set -- every enemy in
		// the game -- leaves the reading at -1, and without this guard a
		// threshold of zero written by a sheet would hand all of them a bonus
		// meant for a Ravager.
		//
		// THE FERVOUR COUNTED AS HELD, Chained Souls' share included (the Death trees' slice C3e).
		return State.ClassResourceHeld >= 0.0f
			&& UCataclysmStatPipeline::FervourHeldCounted(State) >= Value;

	case ECataclysmStatCondition::ClassResourcePointsBelow:
		// STRICTLY BELOW, the Fervour counted as held, and an unknown reading refuses. See the header.
		return State.ClassResourceHeld >= 0.0f
			&& UCataclysmStatPipeline::FervourHeldCounted(State) < Value;

	case ECataclysmStatCondition::ClassResourcePointsAbove:
		// STRICTLY ABOVE, the Fervour counted as held, and an unknown reading refuses. See the header: at exactly 100
		// this refuses where `ClassResourcePointsAtLeast` 100 holds.
		return State.ClassResourceHeld >= 0.0f
			&& UCataclysmStatPipeline::FervourHeldCounted(State) > Value;

	case ECataclysmStatCondition::EnergyShieldAboveZero:
		// NO THRESHOLD, SO `Value` IS NOT READ. Issue #1981. "You take 10%-20%
		// increased damage from all sources while your shield is active" is the
		// row, and "active" was read as held above zero -- a judgement under the
		// project owner's delegation, recorded in `docs/DECISIONS.md`. A shield
		// at nothing absorbs nothing.
		//
		// THE ONLY READING HERE THAT FOLDS ITS GUARD INTO THE COMPARISON, and it
		// is safe only because the threshold is a fixed zero rather than one a
		// sheet writes: an unknown reading of -1 is not above zero, so it
		// refuses on purpose rather than by luck. Every neighbour keeps its
		// guard separate because a sheet could write a negative threshold that
		// -1 would satisfy. Which of those two a condition is in is the thing
		// worth stating, and the pair above shows both.
		return State.EnergyShieldHeld > 0.0f;

	case ECataclysmStatCondition::ManaBelowPercent:
		// STRICTLY BELOW, the reading `HealthBelowPercent` takes of the same
		// word. Issues #1820 and #41. A character on exactly 10% of their mana
		// is not below 10%.
		//
		// AN UNKNOWN READING REFUSES, AND SO DOES NO POOL AT ALL. Both read -1,
		// which IS strictly below every threshold, so the guard cannot be
		// folded into the comparison -- the reason `HealthBelowPercent` gives.
		return State.ManaPercent >= 0.0f && State.ManaPercent < Value;
	}

	// A CONDITION THIS BUILD DOES NOT KNOW REFUSES rather than applying. A saved
	// or imported modifier naming one is a modifier this build cannot judge, and
	// granting it would be granting something unread.
	return false;
}

namespace
{
	/**
	 * What a modifier is worth at this many stacks. Issues #1002 to #1004.
	 *
	 * SHARED BY ALL THREE STACK SCALES, because a stack count needs none of the
	 * arithmetic the other scales do. There is no reading to divide by a step
	 * and nothing to round: the count is already whole.
	 *
	 * THE STEP IS STILL HONOURED, so a bonus written "per 2 stacks" would work
	 * if the design ever asked for one. All three of today's nodes say "each
	 * stack", which is a step of one, and the data check refuses any other step
	 * for a sentence that names none.
	 *
	 * A STEP OF NOTHING IS WORTH NOTHING rather than dividing by zero, the same
	 * rule the three scales above follow.
	 */
	float StackedValue(const FCataclysmStatModifier& Modifier, int32 Stacks)
	{
		if (Stacks <= 0 || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}

		const float Steps = CataclysmWholeSteps(static_cast<float>(Stacks), Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}
}

float UCataclysmStatPipeline::ScaledValue(const FCataclysmStatModifier& Modifier,
										  const FCataclysmStatConditions& State)
{
	const float Uncapped = UncappedScaledValue(Modifier, State);

	// "UP TO 10 STACKS". Issue #1815. Every scale answers what one step is worth
	// times a whole number of steps that is never negative, so capping the
	// answer's size at one step's worth times the cap is capping the steps, for
	// every scale at once. One step is worth `Value`, except on the one scale
	// whose value is a percentage of its reading, where it is `Value` / 100.
	//
	// EVERY SCALE BUT `ShareOfRangeMoved`, whose count is a fraction. It never
	// reaches the cap below: `ValidateModifier` refuses a cap on it, and the
	// data carries none, so the line under this returns what it answered.
	if (Modifier.Scale == ECataclysmStatScale::Fixed || Modifier.ScaleMaxSteps <= 0)
	{
		return Uncapped;
	}

	const float PerStep = Modifier.Scale == ECataclysmStatScale::PercentOfManaHeld
		? FMath::Abs(Modifier.Value) / 100.0f
		: FMath::Abs(Modifier.Value);
	const float Cap = PerStep * static_cast<float>(Modifier.ScaleMaxSteps);
	return FMath::Clamp(Uncapped, -Cap, Cap);
}

float UCataclysmStatPipeline::UncappedScaledValue(const FCataclysmStatModifier& Modifier,
												  const FCataclysmStatConditions& State)
{
	switch (Modifier.Scale)
	{
	case ECataclysmStatScale::Fixed:
		return Modifier.Value;

	case ECataclysmStatScale::PerPercentOfMaximumHealthMissing:
	{
		// AN UNKNOWN HEALTH READING SCALES TO NOTHING, for the reason it refuses
		// a condition: the character sheet has no character in hand, and a bonus
		// whose size depends on where health is must not be written onto a
		// gameplay attribute. Issue #968.
		//
		// AND A STEP OF NOTHING SCALES TO NOTHING, rather than dividing by zero.
		// `ValidateModifier` refuses it when data is imported; this is what
		// happens if one reaches the game anyway.
		if (State.HealthPercent < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}

		// WHOLE STEPS, ROUNDED DOWN. "For every 5% of your maximum health that
		// is missing" is a count of completed blocks: 12% down is two steps, not
		// two and two fifths. See the enumerator for the words and the genre
		// precedent this is read from.
		const float Missing = 100.0f - State.HealthPercent;
		const float Steps = CataclysmWholeSteps(Missing, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	case ECataclysmStatScale::PerPointOfClassResourceHeld:
	{
		// THE SAME TWO REFUSALS AS THE READING ABOVE, and for the same reasons.
		// Issue #980. An ability system with no class resource attribute set --
		// every enemy in the game -- leaves the reading negative, and a step of
		// nothing would divide by zero.
		//
		// A HELD AMOUNT OF ZERO IS NOT A REFUSAL. It falls through and answers
		// zero by the arithmetic, which is the honest answer for an empty bar
		// rather than a special case.
		if (State.ClassResourceHeld < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}

		// WHOLE STEPS, ROUNDED DOWN, the same rule as the reading above. The
		// design's own node uses a step of 1, where rounding cannot show, so the
		// rule is read off the other scale rather than off this node's words.
		// THE FERVOUR COUNTED AS HELD, Chained Souls' share included (the Death trees' slice C3e).
		// LESS THE ROW'S OFFSET, WHICH IS NOT COUNTED: Heavy Urn's "for each Fervour you hold above 50", the Soul
		// Collector keystone rework (issue #2951, 2026-11-27). Below the offset the reading is nothing.
		const float Steps = CataclysmWholeSteps(
			FMath::Max(0.0f, UCataclysmStatPipeline::FervourHeldCounted(State) - FMath::Max(0.0f, Modifier.ScaleOffset)),
			Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	case ECataclysmStatScale::PerPercentOfMaximumHealthOwed:
	{
		// THE SAME TWO REFUSALS AGAIN. Issue #994. The reading is negative for a
		// caller with no character in hand, for an ability system with no class
		// resource attribute set, and for one whose maximum health is nothing;
		// all three are cases where the share cannot be worked out at all rather
		// than cases where it is zero.
		//
		// OWING NOTHING IS NOT A REFUSAL. A character at full health that has
		// deferred no cost reads zero and gets nothing by the arithmetic, which
		// is the honest answer and is what makes the node a reward for being in
		// debt rather than a flat bonus.
		if (State.HealthOwedPercent < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}

		// WHOLE STEPS, ROUNDED DOWN, the rule the other two follow. Compound
		// Interest reads "for every 5% of your maximum health you currently
		// owe", so owing 12% is two completed blocks rather than two and two
		// fifths.
		const float Steps =
			CataclysmWholeSteps(State.HealthOwedPercent, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	case ECataclysmStatScale::PerPercentOfLifeLeech:
	{
		// THE SAME TWO REFUSALS AS THE READINGS ABOVE. Issue #1045. The reading
		// is negative for a caller with no character in hand and for an ability
		// system with no vital attribute set, which is where life leech lives;
		// and a step of nothing would divide by zero.
		//
		// HAVING NONE IS NOT A REFUSAL. A character with no life leech reads
		// zero and gets nothing by the arithmetic, which is the honest answer
		// and is what makes Glutton a reward for investing in leech rather than
		// a flat bonus.
		if (State.LifeLeechPercent < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}

		// WHOLE STEPS, ROUNDED DOWN, the rule every scale here follows. Glutton
		// uses a step of 1, where rounding cannot show, so the rule is read off
		// the other scales rather than off this node's words.
		const float Steps =
			CataclysmWholeSteps(State.LifeLeechPercent, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	case ECataclysmStatScale::PerPercentOfDamageReduction:
	{
		// THE SAME TWO REFUSALS AS THE READINGS ABOVE. Issue #1515. The reading
		// is negative for a caller with no character in hand and for an ability
		// system with no combat attribute set, and a step of nothing would divide
		// by zero.
		//
		// THE CAP IS NOT APPLIED HERE. It is applied where the reading is taken,
		// in `UCataclysmAbilitySystemComponent::CurrentConditions`, by the
		// function a hit uses, so this arithmetic counts whatever it is handed.
		if (State.DamageReductionPercent < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}

		// WHOLE STEPS, ROUNDED DOWN, the rule every scale here follows. Weight
		// Against Them's step is 2, so 9% is four steps, not four and a half.
		const float Steps =
			CataclysmWholeSteps(State.DamageReductionPercent, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	case ECataclysmStatScale::PerPointOfMaximumMana:
	{
		// THE SAME TWO REFUSALS AGAIN. Issue #1515. Negative for a caller with no
		// character in hand and for an ability system with no vital attribute
		// set, which is where maximum mana lives.
		if (State.MaximumMana < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}

		// WHOLE STEPS, ROUNDED DOWN. Drawn Deep says "every full 200", so 399
		// maximum mana is one step.
		const float Steps =
			CataclysmWholeSteps(State.MaximumMana, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	case ECataclysmStatScale::PerMetreToTarget:
	{
		// THE SAME TWO REFUSALS AGAIN. Issue #1981. Negative for a lookup with
		// no target in hand -- a damage over time tick, a minion's blow, and
		// every lookup made with no blow at all -- and a step of nothing would
		// divide by it. A bonus for being far away must not be handed to a
		// caller that does not know how far away anything is.
		if (State.TargetDistanceMetres < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}

		// WHOLE STEPS, ROUNDED DOWN, as every reading here is. "For each meter
		// of distance to the target" with a step of one makes 4.9 metres four.
		const float Steps =
			CataclysmWholeSteps(State.TargetDistanceMetres, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	// THE ARMOUR TAKEN FROM ENEMIES, Rendering Blows (2026-12-22). None taken is worth nothing by the arithmetic.
	case ECataclysmStatScale::PerPointOfArmourTaken:
	{
		if (Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}
		return Modifier.Value * FMath::Max(0.0f, CataclysmWholeSteps(State.ArmourTaken, Modifier.ScaleStep));
	}

	case ECataclysmStatScale::PerMetreMovedSinceMeleeAttack:
	{
		// WHOLE STEPS UP TO THE ROW'S CAP. Headlong, 2026-12-22. -1 is a lookup with no attack in hand, which is what
		// keeps the walk to a clicked enemy at the ordinary reach.
		if (State.MetresMovedBeforeBlow < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}
		const float Steps = CataclysmWholeSteps(State.MetresMovedBeforeBlow, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	case ECataclysmStatScale::PerSecondStationary:
	{
		// THE SAME TWO REFUSALS. Issue #1981. Negative means no movement sample
		// has looked at this character, which is not the same as its having
		// stood still for ever, and a step of nothing would divide by it.
		if (State.SecondsSinceMoved < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}

		// WHOLE STEPS, ROUNDED DOWN. "For each second you stand still" with a
		// step of one makes 1.9 seconds one.
		//
		// NOTHING CAPS IT HERE AND NOTHING NEEDS TO. Its row is a MULTIPLYING
		// reduction, and `LessMultiplierFloor` stops one at -99%, so one per
		// cent of the hit survives however long the character stands there. An
		// increased row would have had no such floor. Measured and ruled on
		// 2026-09-18; `docs/DECISIONS.md` carries both halves.
		const float Steps =
			CataclysmWholeSteps(State.SecondsSinceMoved, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	case ECataclysmStatScale::PerSecondInCombat:
	case ECataclysmStatScale::PerSecondOutOfCombat:
	{
		// THE SAME TWO REFUSALS. Issue #1815. Negative means the character is on
		// the other side of the line, or cannot be read, and a step of nothing
		// would divide by it. Whole steps, rounded down, as above.
		const float Seconds = Modifier.Scale == ECataclysmStatScale::PerSecondInCombat
			? State.SecondsInCombat
			: State.SecondsOutOfCombat;
		if (Seconds < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}

		const float Steps = CataclysmWholeSteps(Seconds, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	// THE THREE STACK COUNTS SHARE ONE PIECE OF ARITHMETIC, because a stack is
	// already a whole thing: there is no reading to divide and nothing to round.
	// Issues #1002, #1003 and #1004.
	case ECataclysmStatScale::PerPointOfMaximumHealth:
	{
		// THE SAME TWO REFUSALS AND THE SAME ARITHMETIC AS THE MAXIMUM MANA
		// SCALE ABOVE, and for its reasons: an unknown reading refuses, and a
		// step of nothing would divide by zero.
		//
		// A MAXIMUM OF ZERO IS NOT A REFUSAL. It falls through and answers zero
		// by the arithmetic, which is the honest answer for a character whose
		// bar can hold nothing rather than a special case.
		if (State.MaximumHealth < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}

		const float Steps =
			CataclysmWholeSteps(State.MaximumHealth, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	case ECataclysmStatScale::PerStackOfSanguineMomentum:
		return StackedValue(Modifier, State.SanguineMomentumStacks);

	case ECataclysmStatScale::PerStackOfBloodlust:
		return StackedValue(Modifier, State.BloodlustStacks);

	case ECataclysmStatScale::PerStackOfCarnage:
		return StackedValue(Modifier, State.CarnageStacks);

	// AND THE DEBUFFS THE CHARACTER IS UNDER, COUNTED THE SAME WAY. Issue #962.
	// A debuff is a whole thing exactly as a stack is, so the arithmetic is
	// shared even though what is being counted is not a stack: a stack is an
	// event this project chose to remember, and a debuff is a gameplay effect
	// somebody applied that the ability system is already holding.
	case ECataclysmStatScale::PerDebuffCarried:
		return StackedValue(Modifier, State.DebuffsCarried);

	// AND THE TARGET'S, AND THE BUFFS RUNNING. Issue #1815. Whole things, so the
	// stack arithmetic. An unread target's container is empty and counts none.
	case ECataclysmStatScale::PerTargetDebuff:
		return StackedValue(Modifier, State.TargetDebuffs.Num());

	// AND THE OTHER ENEMIES STANDING CLOSE TO THE TARGET, whole things again (the Singularity's tree, 2026-12-21).
	case ECataclysmStatScale::PerTargetNeighbour:
		return StackedValue(Modifier, State.TargetNeighbours);

	// AND HOW NEAR THE TARGET STANDS TO THE MIDDLE OF WHAT IS STRUCK, whole percents (Heavy Centre, 2026-12-22).
	case ECataclysmStatScale::PerPercentNearerTheCentreOfArea:
		return StackedValue(Modifier, State.TargetPercentOfTheWayToTheCentre);

	// AND THE MAD ENEMIES NEAR, AND A BOSS' STACKS OF MADNESS, whole things (the Avatar of Madness, 2026-12-22).
	case ECataclysmStatScale::PerMadEnemyNear:
		return StackedValue(Modifier, State.MadEnemiesNear);

	case ECataclysmStatScale::PerTargetMadnessStack:
		return StackedValue(Modifier, State.TargetMadnessStacks);

	case ECataclysmStatScale::PerBuffHeld:
		return StackedValue(Modifier, State.BuffsHeld);

	// AND THE STACKS OF THE ROW'S OWN, read off the character asking. Issue
	// #1833. A lookup with no character in hand -- the attribute fold -- counts
	// none, which is what keeps a stack out of a written attribute.
	case ECataclysmStatScale::PerOwnStack:
	{
		const UCataclysmAbilitySystemComponent* Asking =
			Cast<const UCataclysmAbilitySystemComponent>(State.AskingAbilitySystem);
		return Asking && !Modifier.StackKey.IsNone()
			? StackedValue(Modifier, Asking->OwnStacksHeld(Modifier.StackKey))
			: 0.0f;
	}

	// AND THE HITS IN A ROW ON THE TARGET OF THIS LOOKUP, by the row's own
	// count. Issue #1833, phase 2. A lookup with no target counts none, and so
	// does one about any enemy but the one the row is counting.
	case ECataclysmStatScale::PerConsecutiveHit:
	{
		const UCataclysmAbilitySystemComponent* Asking =
			Cast<const UCataclysmAbilitySystemComponent>(State.AskingAbilitySystem);
		return Asking && !Modifier.StackKey.IsNone()
			? StackedValue(Modifier,
						   Asking->ConsecutiveHitsOn(Modifier.StackKey, State.LookupTarget))
			: 0.0f;
	}

	// AND THE OVERFLOW STACKS THE ASKER HOLDS: Overflow, the Death trees' slice C6c (2026-11-25).
	case ECataclysmStatScale::PerFervourOverflowStack:
	{
		const UCataclysmAbilitySystemComponent* Asking =
			Cast<const UCataclysmAbilitySystemComponent>(State.AskingAbilitySystem);
		return Asking ? StackedValue(Modifier, Asking->FervourOverflowStacksHeld()) : 0.0f;
	}

	// AND THE WHOLE SECONDS THE TARGET OF THIS LOOKUP HAS CARRIED THE ASKER'S POISON WITHOUT A BREAK: Festering, the
	// Death trees' slice C6b4 (2026-11-25). None for a lookup with no target or a creature not carrying it.
	case ECataclysmStatScale::PerSecondPoisonedByYou:
	{
		const float Seconds =
			UCataclysmAbilitySystemComponent::SecondsPoisonedByAsker(State.AskingAbilitySystem, State.LookupTarget);
		return Seconds > 0.0f ? StackedValue(Modifier, FMath::FloorToInt(Seconds)) : 0.0f;
	}

	// AND THE AURAS RUNNING, COUNTED THE SAME WAY. Issue #1686.
	case ECataclysmStatScale::PerAuraHeld:
		return StackedValue(Modifier, State.AurasHeld);

	// AND THE SKILLS READY TO USE (D2-6, the new-code drawbacks' slice 3). Unknown (-1) is nothing.
	case ECataclysmStatScale::PerSkillReady:
		return State.SkillsReady < 0 ? 0.0f : StackedValue(Modifier, State.SkillsReady);

	// AND THE PASSIVE POINTS SPENT, PAST THE OFFSET. Issue #1686. Whole points,
	// so the stack arithmetic, on what is left once the offset is taken off.
	// Unknown (-1) and at or below the offset are both nothing.
	// AND THE FERVOUR THRESHOLDS REACHED, the Death trees' slice C3d (2026-11-25). Unknown (-1) is nothing.
	case ECataclysmStatScale::PerFervourThresholdReached:
		return State.FervourThresholdsReached < 0
			? 0.0f
			: StackedValue(Modifier, FMath::CountBits(static_cast<uint32>(State.FervourThresholdsReached)));

	case ECataclysmStatScale::PerClassPointSpent:
		if (State.ClassPointsSpent < 0)
		{
			return 0.0f;
		}
		return StackedValue(Modifier, State.ClassPointsSpent
			- FMath::FloorToInt32(FMath::Max(0.0f, Modifier.ScaleOffset)));

	// AND THE KILLS, THIS RUN'S OR THE CHARACTER'S. Issue #1833, the kill
	// counter. Unknown (-1) is nothing, as for class points.
	case ECataclysmStatScale::PerKillThisRun:
		return State.RunKills < 0 ? 0.0f : StackedValue(Modifier, State.RunKills);

	case ECataclysmStatScale::PerKillOfTheCharacter:
		return State.CharacterKills < 0
			? 0.0f : StackedValue(Modifier, State.CharacterKills);

	// NOTHING, because the item folds its own count in before the modifier is
	// recorded. See `PerKillOfThisWeapon`.
	case ECataclysmStatScale::PerKillOfThisWeapon:
		return 0.0f;

	// THE STRIKING MINION'S AGE, IN WHOLE SECONDS. Issue #1833, deployable
	// Part 2. Unknown (-1) is nothing.
	case ECataclysmStatScale::PerSecondTheMinionHasBeenActive:
		return State.MinionSecondsActive < 0.0f
			? 0.0f
			: StackedValue(Modifier, FMath::FloorToInt32(State.MinionSecondsActive));

	// THE DEPLOYABLE MACHINES COMMANDED NOW. Issue #1833, deployable Part 3.
	case ECataclysmStatScale::PerDeployableActive:
		return StackedValue(Modifier, State.DeployablesActive);

	// THE TRAPS COMMANDED NOW, PAST THE OFFSET. Ruled 2026-10-07. "For each
	// other trap" is an offset of 1, so one trap alone is worth nothing. The
	// arithmetic the class point scale uses for its own offset.
	case ECataclysmStatScale::PerTrapActive:
		return StackedValue(Modifier, State.TrapsActive
			- FMath::FloorToInt32(FMath::Max(0.0f, Modifier.ScaleOffset)));

	// AND THE MACHINES COMMANDED THAT ARE NOT TRAPS. Ruled 2026-10-07.
	case ECataclysmStatScale::PerGadgetActive:
		return StackedValue(Modifier, State.GadgetsActive);

	// THE FOUR OF ISSUE #1833 GROUP C PART 3c. Whole steps, as every count is;
	// an unknown reading (-1) is nothing, as for the kills.
	case ECataclysmStatScale::PerSecondOnThisFloor:
		return State.SecondsOnFloor < 0.0f
			? 0.0f : StackedValue(Modifier, FMath::FloorToInt32(State.SecondsOnFloor));

	case ECataclysmStatScale::PerFloorClearedThisRun:
		return State.FloorsCleared < 0 ? 0.0f : StackedValue(Modifier, State.FloorsCleared);

	case ECataclysmStatScale::PerPointOfArmor:
		// THE READING ITSELF, NOT A WHOLE NUMBER OF IT: 200 armour with 5% increased is held as 209.99998, and rounded down
		// first it lost the step it stands on. Issue #2905.
		return State.Armor < 0.0f || Modifier.ScaleStep <= 0.0f
			? 0.0f
			: Modifier.Value * FMath::Max(0.0f, CataclysmWholeSteps(State.Armor, Modifier.ScaleStep));

	case ECataclysmStatScale::PerUniqueCataclysmBossDefeated:
		return State.CataclysmBossesDefeated < 0
			? 0.0f : StackedValue(Modifier, State.CataclysmBossesDefeated);

	case ECataclysmStatScale::PerLeechPoolInFlight:
		return StackedValue(Modifier, State.LeechPoolsInFlight);

	// WHOLE SECONDS OF UNBROKEN LEECHING. Ruled 2026-10-07. Nought while no
	// payment is owed, and for a caller with no character in hand. The cap the
	// ruling gives is the row's `ScaleMaxSteps`, applied by `ScaledValue`.
	case ECataclysmStatScale::PerSecondLeeching:
		return StackedValue(Modifier, FMath::FloorToInt32(State.SecondsLeeching));

	case ECataclysmStatScale::ShareOfRangeMoved:
	{
		// THE ONE SCALE THAT ROUNDS NOTHING. Ruled 2026-10-08. `StackedValue`
		// and every other case here count whole steps; "proportional to
		// distance traveled" is a share, so half the range is half the value.
		//
		// NOUGHT WHEN EITHER FIGURE IS UNKNOWN. Both are negative for every
		// blow that is not a charge's own, and for every lookup with no blow in
		// hand, so this is also what keeps the bonus off a strike, a
		// projectile, a tick, and the hits a worn row gives a movement skill.
		// A range of nought would divide by it. A charge that has not moved
		// has a share of nought by the arithmetic and needs no refusal.
		if (State.MetresCharged < 0.0f || State.ChargeRangeMetres <= 0.0f
			|| Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}

		// CAPPED AT THE WHOLE RANGE, so a walk whose last step lands past the
		// end of its range is worth the full figure and no more.
		const float Share =
			FMath::Min(1.0f, State.MetresCharged / State.ChargeRangeMetres);

		// `ScaleStep` IS THE SHARE ONE `Value` IS WORTH. The data states 1, the
		// whole range, and the generator refuses any other.
		return Modifier.Value * Share / Modifier.ScaleStep;
	}

	case ECataclysmStatScale::PercentOfManaHeld:
	{
		// THE REFUSALS OF THE MAXIMUM MANA SCALE, AND A PERCENTAGE. Issue #1815.
		// `Value` is a share of the mana held, so a 20 roll on 250 mana is 50.
		if (State.ManaHeld < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}

		const float Steps = CataclysmWholeSteps(State.ManaHeld, Modifier.ScaleStep);
		return Modifier.Value / 100.0f * FMath::Max(0.0f, Steps);
	}

	// AND THE MINIONS THE CHARACTER IS COMMANDING, COUNTED THE SAME WAY AGAIN.
	// Issue #1518, the Ritualist's generator: "1 per second for each minion you
	// have". A minion is a whole thing exactly as a debuff and a stack are, so
	// the arithmetic is shared for the third time.
	//
	// A CHARACTER COMMANDING NOTHING GETS NOTHING, by the same arithmetic and
	// with no special case: `StackedValue` multiplies by a count of zero. That
	// is the half of the Ritualist's generator a build is most likely to get
	// wrong, because a row read without its scale would grant its bare value to
	// a Ritualist standing alone.
	case ECataclysmStatScale::PerMinionHeld:
		return StackedValue(Modifier, State.MinionsHeld);

	// AND WITHOUT THE TRAPS AND GADGETS AMONG THEM, for the Ritualist's rows (2026-12-21).
	case ECataclysmStatScale::PerMinionHeldBesidesDevices:
		return StackedValue(Modifier, State.MinionsHeldBesidesDevices);

	// MOTLEY HOST'S KINDS BEYOND THE FIRST, the Death line's finishing slice B (2026-11-26): a count, as minions held is.
	case ECataclysmStatScale::PerMinionKindBeyondTheFirst:
		return StackedValue(Modifier, State.MinionKindsBeyondTheFirst);

	// THE ENEMIES IN THE CHARACTER'S SIPHON. The Death trees' slice C2 (2026-11-25).
	case ECataclysmStatScale::PerEnemyInSiphon:
		return StackedValue(Modifier, State.EnemiesInSiphon);

	// THE MEALS IN THE MAW'S BELLY (2026-12-22).
	case ECataclysmStatScale::PerMealHeld:
		return StackedValue(Modifier, State.MealsHeld);
	case ECataclysmStatScale::PerMealDigestedByUltimate:
		return StackedValue(Modifier, State.MealsDigestedByUltimate);

	// PER ENEMY STANDING WITHIN THE ROW'S OWN REACH. Issue #1597, and the
	// third scale that is a count of things after debuffs carried and
	// minions held.
	//
	// A CHARACTER ALONE GETS NOTHING, by the same arithmetic and with no
	// special case: `StackedValue` multiplies by a count of zero. That is
	// the case a build that forgets the count gets wrong, in the player's
	// favour and invisibly.
	//
	// UNCAPPED, RULED BY THE PROJECT OWNER ON 2026-09-12. A Horde wave has
	// been measured at 125 to 174 creatures at once, so this grows without
	// bound in the mode the owner plays. `docs/DECISIONS.md` records that a
	// cap was put to them with a recommendation and declined, and quotes the
	// design's existing rule that multiplicative sources need no cap.
	case ECataclysmStatScale::PerEnemyInReach:
		return StackedValue(Modifier, EnemiesInReach(State, Modifier.ReachMetres));

	// AND PER OTHER MINION NEAR THE MINION ASKING: Close Packed (the finishing of the Death Cataclysm, slice C). The same
	// count `EnemiesInReach` makes, on the list of the summoner's other minions measured from the one asking; empty, so
	// nothing, when no minion is named.
	case ECataclysmStatScale::PerOtherMinionNearTheMinion:
		return StackedValue(Modifier, CountWithin(State.OtherMinionMetresFromAskingMinion, Modifier.ReachMetres));

	// AND PER CRIPPLED ENEMY, THE SAME ARITHMETIC ON THE FILTERED LIST. Issue
	// #1515. A character near nobody crippled gets nothing by the same
	// multiplication by zero, with no special case.
	case ECataclysmStatScale::PerCrippledEnemyInReach:
		return StackedValue(Modifier,
							CrippledEnemiesInReach(State, Modifier.ReachMetres));

	// AND PER BLEEDING ENEMY, THE SAME ARITHMETIC ON ITS OWN LIST. The War trees' slice E1 (2026-11-27), Open Wounds;
	// the row's `ScaleMaxSteps` holds its "up to 5 enemies".
	// THE SHARE OF ITS MAXIMUM HEALTH THE TARGET IS MISSING, IN WHOLE STEPS OF PER CENT. The War trees' slice E1
	// (2026-11-27), Executioner and Death Strike. An unread target, -1, scales to nothing.
	case ECataclysmStatScale::PerPercentOfTargetHealthMissing:
	{
		if (State.TargetHealthPercent < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}
		const float Steps = CataclysmWholeSteps(FMath::Max(0.0f, 100.0f - State.TargetHealthPercent), Modifier.ScaleStep);
		return Modifier.Value * Steps;
	}

	// SECONDS OF COMBAT HELD IN WHOLE STEPS, the shape of the seconds in combat one. The War trees' slice E3.
	case ECataclysmStatScale::PerSecondOfCombatHeld:
	{
		if (State.CombatSecondsHeld < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}
		return Modifier.Value * FMath::Max(0.0f, CataclysmWholeSteps(State.CombatSecondsHeld, Modifier.ScaleStep));
	}

	// THE WAR TREES' WINDOW 2 (2026-11-28): the Saboteur's six, each whole steps, each nothing when unread.
	case ECataclysmStatScale::PerPointOfClassResourceSpentRecently:
	case ECataclysmStatScale::PerPointOfClassResourceAboveHalf:
	case ECataclysmStatScale::PerPercentOfEvasion:
	case ECataclysmStatScale::PerPercentOfEvasionBeforeRemoval:
	case ECataclysmStatScale::PerPointOfEnergyShieldBeforeRemoval:
	case ECataclysmStatScale::PerSecondPlayerStationary:
	case ECataclysmStatScale::PerFervourGadgetEmpowered:
	case ECataclysmStatScale::PerFervourGadgetOverclocked:
	case ECataclysmStatScale::PerTrapMaximumFervourCouldHold:
	case ECataclysmStatScale::PerFervourGadgetsReserve:
	{
		float Reading = -1.0f;
		switch (Modifier.Scale)
		{
		case ECataclysmStatScale::PerPointOfClassResourceSpentRecently:
			Reading = State.FervourSpentRecently;
			break;
		case ECataclysmStatScale::PerPointOfClassResourceAboveHalf:
			Reading = State.ClassResourceHeld >= 0.0f && State.ClassResourceMaximum > 0.0f
				? FMath::Max(0.0f, UCataclysmStatPipeline::FervourHeldCounted(State) - State.ClassResourceMaximum * 0.5f)
				: -1.0f;
			break;
		case ECataclysmStatScale::PerPercentOfEvasion:
			Reading = State.Evasion;
			break;
		case ECataclysmStatScale::PerPercentOfEvasionBeforeRemoval:
			Reading = State.EvasionBeforeRemoval;
			break;
		case ECataclysmStatScale::PerPointOfEnergyShieldBeforeRemoval:
			Reading = State.EnergyShieldBeforeRemoval;
			break;
		case ECataclysmStatScale::PerFervourGadgetEmpowered:
			Reading = State.GadgetEmpoweredFervour;
			break;
		case ECataclysmStatScale::PerFervourGadgetOverclocked:
			Reading = State.GadgetOverclockFervour;
			break;
		case ECataclysmStatScale::PerTrapMaximumFervourCouldHold:
			Reading = State.TrapsMaximumFervourCouldHold;
			break;
		case ECataclysmStatScale::PerFervourGadgetsReserve:
			Reading = State.GadgetsReservedFervour;
			break;
		default:
			Reading = State.PlayerSecondsSinceMoved;
			break;
		}
		if (Reading < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}
		return Modifier.Value * FMath::Max(0.0f, CataclysmWholeSteps(Reading, Modifier.ScaleStep));
	}

	case ECataclysmStatScale::PerTrapKindActive:
		return StackedValue(Modifier, State.TrapKindsActive);

	// MAXIMUM HEALTH FROM OTHER SOURCES IN WHOLE STEPS, the shape of the maximum health one. The War trees' slice E3.
	case ECataclysmStatScale::PerPointOfMaximumHealthFromOtherSources:
	{
		if (State.MaximumHealthFromOtherSources < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}
		return Modifier.Value
			* FMath::Max(0.0f, CataclysmWholeSteps(State.MaximumHealthFromOtherSources, Modifier.ScaleStep));
	}

	// TWO COUNTS OF CHARACTERS, the War trees' slice E1 (2026-11-27). Unread, -1, counts none.
	case ECataclysmStatScale::PerEnemyStruckRecently:
		return StackedValue(Modifier, FMath::Max(0, State.EnemiesStruckRecently));

	case ECataclysmStatScale::PerEnemyThatStruckYouRecently:
		return StackedValue(Modifier, FMath::Max(0, State.EnemiesThatStruckYouRecently));

	case ECataclysmStatScale::PerBleedingEnemyInReach:
		return StackedValue(Modifier, CountWithin(State.BleedingHostileDistancesMetres, Modifier.ReachMetres));

	// AND PER REMAINS OF THE CHARACTER'S OWN, THE SAME ARITHMETIC ON ITS OWN LIST: Mantle of Bone, the Death finish's
	// slice D (2026-11-26). `StackedValue` holds the row's "up to 10" through `ScaleMaxSteps`.
	case ECataclysmStatScale::PerOwnRemainsInReach:
		return StackedValue(Modifier, CountWithin(State.OwnRemainsDistancesMetres, Modifier.ReachMetres));

	// AND PER ENEMY STRUCK BEYOND THE FIRST. Issue #1515. One enemy struck is
	// worth nothing, and an unknown count of -1 is worth nothing too: both
	// reach `StackedValue` as a count of zero or less, which it answers with
	// zero rather than with the row's value.
	case ECataclysmStatScale::PerEnemyStruckTogetherBeyondTheFirst:
		return StackedValue(Modifier,
							FMath::Max(0, State.EnemiesStruckTogether - 1));

	// PER ENEMY IN REACH, WHILE THE STACK UNDER THE ROW'S KEY IS HELD. Ruled by
	// the project owner on 2026-10-17 for Warlord's Will's ten-piece bonus. The
	// count `PerEnemyInReach` takes, and nothing at all outside the window the
	// sibling `own_stacks` row opens. A lookup with no character in hand counts
	// none, as `PerOwnStack` does.
	case ECataclysmStatScale::PerEnemyInReachWhileOwnStackHeld:
	{
		const UCataclysmAbilitySystemComponent* Asking =
			Cast<const UCataclysmAbilitySystemComponent>(State.AskingAbilitySystem);
		return Asking && !Modifier.StackKey.IsNone() && Asking->OwnStacksHeld(Modifier.StackKey) > 0
			? StackedValue(Modifier, EnemiesInReach(State, Modifier.ReachMetres))
			: 0.0f;
	}

	// PER WHOLE STEP OF INCREASED MOVEMENT SPEED. The Ravager tree rework of 2026-11-24, Relentless: "1% increased
	// Attack Speed for every 2% increased Movement Speed you have" is a step of 2. The same two refusals as the
	// readings above: an unknown reading, which is every state a lookup not asking for this scale was given, and a
	// step of nothing. WHOLE STEPS, ROUNDED DOWN, the rule every per-point scale here follows; a sum below nought
	// counts nothing.
	case ECataclysmStatScale::PerPercentOfIncreasedMovementSpeed:
	{
		if (State.IncreasedMovementSpeedPercent < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}
		const float Steps =
			CataclysmWholeSteps(State.IncreasedMovementSpeedPercent, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	// PER WHOLE STEP OF THE CLASS RESOURCE'S MAXIMUM, AND OF THE BLOCK CHANCE ATTRIBUTE. The War vow options' second
	// slice, 2026-11-25: Titan's "1% for every 2 points of maximum Fervour" is a step of 2, Unbridled's "every 20 points
	// of maximum Fervour" a step of 20, and Bastion's "1% for every 1% Block Chance" a step of 1. The same two refusals as
	// the readings above, an unknown reading and a step of nothing; whole steps, rounded down.
	case ECataclysmStatScale::PerPointOfMaximumClassResource:
	{
		if (State.ClassResourceMaximumNow < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}
		const float Steps = CataclysmWholeSteps(State.ClassResourceMaximumNow, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	case ECataclysmStatScale::PerPercentOfBlockChance:
	{
		if (State.BlockChance < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}
		const float Steps = CataclysmWholeSteps(State.BlockChance, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}

	case ECataclysmStatScale::PerPointOfCurrentHealth:
	{
		// THE SAME REFUSALS AS THE MAXIMUM HEALTH SCALE: an unknown reading of either figure, or a step of nothing.
		// V3b, 2026-11-25.
		if (State.HealthPercent < 0.0f || State.MaximumHealth < 0.0f || Modifier.ScaleStep <= 0.0f)
		{
			return 0.0f;
		}
		const float Current = State.HealthPercent / 100.0f * State.MaximumHealth;
		const float Steps = CataclysmWholeSteps(Current, Modifier.ScaleStep);
		return Modifier.Value * FMath::Max(0.0f, Steps);
	}
	}

	// A SCALE THIS BUILD DOES NOT KNOW IS WORTH NOTHING rather than its full
	// value. The same argument `ConditionHolds` makes: granting the whole thing
	// would be granting something unread, silently and in the player's favour.
	return 0.0f;
}

FGameplayTagContainer UCataclysmStatPipeline::EffectiveSkillTags(const FGameplayTagContainer& RowTags,
																const TArray<FCataclysmSkillTagChange>& Changes)
{
	FGameplayTagContainer Added;
	FGameplayTagContainer Removed;
	for (const FCataclysmSkillTagChange& Change : Changes)
	{
		// BY THE ROW TAGS, NEVER BY WHAT ANOTHER CHANGE ADDED. `HasAll` is hierarchical, as a stat row's scope is.
		if (!Change.RequiredTags.IsEmpty() && RowTags.HasAll(Change.RequiredTags))
		{
			Added.AppendTags(Change.Adds);
			Removed.AppendTags(Change.Removes);
		}
	}
	FGameplayTagContainer Effective = RowTags;
	Effective.AppendTags(Added);
	// REMOVED LAST, so a removal wins over another row's addition.
	Effective.RemoveTags(Removed);
	return Effective;
}

bool UCataclysmStatPipeline::ModifierApplies(const FCataclysmStatModifier& Modifier,
											 const FGameplayTagContainer& SkillTags,
											 const FCataclysmStatConditions& State)
{
	// THE CHARACTER'S STATE FIRST, because it is the cheaper question and
	// because a modifier carrying both a condition and a required tag needs both.
	// Issue #959.
	if (!ConditionHolds(Modifier.Condition, Modifier.ConditionValue, State,
						Modifier.ReachMetres))
	{
		return false;
	}

	// AND THE SECOND, WHICH MUST HOLD TOO. Issue #1833, ruled 2026-09-30 under
	// the owner's delegation: a sentence naming two states means both. Always
	// holds, so a modifier stating one condition is unchanged.
	if (!ConditionHolds(Modifier.Condition2, Modifier.ConditionValue2, State,
						Modifier.ReachMetres))
	{
		return false;
	}

	const FGameplayTag Global = GlobalScopeTag();

	for (const FGameplayTag& Required : Modifier.RequiredTags)
	{
		if (Global.IsValid() && Required == Global)
		{
			// Applies to everything, so it constrains nothing.
			continue;
		}

		// HasTag matches a held tag against the required tag's children as well,
		// so a skill tagged Type.AOE.PointBlank satisfies a requirement of
		// Type.AOE. That hierarchy is the reason the design's tags are dotted.
		if (!SkillTags.HasTag(Required))
		{
			return false;
		}
	}
	return true;
}

FString UCataclysmStatPipeline::ValidateModifier(const FCataclysmStatModifier& Modifier)
{
	// THE SECOND CONDITION'S THRESHOLD IS BOUNDED AS THE FIRST'S IS. Issue #1833,
	// ruled 2026-09-30. Checked by asking the same questions of a copy that
	// carries it in the first place, so the bounds below are written once and a
	// condition added to them later bounds both.
	if (Modifier.Condition2 != ECataclysmStatCondition::Always)
	{
		FCataclysmStatModifier AsFirst = Modifier;
		AsFirst.Condition = Modifier.Condition2;
		AsFirst.ConditionValue = Modifier.ConditionValue2;
		AsFirst.Condition2 = ECataclysmStatCondition::Always;
		const FString Second = ValidateModifier(AsFirst);
		if (!Second.IsEmpty())
		{
			return FString::Printf(TEXT("in its second condition, %s"), *Second);
		}
	}

	if (Modifier.Bucket == ECataclysmStatBucket::More)
	{
		if (!CanGrantMore(Modifier.Source))
		{
			return FString::Printf(
				TEXT("a More multiplier from %s. Only a gem, a passive keystone, "
					 "an enchantment or a skill's own buff may grant one; "
					 "everything else is flat or increased."),
				*UEnum::GetValueAsString(Modifier.Source));
		}
		if (Modifier.Value <= -100.0f)
		{
			return FString::Printf(
				TEXT("a More multiplier of %.1f%% would zero or invert the "
					 "stat. A Less multiplier cannot reach -100%%."),
				Modifier.Value);
		}
	}

	// A REMOVAL COMES FROM THE SOURCES THAT MAY GRANT A MORE MULTIPLIER, AND
	// FROM NO OTHER. Issue #1791. Taking a stat away entirely is a larger thing
	// than multiplying it, so an ordinary affix may do neither; the readability
	// rule in `CanGrantMore` is the same rule here. Its value is not checked,
	// because nothing reads it.
	if (Modifier.Bucket == ECataclysmStatBucket::Removed
		&& !CanGrantMore(Modifier.Source))
	{
		return FString::Printf(
			TEXT("a removal from %s. Only a gem, a passive keystone, an "
				 "enchantment, a skill's own buff or a dungeon rule may remove "
				 "a stat; everything else is flat or increased."),
			*UEnum::GetValueAsString(Modifier.Source));
	}

	// A HEALTH THRESHOLD OUTSIDE 0 TO 100 IS A MODIFIER THAT NEVER APPLIES OR
	// ALWAYS DOES, and either way it is not what was meant. Issue #959. Zero is
	// legitimate and means "only at exactly no health", which is unreachable in
	// play but is not a data error; 100 is legitimate and means "always", though
	// `Always` says that more plainly.
	//
	// BOTH HEALTH THRESHOLDS ARE BOUNDED HERE, since issue #1051. The strict one
	// reads the same percentage and the bound says the same thing about it. Its
	// endpoints mean the opposite of the other predicate's, which changes
	// nothing about the bound: 0 means "never", because nothing is strictly
	// below no health, and 100 means "always except at full health".
	//
	// ALL THREE, SINCE ISSUE #1070, and the third one is the reason to say this
	// out loud rather than to leave the list to be read. `HealthAbovePercent`
	// points the other way, and a threshold of 150 on it would be a modifier
	// that never applies -- the same silent failure, arrived at from the
	// opposite side. A bound written as a list is a bound somebody has to
	// remember to extend.
	//
	// ALL FOUR SINCE ISSUES #1653 AND #41, AND THAT WARNING WAS EARNED. The
	// sentence above predicted that a list-shaped bound would need extending by
	// hand, and `HealthAtOrAbovePercent` is the extension it predicted. Nothing
	// would have failed had it been left out: an unbounded threshold is exactly
	// the silent failure this check exists to catch, so the omission would have
	// been invisible until a sheet wrote 150.
	// ALL FIVE SINCE ISSUE #1515, AND THE FIFTH IS THE FIRST THAT READS SOMEBODY
	// ELSE'S HEALTH. `TargetHealthBelowPercent` is a percentage of the TARGET's
	// maximum rather than the character's own, which changes nothing about the
	// bound: a share is between 0 and 100 whoever it belongs to. The warning
	// four paragraphs up predicted this list would need extending by hand a
	// second time, and it did.
	if ((Modifier.Condition == ECataclysmStatCondition::HealthAtOrBelowPercent
		 || Modifier.Condition == ECataclysmStatCondition::HealthBelowPercent
		 || Modifier.Condition == ECataclysmStatCondition::HealthAbovePercent
		 || Modifier.Condition
			== ECataclysmStatCondition::HealthAtOrAbovePercent
		 || Modifier.Condition
			== ECataclysmStatCondition::TargetHealthBelowPercent)
		&& (Modifier.ConditionValue < 0.0f || Modifier.ConditionValue > 100.0f))
	{
		return FString::Printf(
			TEXT("a health threshold of %.1f%%. A percentage of maximum health "
				 "is between 0 and 100."),
			Modifier.ConditionValue);
	}

	// AND THE MANA THRESHOLD, BOUNDED THE SAME WAY AND FOR THE SAME REASON: it is
	// a share of the maximum. Issues #1820 and #41. Its own branch rather than a
	// sixth line in the health list above, so the message names the right pool.
	if (Modifier.Condition == ECataclysmStatCondition::ManaBelowPercent
		&& (Modifier.ConditionValue < 0.0f || Modifier.ConditionValue > 100.0f))
	{
		return FString::Printf(
			TEXT("a mana threshold of %.1f%%. A percentage of maximum mana is "
				 "between 0 and 100."),
			Modifier.ConditionValue);
	}

	// AND A SKILL'S COST THRESHOLD IS A PERCENTAGE OF MAXIMUM HEALTH TOO, so it
	// is bounded the same way. Issue #983. A negative threshold would be
	// satisfied by every skill including the ones that cost nothing, since the
	// comparison is strictly greater than; the whole node would become an
	// unconditional bonus.
	//
	// THE UPPER BOUND IS NOT 100. A skill's total cost is its own share of
	// CURRENT health plus the character's added share of MAXIMUM health, and
	// only the second of those is bounded by the maximum, so a cost above 100%
	// of maximum health is arithmetically possible even though nothing in the
	// designed data reaches it. The bound is a sanity limit on the THRESHOLD
	// rather than on the cost: a threshold above 100% is far likelier to be a
	// number in the wrong column than a deliberate design.
	if (Modifier.Condition == ECataclysmStatCondition::SkillHealthCostAbovePercent
		&& (Modifier.ConditionValue < 0.0f || Modifier.ConditionValue > 100.0f))
	{
		return FString::Printf(
			TEXT("a skill cost threshold of %.1f%%. A percentage of maximum "
				 "health is between 0 and 100."),
			Modifier.ConditionValue);
	}

	// A WINDOW OF NO LENGTH NEVER HOLDS, and a negative one is not a shorter
	// window but a nonsensical one. Issue #962. Either is a modifier that grants
	// nothing while looking as though it grants something, which is the same
	// class of silent failure the threshold check above exists for.
	if (Modifier.Condition == ECataclysmStatCondition::WithinSecondsOfHealthCost
		&& Modifier.ConditionValue <= 0.0f)
	{
		return FString::Printf(
			TEXT("a window of %.1f seconds. A window has to be longer than "
				 "nothing or the bonus never applies."),
			Modifier.ConditionValue);
	}

	// AND THE MOVEMENT THRESHOLDS ARE THE SAME SHAPE. Issue #41, slice 2.
	// Each compares at least, so a threshold of nothing or less is met by every
	// character at every moment: standing still for at least no time is standing
	// still. The node would read as conditional and be unconditional, which is
	// the silent failure the checks above exist for.
	if ((Modifier.Condition == ECataclysmStatCondition::StationaryForSeconds
			|| Modifier.Condition == ECataclysmStatCondition::PlayerStationaryForSeconds
			|| Modifier.Condition == ECataclysmStatCondition::NotAttackedForSeconds
			|| Modifier.Condition == ECataclysmStatCondition::NotHitForSeconds)
		&& Modifier.ConditionValue <= 0.0f)
	{
		return FString::Printf(
			TEXT("a movement threshold of %.1f. Each of these compares at least, "
				 "so a threshold of nothing is met always and the bonus would be "
				 "unconditional."),
			Modifier.ConditionValue);
	}

	// A SCALE WITH NO STEP SIZE IS WORTH NOTHING AT EVERY STATE. Issue #968.
	// `ScaledValue` answers zero for it rather than dividing by nothing, so the
	// modifier applies, the arithmetic runs, and the node grants nothing at all
	// -- the same silent shape the two condition checks above exist for.
	if (Modifier.Scale != ECataclysmStatScale::Fixed && Modifier.ScaleStep <= 0.0f)
	{
		return FString::Printf(
			TEXT("a scaling step of %.1f. A modifier that grows with a state "
				 "needs a step larger than nothing, or it is worth nothing at "
				 "every state."),
			Modifier.ScaleStep);
	}

	// A CAP IS A NUMBER OF STEPS, AND ONLY A SCALE HAS STEPS. Issue #1815.
	if (Modifier.ScaleMaxSteps < 0)
	{
		return FString::Printf(
			TEXT("a cap of %d steps. A cap is a number of steps, and zero means "
				 "no cap."),
			Modifier.ScaleMaxSteps);
	}
	if (Modifier.Scale == ECataclysmStatScale::Fixed && Modifier.ScaleMaxSteps > 0)
	{
		return FString::Printf(
			TEXT("a cap of %d steps on a value that does not scale. It caps "
				 "nothing."),
			Modifier.ScaleMaxSteps);
	}

	// AND ONE SCALE HAS NO WHOLE STEPS TO CAP. Ruled 2026-10-08.
	// `ShareOfRangeMoved` counts a fraction of a charge's range and holds its
	// own cap at the whole value, so a cap in steps would mean nothing, and
	// `ScaledValue`'s cap is written for whole steps.
	if (Modifier.Scale == ECataclysmStatScale::ShareOfRangeMoved
		&& Modifier.ScaleMaxSteps > 0)
	{
		return FString::Printf(
			TEXT("a cap of %d steps on share_of_range_moved. That scale counts "
				 "a fraction of a charge's range and is capped at the whole "
				 "value by itself."),
			Modifier.ScaleMaxSteps);
	}

	// A ROW'S OWN STACKS NEED THE ROW. Issue #1833. With no key the scale
	// counts nothing, which would be a row granting nothing, silently.
	if (Modifier.Scale == ECataclysmStatScale::PerOwnStack && Modifier.StackKey.IsNone())
	{
		return TEXT("own_stacks with no stack key. It would count nothing.");
	}
	if (Modifier.Scale == ECataclysmStatScale::PerConsecutiveHit
		&& Modifier.StackKey.IsNone())
	{
		return TEXT("consecutive_hits with no stack key. It would count nothing.");
	}
	// AND THE WINDOW'S ENEMY COUNT NEEDS THE WINDOW'S KEY AND A REACH. Ruled
	// 2026-10-17. Without either it counts nothing, silently.
	if (Modifier.Scale == ECataclysmStatScale::PerEnemyInReachWhileOwnStackHeld
		&& (Modifier.StackKey.IsNone() || Modifier.ReachMetres <= 0.0f))
	{
		return TEXT("enemies_in_reach_while_own_stack with no stack key or no reach. It would count nothing.");
	}

	// AN OFFSET IS HOW MUCH OF THE READING IS NOT COUNTED, AND THREE SCALES READ
	// IT. Issue #1686 for the class points; 2026-10-07 for the traps, whose
	// "each other trap" is an offset of 1; the Soul Collector keystone rework
	// (issue #2951) for the Fervour held, Heavy Urn's "above 50". An offset
	// anywhere else would be dropped with no error.
	if (Modifier.ScaleOffset < 0.0f)
	{
		return FString::Printf(
			TEXT("an offset of %.1f. An offset is how much of the reading is not "
				 "counted, and zero means all of it is."),
			Modifier.ScaleOffset);
	}
	if (Modifier.ScaleOffset > 0.0f
		&& Modifier.Scale != ECataclysmStatScale::PerClassPointSpent
		&& Modifier.Scale != ECataclysmStatScale::PerTrapActive
		&& Modifier.Scale != ECataclysmStatScale::PerPointOfClassResourceHeld)
	{
		return FString::Printf(
			TEXT("an offset of %.1f on a scale that does not read one. Only class_points_spent, traps_active and "
				 "class_resource_held count from a threshold."),
			Modifier.ScaleOffset);
	}

	return FString();
}

FCataclysmStatBreakdown UCataclysmStatPipeline::Accumulate(
	float Base,
	const TArray<FCataclysmStatModifier>& Modifiers,
	const FGameplayTagContainer& SkillTags,
	const FCataclysmStatConditions& State)
{
	FCataclysmStatBreakdown Out;
	Out.Base = Base;
	Out.MoreMultiplier = 1.0f;

	for (const FCataclysmStatModifier& Modifier : Modifiers)
	{
		if (!ModifierApplies(Modifier, SkillTags, State))
		{
			continue;
		}

		// WHAT IT IS WORTH RIGHT NOW, WHICH IS NOT ALWAYS WHAT IT SAYS. Issue
		// #968. A modifier whose size grows with the character's state -- "+1%
		// increased Attack Damage per point for every 5% of your maximum health
		// that is missing" -- is worth its value times however many whole steps
		// of that state the character currently has.
		//
		// ONE PLACE, BEFORE THE BUCKETS, so all three get the same treatment and
		// none of them has to know that a value can scale.
		//
		// A FIXED MODIFIER ANSWERS ITS OWN VALUE, so nothing that existed before
		// that issue changes by a single number.
		const float Value = ScaledValue(Modifier, State);

		switch (Modifier.Bucket)
		{
		case ECataclysmStatBucket::Flat:
			Out.Flat += Value;
			break;

		case ECataclysmStatBucket::Increased:
			// Everything here adds together and multiplies exactly once, which
			// is what gives this bucket its diminishing returns.
			Out.SumOfIncreases += Value;
			break;

		case ECataclysmStatBucket::More:
			if (!CanGrantMore(Modifier.Source))
			{
				// Ignored rather than clamped. Honouring it would break the rule
				// the whole three-bucket split rests on.
				++Out.RejectedMoreCount;
				UE_LOG(LogCataclysm, Warning,
					   TEXT("Stat pipeline ignored a More multiplier: %s"),
					   *ValidateModifier(Modifier));
				break;
			}
			{
				float MoreValue = Value;
				if (MoreValue < LessMultiplierFloor)
				{
					// Clamped rather than ignored. Ignoring would make the stat
					// larger than the data asked for; clamping keeps the
					// direction and preserves the invariant that no Less
					// multiplier zeroes or inverts a stat.
					++Out.ClampedLessCount;

					// WARNED ONLY WHEN THE WRITTEN VALUE ASKS THE IMPOSSIBLE.
					// Issue #1984. `MoreValue` is the value after the scale, so a
					// row written at -25 for each second stood still passes the
					// floor after four seconds of ordinary play: "All damage dealt
					// is reduced by 15%-25% for each second you stand still" is
					// written that way so the floor keeps it from becoming an off
					// switch. That clamp is the row working, and warning on it
					// logged a line on every hit. `Modifier.Value` is what the
					// author wrote, and nothing refuses a data row written at or
					// below -99: `tools/generate_datatables.py` checks a stat row's
					// value against its sentence and not against this floor, and
					// `ValidateModifier`, which does refuse one, is asked only by
					// `UCataclysmAbilitySystemComponent::AddStatModifier`. So that
					// is the case still warned. Both cases are counted.
					if (Modifier.Value < LessMultiplierFloor)
					{
						UE_LOG(LogCataclysm, Warning,
							   TEXT("Stat pipeline clamped a Less multiplier from "
									"%.1f%% to %.1f%%: %s"),
							   MoreValue, LessMultiplierFloor,
							   *ValidateModifier(Modifier));
					}
					MoreValue = LessMultiplierFloor;
				}
				// Each source multiplies on its own. They are NOT summed first,
				// which is the whole difference from the bucket above: two 50%
				// More multipliers give 2.25x where two 50% increases give 2.0x.
				Out.MoreMultiplier *= 1.0f + MoreValue / 100.0f;
				++Out.MoreSourceCount;
			}
			break;

		case ECataclysmStatBucket::Removed:
			// A REMOVAL CARRIES NO AMOUNT, SO ONLY THAT ONE ARRIVED IS KEPT.
			// Issue #1791. `Evaluate` reads the count; the value worked out
			// above is not read.
			if (!CanGrantMore(Modifier.Source))
			{
				// Ignored, for the reason a refused More multiplier is: an
				// ordinary affix may not take a stat away any more than it may
				// multiply one.
				UE_LOG(LogCataclysm, Warning,
					   TEXT("Stat pipeline ignored a removal: %s"),
					   *ValidateModifier(Modifier));
				break;
			}
			++Out.RemovedCount;
			break;
		}
	}

	return Out;
}

FCataclysmStatBreakdown UCataclysmStatPipeline::Evaluate(
	float Base,
	const TArray<FCataclysmStatModifier>& Modifiers,
	const FGameplayTagContainer& SkillTags,
	const FCataclysmStatConditions& State)
{
	FCataclysmStatBreakdown Out = Accumulate(Base, Modifiers, SkillTags, State);

	Out.Final = (Out.Base + Out.Flat)
			  * (1.0f + Out.SumOfIncreases / 100.0f)
			  * Out.MoreMultiplier;

	// A REMOVED STAT IS WORTH NOTHING, WHATEVER THE BUCKETS MADE OF IT. Issue
	// #1791, in the project owner's words: "Just multiply the final number of
	// the original formula by 0." LAST, so every step above stays in the
	// breakdown and a character sheet can show what the stat would have been.
	if (Out.RemovedCount > 0)
	{
		Out.Final *= 0.0f;
	}

	return Out;
}
