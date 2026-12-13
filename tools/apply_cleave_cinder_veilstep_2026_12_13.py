"""Write three skill enchantments that change how a skill is delivered into the design workbook, so an item can roll them.

    python tools/apply_cleave_cinder_veilstep_2026_12_13.py
    python tools/apply_cleave_cinder_veilstep_2026_12_13.py --check

Proposed by the building session and accepted by the coordinating session on 2026-12-13 (batch 5), with its rulings
(the 2026-12-13 entry of `docs/DECISIONS.md`, "Cleaving Blow is thrown and fetched, Cinder Rush sends a wave, Veilstep
steps from enemy to enemy"):

| Pool ID | Skill | The rows | Where the figures come from |
|---|---|---|---|
| WAR-AXE-H-7 | Cleaving Blow | `strike_thrown_metres` 8, `strike_thrown_drops_the_weapon` 1, and a tag row | The pool sentence: "the axe flies up to 8 metres ... and drops beside it"; an on-or-off stat |
| DEM-FST-M-4 | Cinder Rush | `movement_sends_a_wave` 1, and a tag row | The pool sentence: "no longer moves you: you stand and send the rush ahead as a 10 meter wave"; an on-or-off stat, and the 10 m is the skill's own range |
| DTH-DAG-M-6 | Veilstep | `shape_mode_flicker` 1, `flicker_chain_reach_metres` 6, `flicker_chain_steps` 3-4 | The pool sentence: "strikes 3-4 enemies within 6 meters of each other in turn" |

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 2, 2 and 2.

THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`: weapon, element and slot.

CLEAVING BLOW'S TAG ROW IS SHIELD BASH'S AND GRAVEPOINT'S: it removes `Type.Melee` and `Type.Strike` and adds
`Type.Projectile` and `Type.Ranged`. CINDER RUSH'S ALSO REMOVES `Keyword.Charge`, the building session's judgement
accepted with the proposal: the rush no longer charges, so a row written for a charge (`knockdown_seconds` scoped
`Keyword.Charge`) stops reaching it. A tag row matches the skill's ROW tags, so it does not stop the other rows reaching
it.

VEILSTEP'S MODE ROW USES THE STAT THAT ALREADY EXISTS, `shape_mode_flicker` (`UCataclysmShapeParamRows`, issue #3098
Part 1). It is the first shipped row on it; `tools/tests/test_one_value_shape_words_reach_a_skill_once.py` allows it,
because no other Mode row reaches Veilstep.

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
CLEAVING_BLOW = "Item.Weapon.Axe, Element.War, Slot.Heavy"
CINDER_RUSH = "Item.Weapon.Fist, Element.Demonic, Slot.Movement"
VEILSTEP = "Item.Weapon.Dagger, Element.Death, Slot.Movement"

#: Cleaving Blow's tag row, Shield Bash's and Gravepoint's (`apply_thrown_axe_gravepoint_emberhaul_2026_12_12.py`).
THROWN_STRIKE_TAGS = (("Adds Tags", "Type.Projectile, Type.Ranged"), ("Removes Tags", "Type.Melee, Type.Strike"))

#: Cinder Rush's tag row: the same, and no longer a charge.
WAVE_TAGS = (("Adds Tags", "Type.Projectile, Type.Ranged"),
             ("Removes Tags", "Type.Melee, Type.Strike, Keyword.Charge"))

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-AXE-H-7",
        "Your Cleaving Blow is thrown: the axe flies up to 8 metres, chops the first enemy with the same armour "
        "reduction and bleed chance, and drops beside it; until you walk over it you fight unarmed", 2,
        CLEAVING_BLOW,
        (_flat("strike_thrown_metres", 8), _flat("strike_thrown_drops_the_weapon", 1), THROWN_STRIKE_TAGS)),
    SkillEnchantment(
        "DEM-FST-M-4",
        "Cinder Rush no longer moves you: you stand and send the rush ahead as a 10 meter wave of fire that knocks "
        "aside everything it passes, with 100% burn chance, and leaves the same trail", 2,
        CINDER_RUSH,
        (_flat("movement_sends_a_wave", 1), WAVE_TAGS)),
    SkillEnchantment(
        "DTH-DAG-M-6",
        "Veilstep steps from enemy to enemy instead: it strikes 3-4 enemies within 6 meters of each other in turn, "
        "each from behind, and leaves you behind the last", 2,
        VEILSTEP,
        (_flat("shape_mode_flicker", 1), _flat("flicker_chain_reach_metres", 6),
         _flat("flicker_chain_steps", 3, 4))),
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
