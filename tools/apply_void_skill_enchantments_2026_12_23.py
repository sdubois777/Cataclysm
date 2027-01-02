"""Write fifty-nine skill enchantments of the Void into the design workbook, approved 2026-12-23.

    python tools/apply_void_skill_enchantments_2026_12_23.py
    python tools/apply_void_skill_enchantments_2026_12_23.py --check

Erasure, Slip Out, Lance of Nothing, Anchor, Pounce and Rip Away. The owner approved all 59 enchantments for single Void
skills on 2026-12-23: "void enchantments looks good". These six need no new code: each is a stat that another skill's
enchantment already uses, given to a Void skill. AND ELEVEN THAT DRAG MORE, OR TO ANOTHER PLACE, whose stats are new but for
one: Collapse, Dark Star (two), Vanishing Point, Beckon, Swallow, Crush, Many Arms, Snatch, Weight and Dent.
AND FIFTEEN ABOUT THOSE A SKILL KILLS, WOUNDS, FRIGHTENS OR SILENCES, every stat of them new: Swallowed Light (two), Fall
Inward, Hollow Edge, Absent Cut, Appetite, Swallow, Unmaking, Null Bolt, Silence, Dread Whisper, Shard Rain, Many Arms and
the aura Feeding Dark (two). AND THIRTEEN THAT LEAVE SOMETHING STANDING OR ASK FOR WHAT ALREADY STANDS: Erasure, Long Dark, Lance
of Nothing, Axis, Anchor, Beckon, Step Between, Gravity Well (two), Crush, Grasping Dark, Crack Together and Dent; every stat of them is
new but the two by which what Beckon throws lands on others. AND TWELVE THAT ARE HELD, ROLL ON, WAIT OR TURN THE ENEMIES: Under Its Skin (two), Trade Places (two), Null Bolt,
No Way Out, Fold Space, Shard Rain, Dragged Under, Snatch, Fallen Moon and Gravity Drop; every stat of them is new but the first of
Trade Places. AND TWO THAT CHANGE FAULT'S SECOND BLOW, both with stats of their own. FEEDING DARK'S SCOPE is the two tags that name a damage type's aura, because every weapon has it.
The Void has a second aura, Undertow, which is Ysolde the Starless's alone and which no player can hold.

WHAT EACH ROW IS: the sentence is the approved one, word for word; the weight is the one accepted the same day; the scope
is the skill's three tags in `game/Data/WeaponSkills.csv`, weapon, element and slot, and reaches exactly one skill
a player can have.

EACH ROW WAITS FOR ITS LOOK, ruled by the coordinating session the same day. Column M of the sheet, "Waits For Its Look",
holds `yes` beside it, and the game then rolls it on no drop, teaches it to nobody and offers it at no forge
(`FCataclysmEnchantmentRow::WaitsForItsLook`). WHEN A ROW'S LOOK IS IN THE GAME, add its pool id to `LOOK_IS_IN_THE_GAME`
below, run this script and `tools/generate_datatables.py`, and do the editor step: the script empties that row's mark.

LIMITS THAT STAND IN THE CODE and that the sentences state: a charge grows to 28 meters at most (`MostExtendedChargeCm`),
a later landing deals 70% of the first (`ChainedSlamShare`), and Lance of Nothing counts five enemies at most
(`MostEnemiesPiercedCounted`).

IDEMPOTENT AND REFUSING, as the earlier scripts are, whose planners this script uses: a cell already holding the new
value is left alone, an empty one is written, and one holding anything else is refused and nothing is saved. AFTER
SAVING, IT READS THE WORKBOOK BACK and plans again, and refuses unless that plan writes nothing. `--check` writes
nothing and exits 1 when anything would be written; exit 2 is a refusal. It changes no existing row and, but for a mark
of its own that comes off, no existing cell, so it can run again on a newer workbook. AFTERWARDS: run `tools/generate_datatables.py`, then the editor step for
the DataTable assets.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

sys.path.insert(0, str(REPO_ROOT / "tools"))

from apply_death_skill_enchantments_slice1_2026_12_05 import (  # noqa: E402
    SkillEnchantment,
    _effects,
    _enchantments,
)
from apply_skill_enchantments_2026_12_04 import (  # noqa: E402
    POSITIVES,
    RulingError,
    _Plan,
    _rows_where,
    enchantment_key,
    take_out_rows,
)
from apply_war_skill_enchantments_batch1_2026_12_09 import _flat, _less_damage  # noqa: E402
from generate_datatables import LOOK_COLUMN  # noqa: E402

#: The sheet's column of the mark, counted from 1 as openpyxl does, its header and what it holds.
LOOK = LOOK_COLUMN + 1
LOOK_HEADER = "Waits For Its Look"
LOOK_MARK = "yes"

#: The pool ids of the rows below whose look is in the game: their mark comes off. Empty until the first one is.
LOOK_IS_IN_THE_GAME: frozenset[str] = frozenset({
    "VOI-SPR-H-1", "VOI-SPR-H-2", "VOI-SPR-M-1", "VOI-SPR-P-1", "VOI-SPR-S-1", "VOI-SPR-S-2", "VOI-SPR-U-1", "VOI-ALL-A-1",
    "VOI-ALL-A-2", "VOI-DAG-H-1", "VOI-DAG-M-1", "VOI-DAG-P-1", "VOI-DAG-S-1", "VOI-DAG-S-2", "VOI-DAG-U-1", "VOI-DAG-U-2",
    "VOI-FST-H-1", "VOI-FST-H-2", "VOI-FST-M-1", "VOI-FST-P-1", "VOI-FST-S-1", "VOI-FST-U-1", "VOI-FST-U-2", "VOI-GS-H-1",
    "VOI-GS-H-2", "VOI-GS-M-1", "VOI-GS-P-1", "VOI-GS-P-2", "VOI-GS-S-1", "VOI-GS-S-2", "VOI-GS-U-1", "VOI-STF-H-1",
    "VOI-STF-H-2", "VOI-STF-M-1", "VOI-STF-P-1", "VOI-STF-P-2", "VOI-STF-S-1", "VOI-STF-S-2", "VOI-STF-U-1", "VOI-WHP-H-1",
    "VOI-WHP-M-1", "VOI-WHP-P-1", "VOI-WHP-S-1", "VOI-WHP-S-2", "VOI-WHP-U-1", "VOI-WHP-U-2",
})

SKILL_ENCHANTMENTS = (
    # Two seconds, where Reaping Arc's row of the same shape has one.
    SkillEnchantment(
        "VOI-GS-H-1",
        "Within 2 seconds after your movement skill ends, Erasure sweeps a full circle around you",
        4, "Item.Weapon.Greatsword, Element.Void, Slot.Heavy",
        ((*_flat("melee_arc_full_circle", 1),
          ("Condition", "seconds_after_movement_skill_ends"), ("Condition Value", 2)),)),
    SkillEnchantment(
        "VOI-DAG-M-1",
        "Each enemy Slip Out kills adds 3 meters to the run, up to 28 meters",
        3, "Item.Weapon.Dagger, Element.Void, Slot.Movement",
        (_flat("charge_extends_per_kill_metres", 3),)),
    SkillEnchantment(
        "VOI-SPR-H-1",
        "Lance of Nothing turns at its end and comes back to you, striking everything again and still counting the "
        "enemies it has struck",
        2, "Item.Weapon.Spear, Element.Void, Slot.Heavy",
        (_flat("shape_returns", 1),)),
    SkillEnchantment(
        "VOI-SPR-S-1",
        "Anchor takes hold of the farthest enemy within 14 meters instead of the first, passing over the others",
        4, "Item.Weapon.Spear, Element.Void, Slot.Special",
        (_flat("projectile_hooks_furthest", 1),)),
    SkillEnchantment(
        "VOI-FST-M-1",
        "After landing, Pounce leaps on to the nearest enemy within 8 meters, up to 2 more times. Each landing deals 30% "
        "less damage than the first",
        2, "Item.Weapon.Fist, Element.Void, Slot.Movement",
        (_flat("movement_leap_chain_reach_metres", 8), _flat("movement_leap_chain_leaps", 2))),
    SkillEnchantment(
        "VOI-FST-S-1",
        "Rip Away tears out an eye: the enemy goes mad for 3 seconds and attacks whatever is nearest to it. A Boss does "
        "not go mad",
        3, "Item.Weapon.Fist, Element.Void, Slot.Special",
        (_flat("madness_chance", 100),)),
    # THE ELEVEN THAT DRAG. A stat that is 1 is on or off. Two rows of a hole's reach and speed are scoped to two skills.
    SkillEnchantment(
        "VOI-GS-U-1",
        "Collapse leaves a hole at your feet for 4 seconds that draws every enemy within 8 meters toward it at 2 "
        "meters a second",
        3, "Item.Weapon.Greatsword, Element.Void, Slot.Ultimate",
        (_flat("leaves_a_hole_seconds", 4),
         _flat("hole_draws_within_metres", 8),
         _flat("hole_draws_metres_per_second", 2))),
    SkillEnchantment(
        "VOI-GS-S-1",
        "Dark Star drags enemies to its own center instead of toward you",
        4, "Item.Weapon.Greatsword, Element.Void, Slot.Special",
        (_flat("pulls_to_where_it_bursts", 1),)),
    SkillEnchantment(
        "VOI-GS-S-2",
        "Dark Star hangs at its point for 3 seconds before it bursts, and draws every enemy within 5 meters "
        "toward it at 1.5 meters a second",
        2, "Item.Weapon.Greatsword, Element.Void, Slot.Special",
        (_flat("hangs_before_it_bursts_seconds", 3),
         _flat("hole_draws_within_metres", 5),
         _flat("hole_draws_metres_per_second", 1.5))),
    SkillEnchantment(
        "VOI-SPR-M-1",
        "Vanishing Point drags the enemies it strikes to where you arrive, not to where you left",
        4, "Item.Weapon.Spear, Element.Void, Slot.Movement",
        (_flat("pulls_to_its_arrival", 1),)),
    SkillEnchantment(
        "VOI-FST-H-2",
        "Beckon also drags every splintered enemy within 10 meters 2 meters closer to you",
        3, "Item.Weapon.Fist, Element.Void, Slot.Heavy",
        (_flat("strike_drags_the_splintered_within_metres", 10), _flat("strike_drags_the_splintered_metres", 2))),
    SkillEnchantment(
        "VOI-FST-U-1",
        "Swallow reaches up to 8 meters: the enemy is dragged to you, then struck. A Boss is struck where it stands",
        3, "Item.Weapon.Fist, Element.Void, Slot.Ultimate",
        (_flat("strike_drags_its_target_from_metres", 8),)),
    SkillEnchantment(
        "VOI-STF-H-1",
        "Crush first drags every enemy within 5 meters to its point, but deals 20% less damage",
        3, "Item.Weapon.Staff, Element.Void, Slot.Heavy",
        (_flat("projectile_drags_first_within_metres", 5), *_less_damage(20))),
    SkillEnchantment(
        "VOI-WHP-U-1",
        "Many Arms comes out of a point up to 10 meters away and drags everything there, not to you",
        3, "Item.Weapon.Whip, Element.Void, Slot.Ultimate",
        (_flat("strike_cast_at_aim_metres", 10),)),
    SkillEnchantment(
        "VOI-WHP-S-1",
        "The arms of Snatch bring what they seize to your feet instead of to the point",
        4, "Item.Weapon.Whip, Element.Void, Slot.Special",
        (_flat("pulls_to_its_user", 1),)),
    SkillEnchantment(
        "VOI-HAM-P-1",
        "When Weight ends, every enemy within 6 meters is dragged to your feet and knocked down for 1 second",
        3, "Item.Weapon.Warhammer, Element.Void, Slot.Support",
        (_flat("buff_end_drags_within_metres", 6), _flat("buff_end_knocks_down_seconds", 1))),
    SkillEnchantment(
        "VOI-HAM-S-1",
        "Dent's ground slopes inward: enemies in it are drawn to its middle at 1 meter a second",
        4, "Item.Weapon.Warhammer, Element.Void, Slot.Special",
        (_flat("ground_draws_metres_per_second", 1),)),
    # THE THIRD BATCH: fifteen, each with a stat of its own.
    SkillEnchantment(
        "VOI-GS-P-1",
        "When Swallowed Light ends, what is left in its store bursts out: every enemy within 6 meters takes "
        "that much damage",
        3, "Item.Weapon.Greatsword, Element.Void, Slot.Support",
        (_flat("store_bursts_at_end_within_metres", 6),)),
    SkillEnchantment(
        "VOI-GS-P-2",
        "While Swallowed Light lasts, it also swallows an enemy projectile that comes within 3 meters of you,"
        " at most one each second: it does not hit you, and 40% of its damage goes into the store",
        2, "Item.Weapon.Greatsword, Element.Void, Slot.Support",
        (_flat("buff_swallows_a_shot_within_metres", 3),
         _flat("buff_swallowed_shot_stores_percent", 40))),
    SkillEnchantment(
        "VOI-GS-M-1",
        "If Fall Inward drags at least 4 enemies, it is ready again at once, at most twice in a row",
        2, "Item.Weapon.Greatsword, Element.Void, Slot.Movement",
        (_flat("movement_ready_again_dragging", 4),
         _flat("movement_ready_again_times", 2))),
    SkillEnchantment(
        "VOI-DAG-P-1",
        "If an enemy dies before Hollow Edge's second hit reaches it, that hit lands on the nearest enemy "
        "within 6 meters instead",
        3, "Item.Weapon.Dagger, Element.Void, Slot.Support",
        (_flat("hits_again_passes_on_within_metres", 6),)),
    SkillEnchantment(
        "VOI-DAG-H-1",
        "Absent Cut also cuts up to 8 splintered enemies within 6 meters of you, for 40% of its damage each. "
        "The bonus from behind counts only for the stab",
        2, "Item.Weapon.Dagger, Element.Void, Slot.Heavy",
        (_flat("strike_also_cuts_splintered_most", 8),
         _flat("strike_also_cuts_splintered_within_metres", 6),
         _flat("strike_also_cuts_splintered_percent", 40))),
    SkillEnchantment(
        "VOI-FST-P-1",
        "When Appetite kills an enemy, the health it still had is dealt as damage to the nearest other enemy "
        "within 4 meters",
        2, "Item.Weapon.Fist, Element.Void, Slot.Support",
        (_flat("kill_below_passes_health_within_metres", 4),)),
    SkillEnchantment(
        "VOI-FST-U-2",
        "When Swallow kills, every other enemy within 8 meters runs from you for 2 seconds. A Boss "
        "does not run",
        3, "Item.Weapon.Fist, Element.Void, Slot.Ultimate",
        (_flat("kill_frightens_within_metres", 8),
         _flat("kill_frightens_seconds", 2))),
    SkillEnchantment(
        "VOI-WND-P-1",
        "When an enemy cursed by Unmaking dies, the curse passes to the nearest enemy within 6 meters that "
        "does not carry it, for 8 seconds",
        3, "Item.Weapon.Wand, Element.Void, Slot.Support",
        (_flat("curse_passes_on_within_metres", 6),
         _flat("curse_passes_on_seconds", 8))),
    SkillEnchantment(
        "VOI-WND-H-1",
        "Null Bolt turns toward the nearest enemy ahead of it that carries no Void Splinter",
        4, "Item.Weapon.Wand, Element.Void, Slot.Heavy",
        (_flat("projectile_seeks_unsplintered", 1),)),
    SkillEnchantment(
        "VOI-WND-U-1",
        "When Silence ends on an enemy, or it dies before that, it screams: every other enemy within 3 meters"
        " takes 60% weapon damage. An enemy takes at most 3 screams from one use",
        2, "Item.Weapon.Wand, Element.Void, Slot.Ultimate",
        (_flat("silence_ends_in_a_scream_within_metres", 3),
         _flat("silence_scream_percent", 60),
         _flat("silence_screams_taken_most", 3))),
    SkillEnchantment(
        "VOI-WND-S-1",
        "Enemies struck by Dread Whisper come to you instead of running away: for 3 seconds they walk toward "
        "you and do not attack",
        2, "Item.Weapon.Wand, Element.Void, Slot.Special",
        (_flat("fear_draws_to_its_user", 1),)),
    SkillEnchantment(
        "VOI-STF-S-2",
        "A shard that kills an enemy flies on to the nearest enemy within 6 meters",
        3, "Item.Weapon.Staff, Element.Void, Slot.Special",
        (_flat("projectile_flies_on_after_a_kill_metres", 6),)),
    SkillEnchantment(
        "VOI-WHP-U-2",
        "Each enemy that dies in Many Arms adds one lash to it, up to 6 lashes more",
        2, "Item.Weapon.Whip, Element.Void, Slot.Ultimate",
        (_flat("strike_lashes_added_by_deaths", 6),)),
    SkillEnchantment(
        "VOI-ALL-A-1",
        "The first time an enemy within Feeding Dark falls below half of its health, you get half of what its"
        " death gives. A Boss pays as before",
        2, "Element.Void, Slot.Aura",
        (_flat("aura_pays_below_half_health_percent", 50),)),
    SkillEnchantment(
        "VOI-ALL-A-2",
        "Each death within Feeding Dark also makes your running Support skill last 1 second longer, up to 8 "
        "seconds for each use",
        2, "Element.Void, Slot.Aura",
        (_flat("aura_deaths_lengthen_support_seconds", 1),
         _flat("aura_deaths_lengthen_support_most_seconds", 8))),
    SkillEnchantment(
        "VOI-GS-H-2",
        "Erasure's cut stays in the air for 2 seconds where you made it: each enemy that comes into it "
        "takes 50% of the swing's damage, once",
        2, "Item.Weapon.Greatsword, Element.Void, Slot.Heavy",
        (_flat("strike_stays_seconds", 2),
         _flat("strike_stays_percent", 50))),
    SkillEnchantment(
        "VOI-SPR-P-1",
        "While Long Dark lasts, each hit on an enemy within 5 meters throws it 3 meters away from you. Each "
        "throw within 5 seconds of the last on the same enemy goes half as far",
        3, "Item.Weapon.Spear, Element.Void, Slot.Support",
        (_flat("buff_blows_throw_the_near_within_metres", 5),
         _flat("buff_blows_throw_the_near_metres", 3))),
    SkillEnchantment(
        "VOI-SPR-H-2",
        "While your Axis stands, each Lance of Nothing also goes out from it, in the direction you aim, for "
        "50% of its damage",
        3, "Item.Weapon.Spear, Element.Void, Slot.Heavy",
        (_flat("projectile_also_from_own_ground_percent", 50),)),
    SkillEnchantment(
        "VOI-SPR-U-1",
        "Use Axis again while the spear stands to pull it back to your hand: every enemy within 8 meters of "
        "it is dragged along to you and struck for 150% weapon damage, and the pull ends. A Boss is struck, "
        "not dragged",
        2, "Item.Weapon.Spear, Element.Void, Slot.Ultimate",
        (_flat("ground_recalled_within_metres", 8),
         _flat("ground_recalled_percent", 150))),
    SkillEnchantment(
        "VOI-SPR-S-2",
        "When the enemy Anchor holds dies, the spear flies on to the nearest enemy within 8 meters and "
        "holds it for 2 seconds, up to 3 more times",
        2, "Item.Weapon.Spear, Element.Void, Slot.Special",
        (_flat("pin_flies_on_within_metres", 8),
         _flat("pin_flies_on_times", 3))),
    SkillEnchantment(
        "VOI-FST-H-1",
        "Used on an enemy within 2 meters of you, Beckon throws it 5 meters toward your aim instead. Each "
        "enemy it lands on takes 50% of the hit and is knocked back as well",
        2, "Item.Weapon.Fist, Element.Void, Slot.Heavy",
        (_flat("strike_throws_the_near_within_metres", 2),
         _flat("strike_throws_the_near_metres", 5),
         _flat("knockback_throws_into_others_percent", 50),
         _flat("strike_knockback_toward_aim_degrees", 180))),
    SkillEnchantment(
        "VOI-WND-M-1",
        "Step Between leaves a tear for 3 seconds between the place you left and the place you reached. "
        "Each enemy that crosses it is silenced for 1.5 seconds and splintered, once",
        2, "Item.Weapon.Wand, Element.Void, Slot.Movement",
        (_flat("blink_leaves_a_tear_seconds", 3),)),
    SkillEnchantment(
        "VOI-STF-P-1",
        "Gravity Well follows your aim at 3 meters a second",
        2, "Item.Weapon.Staff, Element.Void, Slot.Support",
        (_flat("ground_follows_aim_metres_per_second", 3),)),
    SkillEnchantment(
        "VOI-STF-P-2",
        "When Gravity Well ends, it closes: every enemy within 2 meters of its center takes 150% weapon "
        "damage",
        3, "Item.Weapon.Staff, Element.Void, Slot.Support",
        (_flat("ground_closes_within_metres", 2),
         _flat("ground_closes_percent", 150))),
    SkillEnchantment(
        "VOI-STF-H-2",
        "A Crush that lands in your Gravity Well strikes every enemy in the well",
        3, "Item.Weapon.Staff, Element.Void, Slot.Heavy",
        (_flat("strikes_all_in_own_pulling_ground", 1),)),
    SkillEnchantment(
        "VOI-WHP-P-1",
        "Where an enemy dies in Grasping Dark, more arms grow: they cripple and splinter every enemy within "
        "3 meters of that place until Grasping Dark ends, in up to 4 places",
        2, "Item.Weapon.Whip, Element.Void, Slot.Support",
        (_flat("aura_grows_where_enemies_die_within_metres", 3),
         _flat("aura_grows_most_places", 4))),
    SkillEnchantment(
        "VOI-WHP-H-1",
        "The enemies Crack Together drags to one place are bound for 3 seconds, up to 6 of them: each takes "
        "20% of the damage your hits deal to the others",
        2, "Item.Weapon.Whip, Element.Void, Slot.Heavy",
        (_flat("strike_binds_seconds", 3),
         _flat("strike_binds_most", 6),
         _flat("bound_share_percent", 20))),
    SkillEnchantment(
        "VOI-HAM-S-2",
        "Using Dent inside your own dent makes that dent 1 meter wider, up to 8 meters, and starts its 5 "
        "seconds again",
        2, "Item.Weapon.Warhammer, Element.Void, Slot.Special",
        (_flat("strike_own_ground_widens_metres", 1),
         _flat("strike_own_ground_widest_metres", 8))),
    SkillEnchantment(
        "VOI-DAG-U-1",
        "If the enemy you cut your way out of dies, you step at once into the nearest enemy within 6 meters "
        "and come out of it for 400%, up to 2 more times",
        2, "Item.Weapon.Dagger, Element.Void, Slot.Ultimate",
        (_flat("inside_steps_on_within_metres", 6),
         _flat("inside_steps_on_percent", 400),
         _flat("inside_steps_on_times", 2))),
    SkillEnchantment(
        "VOI-DAG-U-2",
        "While you are inside an enemy, it walks where you aim and attacks other enemies, and you can stay "
        "up to 4 seconds. The damage still stops growing after 2 seconds. A Boss does not obey",
        1, "Item.Weapon.Dagger, Element.Void, Slot.Ultimate",
        (_flat("inside_stay_seconds", 4),
         _flat("inside_host_obeys", 1))),
    SkillEnchantment(
        "VOI-DAG-S-1",
        "Within 4 seconds you may use Trade Places again to trade back with the same enemy, striking it a "
        "second time",
        3, "Item.Weapon.Dagger, Element.Void, Slot.Special",
        (_flat("movement_returns_within_seconds", 4),)),
    SkillEnchantment(
        "VOI-DAG-S-2",
        "For 3 seconds after you trade places, every enemy within 8 meters of the place you left attacks "
        "the enemy that now stands there. A Boss does not",
        2, "Item.Weapon.Dagger, Element.Void, Slot.Special",
        (_flat("swap_sets_on_partner_seconds", 3),
         _flat("swap_sets_on_partner_within_metres", 8))),
    SkillEnchantment(
        "VOI-WND-H-2",
        "Where Null Bolt ends, an eye opens for 4 seconds: once a second it looses a bolt at the nearest "
        "enemy within 10 meters for 25% weapon damage. You can have 3 eyes at once",
        1, "Item.Weapon.Wand, Element.Void, Slot.Heavy",
        (_flat("projectile_opens_an_eye_seconds", 4),
         _flat("eye_bolt_within_metres", 10),
         _flat("eye_bolt_percent", 25),
         _flat("eyes_at_once", 3))),
    SkillEnchantment(
        "VOI-STF-U-1",
        "For 4 seconds, an enemy that gets more than 6 meters away from the point of No Way Out is dragged "
        "back to it, once",
        2, "Item.Weapon.Staff, Element.Void, Slot.Ultimate",
        (_flat("landing_drags_back_seconds", 4),
         _flat("landing_drags_back_beyond_metres", 6))),
    SkillEnchantment(
        "VOI-STF-M-1",
        "Fold Space changes the two places: enemies within 5 meters of where you arrive are put where you "
        "left, and those around where you left are put where you arrive. It does not drag them. A Boss "
        "stays where it is",
        1, "Item.Weapon.Staff, Element.Void, Slot.Movement",
        (_flat("blink_changes_the_two_places", 1),)),
    SkillEnchantment(
        "VOI-STF-S-1",
        "Hold Shard Rain and its shards gather around you, one every 0.25 seconds, up to 8. Let go and all "
        "of them fly at once at the enemy nearest your aim",
        2, "Item.Weapon.Staff, Element.Void, Slot.Special",
        (_flat("rack_gathers_while_held", 1),)),
    SkillEnchantment(
        "VOI-WHP-M-1",
        "Hold Dragged Under to stay under the floor for up to 2 seconds, with the enemies you took along. "
        "Nothing can touch you, and each of them takes 50% weapon damage a second. Let go to come up",
        1, "Item.Weapon.Whip, Element.Void, Slot.Movement",
        (_flat("blink_held_under_seconds", 2),
         _flat("blink_held_under_percent_per_second", 50))),
    SkillEnchantment(
        "VOI-WHP-S-2",
        "The arms of Snatch stay at the point for 5 seconds and seize the next enemy that comes within 3 "
        "meters of it as well, once",
        3, "Item.Weapon.Whip, Element.Void, Slot.Special",
        (_flat("landing_seizes_the_next_seconds", 5),
         _flat("landing_seizes_the_next_within_metres", 3))),
    SkillEnchantment(
        "VOI-HAM-U-1",
        "After it lands, the moon rolls on 10 meters, away from you: it pushes every enemy in its way along "
        "and strikes each once for 150% weapon damage",
        2, "Item.Weapon.Warhammer, Element.Void, Slot.Ultimate",
        (_flat("landing_rolls_on_metres", 10),
         _flat("landing_rolls_on_percent", 150))),
    SkillEnchantment(
        "VOI-HAM-M-1",
        "Hold Gravity Drop to hang above the point for up to 1.5 seconds: every enemy within 8 meters of it "
        "is drawn toward it at 3 meters a second until you let go and fall",
        2, "Item.Weapon.Warhammer, Element.Void, Slot.Movement",
        (_flat("leap_held_hang_seconds", 1.5),
         _flat("leap_hang_draws_within_metres", 8),
         _flat("leap_hang_draws_metres_per_second", 3))),
    SkillEnchantment(
        "VOI-HAM-H-1",
        "Fault's second blow lands where you stand by then, not where the first one landed",
        3, "Item.Weapon.Warhammer, Element.Void, Slot.Heavy",
        (_flat("later_blow_where_you_stand", 1),)),
    SkillEnchantment(
        "VOI-HAM-H-2",
        "Just before Fault's second blow, every enemy within 6 meters of its place is dragged 3 meters toward it",
        3, "Item.Weapon.Warhammer, Element.Void, Slot.Heavy",
        (_flat("later_blow_drags_within_metres", 6),
         _flat("later_blow_drags_metres", 3))),
)

#: Every row this script writes, in the order it writes them.
ALL_ENCHANTMENTS = SKILL_ENCHANTMENTS


def _marks(book, plan: _Plan) -> None:
    """Plan column M: its header, and each row's mark or none. Runs after `_enchantments`, whose planned rows it reads."""
    unknown = LOOK_IS_IN_THE_GAME - {each.pool_id for each in ALL_ENCHANTMENTS}
    if unknown:
        raise RulingError(f"LOOK_IS_IN_THE_GAME names {sorted(unknown)}, which this script does not write")
    sheet = book["Enchantments"]
    planned = {value: row for on, row, column, value in plan.writes if on is sheet and column == POSITIVES}
    plan.cell(sheet, 1, LOOK, LOOK_HEADER, "Enchantments column M header")
    for each in ALL_ENCHANTMENTS:
        row = planned[each.sentence] if each.sentence in planned else _rows_where(sheet, POSITIVES, each.sentence)[0]
        where = f"Enchantments {each.pool_id} {LOOK_HEADER}"
        seen = each.pool_id in LOOK_IS_IN_THE_GAME
        if seen and sheet.cell(row, LOOK).value == LOOK_MARK:
            plan.writes.append((sheet, row, LOOK, None))
            plan.report.append(f"{where}: {LOOK_MARK!r} -> empty, its look is in the game")
        else:
            plan.cell(sheet, row, LOOK, None if seen else LOOK_MARK, where)


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, ALL_ENCHANTMENTS)
    _marks(book, plan)
    _effects(book, plan, ALL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the rows; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    plan = _plan(book)
    if plan.writes and not check_only:
        for sheet, row, column, value in plan.writes:
            sheet.cell(row, column).value = value
        book.save(path)
        # READ BACK: a fresh load of the saved file must need nothing more.
        again = _plan(openpyxl.load_workbook(path))
        if again.writes:
            raise RulingError(f"read back after saving, {len(again.writes)} cell(s) still differ from what was "
                              "written")
    if not plan.writes:
        plan.report.append("everything is already written; nothing written")
    elif check_only:
        plan.report.append(f"{len(plan.writes)} cell(s) would be written; nothing written (--check)")
    else:
        plan.report.append(f"{len(plan.writes)} cell(s) written, and read back")
    return plan.report


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before this script, for tests: its rows, their marks and, when no mark is left,
    the marks' header. A copy missing the rows is refused."""
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantments"]
    keys = {each.key for each in ALL_ENCHANTMENTS}
    before = [row for row in range(2, sheet.max_row + 1) if isinstance(sheet.cell(row, POSITIVES).value, str)
              and enchantment_key("Positive", sheet.cell(row, POSITIVES).value) in keys]
    take_out_rows(path, [(each.key, len(each.effects)) for each in ALL_ENCHANTMENTS], "them")
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantments"]
    for row in before:
        sheet.cell(row, LOOK).value = None
    if all(sheet.cell(row, LOOK).value is None for row in range(2, sheet.max_row + 1)):
        sheet.cell(1, LOOK).value = None
    book.save(path)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 if anything would be written")
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    args = parser.parse_args(argv)
    try:
        report = apply(args.workbook, check_only=args.check)
    except RulingError as error:
        print(error)
        return 2
    print("\n".join(report))
    return 1 if report[-1].endswith("(--check)") else 0


if __name__ == "__main__":
    sys.exit(main())
