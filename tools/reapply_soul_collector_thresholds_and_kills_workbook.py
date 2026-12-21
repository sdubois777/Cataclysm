"""Write the Soul Collector tree's Generous Count, Tolling Count and Last Breath into the design workbook's Passive Effects.

    python tools/reapply_soul_collector_thresholds_and_kills_workbook.py
    python tools/reapply_soul_collector_thresholds_and_kills_workbook.py --check
    python tools/reapply_soul_collector_thresholds_and_kills_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER'S EDIT OF THE SOUL COLLECTOR TREE, 2026-12-19, slice 4: three nodes whose new sentences needed C++, built in
the slice's code commit. They are `SOUL_COLLECTOR_THRESHOLDS_AND_KILLS` in `tools/reapply_death_trees_workbook.py`;
this script holds no rows of its own and writes only those three nodes. The sentences are in
`docs/Soul_Collector_Class_Tree_Final.json`; `docs/DECISIONS.md` has the record.

THE WORKBOOK CANNOT BE MERGED, so this script is how the change reaches it: it rewrites a node only when it holds
exactly the rows it held on `development` f4dd97c15 (each node's `before`), leaves alone one already holding the new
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

#: The three nodes, as the base script holds them.
NODES: tuple[base.Node, ...] = tuple(
    node for node in base.NODES
    if node.option == 0 and node.key in {slice4.key for slice4 in base.SOUL_COLLECTOR_THRESHOLDS_AND_KILLS})


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Rewrite the three nodes' rows in the workbook at `path`; return the report."""
    if len(NODES) != 3:
        raise ReapplyError(f"expected the three nodes of the thresholds and kills slice and found {len(NODES)}")
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES)
    if not effects.changed:
        return ["every row of the thresholds and kills slice is already written; nothing written"]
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
