// Copyright Stephen Dubois. All Rights Reserved.

#include "Items/CataclysmEnchantmentRenames.h"

#include "Items/CataclysmItem.h"
#include "UObject/UnrealType.h"

const TMap<FName, FName>& FCataclysmEnchantmentRenames::Aliases()
{
	// OLD NAME, THEN THE ROW IT MEANS NOW. One line per renamed row.
	//
	// THE FIFTEEN OF b628582e, the pass that made "critical hits" read "critical
	// strikes" (#660). Then the three of 10243aa6 (#1512): a number inside the
	// first 48 characters of the retaliation row, and the two class-point rows
	// reworded. Rebuilt on 2026-09-30 by walking both enchantment tables'
	// history and pairing rows by position.
	//
	// NOT HERE, AND ON PURPOSE: the two rows deleted with no successor, in
	// b620c049 (block against area damage) and 261a4b2a (the two minion-count
	// rows merged). There is no row for their names to mean.
	//
	// AND ONE ON 2026-10-06, the owner's approved reword: "Nearby enemies gain
	// 20%-40% resistances" became "Enemies within 5 metres gain 20%-40%
	// resistances", so that its row could state the distance it acts on.
	//
	// AND ONE ON 2026-10-07, the owner's approved reword: "DoTs last 2x-4x as
	// long on you" became "DoTs on you have 100%-300% more duration", so that
	// its sentence states the range its row holds in the form every reader of
	// a range already reads.
	//
	// AND ONE ON 2026-10-08, the owner's approved reword of Divine
	// Retribution's ten-piece bonus, so that its sentence states the five
	// seconds its row waits. The old sentence opened "Every 10 seconds".
	//
	// AND ONE ON 2026-10-24, the owner's reword of 2026-10-23 (#2235): "While moving,
	// your DoTs deal 20%-40% increased damage" became "While the enemy is moving, your
	// DoTs on them deal 20%-40% more damage", the owner's words being "Pretty sure this
	// was originally meant to be while the enemy is moving your dots on them deal
	// 20-40% MORE damage." The same roll now means 20-40 more on each tick the target moves.
	//
	// AND ONE ON 2026-10-28, the owner's reword of 2026-09-12 (#1618): "50% less tick
	// rate for your leech effects" became "Your leech pays out 50% more slowly", the
	// owner's proposed wording, which they said "must land in the same change as the
	// build, not before it". Leech has no ticks; the row's -50 has meant a pay-out of
	// 6 seconds where it was 3 since the build of 2026-10-08, and the words now say so.
	static const TMap<FName, FName> Table = {
		{TEXT("Positive_Divine_Retribution_10_Piece_Bonus_Every_10_se"),
		 TEXT("Positive_Divine_Retribution_10_Piece_Bonus_Every_5_sec")},
		{TEXT("Negative_DoTs_last_2x_4x_as_long_on_you"),
		 TEXT("Negative_DoTs_on_you_have_100_300_more_duration")},
		{TEXT("Negative_Nearby_enemies_gain_20_40_resistances"),
		 TEXT("Negative_Enemies_within_5_metres_gain_20_40_resistances")},
		{TEXT("Positive_Critical_hits_grant_a_stack_of_power_increasing"),
		 TEXT("Positive_Critical_strikes_grant_a_stack_of_power_increasi")},
		{TEXT("Positive_Your_first_critical_hit_against_each_enemy_deals"),
		 TEXT("Positive_Your_first_critical_strike_against_each_enemy_de")},
		{TEXT("Positive_When_your_class_resource_is_full_critical_hit_c"),
		 TEXT("Positive_When_your_Fervour_is_full_critical_strike_chanc")},
		{TEXT("Positive_Spell_critical_hits_deal_50_100_increased_dama"),
		 TEXT("Positive_Spell_critical_strikes_deal_50_100_increased_d")},
		{TEXT("Positive_Critical_hit_chance_is_increased_by_20_40_agai"),
		 TEXT("Positive_Critical_strike_chance_is_increased_by_20_40_a")},
		{TEXT("Positive_Critical_hits_apply_2_4_additional_bleed_stacks"),
		 TEXT("Positive_Your_critical_strikes_always_cause_bleeding")},
		{TEXT("Positive_Your_critical_hits_ignore_20_40_of_enemy_armor"),
		 TEXT("Positive_Your_critical_strikes_ignore_20_40_of_enemy_ar")},
		{TEXT("Positive_Critical_hits_restore_2_4_of_your_maximum_HP"),
		 TEXT("Positive_Critical_strikes_restore_2_4_of_your_maximum_H")},
		{TEXT("Positive_Critical_hits_apply_a_random_DoT_to_the_target"),
		 TEXT("Positive_Critical_strikes_apply_a_random_DoT_to_the_targe")},
		{TEXT("Positive_Critical_hits_have_a_15_30_chance_to_reset_you"),
		 TEXT("Positive_Critical_strikes_have_a_15_30_chance_to_reset")},
		{TEXT("Negative_Critical_hits_trigger_a_0_5_1_second_global_cool"),
		 TEXT("Negative_Critical_strikes_trigger_a_1_2_second_global_coo")},
		{TEXT("Negative_Non_critical_hits_deal_20_35_less_damage"),
		 TEXT("Negative_Non_critical_strikes_deal_20_35_less_damage")},
		{TEXT("Negative_Your_critical_hit_chance_cannot_exceed_30_50"),
		 TEXT("Negative_Your_critical_strike_chance_cannot_exceed_30_50")},
		{TEXT("Negative_Critical_hits_drain_3_6_of_your_current_HP"),
		 TEXT("Negative_Critical_strikes_drain_3_6_of_your_current_HP")},
		{TEXT("Negative_Critical_hits_have_a_20_35_chance_to_trigger_a"),
		 TEXT("Negative_Critical_strikes_have_a_20_35_chance_to_trigge")},
		{TEXT("Positive_Your_retaliation_damage_is_increased_by_5_10_f"),
		 TEXT("Positive_Your_retaliation_damage_is_increased_by_2_4_fo")},
		{TEXT("Negative_Your_skills_deal_5_10_less_damage_for_every_cl"),
		 TEXT("Negative_Your_skills_deal_3_5_less_damage_for_every_20")},
		{TEXT("Negative_Each_class_point_above_50_reduces_your_maximum_H"),
		 TEXT("Negative_Your_maximum_HP_is_reduced_by_3_5_for_every_20")},
		// THE THIRTEEN REWORDS the owner approved on 2026-09-30, from the #1833
		// survey: sentences that counted stacks the one-stack rule does not allow,
		// or that said something the engine already does. One of them renames a
		// row the "critical strikes" pass had renamed already; its earlier line
		// above now points at the new name too, so nothing chains.
		{TEXT("Positive_Poison_stacks_on_an_enemy_reduce_their_damage_ou"),
		 TEXT("Positive_Poisoned_enemies_deal_2_4_less_damage")},
		{TEXT("Positive_Enemies_with_5_or_more_bleed_stacks_take_20_40"),
		 TEXT("Positive_Bleeding_enemies_take_20_40_increased_damage_f")},
		{TEXT("Positive_Critical_strikes_apply_2_4_additional_bleed_stac"),
		 TEXT("Positive_Your_critical_strikes_always_cause_bleeding")},
		{TEXT("Positive_When_an_enemy_dies_with_bleed_stacks_the_stacks"),
		 TEXT("Positive_When_a_bleeding_enemy_dies_its_bleed_spreads_to")},
		{TEXT("Positive_Enemies_with_5_or_more_poison_stacks_are_slowed"),
		 TEXT("Positive_Poisoned_enemies_are_slowed_by_30_50")},
		{TEXT("Positive_Your_bleed_stacks_also_reduce_enemy_movement_spe"),
		 TEXT("Positive_Bleeding_enemies_move_5_10_slower")},
		{TEXT("Positive_Every_time_you_apply_a_DOT_instead_add_2_4_stac"),
		 TEXT("Positive_Your_damage_over_time_effects_deal_50_100_more")},
		{TEXT("Positive_Necrosis_stacks_reduce_enemy_maximum_HP_by_1_2"),
		 TEXT("Positive_Enemies_with_Necrosis_have_1_2_less_maximum_he")},
		{TEXT("Positive_Each_void_splinter_stack_on_an_enemy_increases_y"),
		 TEXT("Positive_You_deal_3_5_more_damage_to_an_enemy_carrying")},
		{TEXT("Positive_Your_energy_shield_absorbs_10_20_of_HP_damage"),
		 TEXT("Positive_You_take_10_20_less_damage_from_bleeding")},
		{TEXT("Positive_Your_movement_abilities_no_longer_share_a_cooldo"),
		 TEXT("Positive_Your_movement_ability_has_2_charges")},
		{TEXT("Positive_Your_melee_skills_have_20_40_increased_reach"),
		 TEXT("Positive_Your_melee_skills_have_50_100_centimetres_reach")},
		{TEXT("Negative_You_cannot_cure_or_reduce_bleed_stacks_on_yourse"),
		 TEXT("Negative_Bleeding_on_you_lasts_50_100_longer")},
		{TEXT("Positive_While_moving_your_DoTs_deal_20_40_increased_d"),
		 TEXT("Positive_While_the_enemy_is_moving_your_DoTs_on_them_dea")},
		{TEXT("Negative_50_less_tick_rate_for_your_leech_effects"),
		 TEXT("Negative_Your_leech_pays_out_50_more_slowly")},
		//
		// AND SEVEN ON 2026-11-17, the owner's review of the drafted wording (#913,
		// #1609). Three healing drawbacks and benefits now name regeneration and
		// leech, which they always reduced; four sentences drop "stacks", which the
		// one-stack rule does not allow on an ailment. N027's words were put in a new
		// order and P215 keeps its 1-2 roll, both ruled the same day, so that every
		// name is unique and every number the row holds is in its words. No row's
		// numbers changed.
		{TEXT("Negative_Healing_effects_on_you_are_reduced_by_30_50"),
		 TEXT("Negative_Healing_regeneration_and_leech_on_you_are_reduc")},
		{TEXT("Negative_Healing_effects_are_reduced_by_50_75"),
		 TEXT("Negative_All_healing_regeneration_and_leech_on_you_is_re")},
		{TEXT("Positive_Disease_effects_reduce_enemy_healing_by_50_100"),
		 TEXT("Positive_Diseased_enemies_healing_regeneration_and_leec")},
		{TEXT("Positive_Bleed_stacks_you_apply_deal_30_60_increased_da"),
		 TEXT("Positive_Bleed_you_apply_deals_30_60_increased_damage")},
		{TEXT("Positive_Poison_stacks_you_apply_have_30_60_increased_d"),
		 TEXT("Positive_Poison_you_apply_lasts_30_60_longer")},
		{TEXT("Positive_Bleed_stacks_you_apply_have_50_100_increased_d"),
		 TEXT("Positive_Bleed_you_apply_lasts_50_100_longer")},
		{TEXT("Positive_Traps_apply_1_2_bleed_stacks_to_all_enemies_caug"),
		 TEXT("Positive_Traps_cause_a_bleed_of_1_2_times_normal_strength")},
		//
		// AND SIX ON 2026-11-17 LATER THE SAME DAY, the owner's ruling on #1498: the six light set drawbacks are doubled,
		// each to what it would have cost at two pieces had it been paid per piece. The number sits in each sentence's
		// first 48 characters, so each row is renamed. Archon's Aegis and Warlord's Will share one sentence, told apart
		// by the generator's `_1`.
		{TEXT("Negative_Your_movement_speed_is_reduced_by_10"),
		 TEXT("Negative_Your_movement_speed_is_reduced_by_20")},
		{TEXT("Negative_Your_movement_speed_is_reduced_by_10_1"),
		 TEXT("Negative_Your_movement_speed_is_reduced_by_20_1")},
		{TEXT("Negative_Your_health_is_reduced_by_10"),
		 TEXT("Negative_Your_health_is_reduced_by_20")},
		{TEXT("Negative_You_take_10_more_damage_from_all_sources"),
		 TEXT("Negative_You_take_20_more_damage_from_all_sources")},
		{TEXT("Negative_Ranged_attacks_deal_20_more_damage_to_you"),
		 TEXT("Negative_Ranged_attacks_deal_40_more_damage_to_you")},
		{TEXT("Negative_All_buffs_you_apply_to_yourself_now_last_25_les"),
		 TEXT("Negative_All_buffs_you_apply_to_yourself_now_last_50_les")},
		//
		// AND FOUR ON 2026-11-21, issue #2787 branch B: the owner's ruling of 2026-11-20 removed every count cap on
		// what reserves the class resource, and each enchantment that raised or lowered a cap now lowers or raises the
		// reserve instead, "Lower the reserve instead". A new sentence, so a new name; the weights did not change. Each
		// old name points straight at the final one, with no step between: the first wording, "less" and "more",
		// became "reduced" and "increased" by the coordinating session's ruling of 2026-11-21, before anything
		// shipped it.
		{TEXT("Positive_Add_2_4_to_your_maximum_minion_count"),
		 TEXT("Positive_Your_minions_reserve_15_30_reduced_Fervour")},
		{TEXT("Negative_Minus_2_4_to_your_max_minion_count"),
		 TEXT("Negative_Your_minions_reserve_25_65_increased_Fervour")},
		{TEXT("Positive_Add_1_3_to_your_max_deployable_count"),
		 TEXT("Positive_Your_deployables_reserve_15_30_reduced_Fervour")},
		{TEXT("Positive_Your_trap_skills_get_1_6_to_max_trap_count"),
		 TEXT("Positive_Your_traps_reserve_5_25_reduced_Fervour")},
		//
		// AND NINE ON 2026-11-25, issue #2883 (D8 of the approved affix range proposal, accepted by the
		// coordinating session on 2026-11-25): thirteen enchantments whose numbers became whole, nine of them
		// inside the first 48 characters. The rate of each is unchanged except where D8 states it: durations
		// of 0.5-1.5 seconds became 1-2. Each older name above that pointed at one of these now points straight
		// at the newest, with no step between.
		{TEXT("Positive_Your_damage_is_increased_by_0_01_0_05_permanen"),
		 TEXT("Positive_Your_damage_is_increased_by_1_5_permanently_fo")},
		{TEXT("Positive_Your_maximum_HP_is_increased_by_0_01_0_05_perm"),
		 TEXT("Positive_Your_maximum_HP_is_increased_by_1_5_permanentl")},
		{TEXT("Positive_Each_class_point_spent_above_100_grants_0_5_1"),
		 TEXT("Positive_Every_2_class_points_spent_above_100_grant_1_2")},
		{TEXT("Positive_Your_melee_skills_have_0_5_1_metre_reach"),
		 TEXT("Positive_Your_melee_skills_have_50_100_centimetres_reach")},
		{TEXT("Negative_Your_skills_deal_1_5_2_5_less_damage_for_every"),
		 TEXT("Negative_Your_skills_deal_3_5_less_damage_for_every_20")},
		{TEXT("Negative_Your_maximum_HP_is_reduced_by_1_5_2_5_for_ever"),
		 TEXT("Negative_Your_maximum_HP_is_reduced_by_3_5_for_every_20")},
		{TEXT("Positive_Your_heavy_attack_cooldown_is_reduced_by_0_5_1_5"),
		 TEXT("Positive_Critical_strikes_grant_your_heavy_attack_10_20")},
		{TEXT("Negative_Point_blank_AOE_skills_have_a_0_75_1_5_second_ca"),
		 TEXT("Negative_Point_blank_AOE_skills_have_a_1_2_second_cast_de")},
		{TEXT("Negative_Critical_strikes_trigger_a_0_5_1_second_global_c"),
		 TEXT("Negative_Critical_strikes_trigger_a_1_2_second_global_coo")},
		//
		// AND ONE ON 2026-11-26, the owner's choice: "10%-20% of bleed damage you
		// take is taken from your energy shield instead of your health" became "You
		// take 10%-20% less damage from bleeding", because under the owner's rule of
		// the same day a bleed deals nothing while the shield stands, so the old row
		// could do nothing. The row it had been renamed from (above) now points at
		// the new name too, so nothing chains.
		{TEXT("Positive_10_20_of_bleed_damage_you_take_is_taken_from_y"),
		 TEXT("Positive_You_take_10_20_less_damage_from_bleeding")},
		//
		// AND TWO ON 2026-11-27, ruled by the coordinating session under the owner's
		// choice "Reserve, don't drain": auras reserve maximum mana while on instead
		// of draining it a second, so the two sentences about an aura's mana per
		// second became sentences about what it reserves. "Your aura costs 30%-50%
		// less mana per second" became "Your auras reserve 30%-50% less mana", and
		// "Your auras cost 100%-200% increased mana per second" became "Your auras
		// reserve 50%-100% increased mana". Neither old name was itself renamed
		// from an earlier one, so nothing chains.
		{TEXT("Positive_Your_aura_costs_30_50_less_mana_per_second"),
		 TEXT("Positive_Your_auras_reserve_30_50_less_mana")},
		{TEXT("Negative_Your_auras_cost_100_200_increased_mana_per_sec"),
		 TEXT("Negative_Your_auras_reserve_50_100_increased_mana")},
		// AND ONE ON 2026-12-21 (issue #3021), when an aura began to reserve a percentage of maximum mana: "Each aura you
		// hold reserves 5-15 less mana" became "Each aura you hold reserves 2.5%-7.5% less of your maximum mana". An item
		// stores its roll as a position in the range, so a saved item keeps its place in the new one.
		{TEXT("Positive_Each_aura_you_hold_reserves_5_15_less_mana"),
		 TEXT("Positive_Each_aura_you_hold_reserves_2_5_7_5_less_of_yo")},
		//
		// AND ONE ON 2026-12-02, the Saboteur rework approved by the coordinating
		// session that day under the owner's ruling that gadgets stand until
		// destroyed: a gadget has no life to lengthen, so "Gadgets last 30%-60%
		// longer" became "Gadgets have a 30%-60% chance to silence enemies they
		// hit", the same range (`tools/reapply_saboteur_rework_workbook.py`, which
		// says why a silence). The old name was not itself renamed from an earlier
		// one, so nothing chains.
		{TEXT("Positive_Gadgets_last_30_60_longer"),
		 TEXT("Positive_Gadgets_have_a_30_60_chance_to_silence_enemies")},
		//
		// AND FOUR ON 2026-12-09, issue #3201: the four enchantments that acted at the
		// player's death act when health falls below a line, the sentences the owner
		// approved ("Yes, use these (Recommended)"), each with "(1 minute cd)" after it
		// (`tools/apply_death_enchantments_at_low_health_2026_12_09.py`). None of the
		// four old names was itself renamed from an earlier one, so nothing chains.
		{TEXT("Positive_When_you_die_all_your_active_traps_and_gadgets"),
		 TEXT("Positive_When_your_health_falls_below_25_all_your_activ")},
		{TEXT("Positive_When_you_die_all_active_DoTs_on_nearby_enemies"),
		 TEXT("Positive_When_your_health_falls_below_25_all_damage_ove")},
		{TEXT("Negative_On_death_all_nearby_enemies_are_healed_for_10_2"),
		 TEXT("Negative_When_your_health_falls_below_50_nearby_enemies")},
		{TEXT("Negative_When_you_die_all_your_buffs_are_removed"),
		 TEXT("Negative_When_your_health_falls_below_50_all_your_buffs")},
		//
		// AND FIVE ON 2026-12-16, when Heavy skills lost their cooldowns (the owner's "No cooldown, slower swing"):
		// the five enchantments that reset, cut or added charges to a Heavy cooldown give Heavy skills attack speed
		// or damage instead (`tools/apply_heavy_cooldown_rows_to_attack_speed_2026_12_16.py`). The critical strike
		// row was itself renamed on 2026-11-25 (above, "0_5_1_5"); that line now points at its new name too, so
		// nothing chains.
		{TEXT("Positive_Blocking_an_attack_has_a_20_40_chance_to_reset"),
		 TEXT("Positive_Blocking_an_attack_grants_your_heavy_attack_20")},
		{TEXT("Positive_Hitting_a_staggered_enemy_resets_your_heavy_atta"),
		 TEXT("Positive_Your_heavy_attack_deals_25_more_damage_to_stagg")},
		{TEXT("Positive_Your_heavy_attack_cooldown_is_reduced_by_1_2_sec"),
		 TEXT("Positive_Critical_strikes_grant_your_heavy_attack_10_20")},
		{TEXT("Positive_Your_heavy_attack_has_1_2_additional_charges"),
		 TEXT("Positive_Your_heavy_attack_has_10_20_increased_attack_s")},
		{TEXT("Positive_Using_Recoil_Dash_resets_your_heavy_attack_s_coo"),
		 TEXT("Positive_Using_Recoil_Dash_grants_your_heavy_attack_30_i")},
		//
		// AND NINETEEN ON 2026-12-18, Fervour slice A: the coordinating session's ruling of 2026-12-17, under the owner's
		// request "let's add an affix for increased fervour and a negative enchantment for reduced fervour", that every
		// player-visible "class resource" says Fervour. Each sentence changed those two words and nothing else, inside its
		// first 48 characters, so each row is renamed; weights, ranges, tags and effects are unchanged. The "critical hits"
		// line above that pointed at the class-resource-is-full critical strike row now points at its newest name, so
		// nothing chains. The learned enchantments a save holds are renamed by the same table (`NameListFields`).
		{TEXT("Positive_When_your_class_resource_is_full_your_next_skil"),
		 TEXT("Positive_When_your_Fervour_is_full_your_next_skill_deals")},
		{TEXT("Positive_When_your_class_resource_is_full_critical_strik"),
		 TEXT("Positive_When_your_Fervour_is_full_critical_strike_chanc")},
		{TEXT("Positive_When_your_class_resource_hits_zero_gain_20_40"),
		 TEXT("Positive_When_your_Fervour_hits_zero_gain_20_40_increa")},
		{TEXT("Positive_When_your_class_resource_hits_zero_instantly_re"),
		 TEXT("Positive_When_your_Fervour_hits_zero_instantly_restore_2")},
		{TEXT("Positive_When_your_class_resource_hits_zero_all_skill_co"),
		 TEXT("Positive_When_your_Fervour_hits_zero_all_skill_cooldowns")},
		{TEXT("Positive_Your_class_resource_generates_20_40_faster"),
		 TEXT("Positive_Your_Fervour_generates_20_40_faster")},
		{TEXT("Positive_Your_maximum_class_resource_is_increased_by_20"),
		 TEXT("Positive_Your_maximum_Fervour_is_increased_by_20_40")},
		{TEXT("Positive_Your_class_resource_does_not_decay_out_of_combat"),
		 TEXT("Positive_Your_Fervour_does_not_decay_out_of_combat")},
		{TEXT("Positive_Blocking_an_attack_generates_5_10_of_your_clas"),
		 TEXT("Positive_Blocking_an_attack_generates_5_10_of_your_Ferv")},
		{TEXT("Positive_Each_skill_use_generates_1_3_of_your_maximum_c"),
		 TEXT("Positive_Each_skill_use_generates_1_3_of_your_maximum_F")},
		{TEXT("Positive_When_your_class_resource_is_full_gain_10_20_d"),
		 TEXT("Positive_When_your_Fervour_is_full_gain_10_20_damage_r")},
		{TEXT("Positive_When_your_class_resource_is_full_your_movement"),
		 TEXT("Positive_When_your_Fervour_is_full_your_movement_speed_i")},
		{TEXT("Positive_When_your_class_resource_is_above_75_all_skill"),
		 TEXT("Positive_When_your_Fervour_is_above_75_all_skills_cost")},
		{TEXT("Positive_Strike_skills_generate_5_10_of_your_class_reso"),
		 TEXT("Positive_Strike_skills_generate_5_10_of_your_Fervour_on")},
		{TEXT("Negative_Your_class_resource_generates_30_50_slower"),
		 TEXT("Negative_Your_Fervour_generates_30_50_slower")},
		{TEXT("Negative_Your_maximum_class_resource_is_reduced_by_20_40"),
		 TEXT("Negative_Your_maximum_Fervour_is_reduced_by_20_40")},
		{TEXT("Negative_Your_class_resource_decays_twice_as_fast"),
		 TEXT("Negative_Your_Fervour_decays_twice_as_fast")},
		{TEXT("Negative_Blocking_attacks_reduces_your_class_resource_by"),
		 TEXT("Negative_Blocking_attacks_reduces_your_Fervour_by_5_10")},
		{TEXT("Negative_Dodging_an_attack_drains_5_10_of_your_class_re"),
		 TEXT("Negative_Dodging_an_attack_drains_5_10_of_your_Fervour")},
		//
		// AND THREE ON 2026-12-23, bug batch 10: a repeat starts when the first blow has landed, so "twice at once" became
		// "twice" and Quench's "follows at once" became "follows". Weights, ranges, tags and effects are unchanged.
		{TEXT("Positive_Your_Earthquake_strikes_twice_at_once_the_secon"),
		 TEXT("Positive_Your_Earthquake_strikes_twice_the_second_strike")},
		{TEXT("Positive_Gravepoint_strikes_twice_at_once_but_deals_25"),
		 TEXT("Positive_Gravepoint_strikes_twice_but_deals_25_less_dam")},
		{TEXT("Positive_Quench_cuts_twice_a_second_cut_follows_at_once"),
		 TEXT("Positive_Quench_cuts_twice_a_second_cut_follows_for_60")},
	};
	return Table;
}

