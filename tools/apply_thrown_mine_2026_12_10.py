"""Write Proximity Mine's thrown-mine enchantment of 2026-12-09 into the design workbook.

    python tools/apply_thrown_mine_2026_12_10.py
    python tools/apply_thrown_mine_2026_12_10.py --check

WAR-DAG-S-3, from the design pool in `docs/Skill_Enchantments.md`: "Your Proximity Mine can be thrown up to 10 metres
instead of planted at your feet". Issue #3115. The code is pull request 3253: `trap_thrown_metres`, a flat stat with no
base and no gameplay attribute, asked with the skill's tags (`UCataclysmSkillTemplate::TrapThrownCm`). Above nought, a
use of a row that places a trap throws it toward the aim, clamped to that many metres and onto the floor; at nought it
is planted at the feet, as before.

ONE EFFECT ROW, a flat 10. The stat has no base, so the row's figure is the whole reach. The pool states one figure, so
Value Low and Value High are both 10.

SCOPED TO "Item.Weapon.Dagger, Element.War, Slot.Special", which names Proximity Mine alone: it is the only War dagger
special. Gut Wire (Heavy) also states `PlacesTrap=1`, and Vanishing Trap and Death by a Thousand Cuts leave traps by
other parameters; the scope keeps all three out.

A WEIGHT OF 4, the pool's "Wt" column for this row.

IDEMPOTENT AND REFUSING, as Skirmish's split script is, whose planners this script uses: a cell already holding the new
value is left alone, an empty one is written, and one holding anything else is refused and nothing is saved. AFTER
SAVING, IT READS THE WORKBOOK BACK and plans again, and refuses unless that plan writes nothing. `--check` writes
nothing and exits 1 when anything would be written. It changes no existing row.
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
    KIND,
    POSITIVE_SET,
    POSITIVES,
    ROLLS_DOWN,
    TAGS,
    WEIGHT,
    RulingError,
    _headers,
    _Plan,
    _rows_where,
)

PROXIMITY_MINE = "Item.Weapon.Dagger, Element.War, Slot.Special"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-DAG-S-3", "Your Proximity Mine can be thrown up to 10 metres instead of planted at your feet", 4,
        PROXIMITY_MINE,
        ((("Stat", "trap_thrown_metres"), ("Value Kind", "flat"), ("Value Low", 10), ("Value High", 10)),)),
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
    """Put a workbook back as it stood before the one, for tests. A copy missing it is refused."""
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantments"]
    for each in SKILL_ENCHANTMENTS:
        found = _rows_where(sheet, POSITIVES, each.sentence)
        if len(found) != 1:
            raise RulingError(f"Enchantments: {len(found)} rows hold {each.sentence!r}; cannot take it out")
        for column in (POSITIVES, KIND, WEIGHT, TAGS, ROLLS_DOWN, POSITIVE_SET):
            sheet.cell(found[0], column).value = None
    effects = book["Enchantment Effects"]
    key = _headers(effects)["Enchantment"]
    gone = []
    for each in SKILL_ENCHANTMENTS:
        found = _rows_where(effects, key, each.key)
        if len(found) != len(each.effects):
            raise RulingError(f"Enchantment Effects: {len(found)} rows hold {each.key}; cannot take it out")
        gone.extend(found)
    for row in sorted(gone, reverse=True):
        effects.delete_rows(row)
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
