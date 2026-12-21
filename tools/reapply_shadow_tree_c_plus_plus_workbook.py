"""Write the Shadow tree's C++ slices S3, S5 and S6 into the design workbook's Passive Effects sheet.

    python tools/reapply_shadow_tree_c_plus_plus_workbook.py
    python tools/reapply_shadow_tree_c_plus_plus_workbook.py --check
    python tools/reapply_shadow_tree_c_plus_plus_workbook.py --workbook <copy.xlsx> --no-generate

THE OWNER'S EDIT OF THE SHADOW TREE, 2026-12-20, the parts that needed C++, built on one branch as the coordinating
session ordered that day: slice S3 (Sidestep removed, Quick Ward, Slow Exhale, What Doesn't Kill You and Blood Debt),
slice S5 (Blade Echo and Thousand Cuts) and slice S6 (Relentless). Their rows are the `SHADOW_TREE_C_PLUS_PLUS_*`
blocks of `tools/reapply_death_trees_workbook.py`, which owns them; this script holds no rows of its own and writes only
those nodes and options. The sentences are in `docs/Shadow_Class_Tree_Final.json`; `docs/DECISIONS.md` has the record.

THE WORKBOOK CANNOT BE MERGED, so this script is how the change reaches it: it rewrites a node or option only when it
holds exactly the rows it held on `development` fe0f7a709 (each one's `before`), adds the rows of a node new to the
tree, removes the rows of a node taken out of it, leaves alone one already as written, and refuses anything else. It
uses the machinery of `tools/reapply_death_trees_workbook.py` (`plan_effects`), checks by reading the workbook back
that no other sheet or cell moved, and `--check` writes nothing and exits 1 when something would be written.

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

#: The slices' blocks in the base script, in the order they were built.
BLOCKS: tuple[tuple[base.Node, ...], ...] = (base.SHADOW_TREE_C_PLUS_PLUS_S3, base.SHADOW_TREE_C_PLUS_PLUS_S5,
                                               base.SHADOW_TREE_C_PLUS_PLUS_S6)

#: Every node and option the blocks name.
WRITES: frozenset[tuple[str, int]] = frozenset((node.key, node.option) for block in BLOCKS for node in block)

#: Those nodes and options, as the base script holds them after its folds.
NODES: tuple[base.Node, ...] = tuple(node for node in base.NODES if (node.key, node.option) in WRITES)


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Rewrite the slices' rows in the workbook at `path`; return the report."""
    if len(NODES) != len(WRITES):
        raise ReapplyError(f"expected the {len(WRITES)} nodes and options of the Shadow C++ slices and found "
                           f"{len(NODES)} in the base script")
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES)
    if not effects.changed:
        return ["every row of the Shadow C++ slices is already written; nothing written"]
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
