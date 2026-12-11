"""Write Ballista's fan of 2026-12-10 into the design workbook: the bolt speed of a ballista, and the fan's row.

    python tools/apply_ballista_fan_2026_12_10.py
    python tools/apply_ballista_fan_2026_12_10.py --check

WAR-SPR-S-1, from the design pool in `docs/Skill_Enchantments.md`: "Your Ballista fires 2-4 additional bolts in a fan,
each dealing 40% less damage". Its plan and rulings are the 2026-12-10 entry of `docs/DECISIONS.md` that begins "A
ballista fires its ordinary shot as a bolt".

TWO CHANGES, both needed for the row to do anything:
- THE MINION TYPES SHEET GAINS A "Bolt Speed Cm Per Second" COLUMN, with 4000 on the Ballista row and every other row
  empty, which the generator reads as nought: a machine with no bolt speed strikes at once, as before. Until this the
  column was optional in `tools/generate_datatables.py` (`OPTIONAL_COLUMNS`), so the code could land first.
- ONE BENEFIT ON THE ENCHANTMENTS SHEET AND TWO FLAT EFFECT ROWS: `machine_extra_bolts` 2 to 4 and
  `machine_extra_bolt_less_percent` 40, scoped to "Item.Weapon.Spear, Element.War, Slot.Special", which names Ballista
  alone. Iron Fortress (`Slot.Ultimate`) places ballistas too and is kept out, as the plan's J6 accepted.

A WEIGHT OF 1, the pool's "Wt" column for this row.

IDEMPOTENT AND REFUSING, as the thrown mine's script is, whose planners this script uses: a cell already holding the
new value is left alone, an empty one is written, and one holding anything else is refused and nothing is saved. AFTER
SAVING, IT READS THE WORKBOOK BACK and plans again, and refuses unless that plan writes nothing. `--check` writes
nothing and exits 1 when anything would be written. It changes no existing row and no existing cell.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

sys.path.insert(0, str(REPO_ROOT / "tools"))

from apply_death_skill_enchantments_slice1_2026_12_05 import (  # noqa: E402
    SkillEnchantment,
    _effects,
    _enchantments,
)
from apply_skill_enchantments_2026_12_04 import (  # noqa: E402, F401 (POSITIVES: its test reads them through this module)
    POSITIVES,
    WEIGHT,
    RulingError,
    _headers,
    _Plan,
    _rows_where,
    take_out_rows,
)

BALLISTA = "Item.Weapon.Spear, Element.War, Slot.Special"

MINION_TYPES = "Minion Types"
#: The generator's `MINION_BOLT_SPEED_COLUMN`; `tools/tests/test_apply_ballista_fan.py` holds the two equal.
BOLT_SPEED_COLUMN = "Bolt Speed Cm Per Second"
#: The minion type name and its bolt speed, in centimetres a second: 0.375 s over the ballista's 15 m reach. A number
#: the owner delegated; a starting figure, to tune in play.
BOLT_SPEEDS = (("Ballista", 4000),)

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-SPR-S-1", "Your Ballista fires 2-4 additional bolts in a fan, each dealing 40% less damage", 1, BALLISTA,
        ((("Stat", "machine_extra_bolts"), ("Value Kind", "flat"), ("Value Low", 2), ("Value High", 4)),
         (("Stat", "machine_extra_bolt_less_percent"), ("Value Kind", "flat"), ("Value Low", 40),
          ("Value High", 40)))),
)


def _bolt_speeds(book, plan: _Plan) -> None:
    """The column's header, after the sheet's last header, and each speed on its type's row."""
    sheet = book[MINION_TYPES]
    headers = _headers(sheet)
    column = headers.get(BOLT_SPEED_COLUMN) or max(headers.values()) + 1
    plan.cell(sheet, 1, column, BOLT_SPEED_COLUMN, f"{MINION_TYPES} header, column {column}")
    for name, speed in BOLT_SPEEDS:
        found = _rows_where(sheet, headers["Minion Type"], name)
        if len(found) != 1:
            raise RulingError(f"{MINION_TYPES}: {len(found)} rows are named {name}. Nothing was written")
        plan.cell(sheet, found[0], column, speed, f"{MINION_TYPES}/{name} {BOLT_SPEED_COLUMN}")


def _plan(book) -> _Plan:
    plan = _Plan()
    _bolt_speeds(book, plan)
    _enchantments(book, plan, SKILL_ENCHANTMENTS)
    _effects(book, plan, SKILL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the column and the one; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    plan = _plan(book)
    if plan.writes and not check_only:
        for sheet, row, column, value in plan.writes:
            sheet.cell(row, column).value = value
        book.save(path)
        # READ BACK: a fresh load of the saved file must need nothing more.
        again = _plan(openpyxl.load_workbook(path))
        if again.writes:
            raise RulingError(f"read back after saving, {len(again.writes)} cell(s) still differ from what was "
                              "written")
    if not plan.writes:
        plan.report.append("everything is already written; nothing written")
    elif check_only:
        plan.report.append(f"{len(plan.writes)} cell(s) would be written; nothing written (--check)")
    else:
        plan.report.append(f"{len(plan.writes)} cell(s) written, and read back")
    return plan.report


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before this script, for tests: the one, and the column. A copy missing either is
    refused."""
    take_out_rows(path, [(each.key, len(each.effects)) for each in SKILL_ENCHANTMENTS], "it")
    book = openpyxl.load_workbook(path)
    sheet = book[MINION_TYPES]
    column = _headers(sheet).get(BOLT_SPEED_COLUMN)
    if column is None:
        raise RulingError(f"{MINION_TYPES} has no {BOLT_SPEED_COLUMN!r} column; cannot take it out")
    sheet.delete_cols(column)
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
