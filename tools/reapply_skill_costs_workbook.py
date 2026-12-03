"""Write every weapon skill's own Mana Cost and Cooldown into the design workbook, then regenerate the CSVs.

    python tools/reapply_skill_costs_workbook.py              # write the cells, then run tools/generate_datatables.py
    python tools/reapply_skill_costs_workbook.py --check      # say what would change, write nothing
    python tools/reapply_skill_costs_workbook.py --workbook COPY.xlsx --no-generate    # a copy, nothing regenerated

WHY THIS EXISTS. `docs/All_Things_Cataclysm.xlsx` is authoritative and is a binary git cannot merge, so a branch records
its edit to it as a script that is run on whichever workbook development holds when the branch lands. This one is
`feat/skill-costs-per-skill`'s. Until it, all 190 named skills outside the Aura slot left both cells empty and took
their slot's figures from `game/Data/SkillSlots.csv`; the coordinating session ruled on 2026-12-03 that each skill
states its own, priced by the method in `tools/skill_costs.py`. `docs/DECISIONS.md` has the entry.

WHAT IT WRITES. On the Weapon Skills sheet, for every row with a Skill Name outside the Aura slot, the method's figure in
an EMPTY Mana Cost or Cooldown cell. Rows are found by their Skill Name, never by position.

WHAT IT KEEPS. A cell that already holds a figure keeps it, whatever the method would say: the rule the coordinating
session ruled is that the method fills only what a row leaves empty. That keeps the six cooldowns the Death rows state
(`tools/reapply_death_skills_workbook.py`), and the trap figures the War session's branch writes, which this method
gives the same values anyway (`skill_costs.TRAP_FIGURES`), so either branch may land first. The script prints every
cell it keeps whose figure differs from the method's, so a new one is seen rather than silently kept.

THE SECOND BRANCH TO LAND RE-RUNS ITS OWN SCRIPT on the merged workbook. Run on a workbook already holding the edit, this
finds nothing empty and writes nothing, which is its positive control.

WHAT IT REFUSES. A workbook holding formulas, charts or images, which an openpyxl save can lose without saying so; a
sheet missing a column it reads; a Skill Name found twice; and a cell holding something that is not a number. It reads
the file back from disk and refuses if any cell other than the ones it meant to write changed.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys
from typing import NamedTuple

import openpyxl
from openpyxl.utils import get_column_letter

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import skill_costs  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"

SHEET = "Weapon Skills"
NAME, SLOT, SHAPE, PARAMS, DAMAGE_PERCENT = "Skill Name", "Slot", "Shape", "Shape Params", "Damage Percent"
COOLDOWN, MANA = "Cooldown", "Mana Cost"
COLUMNS = (NAME, SLOT, SHAPE, PARAMS, DAMAGE_PERCENT, COOLDOWN, MANA)


class ApplyError(RuntimeError):
    """The workbook is not in a state this script may write; a person has to look."""


class Write(NamedTuple):
    """One cell to write."""

    row: int
    column: int
    label: str
    after: object

    def describe(self) -> str:
        return f"{SHEET}!{get_column_letter(self.column)}{self.row} ({self.label}): None -> {self.after!r}"


class Kept(NamedTuple):
    """A cell holding its own figure, different from the method's, which is kept."""

    name: str
    column: str
    value: float
    method: float


def header_of(sheet) -> dict[str, int]:
    """Each column this reads to its 1-based number. Refuses a column missing or given twice."""
    header = [cell.value for cell in sheet[1]]
    found = {}
    for name in COLUMNS:
        if header.count(name) != 1:
            raise ApplyError(f"{SHEET!r} has {header.count(name)} {name!r} column(s), not one; refusing")
        found[name] = header.index(name) + 1
    return found


