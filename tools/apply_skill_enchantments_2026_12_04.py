"""Write the first five skill-specific enchantments of 2026-12-04 into the design workbook.

    python tools/apply_skill_enchantments_2026_12_04.py
    python tools/apply_skill_enchantments_2026_12_04.py --check

THE FIRST SKILL-SPECIFIC ENCHANTMENTS, issue #2882, from the design pool in `docs/Skill_Enchantments.md`: the owner
said on 2026-12-04 "Yes, do the skill enchantments", and the coordinating session chose these five, each built from
data rows alone (Cavalry Charge, WAR-SPR-M-1, was taken out: its gadgets cannot answer a trap's hit). Each is one new
benefit on the Enchantments sheet and one row on the Enchantment Effects sheet:

  WAR-AXE-U-7  Skull Splitter  a kill has a 25%-50% chance to reset its cooldown
  DEM-SW-M-2   Flashpoint      a kill with its burst, not a burn tick, resets its cooldown
  WAR-WHP-S-1  Snare Line      the trap seizes every enemy within its reach, not one
  DEM-SW-H-1   Quench          cuts twice, the second cut at 60% damage
  WAR-SW-M-1   Lunge           a kill moves you beside the strongest enemy you can see within 10 meters and strikes it; worded to
                               the code by the coordinating session's ruling B of 2026-12-04, as the pool's "dash on
                               to ... within 8 meters" is not what the action does

A SKILL-SPECIFIC ENCHANTMENT IS ONE WHOSE TAGS NAME ONE SKILL: one `Item.Weapon.` tag, one `Element.` tag and one
`Slot.` tag (`UCataclysmDropRoll::EnchantmentScopeOf`). The roll reads those tags to decide which items may roll it and
how often; the effect row's `Required Tags` are the same three, so the row acts on that skill alone.
`tools/tests/test_skill_enchantment_rows.py` holds the two to naming the same skill.

WRITTEN TO SURVIVE A WORKBOOK ANOTHER BRANCH HAS CHANGED SINCE, as `tools/apply_aura_reservation_2026_11_27.py` is:
every row is found by its key -- a benefit's sentence, an effect row's enchantment name -- and a new row goes after the
last row of its list. IDEMPOTENT AND REFUSING: a cell already holding the new value is left alone, an empty one is
written, and one holding anything else is refused and nothing is saved. `--check` writes nothing and exits 1 when
anything would be written. It changes no existing row.
"""

from __future__ import annotations

import argparse
import pathlib
import sys
from dataclasses import dataclass

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

sys.path.insert(0, str(REPO_ROOT / "tools"))

from generate_datatables import row_name  # noqa: E402

#: How many characters of a sentence its row name is built from, as `enchantments` in the generator builds it.
NAME_CHARACTERS = 48


def enchantment_key(kind: str, sentence: str) -> str:
    """The row name the generator gives an enchantment with these words."""
    return row_name(kind, sentence[:NAME_CHARACTERS])


class RulingError(Exception):
    """A cell holds neither nothing nor the new value."""


@dataclass(frozen=True)
class SkillEnchantment:
    """One new benefit and its one effect row."""

    pool_id: str
    sentence: str
    weight: int
    #: The skill's three tags, which are the effect row's Required Tags and the start of the benefit's Tags.
    skill_tags: str
    #: A trigger tag on the benefit's Tags after the skill's three, as "Ranged kills have a 20%-40% chance to refund
    #: the skill cooldown" carries `Trigger.OnKill`; empty for none.
    trigger_tag: str
    #: The effect row's cells by the sheet's header, besides Enchantment, Effect and Required Tags.
    effect: tuple[tuple[str, object], ...]

    @property
    def key(self) -> str:
        return enchantment_key("Positive", self.sentence)

    @property
    def tags(self) -> str:
        return f"{self.skill_tags}, {self.trigger_tag}" if self.trigger_tag else self.skill_tags


SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-AXE-U-7", "Each kill with Skull Splitter has a 25%-50% chance to reset its cooldown", 2,
        "Item.Weapon.Axe, Element.War, Slot.Ultimate", "Trigger.OnKill",
        (("Value Low", 25), ("Value High", 50), ("Action", "cooldown_reset_event_skill"), ("Action Event", "kill"))),
    # A KILL BY THE BURST, NOT BY A BURN TICK: the pool's "with Flashpoint's burst", held by `killing_blow_was_a_hit`,
    # the condition the Soul Collector's keystone uses for "a hit", not damage over time.
    SkillEnchantment(
        "DEM-SW-M-2", "Killing an enemy with Flashpoint's burst resets Flashpoint's cooldown", 2,
        "Item.Weapon.Sword, Element.Demonic, Slot.Movement", "Trigger.OnKill",
        (("Value Low", 100), ("Value High", 100), ("Condition", "killing_blow_was_a_hit"),
         ("Action", "cooldown_reset_event_skill"), ("Action Event", "kill"))),
    # 360 IS THE ROW'S VALUE AND THE SENTENCE STATES IT: a strike given a least arc has no target limit
    # (`CataclysmSkillTemplates.cpp`, `SwingOnce`), and Snare Line's strike is already 4 m all round, so the one-enemy
    # grab becomes the whole group's.
    SkillEnchantment(
        "WAR-WHP-S-1", "Your Snare Line seizes every enemy within 4 meters, all 360 degrees round it, and drags them all "
        "to the trap", 1,
        "Item.Weapon.Whip, Element.War, Slot.Special", "",
        (("Stat", "strike_arc_at_least_degrees"), ("Value Kind", "flat"), ("Value Low", 360), ("Value High", 360))),
    SkillEnchantment(
        "DEM-SW-H-1", "Quench cuts twice: a second cut follows at once for 60% of the damage", 2,
        "Item.Weapon.Sword, Element.Demonic, Slot.Heavy", "",
        (("Value Low", 100), ("Value High", 100), ("Action", "repeat_skill"), ("Action Event", "skill_use"),
         ("Damage Share", 60))),
    # WORDED TO THE CODE, ruling B: the action puts the wearer beside the enemy (`UCataclysmMovement::PlaceBeside`)
    # within its constant 10 m (`StrongestNearReachCm`), the wearer's Deathmark mark first, and strikes it for the row's
    # per cent of weapon damage. 100, the per cent the shipped row on this action carries (Thousand Cuts,
    # `Shadow_capstone_200`).
    SkillEnchantment(
        # "YOU CAN SEE" SINCE 2026-12-21, written by `apply_sight_sentences_2026_12_21.py`.
        "WAR-SW-M-1", "When your Lunge kills, you move beside the strongest enemy you can see within 10 meters (the enemy "
        "Deathmark marked, if you have Deathmark) and strike it for 100% of weapon damage", 1,
        "Item.Weapon.Sword, Element.War, Slot.Movement", "Trigger.OnKill",
        (("Value Low", 100), ("Value High", 100), ("Action", "dash_to_strongest_and_strike"),
         ("Action Event", "kill"))),
)

#: THE SHAPE EVERY ONE TAKES: Generic, rolls up, in no set.
BENEFIT_TYPE = "Generic"


class _Plan:
    """The writes a run would make, collected before any is made, and the report."""

    def __init__(self) -> None:
        self.writes: list[tuple[object, int, int, object]] = []
        self.report: list[str] = []

    def cell(self, sheet, row: int, column: int, after: object, where: str) -> None:
        current = sheet.cell(row, column).value
        if current == after:
            self.report.append(f"{where}: already {after!r}; left alone")
        elif current in (None, ""):
            self.writes.append((sheet, row, column, after))
            self.report.append(f"{where}: -> {after!r}")
        else:
            raise RulingError(f"{where} is {current!r}, neither empty nor {after!r}. Nothing was written")


