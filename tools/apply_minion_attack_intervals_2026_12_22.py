"""Write the player's minions' and machines' stated seconds between attacks, of 2026-12-22, into the design workbook.

    python tools/apply_minion_attack_intervals_2026_12_22.py
    python tools/apply_minion_attack_intervals_2026_12_22.py --check

WHY. Until 2026-12-22 a creature attacked at the first thought of its brain after the attack was due, a thought comes every
quarter second, and the next interval was counted from that thought. So a Mote stated at 0.8 s attacked once a second. Since
that day the average is the stated figure (`ACataclysmEnemyController::LateByAThought`), which would have made the player's
minions 4% to 25% stronger. The project owner answered on 2026-12-22: "As strong as today". So the stated figures become what
the minions did: 0.8 becomes 1.0, 1.0 becomes 1.1, 1.5 becomes 1.6, 2.0 becomes 2.1, and the spike trap's 3.0 becomes 3.1.
Calculated and not measured, and within about 2%.

ONLY THE KINDS WHOSE ATTACKS THE BRAIN TIMES AND THAT DEAL DAMAGE BY THEM. Kept at 1: `SkillGadget` and `SkillTrap`, which
cast the player's skill on a clock of their own; `FoulWakeDecoy`, which attacks nothing; and `Effigy`, which deals nothing by
itself, and whose one enchantment (DTH-XB-S-2) says it looses a bolt "every second".

TWO SENTENCES SAY IT TOO, Bolt Turret's and Ballista's on the Weapon Skills sheet.

IDEMPOTENT AND REFUSING, as the earlier scripts are, whose planner this script uses: a cell holding the new value is left
alone, one holding the old value is written, and one holding anything else is refused and nothing is saved. AFTER SAVING, IT
READS THE WORKBOOK BACK and plans again. `--check` writes nothing and exits 1 when anything would be written.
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
WEAPON_SKILLS = "Weapon Skills"
INTERVAL_COLUMN = "Attack Interval Seconds"
DESCRIPTION_COLUMN = "Skill Description"

#: Each kind, the seconds it stated, and the seconds it states now.
INTERVALS: tuple[tuple[str, float, float], ...] = (
    ("Imp", 1.0, 1.1),
    ("Mote", 0.8, 1.0),
    ("BoltTurret", 1.5, 1.6),
    ("Ballista", 2.0, 2.1),
    ("SpikeTrap", 3.0, 3.1),
    ("TyrantsMinion", 1.0, 1.1),
    ("Warhound", 1.0, 1.1),
    ("Shade", 0.8, 1.0),
    ("Husk", 1.5, 1.6),
    ("BarrowGuard", 1.0, 1.1),
    ("BoneReaper", 2.0, 2.1),
    ("SkeletalMage", 1.5, 1.6),
    ("Wisp", 0.8, 1.0),
)

#: The kinds that keep the 1 second they state. The docstring says why each does.
KEPT = ("SkillGadget", "SkillTrap", "Effigy", "FoulWakeDecoy")

#: Each skill, the words of its sentence, and the words they become.
SENTENCES: tuple[tuple[str, str, str], ...] = (
    ("Bolt Turret", "every 1.5 seconds", "every 1.6 seconds"),
    ("Ballista", "every 2 seconds", "every 2.1 seconds"),
)


def _the_row(sheet, column: int, name: str) -> int:
    found = _rows_where(sheet, column, name)
    if len(found) != 1:
        raise RulingError(f"{sheet.title}: {len(found)} rows are named {name}. Nothing was written")
    return found[0]


def _changes(book) -> list[tuple[object, int, int, object, object, str]]:
    """Every cell: its sheet, row and column, its value before this script and after it, and its name for the report."""
    changes = []
    sheet = book[MINION_TYPES]
    headers = _headers(sheet)
    for name, was, becomes in INTERVALS:
        row, column = _the_row(sheet, headers["Minion Type"], name), headers[INTERVAL_COLUMN]
        if sheet.cell(row, column).value not in (was, becomes):
            raise RulingError(f"{MINION_TYPES}/{name} holds {sheet.cell(row, column).value!r}, neither {was} nor "
                              f"{becomes}. Nothing was written")
        changes.append((sheet, row, column, was, becomes, f"{MINION_TYPES}/{name} {INTERVAL_COLUMN}"))
    sheet = book[WEAPON_SKILLS]
    headers = _headers(sheet)
    for name, was, becomes in SENTENCES:
        row, column = _the_row(sheet, headers["Skill Name"], name), headers[DESCRIPTION_COLUMN]
        text = str(sheet.cell(row, column).value)
        if text.count(was) + text.count(becomes) != 1:
            raise RulingError(f"{WEAPON_SKILLS}/{name} says neither {was!r} nor {becomes!r} once. Nothing was written")
        changes.append((sheet, row, column, text.replace(becomes, was), text.replace(was, becomes),
                        f"{WEAPON_SKILLS}/{name} {DESCRIPTION_COLUMN}"))
    return changes


def _plan(book) -> _Plan:
    plan = _Plan()
    for sheet, row, column, _was, becomes, name in _changes(book):
        if sheet.cell(row, column).value != becomes:
            plan.writes.append((sheet, row, column, becomes))
            plan.report.append(f"{name}: {becomes}")
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the cells; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    plan = _plan(book)
    if plan.writes and not check_only:
        for sheet, row, column, value in plan.writes:
            sheet.cell(row, column).value = value
        book.save(path)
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
    """Put a workbook back as it stood before this script, for tests."""
    book = openpyxl.load_workbook(path)
    for sheet, row, column, was, _becomes, _name in _changes(book):
        sheet.cell(row, column).value = was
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
