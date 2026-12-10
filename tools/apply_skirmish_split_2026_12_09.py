"""Write Skirmish's split enchantment of 2026-12-09 into the design workbook.

    python tools/apply_skirmish_split_2026_12_09.py
    python tools/apply_skirmish_split_2026_12_09.py --check

WAR-SW-S-7, from the design pool in `docs/Skill_Enchantments.md`: "Your Skirmish splits on its first hit into 2-3
swords that fly on in a 40 degree spread". Approved by the coordinating session with its stat, `projectile_split_count`:
how many projectiles a shot splits into where it first stops on an enemy, ROUNDED, never below nought, with no base
(`UCataclysmProjectileSkill::SplitsWithRows`). With no row a shot does not split, its own behaviour.

ONE EFFECT ROW, a flat 2-3. The stat has no base, so the row's figure is the whole count. It rolls in whole steps,
because a range rolls at the precision it is written in (`UCataclysmItemValues::EnchantmentValue`).

SCOPED TO "Item.Weapon.Sword, Element.War, Slot.Special", which names Skirmish alone: it is the only War sword special.
The War sword's other slots are the control that the scope keeps out.

A WEIGHT OF 2, the pool's "Wt" column for this row.

IDEMPOTENT AND REFUSING, as None Spared's script is, whose planners this script uses: a cell already holding the new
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
from apply_skill_enchantments_2026_12_04 import (  # noqa: E402, F401 (POSITIVES: its test reads them through this module)
    POSITIVES,
    WEIGHT,
    RulingError,
    _Plan,
    take_out_rows,
)

SKIRMISH = "Item.Weapon.Sword, Element.War, Slot.Special"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-SW-S-7", "Your Skirmish splits on its first hit into 2-3 swords that fly on in a 40 degree spread", 2,
        SKIRMISH,
        ((("Stat", "projectile_split_count"), ("Value Kind", "flat"), ("Value Low", 2), ("Value High", 3)),)),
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
