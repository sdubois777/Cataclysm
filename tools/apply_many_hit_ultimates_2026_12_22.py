"""Write the new damage of the Ultimates that keep their user from attacking into the design workbook.

    python tools/apply_many_hit_ultimates_2026_12_22.py              # write the cells
    python tools/apply_many_hit_ultimates_2026_12_22.py --check      # write nothing; exit 1 if anything is pending

THE OWNER, 2026-12-21, "Yes, all four", to the page on Ultimates that strike many times: an Ultimate that keeps its user
from attacking until it ends deals 450% weapon damage for every second it lasts to an enemy that takes every strike, and
costs what one hit of 400% over its reach costs, plus half its ground. `docs/DECISIONS.md`, 2026-12-22, has the record.
Many Arms was written under the ruling and is not here.

WEAPON SKILLS, TEN ROWS: Damage Percent, Mana Cost, Cooldown and Skill Description, and the Whole Weight's Shape Params,
whose `MaxDamagePercent` keeps its ratio to the blow (500 / 350 of 1,350 is 1,928.6, written as 1,930). Worldbreaker's
mana and cooldown stay.

TWO ENCHANTMENTS LET THEIR USER ATTACK MEANWHILE, so each deals about one hit's 400% in all and says so:
    WAR-WHP-U-6  Whirlwind of Steel left as a storm: "but its lashes deal 78% less damage", with a second effect row
                 (9 lashes x 200% x 0.22 = 396%). It is inserted under the first.
    WAR-HAM-U-3  Worldbreaker that no longer holds you: 60% less damage where it was 30% (675% x 0.4 = 270%; it was
                 400% x 0.7 = 280%).
Both keep their row names, which are built from the first 48 characters of the sentence. The scripts that first wrote them
(`apply_code_built_rows_batch11_2026_12_20.py`, `apply_code_built_rows_batch2_2026_12_14.py`) hold the new sentences too,
because their tests check that the repository's workbook holds what they write.

EACH ROW IS FOUND BY WHAT IT HOLDS AND NEVER BY A ROW NUMBER. IDEMPOTENT AND REFUSING: a cell holding the new value is
left alone, one holding the old value is written, and one holding anything else is refused with nothing saved. After
saving, the workbook is read back and refused unless those cells and that row, and nothing else, changed.

`take_out` IS FOR TESTS. Afterwards the CSVs need `python tools/generate_datatables.py`, and the DataTable assets the
editor step `python tools/run_editor_python.py tools/generate_datatable_assets.py`.
"""

from __future__ import annotations

import argparse
import pathlib
import sys
from typing import NamedTuple

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
sys.path.insert(0, str(REPO_ROOT / "tools"))
from apply_skill_enchantments_2026_12_04 import RulingError  # noqa: E402

DONE = "everything is already written; nothing written"
NOTHING_ELSE = "You can use only movement skills and auras until it ends."
NOBODY_LEFT = ("You can use only movement skills and auras until it ends, but when no enemy is left within reach you can "
               "use any skill, and the first one you use ends it.")


class Skill(NamedTuple):
    name: str
    #: (before, after) each. `None` before is an empty cell, which took the slot's 400%.
    damage: tuple[float | None, float]
    mana: tuple[float, float]
    cooldown: tuple[float, float]
    sentence: tuple[str, str]
    params: tuple[str, str] | None = None


_WEIGHT_PARAMS = ("Radius=9; Angle=180; Burn=1; ChargeTime=3; MoreDamagePer=8; ScalingSource=HitTaken; "
                  "MaxDamagePercent={}; ChargeBreaksOn=Death; HoldForbids=Acting, Healing")
_WEIGHT = ("Raise the greatsword and hold it for 3 seconds. You cannot move, act or be healed, and every hit you take "
           "during the wind-up adds 8% more damage to what follows, to a maximum of {}. The blow lands for {} weapon "
           "damage in a 9 meter arc and sets alight everything it touches. If you are killed during the wind-up, nothing "
           "lands at all.")
_RIDER = ("Ride as Death rides. You charge 14 meters in 1.5 seconds and nothing turns you aside: everything in your path is "
          "run through for {}% weapon damage and Crippled, moving and attacking 50% slower for 4 seconds. Every enemy it "
          "kills gives you 5 Fervour.")

