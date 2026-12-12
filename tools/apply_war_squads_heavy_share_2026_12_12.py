"""Write the Heavy skill figures that move when War's six creatures join the heavily armoured share, into the design
workbook, and regenerate the CSVs.

    python tools/apply_war_squads_heavy_share_2026_12_12.py              # write, then run tools/generate_datatables.py
    python tools/apply_war_squads_heavy_share_2026_12_12.py --check      # say what would change, write nothing
    python tools/apply_war_squads_heavy_share_2026_12_12.py --workbook COPY.xlsx --no-generate

War creature squads slice S1 (the 2026-12-12 entry of `docs/DECISIONS.md`) places War's six creatures on floors, so
`tools/skill_damage.py` counts them: `HEAVILY_ARMOURED`, the share of creatures above the 1.0 armour line, moves from
3/8 to 5/14 (`BEFORE_SHARE` to the module's figure). The coordinating session ruled the count on 2026-12-12.

WHY NOT `tools/reapply_skill_damage_workbook.py`. That script redoes the ruling of 2026-12-03 and accepts only a cell
holding the figure from before that ruling or the method's figure now. The workbook holds the method's figures at the
3/8 share, which are neither, so it refuses (Backswing's 191 first). This script accepts exactly those.

WHAT IT WRITES, on every row of the Weapon Skills sheet whose method figures differ between the two shares:

- Damage Percent: the 5/14 figure, where the cell holds the 3/8 one. A rolled row states none.
- Shape Params: a ramp's `MinDamagePercent` and `MaxDamagePercent`, and a roll's `DamageRollMin` and `DamageRollMax`,
  where each holds its 3/8 figure.
- Skill Description: the fragment `tools/reapply_skill_damage_workbook.py`'s `DESCRIPTION_EDITS` writes for the row,
  filled with the 3/8 figures, becomes the same fragment filled with the 5/14 ones.

Mana Cost and Cooldown do not move: `tools/skill_costs.py` prices a row from its slot's budget, not from its own
figure. Measured 2026-12-12: every moved row's price is the same at both shares.

A cell holding the 5/14 figure is left alone; one holding anything else is refused and nothing is saved. It reads the
workbook back and refuses if any cell other than the ones it meant to write changed, or if a second plan would write
anything. AFTERWARDS the DataTable assets need the editor step, `python tools/run_editor_python.py
tools/generate_datatable_assets.py`: `DT_WeaponSkills`.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys
from fractions import Fraction

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import reapply_skill_damage_workbook as base  # noqa: E402
import skill_damage  # noqa: E402

WORKBOOK = base.WORKBOOK
GENERATOR = base.GENERATOR
ApplyError = base.ApplyError
Write = base.Write

#: The share before War's six were counted, and after. The module holds the second.
BEFORE_SHARE = 3.0 / 8.0
AFTER_SHARE = 5.0 / 14.0

#: The Shape Params keys a moved figure is written to: a ramp's two ends and a roll's two ends.
RAMP_FLOOR, RAMP_TOP = "MinDamagePercent", "MaxDamagePercent"
ROLL_LOW, ROLL_HIGH = "DamageRollMin", "DamageRollMax"


def _figures_at(share: float, rows: list[skill_damage.Row], slots: dict[str, dict[str, str]]):
    held = skill_damage.HEAVILY_ARMOURED
    skill_damage.HEAVILY_ARMOURED = share
    try:
        method: dict[str, skill_damage.Figure] = {}
        for slot in skill_damage.BATCH_SLOTS:
            method.update(skill_damage.figures(rows, slot, slots=slots))
        return method
    finally:
        skill_damage.HEAVILY_ARMOURED = held


def _moved(figure: skill_damage.Figure) -> tuple:
    return figure.damage, figure.ramp_max, figure.roll


def _param(text: str, key: str) -> str | None:
    for part in text.split(";"):
        name, _, value = part.partition("=")
        if name.strip() == key:
            return value.strip()
    return None


def plan(book) -> list[Write]:
    if Fraction(skill_damage.HEAVILY_ARMOURED).limit_denominator(100) != Fraction(5, 14):
        raise ApplyError(f"tools/skill_damage.py holds HEAVILY_ARMOURED={skill_damage.HEAVILY_ARMOURED!r}, not 5/14; "
                         "this script writes the move from 3/8 to 5/14 only")
    base.refuse_what_a_save_would_lose(book)
    slot_writes, slots = base.plan_slots(book)
    if slot_writes:
        raise ApplyError("the Skill Slots sheet does not hold the 2026-12-03 ruling; run "
                         "tools/reapply_skill_damage_workbook.py first")
    sheet = book[base.SKILLS_SHEET]
    at = base.header_of(sheet, base.SKILL_COLUMNS)
    found: list[tuple[int, dict[str, object]]] = []
    seen: set[str] = set()
    for cells in sheet.iter_rows(min_row=2):
        value = {column: cells[at[column] - 1].value for column in base.SKILL_COLUMNS}
        if base.empty(value[base.NAME]):
            continue
        if value[base.NAME] in seen:
            raise ApplyError(f"{base.SKILLS_SHEET!r} names {value[base.NAME]!r} twice; refusing")
        seen.add(value[base.NAME])
        found.append((cells[0].row, value))

    def stated(value: dict[str, object]) -> float | None:
        cell = value[base.DAMAGE_PERCENT]
        return None if base.empty(cell) else base.number_in(cell, f"{value[base.NAME]}, {base.DAMAGE_PERCENT}")

    # The method reads the cells only for a ramp's ratio of ceiling to floor and a roll's spread, which a rewrite keeps;
    # the read-back plan in `apply` refuses if writing them moved any figure.
    rows = [skill_damage.Row(str(v[base.NAME]), str(v[base.SLOT] or ""), str(v[base.SHAPE] or ""),
                             str(v[base.PARAMS] or ""), stated(v)) for _, v in found]
    before = _figures_at(BEFORE_SHARE, rows, slots)
    after = _figures_at(AFTER_SHARE, rows, slots)

    writes: list[Write] = []
    for row, value in found:
        name = str(value[base.NAME])
        if name not in after or _moved(before[name]) == _moved(after[name]):
            continue
        was, becomes = before[name], after[name]

        if becomes.roll is None:
            held = stated(value)
            if held is None or not (base.same(held, was.damage) or base.same(held, becomes.damage)):
                raise ApplyError(f"{name}, {base.DAMAGE_PERCENT} holds {value[base.DAMAGE_PERCENT]!r}, neither "
                                 f"{was.damage} (at 3/8) nor {becomes.damage} (at 5/14); look at it by hand")
            if not base.same(held, becomes.damage):
                writes.append(Write(base.SKILLS_SHEET, row, at[base.DAMAGE_PERCENT], f"{name}, {base.DAMAGE_PERCENT}",
                                    value[base.DAMAGE_PERCENT], becomes.damage))
        elif stated(value) is not None:
            raise ApplyError(f"{name} rolls its damage and states {value[base.DAMAGE_PERCENT]!r}; a rolled row states "
                             "none")

        params_before = str(value[base.PARAMS] or "")
        params_after = params_before
        pairs = []
        if becomes.ramp_max is not None:
            pairs += [(RAMP_FLOOR, was.damage, becomes.damage), (RAMP_TOP, was.ramp_max, becomes.ramp_max)]
        if becomes.roll is not None:
            pairs += [(ROLL_LOW, was.roll[0], becomes.roll[0]), (ROLL_HIGH, was.roll[1], becomes.roll[1])]
        for key, old, new in pairs:
            text = _param(params_after, key)
            if text is None:
                if key == RAMP_FLOOR:
                    continue
                raise ApplyError(f"{name}'s Shape Params {params_after!r} has no {key}; refusing")
            if not (base.same(float(text), old) or base.same(float(text), new)):
                raise ApplyError(f"{name}'s {key} holds {text}, neither {old} (at 3/8) nor {new} (at 5/14); "
                                 "look at it by hand")
            params_after = base.with_param(params_after, key, new)
        if params_after != params_before:
            writes.append(Write(base.SKILLS_SHEET, row, at[base.PARAMS], f"{name}, {base.PARAMS}", params_before,
                                params_after))

        if name in base.DESCRIPTION_EDITS:
            _, template = base.DESCRIPTION_EDITS[name]

            def filled(figure: skill_damage.Figure, template: str = template) -> str:
                lo, hi = figure.roll if figure.roll else (None, None)
                return template.format(d=figure.damage, top=figure.ramp_max, lo=lo, hi=hi)

            old, new = filled(was), filled(becomes)
            text = str(value[base.DESCRIPTION] or "")
            if old != new:
                if text.count(old) == 1:
                    writes.append(Write(base.SKILLS_SHEET, row, at[base.DESCRIPTION], f"{name}, {base.DESCRIPTION}",
                                        text, text.replace(old, new, 1)))
                elif text.count(new) != 1:
                    raise ApplyError(f"{name}'s description holds neither {old!r} (at 3/8) nor {new!r} (at 5/14) "
                                     "once; look at it by hand")
    return writes


def apply(path: pathlib.Path = WORKBOOK) -> list[Write]:
    book = openpyxl.load_workbook(path)
    writes = plan(book)
    if not writes:
        return []
    before, sheets_before = base.snapshot(book), list(book.sheetnames)
    for write in writes:
        book[write.sheet].cell(write.row, write.column).value = write.after
    book.save(path)
    after_book = openpyxl.load_workbook(path)
    if after_book.sheetnames != sheets_before:
        raise ApplyError(f"the sheets changed: {sheets_before} became {after_book.sheetnames}")
    after = base.snapshot(after_book)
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
            return 1 if writes else 0
        written = apply(args.workbook)
    except ApplyError as error:
        print(f"refused: {error}", file=sys.stderr)
        return 1
    for write in written:
        print(f"wrote         {write.describe()}")
    print(f"wrote {len(written)} cells, and no other cell changed" if written else "nothing to write")
    if args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=base.REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
