"""Re-apply the workbook edit to Necrotic Ground's regeneration to a fresh copy, then regenerate.

WHY THIS EXISTS. `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge, and other open branches write it too.
Whichever lands after another takes the other's workbook whole and re-runs this script on it. The edit is recorded
here as data rather than as a binary.

THE EDIT. One sentence of one cell: the Description of the Death Cataclysm's Necrotic Ground row on the Dungeon
Modifiers sheet, keyed on the row's Cataclysm Type and Modifier Name and never on a row number. The coordinating
session ruled on 2026-12-03 that

    "Enemies standing in the fog regen their health at 10%/s."

becomes

    "Enemies standing in the fog regen their health at 3%/s, and bosses at 0.5%/s."

and that nothing else in the row moves: not the Weight, and not the rest of the Description. `docs/DECISIONS.md` has
why. The game reads both figures off the row's words through
`tools/tests/test_dungeon_modifier_rules_are_the_rows.py`.

IT REFUSES TO WRITE unless the cell holds exactly one of the two sentences, once, and it verifies afterwards that this
cell is the only one in the workbook that changed.

    python tools/reapply_necrotic_ground_workbook.py            # apply, then regenerate
    python tools/reapply_necrotic_ground_workbook.py --check    # report, write nothing

Run against the workbook already carrying the edit, it reports the cell already set and writes nothing, which is its
positive control.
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

SHEET = "Dungeon Modifiers"
#: The row, by the two columns that together name it.
KEY = {"Cataclysm Type": "Death", "Modifier Name": "Necrotic Ground"}
COLUMN = "Description"
#: The sentence before the ruling, and the ruled sentence word for word.
BEFORE = "Enemies standing in the fog regen their health at 10%/s."
AFTER = "Enemies standing in the fog regen their health at 3%/s, and bosses at 0.5%/s."


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


def find_cell(book):
    """The row's Description cell, or exit naming why there is not exactly one."""
    if SHEET not in book.sheetnames:
        sys.exit(f"the workbook has no sheet {SHEET!r}; refusing")
    ws = book[SHEET]
    header = {str(c.value).strip(): i for i, c in enumerate(ws[1]) if c.value is not None}
    for name in (*KEY, COLUMN):
        if name not in header:
            sys.exit(f"{SHEET} has no column {name!r}; refusing")
    rows = [row for row in ws.iter_rows(min_row=2)
            if all(row[header[name]].value == value for name, value in KEY.items())]
    if len(rows) != 1:
        sys.exit(f"{SHEET}: expected one row with {KEY}, found {len(rows)}; refusing")
    return rows[0][header[COLUMN]]


def edited(text: object) -> tuple[str, str | None]:
    """Whether a Description holds the sentence before, after or neither, and the text the edit gives it.

    Returns ("after", None) for a cell already carrying the ruled sentence, ("before", new text) for one carrying the
    old sentence, and ("neither", None) for anything else: not a string, both sentences, either one twice, or none.
    """
    if not isinstance(text, str):
        return "neither", None
    before, after = text.count(BEFORE), text.count(AFTER)
    if after == 1 and before == 0:
        return "after", None
    if before == 1 and after == 0:
        return "before", text.replace(BEFORE, AFTER)
    return "neither", None


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true", help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)

    book = openpyxl.load_workbook(args.workbook)
    before = snapshot(book)
    cell = find_cell(book)
    where = f"{SHEET}!{cell.coordinate} (Necrotic Ground, {COLUMN})"
    state, new = edited(cell.value)
    if state == "after":
        print(f"already set   {where}")
        to_write = []
    elif state == "before":
        print(f"to change     {where}: {BEFORE!r} -> {AFTER!r}")
        to_write = [(cell, new)]
    else:
        sys.exit(f"{where} holds {cell.value!r}, which carries neither the sentence before this edit ({BEFORE!r}) "
                 f"nor the one after it ({AFTER!r}) exactly once; refusing")

    if args.check or not to_write:
        print(f"{len(to_write)} of 1 cells to change; nothing written")
    else:
        for target, value in to_write:
            target.value = value
        book.save(args.workbook)
        after = snapshot(openpyxl.load_workbook(args.workbook))
        changed = {k for k in set(before) | set(after) if before.get(k) != after.get(k)}
        intended = {(c.parent.title, c.coordinate) for c, _ in to_write}
        if changed != intended:
            sys.exit(f"the save changed {sorted(changed - intended)} and missed {sorted(intended - changed)}; "
                     "inspect the workbook")
        print(f"wrote {len(to_write)} cells, and no other cell changed")

    if args.check or args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
