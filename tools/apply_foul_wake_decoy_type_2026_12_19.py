"""Write Foul Wake's decoy its own Minion Types row in the design workbook.

    python tools/apply_foul_wake_decoy_type_2026_12_19.py
    python tools/apply_foul_wake_decoy_type_2026_12_19.py --check

WHY. Foul Wake's decoy (DEM-WND-M-1, `blink_leaves_a_decoy_seconds`) was made from the Effigy's row, the Death
Crossbow's machine, with its `Type.Deployable` and `Type.Gadget` tags taken off in code (`DecoyTagsFrom`). The
coordinating session ruled on 2026-12-19 that anything the player or a log names must say what it is, so a decoy that
logs as an "Effigy" is false. This row gives it a type of its own, `FoulWakeDecoy`, which the game spawns it from by
name (`ACataclysmMinion::FoulWakeDecoyTypeName`) and which reads "Foul Wake Decoy" wherever a type name is shown as
words (`FName::NameToDisplayString`).

WHAT IT WRITES: one row appended to MINION TYPES, the Effigy's columns but for four:

| Column | The Effigy | The decoy | Why |
|---|---|---|---|
| Minion Type | Effigy | FoulWakeDecoy | Its own name |
| Health Per Level | 135 | 0 | Its 300 is fixed, not raised by level (`FoulWakeDecoyHealth`, a judgement of the proposal) |
| Tags | `Type.Minion, Type.Deployable, Type.Gadget, Minion.Machine` | `Type.Minion, Minion.Machine` | Not placed and not a gadget, so no gadget, trap or device count sees it; the tags the code left it with |
| Bolt Speed Cm Per Second | empty | empty | It fires nothing |

Every other cell is the Effigy's: a Machine, 300 base health, no damage, an attack interval of 1 second (the generator
refuses nought), no movement, a threat of 100, 15 m reach and notice, Nearest, and an explosion of 300% of its own
blow, which is nought. It attacks nothing in play: `ACataclysmMinion::AttackTarget` returns for a decoy.

IDEMPOTENT AND REFUSING, as the earlier workbook scripts are: a row already holding these values is left alone, and a
`FoulWakeDecoy` row holding anything else, or two of them, is refused with nothing saved. AFTER SAVING, IT READS THE
WORKBOOK BACK and plans again, and refuses unless that plan writes nothing. `--check` writes nothing and exits 1 when
anything would be written; exit 2 is a refusal. `take_out` puts a copy back as it was before this script, for tests.
AFTERWARDS: run `tools/generate_datatables.py`, then the editor step for the DataTable assets (`DT_MinionTypes`).
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

SHEET = "Minion Types"
NAME = "FoulWakeDecoy"

#: The row, by the sheet's header, in the order its columns are written. None is a cell left empty.
ROW: dict[str, object] = {
    "Minion Type": NAME,
    "Family": "Machine",
    "Base Health": 300,
    "Health Per Level": 0,
    "Base Damage": 0,
    "Damage Per Level": 0,
    "Attack Interval Seconds": 1,
    "Move Speed": 0,
    "Threat Percent": 100,
    "Reach Cm": 1500,
    "Notice Radius Cm": 1500,
    "Target Mode": "Nearest",
    "Tags": "Type.Minion, Minion.Machine",
    "Explosion Percent Of Own Damage": 300,
    "Bolt Speed Cm Per Second": None,
}


class RulingError(Exception):
    """Something about the workbook that makes writing the row unsafe."""


def _same(value: object, wanted: object) -> bool:
    """Whether a cell holds `wanted`: a number compared as a number, an empty cell as None."""
    if value == "":
        value = None
    if wanted is None or value is None:
        return value is None and wanted is None
    numbers = (int, float)
    if isinstance(wanted, numbers) and not isinstance(wanted, bool):
        return (isinstance(value, numbers) and not isinstance(value, bool)
                and abs(float(value) - float(wanted)) < 1e-9)
    return value == wanted


def _header(sheet) -> dict[str, int]:
    """Each of `ROW`'s columns to its 1-based column. Refuses a name missing or given twice."""
    header = [cell.value for cell in sheet[1]]
    found = {}
    for name in ROW:
        if header.count(name) != 1:
            raise RulingError(f"{SHEET!r} has {header.count(name)} {name!r} column(s), not one; refusing")
        found[name] = header.index(name) + 1
    return found


def _rows_named(sheet, column: int) -> list[int]:
    return [row[0].row for row in sheet.iter_rows(min_row=2, min_col=column, max_col=column) if row[0].value == NAME]


def _last_row(sheet, column: int) -> int:
    """The last row holding anything in `column`, so the row appended goes below the data and not below formatting."""
    last = 1
    for row in sheet.iter_rows(min_row=1, min_col=column, max_col=column):
        if row[0].value not in (None, ""):
            last = row[0].row
    return last


def _plan(book) -> list[tuple[int, int, object]]:
    """The cells still to write, as (row, column, value). Empty when the row is already there."""
    sheet = book[SHEET]
    at = _header(sheet)
    found = _rows_named(sheet, at["Minion Type"])
    if len(found) > 1:
        raise RulingError(f"{SHEET!r} has {len(found)} {NAME!r} rows: {found}; refusing")
    if found:
        for column, wanted in ROW.items():
            value = sheet.cell(found[0], at[column]).value
            if not _same(value, wanted):
                raise RulingError(f"{SHEET!r}'s {NAME} row holds {value!r} for {column!r}, not {wanted!r}; "
                                  "somebody else changed it, so look at it by hand")
        return []
    row = _last_row(sheet, at["Minion Type"]) + 1
    return [(row, at[column], value) for column, value in ROW.items() if value is not None]


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the row; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    writes = _plan(book)
    report = [f"{SHEET} row {row} column {column}: -> {value!r}" for row, column, value in writes]
    if writes and not check_only:
        sheet = book[SHEET]
        for row, column, value in writes:
            sheet.cell(row, column).value = value
        book.save(path)
        # READ BACK: a fresh load of the saved file must need nothing more.
        again = _plan(openpyxl.load_workbook(path))
        if again:
            raise RulingError(f"read back after saving, {len(again)} cell(s) still differ from what was written")
    if not writes:
        report.append("everything is already written; nothing written")
    elif check_only:
        report.append(f"{len(writes)} cell(s) would be written; nothing written (--check)")
    else:
        report.append(f"{len(writes)} cell(s) written, and read back")
    return report


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before this script, for tests. A copy without the row, or with it changed, is
    refused."""
    book = openpyxl.load_workbook(path)
    sheet = book[SHEET]
    at = _header(sheet)
    found = _rows_named(sheet, at["Minion Type"])
    if len(found) != 1 or _plan(book):
        raise RulingError(f"{SHEET!r} does not hold the one {NAME} row this script writes, so it cannot take it out")
    sheet.delete_rows(found[0])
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
