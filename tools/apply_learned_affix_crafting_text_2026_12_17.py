"""Bring the Crafting sheet's affix crafts to crafting slice 3's rules (issue #2919), then regenerate.

    python tools/apply_learned_affix_crafting_text_2026_12_17.py              # apply, then regenerate the CSVs
    python tools/apply_learned_affix_crafting_text_2026_12_17.py --check      # report, write nothing; exit 1 if work is pending

WHY. Crafting slice 3 built the owner's rulings of 2026-12-16 (`docs/DECISIONS.md`, the 2026-12-17 entries on crafting
slices 0 and 3): the chosen-affix craft adds only a learned affix and always at tier 1, and Raise Tier moves one tier,
never past the tier learned, taking as many base days as the tier it reaches. The design document already says so
(`docs/Cataclysm_GDD_v2.md`, the forge operations table). The coordinating session ruled on 2026-12-17 (ruling 7) that
the workbook is brought to these rules too, the Chaos Stabilizer's "next craft" included. These are the cells:

    Operations, Deterministic Affix:  CR Impact "5 CR per tier of affix" -> "5 CR"
                                      Base Days "1 day per tier of affix. (Max of 8)" -> 1
                                      Note "Guaranteed Affix." -> a learned affix, always at tier 1
    Operations, Upgrade Affix Tier:   Base Days "1(current affix tier)" -> "The tier reached"
                                      Note "Increases affix tier by 1, up to 7." -> and never past the tier learned
    Materials, Potency Crystal:       Functions: never past the tier learned for that affix
    Materials, Chaos Stabilizer:      Functions "the next craft" -> "the craft it is used with"

THE PRICES DO NOT MOVE. Both operations keep their 250 Base Gold: the generator prices a row whose Base Days is a
number at Gold Per Craft Day times that number, at least once, so the Deterministic Affix's 1 gives 250, and a row
whose Base Days is text once, so Upgrade Affix Tier's "The tier reached" gives 250. Raise Tier's residue stays 10 x the
current tier (ruling 1).

KEYED ON CONTENT, NEVER ON A ROW NUMBER: each cell is found by its row's name in column A and its column's header.
IDEMPOTENT AND REFUSING: a cell already holding its new value is left alone, one holding its old value is written, and
one holding anything else is refused with nothing saved. After saving it verifies that only these cells changed.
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

SHEET = "Crafting"
MATERIALS_HEADER = "Material Name"
OPERATIONS_HEADER = "Action"

#: (table, row name, column header, old value, new value)
CELLS = (
    ("operations", "Deterministic Affix", "CR Impact", "5 CR per tier of affix", "5 CR"),
    ("operations", "Deterministic Affix", "Base Days", "1 day per tier of affix. (Max of 8)", 1),
    ("operations", "Deterministic Affix", "Consequence / Note", "Guaranteed Affix.",
     "Guaranteed Affix: one the player has learned, always added at tier 1."),
    ("operations", "Upgrade Affix Tier", "Base Days", "1(current affix tier)", "The tier reached"),
    ("operations", "Upgrade Affix Tier", "Consequence / Note", "Increases affix tier by 1, up to 7.",
     "Increases affix tier by 1, up to 7, never past the tier learned for that affix."),
    ("materials", "Potency Crystal", "Functions",
     "Used to increase an affix to the next tier, up to t7. No difficulty tier gate; cost is the limit.",
     "Used to increase an affix to the next tier, up to t7, never past the tier learned for that affix. No difficulty "
     "tier gate; cost is the limit."),
    ("materials", "Chaos Stabilizer", "Functions", "Reduces the CR gain of the next craft by 50%.",
     "Reduces the CR gain of the craft it is used with by 50%."),
)


class RefusedError(Exception):
    """The workbook is not in a state this script knows how to change; nothing was saved."""


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


def _clean(value) -> str:
    return str(value).strip() if value is not None else ""


def _header_row(ws, first: str) -> int:
    rows = [cell.row for cell in ws["A"] if _clean(cell.value) == first]
    if len(rows) != 1:
        raise RefusedError(f"{SHEET}: expected one row whose first cell is {first!r}, found {len(rows)}; refusing")
    return rows[0]


def find_cell(book, table: str, name: str, column: str):
    """The cell in the named row of a table, under the named header."""
    ws = book[SHEET]
    start = _header_row(ws, MATERIALS_HEADER if table == "materials" else OPERATIONS_HEADER)
    header = {_clean(cell.value): cell.column for cell in ws[start] if cell.value is not None}
    if column not in header:
        raise RefusedError(f"{SHEET} row {start}: no column {column!r}; refusing")
    found = []
    for row in range(start + 1, ws.max_row + 1):
        key = _clean(ws.cell(row=row, column=1).value)
        if not key:
            break
        if key == name:
            found.append(ws.cell(row=row, column=header[column]))
    if len(found) != 1:
        raise RefusedError(f"{SHEET}: expected one {name!r} row in the {table} table, found {len(found)}; refusing")
    return found[0]


def _change(path: pathlib.Path, check_only: bool, reverse: bool = False) -> list[str]:
    book = openpyxl.load_workbook(path)
    before = snapshot(book)
    lines = []
    pending = []
    for table, name, column, old, new in CELLS:
        if reverse:
            old, new = new, old
        cell = find_cell(book, table, name, column)
        where = f"{SHEET}!{cell.coordinate} ({name}, {column})"
        if cell.value == new:
            lines.append(f"already set   {where}")
        elif cell.value == old:
            lines.append(f"to change     {where}")
            pending.append((cell, new))
        else:
            raise RefusedError(f"{where} holds {cell.value!r}, neither {old!r} nor {new!r}; refusing, nothing saved")
    if not pending or check_only:
        lines.append(f"{len(pending)} of {len(CELLS)} cells to change; nothing written")
        return lines
    for cell, new in pending:
        cell.value = new
    book.save(path)
    after = snapshot(openpyxl.load_workbook(path))
    changed = {k for k in set(before) | set(after) if before.get(k) != after.get(k)}
    expected = {(SHEET, cell.coordinate) for cell, _ in pending}
    if changed != expected:
        raise RefusedError(f"the save changed {sorted(changed)}, not only {sorted(expected)}; inspect the workbook")
    lines.append(f"wrote {len(pending)} cells, and no other cell changed")
    return lines


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    return _change(path, check_only)


def take_out(path: pathlib.Path) -> None:
    """Put the old values back, for tests run on a copy of the workbook."""
    _change(path, check_only=False, reverse=True)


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
