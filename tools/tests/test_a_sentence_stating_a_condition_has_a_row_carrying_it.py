"""A passive node whose sentence states a condition has a row carrying that condition.

WHY THIS EXISTS. `test_passive_effects_match_the_node_text.py` reads a row's condition against its node's words: a row
that carries a condition must find that condition's words in the sentence. It cannot see the reverse. A row whose
condition has been lost passes it, because a row with no condition is never asked. The Death trees' slice C4a
(2026-11-25) proved that: Death's Patience's row with its condition removed passed all 25 of its tests, and would have
paid Fervour on every kill. The coordinating session ruled a check of its own for the reverse direction, reading the same
phrase table, `CONDITION_WORDS`.

WHAT IS ASSERTED. For every sentence that rows answer to (a node's description, or a capstone option's), each condition
whose words the sentence says is carried by at least one of those rows, in `Condition` or `Condition2`. A JUDGEMENT on the
shape: the ruling's words were "a row ... carries a condition"; asking for THE condition the words state, on at least one
row, catches a lost condition as well and leaves a node free to have an unconditioned clause beside a conditioned one, as
Hunting Leap does. Measured on 2026-11-25, asking every row on such a sentence to carry some condition flagged 93 rows.

TWO NAMED LISTS, AND NOTHING ELSE IS EXCUSED. `TOO_GENERAL_TO_READ_BACKWARDS` holds the conditions whose words appear in
many sentences that state no such condition; each says how many it matched on 2026-11-25. `EXPRESSED_ANOTHER_WAY` holds
each remaining sentence that says a condition's words and carries it some other way: a stat whose meaning includes it, a
stack's own life or the event that grants it. Each says how. When this check was written it found no row in any tree
that had lost its condition.

A KNOWN LIMIT: THE CONDITIONS ON `TOO_GENERAL_TO_READ_BACKWARDS` ARE NOT CHECKED AT ALL, so a row that loses one of them
is still not caught. A later refinement, named by the coordinating session and not made now, is to read them by fuller
phrases, such as "below N% health", rather than by single words.
"""

from __future__ import annotations

import collections
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "tests"))

from test_passive_effects_match_the_node_text import (  # noqa: E402
    CONDITION_WORDS,
    EFFECTS_CSV,
    NODES_CSV,
    rows_of,
    words_of,
)

#: Conditions whose words are not read from a sentence back to its rows, because they appear in many sentences that state
#: no such condition. Measured 2026-11-25: how many sentences said the words and carried no such condition.
TOO_GENERAL_TO_READ_BACKWARDS = {
    "enemies_in_reach_at_least": "'within' (32): an area's size, 'within 2 seconds', and the scale enemies_in_reach",
    "health_below": "'below' (24): 'at or below', an enemy below a share, 'dropping below', a floor on a pool",
    "fervour_threshold_reached": "'or more fervour' (11): the same words class_resource_points_at_least is written with",
    "class_resource_points_at_least": "'or more fervour' (6): the same words fervour_threshold_reached is written with, "
                                      "and a spend of '10 or more Fervour at once'",
    "attacker_beyond_metres": "'more than' (7): 'no more than once every N seconds'",
    "opponent_within_metres": "'enemies within' (6): an area's size",
    "dual_wielding_outside_frenzy": "'dual wield only' (every dual-wield node): the words dual_wielding is written with; "
                                    "outside Frenzy is a second half the sentence states apart (the War trees' engine "
                                    "slice E2, 2026-11-27)",
}

