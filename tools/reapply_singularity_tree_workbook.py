"""Write the rows of the Singularity's passive tree, stages 1 and 2, into the design workbook's Passive Effects sheet.

    python tools/reapply_singularity_tree_workbook.py
    python tools/reapply_singularity_tree_workbook.py --check
    python tools/reapply_singularity_tree_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER APPROVED THE TREE ON 2026-12-21. Its sentences are in `docs/Singularity_Class_Tree_Final.json` and
`docs/DECISIONS.md` has the record. This writes the 48 of its 82 nodes and options that work after the first of three
stages: the 41 that the game's stats, conditions and actions state already, and the seven that ask about an enemy the
character moved (Fervour, Carried Along, Weight Behind It, Greater Mass, Afterglow, Everything Feeds It and Slingshot).
STAGE 2 (2026-12-22) adds what asks about the other enemies near the one struck, where in an area it stands, and what a
move does. The nodes that still wait have no row and do nothing yet; `tools/tests/test_singularity_tree_workbook_script.py`
lists them.

AND FOUR NODES OF OTHER CLASSES, because a character can hold several classes and each class that loses Fervour by itself
has a rate of its own, of which the Singularity's, `fervour_move_decay_per_second`, is the fourth. ONE SENTENCE HAS ONE
MEANING FOR EVERY CLASS, ruled by the coordinating session on 2026-12-21: a node that speaks of "Fervour" decaying, and not of
its own class's kind, holds a row for each of the four rates. They are the Ravager's No Ground Given, the Soul Collector's
Reaper's Due, the Berserker's Battle Cry and the Shadow's Siege of One. Each is rewritten only when it holds exactly the rows
it held before (`before`), left alone when it already holds the new ones and refused otherwise. The two enchantments about
decay are `tools/apply_fervour_decay_rows_2026_12_21.py`'s. THE MAW'S HUNGER IS THE FIFTH RATE (2026-12-22), so each of the
four holds a fifth row, and one that holds this script's earlier four is given it.

THE WORKBOOK CANNOT BE MERGED, so this script is how the rows reach it. It uses the machinery of
`tools/reapply_death_trees_workbook.py` (`plan_effects` with `any_tree`), checks by reading the workbook back that no other
sheet or cell moved, and `--check` writes nothing and exits 1 when something would be written.

AFTERWARDS the DataTable assets need the editor step,
`python tools/run_editor_python.py tools/generate_datatable_assets.py`.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import reapply_death_trees_workbook as base  # noqa: E402
from apply_fervour_decay_rows_2026_12_21 import DECAY_RATES  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"

ReapplyError = base.ReapplyError
R = base.R
A = base.A
Node = base.Node
damage = base.damage
SING = "Singularity_"

#: The rung of an Elite, for "Elite or stronger": 0 Common, 1 Elite, 2 Legendary, 3 Herald, 4 Boss, 5 Cataclysm Boss.
ELITE = 1

#: "For 4 seconds after you move an enemy".
AFTER_A_MOVE = dict(cond="seconds_after_enemy_moved", cond_value=4)
STAGGERED = dict(cond="target_is_staggered")
#: "While three or more enemies are within 8 metres of you".
IN_THE_THICK = dict(cond="enemies_in_reach_at_least", cond_value=3, reach=8)
#: "For every full 20 Fervour you hold".
EVERY_20_FERVOUR = dict(scale=base.HELD, step=20)
#: "While you hold 50 or more Fervour".
AT_50_FERVOUR = dict(cond="class_resource_points_at_least", cond_value=50)
#: "For each other enemy within 2 metres of the enemy you hit, up to 4"; the 2 metres are the game's.
EACH_NEIGHBOUR = dict(scale="target_neighbours", step=1, cap=4)
#: "Against an enemy with no other enemy within 4 metres of it"; the 4 metres are the game's.
ALONE = dict(cond="target_stands_alone")

#: The five rates at which a class loses Fervour by itself: the Ravager's; the Bulwark's and the Berserker's; the Soul
#: Collector's and the Shadow's; the Singularity's; and The Maw's hunger. A NODE'S ROWS ARE IN THE SECOND ORDER, the owner's
#: Ravager tree edit's.
DECAY, OUT_OF_COMBAT_DECAY, KILL_DECAY, MOVE_DECAY, HUNGER_DECAY = DECAY_RATES
BEFORE_HUNGER = (DECAY, KILL_DECAY, OUT_OF_COMBAT_DECAY, MOVE_DECAY)
EVERY_DECAY = BEFORE_HUNGER + (HUNGER_DECAY,)


def every_decay(kind: str, value: float, rates: tuple[str, ...] = EVERY_DECAY, **more) -> tuple[R, ...]:
    """One row on each of `rates`, alike in everything else."""
    return tuple(R(rate, kind, value, **more) for rate in rates)


#: Reaper's Due's "while a Boss is within 15 metres": rung 4 is a Boss.
A_BOSS_NEAR = dict(cond="enemy_of_rarity_in_reach", cond_value=4, reach=15)
REAPERS_DUE_FERVOUR = A("class_resource", 5, event="hit_dealt", fraction_of="points", cond="target_is_boss",
                        trigger_cooldown=0.5)
#: Siege of One's "While you have hit a Boss in the last 2 seconds".
A_BOSS_STRUCK = dict(cond="seconds_after_striking_a_boss", cond_value=2)

#: The starting node's rows before its basic attack pulled.
FIRST_NODE = (
    R("fervour_per_enemy_moved", "flat", 2),
    A("class_resource", 1, event="hit_dealt", fraction_of="points", cond="target_is_boss", trigger_cooldown=0),
    R(MOVE_DECAY, "flat", 5),
    R("fervour_move_decay_grace_seconds", "flat", 4))

#: The tree's own nodes, in the order of their numbers on the owner's page: the keystone, the way in, then the four arms.
TREE: tuple[Node, ...] = (
    # SLINGSHOT: 0.3 seconds for each enemy moved, "for at most 5 enemies a second" (the row's Event Value). "At most once a
    # second for each enemy" is the event's own.
    Node(SING + "keystone_d_kC", "Slingshot",
         (A("cooldown_reduce_movement", 0.3, event="enemy_moved", event_value=5),)),
    # FERVOUR: "2 for each enemy you move", "Your hits on a Boss generate 1 each" and the decay of 5 a second after 4 seconds
    # without either. A HIT-FIRED ACTION WAITS A QUARTER OF A SECOND UNLESS IT SAYS 0, and this sentence says each. The basic
    # attack's pull is the owner's of 2026-12-22 ("Yes, pull"); a sheet that holds the four rows before it gets the fifth.
    Node(SING + "basic_spine_000", "Fervour",
         FIRST_NODE + (R("hit_pulls_the_struck_metres", "flat", 1, tags="Slot.Basic"),), before=(FIRST_NODE,)),
    Node(SING + "basic_spine_001", "Gravity", damage("increased", 1) + damage("increased", 1, **STAGGERED)),
    Node(SING + "basic_spine_002", "Carried Along", (R("movement_speed", "increased", 2, **AFTER_A_MOVE),)),
    Node(SING + "basic_spine_003", "Weight Behind It", damage("increased", 2, **AFTER_A_MOVE)),
    Node(SING + "basic_spine_004", "Wide Field", (R("area_of_effect", "increased", 2),)),
    Node(SING + "basic_spine_005", "Falling Faster",
         (R("attack_speed", "increased", 1),
          R("attack_speed", "increased", 1, cond="seconds_after_movement_skill", cond_value=4))),
    Node(SING + "basic_spine_006", "Inflow", (R("class_resource_generation", "increased", 5),)),
    Node(SING + "basic_spine_007", "Stress Fractures",
         (R("crit_chance", "flat", 1), R("crit_chance", "flat", 1, **STAGGERED))),
    Node(SING + "basic_spine_008", "Greater Mass",
         (R("fervour_per_enemy_moved", "flat", 0.5, cond="target_rarity_at_least", cond_value=ELITE),)),
    # AFTERGLOW: the stat of the Ravager's Stoked, whose sentence it repeats word for word.
    Node(SING + "basic_spine_009", "Afterglow", (R("fervour_decay_grace_seconds", "flat", 1),)),
    Node(SING + "basic_spine_010", "Stored Force", damage("increased", 1, **EVERY_20_FERVOUR)),

    # A CROWD OF ONE, a switch: a Boss, and an enemy with nobody within 4 metres, counts as having four others near it.
    Node(SING + "keystone_c_kB", "A Crowd of One", (R("lone_enemy_counts_as_a_crowd", "flat", 1),)),

    # ---- what a pull or push does once it has ended (2026-12-22). The seconds, the metres and the "up to 10" that a sentence
    # states beside its row's figure are the game's (`UCataclysmEnemyMoves`), as the 2 metres of a neighbour are.
    Node(SING + "keystone_spine_001", "Mutual Attraction", (R("hit_pulls_neighbours_metres", "flat", 2),)),
    Node(SING + "keystone_spine_002", "Long Horizon", (R("moved_enemies_slowed_percent", "flat", 40),)),
    Node(SING + "keystone_a_kA", "Crushed Together", (R("weapon_damage_per_neighbour_of_a_moved_enemy", "flat", 10),)),
    Node(SING + "keystone_b_kB", "Infall", (R("kill_pulls_enemies_within_metres", "flat", 4),)),
    Node(SING + "keystone_c_kA", "Spent Distance", (R("weapon_damage_per_metre_a_move_falls_short", "flat", 25),)),
    Node(SING + "keystone_c_kC", "Heavy Landing", (R("long_moves_knock_down_seconds", "flat", 1),)),
    Node(SING + "keystone_d_kA", "Dense Matter",
         (R("cannot_be_moved", "flat", 1),
          R("damage_taken", "more", -1, scale=base.HELD, step=5, cap=25))),
    Node(SING + "basic_c_a0", "Pulled Short", (R("fervour_on_a_move_falling_short", "flat", 0.5),)),
    Node(SING + "capstone_25", "Heaviest Body", (R("pulls_go_to_the_strongest", "flat", 1),), option=2),
    Node(SING + "capstone_100", "Inversion",
         (R("pulls_push_away", "flat", 1),
          R("weapon_damage_when_pushed_into_a_wall_or_an_enemy", "flat", 150)), option=1),

    # ---- how an area skill strikes (2026-12-22). The seconds, the metres, the widths and the damage kept that a sentence states
    # beside its row's figure are the game's (`UCataclysmAreaStrikes`).
    Node(SING + "keystone_spine_003", "Collapsing Star", (R("area_skill_more_per_fervour_of_a_full_bar", "flat", 1),)),
    # HEAVY CENTRE: half a percent for each percent of the way in from the edge, which is 50% in the middle.
    Node(SING + "keystone_b_kA", "Heavy Centre",
         damage("more", 0.5, tags="Type.AOE", scale="percent_nearer_the_centre_of_area", step=1, cap=100)),
    Node(SING + "capstone_25", "Lasting Pull", (R("area_skills_keep_drawing_metres_per_second", "flat", 1.5),), option=1),
    Node(SING + "capstone_50", "Binary", (R("area_skills_second_centre_within_metres", "flat", 8),), option=1),
    Node(SING + "capstone_100", "Fixed Star",
         (R("standing_still_draws_metres_per_second", "flat", 1.5),)
         + damage("more", 30, cond="while_stationary", cond2="target_within_metres", cond_value2=3), option=2),
    Node(SING + "capstone_200", "Black Star", (R("area_skills_half_as_wide", "flat", 1),), option=1),
    Node(SING + "capstone_200", "Satellite", (R("aimed_area_skills_circle_you_percent", "flat", 30),), option=2),

    # ---- what the enemies near a struck one take, and where shots and the player go (2026-12-22). The 2 metres, the seconds and
    # the most that are counted are the game's (`UCataclysmNeighbourHits`, `UCataclysmFreefall`, `UCataclysmOrbit`).
    Node(SING + "keystone_a_kB", "Shared Burden", (R("lone_hit_shared_with_neighbours_percent", "flat", 50),)),
    Node(SING + "keystone_a_kC", "Common Fate", (R("controls_pass_on_to_neighbours", "flat", 1),)),
    Node(SING + "keystone_b_kC", "Lens", (R("projectiles_seek_the_crowd_metres", "flat", 5),)),
    Node(SING + "keystone_d_kB", "Orbit", (R("caught_projectiles_deal_weapon_percent", "flat", 100),)),
    Node(SING + "capstone_25", "Pressed Too Close", (R("enemy_hits_stray_percent_per_neighbour", "flat", 3),), option=3),
    Node(SING + "capstone_50", "Freefall", (R("melee_attack_moves_to_nearest_metres", "flat", 8),), option=2),
    Node(SING + "capstone_50", "Quick in the Press",
         (R("hit_shortens_other_cooldowns_percent_per_neighbour", "flat", 2),), option=3),
    Node(SING + "capstone_100", "Slow Crush", (R("hit_crushes_percent_per_neighbour", "flat", 4),), option=3),
    Node(SING + "capstone_200", "One Body", (R("hits_pass_on_to_neighbours", "flat", 1),), option=3),

    # ---- the first arm: many enemies close together
    Node(SING + "basic_a_stem0", "Shoulder to Shoulder",
         damage("increased", 2, cond="target_neighbours_at_least", cond_value=1)),
    Node(SING + "basic_a_stem1", "Off Balance",
         (R("stagger_duration", "increased", 15), R("stagger_root_seconds", "flat", 0.5, min_points=6))),
    Node(SING + "basic_a_stem2", "No Room to Swing",
         (R("damage_reduction", "flat", 1.5, cond="opponent_is_staggered"),)),
    Node(SING + "basic_a_a0", "Packed Tight", damage("increased", 1, **EACH_NEIGHBOUR)),
    Node(SING + "basic_a_a1", "No Room to Dodge",
         (R("crit_chance", "flat", 1.5, cond="target_neighbours_at_least", cond_value=2),)),
    Node(SING + "basic_a_a2", "Bone on Bone", (R("crit_multiplier", "flat", 1, **EACH_NEIGHBOUR),)),
    Node(SING + "basic_a_b0", "All on One", damage("increased", 2, cond="enemies_hit_at_most", cond_value=1)),
    Node(SING + "basic_a_b1", "In the Thick", (R("attack_speed", "increased", 1, **IN_THE_THICK),)),
    Node(SING + "basic_a_b2", "Fed by Many", (R("life_leech", "flat", 0.5, **IN_THE_THICK),)),
    Node(SING + "basic_a_c0", "Long Grip", (R("debuff_duration", "increased", 4),)),
    Node(SING + "basic_a_c1", "Everything Feeds It",
         (A("health", 0.05, event="enemy_moved", fraction_of="maximum"),)),

    # ---- the second arm: areas and projectiles
    Node(SING + "basic_b_stem0", "Wider Ring", (R("area_of_effect", "increased", 2),)),
    Node(SING + "basic_b_stem1", "Ground Gives Way", damage("increased", 3, tags="Type.AOE")),
    Node(SING + "basic_b_stem2", "Quick Return", (R("cooldown_reduction", "flat", 3, tags="Type.AOE"),)),
    Node(SING + "basic_b_a0", "Toward the Middle", damage("increased", 3, cond="target_in_inner_half_of_area")),
    Node(SING + "basic_b_a1", "Lasting Ground",
         (R("persistent_area_duration", "increased", 5),) + damage("increased", 1, cond="target_in_your_zone")
         + (R("zone_staggers_on_entry", "flat", 1, min_points=8),)),
    Node(SING + "basic_b_a2", "Dead Centre", (R("crit_chance", "flat", 2, tags="Type.AOE", **STAGGERED),)),
    Node(SING + "basic_b_b0", "What They Weighed", (R("fervour_per_kill", "flat", 0.5),)),
    Node(SING + "basic_b_b1", "What Is Left", (A("mana", 0.5, event="kill", fraction_of="maximum"),)),
    Node(SING + "basic_b_b2", "The Gap It Left",
         damage("increased", 3, cond="target_near_your_kill_within_seconds", cond_value=3, reach=4)),
    Node(SING + "basic_b_c0", "Curved Flight",
         damage("increased", 2, tags="Type.Projectile")
         + (R("skill_range", "increased", 3, tags="Type.Projectile"),)),
    Node(SING + "basic_b_c1", "Drawn Fire", damage("increased", 4, tags="Type.Projectile", **STAGGERED)),

    # ---- the third arm: one strong enemy
    Node(SING + "basic_c_stem0", "Cut Off", damage("increased", 2, **ALONE)),
    Node(SING + "basic_c_stem1", "Strain",
         damage("increased", 3, **STAGGERED, cond2="target_rarity_at_least", cond_value2=ELITE)),
    Node(SING + "basic_c_stem2", "Broken Guard", (R("armor_penetration", "flat", 3, **STAGGERED),)),
    Node(SING + "basic_c_a1", "Pull Against",
         (R("crit_chance", "flat", 1.5, cond="target_rarity_at_least", cond_value=ELITE),)),
    Node(SING + "basic_c_a2", "One to Face",
         (R("damage_reduction", "flat", 1, cond="opponent_rarity_at_least", cond_value=ELITE),)),
    Node(SING + "basic_c_b0", "Nothing to Hold", (R("crit_multiplier", "flat", 4, **ALONE),)),
    Node(SING + "basic_c_b1", "No Help Coming", damage("increased", 3, cond="target_is_boss")),
    Node(SING + "basic_c_b2", "Without Rest",
         (R("attack_speed", "increased", 1, cond="seconds_after_striking_a_boss", cond_value=2),)),
    # DOWN HARD: "your Heavy skills stagger the enemies they hit", so 0 here too, or a blow on five would stagger one.
    Node(SING + "basic_c_c0", "Down Hard",
         damage("increased", 3, tags="Slot.Heavy", **STAGGERED)
         + (A("apply_status", 100, event="hit_dealt", ailment="Stagger", tags="Slot.Heavy", min_points=8,
              trigger_cooldown=0),)),
    Node(SING + "basic_c_c1", "Landed On",
         damage("increased", 3, cond="target_struck_by_your_movement_skill_within_seconds", cond_value=4)),

    # ---- the fourth arm: staying alive
    Node(SING + "basic_d_stem0", "Heavier", (R("max_health", "increased", 1), R("armor", "increased", 1))),
    Node(SING + "basic_d_stem1", "Slow to Move", (R("crowd_control_resistance", "flat", 3),)),
    Node(SING + "basic_d_stem2", "Held Weight", (R("damage_reduction", "flat", 1, **AT_50_FERVOUR),)),
    Node(SING + "basic_d_a0", "Room Inside", (R("class_resource", "flat", 5),)),
    Node(SING + "basic_d_a1", "Deep Layers", (R("armor", "increased", 1, **EVERY_20_FERVOUR),)),
    # WARM CORE: health regeneration, as the enchantment "Regenerate 1%-3% of your maximum HP per second" is, for each whole
    # 100 of maximum health. An action "every second" would run in combat only, which the sentence does not say.
    Node(SING + "basic_d_a2", "Warm Core",
         (R("health_regen", "flat", 0.25, scale="max_health", step=100, **AT_50_FERVOUR),)),
    Node(SING + "basic_d_b0", "Bent Light",
         (R("damage_reduction", "flat", 1.5, cond="hit_is_ranged_attack"),
          R("damage_reduction", "flat", 1.5, cond="hit_is_spell"))),
    Node(SING + "basic_d_b1", "Turned Aside",
         (R("evasion", "flat", 1.5, cond="attacker_beyond_metres", cond_value=6),)),
    Node(SING + "basic_d_b2", "Far Light", damage("increased", 3, cond="target_beyond_metres", cond_value=6)),
    Node(SING + "basic_d_c0", "Falling Forward", (R("cooldown_reduction", "flat", 3, tags="Slot.Movement"),)),
    Node(SING + "basic_d_c1", "Braced for Landing",
         (R("damage_reduction", "flat", 1.5, cond="seconds_after_movement_skill", cond_value=3),)),
)

#: The four nodes of other classes, with the rows each held before. No Ground Given's three and Siege of One's two are the
#: owner's Ravager tree edit's of the same day (`tools/reapply_ravager_tree_edit_workbook.py`), which reached the workbook
#: first. SIEGE OF ONE'S ROW ON THE DECAY OUT OF COMBAT CANNOT ACT TODAY: whatever strikes a Boss keeps a character in combat
#: for 3 seconds, a tick included. It stands so that the rule has no exception. The Singularity's can act: a tick strikes a
#: Boss and is no hit, so it does not start that decay's wait again.
ELSEWHERE: tuple[Node, ...] = (
    Node("Ravager_keystone_d_kC", "No Ground Given", every_decay("removed", 1),
         before=(every_decay("removed", 1, (DECAY, KILL_DECAY, OUT_OF_COMBAT_DECAY)),
                 every_decay("removed", 1, BEFORE_HUNGER))),
    Node("SoulCollector_capstone_25", "Reaper's Due", (REAPERS_DUE_FERVOUR,) + every_decay("removed", 1, **A_BOSS_NEAR),
         option=2, before=((REAPERS_DUE_FERVOUR,) + every_decay("removed", 1, (KILL_DECAY,), **A_BOSS_NEAR),
                           (REAPERS_DUE_FERVOUR,) + every_decay("removed", 1, BEFORE_HUNGER, **A_BOSS_NEAR))),
    Node("Berserker_trunk_007", "Battle Cry", every_decay("flat", -0.2),
         before=(every_decay("flat", -0.2, (OUT_OF_COMBAT_DECAY,)), every_decay("flat", -0.2, BEFORE_HUNGER))),
    Node("Shadow_basic_b_c1", "Siege of One", every_decay("increased", -8, **A_BOSS_STRUCK),
         before=(every_decay("increased", -8, (KILL_DECAY, DECAY), **A_BOSS_STRUCK),
                 every_decay("increased", -8, BEFORE_HUNGER, **A_BOSS_STRUCK))),
)

NODES = TREE + ELSEWHERE

#: SNATCH'S SENTENCE NAMES THE DRAG BEFORE THE BLOW since 2026-12-22. Two choices of the tree speak of "a skill that pulls
#: before it strikes" (Heaviest Body and Inversion), the owner's page counts Snatch among those skills, and its sentence
#: said "is struck, dragged to it": a player could have found out only by trying. Its cells are otherwise untouched.
SKILLS_SHEET = "Weapon Skills"
SNATCH_BEFORE = "Every enemy within 3 meters of it is struck, dragged to it, held in place"
SNATCH_NOW = "Every enemy within 3 meters of it is dragged to it, struck, held in place"


#: DARK STAR BURSTS OVER AN AREA AND ITS TAGS DID NOT SAY SO, so nothing that speaks of area skills reached it (2026-12-22).
#: Fold Space and the other Void skills that strike an area carry this tag. ITS HIT CAN NO LONGER BE EVADED and its burst grows
#: with Area of Effect, as for every skill that carries it.
DARK_STARS_TAGS_BEFORE = ("Item.Weapon.Greatsword, Element.Void, Type.Spell, Type.Projectile, Keyword.CC, "
                          "Keyword.DoT.VoidSplinter, Type.Ranged")
DARK_STARS_TAGS_NOW = DARK_STARS_TAGS_BEFORE + ", Type.AOE.PointBlank"


def skill_cells(book) -> list[tuple[object, str, str]]:
    """The two cells of the weapon skills this tree changed that do not hold it yet: the cell, its new text, what changes."""
    sheet = book[SKILLS_SHEET]
    cells = [cell for row in sheet.iter_rows() for cell in row
             if isinstance(cell.value, str) and (SNATCH_BEFORE in cell.value or SNATCH_NOW in cell.value)]
    if len(cells) != 1:
        raise ReapplyError(f"{len(cells)} cells of {SKILLS_SHEET!r} hold Snatch's sentence, not one; look at it by hand")
    sentence = cells[0].value.replace(SNATCH_BEFORE, SNATCH_NOW)

    heads = [cell.value for cell in sheet[1]]
    tags = [row[heads.index("Tags")] for row in sheet.iter_rows(min_row=2)
            if row[heads.index("Skill Name")].value == "Dark Star"]
    if len(tags) != 1 or tags[0].value not in (DARK_STARS_TAGS_BEFORE, DARK_STARS_TAGS_NOW):
        raise ReapplyError(f"Dark Star's tags are not the ones this script knows in {SKILLS_SHEET!r}; look at it by hand")
    wanted = [(cells[0], sentence, "Snatch's sentence names the drag before the blow"),
              (tags[0], DARK_STARS_TAGS_NOW, "Dark Star carries the tag of a skill that strikes an area")]
    return [each for each in wanted if each[0].value != each[1]]


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the tree's rows and the four nodes elsewhere into the workbook at `path`; return the report."""
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES, any_tree=True)
    skills = skill_cells(book)
    if not effects.changed and not skills:
        return ["every row of the Singularity's tree is already written; nothing written"]
    report = effects.report + [what for _, _, what in skills]
    if check_only:
        return report + [f"{effects.changed + len(skills)} change(s) to make; nothing written (--check)"]

    for cell, text, _ in skills:
        cell.value = text
    others = {s.title: base._snapshot(s) for s in book.worksheets if s.title != base.EFFECTS_SHEET}
    base._write(book[base.EFFECTS_SHEET], effects)
    book.save(path)

    # READ BACK FROM DISK: every other sheet as it was, and the rows as planned.
    after = openpyxl.load_workbook(path)
    if [s.title for s in after.worksheets] != [s.title for s in book.worksheets]:
        raise ReapplyError("the sheets changed order or name on saving")
    for title, cells in others.items():
        if base._snapshot(after[title]) != cells:
            raise ReapplyError(f"the sheet {title!r} changed on saving, and it was not written")
    base._read_back(after, effects, base.EFFECTS_SHEET)
    return report + [f"wrote {effects.changed + len(skills)} change(s); {base.EFFECTS_SHEET!r} now holds "
                     f"{len(effects.new)} rows (was {len(effects.old)}), and nothing else changed"]


