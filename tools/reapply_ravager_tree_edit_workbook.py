"""Write the Ravager tree edit of 2026-12-21 into the design workbook's Passive Effects sheet.

    python tools/reapply_ravager_tree_edit_workbook.py
    python tools/reapply_ravager_tree_edit_workbook.py --check
    python tools/reapply_ravager_tree_edit_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER APPROVED A PROPOSAL FOR THE RAVAGER TREE ON 2026-12-21, with the proposal's recommendation for each of its six
questions. The sentences are in `docs/Ravager_Class_Tree_Final.json`, `docs/Bulwark_Class_Tree_Final.json` and
`docs/Shadow_Class_Tree_Final.json`; `docs/DECISIONS.md` has the record. Each node or capstone option below is rewritten
only when it holds exactly the rows it held on `feat/berserker-tree-edit` 9d3df14db (its `before`), left alone when it
already holds the new rows, and refused otherwise. Follow Through, Rendering Blows, Nothing Wasted, Shoulder Through and
Nothing Stops It, the Bulwark's Immovable Object and the Shadow's Fervour and Momentum changed their sentences and not
their rows, and Nowhere to Run and Stoked changed neither, so none of them has an entry.

THE WORKBOOK CANNOT BE MERGED, so this script is how the change reaches it. It uses the machinery of
`tools/reapply_death_trees_workbook.py` (`plan_effects` with `any_tree`, as `tools/reapply_berserker_tree_edit_workbook.py`
does), checks by reading the workbook back that no other sheet or cell moved, and `--check` writes nothing and exits 1
when something would be written.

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
RAV = "Ravager_"

#: "Within 4 metres of you", the reach of every sentence below that counts enemies near.
NEAR_METRES = 4

#: Unbreaking's "no single hit can take more than a quarter of your maximum health", while three or more are near.
UNBREAKING_ENEMIES = 3
UNBREAKING_CAP_PERCENT = 25

#: Nothing Moves You's "At 50 or more Fervour" and "that enemy is stunned for 1 second".
NOTHING_MOVES_YOU_FERVOUR = 50
NOTHING_MOVES_YOU_STUN_SECONDS = 1

#: Overreach's "reach 2 metres further and pull each enemy they hit to within 2 metres of you".
OVERREACH_REACH_METRES = 2
OVERREACH_PULL_METRES = 2

#: In Among Them's "a 4% chance to repeat at once at no cost, up to 40%": 4 an enemy, for at most 10 enemies.
IN_AMONG_THEM_CHANCE = 4
IN_AMONG_THEM_MOST_ENEMIES = 10

#: Wade In's "5% of your weapon damage for each enemy within 4 metres, up to 50%": 5 an enemy, for at most 10 enemies.
WADE_IN_PERCENT = 5
WADE_IN_MOST_ENEMIES = 10

#: Ground Down's "moves and attacks 3% slower, up to 30%", for each second an enemy has stayed near.
GROUND_DOWN_PERCENT_PER_SECOND = 3
GROUND_DOWN_MOST_PERCENT = 30

#: The three Fervour decays: the Ravager's, Bulwark's and Soul Collector's; the Shadow's, after a kill; the Berserker's,
#: out of combat.
DECAY = "fervour_decay_per_second"
KILL_DECAY = "fervour_kill_decay_per_second"
OUT_OF_COMBAT_DECAY = "fervour_decay_out_of_combat_per_second"

#: Siege of One's "Fervour decays 8% slower per point", "While you have hit a Boss in the last 2 seconds".
SIEGE_OF_ONE_PERCENT = -8
SIEGE_OF_ONE_SECONDS = 2


def _repeat_in(slot: str) -> base.Row:
    """In Among Them's chance for one slot. The radius is the row's Event Value, because an action row carries no Reach
    Metres (`REPEAT_SKILL_SCALE` in `tools/generate_datatables.py`)."""
    return A("repeat_skill", IN_AMONG_THEM_CHANCE, event="attack_use", tags=f"Type.Melee, {slot}",
             scale="enemies_in_reach", step=1, cap=IN_AMONG_THEM_MOST_ENEMIES, event_value=NEAR_METRES)


_UNBREAKING_WHILE = dict(cond="enemies_in_reach_at_least", cond_value=UNBREAKING_ENEMIES, reach=NEAR_METRES)
_AT_50_FERVOUR = dict(cond="class_resource_points_at_least", cond_value=NOTHING_MOVES_YOU_FERVOUR)
_AN_ENEMY_NEAR = dict(cond="enemies_in_reach_at_least", cond_value=1, reach=NEAR_METRES)
_FOR_EACH_ENEMY_NEAR = dict(scale="enemies_in_reach", step=1, reach=NEAR_METRES)
_A_BOSS_JUST_HIT = dict(cond="seconds_after_striking_a_boss", cond_value=SIEGE_OF_ONE_SECONDS)

#: Each node and capstone option this edit rewrites, with the rows it held on feat/berserker-tree-edit 9d3df14db.
NODES: tuple[Node, ...] = (
    # UNBREAKING: 15% less damage taken becomes a limit on what one hit can take (`UCataclysmVitalAttributeSet`).
    Node(RAV + "keystone_a_kA", "Unbreaking",
         (R("single_hit_cap_percent_of_maximum_health", "flat", UNBREAKING_CAP_PERCENT, **_UNBREAKING_WHILE),),
         before=((R("damage_taken", "more", -15, **_UNBREAKING_WHILE),),)),
    # NOTHING MOVES YOU: half as long crowd control that ends with its applier becomes an immunity at 50 Fervour, and a
    # stun for whoever's crowd control any immunity stops.
    Node(RAV + "keystone_a_kB", "Nothing Moves You",
         (R("immune_to_crowd_control", "flat", 1, **_AT_50_FERVOUR),
          R("movement_speed_reduction_suppressed", "flat", 1, **_AT_50_FERVOUR),
          A("apply_status_seconds", NOTHING_MOVES_YOU_STUN_SECONDS, event="crowd_control_refused", ailment="Stun")),
         before=((R("crowd_control_resistance", "flat", 50),
                  R("crowd_control_ends_when_its_applier_dies", "flat", 1),
                  R("crowd_control_resistance", "flat", 100, **_AT_50_FERVOUR),
                  R("movement_speed_reduction_suppressed", "flat", 1, **_AT_50_FERVOUR)),)),
    # OVERREACH: the reach stays, and each enemy struck is pulled close (`UCataclysmSkillTemplate::MeleePullToWithinCm`).
    Node(RAV + "keystone_b_kC", "Overreach",
         (R("melee_reach_metres", "flat", OVERREACH_REACH_METRES, tags="Type.Melee"),
          R("melee_hits_pull_to_within_metres", "flat", OVERREACH_PULL_METRES, tags="Type.Melee")),
         before=((R("melee_reach_metres", "flat", 2, tags="Type.Melee"),),)),
    # IN AMONG THEM: 2% more damage for each enemy near becomes a chance for each to repeat a melee basic or Heavy.
    Node(RAV + "keystone_d_kB", "In Among Them",
         (_repeat_in("Slot.Basic"), _repeat_in("Slot.Heavy")),
         before=((R("attack_damage", "more", 2, **_FOR_EACH_ENEMY_NEAR),
                  R("spell_damage", "more", 2, **_FOR_EACH_ENEMY_NEAR)),)),
    # THE FIRST ONSLAUGHT'S WADE IN: damage and armour for each enemy near becomes damage over time to every one of them
    # (`FCataclysmWadeIn::Step`).
    Node(RAV + "capstone_25", "The First Onslaught",
         (R("enemies_near_damaged_within_metres", "flat", NEAR_METRES),
          R("enemies_near_damaged_weapon_percent", "flat", WADE_IN_PERCENT, cap=WADE_IN_MOST_ENEMIES,
            **_FOR_EACH_ENEMY_NEAR)),
         option=1,
         before=((R("armor", "increased", 3, **_FOR_EACH_ENEMY_NEAR),
                  R("attack_damage", "more", 2, **_FOR_EACH_ENEMY_NEAR)),)),
    # THE THIRD ONSLAUGHT'S GROUND DOWN: 15% slower at once becomes 3% slower for each second an enemy has stayed near
    # (`UCataclysmDebuffs::GroundDownStep`).
    Node(RAV + "capstone_100", "Ground Down",
         (R("enemies_near_slowed_within_metres", "flat", NEAR_METRES),
          R("enemies_near_slowed_percent_per_second", "flat", GROUND_DOWN_PERCENT_PER_SECOND),
          R("enemies_near_slowed_most_percent", "flat", GROUND_DOWN_MOST_PERCENT)),
         option=1,
         before=((R("enemies_near_slowed_within_metres", "flat", 4),
                  R("enemies_near_slowed_percent", "flat", 15)),)),
    # NO GROUND GIVEN: "Your Fervour does not decay", in every class's tree and not the Ravager's alone.
    Node(RAV + "keystone_d_kC", "No Ground Given",
         (R(DECAY, "removed", 1), R(KILL_DECAY, "removed", 1), R(OUT_OF_COMBAT_DECAY, "removed", 1)),
         before=((R(DECAY, "removed", 1),),)),
    # UNSTOPPABLE: 100 Crowd Control Resistance becomes the immunity the other trees' nodes state.
    Node(RAV + "keystone_spine_003", "Unstoppable",
         (R("immune_to_crowd_control", "flat", 1, **_AN_ENEMY_NEAR),
          R("movement_speed_reduction_suppressed", "flat", 1, **_AN_ENEMY_NEAR)),
         before=((R("crowd_control_resistance", "flat", 100, **_AN_ENEMY_NEAR),
                  R("movement_speed_reduction_suppressed", "flat", 1, **_AN_ENEMY_NEAR)),)),
    # THE SHADOW'S SIEGE OF ONE: slows the Ravager's kind of decay as well as the Shadow's.
    Node("Shadow_basic_b_c1", "Siege of One",
         (R(KILL_DECAY, "increased", SIEGE_OF_ONE_PERCENT, **_A_BOSS_JUST_HIT),
          R(DECAY, "increased", SIEGE_OF_ONE_PERCENT, **_A_BOSS_JUST_HIT)),
         before=((R(KILL_DECAY, "increased", -8, **_A_BOSS_JUST_HIT),),)),
)


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Rewrite the edited nodes' and options' rows in the workbook at `path`; return the report."""
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES, any_tree=True)
    if not effects.changed:
        return ["every row of the Ravager tree edit is already written; nothing written"]
    if check_only:
        return effects.report + [f"{effects.changed} change(s) to make; nothing written (--check)"]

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
    return effects.report + [f"wrote {effects.changed} change(s); {base.EFFECTS_SHEET!r} now holds "
                             f"{len(effects.new)} rows (was {len(effects.old)}), and no other sheet changed"]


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
