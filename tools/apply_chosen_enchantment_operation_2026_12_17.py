"""Add the chosen-enchantment craft to the Crafting sheet's operations table (crafting slice 4, issue #2919), then regenerate.

    python tools/apply_chosen_enchantment_operation_2026_12_17.py              # apply, then regenerate the CSVs
    python tools/apply_chosen_enchantment_operation_2026_12_17.py --check      # report, write nothing; exit 1 if work is pending

WHY. Crafting slice 4 builds the chosen-enchantment craft at the Enchanter: one Aetherial Shard, 10 CR and 4 base days,
the coordinating session's judgement, to tune (`docs/Cataclysm_GDD_v2.md`, the chosen-enchantment line, and
`docs/DECISIONS.md`). The forge reads its gold and days from the generated `ForgeOperations.csv` by the row name
`Operation_Chosen_Enchantment` (`UCataclysmForge::ChosenEnchantmentOperationRow`), and logs an error when that row is
missing, so the row is added here, after the table's last row.

THE GOLD FOLLOWS THE SHEET'S RULE. The generator refuses any row whose Base Gold is not the Gold Per Craft Day cell
times its Base Days (at least once), so BASE_GOLD is that product, 1,000, and the code's fallback when the row is
missing is the same product, `BaseGoldFor(ChosenEnchantmentBaseDays)` (`tools/tests/test_the_forge_charges_the_sheets_costs.py`).
The coordinating session ruled 500 first and replaced it with this on 2026-12-17, so that this row follows the sheet's one
rule as every other row does.

KEYED ON CONTENT, NEVER ON A ROW NUMBER: the table is found by its header's first cell, "Action", and the row is written
into the first empty row after it, which must be followed by another empty row so the table does not run on into
whatever is below. IDEMPOTENT AND REFUSING: a row named "Chosen Enchantment" that already holds these values is left
alone, one holding anything else is refused with nothing saved. After saving it verifies that only that row changed.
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

SHEET = "Crafting"
OPERATIONS_HEADER = "Action"
ACTION = "Chosen Enchantment"
BASE_DAYS = 4
BASE_GOLD = 1000
#: Action, Core Materials Used, CR Impact, Base Days, Consequence / Note, Base Gold
ROW = (ACTION, "Aetherial Shard", "10 CR", BASE_DAYS,
       "The benefit is one the player has learned by dismantling; the drawback is drawn as a drop draws it.",
       BASE_GOLD)


class RefusedError(Exception):
    """The workbook is not in a state this script knows how to change; nothing was saved."""


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


def _clean(value) -> str:
    return str(value).strip() if value is not None else ""


def _table(ws) -> tuple[int, int]:
    """The header row of the operations table, and its first empty row after it."""
    starts = [cell.row for cell in ws["A"] if _clean(cell.value) == OPERATIONS_HEADER]
    if len(starts) != 1:
        raise RefusedError(f"{SHEET}: expected one row whose first cell is {OPERATIONS_HEADER!r}, found {len(starts)}")
    row = starts[0] + 1
    while _clean(ws.cell(row=row, column=1).value):
        row += 1
    return starts[0], row


def _change(path: pathlib.Path, check_only: bool, reverse: bool = False) -> list[str]:
    book = openpyxl.load_workbook(path)
    ws = book[SHEET]
    before = snapshot(book)
    start, end = _table(ws)
    found = [row for row in range(start + 1, end) if _clean(ws.cell(row=row, column=1).value) == ACTION]
    if len(found) > 1:
        raise RefusedError(f"{SHEET}: {len(found)} rows named {ACTION!r}; refusing, nothing saved")
    if reverse:
        if not found:
            return [f"no {ACTION!r} row; nothing written"]
        if found[0] != end - 1:
            raise RefusedError(f"{SHEET}: the {ACTION!r} row is not the table's last; refusing to take it out")
        target, values = found[0], (None,) * len(ROW)
    elif found:
        held = tuple(ws.cell(row=found[0], column=column).value for column in range(1, len(ROW) + 1))
        if held != ROW:
            raise RefusedError(f"{SHEET} row {found[0]} holds {held}, not {ROW}; refusing, nothing saved")
        return [f"already set   {SHEET} row {found[0]} ({ACTION})", "0 of 1 rows to add; nothing written"]
    else:
        below = [ws.cell(row=end + 1, column=column).value for column in range(1, len(ROW) + 2)]
        if any(value is not None for value in below):
            raise RefusedError(f"{SHEET} row {end + 1} is not empty, so a row at {end} would join the table to it")
        target, values = end, ROW
    lines = [f"to {'remove' if reverse else 'add'}     {SHEET} row {target} ({ACTION})"]
    if check_only:
        lines.append("1 of 1 rows to change; nothing written")
        return lines
    for column, value in enumerate(values, start=1):
        ws.cell(row=target, column=column).value = value
    book.save(path)
    after = snapshot(openpyxl.load_workbook(path))
    changed = {k for k in set(before) | set(after) if before.get(k) != after.get(k)}
    allowed = {(SHEET, f"{letter}{target}") for letter in "ABCDEF"}
    if not changed or not changed <= allowed:
        raise RefusedError(f"the save changed {sorted(changed)}, not only row {target}; inspect the workbook")
    lines.append(f"wrote row {target}, and no other cell changed")
    return lines


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    return _change(path, check_only)


def take_out(path: pathlib.Path) -> None:
    """Remove the row again, for tests run on a copy of the workbook."""
    _change(path, check_only=False, reverse=True)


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
        return 1 if any(line.startswith("to ") for line in lines) else 0
    if args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