def _headers(sheet) -> dict[str, int]:
    """Header text to its 1-based column."""
    return {str(cell.value).strip(): cell.column for cell in sheet[1] if cell.value is not None}


def _rows_where(sheet, column: int, key: object) -> list[int]:
    return [row for row in range(2, sheet.max_row + 1) if sheet.cell(row, column).value == key]


def effect_rows_of(sheet, headers: dict[str, int], key: str, effects) -> list[int]:
    """The effect rows of the enchantment `key` that a script writing `effects` wrote: every one, less a row that only
    changes the skill's tags when none of `effects` does.

    A later script may add such a row to an enchantment already on the sheet, as the one for issue #3265 does to four
    (2026-12-21). The script that wrote the enchantment still asks whether its own rows stand, and that one is not its.
    """
    columns = [headers[name] for name in ("Adds Tags", "Removes Tags") if name in headers]
    writes_one = any(dict(effect).get(name) for effect in effects for name in ("Adds Tags", "Removes Tags"))
    return [row for row in _rows_where(sheet, headers["Enchantment"], key)
            if writes_one or all(sheet.cell(row, column).value in (None, "") for column in columns)]


def _row_after_the_last(sheet, column: int, reserved: set[int], empty_columns: tuple[int, ...]) -> int:
    """The first row after the last one holding something in `column`, not already taken by this run.

    `empty_columns` must all be empty in the row chosen: the Enchantments sheet holds two lists side by side, so a row
    past the last benefit may still hold a drawback, and that is fine as long as the benefit's own cells are clear.
    """
    last = max((row for row in range(2, sheet.max_row + 1) if sheet.cell(row, column).value not in (None, "")),
               default=1)
    row = max([last] + sorted(reserved)) + 1
    for each in empty_columns:
        if sheet.cell(row, each).value not in (None, ""):
            raise RulingError(f"{sheet.title} row {row}, after the last of its list, is not empty in column {each}. "
                              "Nothing was written")
    return row


#: THE ENCHANTMENTS SHEET BY POSITION, as the generator reads it: benefits in A to E, the benefit's set in K.
POSITIVES, KIND, WEIGHT, TAGS, ROLLS_DOWN, POSITIVE_SET = 1, 2, 3, 4, 5, 11
#: THE DRAWBACK LIST BESIDE IT: drawbacks in F to J, the drawback's set in L.
NEGATIVE_COLUMNS = (6, 7, 8, 9, 10, 12)


def _enchantments(book, plan: _Plan) -> None:
    sheet = book["Enchantments"]
    taken: set[int] = set()
    for each in SKILL_ENCHANTMENTS:
        found = _rows_where(sheet, POSITIVES, each.sentence)
        if len(found) > 1:
            raise RulingError(f"Enchantments: {len(found)} rows hold {each.sentence!r}. Nothing was written")
        if found:
            row = found[0]
        else:
            row = _row_after_the_last(sheet, POSITIVES, taken,
                                      (POSITIVES, KIND, WEIGHT, TAGS, ROLLS_DOWN, POSITIVE_SET))
            taken.add(row)
        where = f"Enchantments {each.pool_id}"
        plan.cell(sheet, row, POSITIVES, each.sentence, f"{where} sentence")
        plan.cell(sheet, row, KIND, BENEFIT_TYPE, f"{where} type")
        plan.cell(sheet, row, WEIGHT, each.weight, f"{where} weight")
        plan.cell(sheet, row, TAGS, each.tags, f"{where} tags")
        plan.cell(sheet, row, ROLLS_DOWN, None, f"{where} rolls down")
        plan.cell(sheet, row, POSITIVE_SET, None, f"{where} set")


