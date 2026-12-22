"""Write in the design workbook that an aura reserves a percentage of maximum mana, 25% at skill level 1.

    python tools/apply_aura_percentage_2026_12_21.py
    python tools/apply_aura_percentage_2026_12_21.py --check

THE OWNER, 2026-12-02, issue #3021: "Aura abilities should change to be a % of your maximum mana I think". The figure
of 25% at skill level 1, and the enchantment's new sentence word for word, are the coordinating session's rulings of
2026-12-21. Until then an aura reserved a flat 50. `docs/DECISIONS.md` has the record.

SEVEN CELLS CHANGE, IN THREE ROWS, AND ONE MORE BELOW:

* Skill Slots, the Aura: `Mana Reserved` 50 -> 25, and the `Note`, which says it is a percentage.
* Enchantments: "Each aura you hold reserves 5-15 less mana" -> "Each aura you hold reserves 2.5%-7.5% less of your
  maximum mana". The points were a tenth to three tenths of 50; the percentage points are the same share of 25.
* Enchantment Effects, the same enchantment: its row name, its sentence, and its two values.

AND ONE CELL THAT IS NOT ABOUT AURAS, because the workbook cannot be merged and one session at a time saves it: the
Dungeon Modifiers sheet's Void Parasite now ends "but these are rare: this modifier puts only one on each floor." The
coordinating session gave the sentence word for word on 2026-12-21, for the session building the Void dungeons.

THE ROW NAME CHANGES WITH THE SENTENCE, so `FCataclysmEnchantmentRenames::Aliases()` and
`tools/tests/enchantment_row_names.txt` hold the pair, and a saved item keeps its enchantment and where in the range it
rolled.

EACH ROW IS FOUND BY WHAT IT HOLDS AND NEVER BY A ROW NUMBER. IDEMPOTENT AND REFUSING: a cell holding the new value is
left alone, one holding the old value is written, and one holding anything else is refused with nothing saved. After
saving, the workbook is read back and refused unless those cells, and no others, changed. `--check` writes nothing and
exits 1 when anything would be written.

`take_out` IS FOR TESTS: the scripts written before this one are held to files without it
(`tools/tests/without_the_aura_reservation.py`). Afterwards the CSVs need `python tools/generate_datatables.py`, and the
DataTable assets the editor step `python tools/run_editor_python.py tools/generate_datatable_assets.py`.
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

OLD_SENTENCE = "Each aura you hold reserves 5-15 less mana"
NEW_SENTENCE = "Each aura you hold reserves 2.5%-7.5% less of your maximum mana"
OLD_ROW = "Positive_Each_aura_you_hold_reserves_5_15_less_mana"
NEW_ROW = "Positive_Each_aura_you_hold_reserves_2_5_7_5_less_of_yo"

_NOTE = ("Persistent and toggled; while on it reserves this {} at skill level 1, lowered by the skill's level. "
         "Switching it on costs nothing. Its damage is per second rather than per use, and it is what an aura stating "
         "damage is typically worth: an aura whose row states none deals none.")
OLD_NOTE = _NOTE.format("much maximum mana")
NEW_NOTE = _NOTE.format("percentage of maximum mana")


_PARASITE = ("Every enemy you kill has a chance to spawn a parasitic voidling. If the voidling reaches you, it will attach "
             "to you and siphon your power, reducing your damage, resistances, and movement speed. The voidling can be "
             'removed by standing in a "light" zone, but these are rare')
OLD_PARASITE = _PARASITE + "."
NEW_PARASITE = _PARASITE + ": this modifier puts only one on each floor."


class Edit(NamedTuple):
    sheet: str
    #: The row is the one whose `key_column` holds either of these.
    key_column: str
    keys: tuple[str, ...]
    column: str
    old: object
    new: object


_ENCHANTMENT = ("Enchantment Effects", "Enchantment", (OLD_ROW, NEW_ROW))
EDITS = (
    Edit("Skill Slots", "Slot", ("Aura",), "Mana Reserved", 50, 25),
    Edit("Skill Slots", "Slot", ("Aura",), "Note", OLD_NOTE, NEW_NOTE),
    Edit("Enchantments", "Positives", (OLD_SENTENCE, NEW_SENTENCE), "Positives", OLD_SENTENCE, NEW_SENTENCE),
    Edit(*_ENCHANTMENT, "Enchantment", OLD_ROW, NEW_ROW),
    Edit(*_ENCHANTMENT, "Effect", OLD_SENTENCE, NEW_SENTENCE),
    Edit(*_ENCHANTMENT, "Value Low", 5, 2.5),
    Edit(*_ENCHANTMENT, "Value High", 15, 7.5),
    Edit("Dungeon Modifiers", "Modifier Name", ("Void Parasite",), "Description", OLD_PARASITE, NEW_PARASITE),
)


def _find(book, edit: Edit):
    """The one cell `edit` names. A sheet with no such row, or with two, is refused."""
    sheet = book[edit.sheet]
    header: dict[str, int] = {}
    for index, cell in enumerate(sheet[1]):
        # THE FIRST OF TWO COLUMNS WITH ONE NAME: the Enchantments sheet repeats Type and Weight for its negatives.
        header.setdefault(str(cell.value), index)
    for name in (edit.key_column, edit.column):
        if name not in header:
            raise RulingError(f"{edit.sheet} has no column {name!r}; nothing saved")
    rows = [row for row in sheet.iter_rows(min_row=2) if row[header[edit.key_column]].value in edit.keys]
    if len(rows) != 1:
        raise RulingError(f"{edit.sheet}: {len(rows)} rows hold one of {edit.keys} and not one; nothing saved")
    return rows[0][header[edit.column]]


def _snapshot(book) -> dict:
    return {(sheet.title, cell.coordinate): cell.value
            for sheet in book.worksheets for row in sheet.iter_rows() for cell in row if cell.value is not None}


def _change(path: pathlib.Path, edits, check_only: bool) -> list[str]:
    book = openpyxl.load_workbook(path)
    before = _snapshot(book)
    # EVERY CELL IS FOUND BEFORE ANY IS WRITTEN, because the effect row's key is itself one of the cells.
    found = [(edit, _find(book, edit)) for edit in edits]
    report, to_write = [], []
    for edit, cell in found:
        where = f"{edit.sheet}!{cell.coordinate} ({edit.column})"
        if cell.value == edit.new:
            report.append(f"{where}: already {edit.new!r}; left alone")
        elif cell.value == edit.old:
            report.append(f"{where}: {edit.old!r} -> {edit.new!r}")
            to_write.append((edit, cell))
        else:
            raise RulingError(f"{where} holds {cell.value!r}, neither {edit.old!r} nor {edit.new!r}; nothing saved")
    if not to_write:
        return report + ["everything is already written; nothing written"]
    if check_only:
        return report + [f"{len(to_write)} cell(s) would be written; nothing written (--check)"]
    intended = dict(before)
    for edit, cell in to_write:
        cell.value = edit.new
        intended[(edit.sheet, cell.coordinate)] = edit.new
    book.save(path)
    if _snapshot(openpyxl.load_workbook(path)) != intended:
        raise RulingError(f"read back after saving, {path} does not hold those cells and no other change")
    return report + [f"{len(to_write)} cell(s) written and read back; no other cell changed"]


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the ruling; return the report. The last line says whether anything was or would be written."""
    return _change(path, EDITS, check_only)


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before this script, for tests. A copy not holding all of it is refused."""
    if apply(path, check_only=True)[-1] != "everything is already written; nothing written":
        raise RulingError(f"{path} does not hold everything this script writes; cannot take it out")
    _change(path, [edit._replace(old=edit.new, new=edit.old) for edit in EDITS], check_only=False)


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
