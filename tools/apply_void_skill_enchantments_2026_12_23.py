"""Write the first seventeen skill enchantments of the Void into the design workbook, approved 2026-12-23.

    python tools/apply_void_skill_enchantments_2026_12_23.py
    python tools/apply_void_skill_enchantments_2026_12_23.py --check

Erasure, Slip Out, Lance of Nothing, Anchor, Pounce and Rip Away. The owner approved all 59 enchantments for single Void
skills on 2026-12-23: "void enchantments looks good". These six need no new code: each is a stat that another skill's
enchantment already uses, given to a Void skill. AND ELEVEN THAT DRAG MORE, OR TO ANOTHER PLACE, whose stats are new but for
one: Collapse, Dark Star (two), Vanishing Point, Beckon, Swallow, Crush, Many Arms, Snatch, Weight and Dent.

WHAT EACH ROW IS: the sentence is the approved one, word for word; the weight is the one accepted the same day; the scope
is the skill's three tags in `game/Data/WeaponSkills.csv`, weapon, element and slot, and reaches exactly one skill.

EACH ROW WAITS FOR ITS LOOK, ruled by the coordinating session the same day. Column M of the sheet, "Waits For Its Look",
holds `yes` beside it, and the game then rolls it on no drop, teaches it to nobody and offers it at no forge
(`FCataclysmEnchantmentRow::WaitsForItsLook`). WHEN A ROW'S LOOK IS IN THE GAME, add its pool id to `LOOK_IS_IN_THE_GAME`
below, run this script and `tools/generate_datatables.py`, and do the editor step: the script empties that row's mark.

LIMITS THAT STAND IN THE CODE and that the sentences state: a charge grows to 28 meters at most (`MostExtendedChargeCm`),
a later landing deals 70% of the first (`ChainedSlamShare`), and Lance of Nothing counts five enemies at most
(`MostEnemiesPiercedCounted`).

IDEMPOTENT AND REFUSING, as the earlier scripts are, whose planners this script uses: a cell already holding the new
value is left alone, an empty one is written, and one holding anything else is refused and nothing is saved. AFTER
SAVING, IT READS THE WORKBOOK BACK and plans again, and refuses unless that plan writes nothing. `--check` writes
nothing and exits 1 when anything would be written; exit 2 is a refusal. It changes no existing row and, but for a mark
of its own that comes off, no existing cell, so it can run again on a newer workbook. AFTERWARDS: run `tools/generate_datatables.py`, then the editor step for
the DataTable assets.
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
    POSITIVES,
    RulingError,
    _Plan,
    _rows_where,
    enchantment_key,
    take_out_rows,
)
from apply_war_skill_enchantments_batch1_2026_12_09 import _flat, _less_damage  # noqa: E402
from generate_datatables import LOOK_COLUMN  # noqa: E402

#: The sheet's column of the mark, counted from 1 as openpyxl does, its header and what it holds.
LOOK = LOOK_COLUMN + 1
LOOK_HEADER = "Waits For Its Look"
LOOK_MARK = "yes"

#: The pool ids of the rows below whose look is in the game: their mark comes off. Empty until the first one is.
LOOK_IS_IN_THE_GAME: frozenset[str] = frozenset()

SKILL_ENCHANTMENTS = (
    # Two seconds, where Reaping Arc's row of the same shape has one.
    SkillEnchantment(
        "VOI-GS-H-1",
        "Within 2 seconds after your movement skill ends, Erasure sweeps a full circle around you",
        4, "Item.Weapon.Greatsword, Element.Void, Slot.Heavy",
        ((*_flat("melee_arc_full_circle", 1),
          ("Condition", "seconds_after_movement_skill_ends"), ("Condition Value", 2)),)),
    SkillEnchantment(
        "VOI-DAG-M-1",
        "Each enemy Slip Out kills adds 3 meters to the run, up to 28 meters",
        3, "Item.Weapon.Dagger, Element.Void, Slot.Movement",
        (_flat("charge_extends_per_kill_metres", 3),)),
    SkillEnchantment(
        "VOI-SPR-H-1",
        "Lance of Nothing turns at its end and comes back to you, striking everything again and still counting the "
        "enemies it has struck",
        2, "Item.Weapon.Spear, Element.Void, Slot.Heavy",
        (_flat("shape_returns", 1),)),
    SkillEnchantment(
        "VOI-SPR-S-1",
        "Anchor takes hold of the farthest enemy within 14 meters instead of the first, passing over the others",
        4, "Item.Weapon.Spear, Element.Void, Slot.Special",
        (_flat("projectile_hooks_furthest", 1),)),
    SkillEnchantment(
        "VOI-FST-M-1",
        "After landing, Pounce leaps on to the nearest enemy within 8 meters, up to 2 more times. Each landing deals 30% "
        "less damage than the first",
        2, "Item.Weapon.Fist, Element.Void, Slot.Movement",
        (_flat("movement_leap_chain_reach_metres", 8), _flat("movement_leap_chain_leaps", 2))),
    SkillEnchantment(
        "VOI-FST-S-1",
        "Rip Away tears out an eye: the enemy goes mad for 3 seconds and attacks whatever is nearest to it. A Boss does "
        "not go mad",
        3, "Item.Weapon.Fist, Element.Void, Slot.Special",
        (_flat("madness_chance", 100),)),
    # THE ELEVEN THAT DRAG. A stat that is 1 is on or off. Two rows of a hole's reach and speed are scoped to two skills.
    SkillEnchantment(
        "VOI-GS-U-1",
        "Collapse leaves a hole at your feet for 4 seconds that draws every enemy within 8 meters toward it at 2 "
        "meters a second",
        3, "Item.Weapon.Greatsword, Element.Void, Slot.Ultimate",
        (_flat("leaves_a_hole_seconds", 4),
         _flat("hole_draws_within_metres", 8),
         _flat("hole_draws_metres_per_second", 2))),
    SkillEnchantment(
        "VOI-GS-S-1",
        "Dark Star drags enemies to its own center instead of toward you",
        4, "Item.Weapon.Greatsword, Element.Void, Slot.Special",
        (_flat("pulls_to_where_it_bursts", 1),)),
    SkillEnchantment(
        "VOI-GS-S-2",
        "Dark Star hangs at its point for 3 seconds before it bursts, and draws every enemy within 5 meters "
        "toward it at 1.5 meters a second",
        2, "Item.Weapon.Greatsword, Element.Void, Slot.Special",
        (_flat("hangs_before_it_bursts_seconds", 3),
         _flat("hole_draws_within_metres", 5),
         _flat("hole_draws_metres_per_second", 1.5))),
    SkillEnchantment(
        "VOI-SPR-M-1",
        "Vanishing Point drags the enemies it strikes to where you arrive, not to where you left",
        4, "Item.Weapon.Spear, Element.Void, Slot.Movement",
        (_flat("pulls_to_its_arrival", 1),)),
    SkillEnchantment(
        "VOI-FST-H-2",
        "Beckon also drags every splintered enemy within 10 meters 2 meters closer to you",
        3, "Item.Weapon.Fist, Element.Void, Slot.Heavy",
        (_flat("strike_drags_the_splintered_within_metres", 10), _flat("strike_drags_the_splintered_metres", 2))),
    SkillEnchantment(
        "VOI-FST-U-1",
        "Swallow reaches up to 8 meters: the enemy is dragged to you, then struck. A Boss is struck where it stands",
        3, "Item.Weapon.Fist, Element.Void, Slot.Ultimate",
        (_flat("strike_drags_its_target_from_metres", 8),)),
    SkillEnchantment(
        "VOI-STF-H-1",
        "Crush first drags every enemy within 5 meters to its point, but deals 20% less damage",
        3, "Item.Weapon.Staff, Element.Void, Slot.Heavy",
        (_flat("projectile_drags_first_within_metres", 5), *_less_damage(20))),
    SkillEnchantment(
        "VOI-WHP-U-1",
        "Many Arms comes out of a point up to 10 meters away and drags everything there, not to you",
        3, "Item.Weapon.Whip, Element.Void, Slot.Ultimate",
        (_flat("strike_cast_at_aim_metres", 10),)),
    SkillEnchantment(
        "VOI-WHP-S-1",
        "The arms of Snatch bring what they seize to your feet instead of to the point",
        4, "Item.Weapon.Whip, Element.Void, Slot.Special",
        (_flat("pulls_to_its_user", 1),)),
    SkillEnchantment(
        "VOI-HAM-P-1",
        "When Weight ends, every enemy within 6 meters is dragged to your feet and knocked down for 1 second",
        3, "Item.Weapon.Warhammer, Element.Void, Slot.Support",
        (_flat("buff_end_drags_within_metres", 6), _flat("buff_end_knocks_down_seconds", 1))),
    SkillEnchantment(
        "VOI-HAM-S-1",
        "Dent's ground slopes inward: enemies in it are drawn to its middle at 1 meter a second",
        4, "Item.Weapon.Warhammer, Element.Void, Slot.Special",
        (_flat("ground_draws_metres_per_second", 1),)),
)

#: Every row this script writes, in the order it writes them.
ALL_ENCHANTMENTS = SKILL_ENCHANTMENTS


def _marks(book, plan: _Plan) -> None:
    """Plan column M: its header, and each row's mark or none. Runs after `_enchantments`, whose planned rows it reads."""
    unknown = LOOK_IS_IN_THE_GAME - {each.pool_id for each in ALL_ENCHANTMENTS}
    if unknown:
        raise RulingError(f"LOOK_IS_IN_THE_GAME names {sorted(unknown)}, which this script does not write")
    sheet = book["Enchantments"]
    planned = {value: row for on, row, column, value in plan.writes if on is sheet and column == POSITIVES}
    plan.cell(sheet, 1, LOOK, LOOK_HEADER, "Enchantments column M header")
    for each in ALL_ENCHANTMENTS:
        row = planned[each.sentence] if each.sentence in planned else _rows_where(sheet, POSITIVES, each.sentence)[0]
        where = f"Enchantments {each.pool_id} {LOOK_HEADER}"
        seen = each.pool_id in LOOK_IS_IN_THE_GAME
        if seen and sheet.cell(row, LOOK).value == LOOK_MARK:
            plan.writes.append((sheet, row, LOOK, None))
            plan.report.append(f"{where}: {LOOK_MARK!r} -> empty, its look is in the game")
        else:
            plan.cell(sheet, row, LOOK, None if seen else LOOK_MARK, where)


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, ALL_ENCHANTMENTS)
    _marks(book, plan)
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
    """Put a workbook back as it stood before this script, for tests: its rows, their marks and, when no mark is left,
    the marks' header. A copy missing the rows is refused."""
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantments"]
    keys = {each.key for each in ALL_ENCHANTMENTS}
    before = [row for row in range(2, sheet.max_row + 1) if isinstance(sheet.cell(row, POSITIVES).value, str)
              and enchantment_key("Positive", sheet.cell(row, POSITIVES).value) in keys]
    take_out_rows(path, [(each.key, len(each.effects)) for each in ALL_ENCHANTMENTS], "them")
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantments"]
    for row in before:
        sheet.cell(row, LOOK).value = None
    if all(sheet.cell(row, LOOK).value is None for row in range(2, sheet.max_row + 1)):
        sheet.cell(1, LOOK).value = None
    book.save(path)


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