SKILLS = (
    Skill("Everywhere at Once", (30, 140), (68, 75), (12, 12), (
        "For 4 seconds you are nowhere long enough to be hit. You flicker between every enemy within 10 meters, striking "
        "each from behind as you arrive for 30% weapon damage and setting them alight. Nothing can touch you between "
        "arrivals.",
        "For 4 seconds you are nowhere long enough to be hit. You flicker between the enemies you can see within 10 "
        "meters, 13 times in 4 seconds and more often with a higher attack speed, striking each from behind as you arrive "
        "for 140% weapon damage and setting it alight. When they are dead you go on to new ones within 10 meters. Nothing "
        "can touch you until it ends. " + NOBODY_LEFT)),
    Skill("Danse Macabre", (30, 140), (68, 75), (12, 12), (
        "Dance with death for 4 seconds. You flicker between every enemy within 10 meters, striking each from behind for "
        "30% weapon damage as you arrive, and nothing can touch you between arrivals. Every enemy that dies during the "
        "dance gives you 5 Fervour and adds half a second to it, up to 8 seconds in all.",
        "Dance with death for 4 seconds. You flicker between the enemies you can see within 10 meters, 13 times in 4 "
        "seconds and more often with a higher attack speed, striking each from behind for 140% weapon damage as you "
        "arrive. Nothing can touch you until it ends. Every enemy that dies during the dance gives you 5 Fervour and adds "
        "half a second to it, up to 8 seconds in all. " + NOBODY_LEFT)),
    Skill("Bladestorm", (57.14, 195), (112, 113), (15, 15), (
        "Channel to spin in a ferocious whirlwind of steel, striking all enemies within melee range repeatedly. Each "
        "strike applies bleed and removes 20% of the target's armor for 6 seconds, up to 100%.",
        "Spin in a ferocious whirlwind of steel, striking every enemy within 3 meters 7 times in 3 seconds, and more often "
        "with a higher attack speed, for 195% weapon damage a strike. Each strike applies bleed and removes 20% of the "
        "target's armor for 6 seconds, up to 100%. " + NOTHING_ELSE)),
    Skill("Annihilator", (57.14, 150), (262, 150), (35, 20), (
        "Spin continuously for 3 seconds dealing rapid hits to all enemies within melee range. Each revolution applies "
        "bleed and reduces enemy armor by 5%. The final hit at the end of the spin deals 300% weapon damage to all "
        "affected enemies.",
        "Spin and strike every enemy within 3.5 meters 7 times in 3 seconds, and more often with a higher attack speed, "
        "for 150% weapon damage a strike. Each strike applies bleed and removes 5% of the target's armor for 6 seconds, "
        "with no limit. At the end a closing blow of 300% weapon damage lands on everything still within 3.5 meters. "
        + NOTHING_ELSE)),
    Skill("Pyroclasm", (57.14, 150), (273, 178), (36.4, 23.8), (
        "Spin continuously for 3 seconds, dealing rapid hits to all enemies within melee range and flinging molten debris "
        "outward. Every enemy hit is set alight, and the ground within 5 meters is left burning for 8 seconds. The final "
        "hit at the end of the spin deals 300% weapon damage to all affected enemies.",
        "Spin and strike every enemy within 3.5 meters 7 times in 3 seconds, and more often with a higher attack speed, "
        "for 150% weapon damage a strike. Every enemy hit is set alight, and the ground within 5 meters is left burning "
        "for 8 seconds. At the end a closing blow of 300% weapon damage lands on everything still within 3.5 meters. "
        + NOTHING_ELSE)),
    Skill("Whirlwind of Steel", (None, 200), (300, 188), (40, 25), (
        "Spin your whip in a frenzy for 4 seconds, creating a zone of lashing cuts up to 7 meters around you. Every enemy "
        "in range is struck repeatedly, each hit applying bleed. Enemies in the zone are Crippled by 30%.",
        "Spin your whip in a frenzy, lashing every enemy within 7 meters of you 9 times in 4 seconds, and more often with a "
        "higher attack speed, for 200% weapon damage a lash. Each lash applies bleed and Cripples by 30% for 1 second. "
        + NOTHING_ELSE)),
    Skill("Pandemic", (None, 150), (300, 178), (40, 23.8), (
        "Flail through the crowd for 3 seconds, striking everything within 4 meters again and again and poisoning all of "
        "it. The ground within 6 meters is fouled for 8 seconds, and a closing blow of 300% of your weapon's damage lands "
        "on everything still in reach.",
        "Flail through the crowd, striking everything within 4 meters 7 times in 3 seconds, and more often with a higher "
        "attack speed, for 150% weapon damage a strike and poisoning all of it. The ground within 6 meters is fouled for 8 "
        "seconds, and at the end a closing blow of 300% weapon damage lands on everything still within 4 meters. "
        + NOTHING_ELSE)),
    Skill("The Whole Weight", (350, 1350), (115, 131), (15.3, 17.5),
          (_WEIGHT.format("500%", "350%"), _WEIGHT.format("1930%", "1350%")),
          (_WEIGHT_PARAMS.format(500), _WEIGHT_PARAMS.format(1930))),
    Skill("Worldbreaker", (None, 675), (300, 300), (40, 40), (
        "Channel for 1.5 seconds then bring your hammer down with world-ending force at a target location up to 8 meters "
        "away. The impact deals catastrophic damage in a 8 meter radius, instantly shattering the armor of all enemies "
        "hit, knocking them down for 3 seconds, and creating a persistent fissure that deals damage per second for 10 "
        "seconds.",
        "Channel for 1.5 seconds then bring your hammer down with world-ending force at a target location up to 8 meters "
        "away. The impact deals 675% weapon damage in an 8 meter radius, instantly shattering the armor of all enemies "
        "hit, knocking them down for 3 seconds, and creating a persistent fissure that deals damage per second for 10 "
        "seconds.")),
    Skill("Pale Rider", (300, 675), (84, 113), (12, 15), (_RIDER.format(300), _RIDER.format(675))),
)

