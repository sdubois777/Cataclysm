"""Write the three skill enchantments whose stats the game already reads into the design workbook, so an item can roll them.

    python tools/apply_code_built_rows_2026_12_11.py
    python tools/apply_code_built_rows_2026_12_11.py --check

Each of these was built in the game with no workbook row, and its Status cell in `docs/Skill_Enchantments.md` said
"CODE BUILT ...; its workbook row waits" (the coordinating session's ruling of 2026-12-11). This script writes the rows,
and the cells become BUILT in the same change.

| Pool ID | Skill | The stats, flat | Where each figure comes from |
|---|---|---|---|
| DEM-AXE-S-1 | Harrower | `buried_weapon_split_hosts` 2, `buried_weapon_split_less_percent` 40 | The pool sentence: "the 2 nearest enemies, each split dealing 40% less damage"; the 2026-12-10 entry "A buried weapon splits into the 2 nearest enemies when its host dies" |
| DTH-WND-H-1 | Hungering Soul | `buried_weapon_split_hosts` 2, `buried_weapon_most_at_once` 4 | The pool sentence: "the 2 nearest enemies, up to 4 souls at once"; the same entry |
| DEM-WND-H-6 | Malefice | `projectile_seeks_cursed_metres` 20 | The pool sentence: "within 20 meters"; the 2026-12-09 entry "Malefice's skill enchantment makes its bolt seek" |

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 1, 1 and 3.

THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`: weapon, element and slot. Malefice is the
Demonic Wand's Heavy skill.

IDEMPOTENT AND REFUSING, as Rending Strike's script is, whose planners this script uses: a cell already holding the new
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

#: Written out here rather than imported, so that each row's scope is this script's own.
HARROWER = "Item.Weapon.Axe, Element.Demonic, Slot.Special"
HUNGERING_SOUL = "Item.Weapon.Wand, Element.Death, Slot.Heavy"
MALEFICE = "Item.Weapon.Wand, Element.Demonic, Slot.Heavy"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "DEM-AXE-S-1",
        "When the enemy holding your Harrower dies, the axe splits and buries itself in the 2 nearest enemies, each "
        "split dealing 40% less damage", 1,
        HARROWER,
        (_flat("buried_weapon_split_hosts", 2), _flat("buried_weapon_split_less_percent", 40))),
    SkillEnchantment(
        "DTH-WND-H-1",
        "When its host dies, your Hungering Soul splits and flies into the 2 nearest enemies, up to 4 souls at once", 1,
        HUNGERING_SOUL,
        (_flat("buried_weapon_split_hosts", 2), _flat("buried_weapon_most_at_once", 4))),
    SkillEnchantment(
        "DEM-WND-H-6",
        "Malefice seeks: it turns toward the nearest cursed enemy ahead of it within 20 meters that it can still reach",
        3,
        MALEFICE,
        (_flat("projectile_seeks_cursed_metres", 20),)),
)


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, SKILL_ENCHANTMENTS)
    _effects(book, plan, SKILL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the three; return the report. The last line says whether anything was or would be written."""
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
    """Put a workbook back as it stood before this script, for tests: the three. A copy missing them is refused."""
    take_out_rows(path, [(each.key, len(each.effects)) for each in SKILL_ENCHANTMENTS], "them")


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
