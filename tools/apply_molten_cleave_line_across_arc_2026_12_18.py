"""Write Molten Cleave's line of slag across its arc, its damage at the method's figure, and the enchantment that throws
the line forward, into the design workbook.

    python tools/apply_molten_cleave_line_across_arc_2026_12_18.py
    python tools/apply_molten_cleave_line_across_arc_2026_12_18.py --check

Molten Cleave's sentence says "The arc drags a line of molten slag across the ground behind it", and in play it left
a round patch 4 m in radius at the user's feet. Demonic's second delivery batch (`feat/demonic-delivery-batch-2`,
merged 2026-12-18) built the line in the game: `GroundAcrossArc=1` lays the burning ground from one end of the swing's
arc to the other, at its reach, `GroundRadius` either side. The coordinating session ruled on 2026-12-18 that the row's
two cells and the repricing they bring are their own change, this one, and that the batch's fifth enchantment row
comes here with them, verbatim: "No row ships that does something other than its sentence. DEM-GAX-H-1's row moves to
fix/molten-cleave-line-across-arc, together with the width it needs".

WHAT IT WRITES:

- WEAPON SKILLS, Molten Cleave (found by Skill Name, never by row):
  - Shape Params: `GroundRadius=4` becomes `GroundRadius=1.5; GroundAcrossArc=1`. 1.5 m either side is the width the
    batch's entry gave the line; 4 m either side of the arc's 6.9 m chord would cover more ground than the round patch
    did.
  - Damage Percent: 186 becomes 209, the per-skill damage method's figure for the row as it now stands
    (`tools/skill_damage.py`, `skill_damage.figures`). The method values the line by its own area
    (`skill_costs.ground_radius`): 27.9 square metres, a disc of 2.98 m, in the same band as 1.5 m alone, so its ground
    is worth less than the 4 m patch's and its hit is worth more. Mana is not written: a Heavy's mana is ten a second of
    its use time at its weapon's base speed, which neither cell changes.
- ENCHANTMENTS and ENCHANTMENT EFFECTS: one row, DEM-GAX-H-1, flat `ground_forward_line_metres` 8, at the pool's weight,
  scoped by Molten Cleave's three tags. With the row the burning ground is one line 8 m from end to end from the user's
  feet the way the swing faces (`UCataclysmStrikeSkill::LeaveStrikeGround`): 8 m less a rounded end of 1.5 m at each
  end leaves 5 m of line. At the 4 m the row stated before, it would have left none, and laid a round patch.

THE WEAPON SKILLS CELLS ARE A REWORD: each must hold the value before this change or the value after; the one before is
written over, the one after left alone, and anything else is refused and nothing is saved. The enchantment rows are
idempotent and refusing, as the earlier scripts' are, whose planners this script uses: an empty cell is written, one
already holding the new value is left alone, and one holding anything else is refused. AFTER SAVING, IT READS THE
WORKBOOK BACK and plans again, and refuses unless that plan writes nothing. `--check` writes nothing and exits 1 when
anything would be written; exit 2 is a refusal. `take_out` puts a copy back as it was before this script, for tests.
AFTERWARDS: run `tools/generate_datatables.py`, then the editor step for the DataTable assets.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

sys.path.insert(0, str(REPO_ROOT / "tools"))

from apply_death_skill_enchantments_slice1_2026_12_05 import (  # noqa: E402
    SkillEnchantment,
    _effects,
    _enchantments,
)
from apply_skill_enchantments_2026_12_04 import (  # noqa: E402
    RulingError,
    _headers,
    _Plan,
    _rows_where,
    take_out_rows,
)
from apply_war_skill_enchantments_batch1_2026_12_09 import _flat  # noqa: E402

SKILLS_SHEET = "Weapon Skills"
NAME = "Skill Name"
PARAMS = "Shape Params"
DAMAGE = "Damage Percent"
SKILL = "Molten Cleave"

PARAMS_BEFORE = "Radius=4; Angle=120; Burn=1; GroundRadius=4; GroundDuration=6; GroundPercent=16.7"
PARAMS_AFTER = "Radius=4; Angle=120; Burn=1; GroundRadius=1.5; GroundAcrossArc=1; GroundDuration=6; GroundPercent=16.7"
DAMAGE_BEFORE = 186
DAMAGE_AFTER = 209

#: Molten Cleave's cells: (column, before, after).
SKILL_CELLS = ((PARAMS, PARAMS_BEFORE, PARAMS_AFTER), (DAMAGE, DAMAGE_BEFORE, DAMAGE_AFTER))

#: Written out here rather than imported, so that the row's scope is this script's own.
MOLTEN_CLEAVE = "Item.Weapon.Greataxe, Element.Demonic, Slot.Heavy"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "DEM-GAX-H-1",
        "Molten Cleave throws its slag forward as an 8 meter line of burning ground in the direction you swing", 4,
        MOLTEN_CLEAVE, (_flat("ground_forward_line_metres", 8),)),
)

#: Every enchantment row this script writes, in the order it writes them.
ALL_ENCHANTMENTS = SKILL_ENCHANTMENTS


def _same(a: object, b: object) -> bool:
    if isinstance(a, (int, float)) and isinstance(b, (int, float)):
        return abs(float(a) - float(b)) < 1e-9
    return a == b


def _skill_row(book) -> tuple[object, int, dict[str, int]]:
    if SKILLS_SHEET not in book.sheetnames:
        raise RulingError(f"the workbook has no {SKILLS_SHEET!r} sheet")
    sheet = book[SKILLS_SHEET]
    at = _headers(sheet)
    for column in (NAME, PARAMS, DAMAGE):
        if column not in at:
            raise RulingError(f"{SKILLS_SHEET} has no {column!r} column")
    rows = _rows_where(sheet, at[NAME], SKILL)
    if len(rows) != 1:
        raise RulingError(f"{SKILLS_SHEET} holds {len(rows)} rows named {SKILL!r}, not one")
    return sheet, rows[0], at


def _skill_cells(book, plan: _Plan) -> None:
    sheet, row, at = _skill_row(book)
    for column, before, after in SKILL_CELLS:
        where = f"{SKILLS_SHEET}, {SKILL}, {column}"
        current = sheet.cell(row, at[column]).value
        if _same(current, after):
            plan.report.append(f"{where}: already {after!r}; left alone")
        elif _same(current, before):
            plan.writes.append((sheet, row, at[column], after))
            plan.report.append(f"{where}: {before!r} -> {after!r}")
        else:
            raise RulingError(f"{where} holds {current!r}, neither {before!r} (before) nor {after!r} (after); "
                              "nothing written")


def _plan(book) -> _Plan:
    plan = _Plan()
    _skill_cells(book, plan)
    _enchantments(book, plan, ALL_ENCHANTMENTS)
    _effects(book, plan, ALL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the cells and the row; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    plan = _plan(book)
    if plan.writes and not check_only:
        for sheet, row, column, value in plan.writes:
            sheet.cell(row, column).value = value
        book.save(path)
        # READ BACK: a fresh load of the saved file must need nothing more.
        again = _plan(openpyxl.load_workbook(path))
        if again.writes:
            raise RulingError(f"read back after saving, {len(again.writes)} cell(s) still differ from what was "
                              "written")
    if not plan.writes:
        plan.report.append("everything is already written; nothing written")
    elif check_only:
        plan.report.append(f"{len(plan.writes)} cell(s) would be written; nothing written (--check)")
    else:
        plan.report.append(f"{len(plan.writes)} cell(s) written, and read back")
    return plan.report


def _heavy_no_cooldown_before() -> dict[str, object]:
    """Molten Cleave's two cells as `apply_heavy_no_cooldown_2026_12_16` found them, which its `take_out` puts back."""
    import apply_heavy_no_cooldown_2026_12_16 as no_cooldown

    (row,) = [each for each in no_cooldown.HEAVY_ROWS if each.name == SKILL]
    return {PARAMS: row.params[0], DAMAGE: row.damage[0]}


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before this script, for tests. A copy missing the rows is refused.

    A SKILL CELL ALREADY HOLDING WHAT THE HEAVY COOLDOWN SCRIPT FOUND IS LEFT AS IT IS. That script records these two
    cells too (its after-values follow this one's, as the coordinating session ruled), and some test helpers take it
    out before every enchantment script (`tools/tests/without_the_war_trees_rows.py`), so it has put them back already.
    Any other value is refused."""
    take_out_rows(path, [(each.key, len(each.effects)) for each in ALL_ENCHANTMENTS], "them")
    book = openpyxl.load_workbook(path)
    sheet, row, at = _skill_row(book)
    already_out = _heavy_no_cooldown_before()
    for column, before, after in SKILL_CELLS:
        current = sheet.cell(row, at[column]).value
        if _same(current, already_out[column]):
            continue
        if not _same(current, after):
            raise RulingError(f"{SKILLS_SHEET}, {SKILL}, {column} holds {current!r}, not {after!r}; cannot take it out")
        sheet.cell(row, at[column]).value = before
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
