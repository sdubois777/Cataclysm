"""The script that makes War's Battlefield Tactics row Siege Lines in the design workbook.

2026-12-03. `tools/reapply_siege_lines_workbook.py` writes the owner's choice, the option labelled "Siege Lines
(Recommended)", into the War row of the Dungeon Modifiers sheet: its Modifier Name becomes "Siege Lines" and its
Description that option's text, and nothing else. These tests hold that the shipped workbook and the generated table
carry it, that the script writes only those two cells on a copy that does not, and that it refuses a row carrying
anything else. What the game builds from the row is held by `tools/tests/test_dungeon_modifier_rules_are_the_rows.py`.
"""
from __future__ import annotations

import csv
import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import reapply_siege_lines_workbook as script  # noqa: E402

WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
MODIFIERS_CSV = REPO_ROOT / "game" / "Data" / "DungeonModifiers.csv"


def values(path: pathlib.Path) -> dict:
    return {column: cell.value for column, cell in script.find_cells(openpyxl.load_workbook(path)).items()}


def copy_with(tmp_path: pathlib.Path, name: str, description: str) -> pathlib.Path:
    """A copy of the shipped workbook whose War row carries this name and Description."""
    copy = tmp_path / "workbook.xlsx"
    shutil.copyfile(WORKBOOK, copy)
    book = openpyxl.load_workbook(copy)
    cells = script.find_cells(book)
    cells["Modifier Name"].value = name
    cells["Description"].value = description
    book.save(copy)
    return copy


def test_the_shipped_workbook_and_table_carry_the_owners_option_and_the_script_finds_nothing_to_do(capsys):
    """The positive control: the row is Siege Lines, with the option's text, at its old danger."""
    assert values(WORKBOOK) == script.AFTER
    with MODIFIERS_CSV.open(encoding="utf-8", newline="") as handle:
        rows = [row for row in csv.DictReader(handle) if row["CataclysmType"] == "War"]
    assert len(rows) == 15, "the War column keeps its fifteen rows"
    named = [row for row in rows if row["ModifierName"] == "Siege Lines"]
    assert len(named) == 1
    assert named[0]["Description"] == script.AFTER["Description"]
    assert named[0]["Weight"] == "10.0", "the owner's choice keeps the row's danger"
    assert not [row for row in rows if row["ModifierName"] == "Battlefield Tactics"]

    assert script.main(["--workbook", str(WORKBOOK), "--check"]) == 0
    out = capsys.readouterr().out
    assert "already set" in out and "0 of 2 cells to change; nothing written" in out, out


def test_on_a_workbook_with_the_old_row_it_writes_those_two_cells_and_no_other(tmp_path, capsys):
    copy = copy_with(tmp_path, script.BEFORE["Modifier Name"], script.BEFORE["Description"])
    before = script.snapshot(openpyxl.load_workbook(copy))

    assert script.main(["--workbook", str(copy), "--no-generate"]) == 0
    assert "wrote 2 cells, and no other cell changed" in capsys.readouterr().out

    after = script.snapshot(openpyxl.load_workbook(copy))
    changed = {key for key in set(before) | set(after) if before.get(key) != after.get(key)}
    cells = script.find_cells(openpyxl.load_workbook(copy))
    assert changed == {(script.SHEET, cell.coordinate) for cell in cells.values()}, changed
    assert values(copy) == script.AFTER

    assert script.main(["--workbook", str(copy), "--check"]) == 0, "a second run is a positive control"
    assert "0 of 2 cells to change" in capsys.readouterr().out


def test_it_refuses_a_row_with_the_new_name_and_the_old_description_and_writes_nothing(tmp_path):
    copy = copy_with(tmp_path, script.AFTER["Modifier Name"], script.BEFORE["Description"])
    before = copy.read_bytes()
    with pytest.raises(SystemExit) as refused:
        script.main(["--workbook", str(copy), "--no-generate"])
    assert "refusing" in str(refused.value)
    assert copy.read_bytes() == before


@pytest.mark.parametrize("name, description", [
    ("Battlefield Tactics", "Barricades cut each floor; every line has one gap, and enemies hold the gaps."),
    ("Siege Lines", "Barricades cut each floor."),
    ("Battlefield Tactics", None),
    ("Siege Lines", ""),
])
def test_a_row_that_is_not_wholly_before_or_wholly_after_is_neither(name, description):
    assert script.state({"Modifier Name": name, "Description": description}) == "neither"
