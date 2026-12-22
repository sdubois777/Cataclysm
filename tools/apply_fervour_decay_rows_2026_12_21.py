"""Make the two Fervour decay enchantments reach every class's decay of Fervour, not the Ravager's alone.

    python tools/apply_fervour_decay_rows_2026_12_21.py              # apply, then regenerate the CSVs
    python tools/apply_fervour_decay_rows_2026_12_21.py --check      # write nothing; exit 1 if anything is pending

THE GAME HAS FIVE KINDS OF FERVOUR DECAY, each a rate of its own, and each of the two enchantments named only the first:

    fervour_decay_per_second                 the Ravager's 5 a second, once no enemy has been near for 3 seconds
    fervour_decay_out_of_combat_per_second   the Bulwark's 5 and the Berserker's 10, out of combat
    fervour_kill_decay_per_second            the Soul Collector's 5 and the Shadow's 10, from 4 seconds after a kill
    fervour_move_decay_per_second            the Singularity's 5, from 4 seconds after it moved an enemy or hit a Boss
    fervour_hunger_decay_per_second          The Maw's 2, all the time in a dungeon, which its tree calls hunger

So "Your Fervour decays twice as fast" cost the other classes nothing, and "Your Fervour does not decay out of combat"
gave them nothing. Each enchantment now has one row for each rate. THE FOURTH CAME LATER THE SAME DAY, with the
Singularity's tree, when the rows for the first three were in the workbook already, so an enchantment holding exactly
those three is given the fourth. THE FIFTH CAME ON 2026-12-22 with The Maw's tree, whose starting node says "Hunger is a
decay of Fervour", and one holding exactly those four is given the fifth.

THE REMOVAL HOLDS ONLY OUT OF COMBAT, by the condition `out_of_combat` on every row but the second. The Ravager's row
had no condition, so it stopped that decay during a fight as well, which the sentence does not say. Ruled by the
coordinating session on 2026-12-21, on the owner's rule of 2026-12-16 that a player finds nothing out by testing: one
sentence, one meaning for every class. The second row has no condition, because the decay it removes runs only out of
combat (`FCataclysmWarFervour::OutOfCombatDecayStep`).

"TWICE AS FAST" DOES NOT COUNT TWICE for a character with two kinds of decay: each rate drains on its own and is doubled
once.

THE NEW ROWS GO DIRECTLY UNDER THE OLD ONES, so every other row keeps its order, and `enchantment_scripts_in_order.py`,
which lists the scripts that append rows, does not list this one. IDEMPOTENT AND REFUSING: an enchantment already holding
the new rows is left alone, one holding exactly its old rows is rewritten, and anything else is refused with nothing saved.
AFTER SAVING, IT READS THE WORKBOOK BACK: the two enchantments hold the new rows, and every other row of every sheet is
what it was.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys
from typing import NamedTuple

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"

sys.path.insert(0, str(REPO_ROOT / "tools"))

from apply_skill_enchantments_2026_12_04 import RulingError, _headers, _rows_where, enchantment_key  # noqa: E402

SHEET = "Enchantment Effects"

#: Every rate at which a class loses Fervour by itself, the Ravager's first, as the game names them:
#: `UCataclysmFervour::DecayPerSecondStat`, `FCataclysmWarFervour::OutOfCombatDecayPerSecondStat`,
#: `UCataclysmFervour::KillDecayPerSecondStat`, `UCataclysmFervour::MoveDecayPerSecondStat` and
#: `UCataclysmFervour::HungerDecayPerSecondStat`.
DECAY_RATES = ("fervour_decay_per_second", "fervour_decay_out_of_combat_per_second", "fervour_kill_decay_per_second",
               "fervour_move_decay_per_second", "fervour_hunger_decay_per_second")


class Enchantment(NamedTuple):
    kind: str
    sentence: str
    #: What a row holds besides its name, its words and its stat: its one row before, the first rate's, and its rows
    #: after, one for each rate in the order of `DECAY_RATES`.
    before: dict[str, object]
    after: tuple[dict[str, object], ...]

    @property
    def key(self) -> str:
        return enchantment_key(self.kind, self.sentence)

    def _row(self, rate: str, cells: dict[str, object]) -> dict[str, object]:
        return {"Enchantment": self.key, "Effect": self.sentence, "Stat": rate, **cells}

    @property
    def old_states(self) -> tuple[list[dict[str, object]], ...]:
        """What it held before: the first rate's row alone, then the first three rates' rows, then the first four's."""
        return [self._row(DECAY_RATES[0], self.before)], self.new_rows[:3], self.new_rows[:4]

    @property
    def new_rows(self) -> list[dict[str, object]]:
        return [self._row(rate, cells) for rate, cells in zip(DECAY_RATES, self.after, strict=True)]


