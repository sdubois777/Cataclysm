"""Re-apply the workbook edit of slot-specific enchantments (2026-12-17) to a fresh copy, then regenerate.

WHY THIS EXISTS. `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge. If another branch's workbook edit
lands first, this branch takes that workbook whole and re-applies its own cells with this script, so the edit is
recorded as data rather than as a binary.

THE THREE CELLS, on the Enchantments sheet, KEYED ON THE EFFECT TEXT AND NEVER ON A ROW NUMBER. The benefits table is
columns A to E and the drawbacks table F to J; each row's tags are its table's fourth column (D or I).

    "Sockets on this equipment fit any gem type"   D: Item.Slot.Weapon -> empty
        The owner, 2026-12-17: the any-gem socket rolls on any piece. With no slot tag of its own,
        `tools/enchantment_slots.py` places it on every slot by its stat, `socket_fits_any_gem`.
    "Can't use a basic attack" (curly apostrophe)  I: empty -> Stat.Offense.Global
    "You take 10%-20% of the damage you reflect"    I: empty -> Stat.Defense.Retaliation
        The two drawbacks carried no tag at all, so no slot rule could place them; the generator now refuses such
        a row. The tags are what each one hurts, and place them on the offence and retaliation slots, as the
        coordinating session accepted on 2026-12-17.

IT REFUSES TO WRITE unless each cell holds the value before the edit or the value after it, and it verifies afterwards
that those are the only cells in the workbook that changed.

    python tools/reapply_slot_enchantments_workbook_edit.py            # apply, then regenerate
    python tools/reapply_slot_enchantments_workbook_edit.py --check    # report, write nothing

Run against the workbook already carrying the edit, it reports all three already set and writes nothing.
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

SHEET = "Enchantments"

#: Column indices, from 0: a table's effect text, and its tags three columns on.
POSITIVE_TEXT, NEGATIVE_TEXT = 0, 5
TAGS_OFFSET = 3

#: (column holding the effect text, the effect text, value before, value after)
EDITS = (
    (POSITIVE_TEXT, "Sockets on this equipment fit any gem type", "Item.Slot.Weapon", None),
    (NEGATIVE_TEXT, "Can’t use a basic attack", None, "Stat.Offense.Global"),
    (NEGATIVE_TEXT, "You take 10%-20% of the damage you reflect", None, "Stat.Defense.Retaliation"),
)


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


def find_tags_cell(ws, text_column: int, text: str):
    rows = [row for row in ws.iter_rows(min_row=2)
            if len(row) > text_column and row[text_column].value == text]
    if len(rows) != 1:
        sys.exit(f"{SHEET}: expected one row whose column {text_column + 1} is {text!r}, found {len(rows)}; refusing")
    return rows[0][text_column + TAGS_OFFSET]


def blank(value) -> bool:
    return value is None or (isinstance(value, str) and not value.strip())


def same(value, wanted) -> bool:
    return blank(value) if wanted is None else value == wanted


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true",
                        help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)

    book = openpyxl.load_workbook(args.workbook)
    before = snapshot(book)
    ws = book[SHEET]
    to_write = []
    for text_column, text, old, new in EDITS:
        cell = find_tags_cell(ws, text_column, text)
        where = f"{SHEET}!{cell.coordinate} ({text})"
        if same(cell.value, new):
            print(f"already set   {where}")
        elif same(cell.value, old):
            print(f"to change     {where}: {old!r} -> {new!r}")
            to_write.append((cell, new))
        else:
            sys.exit(f"{where} holds {cell.value!r}, neither the value before this edit ({old!r}) nor after it "
                     f"({new!r}); refusing")

    if args.check or not to_write:
        print(f"{len(to_write)} of {len(EDITS)} cells to change; nothing written")
    else:
        for cell, new in to_write:
            cell.value = new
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
