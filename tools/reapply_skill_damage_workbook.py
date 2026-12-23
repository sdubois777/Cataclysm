"""Write each weapon skill's own Damage Percent into the design workbook, re-price the rows the ruling moves, and
regenerate the CSVs. The per-skill damage ruling of 2026-12-03 (`tools/skill_damage.py`); `docs/DECISIONS.md` has the
entry.

    python tools/reapply_skill_damage_workbook.py              # write, then run tools/generate_datatables.py
    python tools/reapply_skill_damage_workbook.py --check      # say what would change, write nothing
    python tools/reapply_skill_damage_workbook.py --workbook COPY.xlsx --no-generate

WHY A SCRIPT. `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge, so the edit is recorded as this script:
whichever workbook development holds when the branch lands, this is run on it and redoes these cells, and nothing else.

WHAT IT WRITES:

- SKILL SLOTS: each batch slot's Damage Lowest, where it holds the figure before the ruling (`LOWEST_BEFORE`). The
  Heavy slot's 175 becomes 100 (ruled Q2: the 175 was a session's figure, not the owner's).
- WEAPON SKILLS, every row of a slot in `skill_damage.BATCH_SLOTS` whose shape the method sets:
  - Damage Percent: the method's figure. A row that rolls its damage states none, by the judgement of 2026-11-17
    (`tools/tests/test_a_skill_deals_the_damage_its_description_states.py`), and gets its roll instead.
  - Shape Params: a roll's two ends (`DamageRollMin`, `DamageRollMax`), keeping the roll's spread around the new
    middle; a ramp's floor and ceiling (`MinDamagePercent`, `MaxDamagePercent`), keeping its ratio (ruled Q5).
  - Skill Description: the sentence that states a figure, rewritten to state the new one (`DESCRIPTION_EDITS`, ruled
    Q5), and the one sentence the new figures make false.
- WEAPON SKILLS, MANA COST AND COOLDOWN of EVERY row: the cost method's figure (`tools/skill_costs.py`), but only in a
  cell holding exactly what that method gave before this ruling (`price(..., as_ruled_by_3081=True)` from the row's
  figures before the edit). Those are the cells `tools/reapply_skill_costs_workbook.py` wrote. A cell holding anything
  else is a ruled figure (Mercy Stroke's 4 s cooldown, the trap figures) and is kept, and printed.

Rows are found by Skill Name, never by position. It refuses a workbook holding formulas, charts or images, a missing or
doubled column, a Skill Name given twice, a figure or sentence that is neither what it was before the ruling nor what
this writes, and a non-number in a cell it reads; it reads the file back and refuses if any cell other than the ones it
meant to write changed. Run on a workbook already holding the edit it finds nothing to write, which is its positive
control. AFTERWARDS the DataTable assets need the editor step, `python tools/run_editor_python.py
tools/generate_datatable_assets.py`: `DT_WeaponSkills` and `DT_SkillSlots`.
"""

from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import sys
from typing import NamedTuple

import openpyxl
from openpyxl.utils import get_column_letter

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import skill_costs  # noqa: E402
import skill_damage  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"

SKILLS_SHEET = "Weapon Skills"
NAME, SLOT, SHAPE, PARAMS, DAMAGE_PERCENT = "Skill Name", "Slot", "Shape", "Shape Params", "Damage Percent"
COOLDOWN, MANA, DESCRIPTION = "Cooldown", "Mana Cost", "Skill Description"
SKILL_COLUMNS = (NAME, SLOT, SHAPE, PARAMS, DAMAGE_PERCENT, COOLDOWN, MANA, DESCRIPTION)

USE_TIME, WEAPON_TYPE = "Use Time", "Weapon Type"

SLOTS_SHEET = "Skill Slots"
SLOT_NAME, SLOT_PERCENT, LOWEST, HIGHEST = "Slot", "Damage Percent", "Damage Lowest", "Damage Highest"
SLOT_COLUMNS = (SLOT_NAME, SLOT_PERCENT, LOWEST, HIGHEST)

#: Each batch slot's Damage Lowest before the ruling, and after it.
LOWEST_BEFORE: dict[str, float] = {"Heavy": 175.0}
LOWEST_AFTER: dict[str, float] = {"Heavy": 100.0}

#: The batch rows that stated a Damage Percent of their own before the ruling. No owner quote in `docs/DECISIONS.md`
#: names any of them, so the method sets all four (ruled Q5); any other stated figure in a batch row is refused.
STATED_BEFORE: dict[str, float] = {"Mercy Stroke": 300.0, "Reaping Arc": 200.0, "Grim Swath": 200.0,
                                   "Backswing": 175.0}