STORM_ROW = "Positive_Your_Whirlwind_of_Steel_is_left_as_a_7_meter_sto"
OLD_STORM = ("Your Whirlwind of Steel is left as a 7 meter storm where you cast it for 4 seconds, and you act freely "
             "meanwhile")
NEW_STORM = OLD_STORM + ", but its lashes deal 78% less damage"
STORM_LESS = -78
STORM_TAGS = "Item.Weapon.Whip, Element.War, Slot.Ultimate"
BREAKER_ROW = "Positive_Your_Worldbreaker_no_longer_holds_you_but_its_b"
_BREAKER = "Your Worldbreaker no longer holds you, but its blast deals {}% less damage"
OLD_BREAKER, NEW_BREAKER = _BREAKER.format(30), _BREAKER.format(60)


class Edit(NamedTuple):
    sheet: str
    #: The row is the one whose cells hold these: (column, the values accepted) each.
    where: tuple[tuple[str, tuple[object, ...]], ...]
    column: str
    old: object
    new: object


def _edits() -> tuple[Edit, ...]:
    edits = []
    for each in SKILLS:
        where = (("Skill Name", (each.name,)),)
        pairs = (("Damage Percent", each.damage), ("Mana Cost", each.mana), ("Cooldown", each.cooldown),
                 ("Skill Description", each.sentence), ("Shape Params", each.params))
        edits += [Edit("Weapon Skills", where, column, *pair) for column, pair in pairs if pair and pair[0] != pair[1]]
    for old, new in ((OLD_STORM, NEW_STORM), (OLD_BREAKER, NEW_BREAKER)):
        edits.append(Edit("Enchantments", (("Positives", (old, new)),), "Positives", old, new))
    effects = "Enchantment Effects"
    edits.append(Edit(effects, (("Enchantment", (STORM_ROW,)), ("Stat", ("strike_spin_left_where_cast",))), "Effect",
                      OLD_STORM, NEW_STORM))
    for stat in ("cast_delay_does_not_hold", "attack_damage"):
        edits.append(Edit(effects, (("Enchantment", (BREAKER_ROW,)), ("Stat", (stat,))), "Effect", OLD_BREAKER, NEW_BREAKER))
    for column in ("Value Low", "Value High"):
        edits.append(Edit(effects, (("Enchantment", (BREAKER_ROW,)), ("Stat", ("attack_damage",))), column, -30, -60))
    return tuple(edits)


EDITS = _edits()
#: The storm's second effect row, by column.
STORM_LESS_ROW = {"Enchantment": STORM_ROW, "Effect": NEW_STORM, "Stat": "attack_damage", "Value Kind": "more",
                  "Value Low": STORM_LESS, "Value High": STORM_LESS, "Required Tags": STORM_TAGS}