#: (node, option, condition): how a sentence that says the condition's words carries it without that condition.
EXPRESSED_ANOTHER_WAY = {
    # WHAT AN ENEMY ASKS BEFORE IT ATTACKS, the Avatar of Madness' step 4: the stat is the 4 seconds.
    ("AvatarofMadness_capstone_200", "3", "mad_enemy_near"):
        "One of Them's mad enemy within 10 metres is counted where each enemy chooses (UCataclysmMadnessFear::DoesNotNotice, 2026-12-22)",
    # WHAT THE ENEMIES NEAR A STRUCK ONE TAKE, the Singularity's stage 3: the 2 metres say who else it reaches.
    ("Singularity_keystone_a_kB", "0", "target_neighbours_at_least"):
        "Shared Burden's 'every other enemy within 2 metres of it' is who takes the share (UCataclysmNeighbourHits, 2026-12-22)",
    ("Singularity_keystone_a_kC", "0", "target_neighbours_at_least"):
        "Common Fate's 'every other enemy within 2 metres of it' is who suffers the same (UCataclysmNeighbourHits, 2026-12-22)",
    ("Singularity_keystone_b_kC", "0", "target_neighbours_at_least"):
        "Lens' 'the most other enemies within 2 metres of it' is what its shots compare (ACataclysmProjectile, 2026-12-22)",
    ("Singularity_capstone_25", "3", "target_neighbours_at_least"):
        "Pressed Too Close's 'for each other enemy within 2 metres of it' sizes the chance (UCataclysmNeighbourHits, 2026-12-22)",
    ("Singularity_capstone_100", "3", "target_neighbours_at_least"):
        "Slow Crush's 'for each other enemy within 2 metres of it' sizes the damage (UCataclysmNeighbourHits, 2026-12-22)",
    ("Singularity_capstone_200", "3", "target_neighbours_at_least"):
        "One Body's 'every other enemy within 2 metres of it' is who the hit also strikes (UCataclysmNeighbourHits, 2026-12-22)",
    ("Singularity_keystone_c_kB", "0", "target_neighbours_at_least"):
        "A Crowd of One says what counts as a neighbour; its stat, lone_enemy_counts_as_a_crowd, raises the count the "
        "condition reads (UCataclysmNeighbours::Count, 2026-12-22)",
    ("Singularity_keystone_a_kA", "0", "target_neighbours_at_least"):
        "Crushed Together's 'for each other enemy within 2 metres of it' is a count that sizes its damage once the enemy "
        "has stopped (UCataclysmEnemyMoves::Settle, 2026-12-22), not a condition on a stat",
    ("Singularity_keystone_c_kB", "0", "target_stands_alone"):
        "A Crowd of One's 'any enemy with no other enemy within 4 metres of it' is asked by the same function, "
        "UCataclysmNeighbours::CountsAsACrowd (2026-12-22)",
    ("Berserker_dw_005", "0", "dual_wielding"):
        "Relentless' 'Dual wield only' is carried by its row's 'in_frenzy': Frenzy begins only for a character the "
        "dual_wielding condition holds for (Berserker_dw_001's frenzy_on_full_fervour), so a row under in_frenzy "
        "is a dual wielder's (engine slice E1 of the War trees, 2026-11-27)",
    ("Berserker_dw_007", "0", "dual_wielding"):
        "Dancing Blades' 'Dual wield only' is carried by its rows' 'in_frenzy', for the reason Relentless gives "
        "(engine slice E1 of the War trees, 2026-11-27)",
    ("Bulwark_basic_trunk_005", "0", "out_of_combat"):
        "Battle Scars' 'At 8 points: out of combat, your Fervour decays at 2.5 per second rather than 5' is carried by "
        "its stat, fervour_decay_out_of_combat_per_second, which is the decay out of combat and nothing else (the "
        "owner's Bulwark tree edit, 2026-12-21)",
    ("Shadow_capstone_50", "2", "target_rarity_at_least"):
        "Shadow Clone's 'Every third kill of an Elite or stronger' is the rung the kill counter asks of the slain "
        "creature (rarity rung 1 and up, UCataclysmShadowImages::NoteKillForShadowClone); its two rows are the count "
        "and the seconds, not stats a condition could gate (the Death line's finishing slice E, 2026-11-26)",
    ("Shadow_basic_spine_010", "0", "seconds_after_resource_full"):
        "Brim's 'Each time your Fervour reaches its maximum, your next hit is a critical strike' is an action row on "
        "the event `resource_full` (next_hit_critical), not a window after it; the words became a condition's when "
        "Lich Form's 'for 10 seconds' row was written (the Death line's finishing slice B, 2026-11-26)",
    ("Necromancer_basic_gr_a1", "0", "minion_within_metres_of_you"):
        "Interpose's 'one of your minions within 3 metres of you' is the reach the game searches for the minion that "
        "takes the hit (UCataclysmAbilitySystemComponent::InterposeReachCm), not a condition on a stat (the Death "
        "trees' slice C6e)",
    ("Necromancer_capstone_25", "3", "minion_within_metres_of_you"):
        "Strength in Numbers' 'each of your minions within 10 metres of it' is the reach round the enemy struck that the "
        "game searches for the minions that strike it (UCataclysmNecromancerArmy::StrikesWithYouReachCm), not a "
        "condition on a stat (the owner's Necromancer tree edit, 2026-12-21)",
    ("Necromancer_capstone_200", "2", "health_above"):
        "Eternal Army's 'while you are above 50% health' is the commander's health share its stat "
        "minion_cannot_die_above_health_percent 50 compares, read where a follower's health reaches nought "
        "(the Death trees' slice C6d2)",
    # THE WAR LINE'S, since the bundle 3 merge (2026-11-25), when this check first read the War trees.
    # THE SHADOW TREE'S SLICE S2 (2026-12-20).
    ("Shadow_keystone_spine_002", "0", "target_rarity_is"):
        "Perfect Hunter's 'Each enemy you kill' names every kill, not a rarity: its evasion stack is granted on the "
        "kill event with no condition",
    ("Bulwark_basic_trunk_000", "0", "target_rarity_is"):
        "the Bulwark's '1 for each enemy you kill' names every kill, not a rarity: one fervour_per_kill row with no "
        "condition (the final bundle's Bulwark kill Fervour, 2026-11-26)",
    ("Berserker_capstone_25", "2", "dual_wielding"):
        "entering Frenzy is the event; Frenzy begins only for a dual-wielding character (frenzy_on_full_fervour)",
    # CUT AND RUN, the owner's Berserker tree edit of 2026-12-21. Its row carries `dual_wielding` itself.
    ("Berserker_capstone_50", "2", "target_rarity_is"):
        "Cut and Run's 'each enemy you kill' names every kill, not a rarity: its move acts on the kill event under "
        "in_frenzy and dual_wielding",
    ("Berserker_capstone_100", "2", "dual_wielding"):
        "in_frenzy, which only a dual-wielding character enters",
    ("Berserker_dw_014", "0", "dual_wielding"):
        "in_frenzy, which only a dual-wielding character enters",
    # THE WAR TREES' ENGINE SLICES E2 AND E3 (2026-11-27), each for the reason the four above give.
    ("Berserker_dw_012", "0", "dual_wielding"):
        "Frenetic acts on frenzy_drained, which only Frenzy raises, and only a dual-wielding character enters Frenzy",
    ("Berserker_dw_012", "0", "in_frenzy"):
        "frenzy_drained is raised only by Frenzy's drain, so the row acts only in Frenzy",
    ("Berserker_dw_018", "0", "dual_wielding"):
        "Knife Dance acts on frenzy_drained, which only a dual wielder's Frenzy raises",
    ("Berserker_dw_ks_002", "0", "dual_wielding"):
        "Unstoppable Force's rows are under in_frenzy and on frenzy_entered, each only a dual wielder's",
    ("Berserker_dw_009", "0", "attack_at_full_fervour"):
        "Rapid Fire's 'Each time you attack at maximum Fervour' is its stack's event, attack_at_full_fervour, not a "
        "condition on it",
    ("Berserker_twoh_008", "0", "attack_at_full_fervour"):
        "Overwhelming Force's shockwave acts on the event attack_at_full_fervour",
    ("Berserker_twoh_015", "0", "attack_at_full_fervour"):
        "Killing Blow's execute acts on the event attack_at_full_fervour",
    ("Bulwark_basic_tw_t2_002", "0", "seconds_after_hit_taken"):
        "Martyrdom's 'for 5 seconds after taking a hit that reduces you below 50% HP' is a 5-second stack granted on "
        "health_falls_below, not a window after every hit",
    ("Berserker_trunk_012", "0", "class_resource_at_maximum"):
        "Bloodied's 'rather than only when Fervour is full' names the rule its row replaces below 30% health "
        "(berserking_on_every_melee_hit), not a condition on it",
    ("Berserker_twoh_011", "0", "wielding_two_handed_weapon"):
        "in_wrath, which only a character with a two-handed weapon enters (wrath_on_full_fervour)",
    ("Berserker_twoh_016", "0", "wielding_two_handed_weapon"):
        "in_wrath, which only a character with a two-handed weapon enters (wrath_on_full_fervour)",
    ("Berserker_trunk_000", "0", "out_of_combat"):
        "fervour_decay_out_of_combat_per_second is read only out of combat (FCataclysmWarFervour::OutOfCombatDecayStep)",
    ("Bulwark_basic_trunk_000", "0", "out_of_combat"):
        "fervour_decay_out_of_combat_per_second is read only out of combat (FCataclysmWarFervour::OutOfCombatDecayStep)",
    ("Bulwark_keystone_ic_t1", "0", "seconds_after_block"):
        "Riposte's stats are read at the block itself, 'after a successful block' being that moment",
    ("SoulCollector_capstone_200", "1", "class_resource_points_above"):
        "Wearer of the Dead's 'While above 100 Fervour' gates the kill, not a stat: it is judged in code at the kill "
        "(UCataclysmAbilitySystemComponent::HoldsTheFervourToWearModifiers) from the option's "
        "wear_modifiers_above_fervour_points row, which carries no condition (the Soul Collector tree's slice 3)",
    ("SoulCollector_capstone_200", "1", "class_resource_above"):
        "the same: Wearer of the Dead's Fervour gate is judged in code at the kill, and no row carries it",
    ("SoulCollector_capstone_200", "1", "health_above"):
        "the same, and its 'while above' names Fervour, not health",
    ("Masochist_keystone_fc_kA", "0", "health_above"):
        "Carnage's 'while above 75 Fervour' is judged where a kill grants its stack (UCataclysmStacks, strictly above "
        "CarnageClassResourceAbove), and names Fervour, not health",
    ("Masochist_keystone_fc_kA", "0", "class_resource_above"):
        "the same: the kill's grant of a Carnage stack judges the 75 Fervour in code, and no row carries it",
    ("Masochist_keystone_fc_kA", "0", "class_resource_points_above"):
        "the same, and already strictly above, as this condition is: flagged since the Soul Collector tree's slice 3 "
        "added the condition (2026-12-20)",
    ("Saboteur_basic_trunk_004", "0", "seconds_after_dodge"):
        "Slippery's 'After successfully evading, gain 3 Fervour' is a class_resource row on the dodge event itself "
        "(tools/reapply_saboteur_slippery_workbook.py), found missing by this check and built in window death3-w1's "
        "second pass",
    ("Shadow_basic_d_a0", "0", "target_rarity_at_least"):
        "Read the Blow's 'attacks from Elite and stronger enemies' is the attacker's rung on a blow taken, "
        "opponent_rarity_at_least (the Death trees' slice C6b3)",
    ("SoulCollector_basic_b_b2", "0", "target_rarity_at_least"):
        "Vigil Over the Strong's 'an Elite or stronger creature is within 15 metres' is a creature near the "
        "character, enemy_of_rarity_in_reach (the Death trees' slice C6b3)",
    ("Shadow_basic_c_b1", "0", "target_struck_by_your_movement_skill_within_seconds"):
        "Through and Through's 'Each enemy your movement skill hits' is its rows' required tag, Slot.Movement on "
        "fervour_per_enemy_hit, paid at the hit; it keeps no record over seconds (the Death trees' slice C6b2)",
    ("Shadow_basic_d_stem0", "0", "seconds_after_dodge"):
        "Slip's 'after you evade a hit' is its row's event, `dodge`, and its 'within 3 seconds' the charge's seconds "
        "(next_hit_critical), the Death trees' slice C6a",
    ("SoulCollector_capstone_200", "1", "target_rarity_at_least"):
        "Wearer of the Dead's 'an Elite or stronger creature' is read off the slain creature at the kill "
        "(RarityStep of 1 or more, in UCataclysmFervour::WearTheModifiersOf), as ruled (W4) in the Death trees' "
        "slice C4d3; its rows wait on the worn modifier instead",
    ("Shadow_keystone_b_kC", "0", "target_rarity_at_least"):
        "Death by Inches' 'counts as killing an Elite or stronger enemy' is met by the Boss's own rung, the kill "
        "credited against the Boss itself, as ruled (Q7 b) in the Death trees' slice C4d2",
    # THE SINGULARITY'S TREE, stage 1 (2026-12-21).
    ("Singularity_basic_b_b0", "0", "target_rarity_is"):
        "What They Weighed's 'Each enemy you kill' names every kill, not a rarity: one fervour_per_kill row with no "
        "condition",
    ("Singularity_basic_b_b1", "0", "target_rarity_is"):
        "What Is Left's 'Each enemy you kill' names every kill, not a rarity: mana on the kill event with no condition",
    ("Singularity_basic_a_stem0", "0", "target_has_another_enemy_within_metres"):
        "Shoulder to Shoulder's 'has another enemy within 2 metres of it' is asked by target_neighbours_at_least, whose "
        "distance is that tree's own 2 metres",
    ("Singularity_basic_b_b2", "0", "target_within_metres"):
        "The Gap It Left's 'within 4 metres of an enemy you killed' is a distance from the killed enemy and not from you, "
        "target_near_your_kill_within_seconds",
    ("AvatarofMadness_basic_c_a2", "0", "target_rarity_at_least"):
        "Stare It Down's 'Damage Reduction against Elite and stronger enemies' is the attacker's rung on a blow taken, "
        "opponent_rarity_at_least",
    ("Singularity_basic_c_a2", "0", "target_rarity_at_least"):
        "One to Face's 'Damage Reduction against Elite and stronger enemies' is the attacker's rung on a blow taken, "
        "opponent_rarity_at_least",
    ("Singularity_basic_d_b1", "0", "target_beyond_metres"):
        "Turned Aside's 'evasion chance against enemies more than 6 metres from you' is the attacker's distance on a blow "
        "taken, attacker_beyond_metres",
    # THE MAW'S TREE, step 1 (2026-12-22).
    ("TheMaw_basic_c_stem2", "0", "target_rarity_at_least"):
        "Wrestler's 'Damage Reduction against Elite and stronger enemies' is the attacker's rung on a blow taken, "
        "opponent_rarity_at_least",
    ("TheMaw_basic_c_b2", "0", "target_rarity_at_least"):
        "Red to the Wrists' 'while an Elite or stronger enemy is within 15 metres of you' is who stands near, "
        "enemy_of_rarity_in_reach",
    ("TheMaw_basic_c_c0", "0", "target_rarity_at_least"):
        "Loud Eater's 'after you eat an Elite or stronger enemy' is what was eaten, ate_an_elite_within_seconds",
    ("TheMaw_basic_d_c1", "0", "target_within_metres"):
        "Come Closer's 'Damage Reduction against enemies within 3 metres of you' is the attacker's distance on a blow taken, "
        "opponent_within_metres",
    # AND ITS STEP 2, THE BELLY (the same day).
    ("TheMaw_capstone_200", "1", "target_health_below"):
        "Jaws of the Abyss' 'every enemy below your eating limit' is what eating asks (UCataclysmEating::EatOutright)",
    ("TheMaw_capstone_25", "2", "target_neighbours_at_least"):
        "Spit It Out's 'every enemy within 2 metres of it' is where the meal lands (UCataclysmBelly::NoteSkillUse)",
    ("TheMaw_capstone_25", "2", "target_rarity_at_least"):
        "Spit It Out's 'when the meal was an Elite or stronger' is kept with the meal (FCataclysmMeal::bOfAnElite)",
    ("TheMaw_capstone_200", "2", "meals_held_at_least"):
        "All of It's 'when there are 10 meals in your belly' is asked before they are spat out (UCataclysmBelly::SpitAll)",
    ("TheMaw_capstone_25", "3", "belly_empty"):
        "First Bite's 'while your belly is empty' is asked where the reach is worked out (UCataclysmEating::ReachMetres)",
    # AND ITS STEP 3, THE OTHER KEYSTONES AND CHOICES (the same day).
    ("TheMaw_capstone_100", "2", "target_rarity_at_least"):
        "Bite Off More's 'an Elite or stronger enemy' is asked where the hit is heard (UCataclysmMawPrey::NoteHit)",
    ("TheMaw_capstone_50", "2", "target_neighbours_at_least"):
        "Mouth in the Ground's 'within 2 metres of its centre' is how wide a mouth eats (UCataclysmMawPrey::Step)",
    ("TheMaw_capstone_50", "2", "target_health_below"):
        "Mouth in the Ground's 'every enemy below your eating limit' is what eating asks (UCataclysmEating::EatOutright)",
    ("TheMaw_keystone_c_kB", "0", "target_rarity_at_least"):
        "Gnaw's 'an Elite or stronger enemy' is asked where the hit is heard (UCataclysmMawPrey::NoteHit)",
    ("TheMaw_keystone_c_kC", "0", "target_rarity_at_least"):
        "They Watched's 'an Elite or stronger enemy' is the one eaten (UCataclysmMawPrey::NoteEaten)",
    ("TheMaw_keystone_d_kC", "0", "target_health_below"):
        "Eat the Hand's 'an enemy below your eating limit' is what eating asks (UCataclysmMawPrey::TurnsTheHitAside)",
    ("TheMaw_keystone_spine_002", "0", "meals_held_at_least"):
        "Rich Meat's '2 separate meals in your belly' is what an Elite becomes, a figure and no condition",
    ("Singularity_capstone_50", "1", "target_neighbours_at_least"):
        "Binary's 'the most other enemies within 2 metres of it' chooses the enemy the second strike lands on "
        "(UCataclysmAreaStrikes::MostCrowdedNear) and is no condition on a bonus",
    ("SoulCollector_basic_b_a0", "0", "seconds_after_kill"):
        "Kill Chain's 'within 2 seconds of each other' is its stacks' 2-second life (own_stacks, StackSeconds 2)",
    ("SoulCollector_basic_c_b0", "0", "target_in_your_siphon"):
        "the stat siphon_enemies_deal_less_percent acts on the Siphon's members alone",
    ("SoulCollector_basic_c_stem0", "0", "target_in_your_siphon"):
        "the node that makes the Siphon, siphon_radius_metres",
    ("Masochist_capstone_25", "1", "skill_health_cost_above"):
        "'costs health' is what mana_pool_becomes_health does",
    # THE OWNER'S MASOCHIST TREE EDIT (2026-12-21).
    ("Masochist_basic_spine_007", "0", "skill_health_cost_above"):
        "Deeper Cuts' 'Your basic attack never costs health' says what the added cost leaves out, not a condition on it",
    ("Masochist_keystone_bt_kB", "0", "skill_health_cost_above"):
        "Exsanguinate's 'When a skill costs health' is judged where the cost is paid "
        "(UCataclysmAbilitySystemComponent::NoteHealthCostPaid), and what it strikes for grows with the cost",
    ("Masochist_keystone_ll_kC", "0", "class_resource_at_maximum"):
        "Low Life's 'when your Fervour is full' is one of the two things the second count does not change",
    ("Ritualist_capstone_25", "3", "target_carries_your_curse"):
        "curse_death_extra_imps is read on the death of an enemy carrying the curse",
    ("SoulCollector_basic_d_stem0", "0", "seconds_after_fervour_spent"):
        "stacks granted on fervour_spent of 10 or more, each lasting 4 seconds (own_stacks)",
    ("SoulCollector_capstone_100", "1", "class_resource_at_maximum"):
        "Phylactery's 'While at maximum Fervour' is asked at the death by ACataclysmDungeonGameMode::"
        "RevivePlayerThroughPhylactery, which revives only a player whose bar is full; a row condition is read where a "
        "stat is summed, not where a death begins (the Soul Collector tree's slice 8, 2026-12-20)",
}


