"""Re-apply Demonic Guide's 2026-12-02 sentence to the workbook, then regenerate.

WHY THIS EXISTS. `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge,
so a branch records its edit to it as a script run on whichever workbook
development holds when the branch lands. This one is
`fix/demonic-guide-prints-pulse-phasing`'s.

THE RULING. The owner, 2026-12-02, on "You don't take damage if you move away
from it": "Damage over time (Recommended): while you are beyond the distance,
you lose a share of your maximum health every second (figure delegated), with a
visible tether/warning, and the increased damage taken stays too." The figure is
`UCataclysmDungeonModifierEffects::DemonicGuideStrayHealthPercentPerSecond`, 2%,
and the distance `DemonicGuideChainCm`, 12 metres; the sentence states both.
`tools/tests/test_demonic_guide_straying.py` holds the sentence to the two
constants, and `tools/tests/test_dungeon_modifier_rules_are_the_rows.py` to the
phrases the rule's readings rest on.

THE CELL IS KEYED ON ITS ROW'S MODIFIER NAME, NEVER ON A ROW NUMBER: the
Dungeon Modifiers sheet's "Description" in the row whose "Modifier Name" is
"Demonic Guide".

IT REFUSES TO WRITE unless the cell holds either the value it had before the
edit or the value the edit gives it, and it verifies afterwards that no other
cell in the workbook changed.

    python tools/reapply_demonic_guide_straying_workbook_edit.py            # apply, then regenerate
    python tools/reapply_demonic_guide_straying_workbook_edit.py --check    # report, write nothing

Run against the workbook already carrying the edit, it reports the cell already
set and writes nothing, which is its positive control. Regenerating runs
`tools/generate_datatables.py`; the DataTable asset (`DT_DungeonModifiers`) still
needs the editor step, `python tools/run_editor_python.py
tools/generate_datatable_assets.py`.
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
KEY = "Modifier Name"
COLUMN = "Description"
NAME = "Demonic Guide"

BEFORE = ("Player's are chained to a demonic guide. Straying too far from their guide will cause the player to take "
          "increased damage.")
AFTER = ("Players are chained to a demonic guide that walks to the exit. Straying too far from it, more than 12 meters, "
         "makes them take increased damage and lose 2% of their maximum health every second.")


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


def find_cell(book):
    ws = book[SHEET]
    header = {str(c.value).strip(): i for i, c in enumerate(ws[1]) if c.value is not None}
    for name in (KEY, COLUMN):
        if name not in header:
            sys.exit(f"{SHEET} has no column {name!r}; refusing")
    rows = [row for row in ws.iter_rows(min_row=2) if row[header[KEY]].value == NAME]
    if len(rows) != 1:
        sys.exit(f"{SHEET}: expected one row with {KEY} {NAME!r}, found {len(rows)}; refusing")
    return rows[0][header[COLUMN]]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true",
                        help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)

    book = openpyxl.load_workbook(args.workbook)
    before = snapshot(book)
    cell = find_cell(book)
    where = f"{SHEET}!{cell.coordinate} ({NAME}, {COLUMN})"
    if cell.value == AFTER:
        print(f"already set   {where}")
        to_write = False
    elif cell.value == BEFORE:
        print(f"to change     {where}: {BEFORE!r} -> {AFTER!r}")
        to_write = True
    else:
        sys.exit(f"{where} holds {cell.value!r}, neither the value before this edit ({BEFORE!r}) nor after it "
                 f"({AFTER!r}); refusing")

    if args.check or not to_write:
        print(f"{int(to_write)} of 1 cells to change; nothing written")
    else:
        cell.value = AFTER
        book.save(args.workbook)
        after = snapshot(openpyxl.load_workbook(args.workbook))
        changed = {k for k in set(before) | set(after) if before.get(k) != after.get(k)}
        if changed != {(SHEET, cell.coordinate)}:
            sys.exit(f"the save changed {sorted(changed)} rather than only {where}; inspect the workbook")
        print("wrote 1 cell, and no other cell changed")

    if args.check or args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
