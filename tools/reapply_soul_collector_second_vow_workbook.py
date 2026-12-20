"""Write the Soul Collector tree's Second Vow and Wearer of the Dead's gate into the design workbook's Passive Effects.

    python tools/reapply_soul_collector_second_vow_workbook.py
    python tools/reapply_soul_collector_second_vow_workbook.py --check
    python tools/reapply_soul_collector_second_vow_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER'S EDIT OF THE SOUL COLLECTOR TREE, 2026-12-19, slice 3: three capstone options. Death's Focus (was Second
Wind) and Unspent (was Death's Focus) on the Second Vow, and Wearer of the Dead's Fervour gate on the Final Vow. They are
`SOUL_COLLECTOR_SECOND_VOW` in `tools/reapply_death_trees_workbook.py`; this script holds no rows of its own and writes
only those three options. The sentences are in `docs/Soul_Collector_Class_Tree_Final.json`; `docs/DECISIONS.md` has
the record.

AND "ABOVE N FERVOUR" MEANS STRICTLY ABOVE EVERYWHERE (the coordinating session, 2026-12-20, applying the owner's rule
of one phrase, one meaning): the three Bulwark nodes whose sentence says "above N Fervour" and whose rows were written
under the inclusive `class_resource_points_at_least` are moved to `class_resource_points_above`, the same figure, as
`ABOVE_N_FERVOUR` lists them. Only the Condition cell of those rows changes. The scripts that wrote them
(`tools/reapply_war_riders_workbook.py`, `tools/reapply_war_fervour_spends_workbook.py`,
`tools/reapply_war_trees_data_rows_workbook.py`) name the strict condition since.

THE WORKBOOK CANNOT BE MERGED, so this script is how the change reaches it: it rewrites an option only when it holds
exactly the rows it held on `development` 3ee949a78 (each option's `before`), leaves alone one already holding the new
rows, and refuses anything else. It uses the machinery of `tools/reapply_death_trees_workbook.py` (`plan_effects`),
checks by reading the workbook back that no other sheet or cell moved, and `--check` writes nothing and exits 1 when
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

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"

ReapplyError = base.ReapplyError

#: The three capstone options, as the base script holds them.
NODES: tuple[base.Node, ...] = tuple(
    node for node in base.NODES
    if (node.key, node.option) in {(vow.key, vow.option) for vow in base.SOUL_COLLECTOR_SECOND_VOW})


#: The inclusive and the strict condition, and the rows moved from one to the other.
AT_LEAST = "class_resource_points_at_least"
ABOVE = "class_resource_points_above"

#: (node, its label, the condition's figure, the stats of the rows under it, in sheet order). Steeled Resolve's third row,
#: the drain cut by 3 from six points, has no condition and is not touched.
ABOVE_N_FERVOUR: tuple[tuple[str, str, float, tuple[str, ...]], ...] = (
    ("Bulwark_basic_trunk_009", "Steeled Resolve", 50, ("damage_reduction", "fervour_drain_per_second")),
    ("Bulwark_basic_ic_resolve_001", "Iron Will", 75,
     ("block_negation_chance", "fervour_cost_per_negated_block", "fervour_cost_per_negated_block")),
    ("Bulwark_keystone_trunk_001", "Unbroken", 50, ("immune_to_stun",)),
)


def move_to_strictly_above(rows: list[dict[str, object]]) -> tuple[int, list[str]]:
    """Set `ABOVE` on each row `ABOVE_N_FERVOUR` names, in place; return how many changed and the report.

    A node already holding them under `ABOVE` is left alone. Anything else -- another count, another stat, another figure,
    or another condition -- is refused, since somebody has written the node since."""
    changed = 0
    report: list[str] = []
    for node, label, figure, stats in ABOVE_N_FERVOUR:
        conditioned = [row for row in rows if row.get("Node") == node and row.get("Condition")]
        found = tuple(str(row.get("Stat")) for row in conditioned)
        conditions = {row.get("Condition") for row in conditioned}
        figures = {float(row.get("Condition Value") or 0) for row in conditioned}
        if found != stats or not conditions <= {AT_LEAST, ABOVE} or figures != {float(figure)}:
            raise ReapplyError(f"{node} ({label}) holds conditioned rows {found} under {sorted(map(str, conditions))} "
                               f"at {sorted(figures)}; expected {stats} under {AT_LEAST} or {ABOVE} at {figure:g}. "
                               "Nothing was written")
        if conditions == {ABOVE}:
            report.append(f"{node} ({label}): already strictly above {figure:g} Fervour; left alone")
            continue
        for row in conditioned:
            if row["Condition"] == AT_LEAST:
                row["Condition"] = ABOVE
                changed += 1
                report.append(f"{node} ({label}): {row['Stat']} {AT_LEAST} {figure:g} -> {ABOVE} {figure:g}")
    return changed, report


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Rewrite the three options' rows in the workbook at `path`; return the report."""
    if len(NODES) != 3:
        raise ReapplyError(f"expected the three options of the Second Vow slice and found {len(NODES)}")
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES)
    moved, moved_report = move_to_strictly_above(effects.new)
    effects.changed += moved
    effects.report.extend(moved_report)
    if not effects.changed:
        return ["every row of the Second Vow slice is already written; nothing written"]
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