def refuse_what_a_save_would_lose(book) -> None:
    formulas = sum(1 for sheet in book.worksheets for row in sheet.iter_rows() for cell in row
                   if isinstance(cell.value, str) and cell.value.startswith("="))
    charts = sum(len(sheet._charts) for sheet in book.worksheets)
    images = sum(len(sheet._images) for sheet in book.worksheets)
    if formulas or charts or images:
        raise ApplyError(f"the workbook holds {formulas} formula(s), {charts} chart(s) and {images} image(s), which an "
                         "openpyxl save can lose without saying so; make the edit by hand in Excel instead")


def empty(value: object) -> bool:
    return value is None or value == ""


def plan(book) -> tuple[list[Write], list[Kept]]:
    """The cells still empty and what they become, and the stated figures kept that differ from the method's."""
    refuse_what_a_save_would_lose(book)
    sheet = book[SHEET]
    at = header_of(sheet)
    slot_damage = skill_costs.slot_damage_percents()
    seen: set[str] = set()
    writes: list[Write] = []
    kept: list[Kept] = []
    for cells in sheet.iter_rows(min_row=2):
        value = {column: cells[at[column] - 1].value for column in COLUMNS}
        name = value[NAME]
        if empty(name):
            continue
        if name in seen:
            raise ApplyError(f"{SHEET!r} names {name!r} twice; refusing")
        seen.add(name)
        price = skill_costs.price(name, value[SLOT], value[SHAPE] or "", value[DAMAGE_PERCENT], value[PARAMS],
                                  slot_damage)
        if price is None:
            continue
        row = cells[0].row
        for column, figure in ((MANA, price.mana), (COOLDOWN, price.cooldown)):
            held = value[column]
            if empty(held):
                writes.append(Write(row, at[column], f"{name}, {column}", figure))
                continue
            if isinstance(held, bool) or not isinstance(held, (int, float)):
                raise ApplyError(f"{SHEET}!{get_column_letter(at[column])}{row} ({name}, {column}) holds {held!r}, "
                                 "which is not a number; look at it by hand")
            if abs(float(held) - float(figure)) > 1e-9:
                kept.append(Kept(name, column, float(held), float(figure)))
    return writes, kept


def snapshot(book) -> dict[tuple[str, int, int], object]:
    return {(sheet.title, cell.row, cell.column): cell.value
            for sheet in book.worksheets for row in sheet.iter_rows() for cell in row
            if cell.value not in (None, "")}


def apply(path: pathlib.Path = WORKBOOK) -> list[Write]:
    """Write the empty cells in the workbook at `path`, read it back, and answer what was written."""
    book = openpyxl.load_workbook(path)
    writes, _ = plan(book)
    if not writes:
        return []
    before = snapshot(book)
    sheets_before = list(book.sheetnames)
    for write in writes:
        book[SHEET].cell(write.row, write.column).value = write.after
    book.save(path)

    after_book = openpyxl.load_workbook(path)
    if after_book.sheetnames != sheets_before:
        raise ApplyError(f"the sheets changed: {sheets_before} became {after_book.sheetnames}")
    after = snapshot(after_book)
    changed = {key for key in set(before) | set(after) if before.get(key) != after.get(key)}
    intended = {(SHEET, write.row, write.column) for write in writes}
    if changed != intended:
        raise ApplyError(f"the save changed {sorted(changed - intended)} and missed {sorted(intended - changed)}; "
                         "inspect the workbook")
    if plan(after_book)[0]:
        raise ApplyError("read back, the workbook still has empty cells to write; inspect it")
    return writes


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="say what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true", help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)

    try:
        writes, kept = plan(openpyxl.load_workbook(args.workbook))
        for item in kept:
            print(f"kept          {item.name}, {item.column}: {item.value:g} (the method gives {item.method:g})")
        if args.check:
            for write in writes:
                print(f"to write      {write.describe()}")
            print(f"{len(writes)} cells to write; nothing written")
            return 0
        written = apply(args.workbook)
    except ApplyError as error:
        print(f"refused: {error}", file=sys.stderr)
        return 1
    print(f"wrote {len(written)} cells, and no other cell changed" if written else "nothing to write")
    if args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
