"""Write the seven code-built skill enchantments of War's and Death's fifth delivery batches into the design workbook.

    python tools/apply_code_built_rows_batch11_2026_12_20.py
    python tools/apply_code_built_rows_batch11_2026_12_20.py --check

War's fifth delivery batch (five) and Death's fifth and last (two) were built in the game on 2026-12-19 with no
workbook row, so no item could roll them. Each Status cell in `docs/Skill_Enchantments.md` said "CODE BUILT ... its
workbook row waits". This script writes the rows, and the cells become BUILT in the same change. Batch 10
(`tools/apply_code_built_rows_batch10_2026_12_19.py`) left exactly these seven, because their batches had not merged.

WHAT EACH ROW IS, read rather than chosen: the sentence and the weight are the pool row's own ("Wt"); the stat, the
value and the scope are the ones each batch's `docs/DECISIONS.md` entry records in its table. One flat effect each, no
action and no condition. THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`, weapon, element and
slot, and each reaches exactly one skill row; Blood and Iron's has no weapon tag, being every War weapon's aura.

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
from apply_code_built_rows_batch2_2026_12_14 import _more  # noqa: E402
from apply_war_skill_enchantments_batch1_2026_12_09 import _flat  # noqa: E402

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-WHP-U-6",
        # "78% LESS DAMAGE" SINCE 2026-12-22, written by `apply_many_hit_ultimates_2026_12_22.py`.
        'Your Whirlwind of Steel is left as a 7 meter storm where you cast it for 4 seconds, and you act freely meanwhile, but its lashes deal 78% less damage', 2,
        "Item.Weapon.Whip, Element.War, Slot.Ultimate",
        (_flat("strike_spin_left_where_cast", 1), _more("attack_damage", -78))),
    SkillEnchantment(
        "WAR-FST-U-1",
        'During Unchained Fury every punch also hits the nearest other enemy within 4 metres for 50% damage', 2,
        "Item.Weapon.Fist, Element.War, Slot.Ultimate", (_flat("buff_melee_hits_chain_metres", 4),)),
    SkillEnchantment(
        "WAR-GS-P-2",
        "Your War Shout plants your greatsword's banner where you shout for its 10 seconds: you and your allies (minions) within 6 meters of the banner get the full bonus, and nobody gets it anywhere else", 2,
        "Item.Weapon.Greatsword, Element.War, Slot.Support", (_flat("buff_planted_as_banner_metres", 6),)),
    SkillEnchantment(
        "WAR-ALL-A-2",
        'Every 2 seconds Blood and Iron strikes the enemy inside it with the most armour for 40% weapon damage with 100% bleed chance', 3,
        "Element.War, Slot.Aura", (_flat("aura_strikes_most_armoured_percent", 40),)),
    SkillEnchantment(
        "WAR-SHD-S-3",
        'Your Shield Wall is 8 meters long and bends around you in a half circle', 3,
        "Item.Weapon.Shield, Element.War, Slot.Special", (_flat("wall_bends_into_half_ring_metres", 8),)),
    SkillEnchantment(
        "DTH-WHP-U-4",
        'Your Last Toll drags the enemies it catches one at a time, nearest first, over 2 seconds, striking each for 350% as it reaches your feet', 3,
        "Item.Weapon.Whip, Element.Death, Slot.Ultimate", (_flat("strike_hauls_one_at_a_time_seconds", 2),)),
    SkillEnchantment(
        "DTH-FST-H-1",
        "Gravetouch's burst opens the same wound on every enemy it hits, so one burst can set off the next", 1,
        "Item.Weapon.Fist, Element.Death, Slot.Heavy", (_flat("burst_opens_the_wound", 1),)),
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
