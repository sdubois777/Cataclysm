"""`tools/reapply_void_last_skills_workbook.py`: the repository's workbook holds what it writes, and it refuses changed cells.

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

import reapply_void_last_skills_workbook as script  # noqa: E402
import reapply_void_skills_workbook as first  # noqa: E402

NEIGHBOUR = ("Fist", "Death", "Heavy", "Septic Hook")
AT = {column: index for index, column in enumerate(script.SKILL_COLUMNS, start=1)}
SLOTS = ("Support", "Heavy", "Ultimate", "Movement", "Special")
#: The weapons whose five rows the script writes.
WEAPONS = ("Fist", "Spear", "Wand", "Whip")


@pytest.fixture
def book() -> openpyxl.Workbook:
    made = openpyxl.Workbook()
    skills = made.active
    skills.title = script.SKILLS_SHEET
    skills.append(script.SKILL_COLUMNS)
    skills.append(NEIGHBOUR)
    for skill in script.ROWS:
        skills.append((skill.weapon, script.DAMAGE_TYPE, skill.slot))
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


def test_it_writes_the_five_slots_of_each_weapon_and_no_row_of_the_first_script():
    written = [(skill.weapon, skill.slot) for skill in script.ROWS]
    assert sorted(written) == sorted((weapon, slot) for weapon in WEAPONS for slot in SLOTS)
    assert not set(written) & {(skill.weapon, skill.slot) for skill in first.ROWS}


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
    skills.cell(row_of(skills, "Rip Away"), AT["Mana Cost"]).value = 13
    with pytest.raises(script.ApplyError, match="Void Fist Special, Mana Cost holds 13"):
        script.plan(book)


@pytest.mark.parametrize(("change", "says"), [
    (lambda skills: skills.delete_rows(3), "has 0 Void Fist Support rows"),
    (lambda skills: skills.append(("Fist", "Void", "Support")), "has 2 Void Fist Support rows"),
])
def test_it_refuses_a_row_missing_or_found_twice(book, change, says):
    change(book[script.SKILLS_SHEET])
    with pytest.raises(script.ApplyError, match=says):
        script.plan(book)


def test_no_row_but_the_owners_two_healing_skills_is_tagged_as_recovery():
    """Rip Away gives health back by leech; a tag under `Stat.Recovery` would make it a healing skill (2026-10-09)."""
    assert [skill.name for skill in script.ROWS if "Stat.Recovery" in skill.cells()["Tags"]] == []
