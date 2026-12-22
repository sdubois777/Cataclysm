"""Spell "this city" right in the Explorer upgrade for Volatile dungeons (issue #1285), then regenerate the CSVs.

    python tools/apply_volatile_upgrade_spelling_2026_12_21.py              # apply, then regenerate the CSVs
    python tools/apply_volatile_upgrade_spelling_2026_12_21.py --check      # write nothing; exit 1 if work is pending

ONE CELL OF THE CITY UPGRADES SHEET, which the city screen shows the player. Explorer, Tier 1:
    "Increases the chance of dungeons on thie city being Volatile dungeons by 25%."
      ->  "Increases the chance of dungeons on this city being Volatile dungeons by 25%."

THE ROW KEEPS ITS NAME, `Explorer_Increases_the_chance_of_dungeons_on_thie`. Ruled on the issue on 2026-09-14: "fix the
description text only; do not rename the identifier". The generator builds a city upgrade's name from its sentence, so
`CITY_UPGRADE_KEPT_ROW_NAMES` in `tools/generate_datatables.py` holds this one. `UCataclysmCityUpgradeMapping` finds the
upgrade by that name, and a saved run knows a built upgrade by it (`FCataclysmCityUpgrade::RowName`).

THE EDIT IS THE ONE `apply_explorer_walk_minimum_text_2026_12_17.py` MAKES on the same column of the same sheet, with this
script's two sentences: keyed on content, a cell already holding the new text is left alone, one holding anything else is
refused with nothing saved, and after saving it checks that no other cell of the workbook changed.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO_ROOT / "tools"))
import apply_explorer_walk_minimum_text_2026_12_17 as same_sheet  # noqa: E402

WORKBOOK = same_sheet.WORKBOOK
SHEET = same_sheet.SHEET

OLD = "Increases the chance of dungeons on thie city being Volatile dungeons by 25%."
NEW = "Increases the chance of dungeons on this city being Volatile dungeons by 25%."


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the sentence; return the report. The last line says how many cells changed or would change."""
    return same_sheet._change(path, OLD, NEW, check_only)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    args = parser.parse_args(argv)
    try:
        lines = apply(check_only=args.check)
    except same_sheet.RefusedError as error:
        print(error, file=sys.stderr)
        return 2
    print("\n".join(lines))
    if args.check:
        return 1 if any(line.startswith("to change") for line in lines) else 0
    return subprocess.call([sys.executable, str(same_sheet.GENERATOR)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
