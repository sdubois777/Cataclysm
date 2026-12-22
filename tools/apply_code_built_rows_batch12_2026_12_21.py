"""Write fourteen skill enchantments' rows, and four area tag rows, into the design workbook.

    python tools/apply_code_built_rows_batch12_2026_12_21.py
    python tools/apply_code_built_rows_batch12_2026_12_21.py --check

Twelve were built in code on 2026-12-21, one for each weapon skill of War, Death and Demonic that had no enchantment an
item could roll: Slipstream, Vesselstep, The Gathering, Whisper of Madness, Phalanx Stance, Pale Rider, Ashen Edge, Hex
of Cinders, Blood Frenzy, Cold Blood, Exhume and Grim Reach. Two were built in code earlier and never given a row: Shield
Charge's turning walk (2026-12-09) and Smoke Bomb's throw (2026-12-10).

WHAT EACH ROW IS, read rather than chosen: the sentence and the weight are the pool row's own ("Wt"); the stat, the
value and the scope are the ones the `docs/DECISIONS.md` entry of each records. No condition. Eleven are one flat effect
each. Shield Charge's second is `skill_range` 40 increased, which makes its 10 metres the sentence's 14. Blood Frenzy's
is an action, `roll_skill_ailments` on `skill_use`, whose Event Value is its radius in metres. Exhume's are three: a
second Reaper, both at 40% `more` less health and damage, and one more Reaper to share what one would reserve.

AND FOUR ROWS FOR ENCHANTMENTS ALREADY ON THE SHEET (`AREA_TAG_ROWS`, issue #3265): Snare Line's, Gut Wire's, Quench's and
Flaying Lash's each make the skill strike an area, so each gains a row that changes the skill's tags and nothing else,
adding `Type.AOE.PointBlank`. The scripts that wrote those four leave such a row out of their own count
(`effect_rows_of` in `apply_skill_enchantments_2026_12_04.py`).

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
from apply_plough_plunge_swing_2026_12_13 import _increased  # noqa: E402
from apply_skill_enchantments_2026_12_04 import (  # noqa: E402
    RulingError,
    _headers,
    _Plan,
    _row_after_the_last,
    _rows_where,
    enchantment_key,
    take_out_rows,
)
from apply_war_skill_enchantments_batch1_2026_12_09 import _action, _flat  # noqa: E402

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "DEM-DAG-P-2",
        "While Slipstream lasts, every hit you land in the 1 second after a movement skill counts as from behind",
        2, "Item.Weapon.Dagger, Element.Demonic, Slot.Support",
        (_flat("buff_rear_hits_after_moving_seconds", 1),)),
    SkillEnchantment(
        "DEM-STF-M-6",
        "Vesselstep's burning ground follows the creature you traded with for its 4 seconds",
        4, "Item.Weapon.Staff, Element.Demonic, Slot.Movement",
        (_flat("swap_ground_follows_partner", 1),)),
    SkillEnchantment(
        "DEM-WHP-U-2",
        "The Gathering gathers the heap at the aimed point up to 12 meters away instead of at your feet",
        3, "Item.Weapon.Whip, Element.Demonic, Slot.Ultimate",
        (_flat("gathers_at_aim_within_metres", 12),)),
    SkillEnchantment(
        "DEM-WND-S-1",
        "Madness spreads: every 2 seconds it passes from a mad enemy to one more enemy within 4 meters, up to 3",
        1, "Item.Weapon.Wand, Element.Demonic, Slot.Special",
        (_flat("debuff_passes_to_more_enemies", 3),)),
    SkillEnchantment(
        "WAR-SPR-P-1",
        "Your Phalanx Stance makes every gadget within 10 meters fire at every enemy in its range at once",
        2, "Item.Weapon.Spear, Element.War, Slot.Support",
        (_flat("buff_gadgets_volley_metres", 10),)),
    SkillEnchantment(
        "DTH-SPR-U-2",
        "Each enemy your Pale Rider kills adds 2 meters to the charge, up to 28 meters",
        2, "Item.Weapon.Spear, Element.Death, Slot.Ultimate",
        (_flat("charge_extends_per_kill_metres", 2),)),
    SkillEnchantment(
        "WAR-DAG-P-4",
        "Your Smoke Bomb is thrown up to 10 metres and you blink into the cloud",
        3, "Item.Weapon.Dagger, Element.War, Slot.Support",
        (_flat("buff_ground_thrown_metres", 10),)),
    SkillEnchantment(
        "WAR-SHD-M-6",
        "Your Shield Charge turns to follow your aim as it runs, up to 90 degrees in all, and runs 14 meters",
        2, "Item.Weapon.Shield, Element.War, Slot.Movement",
        (_flat("charge_turn_degrees", 90), _increased("skill_range", 40))),
    SkillEnchantment(
        "DEM-SW-P-1",
        "While Ashen Edge lasts, every third hit you land on a burning enemy consumes its fire for 50% more damage",
        2, "Item.Weapon.Sword, Element.Demonic, Slot.Support",
        (_flat("buff_third_burning_hit_consumes_more_percent", 50),)),
    SkillEnchantment(
        "DEM-WND-P-6",
        "Each burn tick on a hexed enemy splashes 20% of its damage to enemies within 3 meters",
        2, "Item.Weapon.Wand, Element.Demonic, Slot.Support",
        (_flat("debuff_burn_ticks_splash_percent", 20),)),
    # EVENT VALUE IS THE RADIUS, the skill's own 15 metres, so the row reaches the enemies the buff then counts.
    SkillEnchantment(
        "WAR-GAX-P-1",
        "Casting Blood Frenzy rolls 100% bleed chance on every enemy within 15 metres",
        2, "Item.Weapon.Greataxe, Element.War, Slot.Support",
        (_action("roll_skill_ailments", "skill_use", 100, event_value=15, ailment="Bleed"),)),
    SkillEnchantment(
        "DTH-SW-P-4",
        "While Cold Blood lasts your kills give no Fervour; instead each adds 1 second to Cold Blood, up to 12 seconds",
        3, "Item.Weapon.Sword, Element.Death, Slot.Support",
        (_flat("buff_kills_add_seconds_not_fervour", 1),)),
    # THE THIRD EFFECT IS WHAT "FOR THE FERVOUR OF ONE" SAYS: one more Reaper shares what one would reserve.
    SkillEnchantment(
        "DTH-GAX-U-3",
        "Exhume raises 2 Bone Reapers for the Fervour of one, each with 40% less health and damage",
        2, "Item.Weapon.Greataxe, Element.Death, Slot.Ultimate",
        (_flat("shape_count", 1),
         (("Stat", "summon_health_and_damage"), ("Value Kind", "more"), ("Value Low", -40), ("Value High", -40)),
         _flat("summon_reserve_shared_with", 1))),
    SkillEnchantment(
        "DTH-SPR-P-4",
        "When Grim Reach ends, your grip slides back: for 5 seconds your attacks reach 2 meters less and are 40% "
        "faster",
        3, "Item.Weapon.Spear, Element.Death, Slot.Support",
        (_flat("buff_end_quick_short_grip_seconds", 5),)),
)

#: Every row this script writes, in the order it writes them.
ALL_ENCHANTMENTS = SKILL_ENCHANTMENTS

#: What each of the four rows below adds to its skill's tags.
AREA_TAG = "Type.AOE.PointBlank"

#: Four enchantments already on the sheet: the pool ID, the sentence, and the skill's three tags. Issue #3265.
AREA_TAG_ROWS = (
    ("WAR-WHP-S-1", "Your Snare Line seizes every enemy within 4 meters, all 360 degrees round it, and drags them all "
     "to the trap", "Item.Weapon.Whip, Element.War, Slot.Special"),
    ("WAR-DAG-H-7", "Your Gut Wire cuts every enemy within 1 meter of the enemy that sets it off, not only that one",
     "Item.Weapon.Dagger, Element.War, Slot.Heavy"),
    ("DEM-SW-H-5", "Quench cuts a full circle around you, but deals 20% less damage",
     "Item.Weapon.Sword, Element.Demonic, Slot.Heavy"),
    ("WAR-WHP-H-2", "Your Flaying Lash cracks through every enemy in a 6 meter, 60 degree fan",
     "Item.Weapon.Whip, Element.War, Slot.Heavy"),
)


def _tag_rows_of(sheet, sentence: str) -> list[int]:
    """The rows of the enchantment with this sentence that add tags. One with no effect row at all is refused."""
    headers = _headers(sheet)
    key = enchantment_key("Positive", sentence)
    rows = _rows_where(sheet, headers["Enchantment"], key)
    if not rows:
        raise RulingError(f"Enchantment Effects: no row holds {key}. Nothing was written")
    return [row for row in rows if sheet.cell(row, headers["Adds Tags"]).value not in (None, "")]


def _area_tags(book, plan: _Plan) -> None:
    """Plan the four tag rows, after every row the plan already writes on the sheet."""
    sheet = book["Enchantment Effects"]
    headers = _headers(sheet)
    taken = {row for where, row, _, _ in plan.writes if where is sheet}
    for pool_id, sentence, tags in AREA_TAG_ROWS:
        found = _tag_rows_of(sheet, sentence)
        if len(found) > 1:
            raise RulingError(f"Enchantment Effects: {len(found)} rows of {pool_id} add tags, not 0 or 1. Nothing was "
                              "written")
        row = found[0] if found else _row_after_the_last(sheet, headers["Enchantment"], taken, tuple(headers.values()))
        taken.add(row)
        values = {"Enchantment": enchantment_key("Positive", sentence), "Effect": sentence, "Required Tags": tags,
                  "Adds Tags": AREA_TAG}
        for header, column in headers.items():
            plan.cell(sheet, row, column, values.get(header), f"Enchantment Effects {pool_id} area tag {header}")


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, ALL_ENCHANTMENTS)
    _effects(book, plan, ALL_ENCHANTMENTS)
    _area_tags(book, plan)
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
    """Put a workbook back as it stood before this script, for tests. A copy missing the rows is refused.

    The four tag rows first, by their enchantment and the tag they add; then the fourteen."""
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantment Effects"]
    gone = [row for _, sentence, _ in AREA_TAG_ROWS for row in _tag_rows_of(sheet, sentence)]
    if len(gone) != len(AREA_TAG_ROWS):
        raise RulingError(f"Enchantment Effects: {len(gone)} of the four tag rows stand; cannot take them out")
    for row in sorted(gone, reverse=True):
        sheet.delete_rows(row)
    book.save(path)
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
