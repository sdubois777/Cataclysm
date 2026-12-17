"""Write the Skeletal Mage's bolt speed of 2026-12-16 into the design workbook.

    python tools/apply_skeletal_mage_bolts_2026_12_16.py
    python tools/apply_skeletal_mage_bolts_2026_12_16.py --check

BONE CHOIR'S SENTENCE says the mages "keep their distance, and the burst and every bolt they throw Cripple what they hit,
20% slower for 2 seconds". Until this the mage's attack was a blow that landed at once. The coordinating session ruled
on 2026-12-16 that the mage throws travelling bolts, at 1400 cm/s: A JUDGEMENT, matched to this game's other casters'
bolts, the Psyker's psychic bolt and the Corrupted Sentinel's siege bolt. The design states no speed. At the mage's
9 metre reach a bolt takes 0.64 s, under half its 1.5 s between attacks.

ONE CHANGE: THE MINION TYPES SHEET'S "Bolt Speed Cm Per Second" CELL ON THE SkeletalMage ROW, empty until now (read as
nought, a blow at once), becomes 1400. `ACataclysmMinion::Spawn` copies it, and the attack the mage's brain chooses
becomes a bolt (`ACataclysmMinion::AttackChosenByItsBrain`), as the Ballista's has been since 2026-12-10 and the Bolt
Turret's since 2026-12-14. The generator refused a bolt speed on any family but a machine until the same change.

IDEMPOTENT AND REFUSING, as the earlier scripts are, whose planner this script uses: a cell already holding 1400 is left
alone, an empty one is written, and one holding anything else is refused and nothing is saved. AFTER SAVING, IT READS
THE WORKBOOK BACK and plans again, and refuses unless that plan writes nothing. `--check` writes nothing and exits 1 when
anything would be written. It changes no row and no other cell.

NOT IN `tools/tests/enchantment_scripts_in_order.py`: that list holds the scripts that append enchantment rows, and this
one appends none. No listed script's `take_out` reads this cell; Ballista's fan's removes the whole column.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

sys.path.insert(0, str(REPO_ROOT / "tools"))

from apply_skill_enchantments_2026_12_04 import (  # noqa: E402
    RulingError,
    _headers,
    _Plan,
    _rows_where,
)

MINION_TYPES = "Minion Types"
#: The generator's `MINION_BOLT_SPEED_COLUMN`; `tools/tests/test_apply_skeletal_mage_bolts.py` holds the two equal.
BOLT_SPEED_COLUMN = "Bolt Speed Cm Per Second"
#: The minion type's name and its bolt speed, in centimetres a second. Ruled by the coordinating session 2026-12-16.
BOLT_SPEEDS = (("SkeletalMage", 1400),)


def _plan(book) -> _Plan:
    """Each speed on its type's row, in the column Ballista's fan added."""
    plan = _Plan()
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
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the speed; return the report. The last line says whether anything was or would be written."""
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
    """Put a workbook back as it stood before this script, for tests: each speed cell emptied. A copy whose cell does
    not hold the speed is refused."""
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
