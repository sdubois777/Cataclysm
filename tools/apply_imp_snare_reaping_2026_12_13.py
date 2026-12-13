"""Write three skill enchantments that change how a skill is delivered into the design workbook, so an item can roll them.

    python tools/apply_imp_snare_reaping_2026_12_13.py
    python tools/apply_imp_snare_reaping_2026_12_13.py --check

Proposed by the building session and accepted by the coordinating session on 2026-12-13 (batch 7), with its rulings
(the 2026-12-13 entry of `docs/DECISIONS.md`, "Summon Imp is thrown, Snare Line is worn, Reaping Hour is cast on the
aimed enemy"):

| Pool ID | Skill | The rows | Where the figures come from |
|---|---|---|---|
| DEM-STF-S-6 | Summon Imp | `summon_thrown_metres` 12, `summon_arrival_damage_percent` 80 | The pool sentence: "the imp lands at the aimed point up to 12 meters away and bursts for 80% weapon damage in 3 meters". The 3 metres is the row's own `Radius` |
| WAR-WHP-S-2 | Snare Line | `trap_worn_rearm_seconds` 3 | The pool sentence: "lashes out at the first enemy to come within 4 meters of you, once every 3 seconds". The 4 metres is the row's own `TriggerRadius` |
| DTH-DAG-U-1 | Reaping Hour | `strike_cast_on_aimed_enemy_metres` 20 | The pool sentence: "can be cast on the enemy you aim at within 20 meters". The 8 metres is the row's own `Radius` |

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 3, 2 and 2.

THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`: weapon, element and slot.

NO TAG ROWS. The building session's judgement, recorded in the batch 7 entry: the imp's burst is priced as minion damage
whatever the summon's tags say (`UCataclysmSummonSkill::ArrivalBlowTags`), the worn trap still strikes as a trap, and
Reaping Hour cast on an enemy still falls back to striking round the player when no enemy is in reach (ruled Q5), so
none of the three stops being what its tags say.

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
SUMMON_IMP = "Item.Weapon.Staff, Element.Demonic, Slot.Special"
SNARE_LINE = "Item.Weapon.Whip, Element.War, Slot.Special"
REAPING_HOUR = "Item.Weapon.Dagger, Element.Death, Slot.Ultimate"


SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "DEM-STF-S-6",
        "Summon Imp is thrown: the imp lands at the aimed point up to 12 meters away and bursts for 80% weapon damage "
        "in 3 meters as it arrives", 3,
        SUMMON_IMP,
        (_flat("summon_thrown_metres", 12), _flat("summon_arrival_damage_percent", 80))),
    SkillEnchantment(
        "WAR-WHP-S-2",
        "Your Snare Line is worn instead of placed: it follows you and lashes out at the first enemy to come within 4 "
        "meters of you, once every 3 seconds", 2,
        SNARE_LINE,
        (_flat("trap_worn_rearm_seconds", 3),)),
    SkillEnchantment(
        "DTH-DAG-U-1",
        "Reaping Hour can be cast on the enemy you aim at within 20 meters: the shadows strike 8 meters around it "
        "instead of around you", 2,
        REAPING_HOUR,
        (_flat("strike_cast_on_aimed_enemy_metres", 20),)),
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