def phrases(condition: str) -> tuple[str, ...]:
    expected, _ = CONDITION_WORDS[condition]
    return (expected,) if isinstance(expected, str) else tuple(expected)


def stated_and_not_carried() -> tuple[list[tuple[str, str, str]], int, int]:
    """Each (node, option, condition) a sentence states and no row on it carries; and how many sentences and pairs."""
    nodes = {row["Name"]: row for row in rows_of(NODES_CSV)}
    sentences: dict[tuple[str, str], list[dict]] = collections.defaultdict(list)
    for row in rows_of(EFFECTS_CSV):
        sentences[(row["Node"], row["Option"])].append(row)
    read = [condition for condition in CONDITION_WORDS if condition not in TOO_GENERAL_TO_READ_BACKWARDS]
    missing = []
    pairs = 0
    for (node, option), rows in sorted(sentences.items()):
        words = words_of(rows[0], nodes).lower()
        carried = {row["Condition"].strip() for row in rows} | {row["Condition2"].strip() for row in rows}
        # A PHRASE ANOTHER CARRIED CONDITION ALSO USES IS ACCOUNTED FOR, since the bundle 3 merge (2026-11-25): the War
        # line's "while above 50% Fervour" is `class_resource_above`'s words and `health_above`'s too, and a sentence
        # carrying the first has not lost the second. A phrase no carried condition uses is still asked for.
        carried_phrases = {phrase.lower() for each in carried if each in CONDITION_WORDS for phrase in phrases(each)}
        for condition in read:
            said = [phrase.lower() for phrase in phrases(condition) if phrase.lower() in words]
            if said:
                pairs += 1
                if condition not in carried and not all(phrase in carried_phrases for phrase in said):
                    missing.append((node, option, condition))
    return missing, len(sentences), pairs


