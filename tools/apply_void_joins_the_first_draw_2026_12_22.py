"""Sundering Arc's damage goes from 307% to 309%, because a campaign now meets the Void's creatures. 2026-12-22.

    python -P apply_void_joins_the_first_draw_2026_12_22.py <workbook>            write the cell
    python -P apply_void_joins_the_first_draw_2026_12_22.py <workbook> --check    say what would change, write nothing

One cell: "Damage Percent" of Sundering Arc on "Weapon Skills". The Void joined the Cataclysms a character draws first, so
the Rift Duelist and the Voidling count among a floor's creatures. 5 of 16 are then heavily armoured and not 5 of 14
(`HEAVILY_ARMOURED` in `tools/skill_damage.py`), and the damage method gives this skill, which deals 20% more to them, two
points more. No other skill's figure moves.

It finds the cell by its row's Skill Name and its column's header, so it works on a newer workbook. It stops when the cell
holds neither figure. A second run changes nothing. It reads the saved file back and stops when any other cell changed.
Regenerate the CSVs afterwards: `python tools/generate_datatables.py`.
"""
import sys

import openpyxl

SHEET, SKILL, COLUMN = "Weapon Skills", "Sundering Arc", "Damage Percent"
BEFORE, AFTER = 307, 309


def cells(book):
    return {(sheet.title, cell.coordinate): cell.value for sheet in book for row in sheet.iter_rows() for cell in row
            if cell.value not in (None, "")}


def the_cell(book):
    """Sundering Arc's damage cell."""
    sheet = book[SHEET]
    header = [cell.value for cell in sheet[1]]
    name, column = header.index("Skill Name"), header.index(COLUMN)
    found = [row[column] for row in sheet.iter_rows(min_row=2) if row[name].value == SKILL]
    if len(found) != 1:
        sys.exit(f"refused: {SHEET!r} has {len(found)} rows called {SKILL!r}")
    if found[0].value not in (BEFORE, AFTER):
        sys.exit(f"refused: {SHEET} {found[0].coordinate} holds {found[0].value!r}, neither {BEFORE} nor {AFTER}")
    return found[0]


def main(path, check=False):
    book = openpyxl.load_workbook(path)
    before = cells(book)
    if any(isinstance(value, str) and value.startswith("=") for value in before.values()) or any(
            sheet._charts or sheet._images for sheet in book):
        sys.exit("refused: the workbook holds a formula, a chart or an image, which a save here can lose")
    cell = the_cell(book)
    if cell.value == AFTER:
        print("0 cells to write: it holds the edit")
        return
    print(f"{'to write' if check else 'wrote'} {SHEET} {cell.coordinate}: {cell.value!r} -> {AFTER!r}")
    if check:
        return
    cell.value = AFTER
    book.save(path)
    after = cells(openpyxl.load_workbook(path))
    changed = {key for key in before.keys() | after.keys() if before.get(key) != after.get(key)}
    if changed != {(SHEET, cell.coordinate)}:
        sys.exit(f"THE SAVED FILE IS WRONG: changed {sorted(changed)}")
    print("1 cell written, and no other cell changed")


if __name__ == "__main__":
    main(sys.argv[1], check="--check" in sys.argv[2:])
