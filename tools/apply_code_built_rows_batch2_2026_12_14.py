"""Write the skill enchantments built in code on 2026-12-14 into the design workbook, so an item can roll them.

    python tools/apply_code_built_rows_batch2_2026_12_14.py
    python tools/apply_code_built_rows_batch2_2026_12_14.py --check

Each of these was built in the game with no workbook row, and its Status cell in `docs/Skill_Enchantments.md` said
"CODE BUILT 2026-12-14 as `<stat>`; its workbook row waits" (the coordinating session's ruling of 2026-12-11). This
script writes the rows, and the cells become BUILT in the same change.

DEATH'S BATCH 1, built in #3360. The rows are the ones the 2026-12-14 entry "Death skill enchantments batch 1" of
`docs/DECISIONS.md` lists under "For session A, the rows to write": one flat effect each, scoped by the skill's three
tags, at the value its Unreal tests give by hand (`CataclysmDeathDeliveryTests.cpp`).

| Pool ID | Skill | The stat, flat | Value | What the value is |
|---|---|---|---|---|
| DTH-WND-M-3 | Grave Return | `movement_return_leaves_a_mark` | 1 | A switch: the 8 seconds are the skill's own window |
| DTH-WND-M-6 | Grave Return | `movement_return_carries_metres` | 4 | The sentence's "within 4 meters" |
| DTH-SW-M-5 | Pale Stride | `movement_swaps_with_target` | 1 | A switch |
| DTH-WHP-H-2 | Soul Lash | `strike_pulls_you_to_farthest` | 1 | A switch |
| DTH-WND-U-2 | Requiem | `strike_rolls_out_as_a_ring` | 1 | A switch: the 20 metres and 1 second are the code's |

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 2, 2, 3, 2 and 2.

THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`: weapon, element and slot.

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
GRAVE_RETURN = "Item.Weapon.Wand, Element.Death, Slot.Movement"
PALE_STRIDE = "Item.Weapon.Sword, Element.Death, Slot.Movement"
SOUL_LASH = "Item.Weapon.Whip, Element.Death, Slot.Heavy"
REQUIEM = "Item.Weapon.Wand, Element.Death, Slot.Ultimate"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "DTH-WND-M-3", "Returning leaves a new shade where you were, so you may return again within 8 seconds", 2,
        GRAVE_RETURN, (_flat("movement_return_leaves_a_mark", 1),)),
    SkillEnchantment(
        "DTH-WND-M-6",
        "When you return to your Grave Return's shade, every enemy within 4 meters of where you left is dragged with "
        "you and dropped around the shade, inside its arrival burst", 2,
        GRAVE_RETURN, (_flat("movement_return_carries_metres", 4),)),
    SkillEnchantment(
        "DTH-SW-M-5", "Your Pale Stride swaps places with its target, cutting and Crippling it where you stood", 3,
        PALE_STRIDE, (_flat("movement_swaps_with_target", 1),)),
    SkillEnchantment(
        "DTH-WHP-H-2", "Your Soul Lash drags you to the farthest enemy it struck instead of dragging them to you", 2,
        SOUL_LASH, (_flat("strike_pulls_you_to_farthest", 1),)),
    SkillEnchantment(
        "DTH-WND-U-2",
        "Your Requiem rolls out as a ring that travels 20 meters over 1 second, striking each enemy once as it passes",
        2, REQUIEM, (_flat("strike_rolls_out_as_a_ring", 1),)),
)


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, SKILL_ENCHANTMENTS)
    _effects(book, plan, SKILL_ENCHANTMENTS)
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