def take_out(workbook: pathlib.Path) -> None:
    """Put the four nodes of other classes back as before, if the workbook holds them, for a test of an older script that
    refuses a node holding rows it did not write. The tree's own nodes stay: no older script reads them."""
    backwards = tuple(Node(node.key, node.label, node.before[0], node.option, before=(node.rows,)) for node in ELSEWHERE)
    book = openpyxl.load_workbook(workbook)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], backwards, any_tree=True)
    if effects.changed not in (0, len(ELSEWHERE)):
        raise ReapplyError(f"{effects.changed} of the {len(ELSEWHERE)} nodes of other classes would be taken out; the "
                           "workbook holds part of the edit")
    if effects.changed:
        base._write(book[base.EFFECTS_SHEET], effects)
        book.save(workbook)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true",
                        help="report what would change and write nothing; exit 1 if anything would")
    parser.add_argument("--no-generate", action="store_true", help="write the rows without regenerating the CSVs")
    args = parser.parse_args(argv)
    try:
        report = apply(args.workbook, check_only=args.check)
    except ReapplyError as error:
        print(f"Refused: {error}", file=sys.stderr)
        return 2
    for line in report:
        print(line, flush=True)
    if args.check:
        return 1 if report[-1].endswith("(--check)") else 0
    if args.no_generate:
        return 0
    return subprocess.run([sys.executable, str(GENERATOR)], cwd=REPO_ROOT).returncode


if __name__ == "__main__":
    sys.exit(main())
