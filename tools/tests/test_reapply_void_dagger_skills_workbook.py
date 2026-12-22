"""`tools/reapply_void_dagger_skills_workbook.py`: the repository's workbook holds what it writes, and it refuses changed cells.

ONLY TESTS THAT NEED NO COPY OF THE WORKBOOK, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). What the script writes and refuses is shown on a small workbook made here, with the sheet's header,
the rows it looks for and one row of somebody else's. The functions that plan and refuse are the first ten skills'
script's, whose own tests are `test_reapply_void_skills_workbook.py`.
"""

from __future__ import annotations

import pathlib
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "sim"))

import reapply_void_dagger_skills_workbook as script  # noqa: E402

NEIGHBOUR = ("Dagger", "Death", "Heavy", "Gravepoint")
AT = {column: index for index, column in enumerate(script.SKILL_COLUMNS, start=1)}
SLOTS = ("Support", "Heavy", "Ultimate", "Movement", "Special")


@pytest.fixture
def book() -> openpyxl.Workbook:
    made = openpyxl.Workbook()
    skills = made.active
    skills.title = script.SKILLS_SHEET
    skills.append(script.SKILL_COLUMNS)
    skills.append(NEIGHBOUR)
    for skill in script.ROWS:
        skills.append((skill.weapon, script.last.DAMAGE_TYPE, skill.slot))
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


def test_it_writes_the_daggers_five_slots():
    assert sorted((skill.weapon, skill.slot) for skill in script.ROWS) == sorted(("Dagger", slot) for slot in SLOTS)


def test_it_fills_the_rows_once_and_leaves_the_others(book):
    assert write_all(book) > 0
    skills = book[script.SKILLS_SHEET]
    for skill in script.ROWS:
        row = row_of(skills, skill.name)
        assert {column: skills.cell(row, AT[column]).value for column in skill.cells()} == skill.cells()
    assert tuple(cell.value for cell in skills[2])[:4] == NEIGHBOUR
    assert all(cell.value is None for cell in skills[2][4:])
    assert write_all(book) == 0


def test_it_refuses_a_skill_cell_somebody_else_changed(book):
    write_all(book)
    skills = book[script.SKILLS_SHEET]
    skills.cell(row_of(skills, "Trade Places"), AT["Mana Cost"]).value = 13
    with pytest.raises(script.ApplyError, match="Void Dagger Special, Mana Cost holds 13"):
        script.plan(book)


@pytest.mark.parametrize(("change", "says"), [
    (lambda skills: skills.delete_rows(3), "has 0 Void Dagger Support rows"),
    (lambda skills: skills.append(("Dagger", "Void", "Support")), "has 2 Void Dagger Support rows"),
])
def test_it_refuses_a_row_missing_or_found_twice(book, change, says):
    change(book[script.SKILLS_SHEET])
    with pytest.raises(script.ApplyError, match=says):
        script.plan(book)
