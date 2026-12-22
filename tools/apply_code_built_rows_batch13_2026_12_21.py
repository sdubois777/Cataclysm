"""Write seven skill enchantments' rows into the design workbook: the third batch of 2026-12-21.

    python tools/apply_code_built_rows_batch13_2026_12_21.py
    python tools/apply_code_built_rows_batch13_2026_12_21.py --check

Each is a second enchantment for a weapon skill that had one, and that one changed neither whom the skill reaches nor
where it starts: Flashpoint, Impaler, Impale, Tether, Quietus, Searing Lash and Armor Piercing Bolt. All seven were built
in code the same day (`docs/DECISIONS.md`, 2026-12-21, "Seven more skill enchantments").

WHAT EACH ROW IS, read rather than chosen: the sentence and the weight are the pool row's own ("Wt") in
`docs/Skill_Enchantments.md`; the stat, the value and the scope are the ones that entry records. No condition, no action
and no tag row, and every effect is flat. Six have one effect each. Flashpoint has two, Savage Leap's two stats: how far
the next burning enemy may stand, and how many more times it carries on.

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
    # "THROUGH ENEMIES" IS IN THE SENTENCE because the design says a charge does not clear enemy bodies and this one's
    # added darts do: the coordinating session's ruling of 2026-12-21.
    SkillEnchantment(
        "DEM-SW-M-1",
        "Flashpoint carries on through enemies to the next burning enemy within 8 meters, 2-3 more times, bursting at "
        "each",
        1, "Item.Weapon.Sword, Element.Demonic, Slot.Movement",
        (_flat("movement_leap_chain_reach_metres", 8), _flat("movement_leap_chain_leaps", 2, 3))),
    SkillEnchantment(
        "WAR-SPR-H-2",
        "Your Impaler's spike circle grows by 0.5 meters for each second it waits armed, up to 5 meters",
        2, "Item.Weapon.Spear, Element.War, Slot.Heavy",
        (_flat("trap_blast_grows_metres_per_second", 0.5),)),
    SkillEnchantment(
        "DEM-SPR-H-4",
        "Impaling an enemy that is already pinned tears the spear out: it deals 150%-250% weapon damage to everything "
        "within 3 meters and ends the pin",
        2, "Item.Weapon.Spear, Element.Demonic, Slot.Heavy",
        (_flat("strike_tears_out_of_pinned_percent", 150, 250),)),
    # THE ROW CARRIES THE TOTAL, not what is added to Tether's own two: of rows on several items the largest counts.
    SkillEnchantment(
        "DEM-WHP-S-2",
        "Tether binds up to 3-4 enemies into one burning web instead of 2",
        2, "Item.Weapon.Whip, Element.Demonic, Slot.Special",
        (_flat("tether_most_enemies", 3, 4),)),
    SkillEnchantment(
        "DTH-FST-U-1",
        "Quietus's strike also deals the enemy you strike 30%-50% of everything its cash-in dealt; that added damage "
        "cannot be a critical strike",
        1, "Item.Weapon.Fist, Element.Death, Slot.Ultimate",
        (_flat("cash_in_dealt_to_struck_percent", 30, 50),)),
    SkillEnchantment(
        "DEM-WHP-H-5",
        "Searing Lash cracks behind you as well, for 70% of its damage",
        3, "Item.Weapon.Whip, Element.Demonic, Slot.Heavy",
        (_flat("strike_cracks_back_percent", 70),)),
    SkillEnchantment(
        "WAR-XB-H-8",
        "Your Armor Piercing Bolt is fired from your gadget nearest your aim, if one stands, and flies 14 meters from "
        "there",
        3, "Item.Weapon.Crossbow, Element.War, Slot.Heavy",
        (_flat("projectile_fired_from_a_gadget", 1),)),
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
