"""Write Demonic's fifth delivery batch of code-built skill enchantments into the design workbook.

    python tools/apply_code_built_rows_batch8_2026_12_19.py
    python tools/apply_code_built_rows_batch8_2026_12_19.py --check

Each of these five was built in the game with no workbook row, in the branch `feat/demonic-delivery-batch-5`. Each
Status cell in `docs/Skill_Enchantments.md` said "CODE BUILT 2026-12-19 as `<stat>` <value>; its workbook row waits".
This script writes the rows, and the cells become BUILT in the same change.

The rows are the five the 2026-12-19 entry "Demonic skill enchantments, the fifth delivery batch" of
`docs/DECISIONS.md` lists under "The rows": flat effects, no action and no condition, scoped by the skill's three
tags, at the pool's weight.

| Pool ID | Skill | The stat, flat | Value | What the value is |
|---|---|---|---|---|
| DEM-HAM-U-4 | Break the World | `slam_opens_bowls_in_a_line` | 3 | "three 6 meter bowls" |
| DEM-FST-S-5 | Blood Pyre | `impact_erupts_again_percent` | 50 | "50% of the impact damage each" |
| DEM-WND-M-1 | Foul Wake | `blink_leaves_a_decoy_seconds` | 3 | "for 3 seconds" |
| DEM-GS-H-5 | Backswing | `hold_cuts_melee_attackers_percent` | 30 | "30% of the damage gathered so far" |
| DEM-FST-P-3 | Martyr's Ember | `store_spend_strikes_nearest_other_metres` | 4 | "within 4 meters" |

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 2, 2, 2, 3 and 3. THE SCOPES ARE EACH SKILL'S THREE TAGS in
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
BREAK_THE_WORLD = "Item.Weapon.Warhammer, Element.Demonic, Slot.Ultimate"
BLOOD_PYRE = "Item.Weapon.Fist, Element.Demonic, Slot.Special"
FOUL_WAKE = "Item.Weapon.Wand, Element.Demonic, Slot.Movement"
BACKSWING = "Item.Weapon.Greatsword, Element.Demonic, Slot.Heavy"
MARTYRS_EMBER = "Item.Weapon.Fist, Element.Demonic, Slot.Support"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "DEM-HAM-U-4",
        "Break the World opens three 6 meter bowls one after another in a line ahead of you", 2,
        BREAK_THE_WORLD, (_flat("slam_opens_bowls_in_a_line", 3),)),
    SkillEnchantment(
        "DEM-FST-S-5",
        "Blood Pyre leaves no pyre: its impact erupts 3 more times, once a second, for 50% of the impact damage each",
        2,
        BLOOD_PYRE, (_flat("impact_erupts_again_percent", 50),)),
    SkillEnchantment(
        "DEM-WND-M-1",
        "Foul Wake leaves a burning after-image at your start that every enemy within 8 meters attacks for 3 seconds, "
        "then it bursts for 80% weapon damage", 2,
        FOUL_WAKE, (_flat("blink_leaves_a_decoy_seconds", 3),)),
    SkillEnchantment(
        "DEM-GS-H-5",
        "While you hold Backswing, each enemy that strikes you in melee is cut at once for 30% of the damage gathered "
        "so far, and the hold goes on", 3,
        BACKSWING, (_flat("hold_cuts_melee_attackers_percent", 30),)),
    SkillEnchantment(
        "DEM-FST-P-3",
        "Each hit that spends Martyr's Ember's store also strikes the nearest other enemy within 4 meters for the "
        "same amount", 3,
        MARTYRS_EMBER, (_flat("store_spend_strikes_nearest_other_metres", 4),)),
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
