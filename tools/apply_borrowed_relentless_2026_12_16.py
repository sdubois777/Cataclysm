"""Make Wearer of the Dead's borrowed Relentless a flag in the design workbook, so its rate is the creature's own.

    python tools/apply_borrowed_relentless_2026_12_16.py
    python tools/apply_borrowed_relentless_2026_12_16.py --check

RULED BY THE COORDINATING SESSION ON 2026-12-16, under the owner's consistency rule ("Players shouldn't have to test
and figure out every little thing"): a borrowed modifier does for the player what it did for the creature. Relentless
regenerates a share of its wearer's maximum health a second, `UCataclysmEnemyModifiers::RelentlessHealthPerSecondShare`
(0.5% since the owner's choice of the same day). The Soul Collector's 200 vow, Wearer of the Dead ("Killing an Elite or
stronger creature gives you its modifiers for 20 seconds"), lent it as `health_regen` flat 2, and a player's
`health_regen` is a flat amount a second, so the player regenerated 2 health a second.

ONE ROW CHANGES, TWO CELLS: the Passive Effects sheet's row for node `SoulCollector_capstone_200` under
`wearing_enemy_modifier` at 5 (place 5 is Relentless, `WORN_ENEMY_MODIFIERS` in `tools/generate_datatables.py`). Its
Stat becomes `relentless_regeneration_held` and its Value Per Point 1: a flag, so the data holds no rate and the
engine reads the creature's constant (`UCataclysmRegeneration::WornRelentlessRatePerSecond`). Value Kind stays
`flat`; the condition, its place and the option are untouched, so the row is still the vow's fifth worn row.

IDEMPOTENT AND REFUSING, as the earlier dated scripts are: the new row is left alone, the old one is replaced, and
anything else is refused and nothing is saved. AFTER SAVING, IT READS THE WORKBOOK BACK and refuses unless the new row
is there. `--check` writes nothing and exits 1 when anything would be written. It changes no other cell.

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

PASSIVE_EFFECTS = "Passive Effects"
NODE = "SoulCollector_capstone_200"
CONDITION = "wearing_enemy_modifier"
#: Relentless's place in `WORN_ENEMY_MODIFIERS`, counted from 1.
PLACE = 5

#: The row's Stat and Value Per Point before the ruling of 2026-12-16, and after it.
OLD = ("health_regen", 2.0)
NEW = ("relentless_regeneration_held", 1.0)


def _columns(sheet) -> dict[str, int]:
    headers = _headers(sheet)
    wanted = ("Node", "Stat", "Value Kind", "Value Per Point", "Condition", "Condition Value")
    missing = [name for name in wanted if name not in headers]
    if missing:
        raise RulingError(f"{PASSIVE_EFFECTS} has no {missing} column(s). Nothing was written")
    return {name: headers[name] for name in wanted}


def _state(sheet, row: int, columns: dict[str, int]) -> tuple[str, float]:
    value = sheet.cell(row, columns["Value Per Point"]).value
    return str(sheet.cell(row, columns["Stat"]).value or ""), float(value) if value is not None else float("nan")


def _relentless_row(sheet, columns: dict[str, int]) -> int:
    """The one row of the vow at Relentless's place, holding the old row or the new one; refused otherwise."""
    found = [row for row in range(2, sheet.max_row + 1)
             if sheet.cell(row, columns["Node"]).value == NODE
             and sheet.cell(row, columns["Condition"]).value == CONDITION
             and sheet.cell(row, columns["Condition Value"]).value is not None
             and float(sheet.cell(row, columns["Condition Value"]).value) == PLACE]
    if len(found) != 1:
        raise RulingError(f"{PASSIVE_EFFECTS}: {len(found)} rows of {NODE} under {CONDITION} at {PLACE}. Nothing was "
                          "written")
    row = found[0]
    if sheet.cell(row, columns["Value Kind"]).value != "flat" or _state(sheet, row, columns) not in (OLD, NEW):
        raise RulingError(f"{PASSIVE_EFFECTS} row {row} is {_state(sheet, row, columns)!r} "
                          f"({sheet.cell(row, columns['Value Kind']).value!r}), neither the old row nor the new one. "
                          "Nothing was written")
    return row


def _write(sheet, row: int, columns: dict[str, int], state: tuple[str, float]) -> None:
    sheet.cell(row, columns["Stat"]).value = state[0]
    sheet.cell(row, columns["Value Per Point"]).value = int(state[1])


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the row; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    sheet = book[PASSIVE_EFFECTS]
    columns = _columns(sheet)
    row = _relentless_row(sheet, columns)
    where = f"{PASSIVE_EFFECTS} row {row} ({NODE}, {CONDITION} {PLACE})"
    if _state(sheet, row, columns) == NEW:
        return [f"{where}: already {NEW!r}; left alone", "everything is already written; nothing written"]
    if check_only:
        return [f"{where}: {OLD!r} -> {NEW!r}", "2 cell(s) would be written; nothing written (--check)"]
    _write(sheet, row, columns, NEW)
    book.save(path)
    # READ BACK: a fresh load of the saved file must hold the new row.
    again = openpyxl.load_workbook(path)[PASSIVE_EFFECTS]
    if _state(again, row, columns) != NEW:
        raise RulingError(f"read back after saving, {where} does not hold the new row")
    return [f"{where}: {OLD!r} -> {NEW!r}", "2 cell(s) written, and read back"]


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before this script, for tests. A copy not holding the new row is refused."""
    book = openpyxl.load_workbook(path)
    sheet = book[PASSIVE_EFFECTS]
    columns = _columns(sheet)
    row = _relentless_row(sheet, columns)
    if _state(sheet, row, columns) != NEW:
        raise RulingError(f"{PASSIVE_EFFECTS} row {row} does not hold the new row; cannot take it out")
    _write(sheet, row, columns, OLD)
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
