"""Write three skill enchantments that change how a skill is delivered into the design workbook, so an item can roll them.

    python tools/apply_recoil_reaping_groundbreaker_2026_12_12.py
    python tools/apply_recoil_reaping_groundbreaker_2026_12_12.py --check

Proposed by the building session and accepted by the coordinating session on 2026-12-12 (batch 4), with its rulings
(the 2026-12-12 entry of `docs/DECISIONS.md`, "Warcry carries in a cone, Gallows Chain hooks the farthest, Carom glances
between the first two"):

| Pool ID | Skill | The rows | Where the figures come from |
|---|---|---|---|
| WAR-HAM-P-2 | Warcry | `taunt_cone_metres` 20, `taunt_cone_degrees` 60 | The pool sentence: "carries 20 meters in a 60 degree cone toward your aim" |
| DTH-WHP-S-7 | Gallows Chain | `projectile_hooks_furthest` 1 | The pool sentence: "hooks the farthest enemy within 14 meters instead of the first"; an on-or-off stat, and the 14 m is the skill's own range |
| DEM-AXE-H-3 | Carom | `projectile_glances_between_first_two` 1 | The pool sentence: "glances back and forth between the first two enemies it strikes"; an on-or-off stat |

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 3, 3 and 3.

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
WARCRY = "Item.Weapon.Warhammer, Element.War, Slot.Support"
GALLOWS_CHAIN = "Item.Weapon.Whip, Element.Death, Slot.Special"
CAROM = "Item.Weapon.Axe, Element.Demonic, Slot.Heavy"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-HAM-P-2",
        "Your Warcry carries 20 meters in a 60 degree cone toward your aim, instead of 10 meters all round", 3,
        WARCRY,
        (_flat("taunt_cone_metres", 20), _flat("taunt_cone_degrees", 60))),
    SkillEnchantment(
        "DTH-WHP-S-7",
        "Your Gallows Chain hooks the farthest enemy within 14 meters instead of the first, passing over the others", 3,
        GALLOWS_CHAIN,
        (_flat("projectile_hooks_furthest", 1),)),
    SkillEnchantment(
        "DEM-AXE-H-3",
        "Your Carom glances back and forth between the first two enemies it strikes instead of seeking new ones", 3,
        CAROM,
        (_flat("projectile_glances_between_first_two", 1),)),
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
