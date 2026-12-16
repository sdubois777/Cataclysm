"""Write Death's batch 4 of code-built skill enchantments, and "Your hits cannot be evaded", into the design workbook.

    python tools/apply_code_built_rows_batch5_2026_12_16.py
    python tools/apply_code_built_rows_batch5_2026_12_16.py --check

Each of these four was built in the game with no workbook row, in #3374. Each Status cell in
`docs/Skill_Enchantments.md` said "CODE BUILT 2026-12-14 as `<stat>`; its workbook row waits". This script writes the
rows, and the cells become BUILT in the same change.

The rows are the ones the 2026-12-14 entry "Death skill enchantments batch 4" of `docs/DECISIONS.md` lists under "For
session A, the rows to write": flat effects, no action and no condition, scoped by the skill's three tags, at the
pool's weight.

| Pool ID | Skill | The stat, flat | Value | What the value is |
|---|---|---|---|---|
| DTH-GS-H-2 | Gravebell | `strike_thrown_metres`; `strike_thrown_returns` | 10; 1 | "10 meters out", a switch |
| DTH-GAX-H-3 | Grim Swath | `strike_wave_metres`; `strike_wave_damage_percent` | 10; 50 | "up to 10 meters", "50%" |
| DTH-WND-H-4 | Hungering Soul | `projectile_soul_returns` | 1 | A switch |
| DTH-SW-H-3 | Mercy Stroke | `strike_dealt_by_minion_metres` | 10 | "within 10 meters" |

GRAVEBELL'S "100% NECROSIS CHANCE" HAS NO ROW. Gravebell's own skill cell states `Ailment=Necrosis`, which lays Necrosis
on every enemy a blow of the skill lands on, thrown or swung; the entry says so.

AND ONE GENERIC ROW, "Your hits cannot be evaded", ruled by the coordinating session 2026-12-16 on the owner's "Let's
do an enchantment for it that drops on weapons and gloves. Something like, your hits can't be evaded". Its tags are
`Item.Slot.Weapon, Item.Slot.Gloves`, which bind it to those two gear slots and say nothing about any skill
(`UCataclysmDropRoll::EnchantmentSuitsSlot`). Its one effect row is `hit_evasion_suppressed` flat 1 with EMPTY Required
Tags, so it reaches every hit the wearer deals; the shared effect planner writes the benefit's tags into Required Tags
unless the effect row's own cells say otherwise, and this row's say None. WEIGHT 2, the coordinating session's ruling;
the writing session proposed 1. The game's read is built in the same change.

BONE CHOIR'S ROW IS NOT HERE. It waits for the Skeletal Mage's travelling bolts (session C).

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
GRAVEBELL = "Item.Weapon.Greatsword, Element.Death, Slot.Heavy"
GRIM_SWATH = "Item.Weapon.Greataxe, Element.Death, Slot.Heavy"
HUNGERING_SOUL = "Item.Weapon.Wand, Element.Death, Slot.Heavy"
MERCY_STROKE = "Item.Weapon.Sword, Element.Death, Slot.Heavy"

SKILL_ENCHANTMENTS = (
    # DEATH'S BATCH 4, #3374.
    SkillEnchantment(
        "DTH-GS-H-2",
        "Your Gravebell is thrown: the greatsword spins 10 meters out and back, striking everything it passes with 100% "
        "Necrosis chance and detonating every minion of yours on its path, and creatures you command strike the first "
        "enemy it hits", 1,
        GRAVEBELL, (_flat("strike_thrown_metres", 10), _flat("strike_thrown_returns", 1))),
    SkillEnchantment(
        "DTH-GAX-H-3",
        "Grim Swath sends a wave of grave-cold on through its arc, striking everything up to 10 meters away for 50% of "
        "the swing's damage", 2,
        GRIM_SWATH, (_flat("strike_wave_metres", 10), _flat("strike_wave_damage_percent", 50))),
    SkillEnchantment(
        "DTH-WND-H-4",
        "With no enemy in reach, your Hungering Soul returns to you and lodges in the next enemy you hit", 2,
        HUNGERING_SOUL, (_flat("projectile_soul_returns", 1),)),
    SkillEnchantment(
        "DTH-SW-H-3",
        "Your Mercy Stroke is dealt by your nearest minion within 10 meters, at that minion's target, instead of by you; "
        "a kill still refunds Mercy Stroke's mana cost", 2,
        MERCY_STROKE, (_flat("strike_dealt_by_minion_metres", 10),)),
)


#: The two gear slots "Your hits cannot be evaded" may roll on. A slot tag binds; no skill is named.
WEAPONS_AND_GLOVES = "Item.Slot.Weapon, Item.Slot.Gloves"

GENERIC_ENCHANTMENTS = (
    # "YOUR HITS CANNOT BE EVADED", 2026-12-16. THE EFFECT ROW'S REQUIRED TAGS ARE EMPTY, overriding the planner's
    # default of the benefit's tags: a skill carries no `Item.Slot.` tag, so a row requiring them would reach nothing.
    SkillEnchantment(
        "HITS-UNEVADABLE", "Your hits cannot be evaded", 2, WEAPONS_AND_GLOVES,
        ((*_flat("hit_evasion_suppressed", 1), ("Required Tags", None)),)),
)

#: Every row this script writes, in the order it writes them.
ALL_ENCHANTMENTS = SKILL_ENCHANTMENTS + GENERIC_ENCHANTMENTS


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
