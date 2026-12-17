"""`tools/apply_skeletal_mage_bolts_2026_12_16.py`, run on copies of the real workbook.

WHAT IS HELD. The repository's workbook holds the Skeletal Mage's bolt speed, 1400, on its Minion Types row. Taken out by
the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back, reproducing the
repository's Minion Types sheet value for value; a second run writes nothing; a cell holding some third value is refused
with nothing saved; a row moved by another branch is still found by its name. And the generated table the game reads,
`game/Data/MinionTypes.csv`, carries the same speed.

THE ROUND TRIP NEEDS NO OTHER SCRIPT TAKEN OUT FIRST. This script appends no row, so it is not in
`tools/tests/enchantment_scripts_in_order.py`; it changes one cell that no other script writes.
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

import apply_skeletal_mage_bolts_2026_12_16 as script  # noqa: E402
import generate_datatables as generator  # noqa: E402


@pytest.fixture
def taken_out(tmp_path) -> pathlib.Path:
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    script.take_out(workbook)
    return workbook


def _values(path: pathlib.Path) -> list[tuple]:
    """The Minion Types sheet's rows, trailing empty cells and trailing empty rows dropped."""
    book = openpyxl.load_workbook(path, read_only=True)
    rows = []
    for row in book[script.MINION_TYPES].iter_rows(values_only=True):
        row = list(row)
        while row and row[-1] is None:
            row.pop()
        rows.append(tuple(row))
    while rows and not rows[-1]:
        rows.pop()
    return rows


def test_the_repository_holds_the_speed():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_the_column_name_is_the_generators():
    assert script.BOLT_SPEED_COLUMN == generator.MINION_BOLT_SPEED_COLUMN


def test_the_speed_is_the_one_ruled():
    assert script.BOLT_SPEEDS == (("SkeletalMage", 1400),)


def test_the_generated_table_carries_the_speed():
    """What the game reads: the generator's output, not the workbook."""
    with (REPO_ROOT / "game" / "Data" / "MinionTypes.csv").open(encoding="utf-8-sig", newline="") as handle:
        speeds = {row["Name"]: float(row["BoltSpeedCmPerSecond"]) for row in csv.DictReader(handle)}
    for name, speed in script.BOLT_SPEEDS:
        assert speeds[name] == speed, name


def test_check_reports_work_pending_on_a_copy_without_it_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out):
    assert script.apply(taken_out)[-1] == "1 cell(s) written, and read back"
    assert _values(taken_out) == _values(script.WORKBOOK)
    after_first = taken_out.read_bytes()
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"
    assert taken_out.read_bytes() == after_first


def test_a_cell_holding_a_third_value_is_refused_and_nothing_is_saved(taken_out):
    book = openpyxl.load_workbook(taken_out)
    sheet = book[script.MINION_TYPES]
    headers = script._headers(sheet)
    (row,) = script._rows_where(sheet, headers["Minion Type"], "SkeletalMage")
    sheet.cell(row, headers[script.BOLT_SPEED_COLUMN]).value = 999
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="neither empty nor 1400"):
        script.apply(taken_out)


def test_a_row_moved_by_another_branch_is_still_found_by_its_name(taken_out):
    book = openpyxl.load_workbook(taken_out)
    sheet = book[script.MINION_TYPES]
    sheet.insert_rows(2)
    book.save(taken_out)
    assert script.main(["--workbook", str(taken_out)]) == 0
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_without_the_speed(taken_out):
    with pytest.raises(script.RulingError, match="does not hold the speed 1400"):
        script.take_out(taken_out)
