"""Re-apply the workbook edit of Fervour slice B (2026-12-18) to a fresh copy, then regenerate.

WHY THIS EXISTS. `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge. If another branch's workbook edit
lands first, this branch takes that workbook whole and re-applies its own cell with this script, so the edit is
recorded as data rather than as a binary.

WHAT IT CHANGES. One cell: the Affixes sheet's name "Flat maximum class resource" becomes "Flat maximum Fervour".
The coordinating session ruled on 2026-12-17 that every player-visible "class resource" says Fervour, without losing
what saves hold. Fervour slice A renamed the 19 enchantment sentences and left this affix waiting, because an affix's
row name is made from its name and saved items store that row name. Slice B added the affix rename table,
`FCataclysmAffixRenames::Aliases()`, which maps `Stat_Flat_maximum_class_resource` to `Stat_Flat_maximum_Fervour`;
`tools/tests/test_every_affix_alias_points_at_a_current_row.py` checks that the new name is a row and the old is not.

Keyed on the OLD NAME in the Affixes sheet's name column, never on a row number. Nothing else in the row changes.

IT REFUSES TO WRITE unless exactly one row holds the old name or the new one, and it verifies afterwards that the one
cell is the only cell in the workbook that changed.

    python tools/reapply_fervour_affix_workbook_edit.py            # apply, then regenerate
    python tools/reapply_fervour_affix_workbook_edit.py --check    # report, write nothing

Run against the workbook already carrying the edit, it reports the cell already set and writes nothing.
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

AFFIXES = "Affixes"

#: The Affixes sheet's name column, from 0.
NAME_COLUMN = 0

OLD_NAME, NEW_NAME = "Flat maximum class resource", "Flat maximum Fervour"


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true",
                        help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)

    book = openpyxl.load_workbook(args.workbook)
    before = snapshot(book)

    sheet = book[AFFIXES]
    cells = [row[NAME_COLUMN] for row in sheet.iter_rows(min_row=2)
             if len(row) > NAME_COLUMN and row[NAME_COLUMN].value in (OLD_NAME, NEW_NAME)]
    if len(cells) != 1:
        sys.exit(f"{AFFIXES}: expected one row named {OLD_NAME!r} or {NEW_NAME!r}, found {len(cells)}; refusing")
    cell = cells[0]
    where = f"{AFFIXES}!{cell.coordinate}"

    if cell.value == NEW_NAME:
        print(f"{where} already reads {NEW_NAME!r}; nothing written")
    elif args.check:
        print(f"{where} reads {OLD_NAME!r} and would read {NEW_NAME!r}; nothing written")
    else:
        cell.value = NEW_NAME
        book.save(args.workbook)
        after = snapshot(openpyxl.load_workbook(args.workbook))
        changed = {k for k in set(before) | set(after) if before.get(k) != after.get(k)}
        intended = {(AFFIXES, cell.coordinate)}
        if changed != intended:
            sys.exit(f"the save changed {sorted(changed - intended)} and missed {sorted(intended - changed)}; "
                     "inspect the workbook")
        print(f"{where}: {OLD_NAME!r} -> {NEW_NAME!r}; wrote 1 cell, and no other cell changed")

    if args.check or args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
