"""Write the Bolt Turret's travelling bolts and fan of 2026-12-14 into the design workbook.

    python tools/apply_bolt_turret_fan_2026_12_14.py
    python tools/apply_bolt_turret_fan_2026_12_14.py --check

THE OWNER'S RULING, 2026-12-14, quoted by the coordinating session: "Yes, they should be travelling bolts. As should any
other skill that uses a projectile like that." The Bolt Turret's text says it "fires at the nearest enemy within 10
meters every 1.5 seconds", and until this its shot was a blow that landed at once. The coordinating session ruled its
speed, 3000, the speed of the War crossbow's Armor Piercing Bolt, and this branch's scope, the same day.

TWO CHANGES:
- THE MINION TYPES SHEET'S "Bolt Speed Cm Per Second" CELL ON THE BoltTurret ROW, empty until now (read as nought, a blow
  at once), becomes 3000: a third of a second over the turret's 10 metre reach. `ACataclysmMinion::Spawn` copies it, and
  the attack the turret's brain chooses becomes a shot of bolts, as the Ballista's has been since 2026-12-10.
- WAR-XB-S-1, from the design pool in `docs/Skill_Enchantments.md`: "Your Bolt Turret fires 3 bolts in a fan each
  volley, each bolt dealing 40% less damage". One benefit and two flat effect rows: `machine_extra_bolts` 2, a stat the
  game has read since Ballista's fan, and `machine_every_bolt_less_percent` 40, new in this change
  (`ACataclysmMinion::EveryBoltDamageFactor`), which lowers the main bolt too, as "each bolt" says. The older
  `machine_extra_bolt_less_percent` lowers only the extra bolts. Scoped to "Item.Weapon.Crossbow, Element.War,
  Slot.Special", which only the Bolt Turret skill carries.

A WEIGHT OF 2, the pool's "Wt" column for this row.

IDEMPOTENT AND REFUSING, as the earlier scripts are, whose planners this script uses: a cell already holding the new
value is left alone, an empty one is written, and one holding anything else is refused and nothing is saved. AFTER
SAVING, IT READS THE WORKBOOK BACK and plans again, and refuses unless that plan writes nothing. `--check` writes
nothing and exits 1 when anything would be written. It changes no existing row and no other existing cell.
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
from apply_skill_enchantments_2026_12_04 import (  # noqa: E402
    RulingError,
    _headers,
    _Plan,
    _rows_where,
    take_out_rows,
)
from apply_war_skill_enchantments_batch1_2026_12_09 import _flat  # noqa: E402

#: Written out here rather than imported, so that the row's scope is this script's own.
BOLT_TURRET = "Item.Weapon.Crossbow, Element.War, Slot.Special"

MINION_TYPES = "Minion Types"
#: The generator's `MINION_BOLT_SPEED_COLUMN`; `tools/tests/test_apply_bolt_turret_fan.py` holds the two equal.
BOLT_SPEED_COLUMN = "Bolt Speed Cm Per Second"
#: The minion type's name and its bolt speed, in centimetres a second. Ruled by the coordinating session 2026-12-14.
BOLT_SPEEDS = (("BoltTurret", 3000),)

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-XB-S-1", "Your Bolt Turret fires 3 bolts in a fan each volley, each bolt dealing 40% less damage", 2,
        BOLT_TURRET, (_flat("machine_extra_bolts", 2), _flat("machine_every_bolt_less_percent", 40))),
)


def _bolt_speeds(book, plan: _Plan) -> None:
    """Each speed on its type's row, in the column Ballista's fan added."""
    sheet = book[MINION_TYPES]
    headers = _headers(sheet)
    column = headers.get(BOLT_SPEED_COLUMN)
    if column is None:
        raise RulingError(f"{MINION_TYPES} has no {BOLT_SPEED_COLUMN!r} column. Nothing was written")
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
    """Write the speed and the one; return the report. The last line says whether anything was or would be written."""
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
    """Put a workbook back as it stood before this script, for tests: the one, and each speed cell emptied. A copy
    missing either is refused."""
    take_out_rows(path, [(each.key, len(each.effects)) for each in SKILL_ENCHANTMENTS], "it")
    book = openpyxl.load_workbook(path)
    sheet = book[MINION_TYPES]
    headers = _headers(sheet)
    column = headers.get(BOLT_SPEED_COLUMN)
    for name, speed in BOLT_SPEEDS:
        found = _rows_where(sheet, headers["Minion Type"], name) if column else []
        if len(found) != 1 or sheet.cell(found[0], column).value != speed:
            raise RulingError(f"{MINION_TYPES}/{name} does not hold the speed {speed}; cannot take it out")
        sheet.cell(found[0], column).value = None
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
