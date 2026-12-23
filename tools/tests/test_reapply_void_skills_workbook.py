"""`tools/reapply_void_skills_workbook.py`: the repository's workbook holds what it writes, and it refuses changed cells.

ONLY TESTS THAT NEED NO COPY OF THE WORKBOOK, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). What the script writes and refuses is shown on a small workbook made here, with the two sheets'
headers, the ten rows it looks for and one row of somebody else's in each sheet.
"""

from __future__ import annotations

import pathlib
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "sim"))

import reapply_void_skills_workbook as script  # noqa: E402

NEIGHBOUR = ("Staff", "Death", "Heavy", "Grim Reach")
DEFAULT_LINE = ("Default", "max_health", 100, 15)
AT = {column: index for index, column in enumerate(script.SKILL_COLUMNS, start=1)}


@pytest.fixture
def book() -> openpyxl.Workbook:
    made = openpyxl.Workbook()
    skills = made.active
    skills.title = script.SKILLS_SHEET
    skills.append(script.SKILL_COLUMNS)
    skills.append(NEIGHBOUR)
    for skill in script.ROWS:
        skills.append((skill.weapon, script.DAMAGE_TYPE, skill.slot))
    stats = made.create_sheet(script.CLASS_SHEET)
    stats.append(script.CLASS_COLUMNS)
    stats.append(DEFAULT_LINE)
    return made


def write_all(book: openpyxl.Workbook) -> int:
    writes = script.plan(book)
    for write in writes:
        book[write.sheet].cell(write.row, write.column).value = write.after
    return len(writes)


def row_of(sheet, name: str) -> int:
    [row] = [cells[0].row for cells in sheet.iter_rows(min_row=2) if cells[AT["Skill Name"] - 1].value == name]
    return row


def test_the_repositorys_workbook_holds_every_cell_the_script_writes():
    assert script.plan(openpyxl.load_workbook(script.WORKBOOK)) == []


def test_it_fills_the_ten_rows_and_adds_the_six_lines_once_and_leaves_the_others(book):
    assert {(skill.weapon, skill.slot) for skill in script.ROWS} == {
        (weapon, slot) for weapon in ("Staff", "Warhammer")
        for slot in ("Support", "Heavy", "Ultimate", "Movement", "Special")}
    assert write_all(book) > 0
    skills, stats = book[script.SKILLS_SHEET], book[script.CLASS_SHEET]
    for skill in script.ROWS:
        row = row_of(skills, skill.name)
        assert {column: skills.cell(row, AT[column]).value for column in skill.cells()} == skill.cells()
    assert [tuple(row) for row in stats.iter_rows(min_row=2, values_only=True)] == [DEFAULT_LINE, *script.CLASS_STATS]
    assert tuple(cell.value for cell in skills[2])[:4] == NEIGHBOUR
    assert all(cell.value is None for cell in skills[2][4:])
    assert write_all(book) == 0


def test_it_refuses_a_skill_cell_somebody_else_changed(book):
    write_all(book)
    skills = book[script.SKILLS_SHEET]
    skills.cell(row_of(skills, "Crush"), AT["Mana Cost"]).value = 13
    with pytest.raises(script.ApplyError, match="Void Staff Heavy, Mana Cost holds 13"):
        script.plan(book)


@pytest.mark.parametrize(("change", "says"), [
    (lambda skills: skills.delete_rows(3), "has 0 Void Staff Support rows"),
    (lambda skills: skills.append(("Staff", "Void", "Support")), "has 2 Void Staff Support rows"),
])
def test_it_refuses_a_row_missing_or_found_twice(book, change, says):
    change(book[script.SKILLS_SHEET])
    with pytest.raises(script.ApplyError, match=says):
        script.plan(book)


def test_it_refuses_a_class_figure_somebody_else_changed(book):
    book[script.CLASS_SHEET].append(("Singularity", "max_health", 111, 16))
    with pytest.raises(script.ApplyError, match="somebody else changed it"):
        script.plan(book)


def test_the_simulation_holds_the_same_class_figures():
    from cataclysm_sim.classes import VOID_CLASSES

    # THE SINGULARITY'S ALONE. The other Void classes' lines are written by their trees' scripts, and
    # `test_class_sheets_match_the_model.py` compares every class of the simulation with the workbook.
    written = {name for name, *_ in script.CLASS_STATS}
    assert written == {"Singularity"}
    held = {(name, stat): (scaling.base, scaling.per_level)
            for name, line in VOID_CLASSES.items() for stat, scaling in line.overrides.items() if name in written}
    assert held == {(name, stat): (base, gain) for name, stat, base, gain in script.CLASS_STATS}
