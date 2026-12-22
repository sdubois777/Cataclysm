"""Give Grave Shroud its five seconds of hits that count as from behind (issue #2885), then regenerate the CSVs.

    python tools/apply_grave_shroud_rear_hits_2026_12_21.py              # apply, then regenerate the CSVs
    python tools/apply_grave_shroud_rear_hits_2026_12_21.py --check      # write nothing; exit 1 if work is pending

TWO CELLS OF ONE ROW OF THE WEAPON SKILLS SHEET, the Death Dagger's Support skill, whose generated name is
`Death_Dagger_Support`. The sentence gains one at its end, and the parameters gain `RearHitsSeconds=5`, which is where the
game reads the figure from. The aura and everything else in the row stay.

THE RULING. The project owner chose the window on 2026-11-24 and accepted it beside the aura on 2026-12-21; the
coordinating session accepted these two texts the same day.

KEYED ON CONTENT. The row is found by its weapon type, damage type and slot. A cell already holding the new text is left
alone, one holding anything else is refused with nothing saved, and after saving it checks that no other cell of the
workbook changed. Git cannot merge the workbook, so this script is how the edit is made again on another copy of it.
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
ROW = {"Weapon Type": "Dagger", "Damage Type": "Death", "Slot": "Support"}

OLD_SENTENCE = ("Wrap yourself in grave-cold for 6 seconds. You cannot be slowed or stunned, and every enemy within 4 "
                "meters is given Necrosis each second it stays.")
NEW_SENTENCE = OLD_SENTENCE + " For the first 5 seconds every hit you land counts as from behind."
OLD_PARAMS = "Radius=4; Duration=6; Interval=1; Ailment=Necrosis; Immune=Slow, Stun"
NEW_PARAMS = OLD_PARAMS + "; RearHitsSeconds=5"

#: (column, the text before, the text after)
EDITS = (
    ("Skill Description", OLD_SENTENCE, NEW_SENTENCE),
    ("Shape Params", OLD_PARAMS, NEW_PARAMS),
)


class RefusedError(Exception):
    """The workbook does not hold what this edit expects, so nothing was written."""


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row if cell.value is not None}


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the two cells; return the report. The last line says how many cells changed or would change."""
    book = openpyxl.load_workbook(path)
    ws = book[SHEET]
    header = {str(cell.value).strip(): index for index, cell in enumerate(ws[1]) if cell.value is not None}
    missing = [name for name in [*ROW, *(edit[0] for edit in EDITS)] if name not in header]
    if missing:
        raise RefusedError(f"{SHEET} has no column {', '.join(missing)}; refusing")
    rows = [row for row in ws.iter_rows(min_row=2)
            if all(row[header[name]].value == value for name, value in ROW.items())]
    if len(rows) != 1:
        raise RefusedError(f"{SHEET}: expected one row with {ROW}, found {len(rows)}; refusing")

    lines, to_write = [], []
    for column, old, new in EDITS:
        cell = rows[0][header[column]]
        where = f"{SHEET}!{cell.coordinate} ({column})"
        if cell.value == new:
            lines.append(f"already set   {where}")
        elif cell.value == old:
            lines.append(f"to change     {where}: {old!r} -> {new!r}")
            to_write.append((cell, new))
        else:
            raise RefusedError(f"{where} holds {cell.value!r}, neither the text before this edit nor the one after it; "
                               f"refusing")

    if check_only or not to_write:
        return [*lines, f"{len(to_write)} of {len(EDITS)} cells to change; nothing written"]

    before = snapshot(book)
    for cell, new in to_write:
        cell.value = new
    book.save(path)
    after = snapshot(openpyxl.load_workbook(path))
    changed = {key for key in set(before) | set(after) if before.get(key) != after.get(key)}
    intended = {(SHEET, cell.coordinate) for cell, _ in to_write}
    if changed != intended:
        raise RefusedError(f"the save changed {sorted(changed - intended)} and missed {sorted(intended - changed)}; "
                           f"inspect the workbook")
    return [*lines, f"wrote {len(to_write)} of {len(EDITS)} cells, and no other cell changed"]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    args = parser.parse_args(argv)
    try:
        lines = apply(check_only=args.check)
    except RefusedError as error:
        print(error, file=sys.stderr)
        return 2
    print("\n".join(lines))
    if args.check:
        return 1 if any(line.startswith("to change") for line in lines) else 0
    return subprocess.call([sys.executable, str(GENERATOR)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