def _effects(book, plan: _Plan) -> None:
    sheet = book["Enchantment Effects"]
    headers = _headers(sheet)
    key = headers["Enchantment"]
    taken: set[int] = set()
    for each in SKILL_ENCHANTMENTS:
        found = effect_rows_of(sheet, headers, each.key, (each.effect,))
        if len(found) > 1:
            raise RulingError(f"Enchantment Effects: {len(found)} rows hold {each.key}, not 1. Nothing was written")
        if found:
            row = found[0]
        else:
            row = _row_after_the_last(sheet, key, taken, tuple(headers.values()))
            taken.add(row)
        values = {"Enchantment": each.key, "Effect": each.sentence, "Required Tags": each.skill_tags, **dict(each.effect)}
        # EVERY OTHER CELL OF THE ROW STAYS EMPTY, checked, so a row another branch half-wrote is refused.
        for header, column in headers.items():
            plan.cell(sheet, row, column, values.get(header), f"Enchantment Effects {each.pool_id} {header}")


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the five; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    plan = _Plan()
    _enchantments(book, plan)
    _effects(book, plan)
    if plan.writes and not check_only:
        for sheet, row, column, value in plan.writes:
            sheet.cell(row, column).value = value
        book.save(path)
    if not plan.writes:
        plan.report.append("everything is already written; nothing written")
    elif check_only:
        plan.report.append(f"{len(plan.writes)} cell(s) would be written; nothing written (--check)")
    else:
        plan.report.append(f"{len(plan.writes)} cell(s) written")
    return plan.report


def take_out_rows(path: pathlib.Path, rows: list[tuple[str, int]], what: str, kind: str = "Positive") -> None:
    """Take benefits and their effect rows out of a workbook, for tests: `rows` holds each benefit's row name and how
    many effect rows it has. Every skill enchantment script's `take_out` calls this.

    `kind="Negative"` takes drawbacks out instead, from columns F to J and their set in L, the generator's drawback
    list (2026-12-18, the first script to write drawbacks).

    BY ROW NAME, NOT BY SENTENCE. A benefit is found where the generator's row name for its sentence is the one given,
    as its effect rows are found by their Enchantment cell. The row name is built from the sentence's first
    48 characters, so a sentence reworded after them, as Shield Bash's was on 2026-12-10, is still found. Until then
    each script found its benefit by the whole sentence, so the edited script could not take out the row it had
    written before the reword.

    A copy that does not hold exactly one benefit of each name, with every effect row, is refused rather than half
    undone; the message ends "cannot take <what> out". The benefits' cells are cleared and the effect rows deleted.
    """
    columns = {"Positive": (POSITIVES, KIND, WEIGHT, TAGS, ROLLS_DOWN, POSITIVE_SET),
               "Negative": NEGATIVE_COLUMNS}[kind]
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantments"]
    for key, _ in rows:
        found = [row for row in range(2, sheet.max_row + 1)
                 if isinstance(sheet.cell(row, columns[0]).value, str)
                 and enchantment_key(kind, sheet.cell(row, columns[0]).value) == key]
        if len(found) != 1:
            raise RulingError(f"Enchantments: {len(found)} rows are named {key}; cannot take {what} out")
        for column in columns:
            sheet.cell(found[0], column).value = None
    effects = book["Enchantment Effects"]
    column = _headers(effects)["Enchantment"]
    gone = []
    for key, count in rows:
        found = _rows_where(effects, column, key)
        if len(found) != count:
            raise RulingError(f"Enchantment Effects: {len(found)} rows hold {key}; cannot take {what} out")
        gone.extend(found)
    for row in sorted(gone, reverse=True):
        effects.delete_rows(row)
    book.save(path)


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before the five, for tests.

    THE SCRIPT READ BACKWARDS. Earlier scripts' tests compare against copies of the workbook with later changes taken
    out (`tools/tests/without_the_war_trees_rows.py` starts from this), because the aura reservation's round trip
    appends rows after the last benefit and effect row, and these five came after it. Every row must hold what this
    script writes, so a copy that does not hold them is refused rather than half undone. The benefits' cells are
    cleared, as the aura reservation's `take_out` clears its own, and the effect rows are deleted. `take_out_rows`
    does it, by row name.
    """
    take_out_rows(path, [(each.key, 1) for each in SKILL_ENCHANTMENTS], "the five")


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
