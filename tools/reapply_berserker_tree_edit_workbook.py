"""Write the Berserker tree edit of 2026-12-21 into the design workbook's Passive Effects sheet.

    python tools/reapply_berserker_tree_edit_workbook.py
    python tools/reapply_berserker_tree_edit_workbook.py --check
    python tools/reapply_berserker_tree_edit_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER APPROVED A PROPOSAL FOR THE BERSERKER TREE ON 2026-12-21, answering its eight questions with "Yes,
recommended". The sentences are in `docs/Berserker_Class_Tree_Final.json`; `docs/DECISIONS.md` has the record. Each node
or capstone option below is rewritten only when it holds exactly the rows it held on `development` 5ce232722 (its
`before`), left alone when it already holds the new rows, and refused otherwise. Overwhelming Force and Crimson Tide
changed only their sentences, and Gash and Quickened Edge only their names, so none of the four has an entry.

THE WORKBOOK CANNOT BE MERGED, so this script is how the change reaches it. It uses the machinery of
`tools/reapply_death_trees_workbook.py` (`plan_effects` with `any_tree`, as `tools/reapply_bulwark_tree_edit_workbook.py`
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
B = "Berserker_"

#: Thick Skin's "Each critical strike you deal adds 1% of your Maximum HP to a barrier, up to 20% ... The barrier is
#: lost 4 seconds after your last critical strike".
THICK_SKIN_PERCENT_PER_CRITICAL_STRIKE = 1
THICK_SKIN_CAP_PERCENT = 20
THICK_SKIN_KEPT_SECONDS = 4

#: Iron Will's "20% of the damage your hits deal beyond an enemy's remaining life is leeched as life".
IRON_WILL_OVERKILL_PERCENT = 20

#: Vital Strikes' "its life leech is increased by 1% for every 2 maximum Fervour you have".
VITAL_STRIKES_LEECH_PER_STEP = 1
VITAL_STRIKES_FERVOUR_PER_STEP = 2

#: Unstoppable's "one for every 25 maximum Fervour you have".
UNSTOPPABLE_FERVOUR_PER_ATTACK = 25

#: Cut and Run's "the nearest other enemy you can see within 6 metres of it".
CUT_AND_RUN_METRES = 6

#: Eternal Hunger's "applied instantly": the rate Crimson Tide's five-point part already gives, a payment in a quarter
#: second (`UCataclysmLeech::PayoutRateStat`, 1,100 over the normal 100).
INSTANT_PAYOUT_RATE = 1100


def _weaving(cost_min_points: int | None) -> tuple:
    """Weaving's six rows, its Frenzy cost paid per point (None) or as a flat 3 once a point is spent (1)."""
    stacks = dict(scale="own_stacks", step=1, cap=6, event="different_melee_skill_used", stack_seconds=10,
                  cond="dual_wielding")
    return (R("attack_damage", "increased", 2, **stacks),
            R("spell_damage", "increased", 2, **stacks),
            R("attack_damage", "increased", 2, cond2="in_frenzy", **stacks),
            R("spell_damage", "increased", 2, cond2="in_frenzy", **stacks),
            A("own_stacks_removed", 100, event="same_melee_skill_used"),
            A("class_resource", -3, event="different_melee_skill_used", fraction_of="points", cond="in_frenzy",
              min_points=cost_min_points))