#: THE SENTENCES THE NEW FIGURES CHANGE, by row: the fragment before the ruling and the fragment after it, filled from
#: the row's figures (`d` the Damage Percent, `top` a ramp's ceiling, `lo` and `hi` a roll's ends). Ruled Q5: a figure
#: no owner quote names is set by the method, and the description changes in the same commit to state it.
DESCRIPTION_EDITS: dict[str, tuple[str, str]] = {
    "Mercy Stroke": ("for 300% weapon damage", "for {d}% weapon damage"),
    "Reaping Arc": ("for 200% weapon damage", "for {d}% weapon damage"),
    "Grim Swath": ("for 200% weapon damage, 1% more for every 2 Fervour you hold, to at most 350%",
                   "for {d}% weapon damage, 1% more for every 2 Fervour you hold, to at most {top}%"),
    "Backswing": ("lands for 175% weapon damage at once, rising to 350%",
                  "lands for {d}% weapon damage at once, rising to {top}%"),
    "Wild Lash": ("anywhere from half your weapon damage to four and a half times it",
                  "anywhere from {lo}% to {hi}% weapon damage"),
    # Its cooldown is now priced from its budget like every other Heavy row's, and it is no longer the hardest blow.
    "Molten Crush": (" The slowest heavy blow in the game and the hardest.", ""),
}


class ApplyError(RuntimeError):
    """The workbook is not in a state this script may write; a person has to look."""


class Write(NamedTuple):
    sheet: str
    row: int
    column: int
    label: str
    before: object
    after: object

    def describe(self) -> str:
        return f"{self.sheet}!{get_column_letter(self.column)}{self.row} ({self.label}): {self.before!r} -> {self.after!r}"


def empty(value: object) -> bool:
    return value is None or value == ""


def number_in(value: object, where: str) -> float:
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise ApplyError(f"{where} holds {value!r}, which is not a number; look at it by hand")
    return float(value)


def same(a: object, b: object) -> bool:
    if isinstance(a, (int, float)) and isinstance(b, (int, float)) and not isinstance(a, bool):
        return abs(float(a) - float(b)) < 1e-9
    return a == b


def header_of(sheet, wanted: tuple[str, ...]) -> dict[str, int]:
    header = [cell.value for cell in sheet[1]]
    for name in wanted:
        if header.count(name) != 1:
            raise ApplyError(f"{sheet.title!r} has {header.count(name)} {name!r} column(s), not one; refusing")
    return {name: header.index(name) + 1 for name in wanted}


def refuse_what_a_save_would_lose(book) -> None:
    formulas = sum(1 for sheet in book.worksheets for row in sheet.iter_rows() for cell in row
                   if isinstance(cell.value, str) and cell.value.startswith("="))
    charts = sum(len(sheet._charts) for sheet in book.worksheets)
    images = sum(len(sheet._images) for sheet in book.worksheets)
    if formulas or charts or images:
        raise ApplyError(f"the workbook holds {formulas} formula(s), {charts} chart(s) and {images} image(s); refusing")


def whole(value: float) -> int | float:
    """A figure as the sheet writes it: a whole number as an int."""
    return int(value) if float(value).is_integer() else value


def with_param(text: str, key: str, value: float) -> str:
    """`text` with `key`'s value replaced, everything else as it was. Refuses a key that is not there."""
    pattern = re.compile(rf"(^|;)(\s*){re.escape(key)}\s*=\s*[^;]*")
    if not pattern.search(text):
        raise ApplyError(f"Shape Params {text!r} has no {key}; refusing")
    return pattern.sub(lambda m: f"{m.group(1)}{m.group(2)}{key}={whole(value)}", text, count=1)


