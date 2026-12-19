"""Write Pale Vault's fissure, the Death Spear's movement enchantment that drives a line of damage on from the landing,
into the design workbook.

    python tools/apply_pale_vault_fissure_2026_12_19.py
    python tools/apply_pale_vault_fissure_2026_12_19.py --check

DTH-SPR-M-5 in `docs/Skill_Enchantments.md`, Death's pool: "Your Pale Vault drives a fissure 8 meters on in the
direction you vaulted, striking everything on it for 100% weapon damage". It was ruled to need code on 2026-12-05,
because `smite_line_by_hit` needs a landing hit, is sized by what that hit took and runs the way the wearer faces. The
code is `movement_fissure_metres` (`UCataclysmMovementSkill::StrikeTheFissure`, accepted by the coordinating session
on 2026-12-19, with six judgements recorded in `docs/DECISIONS.md`).

WHAT IT WRITES: one row in ENCHANTMENTS and one in ENCHANTMENT EFFECTS, DTH-SPR-M-5, flat `movement_fissure_metres` 8,
at the pool's weight, 2, scoped by Pale Vault's weapon, element and slot. The 100% is not a cell: it is the sentence's,
held in the game as `UCataclysmMovementSkill::FissurePercentOfWeaponDamage`.

THE ROWS ARE IDEMPOTENT AND REFUSING, as the earlier scripts' are, whose planners this script uses: an empty cell is
written, one already holding the new value is left alone, and one holding anything else is refused and nothing is
saved. AFTER SAVING, IT READS THE WORKBOOK BACK and plans again, and refuses unless that plan writes nothing.
`--check` writes nothing and exits 1 when anything would be written; exit 2 is a refusal. `take_out` puts a copy back
as it was before this script, for tests. AFTERWARDS: run `tools/generate_datatables.py`, then the editor step for the
DataTable assets.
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

SKILL = "Pale Vault"

#: Written out here rather than imported, so that the row's scope is this script's own.
PALE_VAULT = "Item.Weapon.Spear, Element.Death, Slot.Movement"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "DTH-SPR-M-5",
        "Your Pale Vault drives a fissure 8 meters on in the direction you vaulted, striking everything on it for 100% "
        "weapon damage", 2,
        PALE_VAULT, (_flat("movement_fissure_metres", 8),)),
)

#: Every enchantment row this script writes, in the order it writes them.
ALL_ENCHANTMENTS = SKILL_ENCHANTMENTS


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, ALL_ENCHANTMENTS)
    _effects(book, plan, ALL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the cells and the row; return the report. The last line says whether anything was or would be written."""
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
