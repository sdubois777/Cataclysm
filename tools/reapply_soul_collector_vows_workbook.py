"""Write the Soul Collector tree's slices 7, 5 and 8 (the three vows and Unbroken Chain) into the Passive Effects sheet.

    python tools/reapply_soul_collector_vows_workbook.py
    python tools/reapply_soul_collector_vows_workbook.py --check
    python tools/reapply_soul_collector_vows_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER'S EDIT OF THE SOUL COLLECTOR TREE, 2026-12-19, slices 7, 5 and 8, in one write: the coordinating session
put the three on one branch, one workbook write and one pull request (2026-12-20). Ten nodes and options, each built in
its slice's code commit:
- slice 7, `SOUL_COLLECTOR_SOUL_BARRAGE`: the Final Vow's Soul Barrage;
- slice 5, `SOUL_COLLECTOR_FIRST_VOW_AND_CHAIN`: the First Vow's Full Lantern and Reap Again, Unbroken Chain, and the
  four chain nodes' kill-stack rows marked in the new Stack Seconds From column, which this write adds to the sheet;
- slice 8, `SOUL_COLLECTOR_THIRD_VOW`: the Third Vow's Phylactery and Spent Souls Rise.
They are in `tools/reapply_death_trees_workbook.py`; this script holds no rows of its own and writes only those. The
sentences are in `docs/Soul_Collector_Class_Tree_Final.json`; `docs/DECISIONS.md` has the record.

THE WORKBOOK CANNOT BE MERGED, so this script is how the change reaches it: it rewrites a node or option only when it
holds exactly the rows it held on `development` fe0f7a709 (its `before`), leaves alone one already holding the new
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

#: The ten nodes and options, as the base script holds them.
SLICES = base.SOUL_COLLECTOR_SOUL_BARRAGE + base.SOUL_COLLECTOR_FIRST_VOW_AND_CHAIN + base.SOUL_COLLECTOR_THIRD_VOW
NODES: tuple[base.Node, ...] = tuple(
    node for node in base.NODES if (node.key, node.option) in {(each.key, each.option) for each in SLICES})


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Rewrite the ten nodes' and options' rows in the workbook at `path`; return the report."""
    if len(NODES) != 10:
        raise ReapplyError(f"expected the ten nodes and options of slices 7, 5 and 8 and found {len(NODES)}")
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES)
    if not effects.changed:
        return ["every row of slices 7, 5 and 8 is already written; nothing written"]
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
