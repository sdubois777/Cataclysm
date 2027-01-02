"""Write what Infernal Sacrifice does into the design workbook's sentence for it (issue #2876).

    python tools/apply_infernal_sacrifice_text_2026_12_21.py
    python tools/apply_infernal_sacrifice_text_2026_12_21.py --check

THE SENTENCE WAS WRONG AND THE GAME WAS RIGHT. It promised "temporary damage buffs" and stated no figure. The design chose
Commander for that buff (`docs/DECISIONS.md`, 2026-09-05), which is 20% increased movement speed and attack speed and no
damage. The new sentence is issue #2876's, word for word. Its other figures are the game's own: `SacrificeIntervalSeconds`,
`SacrificeHealShareOfHealth` and `SacrificeBuffSeconds` in `CataclysmEnemyModifiers.h`. Nothing a creature does changes.

ONE CELL, in the Demonic column of the Enemy Modifiers sheet, which `tools/generate_datatables.py` splits into
`game/Data/EnemyModifiers.csv`. IDEMPOTENT AND REFUSING, as `tools/apply_relentless_rate_2026_12_16.py` is: the new
sentence is left alone, the old one is replaced, and anything else is refused and nothing is saved. AFTER SAVING, IT READS
THE WORKBOOK BACK and refuses unless the new sentence is there. `--check` writes nothing and exits 1 when anything would be
written.

NOT IN `tools/tests/enchantment_scripts_in_order.py`: that list holds the scripts that append enchantment rows, and this
one appends none.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

sys.path.insert(0, str(REPO_ROOT / "tools"))

from apply_skill_enchantments_2026_12_04 import RulingError, _headers  # noqa: E402

SHEET = "Enemy Modifiers"
COLUMN = "Demonic Modifiers"
OLD = "Infernal Sacrifice: Sacrifice nearby allies to heal yourself and gain temporary damage buffs."
#: "THAT IS NOT A BOSS" since 2027-01-01: no enemy's rule takes a Boss (`docs/DECISIONS.md`, that day).
NEW = ("Infernal Sacrifice: Sacrifice a nearby ally that is not a Boss every 6 seconds to heal yourself for a quarter of your "
       "maximum health and gain Commander (20% increased movement speed and attack speed) for 8 seconds.")


def _cell(book):
    """The one cell of the Demonic column that names Infernal Sacrifice, holding the old or the new sentence."""
    sheet = book[SHEET]
    column = _headers(sheet).get(COLUMN)
    if column is None:
        raise RulingError(f"{SHEET} has no {COLUMN!r} column. Nothing was written")
    found = [sheet.cell(row, column) for row in range(2, sheet.max_row + 1)
             if str(sheet.cell(row, column).value or "").startswith("Infernal Sacrifice:")]
    if len(found) != 1:
        raise RulingError(f"{SHEET}/{COLUMN}: {len(found)} cells name Infernal Sacrifice. Nothing was written")
    if found[0].value not in (OLD, NEW):
        raise RulingError(f"{SHEET} {found[0].coordinate} is {found[0].value!r}, neither the old sentence nor the new "
                          "one. Nothing was written")
    return found[0]


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the sentence; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    cell = _cell(book)
    where = f"{SHEET} {cell.coordinate}"
    if cell.value == NEW:
        return [f"{where}: already the new sentence; left alone", "everything is already written; nothing written"]
    if check_only:
        return [f"{where}: -> {NEW!r}", "1 cell(s) would be written; nothing written (--check)"]
    cell.value = NEW
    book.save(path)
    # READ BACK: a fresh load of the saved file must hold the new sentence.
    if _cell(openpyxl.load_workbook(path)).value != NEW:
        raise RulingError(f"read back after saving, {where} does not hold the new sentence")
    return [f"{where}: -> {NEW!r}", "1 cell(s) written, and read back"]


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before this script, for tests. A copy without the new sentence is refused."""
    book = openpyxl.load_workbook(path)
    cell = _cell(book)
    if cell.value != NEW:
        raise RulingError(f"{SHEET} {cell.coordinate} does not hold the new sentence; cannot take it out")
    cell.value = OLD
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
