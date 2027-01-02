"""Make the Explorer upgrade "4 less days" state the walk minimum the game has used since 2026-12-17, then regenerate.

    python tools/apply_explorer_walk_minimum_text_2026_12_17.py              # apply, then regenerate the CSVs
    python tools/apply_explorer_walk_minimum_text_2026_12_17.py --check      # report, write nothing; exit 1 if work is pending

ITS WORK IS OVER SINCE 2027-01-01: the upgrade is "Dungeons here wait 3 days longer before they hit." now, so a run of this
script refuses. It stays because two later scripts of the same sheet use its functions.

WHY. The owner's edit of the empire upgrade tree (2026-12-17, merged in #3394) made a reduced walk never go below half
the dungeon's base depth (`FCataclysmDungeon::MinimumWalkDays`). This city upgrade's sentence, which the city screen
shows the player, still said "to a minimum of 1". This script changes that one cell of the City Upgrades sheet:

    Explorer, Tier 1:
    "Dungeons here take 4 less days to beat, to a minimum of 1"
      ->  "Dungeons here take 4 less days to beat, to a minimum of half the dungeon's starting depth"

THE ROW NAME DOES NOT MOVE. `generate_datatables.city_upgrades` names a row from the first 40 characters of this
sentence, "Dungeons here take 4 less days to beat, ", which both sentences share, so the C++ that maps
`Explorer_Dungeons_here_take_4_less_days_to_beat` still finds it. `parse_tier_one` still reads 4: the new sentence has
no other number.

THE OTHER "to a minimum of 1" STAYS. "Dungeons here have 5 fewer floors, to a minimum of 1." limits a dungeon's floors,
not its walk, and the owner said floors may go down to 1 (the coordinating session's ruling of 2026-12-17).

KEYED ON CONTENT, NEVER ON A ROW NUMBER. IDEMPOTENT AND REFUSING: a cell already holding the new text is left alone,
one holding the old text is written, and one holding anything else is refused with nothing saved. After saving it
verifies that this cell is the only one in the workbook that changed.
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

SHEET = "City Upgrades"
KEY_COLUMN = "Type"
COLUMN = "Tier 1"
BRANCH = "Explorer"

OLD = "Dungeons here take 4 less days to beat, to a minimum of 1"
NEW = "Dungeons here take 4 less days to beat, to a minimum of half the dungeon's starting depth"


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


class RefusedError(Exception):
    """The workbook is not in a state this script knows how to change; nothing was saved."""


def find_cell(book, old: str, new: str):
    """The one Explorer row whose Tier 1 cell holds either sentence."""
    ws = book[SHEET]
    header = {str(c.value).strip(): i for i, c in enumerate(ws[1]) if c.value is not None}
    for name in (KEY_COLUMN, COLUMN):
        if name not in header:
            raise RefusedError(f"{SHEET} has no column {name!r}; refusing")
    cells = [row[header[COLUMN]] for row in ws.iter_rows(min_row=2)
             if row[header[KEY_COLUMN]].value == BRANCH and row[header[COLUMN]].value in (old, new)]
    if len(cells) != 1:
        raise RefusedError(f"{SHEET}: expected one {BRANCH} row whose {COLUMN} is {old!r} or {new!r}, "
                           f"found {len(cells)}; refusing")
    return cells[0]


def _change(path: pathlib.Path, old: str, new: str, check_only: bool) -> list[str]:
    book = openpyxl.load_workbook(path)
    before = snapshot(book)
    cell = find_cell(book, old, new)
    where = f"{SHEET}!{cell.coordinate} ({BRANCH}, {COLUMN})"
    if cell.value == new:
        return [f"already set   {where}", "0 of 1 cells to change; nothing written"]
    if check_only:
        return [f"to change     {where}", "1 of 1 cells to change; nothing written"]
    cell.value = new
    book.save(path)
    after = snapshot(openpyxl.load_workbook(path))
    changed = {k for k in set(before) | set(after) if before.get(k) != after.get(k)}
    if changed != {(SHEET, cell.coordinate)}:
        raise RefusedError(f"the save changed {sorted(changed)}, not only {where}; inspect the workbook")
    return [f"to change     {where}", "wrote 1 cell, and no other cell changed"]


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    return _change(path, OLD, NEW, check_only)


def take_out(path: pathlib.Path) -> None:
    """Put the old sentence back, for tests run on a copy of the workbook."""
    _change(path, NEW, OLD, check_only=False)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true", help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)
    try:
        lines = apply(args.workbook, check_only=args.check)
    except RefusedError as error:
        print(error, file=sys.stderr)
        return 2
    print("\n".join(lines))
    if args.check:
        return 1 if any(line.startswith("to change") for line in lines) else 0
    if args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
