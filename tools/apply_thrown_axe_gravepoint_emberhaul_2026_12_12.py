"""Write three skill enchantments that change how a skill is delivered into the design workbook, so an item can roll them.

    python tools/apply_thrown_axe_gravepoint_emberhaul_2026_12_12.py
    python tools/apply_thrown_axe_gravepoint_emberhaul_2026_12_12.py --check

Proposed by the building session and accepted by the coordinating session on 2026-12-12, with its rulings (the
2026-12-12 entry of `docs/DECISIONS.md`, "Thrown Axe returns to the hand, Gravepoint is thrown and lodges, Emberhaul
hauls to a point"):

| Pool ID | Skill | The rows | Where each figure comes from |
|---|---|---|---|
| WAR-AXE-S-1 | Thrown Axe | `shape_returns` 1, `projectile_return_damage_percent` 50 | The pool sentence: "returns to your hand after its last ricochet, hitting every enemy on the way back for 50% damage" |
| DTH-DAG-H-6 | Gravepoint | `strike_thrown_metres` 10, `strike_thrown_lodges_seconds` 4, and a tag row | The pool sentence: "up to 10 meters away", "returns 4 seconds later" |
| DEM-AXE-M-3 | Emberhaul | `movement_goes_to_aim_without_target` 1 | The pool sentence: "can be thrown at a wall or the ground within 12 meters when no enemy is in line"; the 12 meters is Emberhaul's own `Range=12` |

GRAVEPOINT'S TAG ROW IS SHIELD BASH'S: it removes `Type.Melee` and `Type.Strike` and adds `Type.Projectile` and
`Type.Ranged`, as `apply_shield_bash_throw_2026_12_09.py` does for the other strike a row throws. A judgement of the
building session, put to the coordinating session with the rows: a thrown dagger is a ranged projectile as a thrown
shield is. The tag row matches Gravepoint's ROW tags, which keep `Type.Strike` and `Type.Melee`, so it does not stop
the other two rows reaching it. The two columns it writes, `Adds Tags` and `Removes Tags`, have stood since 2026-12-10.

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 3, 1 and 3.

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
THROWN_AXE = "Item.Weapon.Axe, Element.War, Slot.Special"
GRAVEPOINT = "Item.Weapon.Dagger, Element.Death, Slot.Heavy"
EMBERHAUL = "Item.Weapon.Axe, Element.Demonic, Slot.Movement"

#: Gravepoint's tag row, Shield Bash's (`apply_shield_bash_throw_2026_12_09.py`).
THROWN_STRIKE_TAGS = (("Adds Tags", "Type.Projectile, Type.Ranged"), ("Removes Tags", "Type.Melee, Type.Strike"))

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-AXE-S-1",
        "Your Thrown Axe returns to your hand after its last ricochet, hitting every enemy on the way back for 50% "
        "damage", 3,
        THROWN_AXE,
        (_flat("shape_returns", 1), _flat("projectile_return_damage_percent", 50))),
    SkillEnchantment(
        "DTH-DAG-H-6",
        "Gravepoint can be thrown at an enemy up to 10 meters away, still dealing 40% more if it faces away; the "
        "dagger stays in the wound and Gravepoint cannot be used again until it returns 4 seconds later", 1,
        GRAVEPOINT,
        (_flat("strike_thrown_metres", 10), _flat("strike_thrown_lodges_seconds", 4), THROWN_STRIKE_TAGS)),
    SkillEnchantment(
        "DEM-AXE-M-3",
        "Emberhaul can be thrown at a wall or the ground within 12 meters when no enemy is in line, hauling you to "
        "that point; the line of fire still burns behind you", 3,
        EMBERHAUL,
        (_flat("movement_goes_to_aim_without_target", 1),)),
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
