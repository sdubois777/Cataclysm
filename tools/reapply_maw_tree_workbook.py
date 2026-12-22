"""Write the rows of The Maw's passive tree and the class's stats into the design workbook.

    python tools/reapply_maw_tree_workbook.py
    python tools/reapply_maw_tree_workbook.py --check
    python tools/reapply_maw_tree_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER APPROVED THE TREE ON 2026-12-22. Its sentences are in `docs/The_Maw_Class_Tree_Final.json` and
`docs/DECISIONS.md` has the record. ALL FOUR STEPS ARE HERE: eating and Fervour, the limit, hunger and the class's
stats; then the belly with everything that fills, counts, digests or spits it; then the other keystones and choices; then the chance
to eat a dropped piece of gear, which is a part of three nodes' sentences.

AND ONE CHOICE OF ANOTHER CLASS. The Soul Collector's Reaper's Edge says "those kills give double Fervour", and since a
character can hold both classes the Fervour of an enemy eaten is Fervour of that kill too. Its row was on `fervour_per_kill`
alone; it holds the same row on `fervour_per_enemy_eaten` now. The four nodes and two enchantments about the decay of Fervour
hold a row for hunger as well, which `tools/reapply_singularity_tree_workbook.py` and
`tools/apply_fervour_decay_rows_2026_12_21.py` write.

THE WORKBOOK CANNOT BE MERGED, so this script is how the rows reach it. It uses the machinery of
`tools/reapply_death_trees_workbook.py` (`plan_effects` with `any_tree`), checks by reading the workbook back that no other
sheet or cell moved, refuses a node or a stat that holds anything else, and `--check` writes nothing and exits 1 when
something would be written.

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
MAW = "TheMaw_"
CLASS = "The Maw"

HUNGER = DECAY_RATES[4]
LIMIT = "eating_limit_percent"
REACH = "eating_reach_metres"
PER_ENEMY_EATEN = "fervour_per_enemy_eaten"
EATEN = "enemy_eaten"
DIGESTED = "meal_digested"
MEAL_SECONDS = "meal_seconds"
MEALS = "meals_per_enemy_eaten"
#: "Chance to eat a dropped piece of Legendary or better gear".
EATS_GEAR = "eats_dropped_gear_percent"

#: "For each meal in your belly".
EACH_MEAL = dict(scale="meals_held", step=1)
#: "While your belly is empty".
EMPTY = dict(cond="belly_empty")

#: The rung of an Elite, for "Elite or stronger": 0 Common, 1 Elite, 2 Legendary, 3 Herald, 4 Boss, 5 Cataclysm Boss.
ELITE = 1

#: "Against enemies below 50% health".
WOUNDED = dict(cond="target_health_below", cond_value=50)
#: "Against Elite and stronger enemies".
LARGE = dict(cond="target_rarity_at_least", cond_value=ELITE)
#: "For 4 seconds after you eat an enemy".
AFTER_EATING = dict(cond="seconds_after_enemy_eaten", cond_value=4)
#: "For 3 seconds after you use your Movement skill".
AFTER_MOVING = dict(cond="seconds_after_movement_skill", cond_value=3)

#: The eight damage types, in the order of the workbook's own resistance rows.
DAMAGE_TYPES = ("war", "demonic", "death", "pestilence", "famine", "celestial", "chaos", "void")

#: The class's line, a first guess in the same size as the other classes': a body that must stand within 3 metres of what it
#: eats, so health near the Ravager's, a little leech and damage reduction, and an ordinary pace. Everything a line does not
#: name falls back to `Default`.
CLASS_STATS: tuple[tuple[str, float, float], ...] = (
    ("max_health", 125, 16),
    ("life_leech", 1, 0.02),
    ("damage_reduction", 2, 0.03),
    ("movement_speed", 4.3, 0),
)

#: FERVOUR, AS STEP 1 LEFT IT: the limit of 15%, the 3 metres, the Fervour by the rarity of what is eaten, "Your hits on a
#: Boss generate 3 each, at most twice a second", and hunger's 2 a second.
FERVOUR_WITHOUT_A_BELLY = (
    R(LIMIT, "flat", 15),
    R(REACH, "flat", 3),
    R(PER_ENEMY_EATEN, "flat", 4, cond=base.RUNG_IS, cond_value=0),
    R(PER_ENEMY_EATEN, "flat", 8, cond=base.RUNG_IS, cond_value=1),
    R(PER_ENEMY_EATEN, "flat", 12, cond=base.RUNG_IS, cond_value=2),
    R(PER_ENEMY_EATEN, "flat", 20, cond=base.RUNG_IS, cond_value=3),
    A("class_resource", 3, event="hit_dealt", fraction_of="points", cond="target_is_boss", trigger_cooldown=0.5),
    R(HUNGER, "flat", 2),
)
#: AND AS STEP 2 LEFT IT: "stays in your belly as a meal for 10 seconds".
FERVOUR_WITH_A_BELLY = FERVOUR_WITHOUT_A_BELLY + (R(MEAL_SECONDS, "flat", 10), R(MEALS, "flat", 1))

#: The tree's own nodes, in the order of their numbers on the owner's page: the keystones, the way in, then the four arms.
TREE: tuple[Node, ...] = (
    # BIGGER BITES: 1% for every full 10 Fervour held, up to 10%.
    Node(MAW + "keystone_spine_001", "Bigger Bites", (R(LIMIT, "flat", 1, scale=base.HELD, step=10, cap=10),)),
    # RICH MEAT: "An Elite you eat becomes 2 separate meals in your belly, a Legendary 3 and a Herald 5", over the one that
    # every enemy eaten is.
    Node(MAW + "keystone_spine_002", "Rich Meat",
         (R(MEALS, "flat", 1, cond=base.RUNG_IS, cond_value=1),
          R(MEALS, "flat", 2, cond=base.RUNG_IS, cond_value=2),
          R(MEALS, "flat", 4, cond=base.RUNG_IS, cond_value=3))),
    Node(MAW + "keystone_b_kA", "Bile", (R("weapon_damage_per_meal_digested", "flat", 50),)),
    Node(MAW + "keystone_b_kB", "Slow Stomach", (R("meal_time_runs_near_enemies_metres", "flat", 10),)),
    # SECOND HELPING: a stack of its own for each enemy eaten, 2% each and five at most, all gone after 3 seconds without one.
    Node(MAW + "keystone_a_kA", "Second Helping",
         (R(LIMIT, "flat", 2, scale=base.OWN, step=1, cap=5, event=EATEN, stack_seconds=3),)),

    # ---- the other keystones (step 3), in the order of their numbers on the page
    Node(MAW + "keystone_spine_003", "Long Tongue", (R("pulled_enemies_are_eaten_seconds", "flat", 1),)),
    Node(MAW + "keystone_a_kB", "Carrion", (R("eats_the_dead_within_metres", "flat", 5),)),
    Node(MAW + "keystone_a_kC", "Five Courses", (R("enemies_eaten_per_skills_ready", "flat", 5),)),
    Node(MAW + "keystone_b_kC", "Iron Stomach", (R("eating_removes_oldest_debuff_seconds", "flat", 5),)),
    Node(MAW + "keystone_c_kA", "Bite Through", (R("boss_health_percent_per_bite", "flat", 5),)),
    Node(MAW + "keystone_c_kB", "Gnaw", (R("gnaw_percent_of_maximum_health", "flat", 3),)),
    Node(MAW + "keystone_c_kC", "They Watched", (R("eating_an_elite_holds_others_seconds", "flat", 2),)),
    Node(MAW + "keystone_d_kA", "Jaws First", (R("eats_where_a_move_ends_within_metres", "flat", 3),)),
    Node(MAW + "keystone_d_kB", "Lean",
         (R("walks_through_enemies", "flat", 1, **EMPTY), R("movement_speed_reduction_suppressed", "flat", 1, **EMPTY))),
    Node(MAW + "keystone_d_kC", "Eat the Hand", (R("eats_who_hits_within_metres", "flat", 3),)),

    # ---- the choices, those about meals and those of step 3
    Node(MAW + "capstone_50", "Something in the Way", (R("meal_stops_a_large_hit_every_seconds", "flat", 4),), option=1),
    Node(MAW + "capstone_50", "Mouth in the Ground", (R("area_skills_open_mouths_seconds", "flat", 2),), option=2),
    Node(MAW + "capstone_100", "Bite Off More", (R("full_fervour_bite_weapon_damage", "flat", 1000),), option=2),
    Node(MAW + "capstone_100", "Swallowed Pain", (R("hit_damage_swallowed_percent", "flat", 50),), option=3),
    Node(MAW + "capstone_25", "Drawn Breath", (R("prey_drawn_metres_per_second", "flat", 0.5, **EACH_MEAL),), option=1),
    Node(MAW + "capstone_25", "Spit It Out", (R("weapon_damage_of_a_meal_spat_by_heavy", "flat", 150),), option=2),
    Node(MAW + "capstone_25", "First Bite", (R("eating_reach_on_an_empty_belly_metres", "flat", 12),), option=3),
    # FAST STOMACH: "3 seconds instead of 10" is seven fewer, so Lying Heavy's halves still count.
    Node(MAW + "capstone_50", "Fast Stomach", (R(MEAL_SECONDS, "flat", -7), R("meals_digest_twice", "flat", 1)), option=3),
    # EVERYTHING AT ONCE: "deals 10% more damage for each of them", on the Ultimate alone.
    Node(MAW + "capstone_100", "Everything at Once",
         (R("ultimate_digests_every_meal", "flat", 1),)
         + damage("more", 10, tags="Slot.Ultimate", scale="meals_digested_by_ultimate", step=1), option=1),
    Node(MAW + "capstone_200", "Jaws of the Abyss",
         (R("eats_without_a_hit_within_metres", "flat", 5), R(LIMIT, "flat", 1, **EACH_MEAL)), option=1),
    Node(MAW + "capstone_200", "All of It", (R("weapon_damage_of_each_meal_of_a_full_belly", "flat", 300),), option=2),
    Node(MAW + "capstone_200", "Ouroboros", (R("hunger_takes_health_percent_per_second", "flat", 2),), option=3),

    # FERVOUR, THE BELLY, AND THE GEAR: "a 1.5% chance to be eaten too".
    Node(MAW + "basic_spine_000", "Fervour",
         FERVOUR_WITH_A_BELLY + (R(EATS_GEAR, "flat", 1.5),),
         before=(FERVOUR_WITHOUT_A_BELLY, FERVOUR_WITH_A_BELLY)),
    Node(MAW + "basic_spine_001", "Sharp Teeth", damage("increased", 1) + damage("increased", 1, **WOUNDED)),
    Node(MAW + "basic_spine_002", "Toward the Next", (R("movement_speed", "increased", 2, **AFTER_EATING),)),
    Node(MAW + "basic_spine_003", "Broad Frame", (R("max_health", "increased", 1.5),)),
    Node(MAW + "basic_spine_004", "Full Weight", damage("increased", 0.3, **EACH_MEAL)),
    Node(MAW + "basic_spine_005", "Particular Taste", damage("increased", 1, **LARGE) + (R(EATS_GEAR, "flat", 0.1),),
         before=(damage("increased", 1, **LARGE),)),
    Node(MAW + "basic_spine_006", "To the Last Crumb", (R("class_resource_generation", "increased", 5),)),
    Node(MAW + "basic_spine_007", "Bigger Mouthful", (R(LIMIT, "flat", 0.5),)),
    Node(MAW + "basic_spine_008", "Warm Meal", (A("health", 0.25, event=DIGESTED, fraction_of="maximum"),)),
    Node(MAW + "basic_spine_009", "Used to Hunger", (R(HUNGER, "flat", -0.1),)),
    Node(MAW + "basic_spine_010", "Layer of Fat", (R("damage_reduction", "flat", 0.15, **EACH_MEAL),)),

    # ---- the first arm: the kill
    Node(MAW + "basic_a_stem0", "Smell of Blood", damage("increased", 2, **WOUNDED)),
    Node(MAW + "basic_a_stem1", "Quick Jaws",
         (R("attack_speed", "increased", 1), R("attack_speed", "increased", 1, **AFTER_EATING))),
    # NO GETTING UP: "deal 1.5% less damage to you", and "less" multiplies, as everywhere in the trees.
    Node(MAW + "basic_a_stem2", "No Getting Up",
         (R("damage_taken", "more", -1.5, cond="opponent_health_below", cond_value=50),)),
    Node(MAW + "basic_a_a0", "Soft Spot", (R("crit_chance", "flat", 1.5, **WOUNDED),)),
    Node(MAW + "basic_a_a1", "Shaken Apart", (R("crit_multiplier", "flat", 4, **AFTER_EATING),)),
    Node(MAW + "basic_a_a2", "Drink It Down", (A("mana", 0.5, event=EATEN, fraction_of="maximum"),)),
    Node(MAW + "basic_a_b0", "Stretched Neck", (R(REACH, "flat", 0.1),)),
    Node(MAW + "basic_a_b1", "In Your Face", damage("increased", 2, cond="target_within_metres", cond_value=3)),
    Node(MAW + "basic_a_b2", "Floor Scraps",
         (A("health", 0.3, event="nearby_death", fraction_of="maximum", event_value=5),)),
    # EAGER HANDS: "your other skills" are those other than the one whose hit ate the enemy, which the event names.
    Node(MAW + "basic_a_c0", "Eager Hands", (A("cooldown_reduce_others", 0.05, event=EATEN),)),
    Node(MAW + "basic_a_c1", "Table Manners", (R("cooldown_reduction", "flat", 2),)),

    # ---- the second arm: the belly
    Node(MAW + "basic_b_stem0", "Hard Skin", (R("armor", "increased", 2),)),
    Node(MAW + "basic_b_stem1", "Hard to Budge",
         (R("damage_reduction", "flat", 1, cond="meals_held_at_least", cond_value=3),)),
    Node(MAW + "basic_b_stem2", "Low to the Ground", (R("crowd_control_resistance", "flat", 4),)),
    Node(MAW + "basic_b_a0", "Acid", damage("increased", 3, cond="seconds_after_meal_digested", cond_value=4)),
    Node(MAW + "basic_b_a1", "Down to the Bone", (A("class_resource", 0.25, event=DIGESTED, fraction_of="points"),)),
    Node(MAW + "basic_b_a2", "Close Heat", damage("increased", 2, cond="target_within_metres", cond_value=4)),
    Node(MAW + "basic_b_b0", "Padding", (R("armor", "increased", 0.5, **EACH_MEAL),)),
    Node(MAW + "basic_b_b1", "Lying Heavy", (R(MEAL_SECONDS, "flat", 0.5),)),
    Node(MAW + "basic_b_b2", "Steady Supply", (R("life_leech", "flat", 0.05, **EACH_MEAL),)),
    Node(MAW + "basic_b_c0", "Strong Constitution", (R("debuff_duration_taken", "more", -4),)),
    # USED TO POISON: "all resistances" is a row for each of the eight, as the enchantments about them hold.
    Node(MAW + "basic_b_c1", "Used to Poison", tuple(R(f"resistance_{kind}", "flat", 2) for kind in DAMAGE_TYPES)),

    # ---- the third arm: large prey
    Node(MAW + "basic_c_stem0", "Bigger Prey", damage("increased", 3, **LARGE)),
    Node(MAW + "basic_c_stem1", "Worth the Trouble", (R(PER_ENEMY_EATEN, "flat", 1, **LARGE),)),
    Node(MAW + "basic_c_stem2", "Wrestler",
         (R("damage_reduction", "flat", 1, cond="opponent_rarity_at_least", cond_value=ELITE),)),
    Node(MAW + "basic_c_a0", "Taste for Gold", (R("crit_chance", "flat", 1, **LARGE), R(EATS_GEAR, "flat", 0.15)),
         before=((R("crit_chance", "flat", 1, **LARGE),),)),
    Node(MAW + "basic_c_a1", "Crack the Shell", (R("armor_penetration", "flat", 3, **LARGE),)),
    Node(MAW + "basic_c_a2", "Never Too Big", damage("increased", 3, cond="target_is_boss")),
    Node(MAW + "basic_c_b0", "Locked Jaw",
         (R("attack_speed", "increased", 1, cond="seconds_after_striking_a_boss", cond_value=2),)),
    Node(MAW + "basic_c_b1", "Long Fight", (R("crit_multiplier", "flat", 4, **LARGE),)),
    Node(MAW + "basic_c_b2", "Red to the Wrists",
         (R("life_leech", "flat", 0.5, cond="enemy_of_rarity_in_reach", cond_value=ELITE, reach=15),)),
    Node(MAW + "basic_c_c0", "Loud Eater", damage("increased", 2, cond="ate_an_elite_within_seconds", cond_value=6)),
    Node(MAW + "basic_c_c1", "Nowhere Quick", damage("increased", 3, cond="target_cannot_move")),

    # ---- the fourth arm: hunger and an empty belly
    Node(MAW + "basic_d_stem0", "Always Moving", (R("movement_speed", "increased", 1),)),
    Node(MAW + "basic_d_stem1", "Gaunt", (R("evasion", "flat", 1),)),
    Node(MAW + "basic_d_stem2", "Growling Stomach",
         damage("increased", 2, cond="class_resource_points_below", cond_value=30)),
    Node(MAW + "basic_d_a0", "Coiled", (R("cooldown_reduction", "flat", 3, tags="Slot.Movement"),)),
    Node(MAW + "basic_d_a1", "Landing Bite", damage("increased", 2, **AFTER_MOVING)),
    Node(MAW + "basic_d_a2", "Hard Landing", (R("damage_reduction", "flat", 1.5, **AFTER_MOVING),)),
    Node(MAW + "basic_d_b0", "Nothing to Carry", (R("movement_speed", "increased", 2, **EMPTY),)),
    Node(MAW + "basic_d_b1", "Thin as a Rail", (R("evasion", "flat", 2, **EMPTY),)),
    Node(MAW + "basic_d_b2", "Hollow", damage("increased", 3, **EMPTY)),
    Node(MAW + "basic_d_c0", "Do Not Touch", damage("increased", 2, cond="seconds_after_hit_taken", cond_value=3)),
    Node(MAW + "basic_d_c1", "Come Closer",
         (R("damage_reduction", "flat", 1.5, cond="opponent_within_metres", cond_value=3),)),
)

EXECUTE = A("execute_target", 100, event="hit_dealt", cond="target_health_below", cond_value=15)
DOUBLE_KILL = R(base.PER_KILL, "more", 100, cond="kill_was_an_execute")

#: The one choice of another class, with the rows it held before.
ELSEWHERE: tuple[Node, ...] = (
    Node("SoulCollector_capstone_100", "Reaper's Edge",
         (EXECUTE, DOUBLE_KILL, R(PER_ENEMY_EATEN, "more", 100, cond="kill_was_an_execute")),
         option=2, before=((EXECUTE, DOUBLE_KILL),)),
)

NODES = TREE + ELSEWHERE


def plan_class_stats(sheet) -> base.SheetPlan:
    """The Class Stats sheet's new rows, refusing a stat of The Maw's that already holds other numbers."""
    header, old = base._read(sheet, base.CLASS_COLUMNS)
    report: list[str] = []
    added: list[dict[str, object]] = []
    for stat, start, per_level in CLASS_STATS:
        held = [(float(base._number(cells.get("Base")) or 0), float(base._number(cells.get("Per Level")) or 0))
                for cells in old if (base._text(cells.get("Class")), base._text(cells.get("Stat"))) == (CLASS, stat)]
        if held == [(float(start), float(per_level))]:
            continue
        if held:
            raise ReapplyError(f"{CLASS} {stat} already holds {held}, not {(start, per_level)}; somebody has changed it, so a "
                               "person has to look")
        added.append({"Class": CLASS, "Stat": stat, "Base": base._out(float(start)), "Per Level": base._out(float(per_level))})
        report.append(f"{CLASS} {stat}: base {start:g}, {per_level:g} a level, added")
    return base.SheetPlan(header, old, old + added, report, len(added))


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the tree's rows, the choice elsewhere and the class's stats into the workbook at `path`; return the report."""
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    plans = {base.EFFECTS_SHEET: base.plan_effects(book[base.EFFECTS_SHEET], NODES, any_tree=True),
             base.CLASS_SHEET: plan_class_stats(book[base.CLASS_SHEET])}
    changed = sum(plan.changed for plan in plans.values())
    if not changed:
        return ["every row of The Maw is already written; nothing written"]
    report = [line for plan in plans.values() for line in plan.report]
    if check_only:
        return report + [f"{changed} change(s) to make; nothing written (--check)"]

    others = {s.title: base._snapshot(s) for s in book.worksheets if s.title not in plans}
    for title, plan in plans.items():
        if plan.changed:
            base._write(book[title], plan)
    book.save(path)

    # READ BACK FROM DISK: every other sheet as it was, and the rows as planned.
    after = openpyxl.load_workbook(path)
    if [s.title for s in after.worksheets] != [s.title for s in book.worksheets]:
        raise ReapplyError("the sheets changed order or name on saving")
    for title, cells in others.items():
        if base._snapshot(after[title]) != cells:
            raise ReapplyError(f"the sheet {title!r} changed on saving, and it was not written")
    for title, plan in plans.items():
        base._read_back(after, plan, title)
    return report + [f"wrote {changed} change(s), and nothing else changed"]


def take_out(workbook: pathlib.Path) -> None:
    """Put Reaper's Edge back as before and remove the class's stats, if the workbook holds them, for a test of an older
    script. The tree's own nodes stay: no older script reads them."""
    backwards = tuple(Node(node.key, node.label, node.before[-1], node.option, before=(node.rows,)) for node in ELSEWHERE)
    book = openpyxl.load_workbook(workbook)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], backwards, any_tree=True)
    if effects.changed:
        base._write(book[base.EFFECTS_SHEET], effects)
    sheet = book[base.CLASS_SHEET]
    _, rows = base._read(sheet, base.CLASS_COLUMNS)
    if not plan_class_stats(sheet).changed:
        for index in reversed([i for i, cells in enumerate(rows) if base._text(cells.get("Class")) == CLASS]):
            sheet.delete_rows(index + 2, 1)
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
