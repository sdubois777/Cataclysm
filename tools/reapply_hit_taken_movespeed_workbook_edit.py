"""Re-apply the workbook edit of the hit-taken change (2026-12-21) to a fresh copy, then regenerate.

WHY THIS EXISTS. `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge. If another branch's workbook edit
lands first, this branch takes that workbook whole and re-applies its own cells with this script, so the edit is
recorded as data rather than as a binary.

WHAT IT CHANGES. The owner ruled on 2026-12-21 that the `hit_taken` event and the `seconds_after_hit_taken` condition
count hits only ("yes, ignore dot"): no damage-over-time tick and no aura's pulse. One enchantment on that condition
said "after taking damage", which a tick is. The coordinating session ruled its new words the same day:

    "Gain 20%-50% increased movespeed after taking damage, for 3 seconds"
 -> "Gain 20%-50% increased movespeed after taking damage from a hit, for 3 seconds"

THE KEY DOES NOT CHANGE. The generator names a row from the first 48 characters of its sentence, and the edit falls
after them, so no saved item loses the enchantment (`tools/tests/test_a_reword_must_not_rename_a_row.py`). This script
asserts that before writing.

- Enchantments sheet: the sentence, in the benefits table. Keyed on the old sentence, never on a row number.
- Enchantment Effects sheet: the sentence cell of the enchantment's one effect row, which the generator requires to
  match the Enchantments sheet. Keyed on the row name.

IT REFUSES TO WRITE unless each cell holds the value before the edit or the value after it, and it verifies afterwards
that those are the only cells in the workbook that changed.

    python tools/reapply_hit_taken_movespeed_workbook_edit.py            # apply, then regenerate
    python tools/reapply_hit_taken_movespeed_workbook_edit.py --check    # report, write nothing

Run against the workbook already carrying the edit, it reports every cell already set and writes nothing.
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
from generate_datatables import row_name  # noqa: E402  the generator's own row name, so the keys cannot drift

ENCHANTMENTS = "Enchantments"
EFFECTS = "Enchantment Effects"

#: Enchantments sheet: the benefits table's sentence column, from 0.
POSITIVE_TEXT = 0

#: Enchantment Effects sheet: the enchantment's row name and its sentence, from 0.
EFFECT_KEY, EFFECT_TEXT = 0, 1

OLD = "Gain 20%-50% increased movespeed after taking damage, for 3 seconds"
NEW = "Gain 20%-50% increased movespeed after taking damage from a hit, for 3 seconds"

#: The enchantment's one effect row on the Enchantment Effects sheet.
EFFECT_ROWS = 1


def key_for(sentence: str) -> str:
    """The row name the generator gives a benefit's sentence: its sign and its first 48 characters."""
    return row_name("Positive", sentence[:48])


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

    key = key_for(OLD)
    if key_for(NEW) != key:
        sys.exit(f"the new sentence renames the row from {key} to {key_for(NEW)}; refusing")

    book = openpyxl.load_workbook(args.workbook)
    before = snapshot(book)
    to_write: list[tuple[object, object]] = []
    already = 0

    def want(cell, old, new, where: str) -> None:
        nonlocal already
        if cell.value == new:
            already += 1
        elif cell.value == old:
            to_write.append((cell, new))
        else:
            sys.exit(f"{where} holds {cell.value!r}, neither {old!r} nor {new!r}; refusing")

    # THE SENTENCE, found by its old or its new words, exactly once.
    sheet = book[ENCHANTMENTS]
    cells = [row[POSITIVE_TEXT] for row in sheet.iter_rows(min_row=2)
             if len(row) > POSITIVE_TEXT and row[POSITIVE_TEXT].value in (OLD, NEW)]
    if len(cells) != 1:
        sys.exit(f"{ENCHANTMENTS}: expected one Positive row reading {OLD!r} or {NEW!r}, found {len(cells)}; refusing")
    want(cells[0], OLD, NEW, f"{ENCHANTMENTS}!{cells[0].coordinate}")

    # ITS EFFECT ROW: the sentence, found by the unchanged row name.
    sheet = book[EFFECTS]
    rows = [row for row in sheet.iter_rows(min_row=2) if row[EFFECT_KEY].value == key]
    if len(rows) != EFFECT_ROWS:
        sys.exit(f"{EFFECTS}: {key} owns {len(rows)} rows, not {EFFECT_ROWS}; refusing")
    for row in rows:
        want(row[EFFECT_TEXT], OLD, NEW, f"{EFFECTS}!{row[EFFECT_TEXT].coordinate}")

    print(f"{ENCHANTMENTS} and {EFFECTS}: {len(to_write)} cells to change, {already} already set; key {key} kept")
    if args.check or not to_write:
        print("nothing written")
    else:
        for cell, value in to_write:
            cell.value = value
        intended = {(c.parent.title, c.coordinate) for c, _ in to_write}
        book.save(args.workbook)
        after = snapshot(openpyxl.load_workbook(args.workbook))
        changed = {k for k in set(before) | set(after) if before.get(k) != after.get(k)}
        if changed != intended:
            sys.exit(f"the save changed {sorted(changed - intended)} and missed {sorted(intended - changed)}; "
                     "inspect the workbook")
        print(f"wrote {len(changed)} cells, and no other cell changed")

    if args.check or args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
