"""Write Earthquake's star of 2026-12-10 into the design workbook: the row that opens fissures in a star.

    python tools/apply_earthquake_star_2026_12_10.py
    python tools/apply_earthquake_star_2026_12_10.py --check

WAR-HAM-H-1, from the design pool in `docs/Skill_Enchantments.md`: "Your Earthquake opens 3 fissures that run 8 meters
outward in a star". Its plan and judgements K1 to K7 are the 2026-12-10 entry of `docs/DECISIONS.md` that begins
"Earthquake opens fissures that run outward in a star".

ONE BENEFIT ON THE ENCHANTMENTS SHEET AND TWO FLAT EFFECT ROWS: `ground_star_fissures` 3 and
`ground_star_length_metres` 8, scoped to "Item.Weapon.Warhammer, Element.War, Slot.Heavy", which names Earthquake. Read
by `UCataclysmSkillTemplate::LeaveGroundStarAt` with the skill's tags, so Colossus's Earthquake, cast from the same row,
is reached too (K6).

A WEIGHT OF 1, the pool's "Wt" column for this row.

IDEMPOTENT AND REFUSING, as the Ballista fan's script is, whose planners this script uses: a cell already holding the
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
    _Plan,
    take_out_rows,
)

EARTHQUAKE = "Item.Weapon.Warhammer, Element.War, Slot.Heavy"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-HAM-H-1", "Your Earthquake opens 3 fissures that run 8 meters outward in a star", 1, EARTHQUAKE,
        ((("Stat", "ground_star_fissures"), ("Value Kind", "flat"), ("Value Low", 3), ("Value High", 3)),
         (("Stat", "ground_star_length_metres"), ("Value Kind", "flat"), ("Value Low", 8), ("Value High", 8)))),
)


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, SKILL_ENCHANTMENTS)
    _effects(book, plan, SKILL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the one; return the report. The last line says whether anything was or would be written."""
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
    """Put a workbook back as it stood before this script, for tests: the one. A copy missing it is refused."""
    take_out_rows(path, [(each.key, len(each.effects)) for each in SKILL_ENCHANTMENTS], "it")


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
