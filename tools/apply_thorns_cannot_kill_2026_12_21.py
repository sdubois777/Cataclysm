"""Say in the design workbook that a Thorns of Glass strike-back cannot kill you, and is never delayed or a bleed.

    python tools/apply_thorns_cannot_kill_2026_12_21.py
    python tools/apply_thorns_cannot_kill_2026_12_21.py --check

THE OWNER'S RULING OF 2026-12-21, relayed by the coordinating session: "thorns of glass is still ridiculous. I think we
just need to make it so it can't kill you." The engine holds it in `UCataclysmRetaliation::StrikeBack`, which marks the
blow `FCataclysmHitDelivery::bCannotKillThePlayer` and gives it no ailment chance, and in
`UCataclysmVitalAttributeSet`, which leaves the player 1 health. `docs/DECISIONS.md` has the record.

THE SECOND HALF OF THE SENTENCE is the coordinating session's ruling of the same day, under the owner's delegation: a
strike-back on the player is neither delayed nor turned into bleeding, and the modifier that causes the exception names
it, so that no player has to find it by testing. The two player effects it is an exception to keep their own text.

ONE CELL OF THE ENEMY MODIFIERS SHEET CHANGES: Thorns of Glass, in the Generic Modifiers column. The sentence
`tools/apply_answers_hits_only_2026_12_16.py` wrote gains, at its end:
" It cannot kill you, and its damage to you is never delayed or turned into Bleeding."

IDEMPOTENT AND REFUSING, as the earlier dated scripts are: a cell holding the new sentence is left alone, one holding
the old sentence is replaced, and a cell holding anything else is refused with nothing saved. AFTER SAVING, IT READS THE
WORKBOOK BACK and refuses unless the new sentence is there. `--check` writes nothing and exits 1 when anything would be
written. It changes no other cell.

`take_out` IS FOR TESTS. `tools/tests/test_apply_answers_hits_only.py` holds the 2026-12-16 script to reproduce the
repository's workbook, and this script rewrites the cell that one wrote, so those tests take this edit out of a copy
first. Afterwards the generated CSV needs `python tools/generate_datatables.py`, and its DataTable asset the editor step
`python tools/run_editor_python.py tools/generate_datatable_assets.py`.
"""
from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
sys.path.insert(0, str(REPO_ROOT / "tools"))
import apply_answers_hits_only_2026_12_16 as hits_only  # noqa: E402
from apply_skill_enchantments_2026_12_04 import RulingError  # noqa: E402

ENEMY_MODIFIERS = hits_only.ENEMY_MODIFIERS

#: The sentence this script adds, last in the cell.
CANNOT_KILL = "It cannot kill you, and its damage to you is never delayed or turned into Bleeding."

#: The Thorns of Glass cell, as the 2026-12-16 script left it and as this one leaves it.
CELL = hits_only.Cell("Generic Modifiers", "Thorns of Glass", hits_only.CELLS[0].new,
                      hits_only.CELLS[0].new + " " + CANNOT_KILL)


def _where(sheet) -> tuple[int, int]:
    """The cell's row and column. The 2026-12-16 script's finder, asked with this script's old and new sentences."""
    return hits_only._where(sheet, CELL)


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the sentence; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    sheet = book[ENEMY_MODIFIERS]
    row, column = _where(sheet)
    where = f"{ENEMY_MODIFIERS}/{CELL.column} row {row}"
    if sheet.cell(row, column).value == CELL.new:
        return [f"{where}: {CELL.name} already holds the new sentence; left alone",
                "everything is already written; nothing written"]
    report = [f"{where}: {CELL.name} -> {CELL.new!r}"]
    if check_only:
        return report + ["1 cell(s) would be written; nothing written (--check)"]
    sheet.cell(row, column).value = CELL.new
    book.save(path)
    # READ BACK: a fresh load of the saved file must hold the new sentence.
    if openpyxl.load_workbook(path)[ENEMY_MODIFIERS].cell(row, column).value != CELL.new:
        raise RulingError(f"read back after saving, {where} does not hold {CELL.name}'s new sentence")
    return report + ["1 cell(s) written, and read back"]


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before this script, for tests. A copy not holding the new sentence is refused."""
    book = openpyxl.load_workbook(path)
    sheet = book[ENEMY_MODIFIERS]
    row, column = _where(sheet)
    if sheet.cell(row, column).value != CELL.new:
        raise RulingError(f"{ENEMY_MODIFIERS}/{CELL.column} row {row} does not hold {CELL.name}'s new sentence; "
                          "cannot take it out")
    sheet.cell(row, column).value = CELL.old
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
