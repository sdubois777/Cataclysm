"""Write three skill enchantments that change how a skill is delivered into the design workbook, so an item can roll them.

    python tools/apply_plough_plunge_swing_2026_12_13.py
    python tools/apply_plough_plunge_swing_2026_12_13.py --check

Proposed by the building session and accepted by the coordinating session on 2026-12-13 (batch 6), with its rulings
(the 2026-12-13 entry of `docs/DECISIONS.md`, "Shockwave Leap ploughs, Infernal Plunge throws the greataxe, Gallows
Chain is swung around you"):

| Pool ID | Skill | The rows | Where the figures come from |
|---|---|---|---|
| WAR-HAM-M-4 | Shockwave Leap | `movement_ploughs` 1 | An on-or-off stat. The 9 metres is the skill's own range |
| DEM-GAX-M-6 | Infernal Plunge | `movement_throws_the_weapon` 1, `skill_range` 20 increased, and a tag row | The pool sentence: "it lands at the aimed point within 12 meters", which is the skill's own 10 m and 20% more |
| DTH-WHP-S-6 | Gallows Chain | `projectile_swung_around_metres` 6, `skill_cooldown_seconds` 4, and a tag row | The pool sentence: "hooks every enemy within 6 meters ... but its cooldown is 4 seconds" |

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 2, 2 and 2.

THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`: weapon, element and slot.

SHOCKWAVE LEAP HAS NO PATH-DAMAGE ROW, though the proposal named `movement_path_damage_percent` 100. That stat is read
only for a charge (`UCataclysmMovementSkill::HitAlongThePath`), so on a leap it would do nothing. The plough strikes its
path at the skill's own hit instead, which is the coordinating session's ruling 3 of 2026-12-13: "Path damage is 100% of
the skill's hit".

INFERNAL PLUNGE'S TAG ROW adds `Type.Projectile` and `Type.Ranged` and removes `Type.Melee` and `Type.AOE.PointBlank`:
the slam is thrown and no longer around the player. GALLOWS CHAIN'S adds `Type.Melee` and `Type.AOE.PointBlank` and
removes `Type.Projectile` and `Type.Ranged`: the swing strikes around the player and nothing flies. Both are the building
session's judgements, accepted with the proposal. A tag row matches the skill's ROW tags, so it does not stop the other
rows reaching it.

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
SHOCKWAVE_LEAP = "Item.Weapon.Warhammer, Element.War, Slot.Movement"
INFERNAL_PLUNGE = "Item.Weapon.Greataxe, Element.Demonic, Slot.Movement"
GALLOWS_CHAIN = "Item.Weapon.Whip, Element.Death, Slot.Special"

#: Infernal Plunge's tag row: the slam is thrown.
THROWN_SLAM_TAGS = (("Adds Tags", "Type.Projectile, Type.Ranged"),
                    ("Removes Tags", "Type.Melee, Type.AOE.PointBlank"))

#: Gallows Chain's tag row: the chain is swung round the player and nothing flies.
SWUNG_CHAIN_TAGS = (("Adds Tags", "Type.Melee, Type.AOE.PointBlank"),
                    ("Removes Tags", "Type.Projectile, Type.Ranged"))


def _increased(stat: str, percent: float) -> tuple[tuple[str, object], ...]:
    return (("Stat", stat), ("Value Kind", "increased"), ("Value Low", percent), ("Value High", percent))


SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-HAM-M-4",
        "Your Shockwave Leap ploughs along the ground instead of leaping: you charge 9 meters, striking every enemy in "
        "your path, and the shockwave goes off where you stop", 2,
        SHOCKWAVE_LEAP,
        (_flat("movement_ploughs", 1),)),
    SkillEnchantment(
        "DEM-GAX-M-6",
        "Infernal Plunge throws the greataxe instead of you: it lands at the aimed point within 12 meters with the "
        "same slam and lava, and you stay where you are", 2,
        INFERNAL_PLUNGE,
        (_flat("movement_throws_the_weapon", 1), _increased("skill_range", 20), THROWN_SLAM_TAGS)),
    SkillEnchantment(
        "DTH-WHP-S-6",
        "Your Gallows Chain is swung once around you instead of thrown: it hooks every enemy within 6 meters with 100% "
        "Cripple chance and hauls each to your feet, but its cooldown is 4 seconds", 2,
        GALLOWS_CHAIN,
        (_flat("projectile_swung_around_metres", 6), _flat("skill_cooldown_seconds", 4), SWUNG_CHAIN_TAGS)),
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
