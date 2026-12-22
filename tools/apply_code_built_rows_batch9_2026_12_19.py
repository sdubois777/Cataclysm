"""Write Demonic's fourth delivery batch of code-built skill enchantments into the design workbook.

    python tools/apply_code_built_rows_batch9_2026_12_19.py
    python tools/apply_code_built_rows_batch9_2026_12_19.py --check

Each of these five was built in the game with no workbook row, in the branch `feat/demonic-delivery-batch-4`. Each
Status cell in `docs/Skill_Enchantments.md` said "CODE BUILT 2026-12-19 as `<stat>` <value>; its workbook row waits".
This script writes the rows, and the cells become BUILT in the same change.

The rows are the five the 2026-12-19 entry "Demonic skill enchantments, the fourth delivery batch" of
`docs/DECISIONS.md` lists under "The rows": flat effects, no action and no condition, scoped by the skill's three
tags, at the pool's weight.

| Pool ID | Skill | The stat, flat | Value | What the value is |
|---|---|---|---|---|
| DEM-SW-S-6 | Touch Off | `consume_spread_cone_metres` | 6 | "a 6 meter cone" |
| DEM-DAG-H-2 | Emberpierce | `rear_hit_moves_behind_next_metres` | 6 | "within 6 meters" |
| DEM-DAG-U-1 | Everywhere at Once | `flicker_arrives_nearest_aim` | 1 | a switch: the code reads exactly 1 |
| DEM-GAX-P-5 | Burning Wrath | `buff_held_as_aura` | 1 | a switch: the code reads exactly 1 |
| DEM-STF-U-5 | Subjugate | `thrall_ignored_by_old_pack_seconds` | 8 | "For 8 seconds" |

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 3, 1, 3, 1 and 3. THE SCOPES ARE EACH SKILL'S THREE TAGS in
`game/Data/WeaponSkills.csv`: weapon, element and slot; each reaches exactly one skill row.

IDEMPOTENT AND REFUSING, as the earlier scripts are, whose planners this script uses: a cell already holding the new
value is left alone, an empty one is written, and one holding anything else is refused and nothing is saved. AFTER
SAVING, IT READS THE WORKBOOK BACK and plans again, and refuses unless that plan writes nothing. `--check` writes
nothing and exits 1 when anything would be written; exit 2 is a refusal. It changes no existing row and no existing
cell. AFTERWARDS: run `tools/generate_datatables.py`, then the editor step for the DataTable assets.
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
TOUCH_OFF = "Item.Weapon.Sword, Element.Demonic, Slot.Special"
EMBERPIERCE = "Item.Weapon.Dagger, Element.Demonic, Slot.Heavy"
EVERYWHERE_AT_ONCE = "Item.Weapon.Dagger, Element.Demonic, Slot.Ultimate"
BURNING_WRATH = "Item.Weapon.Greataxe, Element.Demonic, Slot.Support"
SUBJUGATE = "Item.Weapon.Staff, Element.Demonic, Slot.Ultimate"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "DEM-SW-S-6",
        "Touch Off's bursts are thrown away from you: each one fires a 6 meter cone pointing away from you instead "
        "of a 3 meter circle", 3,
        TOUCH_OFF, (_flat("consume_spread_cone_metres", 6),)),
    SkillEnchantment(
        # "YOU CAN SEE" SINCE 2026-12-21, written by `apply_sight_sentences_2026_12_21.py`.
        "DEM-DAG-H-2",
        "An Emberpierce from behind moves you behind the nearest other enemy you can see within 6 meters", 1,
        EMBERPIERCE, (_flat("rear_hit_moves_behind_next_metres", 6),)),
    SkillEnchantment(
        "DEM-DAG-U-1",
        "Everywhere at Once goes where you point: each arrival is at the enemy nearest your cursor, not the next one "
        "in turn", 3,
        EVERYWHERE_AT_ONCE, (_flat("flicker_arrives_nearest_aim", 1),)),
    SkillEnchantment(
        "DEM-GAX-P-5",
        "Burning Wrath becomes an aura you hold: no duration and no cooldown, reserving mana while it is on", 1,
        BURNING_WRATH, (_flat("buff_held_as_aura", 1),)),
    SkillEnchantment(
        "DEM-STF-U-5",
        "For 8 seconds after Subjugate takes it, a thrall is still counted one of its old pack: they do not attack it "
        "while it strikes them", 3,
        SUBJUGATE, (_flat("thrall_ignored_by_old_pack_seconds", 8),)),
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
