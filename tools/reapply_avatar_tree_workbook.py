"""Write the Avatar of Madness' passive tree and class line into the design workbook, all four steps.

    python tools/reapply_avatar_tree_workbook.py
    python tools/reapply_avatar_tree_workbook.py --check
    python tools/reapply_avatar_tree_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER APPROVED THE TREE ON 2026-12-22. Its sentences are in `docs/Avatar_of_Madness_Class_Tree_Final.json` and
`docs/DECISIONS.md` has the record. This writes the first node, the keystones Broken Mind and Whose Kill, the 54 small nodes
and the class's six stats. The other keystones and the twelve choices have no row and do nothing yet;
`tools/tests/test_avatar_tree_workbook_script.py` lists them.

AND ONE SENTENCE OF THE `Debuffs` SHEET: a madness lasts its 3 seconds whatever the chance, the owner's answer of 2026-12-22
("at most 3 seconds except where a choice of this tree says otherwise"), so "Magnitude extends the duration" is gone.

THE WORKBOOK CANNOT BE MERGED, so this script is how the rows reach it. It uses the machinery of
`tools/reapply_death_trees_workbook.py`, checks by reading the workbook back that nothing else moved, and `--check` writes
nothing and exits 1 when something would be written.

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

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"

ReapplyError = base.ReapplyError
R = base.R
A = base.A
Node = base.Node
damage = base.damage
AVATAR = "AvatarofMadness_"
CLASS = "Avatar of Madness"

#: The rung of an Elite, for "Elite or stronger": 0 Common, 1 Elite, 2 Legendary, 3 Herald, 4 Boss, 5 Cataclysm Boss.
ELITE = 1

#: "Against mad and frightened enemies".
MAD_OR_AFRAID = dict(cond="target_is_mad_or_frightened")
#: "Against frightened enemies".
AFRAID = dict(cond="target_is_frightened")
#: "For 4 seconds after you madden or frighten an enemy".
AFTER_A_MADNESS = dict(cond="seconds_after_enemy_maddened", cond_value=4)
#: "Against an enemy that took a blow between enemies in the last 3 seconds".
STRUCK_BY_ITS_OWN = dict(cond="target_struck_by_an_enemy_within_seconds", cond_value=3)
#: "For each mad enemy within 10 metres of you, up to 4"; the 10 metres are the game's (`UCataclysmMadness`).
EACH_MAD_ENEMY = dict(scale="mad_enemies_near", step=1, cap=4)
#: "While a mad enemy is within 10 metres of you"; the same 10 metres.
A_MAD_ENEMY_NEAR = dict(cond="mad_enemy_near")

#: In the order of their numbers on the owner's page: the keystones, the way in, then the four arms.
NODES: tuple[Node, ...] = (
    Node(AVATAR + "keystone_spine_001", "Broken Mind", (R("boss_gains_madness_stacks", "flat", 1),)),
    Node(AVATAR + "keystone_spine_002", "Whose Kill", (R("blows_between_enemies_are_your_kills", "flat", 1),)),
    # STEP 2: what follows a mad enemy's blow, and whom a mad enemy attacks.
    Node(AVATAR + "keystone_a_kA", "Every Hand", (R("enemy_blow_weapon_percent", "flat", 30),)),
    Node(AVATAR + "keystone_a_kB", "Sweet Relief", (R("madness_end_returns_damage_percent", "flat", 50),)),
    Node(AVATAR + "keystone_a_kC", "Mob Rule", (R("mad_blow_draws_enemies_within_metres", "flat", 4),)),
    Node(AVATAR + "keystone_d_kA", "Not You", (R("mad_enemies_do_not_attack_you", "flat", 1),)),
    Node(AVATAR + "capstone_25", "Catching", (R("mad_blow_madness_chance", "flat", 20),), option=3),
    Node(AVATAR + "capstone_50", "Point the Finger",
         (R("mad_enemies_attack_your_last_hit_within_metres", "flat", 12),), option=2),
    Node(AVATAR + "capstone_50", "Flailing", (R("mad_blow_also_strikes_near_percent", "flat", 60),), option=3),
    Node(AVATAR + "capstone_100", "Turned Inward", (R("mad_enemies_strike_themselves", "flat", 1),), option=3),
    # STEP 3: madness that spreads, and madness that needs no roll.
    Node(AVATAR + "keystone_spine_003", "Delirium", (R("madness_at_full_fervour_also_maddens_nearest", "flat", 2),)),
    Node(AVATAR + "keystone_b_kA", "Contagious", (R("mad_enemy_death_maddens_nearest_within_metres", "flat", 6),)),
    Node(AVATAR + "keystone_b_kB", "Shared Nightmare", (R("hit_on_a_mad_enemy_hurts_the_others_percent", "flat", 50),)),
    Node(AVATAR + "keystone_c_kB", "The Voices", (R("strongest_enemy_goes_mad_every_seconds", "flat", 5),)),
    Node(AVATAR + "keystone_d_kB", "Look Too Long", (R("enemy_that_hits_you_goes_mad_every_seconds", "flat", 3),)),
    Node(AVATAR + "capstone_25", "First Glance", (R("first_hit_maddens_the_strongest", "flat", 1),), option=1),
    Node(AVATAR + "capstone_25", "Steady Voice", (R("hit_maddens_the_strongest_every_seconds", "flat", 2),), option=2),
    Node(AVATAR + "capstone_50", "Folie à Deux", (R("madness_takes_a_second_enemy_within_metres", "flat", 6),), option=1),
    Node(AVATAR + "capstone_200", "Nobody Spared", (R("madness_passes_on_within_metres", "flat", 4),), option=1),
    Node(AVATAR + "capstone_200", "Laughing Last", (R("madness_stacks_for_every_enemy_needed", "flat", 3),), option=2),
    # STEP 4: fear, and how madness shows. The other distances and seconds of these sentences are the game's.
    Node(AVATAR + "keystone_b_kC", "Paranoia", (R("frightened_enemy_frightens_others_within_metres", "flat", 1.5),)),
    Node(AVATAR + "keystone_c_kA", "Terror", (R("critical_strike_on_a_mad_enemy_frightens_for_seconds", "flat", 2),)),
    Node(AVATAR + "keystone_c_kC", "Fight, Not Flight", (R("hit_turns_fear_into_madness", "flat", 1),)),
    Node(AVATAR + "keystone_d_kC", "Slip Away", (R("movement_skill_frightens_for_seconds", "flat", 2),)),
    Node(AVATAR + "capstone_100", "Falling Further In", (R("full_fervour_falls_per_second", "flat", 10),), option=1),
    Node(AVATAR + "capstone_100", "Run", (R("frightens_instead_of_maddening_weapon_percent", "flat", 40),), option=2),
    Node(AVATAR + "capstone_200", "One of Them", (R("unnoticed_near_a_mad_enemy_after_seconds", "flat", 4),), option=3),

    # FERVOUR, the first node: the chance, 5 for each enemy maddened or frightened, 1 for each blow between enemies, 1 for each
    # hit on a Boss and 5 lost to an enemy's hit. The seconds and "at most once a second" are the game's. A HIT-FIRED ACTION
    # WAITS A QUARTER OF A SECOND UNLESS IT SAYS 0, and this sentence says each.
    Node(AVATAR + "basic_spine_000", "Fervour",
         (R("madness_chance", "flat", 15),
          R("killing_hit_maddens_nearest_within_metres", "flat", 6),
          R("fervour_per_enemy_maddened", "flat", 5),
          R("fervour_per_blow_between_enemies", "flat", 1),
          A("class_resource", 1, event="hit_dealt", fraction_of="points", cond="target_is_boss", trigger_cooldown=0),
          R("fervour_lost_per_enemy_hit", "flat", 5))),
    Node(AVATAR + "basic_spine_001", "Unease", damage("increased", 1) + damage("increased", 1, **MAD_OR_AFRAID)),
    Node(AVATAR + "basic_spine_002", "Skittish", (R("movement_speed", "increased", 2, **AFTER_A_MADNESS),)),
    Node(AVATAR + "basic_spine_003", "Loud Thoughts", (R("madness_chance", "flat", 1),)),
    Node(AVATAR + "basic_spine_004", "Farther Than It Looks", (R("area_of_effect", "increased", 2),)),
    Node(AVATAR + "basic_spine_005", "Racing Mind",
         (R("attack_speed", "increased", 1), R("attack_speed", "increased", 1, **AFTER_A_MADNESS))),
    Node(AVATAR + "basic_spine_006", "Fed by Noise", (R("class_resource_generation", "increased", 5),)),
    Node(AVATAR + "basic_spine_007", "Weak Moment",
         (R("crit_chance", "flat", 1), R("crit_chance", "flat", 1, **MAD_OR_AFRAID))),
    Node(AVATAR + "basic_spine_008", "Great Minds",
         (R("fervour_per_enemy_maddened", "flat", 0.5, cond="target_rarity_at_least", cond_value=ELITE),)),
    Node(AVATAR + "basic_spine_009", "Keep the Thought", (R("fervour_lost_per_enemy_hit", "flat", -0.5),)),
    Node(AVATAR + "basic_spine_010", "Full of Voices", damage("increased", 1, scale=base.HELD, step=20)),

    # ---- the first arm: the blows between enemies
    Node(AVATAR + "basic_a_stem0", "Bad Blood", (R("enemy_blow_damage", "increased", 3),)),
    Node(AVATAR + "basic_a_stem1", "Knife in the Back", damage("increased", 3, **STRUCK_BY_ITS_OWN)),
    Node(AVATAR + "basic_a_stem2", "Other Worries",
         (R("damage_reduction", "flat", 1.5, cond="opponent_struck_by_an_enemy_within_seconds", cond_value=3),)),
    Node(AVATAR + "basic_a_a0", "Lent Strength", (R("enemy_blow_weapon_percent", "flat", 1),)),
    Node(AVATAR + "basic_a_a1", "Already Bleeding", (R("crit_chance", "flat", 1.5, **STRUCK_BY_ITS_OWN),)),
    Node(AVATAR + "basic_a_a2", "Finish the Quarrel", (R("crit_multiplier", "flat", 3, **STRUCK_BY_ITS_OWN),)),
    Node(AVATAR + "basic_a_b0", "Short Tempers", (R("mad_enemy_attack_speed", "increased", 3),)),
    Node(AVATAR + "basic_a_b1", "Good to Watch", (R("health_restored_per_blow_between_enemies_percent", "flat", 0.05),)),
    Node(AVATAR + "basic_a_b2", "One Fewer", (R("fervour_per_death_by_an_enemys_blow", "flat", 0.5),)),
    Node(AVATAR + "basic_a_c0", "Drag Them Down",
         (R("enemy_blow_damage", "increased", 4, cond="target_rarity_at_least", cond_value=ELITE),)),
    Node(AVATAR + "basic_a_c1", "Borrowed Calm", (R("mana_restored_per_enemy_maddened_percent", "flat", 0.3),)),

    # ---- the second arm: many enemies, areas and projectiles
    Node(AVATAR + "basic_b_stem0", "Wide Whisper", damage("increased", 3, tags="Type.AOE")),
    Node(AVATAR + "basic_b_stem1", "Say It Again", (R("cooldown_reduction", "flat", 3, tags="Type.AOE"),)),
    Node(AVATAR + "basic_b_stem2", "Bad Company",
         (R("madness_chance", "flat", 1, cond="target_has_another_enemy_within_metres", cond_value=3),)),
    Node(AVATAR + "basic_b_a0", "Straight to the Head", (R("madness_chance_on_critical_strikes", "flat", 2),)),
    Node(AVATAR + "basic_b_a1", "Empty Stare", (R("mad_enemy_damage_taken", "increased", 1),)),
    Node(AVATAR + "basic_b_a2", "Another One", damage("increased", 2, **AFTER_A_MADNESS)),
    Node(AVATAR + "basic_b_b0", "Carried by the Din", (R("attack_speed", "increased", 0.5, **EACH_MAD_ENEMY),)),
    Node(AVATAR + "basic_b_b1", "All Talking at Once", damage("increased", 1, **EACH_MAD_ENEMY)),
    Node(AVATAR + "basic_b_b2", "Lost in the Crowd", (R("damage_reduction", "flat", 1, **A_MAD_ENEMY_NEAR),)),
    Node(AVATAR + "basic_b_c0", "Thrown Voice",
         damage("increased", 2, tags="Type.Projectile")
         + (R("skill_range", "increased", 3, tags="Type.Projectile"),)),
    Node(AVATAR + "basic_b_c1", "Blind Side", damage("increased", 4, tags="Type.Projectile", **MAD_OR_AFRAID)),

    # ---- the third arm: fear, and one strong enemy
    Node(AVATAR + "basic_c_stem0", "Backs Turned", damage("increased", 3, **AFRAID)),
    Node(AVATAR + "basic_c_stem1", "Dropped Shield", (R("armor_penetration", "flat", 3, **MAD_OR_AFRAID),)),
    Node(AVATAR + "basic_c_stem2", "Run Down", (R("crit_multiplier", "flat", 4, **AFRAID),)),
    Node(AVATAR + "basic_c_a0", "Taste of Fear", (R("fervour_per_enemy_maddened", "flat", 0.5, **AFRAID),)),
    Node(AVATAR + "basic_c_a1", "Cracks in Everyone",
         (R("crit_chance", "flat", 1.5, cond="target_rarity_at_least", cond_value=ELITE),)),
    Node(AVATAR + "basic_c_a2", "Stare It Down",
         (R("damage_reduction", "flat", 1, cond="opponent_rarity_at_least", cond_value=ELITE),)),
    Node(AVATAR + "basic_c_b0", "Hairline",
         damage("increased", 1, cond="target_is_boss", scale="target_madness_stacks", step=1)),
    Node(AVATAR + "basic_c_b1", "Bigger Skull", damage("increased", 3, cond="target_is_boss")),
    Node(AVATAR + "basic_c_b2", "Wear It Down", (R("madness_chance", "flat", 1, cond="target_is_boss"),)),
    Node(AVATAR + "basic_c_c0", "Not Quite Back",
         damage("increased", 2, cond="target_madness_or_fear_ended_within_seconds", cond_value=4)),
    Node(AVATAR + "basic_c_c1", "Behind You",
         damage("increased", 3, cond="target_struck_by_your_movement_skill_within_seconds", cond_value=4)),

    # ---- the fourth arm: staying alive
    Node(AVATAR + "basic_d_stem0", "Thick Walls",
         (R("max_health", "increased", 1), R("max_energy_shield", "increased", 1))),
    Node(AVATAR + "basic_d_stem1", "Inner Room", (R("max_energy_shield", "increased", 2),)),
    Node(AVATAR + "basic_d_stem2", "Untouched Mind",
         (R("damage_reduction", "flat", 1, cond="class_resource_points_at_least", cond_value=50),)),
    Node(AVATAR + "basic_d_a0", "Room for More", (R("class_resource", "flat", 5),)),
    Node(AVATAR + "basic_d_a1", "Wild Swings", (R("damage_reduction", "flat", 1.5, cond="opponent_is_mad"),)),
    # QUIET CORNER: health regeneration for each whole 100 of maximum health, as the Singularity's Warm Core is.
    Node(AVATAR + "basic_d_a2", "Quiet Corner",
         (R("health_regen", "flat", 0.25, scale="max_health", step=100, cond="not_hit_for_seconds", cond_value=3),)),
    Node(AVATAR + "basic_d_b0", "Bad Aim",
         (R("damage_reduction", "flat", 1.5, cond="hit_is_ranged_attack"),
          R("damage_reduction", "flat", 1.5, cond="hit_is_spell"))),
    Node(AVATAR + "basic_d_b1", "Not Where You Stood", (R("evasion", "flat", 1.5, **A_MAD_ENEMY_NEAR),)),
    Node(AVATAR + "basic_d_b2", "From the Doorway", damage("increased", 3, cond="target_beyond_metres", cond_value=6)),
    Node(AVATAR + "basic_d_c0", "Quick Exit", (R("cooldown_reduction", "flat", 3, tags="Slot.Movement"),)),
    Node(AVATAR + "basic_d_c1", "Gone Already",
         (R("damage_reduction", "flat", 1.5, cond="seconds_after_movement_skill", cond_value=3),)),
)

#: (class, stat, level 1 base, gain per level). It keeps away from the enemies it maddens, so it walks faster than the other
#: classes that cast; it has less health than the default line, and an energy shield, which refills after 3 seconds without
#: damage, the time a madness lasts. Every other stat is the `Default` line's.
CLASS_STATS: tuple[tuple[str, str, float, float], ...] = (
    (CLASS, "max_health", 80, 11),
    (CLASS, "max_mana", 80, 10),
    (CLASS, "max_energy_shield", 25, 5),
    (CLASS, "mana_regen", 1.8, 0.2),
    (CLASS, "energy_shield_regen", 5, 1),
    (CLASS, "movement_speed", 4.2, 0),
)

DEBUFFS_SHEET = "Debuffs"
MADNESS_BEFORE = "for 3 seconds. Magnitude extends the duration. Applied by"
MADNESS_NOW = "for 3 seconds, however high the chance. Applied by"


def madness_cell(book):
    """The cell that says how long a madness lasts, and its new text, or None when it says it already."""
    cells = [cell for row in book[DEBUFFS_SHEET].iter_rows() for cell in row
             if isinstance(cell.value, str) and (MADNESS_BEFORE in cell.value or MADNESS_NOW in cell.value)]
    if len(cells) != 1:
        raise ReapplyError(f"{len(cells)} cells of {DEBUFFS_SHEET!r} hold Madness's sentence, not one; look at it by hand")
    wanted = cells[0].value.replace(MADNESS_BEFORE, MADNESS_NOW)
    return None if cells[0].value == wanted else (cells[0], wanted)


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the tree's rows, the class's stats and the one sentence into the workbook at `path`; return the report."""
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES, any_tree=True)
    classes = base.plan_class_stats(book[base.CLASS_SHEET], CLASS_STATS, classes=(CLASS,))
    sentence = madness_cell(book)
    changed = effects.changed + classes.changed + (sentence is not None)
    if not changed:
        return ["every row of the Avatar of Madness is already written; nothing written"]
    report = effects.report + classes.report + (["a madness lasts 3 seconds however high the chance"] if sentence else [])
    if check_only:
        return report + [f"{changed} change(s) to make; nothing written (--check)"]

    if sentence:
        sentence[0].value = sentence[1]
    written = (base.EFFECTS_SHEET, base.CLASS_SHEET)
    others = {s.title: base._snapshot(s) for s in book.worksheets if s.title not in written}
    base._write(book[base.EFFECTS_SHEET], effects)
    base._write(book[base.CLASS_SHEET], classes)
    book.save(path)

    # READ BACK FROM DISK: every other sheet as it was, and the rows as planned.
    after = openpyxl.load_workbook(path)
    if [s.title for s in after.worksheets] != [s.title for s in book.worksheets]:
        raise ReapplyError("the sheets changed order or name on saving")
    for title, cells in others.items():
        if base._snapshot(after[title]) != cells:
            raise ReapplyError(f"the sheet {title!r} changed on saving, and it was not written")
    base._read_back(after, effects, base.EFFECTS_SHEET)
    base._read_back(after, classes, base.CLASS_SHEET)
    return report + [f"wrote {changed} change(s); {base.EFFECTS_SHEET!r} now holds {len(effects.new)} rows "
                     f"(was {len(effects.old)}) and {base.CLASS_SHEET!r} {len(classes.new)} (was {len(classes.old)}), and "
                     "nothing else changed"]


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