REMOVED = {"Value Kind": "removed", "Value Low": 1}
REMOVED_OUT_OF_COMBAT = {**REMOVED, "Condition": "out_of_combat"}
DOUBLED = {"Value Kind": "more", "Value Low": 100, "Value High": 100}

ENCHANTMENTS = (
    Enchantment("Positive", "Your Fervour does not decay out of combat", before=REMOVED,
                after=(REMOVED_OUT_OF_COMBAT, REMOVED) + (REMOVED_OUT_OF_COMBAT,) * 3),
    Enchantment("Negative", "Your Fervour decays twice as fast", before=DOUBLED, after=(DOUBLED,) * len(DECAY_RATES)),
)


def _held(sheet, row: int) -> dict[str, object]:
    """The row's cells that hold something, by the sheet's header."""
    return {name: sheet.cell(row, column).value for name, column in _headers(sheet).items()
            if sheet.cell(row, column).value not in (None, "")}


def _pending(book) -> list[Enchantment]:
    """The enchantments still holding old rows; one holding neither its old rows nor its new ones is refused."""
    sheet = book[SHEET]
    pending = []
    for each in ENCHANTMENTS:
        held = [_held(sheet, row) for row in _rows_where(sheet, _headers(sheet)["Enchantment"], each.key)]
        if held in each.old_states:
            pending.append(each)
        elif held != each.new_rows:
            raise RulingError(f"{SHEET}: {each.key} holds {held}, neither its old rows nor its new ones. Nothing was "
                              "written")
    return pending


def _everything_else(book) -> dict[str, list[tuple]]:
    """Every row of every sheet that holds something, less the two enchantments' own effect rows."""
    keys = {each.key for each in ENCHANTMENTS}
    return {sheet.title: [row for row in sheet.iter_rows(values_only=True)
                          if any(value is not None for value in row) and not (sheet.title == SHEET and row[0] in keys)]
            for sheet in book.worksheets}


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the rows; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    pending = _pending(book)
    if not pending:
        return ["everything is already written; nothing written"]
    sheet = book[SHEET]
    headers = _headers(sheet)
    report = [f"{each.key}: {len(_rows_where(sheet, headers['Enchantment'], each.key))} row(s) become "
              f"{len(each.new_rows)}" for each in pending]
    if check_only:
        return report + [f"{len(pending)} enchantment(s) would be written; nothing written (--check)"]
    before = _everything_else(book)
    for each in pending:
        old = _rows_where(sheet, headers["Enchantment"], each.key)
        if old != list(range(old[0], old[0] + len(old))):
            raise RulingError(f"{SHEET}: the rows of {each.key} are {old}, not one under the other. Nothing was written")
        sheet.insert_rows(old[-1] + 1, len(each.new_rows) - len(old))
        for row, cells in enumerate(each.new_rows, old[0]):
            for name, column in headers.items():
                sheet.cell(row, column).value = cells.get(name)
    book.save(path)
    again = openpyxl.load_workbook(path)
    if _pending(again) or _everything_else(again) != before:
        raise RulingError("read back after saving, the workbook is not the old one with only these rows changed; "
                          "restore it from git")
    return report + [f"{len(pending)} enchantment(s) written and read back, and no other row changed"]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 if anything would be written")
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--no-generate", action="store_true", help="write the rows without regenerating the CSVs")
    args = parser.parse_args(argv)
    try:
        report = apply(args.workbook, check_only=args.check)
    except RulingError as error:
        print(error, file=sys.stderr)
        return 2
    print("\n".join(report))
    if args.check:
        return 1 if report[-1].endswith("(--check)") else 0
    if args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
