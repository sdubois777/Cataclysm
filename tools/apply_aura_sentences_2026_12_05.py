"""Correct the last sentence of the three built auras' descriptions in the design workbook, then regenerate.

    python tools/apply_aura_sentences_2026_12_05.py              # apply, then regenerate the CSVs
    python tools/apply_aura_sentences_2026_12_05.py --check      # report, write nothing; exit 1 if work is pending

WHY. Auras reserve part of their caster's maximum mana and drain none, since the owner's choice of 2026-11-27,
"Reserve, don't drain" (issue #2963, `tools/apply_aura_reservation_2026_11_27.py`). The three built auras still
ended their descriptions with "Drains mana per second while active.", which the tooltip shows the player. This
script changes that one sentence, and nothing else, in three cells of the Weapon Skills sheet:

    "Blood and Iron"   (War_All_Aura)       Skill Description
    "Conflagration"    (Demonic_All_Aura)   Skill Description
    "Pall of Ending"   (Death_All_Aura)     Skill Description

    "Drains mana per second while active."  ->  "Reserves part of your maximum mana while active."

THE WORDING IS THE COORDINATING SESSION'S JUDGEMENT of 2026-12-05, open to the owner. It does not state an amount,
because the amount is the slot's (`ManaReservationFor`, repriced by `RepriceAuraReservations`), and it does not
mention that Water to Blood reserves health instead. `docs/DECISIONS.md` records both.

THE FIVE UNBUILT AURAS ARE LEFT ALONE: Exposing Light (Celestial), Miasma (Pestilence), Undertow (Void), Unreason
(Chaos) and Gnawing Want (Famine) still say "Drains mana per second while active.". The owner's scope is Demonic,
War and Death.

KEYED ON CONTENT, NEVER ON A ROW NUMBER. IDEMPOTENT AND REFUSING: a cell already holding the new text is left alone,
one holding the old text is written, and one holding anything else is refused with nothing saved. After saving it
verifies that those cells are the only ones in the workbook that changed.

THE OLDER SCRIPTS ARE HISTORY. `tools/reapply_damage_type_auras_workbook_edit.py` records these three descriptions
ending in the drain sentence as its "after" values. Run against this workbook it now refuses those cells, which is
correct: it re-applied an edit to a branch that has long since merged.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"

SHEET = "Weapon Skills"
KEY_COLUMN = "Skill Name"
COLUMN = "Skill Description"

OLD_SENTENCE = "Drains mana per second while active."
NEW_SENTENCE = "Reserves part of your maximum mana while active."

_BODIES = {
    "Blood and Iron": (
        "Emanate an aura of martial dominance in a 10 meter radius. Enemies within the aura have their armor reduced "
        "by 10% and their movement speed reduced by 15%. You and your allies within the aura cannot be slowed and "
        "move 15% faster."),
    "Conflagration": (
        "Emanate a ring of hellfire in a 4 meter radius. Enemies within it take 10% weapon damage each second, are "
        "continuously set alight and have their Demonic resistance reduced by 15%. When a burning enemy dies within "
        "it, its burn passes to the nearest other enemy within 4 meters."),
    "Pall of Ending": (
        "Let the grave's cold spread 10 meters around you. Enemies within it deal 15% less damage while they stay and "
        "for 5 seconds after they leave. You, your minions and your allies within it deal 10% more damage."),
}

#: (skill name, description before, description after)
EDITS = tuple((name, f"{body} {OLD_SENTENCE}", f"{body} {NEW_SENTENCE}") for name, body in _BODIES.items())


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


class RefusedError(Exception):
    """The workbook is not in a state this script knows how to change; nothing was saved."""


def find_cell(book, key: str):
    ws = book[SHEET]
    header = {str(c.value).strip(): i for i, c in enumerate(ws[1]) if c.value is not None}
    for name in (KEY_COLUMN, COLUMN):
        if name not in header:
            raise RefusedError(f"{SHEET} has no column {name!r}; refusing")
    rows = [row for row in ws.iter_rows(min_row=2) if row[header[KEY_COLUMN]].value == key]
    if len(rows) != 1:
        raise RefusedError(f"{SHEET}: expected one row with {KEY_COLUMN} {key!r}, found {len(rows)}; refusing")
    return rows[0][header[COLUMN]]


def _change(path: pathlib.Path, pairs, check_only: bool) -> list[str]:
    """Move each named cell from its first value to its second. `pairs` is (name, from, to)."""
    book = openpyxl.load_workbook(path)
    before = snapshot(book)
    lines, to_write = [], []
    for name, old, new in pairs:
        cell = find_cell(book, name)
        where = f"{SHEET}!{cell.coordinate} ({name}, {COLUMN})"
        if cell.value == new:
            lines.append(f"already set   {where}")
        elif cell.value == old:
            lines.append(f"to change     {where}")
            to_write.append((cell, new))
        else:
            raise RefusedError(f"{where} holds {cell.value!r}, neither {old!r} nor {new!r}; refusing, nothing saved")
    if check_only or not to_write:
        lines.append(f"{len(to_write)} of {len(pairs)} cells to change; nothing written")
        return lines
    for cell, new in to_write:
        cell.value = new
    book.save(path)
    after = snapshot(openpyxl.load_workbook(path))
    changed = {k for k in set(before) | set(after) if before.get(k) != after.get(k)}
    intended = {(SHEET, c.coordinate) for c, _ in to_write}
    if changed != intended:
        raise RefusedError(f"the save changed {sorted(changed - intended)} and missed {sorted(intended - changed)}; "
                           "inspect the workbook")
    lines.append(f"wrote {len(to_write)} cells, and no other cell changed")
    return lines


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    return _change(path, EDITS, check_only)


def take_out(path: pathlib.Path) -> None:
    """Put the drain sentence back, for tests run on a copy of the workbook."""
    _change(path, tuple((name, new, old) for name, old, new in EDITS), check_only=False)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true", help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)
    try:
        lines = apply(args.workbook, check_only=args.check)
    except RefusedError as error:
        print(error, file=sys.stderr)
        return 2
    print("\n".join(lines))
    if args.check:
        return 1 if any(line.startswith("to change") for line in lines) else 0
    if args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
