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

WAR'S BATCH C1, built in #3361. The rows are the ones the 2026-12-14 entry "Skewer deals more for each enemy it has
run through ..." of `docs/DECISIONS.md` lists under "For session A, the rows to write": scoped by the skill's three
tags, no action and no condition. Three have a second row, on a stat the game has long read.

| Pool ID | Skill | The rows | What the figures are |
|---|---|---|---|
| DEM-SPR-S-1 | Skewer | `projectile_more_damage_per_enemy_pierced` flat 15-25 | The sentence's "15%-25% more" per enemy |
| WAR-GAX-S-5 | Spinning Axe | `projectile_lands_at_aim` flat 1 | A switch |
| WAR-2HXB-U-5 | Artillery Strike | `projectile_lands_where_cast_after_seconds` flat 1.5; `attack_damage` more 40 | "1.5 seconds later", "40% more damage" |
| WAR-HAM-U-3 | Worldbreaker | `cast_delay_does_not_hold` flat 1; `attack_damage` more -60 | A switch; "60% less damage" (-30 and "30%" until 2026-12-22) |
| WAR-GS-S-3 | Sundering Throw | `throw_does_not_disarm` flat 1; `persistent_area_duration` more -40 | A switch; its 5 second ground to "3 seconds" |

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 2, 2, 3, 2 and 2 for Death's, 3 for each of War's.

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
SKEWER = "Item.Weapon.Spear, Element.Demonic, Slot.Special"
SPINNING_AXE = "Item.Weapon.Greataxe, Element.War, Slot.Special"
ARTILLERY_STRIKE = "Item.Weapon.2HCrossbow, Element.War, Slot.Ultimate"
WORLDBREAKER = "Item.Weapon.Warhammer, Element.War, Slot.Ultimate"
SUNDERING_THROW = "Item.Weapon.Greatsword, Element.War, Slot.Special"


def _more(stat: str, percent: float) -> tuple[tuple[str, object], ...]:
    """A `more` row at one figure: a negative figure is less."""
    return (("Stat", stat), ("Value Kind", "more"), ("Value Low", percent), ("Value High", percent))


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
    # War's batch C1, #3361.
    SkillEnchantment(
        "DEM-SPR-S-1", "Skewer deals 15%-25% more damage to each enemy for every enemy it has already run through", 3,
        SKEWER, (_flat("projectile_more_damage_per_enemy_pierced", 15, 25),)),
    SkillEnchantment(
        "WAR-GAX-S-5", "Your Spinning Axe turns back at your cursor instead of at the end of its 12 metre range", 3,
        SPINNING_AXE, (_flat("projectile_lands_at_aim", 1),)),
    SkillEnchantment(
        "WAR-2HXB-U-5",
        "Your Artillery Strike is fired straight up and comes down 1.5 seconds later where you stood when you fired "
        "it, dealing 40% more damage", 3,
        ARTILLERY_STRIKE, (_flat("projectile_lands_where_cast_after_seconds", 1.5), _more("attack_damage", 40))),
    SkillEnchantment(
        # 60 SINCE 2026-12-22, 30 BEFORE, written by `apply_many_hit_ultimates_2026_12_22.py`.
        "WAR-HAM-U-3", "Your Worldbreaker no longer holds you, but its blast deals 60% less damage", 3,
        WORLDBREAKER, (_flat("cast_delay_does_not_hold", 1), _more("attack_damage", -60))),
    SkillEnchantment(
        "WAR-GS-S-3",
        "Your Sundering Throw no longer disarms you; the sword is back in your hand at once and its ground lasts 3 "
        "seconds", 3,
        SUNDERING_THROW, (_flat("throw_does_not_disarm", 1), _more("persistent_area_duration", -40))),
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