FName FCataclysmEnchantmentRenames::Current(FName Stored)
{
	const FName* Now = Aliases().Find(Stored);
	return Now ? *Now : Stored;
}

const TArray<FName>& FCataclysmEnchantmentRenames::NameListFields()
{
	static const TArray<FName> Fields = {FName(TEXT("LearnedEnchantments"))};
	return Fields;
}

namespace CataclysmEnchantmentRenamesWalk
{
	/**
	 * Point every name in one list at its current row. When any changed, sort the list by its text and keep each name
	 * once, so a record holding both a row's old and new name ends with the new name once. A list with nothing to rename
	 * is left exactly as it was, order included.
	 */
	int32 RenameInNameList(TArray<FName>& Names)
	{
		int32 Changed = 0;
		for (FName& Name : Names)
		{
			const FName Now = FCataclysmEnchantmentRenames::Current(Name);
			if (Now != Name)
			{
				Name = Now;
				++Changed;
			}
		}
		if (Changed > 0)
		{
			TArray<FName> Once;
			for (const FName Name : Names)
			{
				Once.AddUnique(Name);
			}
			Once.Sort(FNameLexicalLess());
			Names = MoveTemp(Once);
		}
		return Changed;
	}
}

int32 FCataclysmEnchantmentRenames::RenameInStruct(const UStruct* Struct, void* Memory)
{
	if (!Struct || !Memory)
	{
		return 0;
	}

	// A ROLLED ENCHANTMENT ITSELF: its two names, and nothing below them.
	if (Struct == FCataclysmRolledEnchantment::StaticStruct())
	{
		FCataclysmRolledEnchantment& Rolled = *static_cast<FCataclysmRolledEnchantment*>(Memory);
		int32 Changed = 0;
		for (FName* Name : {&Rolled.Positive, &Rolled.Negative})
		{
			const FName Now = Current(*Name);
			if (Now != *Name)
			{
				*Name = Now;
				++Changed;
			}
		}
		return Changed;
	}

	// ANY OTHER STRUCT: every struct field, every array of structs, and every list of row names `NameListFields` names.
	int32 Changed = 0;
	for (TFieldIterator<FProperty> It(Struct); It; ++It)
	{
		if (const FStructProperty* Inner = CastField<FStructProperty>(*It))
		{
			for (int32 Index = 0; Index < Inner->ArrayDim; ++Index)
			{
				Changed += RenameInStruct(Inner->Struct,
										  Inner->ContainerPtrToValuePtr<void>(Memory, Index));
			}
		}
		else if (const FArrayProperty* Array = CastField<FArrayProperty>(*It))
		{
			// A LIST OF ROW NAMES: the learned enchantments, which a save stores by their benefit rows. Without this a
			// renamed row a player had learned read as not learned, the record holding the old name (found 2026-12-18
			// for the Fervour rewords, the first rename since learning landed in #3408).
			if (CastField<FNameProperty>(Array->Inner) && NameListFields().Contains(Array->GetFName()))
			{
				Changed += CataclysmEnchantmentRenamesWalk::RenameInNameList(
					*Array->ContainerPtrToValuePtr<TArray<FName>>(Memory));
				continue;
			}
			const FStructProperty* Element = CastField<FStructProperty>(Array->Inner);
			if (!Element)
			{
				continue;
			}
			FScriptArrayHelper Helper(Array, Array->ContainerPtrToValuePtr<void>(Memory));
			for (int32 Index = 0; Index < Helper.Num(); ++Index)
			{
				Changed += RenameInStruct(Element->Struct, Helper.GetRawPtr(Index));
			}
		}
	}
	return Changed;
}

int32 FCataclysmEnchantmentRenames::RenameIn(UObject* Object)
{
	return Object ? RenameInStruct(Object->GetClass(), Object) : 0;
}
