"""Re-apply the workbook edit that makes War's Battlefield Tactics row Siege Lines to a fresh copy, then regenerate.

WHY THIS EXISTS. `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge, and other open branches write it too.
Whichever lands after another takes the other's workbook whole and re-runs this script on it. The edit is recorded
here as data rather than as a binary.

THE EDIT. Two cells of one row of the Dungeon Modifiers sheet: the War row named Battlefield Tactics, found by its
Cataclysm Type and its Modifier Name before or after the edit, never by a row number. On 2026-12-03 the owner, asked
to replace or remove that row, chose the option labelled "Siege Lines (Recommended)", whose text was

    "Barricades cut each floor; every line has one gap, and enemies hold the gaps."

So the Modifier Name becomes "Siege Lines" and the Description becomes that text word for word. The Weight, 10, does
not move. `docs/DECISIONS.md` has the ruling and what the game builds from it.

IT REFUSES TO WRITE unless the row holds exactly the two values before the edit or exactly the two after it, and it
verifies afterwards that those two cells are the only cells in the workbook that changed.

    python tools/reapply_siege_lines_workbook.py            # apply, then regenerate
    python tools/reapply_siege_lines_workbook.py --check    # report, write nothing

Run against the workbook already carrying the edit, it reports the row already set and writes nothing, which is its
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
CATACLYSM = "War"
#: The two cells' values before the owner's choice, and after it, by column.
BEFORE = {
    "Modifier Name": "Battlefield Tactics",
    "Description": ("War-themed dungeons feature strategic encounters where players must utilize tactical positioning "
                    "and coordination. Enemies may employ formations, flanking maneuvers, or defensive barriers that "
                    "require players to adapt their approach."),
}
AFTER = {
    "Modifier Name": "Siege Lines",
    "Description": "Barricades cut each floor; every line has one gap, and enemies hold the gaps.",
}


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


def find_cells(book) -> dict:
    """The row's two cells by column, or exit naming why there is not exactly one such row."""
    if SHEET not in book.sheetnames:
        sys.exit(f"the workbook has no sheet {SHEET!r}; refusing")
    ws = book[SHEET]
    header = {str(c.value).strip(): i for i, c in enumerate(ws[1]) if c.value is not None}
    for name in ("Cataclysm Type", *BEFORE):
        if name not in header:
            sys.exit(f"{SHEET} has no column {name!r}; refusing")
    names = {BEFORE["Modifier Name"], AFTER["Modifier Name"]}
    rows = [row for row in ws.iter_rows(min_row=2)
            if row[header["Cataclysm Type"]].value == CATACLYSM and row[header["Modifier Name"]].value in names]
    if len(rows) != 1:
        sys.exit(f"{SHEET}: expected one {CATACLYSM} row named one of {sorted(names)}, found {len(rows)}; refusing")
    return {column: rows[0][header[column]] for column in BEFORE}


def state(values: dict) -> str:
    """"before" or "after" when the row holds exactly those two values, and "neither" for anything else."""
    if values == AFTER:
        return "after"
    if values == BEFORE:
        return "before"
    return "neither"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true", help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)

    book = openpyxl.load_workbook(args.workbook)
    before = snapshot(book)
    cells = find_cells(book)
    where = f"{SHEET} row {next(iter(cells.values())).row} ({CATACLYSM}, Battlefield Tactics or Siege Lines)"
    found = state({column: cell.value for column, cell in cells.items()})
    if found == "after":
        print(f"already set   {where}")
        to_write = []
    elif found == "before":
        to_write = [(cells[column], AFTER[column]) for column in AFTER]
        for cell, value in to_write:
            print(f"to change     {SHEET}!{cell.coordinate}: {cell.value!r} -> {value!r}")
    else:
        sys.exit(f"{where} holds {({c: cell.value for c, cell in cells.items()})!r}, which is neither the two values "
                 f"before this edit ({BEFORE!r}) nor the two after it ({AFTER!r}); refusing")

    if args.check or not to_write:
        print(f"{len(to_write)} of 2 cells to change; nothing written")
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