def plan_slots(book) -> tuple[list[Write], dict[str, dict[str, str]]]:
    """The Skill Slots cells to write, and every slot's figures as the method reads them once they are written."""
    sheet = book[SLOTS_SHEET]
    at = header_of(sheet, SLOT_COLUMNS)
    writes: list[Write] = []
    slots: dict[str, dict[str, str]] = {}
    for cells in sheet.iter_rows(min_row=2):
        name = cells[at[SLOT_NAME] - 1].value
        if empty(name):
            continue
        if name in slots:
            raise ApplyError(f"{SLOTS_SHEET!r} names {name!r} twice; refusing")
        figures = {column: number_in(cells[at[column] - 1].value, f"{SLOTS_SHEET} {name}, {column}")
                   for column in (SLOT_PERCENT, LOWEST, HIGHEST)}
        if name in LOWEST_AFTER and not same(figures[LOWEST], LOWEST_AFTER[name]):
            if not same(figures[LOWEST], LOWEST_BEFORE[name]):
                raise ApplyError(f"{SLOTS_SHEET} {name}, {LOWEST} holds {figures[LOWEST]:g}, neither "
                                 f"{LOWEST_BEFORE[name]:g} (before the ruling) nor {LOWEST_AFTER[name]:g}; look at it")
            writes.append(Write(SLOTS_SHEET, cells[0].row, at[LOWEST], f"{name}, {LOWEST}",
                                cells[at[LOWEST] - 1].value, whole(LOWEST_AFTER[name])))
            figures[LOWEST] = LOWEST_AFTER[name]
        slots[name] = {"DamagePercent": str(figures[SLOT_PERCENT]), "DamageLowest": str(figures[LOWEST]),
                       "DamageHighest": str(figures[HIGHEST])}
    return writes, slots


def plan(book) -> list[Write]:
    refuse_what_a_save_would_lose(book)
    writes, slots = plan_slots(book)
    slot_damage = {name: float(row["DamagePercent"]) for name, row in slots.items()}
    sheet = book[SKILLS_SHEET]
    at = header_of(sheet, SKILL_COLUMNS)
    # WHAT A HEAVY'S FIGURE HAS NEEDED SINCE 2026-12-16, its Use Time and its weapon: without them this asked the method
    # for a Heavy with a cooldown, and refused Quench's right 241% for that method's 247%. A workbook made before the
    # column was added has no use times.
    headings = {str(cell.value): cell.column for cell in sheet[1] if cell.value is not None}

    def for_the_method(row: int) -> tuple[float | None, str]:
        use_time = sheet.cell(row, headings[USE_TIME]).value if USE_TIME in headings else None
        weapon = sheet.cell(row, headings[WEAPON_TYPE]).value if WEAPON_TYPE in headings else None
        return (None if empty(use_time) or float(use_time) <= 0.0 else float(use_time)), str(weapon or "")

    rates = skill_costs.weapon_attacks_per_second()
    found: list[tuple[int, dict[str, object]]] = []
    seen: set[str] = set()
    for cells in sheet.iter_rows(min_row=2):
        value = {column: cells[at[column] - 1].value for column in SKILL_COLUMNS}
        if empty(value[NAME]):
            continue
        if value[NAME] in seen:
            raise ApplyError(f"{SKILLS_SHEET!r} names {value[NAME]!r} twice; refusing")
        seen.add(value[NAME])
        found.append((cells[0].row, value))

    def stated(value: dict[str, object]) -> float | None:
        cell = value[DAMAGE_PERCENT]
        return None if empty(cell) else number_in(cell, f"{value[NAME]}, {DAMAGE_PERCENT}")

    rows = [skill_damage.Row(str(v[NAME]), str(v[SLOT] or ""), str(v[SHAPE] or ""), str(v[PARAMS] or ""), stated(v),
                             *for_the_method(row))
            for row, v in found]
    method: dict[str, skill_damage.Figure] = {}
    for slot in skill_damage.BATCH_SLOTS:
        method.update(skill_damage.figures(rows, slot, slots=slots))
    for name in set(DESCRIPTION_EDITS) | set(STATED_BEFORE):
        if name not in method:
            raise ApplyError(f"{name!r} is named here but is not a row the method sets; look at the sheet by hand")

    for row, value in found:
        name = str(value[NAME])
        params_before = str(value[PARAMS] or "")
        params_after, damage_after = params_before, value[DAMAGE_PERCENT]
        figure = method.get(name)
        if figure is not None:
            was = stated(value)
            if figure.roll is not None:
                if was is not None:
                    raise ApplyError(f"{name} rolls its damage and states {was:g}; a rolled row states none")
                params_after = with_param(params_after, "DamageRollMin", figure.roll[0])
                params_after = with_param(params_after, "DamageRollMax", figure.roll[1])
            else:
                if was is not None and not same(was, figure.damage) and not same(was, STATED_BEFORE.get(name, -1)):
                    raise ApplyError(f"{name}, {DAMAGE_PERCENT} holds {was:g}, neither empty, its figure before the "
                                     f"ruling, nor the method's {figure.damage}; look at it by hand")
                damage_after = figure.damage
                if "MinDamagePercent" in skill_costs.shape_params(params_after):
                    params_after = with_param(params_after, "MinDamagePercent", figure.damage)
                if figure.ramp_max is not None:
                    params_after = with_param(params_after, "MaxDamagePercent", figure.ramp_max)
            if not same(damage_after, value[DAMAGE_PERCENT]):
                writes.append(Write(SKILLS_SHEET, row, at[DAMAGE_PERCENT], f"{name}, {DAMAGE_PERCENT}",
                                    value[DAMAGE_PERCENT], damage_after))
            if params_after != params_before:
                writes.append(Write(SKILLS_SHEET, row, at[PARAMS], f"{name}, {PARAMS}", params_before, params_after))
            if name in DESCRIPTION_EDITS:
                old, template = DESCRIPTION_EDITS[name]
                lo, hi = figure.roll if figure.roll else (None, None)
                new = template.format(d=figure.damage, top=figure.ramp_max, lo=lo, hi=hi)
                text = str(value[DESCRIPTION] or "")
                if old in text:
                    writes.append(Write(SKILLS_SHEET, row, at[DESCRIPTION], f"{name}, {DESCRIPTION}", text,
                                        text.replace(old, new, 1)))
                elif new not in text:
                    raise ApplyError(f"{name}'s description holds neither {old!r} (before the ruling) nor {new!r}; "
                                     "look at it by hand")

        # MANA AND COOLDOWN, every row: rewritten only where the cell holds the figure the method gave before.
        slot, shape = str(value[SLOT] or ""), str(value[SHAPE] or "")
        damage_before = None if empty(value[DAMAGE_PERCENT]) else float(value[DAMAGE_PERCENT])
        damage_now = None if empty(damage_after) else float(damage_after)
        old = skill_costs.price(name, slot, shape, damage_before, params_before, slot_damage, as_ruled_by_3081=True)
        use_time, weapon = for_the_method(row)
        new = skill_costs.price(name, slot, shape, damage_now, params_after, slot_damage, use_time=use_time,
                                attacks_per_second=rates.get(weapon))
        if old is None or new is None:
            continue
        for column, was, becomes in ((MANA, old.mana, new.mana), (COOLDOWN, old.cooldown, new.cooldown)):
            if empty(value[column]):
                continue
            held = number_in(value[column], f"{name}, {column}")
            if same(held, becomes):
                continue
            if same(held, was):
                writes.append(Write(SKILLS_SHEET, row, at[column], f"{name}, {column}", value[column], whole(becomes)))
            else:
                print(f"kept          {name}, {column}: {held:g} (a ruled figure; the method gives {becomes:g})")
    return writes


