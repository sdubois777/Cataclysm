"""Write ten skill enchantments' rows into the design workbook: the fourth batch, accepted 2026-12-21.

    python tools/apply_code_built_rows_batch14_2026_12_22.py
    python tools/apply_code_built_rows_batch14_2026_12_22.py --check

Each is a second enchantment for a Heavy skill of the War, Death or Demonic element that had one: Sundering Arc, Gut
Wire, Molten Crush, Emberpierce, Molten Cleave, Searing Hook, Soul Lash, Backswing, Compel and Marrow Lance. All ten were
built in code on 2026-12-21 (`docs/DECISIONS.md`, 2026-12-21, "Ten more skill enchantments").

WHAT EACH ROW IS, read rather than chosen: the sentence and the weight are the pool row's own ("Wt") in
`docs/Skill_Enchantments.md`; the stats, the values and the scope are the ones that entry records. No condition, no
action and no tag row, and every effect is flat. Five have one effect each and five have two: how much and how far, and
for Backswing the walk and the second its full hold takes longer.

THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`, weapon, element and slot, and each reaches
exactly one skill row.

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
from apply_skill_enchantments_2026_12_04 import RulingError, _Plan, take_out_rows  # noqa: E402
from apply_war_skill_enchantments_batch1_2026_12_09 import _flat  # noqa: E402

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-GAX-H-6",
        "When a heavily armoured enemy stands in your Sundering Arc, the arc strikes only that enemy, for 25% more "
        "damage for each other enemy in it",
        3, "Item.Weapon.Greataxe, Element.War, Slot.Heavy",
        (_flat("strike_onto_one_armoured_percent_per_other", 25),)),
    SkillEnchantment(
        "WAR-DAG-H-2",
        "Your Gut Wire is not used up: it cuts each enemy that crosses it, once each, for 5 seconds",
        3, "Item.Weapon.Dagger, Element.War, Slot.Heavy",
        (_flat("trap_cuts_each_for_seconds", 5),)),
    SkillEnchantment(
        "DEM-HAM-H-5",
        "Molten Crush on an enemy that is knocked down does not knock it back: it deals 60% more damage and keeps it "
        "down 2 seconds longer, once each time it is knocked down",
        3, "Item.Weapon.Warhammer, Element.Demonic, Slot.Heavy",
        (_flat("strike_more_to_the_downed_percent", 60), _flat("strike_keeps_down_longer_seconds", 2))),
    SkillEnchantment(
        "DEM-DAG-H-1",
        "The wound Emberpierce leaves bursts 2 seconds later for 60%-80% of the stab's damage in a 2.5 meter radius",
        2, "Item.Weapon.Dagger, Element.Demonic, Slot.Heavy",
        (_flat("strike_wound_bursts_percent", 60, 80), _flat("strike_wound_burst_metres", 2.5))),
    SkillEnchantment(
        "DEM-GAX-H-6",
        "Molten Cleave also swings from every patch of its own slag within 8 meters, dealing 50% damage to enemies the "
        "cleave itself did not reach",
        2, "Item.Weapon.Greataxe, Element.Demonic, Slot.Heavy",
        (_flat("strike_from_own_ground_metres", 8), _flat("strike_from_own_ground_percent", 50))),
    SkillEnchantment(
        "DEM-FST-H-1",
        "Searing Hook strikes the enemy that last hit you, if you can see it within 10 meters, carrying you to it",
        3, "Item.Weapon.Fist, Element.Demonic, Slot.Heavy",
        (_flat("strike_carries_you_to_last_striker_metres", 10),)),
    SkillEnchantment(
        "DTH-WHP-H-7",
        "Your Soul Lash tears your Necrosis out of the first enemy it strikes and lays one twice as strong as the "
        "lash's own on the nearest other enemy within 4 meters",
        3, "Item.Weapon.Whip, Element.Death, Slot.Heavy",
        (_flat("strike_moves_necrosis_metres", 4),)),
    # `shape_charge_time` IS WHAT IS ADDED to the skill's own two seconds, so a full hold takes the sentence's three.
    SkillEnchantment(
        "DEM-GS-H-2",
        "You can walk at 30% speed while holding Backswing, but a full hold takes 3 seconds",
        3, "Item.Weapon.Greatsword, Element.Demonic, Slot.Heavy",
        (_flat("hold_walk_speed_percent", 30), _flat("shape_charge_time", 1))),
    SkillEnchantment(
        "DEM-STF-H-2",
        "Compel's lance arcs on to 2-3 more enemies within 6 meters, and your minions split their strike between all of "
        "them",
        2, "Item.Weapon.Staff, Element.Demonic, Slot.Heavy",
        (_flat("projectile_arcs_on_to", 2, 3), _flat("projectile_arcs_on_metres", 6))),
    SkillEnchantment(
        "DTH-STF-H-1",
        "Every minion your Marrow Lance detonates drives an 8 meter bone lance of its own at the nearest enemy no lance "
        "has struck; those lances detonate no more minions",
        1, "Item.Weapon.Staff, Element.Death, Slot.Heavy",
        (_flat("detonated_minions_lance_metres", 8),)),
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
