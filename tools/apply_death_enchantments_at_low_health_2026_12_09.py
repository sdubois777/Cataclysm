"""Write issue #3201 into the design workbook: four enchantments that acted at the player's death act at a health line.

    python tools/apply_death_enchantments_at_low_health_2026_12_09.py
    python tools/apply_death_enchantments_at_low_health_2026_12_09.py --check

THE OWNER, 2026-12-06: "Any enchantment that says something along the lines of "when you die..." needs to be changed
to things like, "when you get hit" or "when you drop below x%hp" or something like that". The coordinating session
proposed four sentences and the owner chose "Yes, use these (Recommended)". On 2026-12-09 the owner said "do 3201" and,
of what "all your buffs are removed" covers, "time self buffs too".

THE COORDINATING SESSION ADDED A TRIGGER COOLDOWN OF 60 SECONDS to all four on 2026-12-09, under the owner's
delegation of unstated numbers: a death happens once a life and a health line can be crossed every few seconds. Each
sentence states it as Archon's Aegis states its own, a bracket after the sentence: "(1 minute cd)".

    Traps and gadgets  "When you die, all your active traps and gadgets immediately trigger simultaneously"
                    -> "When your health falls below 25%, all your active traps and gadgets immediately trigger.
                        (1 minute cd)"
    DoTs               "When you die, all active DoTs on nearby enemies instantly deal their remaining damage"
                    -> "When your health falls below 25%, all damage-over-time effects on nearby enemies instantly deal
                        their remaining damage. (1 minute cd)"
    Enemies healed     "On death all nearby enemies are healed for 10%-20% of their maximum HP"
                    -> "When your health falls below 50%, nearby enemies are healed for 10-20% of their maximum health.
                        (1 minute cd)"
    Buffs removed      "When you die all your buffs are removed"
                    -> "When your health falls below 50%, all your buffs are removed. (1 minute cd)"

THE TAGS. Each of the four carried `Trigger.OnDeath`, which no longer says what triggers it. Each takes
`Trigger.LowLife` in its place, the tag 19 rows on a low health line already carry, and keeps its other tags in their
order. A tag is in the cell three columns right of the sentence: "Column 4" for a positive, "Tags" for a negative.

THE EFFECT ROWS. Each of the five (the traps and gadgets enchantment has two) moves from `player_death` to
`health_falls_below`, with its line in Event Value, as the existing `health_falls_below` rows state theirs, and 60 in
Trigger Cooldown. The buffs row stops being the stat `auras_end_at_death` and becomes the action `end_buffs`, valued
100 as a cleanse is, a value the game does not read. Every row name changes with its sentence, because a row name is
built from the first 48 characters; the Enchantment column of each effect row is the new name.

A REWORD, SO EACH CELL MUST HOLD THE OLD VALUE OR THE NEW ONE. The old value is written over, the new one is left
alone, and anything else is refused and nothing is saved. AFTER SAVING, IT READS THE WORKBOOK BACK and plans again,
and refuses unless that plan writes nothing. `--check` writes nothing and exits 1 when anything would be written; exit
2 is a refusal. `take_out` puts a copy back as it was, for tests.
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

from apply_skill_enchantments_2026_12_04 import (  # noqa: E402
    RulingError,
    _headers,
    enchantment_key,
)

#: How many columns right of its sentence an enchantment's tags are, on either side of the sheet.
TAGS_OFFSET = 3

#: The seconds each of the four waits between firings, and its words.
TRIGGER_COOLDOWN = 60
COOLDOWN_WORDS = " (1 minute cd)"


@dataclass(frozen=True)
class Reword:
    """One enchantment: its kind, the column its sentence is in, its line, its two sentences and its two tag lists."""

    kind: str
    column: str
    line: int
    before: str
    after: str
    tags_before: str

    @property
    def tags_after(self) -> str:
        return self.tags_before.replace("Trigger.OnDeath", "Trigger.LowLife")

    @property
    def key_before(self) -> str:
        return enchantment_key(self.kind, self.before)

    @property
    def key_after(self) -> str:
        return enchantment_key(self.kind, self.after)


TRAPS = Reword(
    "Positive", "Positives", 25,
    "When you die, all your active traps and gadgets immediately trigger simultaneously",
    "When your health falls below 25%, all your active traps and gadgets immediately trigger." + COOLDOWN_WORDS,
    "Trigger.OnDeath, Type.Trap, Type.Deployable")
DOTS = Reword(
    "Positive", "Positives", 25,
    "When you die, all active DoTs on nearby enemies instantly deal their remaining damage",
    "When your health falls below 25%, all damage-over-time effects on nearby enemies instantly deal their remaining "
    "damage." + COOLDOWN_WORDS,
    "Trigger.OnDeath, Keyword.DoT.Generic, Type.AOE.PointBlank")
HEALED = Reword(
    "Negative", "Negatives", 50,
    "On death all nearby enemies are healed for 10%-20% of their maximum HP",
    "When your health falls below 50%, nearby enemies are healed for 10-20% of their maximum health." + COOLDOWN_WORDS,
    "Trigger.OnDeath")
BUFFS = Reword(
    "Negative", "Negatives", 50,
    "When you die all your buffs are removed",
    "When your health falls below 50%, all your buffs are removed." + COOLDOWN_WORDS,
    "Trigger.OnDeath, Type.Buff")

REWORDS = (TRAPS, DOTS, HEALED, BUFFS)

#: The action that ends the wearer's running self buffs and auras, as the engine names it
#: (`UCataclysmAbilitySystemComponent::EndBuffsAction`).
END_BUFFS_ACTION = "end_buffs"


@dataclass(frozen=True)
class EffectRow:
    """One effect row: its enchantment, the action that tells it from its sibling, and every cell it changes."""

    reword: Reword
    #: The Action cell before the change, which finds the row; None for the buffs row, its enchantment's only row.
    action: str | None
    #: (header, before, after); None is an empty cell.
    cells: tuple[tuple[str, object, object], ...]


def _moved(reword: Reword, event_before: str | None = "player_death") -> tuple[tuple[str, object, object], ...]:
    """The cells every one of the five changes: its name, its words, its event, its line and its wait. The buffs
    row was a stat and had no event."""
    return (("Enchantment", reword.key_before, reword.key_after),
            ("Effect", reword.before, reword.after),
            ("Action Event", event_before, "health_falls_below"),
            ("Event Value", None, reword.line),
            ("Trigger Cooldown", None, TRIGGER_COOLDOWN))


EFFECT_ROWS = (
    EffectRow(TRAPS, "gadgets_cast_now", _moved(TRAPS)),
    EffectRow(TRAPS, "trigger_traps_nearby", _moved(TRAPS)),
    EffectRow(DOTS, "dot_remaining_nearby", _moved(DOTS)),
    EffectRow(HEALED, "heal_nearby_enemies", _moved(HEALED)),
    EffectRow(BUFFS, None, _moved(BUFFS, event_before=None) + (
        ("Stat", "auras_end_at_death", None),
        ("Value Kind", "flat", None),
        ("Value Low", 1, 100),
        ("Value High", 1, 100),
        ("Action", None, END_BUFFS_ACTION))),
)


def _empty(value: object) -> object:
    return None if value == "" else value


class _Plan:
    """The writes a run would make, collected before any is made, and the report."""

    def __init__(self) -> None:
        self.writes: list[tuple[object, int, int, object]] = []
        self.report: list[str] = []

    def reword(self, sheet, row: int, column: int, before: object, after: object, where: str) -> None:
        current = _empty(sheet.cell(row, column).value)
        if current == after:
            self.report.append(f"{where}: already {after!r}; left alone")
        elif current == before:
            self.writes.append((sheet, row, column, after))
            self.report.append(f"{where}: {before!r} -> {after!r}")
        else:
            raise RulingError(f"{where} is {current!r}, neither {before!r} nor {after!r}. Nothing was written")


def _one_row(sheet, where: str, matches) -> int:
    found = [row for row in range(2, sheet.max_row + 1) if matches(row)]
    if len(found) != 1:
        raise RulingError(f"{where}: {len(found)} rows match; expected exactly one. Nothing was written")
    return found[0]


def _plan(book, backwards: bool = False) -> _Plan:
    """Every write, forwards (the ruling) or backwards (`take_out`)."""
    plan = _Plan()
    sheet = book["Enchantments"]
    headers = _headers(sheet)
    for each in REWORDS:
        before, after = (each.after, each.before) if backwards else (each.before, each.after)
        column = headers[each.column]
        row = _one_row(sheet, f"Enchantments {each.column} {each.before!r}",
                       lambda r, c=column, b=before, a=after: sheet.cell(r, c).value in (b, a))
        plan.reword(sheet, row, column, before, after, f"Enchantments row {row} {each.column}")
        tags_before, tags_after = (each.tags_after, each.tags_before) if backwards else (each.tags_before,
                                                                                            each.tags_after)
        plan.reword(sheet, row, column + TAGS_OFFSET, tags_before, tags_after,
                    f"Enchantments row {row} {each.column} tags")
    effects = book["Enchantment Effects"]
    headers = _headers(effects)
    key, action = headers["Enchantment"], headers["Action"]
    for each in EFFECT_ROWS:
        names = (each.reword.key_before, each.reword.key_after)
        actions = (each.action,) if each.action else (None, END_BUFFS_ACTION)
        row = _one_row(effects, f"Enchantment Effects {each.reword.key_before} {each.action or '(no action)'}",
                       lambda r, names=names, actions=actions: effects.cell(r, key).value in names
                       and _empty(effects.cell(r, action).value) in actions)
        for header, before, after in each.cells:
            if backwards:
                before, after = after, before
            plan.reword(effects, row, headers[header], before, after, f"Enchantment Effects row {row} {header}")
    return plan


def _write(path: pathlib.Path, backwards: bool, check_only: bool) -> list[str]:
    book = openpyxl.load_workbook(path)
    plan = _plan(book, backwards)
    if plan.writes and not check_only:
        for sheet, row, column, value in plan.writes:
            sheet.cell(row, column).value = value
        book.save(path)
        # READ BACK: a fresh load of the saved file must need nothing more.
        again = _plan(openpyxl.load_workbook(path), backwards)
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


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the four; return the report. The last line says whether anything was or would be written."""
    return _write(path, backwards=False, check_only=check_only)


def take_out(path: pathlib.Path) -> list[str]:
    """Put a workbook back as it stood before the four, for tests. A copy holding anything else is refused, and so is
    one that does not hold the four, as the other scripts' `take_out` refuses a copy missing what it takes out."""
    if not _plan(openpyxl.load_workbook(path), backwards=True).writes:
        raise RulingError(f"{path.name} does not hold the four; cannot take them out")
    return _write(path, backwards=True, check_only=False)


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
