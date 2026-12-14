"""Write three skill enchantments that change how a skill is delivered into the design workbook, so an item can roll them.

    python tools/apply_orbit_ring_sink_2026_12_13.py
    python tools/apply_orbit_ring_sink_2026_12_13.py --check

Proposed by the building session and accepted by the coordinating session on 2026-12-13 (batch 8), with its rulings
(the 2026-12-13 entry of `docs/DECISIONS.md`, "Skirmish's sword circles you, Upthrust raises a ring of rock, Barrow Leap
held sinks you into the ground"):

| Pool ID | Skill | The rows | Where the figures come from |
|---|---|---|---|
| WAR-SW-S-2 | Skirmish | `projectile_orbit_metres` 3, `projectile_orbit_seconds` 4, `projectile_orbit_seconds_per_turn` 0.5 | The pool sentence: "circles you at 3 meters for 4 seconds ..., striking each enemy it passes once every 0.5 seconds". One strike per enemy per turn and a turn of 0.5 seconds is the coordinating session's ruling (Q1) |
| DEM-HAM-S-2 | Upthrust | `terrain_wall_ring_metres` 5 | The pool sentence: "Upthrust raises a 5 meter ring of rock around you instead of a line" |
| DTH-GS-M-4 | Barrow Leap | `leap_held_sink_seconds` 2 | The pool sentence: "for up to 2 seconds nothing can touch you" |

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 2, 2 and 2.

THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`: weapon, element and slot.

NO TAG ROWS. The circling sword is still a thrown projectile, the ring is still the skill's wall, and the sunk player
still lands Barrow Leap's own burst, so none of the three stops being what its tags say.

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
SKIRMISH = "Item.Weapon.Sword, Element.War, Slot.Special"
UPTHRUST = "Item.Weapon.Warhammer, Element.Demonic, Slot.Special"
BARROW_LEAP = "Item.Weapon.Greatsword, Element.Death, Slot.Movement"


SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-SW-S-2",
        "Your Skirmish's sword circles you at 3 meters for 4 seconds instead of flying, striking each enemy it passes "
        "once every 0.5 seconds with 100% bleed chance and 100% Cripple chance", 2,
        SKIRMISH,
        (_flat("projectile_orbit_metres", 3), _flat("projectile_orbit_seconds", 4),
         _flat("projectile_orbit_seconds_per_turn", 0.5))),
    SkillEnchantment(
        "DEM-HAM-S-2",
        "Upthrust raises a 5 meter ring of rock around you instead of a line", 2,
        UPTHRUST,
        (_flat("terrain_wall_ring_metres", 5),)),
    SkillEnchantment(
        "DTH-GS-M-4",
        "Hold Barrow Leap to sink into the barrow where you stand instead of leaping: for up to 2 seconds nothing can "
        "touch you, and when you let go you burst out with the landing's Cripple and detonations", 2,
        BARROW_LEAP,
        (_flat("leap_held_sink_seconds", 2),)),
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
