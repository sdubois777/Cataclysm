// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmRowAreas.h"

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystemComponent.h"
#include "GameplayTagContainer.h"
#include "Items/CataclysmItem.h"

namespace CataclysmRowAreasList
{
	const TMap<FName, ECataclysmRowMetres>& RowMetres()
	{
		static const TMap<FName, ECataclysmRowMetres> Kinds = []()
		{
			TMap<FName, ECataclysmRowMetres> Made;
			const auto Add = [&Made](ECataclysmRowMetres Kind, std::initializer_list<const TCHAR*> Names)
			{
				for (const TCHAR* Name : Names)
				{
					Made.Add(FName(Name), Kind);
				}
			};

			Add(ECataclysmRowMetres::Area, {
				// What a row does in answer to an event. Only when the row names one skill's slot: see `OfTheSkillARowNames`.
				TEXT("smite_nearby"), TEXT("smite_nearby_by_hit"), TEXT("smite_nearby_of_recent_damage_taken"),
				TEXT("dot_remaining_nearby"), TEXT("use_hits_all_nearby"), TEXT("explode_victim_for_killing_blow"),
				TEXT("roll_skill_ailments"), TEXT("smite_nearby_by_armor"), TEXT("heal_nearby_enemies"),
				// Strikes. `strike_arc_at_least_degrees` states no metres: its rows' texts do. THE STRIKE GROWS ONLY WHEN THE
				// ROW MAKES IT A FULL CIRCLE (`UCataclysmStrikeSkill::RadiusIsAnAreaWithoutItsTag`), and a swing a row only
				// makes wider stays the weapon's reach.
				TEXT("melee_arc_full_circle"),
				TEXT("strike_arc_at_least_degrees"), TEXT("strike_rear_metres"), TEXT("strike_wave_metres"),
				TEXT("strike_rolls_out_as_a_ring"), TEXT("slam_opens_bowls_in_a_line"), TEXT("strike_wound_burst_metres"),
				TEXT("strike_tears_out_of_pinned_percent"), TEXT("strike_spin_left_where_cast"),
				TEXT("terrain_wall_ring_metres"), TEXT("consume_spread_cone_metres"),
				TEXT("trap_blast_grows_metres_per_second"), TEXT("zone_at_impact_seconds"),
				// Projectiles.
				TEXT("projectile_end_burst_metres"), TEXT("projectile_lobbed_radius_metres"),
				TEXT("projectile_swung_around_metres"), TEXT("projectile_skip_radius_metres"),
				// Movement skills. `shape_mode_leap` is Nail Down's vault, which pins all within 1.5 metres of its target.
				TEXT("movement_return_carries_metres"), TEXT("movement_leap_carries_metres"), TEXT("shape_mode_leap"),
				TEXT("movement_pulls_nearby_on_arrival"),
				// The allies inside a point-blank skill's own area, which has grown already.
				TEXT("aoe_skill_damage_to_nearby_allies_percent"),
				// Buffs, auras, summons and curses.
				TEXT("taunt_cone_metres"), TEXT("buff_stagger_shockwave_metres"), TEXT("aura_becomes_one_call"),
				TEXT("summon_arrival_damage_percent"), TEXT("debuff_signed_on_within_metres"),
				TEXT("debuff_burn_ticks_splash_percent"),
				// What helps one's own side.
				TEXT("buff_planted_as_banner_metres"), TEXT("buff_gadgets_volley_metres"),
				// The Void's skill enchantments. DENT'S TWO because the ground they widen is an area, as a trap's growing blast is.
				// SNATCH'S WAITING ARMS because they stay on the ground the skill struck, and are seen to.
				TEXT("hole_draws_within_metres"), TEXT("projectile_drags_first_within_metres"), TEXT("buff_end_drags_within_metres"),
				TEXT("store_bursts_at_end_within_metres"), TEXT("kill_frightens_within_metres"),
				TEXT("silence_ends_in_a_scream_within_metres"), TEXT("ground_recalled_within_metres"),
				TEXT("ground_closes_within_metres"), TEXT("aura_grows_where_enemies_die_within_metres"),
				TEXT("swap_sets_on_partner_within_metres"), TEXT("landing_seizes_the_next_within_metres"),
				TEXT("leap_hang_draws_within_metres"), TEXT("later_blow_drags_within_metres"),
				TEXT("strike_drags_the_splintered_within_metres"), TEXT("strike_own_ground_widens_metres"),
				TEXT("strike_own_ground_widest_metres"), TEXT("blink_changes_the_two_places"),
			});

			Add(ECataclysmRowMetres::Line, {
				TEXT("smite_line_by_hit"), TEXT("strike_line_metres"), TEXT("ground_star_length_metres"),
				TEXT("ground_forward_line_metres"), TEXT("terrain_crack_metres"), TEXT("terrain_thicket_line_metres"),
				TEXT("movement_sends_a_wave"), TEXT("movement_ploughs"), TEXT("movement_fissure_metres"),
				// The Void's rolling moon.
				TEXT("landing_rolls_on_metres"),
			});

			Add(ECataclysmRowMetres::Distance, {
				// Whom it picks.
				TEXT("dash_to_strongest_and_strike"), TEXT("movement_targets_an_enemy_within_metres"),
				TEXT("projectile_seeks_cursed_metres"), TEXT("projectile_hooks_furthest"), TEXT("flicker_chain_reach_metres"),
				TEXT("strike_cast_on_aimed_enemy_metres"), TEXT("buff_ring_on_aimed_enemy_metres"),
				TEXT("strike_dealt_by_minion_metres"), TEXT("aura_set_on_enemy_within_metres"),
				TEXT("blink_leaves_a_decoy_seconds"), TEXT("store_spend_strikes_nearest_other_metres"),
				TEXT("rear_hit_moves_behind_next_metres"), TEXT("buff_press_again_blow_percent_per_second"),
				TEXT("movement_leap_chain_reach_metres"), TEXT("strike_final_hit_reaches_struck_metres"),
				TEXT("strike_throws_beyond_reach_metres"), TEXT("debuff_ties_to_nearest_metres"),
				TEXT("deployable_shoots_weapon_percent"), TEXT("buff_set_on_enemy_within_metres"),
				TEXT("summon_charges_farthest_within_metres"), TEXT("buff_melee_hits_chain_metres"),
				TEXT("debuff_passes_to_more_enemies"),
				TEXT("strike_from_own_ground_metres"), TEXT("strike_carries_you_to_last_striker_metres"),
				TEXT("strike_moves_necrosis_metres"), TEXT("projectile_arcs_on_metres"), TEXT("shape_max_targets"),
				// What sets a trap off, or is caught.
				TEXT("trap_worn_rearm_seconds"), TEXT("buff_catches_projectiles_metres"),
				// How far something goes, is thrown or reaches.
				TEXT("knock_back_target"), TEXT("pull_toward_aim_metres"), TEXT("projectile_pierce_all"),
				TEXT("trap_thrown_metres"), TEXT("strike_thrown_metres"), TEXT("movement_goes_to_aim_without_target"),
				TEXT("movement_mark_at_aim_metres"), TEXT("movement_throws_the_weapon"), TEXT("summon_thrown_metres"),
				TEXT("projectile_orbit_metres"), TEXT("projectile_skip_metres"), TEXT("projectile_lands_at_aim"),
				TEXT("skill_range"), TEXT("movement_vaults_over_metres"), TEXT("projectile_break_bounce_metres"),
				TEXT("movement_rush_metres"), TEXT("projectile_rack_follows_aim_metres_per_second"),
				TEXT("strike_cast_at_aim_metres"), TEXT("strike_turns_carry_you_metres"), TEXT("buff_leaps_metres"),
				TEXT("projectile_carries_you"), TEXT("projectile_cast_through_commanded"),
				TEXT("ground_sweeps_forward_metres"), TEXT("charge_rebounds_metres"),
				TEXT("strike_recalls_the_thrown_axe_metres"), TEXT("blows_throw_instead_of_drag_metres"),
				TEXT("wall_bends_into_half_ring_metres"), TEXT("gathers_at_aim_within_metres"),
				TEXT("charge_extends_per_kill_metres"), TEXT("buff_ground_thrown_metres"),
				TEXT("buff_end_quick_short_grip_seconds"), TEXT("projectile_fired_from_a_gadget"),
				TEXT("detonated_minions_lance_metres"), TEXT("projectile_ring_at_once"),
				// THE VOID'S SKILL ENCHANTMENTS. Whom they pick, count or catch, and what sets them off.
				TEXT("strike_drags_its_target_from_metres"), TEXT("buff_swallows_a_shot_within_metres"),
				TEXT("hits_again_passes_on_within_metres"), TEXT("strike_also_cuts_splintered_within_metres"),
				TEXT("kill_below_passes_health_within_metres"), TEXT("curse_passes_on_within_metres"),
				TEXT("projectile_flies_on_after_a_kill_metres"), TEXT("buff_blows_throw_the_near_within_metres"),
				TEXT("pin_flies_on_within_metres"), TEXT("strike_throws_the_near_within_metres"),
				TEXT("inside_steps_on_within_metres"), TEXT("eye_bolt_within_metres"), TEXT("landing_drags_back_beyond_metres"),
				TEXT("rack_gathers_while_held"),
				// How far they drag, throw or go, and how fast.
				TEXT("hole_draws_metres_per_second"), TEXT("strike_drags_the_splintered_metres"),
				TEXT("ground_draws_metres_per_second"), TEXT("buff_blows_throw_the_near_metres"),
				TEXT("strike_throws_the_near_metres"), TEXT("ground_follows_aim_metres_per_second"),
				TEXT("leap_hang_draws_metres_per_second"), TEXT("later_blow_drags_metres"),
				// Where an aura stands.
				TEXT("aura_stands_around_permanent_minion"),
			});

			Add(ECataclysmRowMetres::NoSingleSkill, {
				TEXT("target_within_metres"), TEXT("opponent_within_metres"), TEXT("metres_to_target"),
				TEXT("enemies_in_reach_while_own_stack"), TEXT("arm_traps_nearby"), TEXT("trigger_traps_nearby"),
				TEXT("support_buff_shared_within_metres"), TEXT("self_buff_shared_within_metres"),
				TEXT("retaliation_radius_metres"), TEXT("ailment_spread_on_death"), TEXT("trap_pull_radius"),
				TEXT("melee_reach_centimetres"), TEXT("teleport_randomly"), TEXT("minion_death_blast_radius_metres"),
				TEXT("ground_pound_radius_metres"), TEXT("taunt_aura_radius_metres"), TEXT("time_lock_rift_radius_metres"),
				// Those whose text says "nearby" or "near you" and no figure.
				TEXT("nearby_allies_more_damage"), TEXT("damage_done_to_nearby_allies_taken_percent"),
				TEXT("ailment_spread_on_application"), TEXT("nearby_death"), TEXT("stun_near_the_dying"),
				TEXT("suffering_aura_mana_drain_immunity"), TEXT("blast_from_the_dying"),
			});
			return Made;
		}();
		return Kinds;
	}
}

