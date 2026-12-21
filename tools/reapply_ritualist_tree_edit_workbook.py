"""Write the owner's Ritualist tree edit of 2026-12-20 into the design workbook's Passive Effects.

    python tools/reapply_ritualist_tree_edit_workbook.py
    python tools/reapply_ritualist_tree_edit_workbook.py --check
    python tools/reapply_ritualist_tree_edit_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER EDITED THE RITUALIST CLASS TREE ON 2026-12-20 and ruled the four mechanics it replaced used nowhere else, to
be removed with their code. The sentences are in `docs/Ritualist_Class_Tree_Final.json`; `docs/DECISIONS.md` has the
record. Each node below is rewritten only when it holds exactly the rows it held on `development` fe0f7a709 (its
`before`), left alone when it already holds the new rows, and refused otherwise.

THE WORKBOOK CANNOT BE MERGED, so this script is how the change reaches it. It uses the machinery of
`tools/reapply_demonic_tree_rework_workbook.py` (`plan`, `write`), which is the script that last wrote these Ritualist
rows, checks by reading the workbook back that no other sheet moved, and `--check` writes nothing and exits 1 when
something would be written.

AFTERWARDS the DataTable assets need the editor step,
`python tools/run_editor_python.py tools/generate_datatable_assets.py`.
"""

from __future__ import annotations

import pathlib
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import reapply_demonic_tree_rework_workbook as base  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"

R = base.Row
T = "Ritualist_"

#: The Maddening Swarm's "a 30% chance to inflict Madness on hit", a minion's own chance, which the minion ailment
#: affixes already grant (issue #3098, Part 6).
MADDENING_SWARM_CHANCE = 30

#: For the Horde's "maximum Fervour equal to half the maximum Energy Shield you would otherwise have": half a point of
#: Fervour for each point of the shield before its removal, so a step of one, which the node text check holds a
#: sentence with no step number in it to.
FOR_THE_HORDE_FERVOUR_PER_SHIELD = 0.5

#: One change a node (option 0) or capstone option, before and after, as `base.Change` holds it.
CHANGES: tuple[base.Change, ...] = (
    # THE SWARM BECOMES THE MADDENING SWARM. Its flag summoned a minion where a kill fell.
    base.node(T + "keystone_b_kA",
              (R("kill_summons_minion_where_it_fell", "flat", 1),),
              (R("minion_madness_chance", "flat", MADDENING_SWARM_CHANCE),),
              label="The Maddening Swarm"),
    # CAST FROM WARD BECOMES FOR THE HORDE, the Second Pact's third option. Cast from Ward's flag paid a skill cost the
    # mana could not cover from the energy shield.
    base.option(T + "capstone_50", 3,
                (R("skill_cost_paid_from_energy_shield", "flat", 1, option=3),),
                (R("max_energy_shield", "removed", 1, option=3),
                 R("class_resource", "flat", FOR_THE_HORDE_FERVOUR_PER_SHIELD, scale="energy_shield_before_removal",
                   step=1, option=3)),
                label="For the Horde"),
    # PRESS-GANGED BECOMES HIVE MIND. Press-Ganged replaced a minion where it died, no more than once every 10 seconds;
    # Hive Mind's minions reserve 10 more Fervour, added after every reduction as ruled on 2026-12-20, and each carries
    # a copy of every aura the player has up (a flag of 1).
    base.node(T + "keystone_a_kB",
              (R("minion_death_replaced_every_seconds", "flat", 10),),
              (R("minion_reserve_added", "flat", 10), R("minions_replicate_your_auras", "flat", 1)),
              label="Hive Mind"),
    # DOMINION TAKES THE NEAREST NON-BOSS ENEMY WHEN A MINION DIES (a flag of 1), in place of the 15 points it added to
    # Subjugate's health threshold. The stat and its attribute are removed from the game.
    base.node(T + "keystone_a_kA",
              (R("possession_threshold_bonus", "flat", 15),),
              (R("minion_death_takes_nearest_enemy", "flat", 1),),
              label="Dominion"),
    # QUICK WARD BECOMES RENEWING WARD: the same row, relabelled, as the owner gave "Quick Ward" to the Shadow tree.
    base.node(T + "basic_c_stem1",
              (R("energy_shield_regen", "increased", 3),),
              (R("energy_shield_regen", "increased", 3),),
              label="Renewing Ward"),
)


def apply(path: pathlib.Path = base.WORKBOOK, check_only: bool = False) -> list[str]:
    """Rewrite the edited nodes' rows in the workbook at `path`; return the report."""
    book = base.openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    sheet = book[base.SHEET]
    the_plan = base.plan(sheet, CHANGES)
    if not the_plan.changed and not the_plan.add_cap_column:
        return ["every row of the Ritualist tree edit is already written; nothing written"]
    report = list(the_plan.report)
    if check_only:
        return report + [f"{the_plan.changed} change(s) to make; nothing written (--check)"]

    others = {s.title: base._snapshot(s) for s in book.worksheets if s.title != base.SHEET}
    header = base.write(sheet, the_plan)
    book.save(path)

    # READ BACK FROM DISK: every other sheet as it was, and this one exactly as planned.
    after = base.openpyxl.load_workbook(path)
    if [s.title for s in after.worksheets] != [s.title for s in book.worksheets]:
        raise base.ReapplyError("the sheets changed order or name on saving")
    for title, cells in others.items():
        if base._snapshot(after[title]) != cells:
            raise base.ReapplyError(f"the sheet {title!r} changed on saving, and it was not written")
    rows = [dict(zip(header, values, strict=False))
            for values in after[base.SHEET].iter_rows(min_row=2, max_col=len(header), values_only=True)]
    while rows and all(v is None for v in rows[-1].values()):
        rows.pop()
    if rows != [{name: cells.get(name) for name in header} for cells in the_plan.new]:
        raise base.ReapplyError(f"{base.SHEET!r} did not read back as intended")
    return report + [f"wrote {the_plan.changed} change(s); {base.SHEET!r} now holds {len(the_plan.new)} rows "
                     f"(was {len(the_plan.old)}), and no other sheet changed"]


def main(argv: list[str] | None = None) -> int:
    import argparse
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=base.WORKBOOK)
    parser.add_argument("--check", action="store_true",
                        help="report what would change and write nothing; exit 1 if anything would")
    parser.add_argument("--no-generate", action="store_true", help="write the rows without regenerating the CSVs")
    args = parser.parse_args(argv)
    try:
        report = apply(args.workbook, check_only=args.check)
    except base.ReapplyError as error:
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
