"""Re-apply the workbook edit of issue #3047, the gem rate, to a fresh copy, then regenerate.

WHY THIS EXISTS. `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge, and other open branches write it too
(#3042, and #3019 and #3018 in the War session, on 2026-12-02). Whichever lands after another takes the other's
workbook whole and re-runs this script on it. The edit is recorded here as data rather than as a binary.

THE EDIT. The Gem Drops column of the Enemy Drops sheet is the Gear Drops column times `loot.GEM_DROPS_PER_GEAR_DROP`.
Issue #3047 stopped the Boss rung being rolled (it is placed at a floor's exit), which took the rolled Bosses' gear out
of a full clear, and tier 8 then needed 0.013917 gems a gear drop against 0.0136 shipped. The coordinating session
ruled on 2026-12-02 to apply the existing rule, the tier 8 need rounded up: 0.0140. So six cells, keyed on the row's
Enemy Rarity and never on a row number:

    Common 0.001088 -> 0.00112, Elite 0.0034 -> 0.0035, Legendary 0.0068 -> 0.007, Herald 0.0136 -> 0.014,
    Boss 0.034 -> 0.035, Cataclysm Boss 0.0816 -> 0.084

IT REFUSES TO WRITE unless every one of the six cells holds either the value it had before the edit or the value the
edit gives it, and it verifies afterwards that those six are the only cells in the workbook that changed.

    python tools/reapply_gem_rate_workbook.py            # apply, then regenerate
    python tools/reapply_gem_rate_workbook.py --check    # report, write nothing

Run against the workbook already carrying the edit, it reports all six already set and writes nothing, which is its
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

#: The rate before and after, and the Gear Drops column each Gem Drops cell is that rate times.
RATE_BEFORE = 0.0136
RATE_AFTER = 0.0140
GEAR_DROPS = {"Common": 0.08, "Elite": 0.25, "Legendary": 0.5, "Herald": 1.0, "Boss": 2.5, "Cataclysm Boss": 6.0}

#: (sheet, key column, key value, edited column, value before, value after)
EDITS = tuple(
    ("Enemy Drops", "Enemy Rarity", rarity, "Gem Drops", round(gear * RATE_BEFORE, 6), round(gear * RATE_AFTER, 6))
    for rarity, gear in GEAR_DROPS.items())


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


def find_cell(book, sheet, key_column, key, column):
    ws = book[sheet]
    header = {str(c.value).strip(): i for i, c in enumerate(ws[1]) if c.value is not None}
    for name in (key_column, column):
        if name not in header:
            sys.exit(f"{sheet} has no column {name!r}; refusing")
    rows = [row for row in ws.iter_rows(min_row=2) if row[header[key_column]].value == key]
    if len(rows) != 1:
        sys.exit(f"{sheet}: expected one row with {key_column} {key!r}, found {len(rows)}; refusing")
    return rows[0][header[column]]


def same(value, number: float) -> bool:
    return isinstance(value, (int, float)) and abs(float(value) - number) < 1e-9


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true", help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args()

    book = openpyxl.load_workbook(args.workbook)
    before = snapshot(book)
    to_write = []
    for sheet, key_column, key, column, old, new in EDITS:
        cell = find_cell(book, sheet, key_column, key, column)
        where = f"{sheet}!{cell.coordinate} ({key}, {column})"
        if same(cell.value, new):
            print(f"already set   {where}: {cell.value!r}")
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
