"""Write Death's batch 3 and War's batch 2 of code-built skill enchantments into the design workbook, so an item can
roll them.

    python tools/apply_code_built_rows_batch4_2026_12_14.py
    python tools/apply_code_built_rows_batch4_2026_12_14.py --check

Each of these was built in the game with no workbook row: Death's batch 3 in #3367, War's batch 2 (session C's second
batch) in #3365 earlier the same day. Each Status cell in `docs/Skill_Enchantments.md` said "CODE BUILT 2026-12-14 as `<stat>`;
its workbook row waits". This script writes the rows, and the cells become BUILT in the same change. The coordinating
session asked for both batches in one branch on 2026-12-14.

The rows are the ones the two 2026-12-14 entries of `docs/DECISIONS.md` list under "For session A, the rows to write":
flat effects, no action and no condition, scoped by the skill's three tags, at the pool's weight.

| Pool ID | Skill | The stat, flat | Value | What the value is |
|---|---|---|---|---|
| DTH-GAX-M-5 | Open Grave | `movement_returns_within_seconds` | 6 | "Within 6 seconds" |
| DTH-XB-M-3 | Parting Shot | `movement_leaps_backward` | 1 | A switch |
| DTH-STF-H-3 | Marrow Lance | `projectile_splinters_at_end`; `projectile_splinter_damage` | 5; 40 | "5 shards", "40% of its damage" |
| DTH-FST-S-2 | Nightshade | `projectile_break_bounces`; `projectile_break_bounce_metres` | 2-3; 4 | "2-3 times", "4 meters each" |
| DTH-FST-M-1 | Severing Rush | `movement_rushes_while_held`; `movement_rush_metres` | 3; 6 | "3 times", "6 meters" |
| WAR-XB-U-1 | Artillery Barrage | `projectile_rack_follows_aim_metres_per_second` | 4 | "4 metres per second" |
| WAR-XB-U-3 | Artillery Barrage | `projectile_rack_bursts_twice_percent` | 50 | "for 50% damage" |
| WAR-FST-H-4 | Haymaker | `strike_knockback_toward_aim_degrees` | 90 | "up to 90 degrees off" |
| WAR-DAG-U-7 | Death by a Thousand Cuts | `buff_ring_on_aimed_enemy_metres` | 8 | "within 8 metres" |
| WAR-GS-U-3 | Warlord's Decree | `strike_cast_at_aim_metres` | 10 | "up to 10 meters away" |

DTH-FST-M-1'S SENTENCE IS THE RULED REWORD, verbatim from #3367's entry: the pool's "before its cooldown starts"
described nothing the game does, because the cooldown starts at the press. The pool line carries the same sentence.

NIGHTSHADE'S "2-3" IS A RANGE ON A COUNT. An item rolls it as exactly 2 or exactly 3 (`EnchantmentValue` rolls only
values written at the range's own precision), and `UCataclysmProjectileSkill::BreakBouncesWithRows` rounds the stat
to a whole number, so the vial bounces 2 or 3 times as stated.

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN. THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`:
weapon, element and slot; each reaches exactly one skill row.

IDEMPOTENT AND REFUSING, as the earlier scripts are, whose planners this script uses: a cell already holding the new
value is left alone, an empty one is written, and one holding anything else is refused and nothing is saved. AFTER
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
OPEN_GRAVE = "Item.Weapon.Greataxe, Element.Death, Slot.Movement"
PARTING_SHOT = "Item.Weapon.Crossbow, Element.Death, Slot.Movement"
MARROW_LANCE = "Item.Weapon.Staff, Element.Death, Slot.Heavy"
NIGHTSHADE = "Item.Weapon.Fist, Element.Death, Slot.Special"
SEVERING_RUSH = "Item.Weapon.Fist, Element.Death, Slot.Movement"
ARTILLERY_BARRAGE = "Item.Weapon.Crossbow, Element.War, Slot.Ultimate"
HAYMAKER = "Item.Weapon.Fist, Element.War, Slot.Heavy"
DEATH_BY_A_THOUSAND_CUTS = "Item.Weapon.Dagger, Element.War, Slot.Ultimate"
WARLORDS_DECREE = "Item.Weapon.Greatsword, Element.War, Slot.Ultimate"

SKILL_ENCHANTMENTS = (
    # DEATH'S BATCH 3, #3367.
    SkillEnchantment(
        "DTH-GAX-M-5",
        "Within 6 seconds you may cast Open Grave again to leap back to where you started, leaving the pit behind", 3,
        OPEN_GRAVE, (_flat("movement_returns_within_seconds", 6),)),
    SkillEnchantment(
        "DTH-XB-M-3",
        "Parting Shot leaps backward, away from where you aim, and looses its bolt at the nearest enemy to where you "
        "left", 3,
        PARTING_SHOT, (_flat("movement_leaps_backward", 1),)),
    SkillEnchantment(
        "DTH-STF-H-3", "Your Marrow Lance splinters where it ends into 5 shards in a fan, each dealing 40% of its damage",
        2, MARROW_LANCE, (_flat("projectile_splinters_at_end", 5), _flat("projectile_splinter_damage", 40))),
    SkillEnchantment(
        "DTH-FST-S-2",
        "Nightshade's vial bounces on from where it breaks 2-3 times, 4 meters each toward the nearest enemy, breaking "
        "again each time", 2,
        NIGHTSHADE, (_flat("projectile_break_bounces", 2, 3), _flat("projectile_break_bounce_metres", 4))),
    SkillEnchantment(
        "DTH-FST-M-1",
        "Hold Severing Rush to rush 3 times in a row, each 6 meters toward where you aim; letting go ends it early", 1,
        SEVERING_RUSH, (_flat("movement_rushes_while_held", 3), _flat("movement_rush_metres", 6))),
    # WAR'S BATCH 2, #3365.
    SkillEnchantment(
        "WAR-XB-U-1",
        "Your Artillery Barrage follows your aim while it falls, moving toward the cursor at 4 metres per second", 2,
        ARTILLERY_BARRAGE, (_flat("projectile_rack_follows_aim_metres_per_second", 4),)),
    SkillEnchantment(
        "WAR-XB-U-3",
        "Your Artillery Barrage's bolts lay no mines; instead each bolt bursts twice, the second burst 0.5 seconds "
        "later for 50% damage", 3,
        ARTILLERY_BARRAGE, (_flat("projectile_rack_bursts_twice_percent", 50),)),
    SkillEnchantment(
        "WAR-FST-H-4",
        "Your Haymaker knocks the target toward your cursor instead of straight away from you, up to 90 degrees off", 3,
        HAYMAKER, (_flat("strike_knockback_toward_aim_degrees", 90),)),
    SkillEnchantment(
        "WAR-DAG-U-7",
        "Your Death by a Thousand Cuts lays its ring of mines around the enemy nearest your cursor within 8 metres "
        "instead of around you", 3,
        DEATH_BY_A_THOUSAND_CUTS, (_flat("buff_ring_on_aimed_enemy_metres", 8),)),
    SkillEnchantment(
        "WAR-GS-U-3",
        "Your Warlord's Decree is driven into the ground at a point up to 10 meters away, and its 8 meter strike goes "
        "off around that point when the 1 second wind-up ends", 2,
        WARLORDS_DECREE, (_flat("strike_cast_at_aim_metres", 10),)),
)


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, SKILL_ENCHANTMENTS)
    _effects(book, plan, SKILL_ENCHANTMENTS)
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