def snapshot(book) -> dict[tuple[str, int, int], object]:
    return {(sheet.title, cell.row, cell.column): cell.value
            for sheet in book.worksheets for row in sheet.iter_rows() for cell in row if cell.value not in (None, "")}


def apply(path: pathlib.Path = WORKBOOK) -> list[Write]:
    book = openpyxl.load_workbook(path)
    writes = plan(book)
    if not writes:
        return []
    before, sheets_before = snapshot(book), list(book.sheetnames)
    for write in writes:
        book[write.sheet].cell(write.row, write.column).value = write.after
    book.save(path)
    after_book = openpyxl.load_workbook(path)
    if after_book.sheetnames != sheets_before:
        raise ApplyError(f"the sheets changed: {sheets_before} became {after_book.sheetnames}")
    after = snapshot(after_book)
    changed = {key for key in set(before) | set(after) if before.get(key) != after.get(key)}
    intended = {(write.sheet, write.row, write.column) for write in writes}
    if changed != intended:
        raise ApplyError(f"the save changed {sorted(changed - intended)} and missed {sorted(intended - changed)}")
    if plan(after_book):
        raise ApplyError("read back, the workbook still has cells to write; inspect it")
    return writes


def check(path: pathlib.Path = WORKBOOK) -> bool:
    """True when the workbook already holds the edit."""
    return not plan(openpyxl.load_workbook(path))


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--no-generate", action="store_true")
    args = parser.parse_args(argv)
    try:
        if args.check:
            writes = plan(openpyxl.load_workbook(args.workbook))
            for write in writes:
                print(f"to write      {write.describe()}")
            print(f"{len(writes)} cells to write; nothing written")
            return 0
        written = apply(args.workbook)
    except ApplyError as error:
        print(f"refused: {error}", file=sys.stderr)
        return 1
    for write in written:
        print(f"wrote         {write.describe()}")
    print(f"wrote {len(written)} cells, and no other cell changed" if written else "nothing to write")
    if args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
