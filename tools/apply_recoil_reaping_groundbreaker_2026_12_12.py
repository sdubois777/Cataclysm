"""Write three skill enchantments that change how a skill is delivered into the design workbook, so an item can roll them.

    python tools/apply_recoil_reaping_groundbreaker_2026_12_12.py
    python tools/apply_recoil_reaping_groundbreaker_2026_12_12.py --check

Proposed by the building session and accepted by the coordinating session on 2026-12-12 (batch 3), with its rulings
(the 2026-12-12 entry of `docs/DECISIONS.md`, "Recoil Dash launches you forward, Reaping Arc strikes behind you,
Groundbreaker's fissures run as cracks"):

| Pool ID | Skill | The rows | Where the figures come from |
|---|---|---|---|
| WAR-2HXB-M-5 | Recoil Dash | `movement_forward_through_enemies` 1 | The pool sentence: "launches you forward through enemies instead of back, and its blast goes off where you land"; an on-or-off stat |
| DTH-SPR-H-7 | Reaping Arc | `strike_rear_metres` 2, `strike_rear_damage_percent` 50 | The pool sentence: "every enemy within 2 meters at your back for 50% of the sweep's damage" |
| DEM-HAM-P-3 | Groundbreaker | `terrain_crack_metres` 5 | The pool sentence: "run as 5 meter cracks in the direction of your blow" |

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 4, 4 and 3.

THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`: weapon, element and slot.

IDEMPOTENT AND REFUSING, as the code-built rows' script is, whose planners this script uses: a cell already holding the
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
from apply_skill_enchantments_2026_12_04 import (  # noqa: E402
    RulingError,
    _Plan,
    take_out_rows,
)
from apply_war_skill_enchantments_batch1_2026_12_09 import _flat  # noqa: E402

#: Written out here rather than imported, so that each row's scope is this script's own.
RECOIL_DASH = "Item.Weapon.2HCrossbow, Element.War, Slot.Movement"
REAPING_ARC = "Item.Weapon.Spear, Element.Death, Slot.Heavy"
GROUNDBREAKER = "Item.Weapon.Warhammer, Element.Demonic, Slot.Support"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-2HXB-M-5",
        "Your Recoil Dash launches you forward through enemies instead of back, and its blast goes off where you land",
        4,
        RECOIL_DASH,
        (_flat("movement_forward_through_enemies", 1),)),
    SkillEnchantment(
        "DTH-SPR-H-7",
        "Your Reaping Arc also drives the spear's butt behind you, striking every enemy within 2 meters at your back "
        "for 50% of the sweep's damage", 4,
        REAPING_ARC,
        (_flat("strike_rear_metres", 2), _flat("strike_rear_damage_percent", 50))),
    SkillEnchantment(
        "DEM-HAM-P-3",
        "Groundbreaker's fissures run as 5 meter cracks in the direction of your blow instead of 2 meter patches", 3,
        GROUNDBREAKER,
        (_flat("terrain_crack_metres", 5),)),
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
