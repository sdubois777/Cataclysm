"""Write Demonic's first delivery batch of code-built skill enchantments into the design workbook.

    python tools/apply_code_built_rows_batch6_2026_12_17.py
    python tools/apply_code_built_rows_batch6_2026_12_17.py --check

Each of these five was built in the game with no workbook row, in the branch `feat/demonic-delivery-enchantments`.
Each Status cell in `docs/Skill_Enchantments.md` said "CODE BUILT 2026-12-16 as `<stat>`; ...; its workbook row
waits". This script writes the rows, and the cells become BUILT in the same change.

The rows are the ones the 2026-12-16 entry "Demonic skill enchantments, the first delivery batch" of
`docs/DECISIONS.md` lists under "For the later branch, the rows to write": flat effects, no action and no condition,
scoped by the skill's three tags, at the pool's weight.

| Pool ID | Skill | The stat, flat | Value | What the value is |
|---|---|---|---|---|
| DEM-GAX-U-5 | Pyroclasm | `strike_turns_carry_you_metres` | 1.5 | "1.5 meters" a turn |
| DEM-GS-P-6 | Unbroken | `buff_leaps_metres` | 8 | "within 8 meters" |
| DEM-DAG-M-5 | Ashwalk | `movement_blink_flies_seconds`; `burn_chance` | 1; 100 | "a 1 second flight", "100% burn chance" |
| DEM-GAX-S-1 | Emberhurl | `projectile_carries_you` | 1 | A switch |
| DEM-FST-U-4 | Living Pyre | `aura_set_on_enemy_within_metres` | 8 | "within 8 meters" |

ASHWALK'S "100% BURN CHANCE" IS A ROW OF ITS OWN, `burn_chance` 100 scoped to Ashwalk's three tags. The flight makes
each enemy it crosses take a landed hit with Ashwalk's tags, and a landed hit rolls the burn chance its tags reach; the
skill's own cell lays no burn. It is the first enchantment row on `burn_chance`, an attribute the game already reads
for every landed hit (`CataclysmAilments.cpp`), so it is not a code-built stat.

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
PYROCLASM = "Item.Weapon.Greataxe, Element.Demonic, Slot.Ultimate"
UNBROKEN = "Item.Weapon.Greatsword, Element.Demonic, Slot.Support"
ASHWALK = "Item.Weapon.Dagger, Element.Demonic, Slot.Movement"
EMBERHURL = "Item.Weapon.Greataxe, Element.Demonic, Slot.Special"
LIVING_PYRE = "Item.Weapon.Fist, Element.Demonic, Slot.Ultimate"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "DEM-GAX-U-5",
        "Each turn of Pyroclasm carries you 1.5 meters toward the nearest enemy, so the spin travels through the pack",
        3, PYROCLASM, (_flat("strike_turns_carry_you_metres", 1.5),)),
    SkillEnchantment(
        "DEM-GS-P-6",
        "Unbroken leaps you to a point within 8 meters and plants you there", 3,
        UNBROKEN, (_flat("buff_leaps_metres", 8),)),
    SkillEnchantment(
        "DEM-DAG-M-5",
        "Ashwalk becomes a 1 second flight as ash: you are untargetable, pass through enemies and roll 100% burn chance "
        "on each one you cross", 3,
        ASHWALK, (_flat("movement_blink_flies_seconds", 1), _flat("burn_chance", 100))),
    SkillEnchantment(
        "DEM-GAX-S-1",
        "Emberhurl carries you with the greataxe: you travel its 12 meters with it through the line and land where it "
        "turns, and it does not come back", 2,
        EMBERHURL, (_flat("projectile_carries_you", 1),)),
    SkillEnchantment(
        "DEM-FST-U-4",
        "Living Pyre can be set on an enemy within 8 meters instead of you: it burns everything within 4 meters of that "
        "enemy for 6 seconds and each hit it takes adds 8%, but you gain none of its immunities or healing", 2,
        LIVING_PYRE, (_flat("aura_set_on_enemy_within_metres", 8),)),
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
