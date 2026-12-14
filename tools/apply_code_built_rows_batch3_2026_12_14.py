"""Write Death's second batch of code-built skill enchantments into the design workbook, so an item can roll them.

    python tools/apply_code_built_rows_batch3_2026_12_14.py
    python tools/apply_code_built_rows_batch3_2026_12_14.py --check

Each of these was built in the game in #3363 with no workbook row, and its Status cell in `docs/Skill_Enchantments.md`
said "CODE BUILT 2026-12-14 as `<stat>`; its workbook row waits" (the coordinating session's ruling of 2026-12-11).
This script writes the rows, and the cells become BUILT in the same change.

The rows are the ones the 2026-12-14 entry "Death skill enchantments batch 2" of `docs/DECISIONS.md` lists under "For
session A, the rows to write": one flat effect each, scoped by the skill's three tags, at the pool's weight.

| Pool ID | Skill | The stat, flat | Value | What the value is |
|---|---|---|---|---|
| DTH-WHP-M-1 | Soul Herd | `movement_leap_carries_metres` | 6 | The sentence's "within 6 meters" |
| DTH-STF-M-5 | Wraithwalk | `movement_drifts_back` | 1 | A switch |
| DTH-SPR-M-4 | Pale Vault | `movement_vaults_over_metres` | 3 | The sentence's "landing 3 meters beyond" |
| DTH-DAG-S-2 | Wraith Knife | `projectile_recast_goes_to_it` | 1 | A switch |
| DTH-SPR-S-1 | Soul Lance | `projectile_stays_seconds` | 6 | The sentence's "for 6 seconds" |

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 1, 3, 3, 2 and 1.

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
SOUL_HERD = "Item.Weapon.Whip, Element.Death, Slot.Movement"
WRAITHWALK = "Item.Weapon.Staff, Element.Death, Slot.Movement"
PALE_VAULT = "Item.Weapon.Spear, Element.Death, Slot.Movement"
WRAITH_KNIFE = "Item.Weapon.Dagger, Element.Death, Slot.Special"
SOUL_LANCE = "Item.Weapon.Spear, Element.Death, Slot.Special"


SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "DTH-WHP-M-1",
        "Your Soul Herd drags every enemy within 6 meters of where you leave along with you to where you land", 1,
        SOUL_HERD, (_flat("movement_leap_carries_metres", 6),)),
    SkillEnchantment(
        "DTH-STF-M-5", "Your Wraithwalk drifts back to where it began once it stops, passing through everything again",
        3, WRAITHWALK, (_flat("movement_drifts_back", 1),)),
    SkillEnchantment(
        "DTH-SPR-M-4",
        "Aim your Pale Vault at an enemy within 10 meters and you vault over it, landing 3 meters beyond and striking "
        "it from behind for 50% more damage", 3,
        PALE_VAULT, (_flat("movement_vaults_over_metres", 3),)),
    SkillEnchantment(
        "DTH-DAG-S-2", "Casting Wraith Knife again while it is out takes you to the knife", 2,
        WRAITH_KNIFE, (_flat("projectile_recast_goes_to_it", 1),)),
    SkillEnchantment(
        "DTH-SPR-S-1",
        "Your Soul Lance stays in the ground where it stops for 6 seconds; using Soul Lance again pulls it back to "
        "you, striking everything between", 1,
        SOUL_LANCE, (_flat("projectile_stays_seconds", 6),)),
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