TOptional<ECataclysmRowMetres> FCataclysmRowAreas::KindOf(FName Name)
{
	const ECataclysmRowMetres* Kind = CataclysmRowAreasList::RowMetres().Find(Name);
	return Kind ? TOptional<ECataclysmRowMetres>(*Kind) : TOptional<ECataclysmRowMetres>();
}

float FCataclysmRowAreas::GrownCm(FName Name, float StatedCm, const UCataclysmSkillTemplate& Skill)
{
	const TOptional<ECataclysmRowMetres> Kind = KindOf(Name);
	return Kind.IsSet() && Kind.GetValue() == ECataclysmRowMetres::Area && StatedCm > 0.0f
		? StatedCm * Skill.AreaOfEffectMultiplier()
		: StatedCm;
}

float FCataclysmRowAreas::OfTheSkillARowNames(const UAbilitySystemComponent* Holder, const FGameplayTagContainer& RowTags)
{
	static const FGameplayTag Slot = FGameplayTag::RequestGameplayTag(FName(TEXT("Slot")), /*ErrorIfNotFound=*/false);
	if (!Holder || !Slot.IsValid() || !RowTags.HasTag(Slot))
	{
		return 1.0f;
	}
	for (const FGameplayAbilitySpec& Spec : Holder->GetActivatableAbilities())
	{
		const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
		if (Skill && Skill->SkillTags.HasAll(RowTags))
		{
			return Skill->AreaOfEffectMultiplier();
		}
	}
	// NO SUCH SKILL HELD, as when it was taken off between its use and its end: what the row's own tags get.
	return UCataclysmSkillEffects::AsMultiplierForSkill(
		Holder, UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(), FName(UCataclysmItemModifiers::AreaOfEffectStat),
		RowTags);
}
