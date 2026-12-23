"""Re-apply Iron Fortress's reworded text (2026-12-23) to a fresh copy of the workbook, then regenerate.

`docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge. A branch that meets another's workbook edit takes that workbook
whole and runs this again.

WHAT IT CHANGES: one cell, the skill's text. Its spike traps are machines that strike the nearest enemy within 1.5 metres every
3.1 seconds (`MinionTypes.csv`, SpikeTrap), and nothing triggers them as a Saboteur's trap is triggered. The text said only how long
they last. The words were ruled by the coordinating session, 2026-12-23, who wrote "every 3 seconds"; no number changes.

    python tools/reapply_iron_fortress_traps_workbook.py            # apply, then regenerate
    python tools/reapply_iron_fortress_traps_workbook.py --check    # report, write nothing

It writes nothing unless exactly one cell holds the old words or the new ones, and refuses if any other cell would change.
"""
from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

OPENING = "Slam your spear into the ground to instantly deploy 2 ballista turrets"
OLD = "The ballistas stand until destroyed; the spike traps last as long as any trap."
NEW = ("The ballistas stand until destroyed; the spike traps strike an enemy beside them every 3.1 seconds, are never triggered, "
       "and last as long as any trap.")


def cells(book) -> dict:
    return {(sheet.title, cell.coordinate): cell.value
            for sheet in book.worksheets for row in sheet.iter_rows() for cell in row if cell.value is not None}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true", help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)

    book = openpyxl.load_workbook(args.workbook)
    before = cells(book)
    found = [where for where, value in before.items()
             if isinstance(value, str) and value.startswith(OPENING) and (OLD in value or NEW in value)]
    if len(found) != 1:
        sys.exit(f"expected one cell with Iron Fortress's text, found {found}; refusing")
    (title, coordinate), text = found[0], before[found[0]]
    if NEW in text:
        print(f"{title}!{coordinate} already says it. Nothing written.")
        return 0
    print(f"{title}!{coordinate}: {OLD!r} becomes {NEW!r}")
    if args.check:
        return 0
    book[title][coordinate].value = text.replace(OLD, NEW)
    book.save(args.workbook)
    after = cells(openpyxl.load_workbook(args.workbook))
    changed = sorted(where for where in before.keys() | after.keys() if before.get(where) != after.get(where))
    if changed != found:
        sys.exit(f"the saved workbook differs in {changed}, not only in {found}")
    print("Saved. That is the only cell that changed.")
    if not args.no_generate:
        return subprocess.run([sys.executable, str(REPO_ROOT / "tools" / "generate_datatables.py")], check=False).returncode
    return 0


if __name__ == "__main__":
    sys.exit(main())