def _header(sheet) -> dict[str, int]:
    """Each column's number. THE FIRST OF TWO WITH ONE NAME: the Enchantments sheet repeats some for its negatives."""
    header: dict[str, int] = {}
    for cell in sheet[1]:
        header.setdefault(str(cell.value), cell.column)
    return header


def _rows(sheet, where) -> list[int]:
    header = _header(sheet)
    missing = [column for column, _ in where if column not in header]
    if missing:
        raise RulingError(f"{sheet.title} has no column {missing}; nothing saved")
    return [row for row in range(2, sheet.max_row + 1)
            if all(sheet.cell(row, header[column]).value in values for column, values in where)]


def _find(book, edit: Edit):
    """The one cell `edit` names. A sheet with no such row, or with two, is refused."""
    sheet = book[edit.sheet]
    rows = _rows(sheet, edit.where)
    header = _header(sheet)
    if len(rows) != 1 or edit.column not in header:
        raise RulingError(f"{edit.sheet}: {len(rows)} rows hold {edit.where} and not one, or it has no column "
                          f"{edit.column!r}; nothing saved")
    return sheet.cell(rows[0], header[edit.column])


def _contents(book) -> dict[str, list[tuple]]:
    """Every sheet's rows, without the empty cells at a row's end."""
    contents = {}
    for sheet in book.worksheets:
        rows = [list(row) for row in sheet.iter_rows(values_only=True)]
        for row in rows:
            while row and row[-1] is None:
                row.pop()
        contents[sheet.title] = [tuple(row) for row in rows]
    return contents


def _storm_row(book) -> int | None:
    """The row of the storm's second effect, or None when it is not there. One that is not this script's is refused."""
    sheet = book["Enchantment Effects"]
    header = _header(sheet)
    rows = _rows(sheet, (("Enchantment", (STORM_ROW,)),))
    second = [row for row in rows if sheet.cell(row, header["Stat"]).value != "strike_spin_left_where_cast"]
    if not second:
        return None
    held = {column: sheet.cell(second[0], number).value for column, number in header.items()
            if sheet.cell(second[0], number).value is not None}
    if len(second) != 1 or held != STORM_LESS_ROW:
        raise RulingError(f"Enchantment Effects holds other rows of {STORM_ROW} than this script writes; nothing saved")
    return second[0]


def _write_edits(book, edits) -> tuple[list[str], int]:
    """Write every cell still holding its old value; return the report and how many were written. Refused before the first
    is written when any holds a third value."""
    found = [(edit, _find(book, edit)) for edit in edits]
    report, to_write = [], []
    for edit, cell in found:
        where = f"{edit.sheet}!{cell.coordinate} ({edit.where[0][1][0]}, {edit.column})"
        if cell.value == edit.new:
            continue
        if cell.value != edit.old:
            raise RulingError(f"{where} holds {cell.value!r}, neither {edit.old!r} nor {edit.new!r}; nothing saved")
        report.append(f"{where}: {edit.old!r} -> {edit.new!r}")
        to_write.append((edit, cell))
    for edit, cell in to_write:
        cell.value = edit.new
    return report, len(to_write)


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the ruling; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    missing_row = _storm_row(book) is None
    report, count = _write_edits(book, EDITS)
    if missing_row:
        sheet = book["Enchantment Effects"]
        at = _rows(sheet, (("Enchantment", (STORM_ROW,)),))[0] + 1
        sheet.insert_rows(at)
        for column, value in STORM_LESS_ROW.items():
            sheet.cell(at, _header(sheet)[column]).value = value
        report.append(f"Enchantment Effects row {at} is new: {STORM_ROW}, attack_damage more {STORM_LESS}")
    if not count and not missing_row:
        return [*report, DONE]
    if check_only:
        return [*report, f"{count} cell(s) and {int(missing_row)} row would be written; nothing written (--check)"]
    intended = _contents(book)
    book.save(path)
    if _contents(openpyxl.load_workbook(path)) != intended:
        raise RulingError(f"read back after saving, {path} does not hold what was written")
    return [*report, f"{count} cell(s) and {int(missing_row)} row written and read back"]


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before this script, for tests. A copy not holding all of it is refused."""
    if apply(path, check_only=True)[-1] != DONE:
        raise RulingError(f"{path} does not hold everything this script writes; cannot take it out")
    book = openpyxl.load_workbook(path)
    book["Enchantment Effects"].delete_rows(_storm_row(book))
    _write_edits(book, [edit._replace(old=edit.new, new=edit.old) for edit in EDITS])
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
