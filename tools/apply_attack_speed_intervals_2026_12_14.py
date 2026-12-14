"""Re-state Butcher's Bill's rack and correct four skill descriptions that attack speed's intervals make false.

    python tools/apply_attack_speed_intervals_2026_12_14.py
    python tools/apply_attack_speed_intervals_2026_12_14.py --check

Attack speed branch 2 (docs/DECISIONS.md, 2026-12-14): a repeating skill runs its stated length and hits more often,
its interval divided by the ratio of the attack speed now to the weapon's base rate. Under that baseline an unbuffed
character gets the stated interval on every weapon, so Butcher's Bill's row is re-stated to the figures an axe pair
gave it under the old absolute baseline, 0.333 / 1.25 = 0.2664 s and 10 x 0.2664 / 0.333 = 8 s, and its thirty axes.
The coordinating session ruled the row and the four descriptions on 2026-12-14, under the owner's delegation; the
WORKBOOK GO covers these five cells and nothing else.

| Row | Cell | From | To |
|---|---|---|---|
| Axe / Demonic / Ultimate, Butcher's Bill | Shape Params | `Count=30; Duration=10; Interval=0.333` | `Count=30; Duration=8; Interval=0.2664` |
| the same | Skill Description | "over 10 seconds", "throws them faster and empties the rack sooner." | "over 8 seconds", "throws more of them in that time." |
| Wand / Death / Special, Restless Spirits | Skill Description | ends "...gives you 1 Fervour." | adds "A higher attack speed lets more loose in that time." |
| Crossbow / War / Ultimate, Artillery Barrage | Skill Description | ends "...reserve no Fervour." | adds "A higher attack speed rains down more in that time." |
| Crossbow / Death / Ultimate, None Spared | Skill Description | "a lone enemy takes all twelve" | "a lone enemy takes every bolt", and adds "A higher attack speed looses more in that time." |

IDEMPOTENT AND REFUSING: each cell is found by its row's weapon type, damage type, slot and skill name. A cell already
holding the new text is left alone; one holding the old text is written; one holding anything else is refused and
nothing is saved. AFTER SAVING, IT READS THE WORKBOOK BACK and refuses unless every cell holds its new text. `--check`
writes nothing and exits 1 when anything would be written.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
SHEET = "Weapon Skills"
KEY_COLUMNS = ("Weapon Type", "Damage Type", "Slot", "Skill Name")

BUTCHERS_BILL = ("Axe", "Demonic", "Ultimate", "Butcher's Bill")
RESTLESS_SPIRITS = ("Wand", "Death", "Special", "Restless Spirits")
ARTILLERY_BARRAGE = ("Crossbow", "War", "Ultimate", "Artillery Barrage")
NONE_SPARED = ("Crossbow", "Death", "Ultimate", "None Spared")

#: (row key, column header, the exact text replaced, the text put in its place). Each is a substring of the cell, and
#: the old one must appear exactly once.
EDITS = (
    (BUTCHERS_BILL, "Shape Params", "Count=30; Duration=10; Interval=0.333;", "Count=30; Duration=8; Interval=0.2664;"),
    (BUTCHERS_BILL, "Skill Description", "thirty burning axes thrown over 10 seconds",
     "thirty burning axes thrown over 8 seconds"),
    (BUTCHERS_BILL, "Skill Description", "A higher attack speed throws them faster and empties the rack sooner.",
     "A higher attack speed throws more of them in that time."),
    (RESTLESS_SPIRITS, "Skill Description", "every enemy a spirit kills gives you 1 Fervour.",
     "every enemy a spirit kills gives you 1 Fervour. A higher attack speed lets more loose in that time."),
    (ARTILLERY_BARRAGE, "Skill Description", "Mines from this ability reserve no Fervour.",
     "Mines from this ability reserve no Fervour. A higher attack speed rains down more in that time."),
    (NONE_SPARED, "Skill Description", "a lone enemy takes all twelve", "a lone enemy takes every bolt"),
    (NONE_SPARED, "Skill Description", "Every bolt deals 35% weapon damage and is a critical strike.",
     "Every bolt deals 35% weapon damage and is a critical strike. A higher attack speed looses more in that time."),
)


class RefusedError(RuntimeError):
    """A cell held something other than the old or the new text."""


def _cells(sheet):
    header = [cell.value for cell in sheet[1]]
    keys = [header.index(name) for name in KEY_COLUMNS]
    rows = {}
    for row in sheet.iter_rows(min_row=2):
        key = tuple(row[i].value for i in keys)
        if key in rows:
            raise RefusedError(f"two rows have the key {key}")
        rows[key] = row
    return header, rows


def _plan(book) -> list[tuple]:
    """The writes still to make, as (cell, new value). Raises when a cell holds neither text."""
    header, rows = _cells(book[SHEET])
    pending: dict[tuple, str] = {}
    cells: dict[tuple, object] = {}
    for key, column, old, new in EDITS:
        if key not in rows:
            raise RefusedError(f"no row {key}")
        cell = rows[key][header.index(column)]
        where = (key, column)
        cells[where] = cell
        text = pending.get(where, cell.value or "")
        if new in text and (old not in text or old in new):
            continue
        if text.count(old) != 1:
            raise RefusedError(f"{key} {column}: the text {old!r} appears {text.count(old)} times; refusing")
        pending[where] = text.replace(old, new)
    return [(cells[where], value) for where, value in pending.items()]


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    book = openpyxl.load_workbook(path)
    writes = _plan(book)
    done = [f"{cell.coordinate}: {value}" for cell, value in writes]
    if check_only or not writes:
        return done
    for cell, value in writes:
        cell.value = value
    book.save(path)
    again = _plan(openpyxl.load_workbook(path))
    if again:
        raise RefusedError(f"after saving, {len(again)} write(s) are still planned: the save did not hold")
    return done


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 when anything would be written")
    args = parser.parse_args(argv)
    done = apply(check_only=args.check)
    for line in done:
        print(line)
    if args.check:
        print(f"{len(done)} cell(s) would be written")
        return 1 if done else 0
    print(f"{len(done)} cell(s) written; the workbook read back holds every new text")
    return 0


if __name__ == "__main__":
    sys.exit(main())
