"""Say in the design workbook that Thorns of Glass, Beguiling and Funeral Pyre answer hits only.

    python tools/apply_answers_hits_only_2026_12_16.py
    python tools/apply_answers_hits_only_2026_12_16.py --check

THE OWNER'S RULING OF 2026-12-16 for Thorns of Glass, chosen as "Hits only": "Your attacks and skills set it off.
Auras, burns, poison and other damage-over-time effects don't." The coordinating session ruled the same day, under the
owner's consistency rule ("Players shouldn't have to test and figure out every little thing"), that the rule holds for
every effect that answers being struck, so Beguiling's charm and Funeral Pyre answer hits only too. The engine reads it
in `UCataclysmVitalAttributeSet`, through `UCataclysmSkillEffects::IsAnAurasPulse` and the damage over time mark.

THREE CELLS OF THE ENEMY MODIFIERS SHEET CHANGE, one per modifier, each in its Cataclysm's column. Each sentence now
ends with the same words, "Auras and damage over time do not set it off.", so a player reads one rule three times:
- Thorns of Glass (Generic): the coordinating session's approved sentence, "with an attack or a skill" added.
- Beguiling (Demonic): it said "When taking damage from a player", which a burn tick is, and is now "When hit by a
  player's attack or skill".
- Funeral Pyre (Death): it already said "when hit"; only the closing sentence is added.

IDEMPOTENT AND REFUSING, as the earlier dated scripts are: a cell holding its new sentence is left alone, one holding
its old sentence is replaced, and a cell holding anything else is refused with nothing saved. AFTER SAVING, IT READS THE
WORKBOOK BACK and refuses unless every new sentence is there. `--check` writes nothing and exits 1 when anything would
be written. It changes no other cell.

NOT IN `tools/tests/enchantment_scripts_in_order.py`: that list holds the scripts that append enchantment rows, and this
one appends none.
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
from apply_skill_enchantments_2026_12_04 import RulingError, _headers  # noqa: E402

ENEMY_MODIFIERS = "Enemy Modifiers"

#: The closing sentence every one of the three now carries.
HITS_ONLY = "Auras and damage over time do not set it off."


class Cell(NamedTuple):
    column: str
    name: str
    old: str
    new: str


CELLS = (
    Cell("Generic Modifiers", "Thorns of Glass",
         "Thorns of Glass: Strikes back at whatever hits it, at most once per its own attack interval, for its own "
         "attack damage.",
         "Thorns of Glass: Strikes back at whatever hits it with an attack or a skill, at most once per its own attack "
         "interval, for its own attack damage. " + HITS_ONLY),
    Cell("Demonic Modifiers", "Beguiling",
         "Beguiling: When taking damage from a player, charm them for 2 seconds. Players cannot deal direct damage to "
         "you while charmed.",
         "Beguiling: When hit by a player's attack or skill, charm them for 2 seconds. Players cannot deal direct "
         "damage to you while charmed. " + HITS_ONLY),
    Cell("Death Modifiers", "Funeral Pyre",
         "Funeral Pyre: Summon deadly bone pyres when hit that explode if not destroyed quickly.",
         "Funeral Pyre: Summon deadly bone pyres when hit that explode if not destroyed quickly. " + HITS_ONLY),
)


def _where(sheet, cell: Cell) -> tuple[int, int]:
    """The one row of the cell's column naming its modifier, holding the old or the new sentence; refused otherwise."""
    column = _headers(sheet).get(cell.column)
    if column is None:
        raise RulingError(f"{ENEMY_MODIFIERS} has no {cell.column!r} column. Nothing was written")
    found = [row for row in range(2, sheet.max_row + 1)
             if str(sheet.cell(row, column).value or "").startswith(cell.name + ":")]
    if len(found) != 1:
        raise RulingError(f"{ENEMY_MODIFIERS}/{cell.column}: {len(found)} cells name {cell.name}. Nothing was written")
    current = sheet.cell(found[0], column).value
    if current not in (cell.old, cell.new):
        raise RulingError(f"{ENEMY_MODIFIERS}/{cell.column} row {found[0]} is {current!r}, neither the old sentence "
                          "nor the new one. Nothing was written")
    return found[0], column


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the sentences; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    sheet = book[ENEMY_MODIFIERS]
    places = [(cell, *_where(sheet, cell)) for cell in CELLS]
    report = []
    pending = []
    for cell, row, column in places:
        where = f"{ENEMY_MODIFIERS}/{cell.column} row {row}"
        if sheet.cell(row, column).value == cell.new:
            report.append(f"{where}: {cell.name} already holds the new sentence; left alone")
        else:
            report.append(f"{where}: {cell.name} -> {cell.new!r}")
            pending.append((cell, row, column))
    if not pending:
        return report + ["everything is already written; nothing written"]
    if check_only:
        return report + [f"{len(pending)} cell(s) would be written; nothing written (--check)"]
    for cell, row, column in pending:
        sheet.cell(row, column).value = cell.new
    book.save(path)
    # READ BACK: a fresh load of the saved file must hold every new sentence.
    again = openpyxl.load_workbook(path)[ENEMY_MODIFIERS]
    for cell, row, column in places:
        if again.cell(row, column).value != cell.new:
            raise RulingError(f"read back after saving, {ENEMY_MODIFIERS}/{cell.column} row {row} does not hold "
                              f"{cell.name}'s new sentence")
    return report + [f"{len(pending)} cell(s) written, and read back"]


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before this script, for tests. A copy not holding every new sentence is
    refused."""
    book = openpyxl.load_workbook(path)
    sheet = book[ENEMY_MODIFIERS]
    places = [(cell, *_where(sheet, cell)) for cell in CELLS]
    for cell, row, column in places:
        if sheet.cell(row, column).value != cell.new:
            raise RulingError(f"{ENEMY_MODIFIERS}/{cell.column} row {row} does not hold {cell.name}'s new sentence; "
                              "cannot take it out")
    for cell, row, column in places:
        sheet.cell(row, column).value = cell.old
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