def test_every_condition_a_sentence_states_is_carried_by_one_of_its_rows():
    missing, sentences, pairs = stated_and_not_carried()
    unexplained = [key for key in missing if key not in EXPRESSED_ANOTHER_WAY]
    assert not unexplained, (
        "these sentences state a condition that none of their rows carries; a row has probably lost it:\n"
        + "\n".join(f"  {node} option {option}: {condition!r}, the words {list(phrases(condition))}"
                    for node, option, condition in unexplained)
        + f"\n\nRead: {sentences} sentences, {pairs} (sentence, condition) pairs, every condition in CONDITION_WORDS "
          f"but the {len(TOO_GENERAL_TO_READ_BACKWARDS)} in TOO_GENERAL_TO_READ_BACKWARDS. If the sentence carries the "
          "condition another way, add it to EXPRESSED_ANOTHER_WAY saying how.")


def test_every_exception_is_still_needed():
    missing, _, _ = stated_and_not_carried()
    stale = sorted(key for key in EXPRESSED_ANOTHER_WAY if key not in missing)
    assert not stale, f"in EXPRESSED_ANOTHER_WAY and no longer flagged, so no longer needed: {stale}"


def test_the_named_lists_name_real_conditions():
    unknown = sorted(set(TOO_GENERAL_TO_READ_BACKWARDS) - set(CONDITION_WORDS)) + sorted(
        {condition for _, _, condition in EXPRESSED_ANOTHER_WAY} - set(CONDITION_WORDS))
    assert not unknown, f"named in a list here and not in CONDITION_WORDS: {unknown}"
