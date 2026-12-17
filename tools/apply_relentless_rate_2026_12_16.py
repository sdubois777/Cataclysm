"""Write Relentless's rate of 2026-12-16 into the design workbook's description of it.

    python tools/apply_relentless_rate_2026_12_16.py
    python tools/apply_relentless_rate_2026_12_16.py --check

THE PROJECT OWNER CHOSE, ON 2026-12-16, THAT RELENTLESS REGENERATES 0.5% OF MAXIMUM HEALTH A SECOND RATHER THAN 2%, so
that a weak character can still win. The owner's gatekeeper that day regenerated 485 a second (2% of 24,247) against
the 440 the owner dealt, and could not be killed. The rate is the engine's `RelentlessHealthPerSecondShare`; this
script writes only the sentence a player reads, which until now stated no rate.

ONE CHANGE: THE ENEMY MODIFIERS SHEET'S CELL "Relentless: Regenerates health over time, which no other creature does.",
in the Generic Modifiers column, becomes "Relentless: Regenerates 0.5% of its maximum health every second, which no
other creature does." The sheet holds one column per Cataclysm, each cell "<name>: <description>", which
`tools/generate_datatables.py` splits into `game/Data/EnemyModifiers.csv`.

IDEMPOTENT AND REFUSING, as the earlier dated scripts are: the new sentence is left alone, the old one is replaced, and
anything else is refused and nothing is saved. AFTER SAVING, IT READS THE WORKBOOK BACK and refuses unless the new
sentence is there. `--check` writes nothing and exits 1 when anything would be written. It changes no other cell.

NOT IN `tools/tests/enchantment_scripts_in_order.py`: that list holds the scripts that append enchantment rows, and this
one appends none.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

sys.path.insert(0, str(REPO_ROOT / "tools"))

from apply_skill_enchantments_2026_12_04 import RulingError, _headers  # noqa: E402

ENEMY_MODIFIERS = "Enemy Modifiers"
GENERIC_COLUMN = "Generic Modifiers"
#: The cell before the owner's choice of 2026-12-16, and after it.
OLD = "Relentless: Regenerates health over time, which no other creature does."
NEW = "Relentless: Regenerates 0.5% of its maximum health every second, which no other creature does."


def _relentless_row(sheet, column: int) -> int:
    """The one row of the Generic column holding the old or the new sentence; refused otherwise."""
    found = [row for row in range(2, sheet.max_row + 1)
             if str(sheet.cell(row, column).value or "").startswith("Relentless:")]
    if len(found) != 1:
        raise RulingError(f"{ENEMY_MODIFIERS}/{GENERIC_COLUMN}: {len(found)} cells name Relentless. Nothing was "
                          "written")
    current = sheet.cell(found[0], column).value
    if current not in (OLD, NEW):
        raise RulingError(f"{ENEMY_MODIFIERS}/{GENERIC_COLUMN} row {found[0]} is {current!r}, neither the old "
                          "sentence nor the new one. Nothing was written")
    return found[0]


def _column(sheet) -> int:
    column = _headers(sheet).get(GENERIC_COLUMN)
    if column is None:
        raise RulingError(f"{ENEMY_MODIFIERS} has no {GENERIC_COLUMN!r} column. Nothing was written")
    return column


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the sentence; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    sheet = book[ENEMY_MODIFIERS]
    column = _column(sheet)
    row = _relentless_row(sheet, column)
    where = f"{ENEMY_MODIFIERS}/{GENERIC_COLUMN} row {row}"
    if sheet.cell(row, column).value == NEW:
        return [f"{where}: already {NEW!r}; left alone", "everything is already written; nothing written"]
    if check_only:
        return [f"{where}: -> {NEW!r}", "1 cell(s) would be written; nothing written (--check)"]
    sheet.cell(row, column).value = NEW
    book.save(path)
    # READ BACK: a fresh load of the saved file must hold the new sentence.
    again = openpyxl.load_workbook(path)[ENEMY_MODIFIERS]
    if again.cell(row, column).value != NEW:
        raise RulingError(f"read back after saving, {where} does not hold the new sentence")
    return [f"{where}: -> {NEW!r}", "1 cell(s) written, and read back"]


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before this script, for tests. A copy not holding the new sentence is
    refused."""
    book = openpyxl.load_workbook(path)
    sheet = book[ENEMY_MODIFIERS]
    column = _column(sheet)
    row = _relentless_row(sheet, column)
    if sheet.cell(row, column).value != NEW:
        raise RulingError(f"{ENEMY_MODIFIERS}/{GENERIC_COLUMN} row {row} does not hold the new sentence; cannot "
                          "take it out")
    sheet.cell(row, column).value = OLD
    book.save(path)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 if anything would be written")
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    args = parser.parse_args(argv)
    try:
        report = apply(args.workbook, check_only=args.check)
    except RulingError as error:
        print(error)
        return 2
    print("\n".join(report))
    return 1 if report[-1].endswith("(--check)") else 0


if __name__ == "__main__":
    sys.exit(main())
