"""Say in the design workbook that two enchantments' steps to an enemy need sight of it, then regenerate the CSVs.

    python tools/apply_sight_sentences_2026_12_21.py              # apply, then regenerate the CSVs
    python tools/apply_sight_sentences_2026_12_21.py --check      # write nothing; exit 1 if anything is pending

TWO SENTENCES, EACH IN TWO CELLS: its own in the Enchantments sheet, and the Effect column of its row in the Enchantment
Effects sheet. Each says "you can see" now:
    WAR-SW-M-1   Lunge        "... you move beside the strongest enemy you can see within 10 meters ..."
    DEM-DAG-H-2  Emberpierce  "... moves you behind the nearest other enemy you can see within 6 meters"

WHY. Since 2026-12-21 a move the player did not press a button for takes the Shadow's sight check: an enemy behind a wall is
passed over for the next one (`docs/DECISIONS.md`, the Berserker tree's entry of that date). The coordinating session ruled
the same day that Lunge's sentence says so; Emberpierce's takes the same words for the same reason. Thousand Cuts' sentence,
Lunge's move, is in `docs/Shadow_Class_Tree_Final.json`, not in the workbook.

THE ROWS KEEP THEIR NAMES: a row's name is built from the first 48 characters of its sentence, and the new words come after
them. The scripts that first wrote the sentences (`apply_skill_enchantments_2026_12_04.py` and
`apply_code_built_rows_batch9_2026_12_19.py`) hold the new ones too, because their tests check that the repository's
workbook holds what they write; this script takes both from them.

IDEMPOTENT AND REFUSING, as the earlier dated scripts are: a cell holding the new sentence is left alone, one holding the
old one is rewritten, and anything else is refused with nothing saved. After saving it checks that no other cell of the
workbook changed.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"

sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_code_built_rows_batch9_2026_12_19 as batch9  # noqa: E402
import apply_skill_enchantments_2026_12_04 as first_five  # noqa: E402
from apply_explorer_walk_minimum_text_2026_12_17 import snapshot  # noqa: E402

#: Each old sentence and its new one, the new one as the script that first wrote it now holds it.
SENTENCES = {each.sentence.replace(" you can see within ", " within "): each.sentence
             for each in (*first_five.SKILL_ENCHANTMENTS, *batch9.SKILL_ENCHANTMENTS)
             if each.pool_id in ("WAR-SW-M-1", "DEM-DAG-H-2")}

#: The sheets and columns a sentence stands in.
PLACES = (("Enchantments", "Positives"), ("Enchantment Effects", "Effect"))


def _pending(book) -> list:
    """Every cell that still holds an old sentence; refused when a sheet has not exactly one cell for each sentence."""
    pending = []
    for title, header in PLACES:
        sheet = book[title]
        column = first_five._headers(sheet)[header]
        for old, new in SENTENCES.items():
            holding_old = first_five._rows_where(sheet, column, old)
            held = len(holding_old) + len(first_five._rows_where(sheet, column, new))
            if held != 1:
                raise first_five.RulingError(f"{title}/{header}: {held} cells hold the old or the new sentence of {new!r}, "
                                             "not 1. Nothing was written")
            pending += [(sheet.cell(row, column), new) for row in holding_old]
    return pending


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the sentences; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    before = snapshot(book)
    pending = _pending(book)
    if not pending:
        return ["everything is already written; nothing written"]
    report = [f"{cell.parent.title}!{cell.coordinate}: -> {new!r}" for cell, new in pending]
    if check_only:
        return report + [f"{len(pending)} cell(s) would be written; nothing written (--check)"]
    for cell, new in pending:
        cell.value = new
    book.save(path)
    wanted = {**before, **{(cell.parent.title, cell.coordinate): new for cell, new in pending}}
    if snapshot(openpyxl.load_workbook(path)) != wanted:
        raise first_five.RulingError("read back after saving, the workbook is not the old one with only these sentences "
                                     "changed; restore it from git")
    return report + [f"{len(pending)} cell(s) written, and no other cell changed"]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 if anything would be written")
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--no-generate", action="store_true", help="write the cells without regenerating the CSVs")
    args = parser.parse_args(argv)
    try:
        report = apply(args.workbook, check_only=args.check)
    except first_five.RulingError as error:
        print(error, file=sys.stderr)
        return 2
    print("\n".join(report))
    if args.check:
        return 1 if report[-1].endswith("(--check)") else 0
    if args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
