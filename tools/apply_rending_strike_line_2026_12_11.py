"""Write Rending Strike's line thrust of 2026-12-11 into the design workbook: the row that turns its swing into a lance.

    python tools/apply_rending_strike_line_2026_12_11.py
    python tools/apply_rending_strike_line_2026_12_11.py --check

WAR-SW-H-1, from the design pool in `docs/Skill_Enchantments.md`: "Your Rending Strike is a 6 meter thrust through
every enemy in its line". The stat it uses, `strike_line_metres`, and the judgements are the 2026-12-11 entry of
`docs/DECISIONS.md` that begins "Rending Strike can be a 6 meter thrust through every enemy in its line". War's batch
1 (2026-12-09) left this row out, because the data-only row it had, `melee_reach_centimetres`, lengthened the cone and
made no line; the stat was built for it in the same pull request as this script.

ONE BENEFIT ON THE ENCHANTMENTS SHEET AND ONE EFFECT ROW: `strike_line_metres`, flat 6, scoped to "Item.Weapon.Sword,
Element.War, Slot.Heavy", which names Rending Strike alone.

A WEIGHT OF 3, the pool's "Wt" column for this row.

IDEMPOTENT AND REFUSING, as Flaying Lash's script is, whose planners this script uses: a cell already holding the new
value is left alone, an empty one is written, and one holding anything else is refused and nothing is saved. AFTER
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
from apply_skill_enchantments_2026_12_04 import (  # noqa: E402
    RulingError,
    _Plan,
    take_out_rows,
)
from apply_war_skill_enchantments_batch1_2026_12_09 import _flat  # noqa: E402

#: Written out here rather than imported, so that this row's scope is this script's own.
RENDING_STRIKE = "Item.Weapon.Sword, Element.War, Slot.Heavy"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-SW-H-1", "Your Rending Strike is a 6 meter thrust through every enemy in its line", 3,
        RENDING_STRIKE,
        (_flat("strike_line_metres", 6),)),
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
