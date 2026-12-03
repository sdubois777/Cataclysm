"""Re-apply issue #3019's workbook edit to Pyroclasm's row, then regenerate.

WHY THIS EXISTS. `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge,
so a branch records its edit to it as a script run on whichever workbook
development holds when the branch lands. This one is
`fix/whole-cast-damage-and-wand-spell-damage`'s, for the one row no other
script owns: Pyroclasm, the Demonic Greataxe Ultimate. The branch's other two
cells, Annihilator's and Bladestorm's, are War rows and are written by
`tools/reapply_war_skills_workbook.py`, which owns every War row's cells.

THE RULING. The coordinating session, 2026-12-02, on issue #3019, reopening its
own ruling of 2026-11-28 that each swing of a spin takes the Ultimate slot's
figure: the three spinning Ultimates -- Pyroclasm, Annihilator, Bladestorm --
spread the Ultimate's 400% over the WHOLE CAST, as Living Pyre spreads it over
its six pulses (66.67% a pulse, `tools/reapply_aura_damage_workbook_edit.py`).
A spin of 3 s at 0.5 s swings once at the press and six times after
(`UCataclysmStrikeSkill::RepeatsInTheSpin`), seven swings, so 400 / 7 = 57.14%
a swing, written with two decimals as Living Pyre's figure is. Pyroclasm's
closing hit keeps its own 300%, which its sentence states and
`FinalHitPercent=300` carries.

A JUDGEMENT, KEPT BY THE COORDINATING SESSION ON 2026-12-02: the swings share
the 400% and the closing hit keeps its own 300%, so a cast is about 700% for
Pyroclasm and Annihilator and 400% for Bladestorm, against Requiem's 375% to
500% (250%, 1% more for each Fervour spent, 50 to 100 Fervour on a 100-point
bar; at most 700%).

THE ONE CELL, KEYED ON CONTENT AND NEVER ON A ROW NUMBER:

    Weapon Skills, the row whose Skill Name is "Pyroclasm"
        Damage Percent (empty -> 57.14)

IT REFUSES TO WRITE unless the cell holds either the value it had before the
edit or the value the edit gives it, and it verifies afterwards that it is the
only cell in the workbook that changed.

    python tools/reapply_pyroclasm_whole_cast_workbook_edit.py            # apply, then regenerate
    python tools/reapply_pyroclasm_whole_cast_workbook_edit.py --check    # report, write nothing

Run against the workbook already carrying the edit, it reports the cell already
set and writes nothing, which is its positive control.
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

#: The Ultimate slot's figure, and the swings a 3 s spin at 0.5 s makes.
ULTIMATE_PERCENT = 400.0
SWINGS_A_CAST = 7

#: 400 / 7, to two decimals, as Living Pyre's 66.67 is 400 / 6.
PER_SWING = round(ULTIMATE_PERCENT / SWINGS_A_CAST, 2)

#: (sheet, key column, key value, edited column, value before, value after)
EDITS = (
    ("Weapon Skills", "Skill Name", "Pyroclasm", "Damage Percent", None,
     PER_SWING),
)


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


def find_cell(book, sheet, key_column, key, column):
    ws = book[sheet]
    header = {str(c.value).strip(): i for i, c in enumerate(ws[1])
              if c.value is not None}
    for name in (key_column, column):
        if name not in header:
            sys.exit(f"{sheet} has no column {name!r}; refusing")
    rows = [row for row in ws.iter_rows(min_row=2)
            if row[header[key_column]].value == key]
    if len(rows) != 1:
        sys.exit(f"{sheet}: expected one row with {key_column} {key!r}, "
                 f"found {len(rows)}; refusing")
    return rows[0][header[column]]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true",
                        help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true",
                        help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)

    book = openpyxl.load_workbook(args.workbook)
    before = snapshot(book)
    to_write = []
    for sheet, key_column, key, column, old, new in EDITS:
        cell = find_cell(book, sheet, key_column, key, column)
        where = f"{sheet}!{cell.coordinate} ({key}, {column})"
        if cell.value == new:
            print(f"already set   {where}")
        elif cell.value == old:
            print(f"to change     {where}: {old!r} -> {new!r}")
            to_write.append((cell, new))
        else:
            sys.exit(f"{where} holds {cell.value!r}, neither the value before "
                     f"this edit ({old!r}) nor after it ({new!r}); refusing")

    if args.check or not to_write:
        print(f"{len(to_write)} of {len(EDITS)} cells to change; nothing written")
    else:
        for cell, new in to_write:
            cell.value = new
        book.save(args.workbook)
        after = snapshot(openpyxl.load_workbook(args.workbook))
        changed = {k for k in set(before) | set(after)
                   if before.get(k) != after.get(k)}
        intended = {(c.parent.title, c.coordinate) for c, _ in to_write}
        if changed != intended:
            sys.exit(f"the save changed {sorted(changed - intended)} and missed "
                     f"{sorted(intended - changed)}; inspect the workbook")
        print(f"wrote {len(to_write)} cells, and no other cell changed")

    if args.check or args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR),
                            "--workbook", str(args.workbook)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