#: Each node and capstone option this edit rewrites, with the rows it held on development 5ce232722.
NODES: tuple[Node, ...] = (
    # WEAVING: "While in Frenzy, each stack you gain costs 3 Fervour". The cost was paid per point, 24 at its 8 points.
    # A row with Min Points and no Per Point From is the flat figure once the points are spent.
    Node(B + "dw_003", "Weaving", _weaving(1), before=(_weaving(None),)),
    # THICK SKIN: damage reduction for Fervour held becomes a barrier built by critical strikes, in the one store Open
    # Wounds' overleech fills (`UCataclysmAbilitySystemComponent::AddCriticalStrikeBarrier`).
    Node(B + "trunk_011", "Thick Skin",
         (A("critical_strike_barrier", THICK_SKIN_PERCENT_PER_CRITICAL_STRIKE, event="critical_strike",
            event_value=THICK_SKIN_CAP_PERCENT, stack_seconds=THICK_SKIN_KEPT_SECONDS),),
         before=((R("damage_reduction", "flat", 1, scale="class_resource_held_percent", step=4, cap=25),),)),
    # IRON WILL: maximum Fervour for maximum health becomes leech of what a killing hit dealt past the enemy's life
    # (`UCataclysmLeech::NoteHit`), and no stun while a leech payment of life is arriving.
    Node(B + "leech_002", "Iron Will",
         (R("overkill_leeched_as_life_percent", "flat", IRON_WILL_OVERKILL_PERCENT),
          R("immune_to_stun", "flat", 1, cond="leeching_life")),
         before=((R("class_resource", "flat", 1, scale="increased_max_health", step=2),),)),
    # THE FIRST OATH'S VITAL STRIKES: damage reduction for life leech becomes a critical strike at maximum Fervour with
    # more life leech.
    Node(B + "capstone_25", "First Oath",
         (R("every_blow_is_critical", "flat", 1, cond="attack_at_full_fervour"),
          R("life_leech", "increased", VITAL_STRIKES_LEECH_PER_STEP, cond="attack_at_full_fervour",
            scale="max_class_resource", step=VITAL_STRIKES_FERVOUR_PER_STEP)),
         option=3,
         before=((R("damage_reduction", "flat", 1, cond="class_resource_above", cond_value=50, scale="life_leech",
                    step=1),),)),
    # THE SECOND OATH'S UNSTOPPABLE: three immunities above 75% Fervour become attacks that count as at maximum Fervour
    # after a real one (`UCataclysmAbilitySystemComponent::GrantAttacksCountedAtFullFervour`).
    Node(B + "capstone_50", "Second Oath",
         (R("attacks_counted_at_full_fervour", "flat", 1, cond="wielding_two_handed_weapon",
            scale="max_class_resource", step=UNSTOPPABLE_FERVOUR_PER_ATTACK),),
         option=1,
         before=((R("movement_speed_reduction_suppressed", "flat", 1, cond="class_resource_above", cond_value=75,
                    cond2="wielding_two_handed_weapon"),
                  R("knockback_suppressed", "flat", 1, cond="class_resource_above", cond_value=75,
                    cond2="wielding_two_handed_weapon"),
                  R("pin_suppressed", "flat", 1, cond="class_resource_above", cond_value=75,
                    cond2="wielding_two_handed_weapon")),)),
    # THE SECOND OATH'S CUT AND RUN: movement speed for enemies near becomes a move to the enemy nearest the one slain.
    Node(B + "capstone_50", "Second Oath",
         (A("move_to_nearest_of_the_slain", CUT_AND_RUN_METRES, event="kill", cond="in_frenzy",
            cond2="dual_wielding"),),
         option=2,
         before=((R("movement_speed", "increased", 5, cond="in_frenzy", scale="enemies_in_reach", step=1,
                    reach=4),),)),
    # THE THIRD OATH'S CRIMSON PACT: critical multiplier for life leech becomes life leech on critical strikes alone,
    # doubled.
    Node(B + "capstone_100", "Third Oath",
         (R("life_leech", "removed", 1, cond="blow_was_not_critical"),
          R("life_leech", "more", 100, cond="blow_was_critical")),
         option=3,
         before=((R("crit_multiplier", "flat", 10, scale="life_leech", step=1),),)),
    # THE FINAL OATH'S ETERNAL HUNGER: overleech to twice maximum health becomes doubled, instant leech and no other
    # recovery of life. The flag is the drawback's of 2026-12-18 (`UCataclysmRegeneration::TopUp`), potions included.
    Node(B + "capstone_200", "Final Oath",
         (R("life_leech", "more", 100),
          R("leech_payout_rate", "flat", INSTANT_PAYOUT_RATE),
          R("health_recovered_only_from_leech", "flat", 1)),
         option=3,
         before=((R("life_leech", "increased", 50),
                  R("leech_overheal_absorb_percent_of_maximum_health", "flat", 100),
                  R("leech_overheal_absorb_decay_percent_per_second", "flat", 1)),)),
)


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Rewrite the edited nodes' and options' rows in the workbook at `path`; return the report."""
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES, any_tree=True)
    if not effects.changed:
        return ["every row of the Berserker tree edit is already written; nothing written"]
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
