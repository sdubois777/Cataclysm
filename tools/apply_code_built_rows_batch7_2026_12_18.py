"""Write four of Demonic's second delivery batch of code-built skill enchantments into the design workbook.

    python tools/apply_code_built_rows_batch7_2026_12_18.py
    python tools/apply_code_built_rows_batch7_2026_12_18.py --check

Each of these four was built in the game with no workbook row, in the branch `feat/demonic-delivery-batch-2`. Each
Status cell in `docs/Skill_Enchantments.md` said "CODE BUILT 2026-12-18 as `<stat>` ...; its workbook row waits".
This script writes the rows, and the cells become BUILT in the same change.

THE BATCH'S FIFTH ROW IS NOT HERE. Molten Cleave's forward line (DEM-GAX-H-1, `ground_forward_line_metres` 8) is laid
`GroundRadius` wide either side, and Molten Cleave's own row states 4 m until its own change writes 1.5 m; 4 m either
side of an 8 m line leaves it no length, so the row would lay a round patch and not the line its sentence names. The
coordinating session ruled on 2026-12-18, verbatim: "No row ships that does something other than its sentence.
DEM-GAX-H-1's row moves to fix/molten-cleave-line-across-arc, together with the width it needs"

The rows are the first four of the five the 2026-12-18 entry "Demonic skill enchantments, the second delivery batch"
of `docs/DECISIONS.md` lists under "The rows, as the workbook turn is to write them": flat effects, no action and no
condition, scoped by the skill's three tags, at the pool's weight.

| Pool ID | Skill | The stat, flat | Value | What the value is |
|---|---|---|---|---|
| DEM-GS-S-2 | Buried Fire | `planted_weapon_recall_strikes_the_line` | 1 | A switch |
| DEM-WHP-M-1 | Reel | `movement_hauls_the_enemy_in` | 1 | A switch |
| DEM-STF-H-6 | Compel | `projectile_cast_through_commanded` | 1 | A switch |
| DEM-SPR-U-5 | Thicket | `terrain_thicket_line_metres` | 30 | "a 30 meter long" line |

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN. THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`:
weapon, element and slot; each reaches exactly one skill row.

IDEMPOTENT AND REFUSING, as the earlier scripts are, whose planners this script uses: a cell already holding the new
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
BURIED_FIRE = "Item.Weapon.Greatsword, Element.Demonic, Slot.Special"
REEL = "Item.Weapon.Whip, Element.Demonic, Slot.Movement"
COMPEL = "Item.Weapon.Staff, Element.Demonic, Slot.Heavy"
THICKET = "Item.Weapon.Spear, Element.Demonic, Slot.Ultimate"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "DEM-GS-S-2",
        "Pulling Buried Fire free throws the greatsword back to your hand through every enemy between, at the "
        "eruption's damage", 2,
        BURIED_FIRE, (_flat("planted_weapon_recall_strikes_the_line", 1),)),
    SkillEnchantment(
        "DEM-WHP-M-1",
        "Reel can be thrown at an enemy: you stay put and haul it to you, dragging everything between", 2,
        REEL, (_flat("movement_hauls_the_enemy_in", 1),)),
    SkillEnchantment(
        "DEM-STF-H-6",
        "Compel can be cast through a creature you command: the lance starts from the one nearest your aim and "
        "reaches 14 meters from where it stands", 3,
        COMPEL, (_flat("projectile_cast_through_commanded", 1),)),
    SkillEnchantment(
        "DEM-SPR-U-5",
        "Thicket rises as a 30 meter long, 4 meter wide wall of spears in the direction you face", 3,
        THICKET, (_flat("terrain_thicket_line_metres", 30),)),
)

#: Every row this script writes, in the order it writes them.
ALL_ENCHANTMENTS = SKILL_ENCHANTMENTS


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, ALL_ENCHANTMENTS)
    _effects(book, plan, ALL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the rows; return the report. The last line says whether anything was or would be written."""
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
    """Put a workbook back as it stood before this script, for tests. A copy missing the rows is refused."""
    take_out_rows(path, [(each.key, len(each.effects)) for each in ALL_ENCHANTMENTS], "them")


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
