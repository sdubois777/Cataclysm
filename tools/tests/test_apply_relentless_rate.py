"""`tools/apply_relentless_rate_2026_12_16.py`, run on copies of the real workbook.

WHAT IS HELD. The repository's workbook holds Relentless's sentence with its rate, 0.5% of maximum health a second.
Taken out by the script's own `take_out`, which puts the old sentence back, `--check` reports work pending and writes
nothing; a run writes it back, reproducing the repository's Enemy Modifiers sheet value for value; a second run writes
nothing; a cell holding some third sentence is refused with nothing saved; a row moved by another branch is still
found. The generated table the game reads is checked by `test_relentless_regenerates_half_a_percent.py`.

THE ROUND TRIP NEEDS NO OTHER SCRIPT TAKEN OUT FIRST. This script appends no row, so it is not in
`tools/tests/enchantment_scripts_in_order.py`; it changes one cell that no other script writes.
"""

from __future__ import annotations

import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_relentless_rate_2026_12_16 as script  # noqa: E402


@pytest.fixture
def taken_out(tmp_path) -> pathlib.Path:
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    script.take_out(workbook)
    return workbook


def _values(path: pathlib.Path) -> list[tuple]:
    """The Enemy Modifiers sheet's rows, trailing empty cells and trailing empty rows dropped."""
    book = openpyxl.load_workbook(path, read_only=True)
    rows = []
    for row in book[script.ENEMY_MODIFIERS].iter_rows(values_only=True):
        row = list(row)
        while row and row[-1] is None:
            row.pop()
        rows.append(tuple(row))
    while rows and not rows[-1]:
        rows.pop()
    return rows


def test_the_repository_holds_the_new_sentence():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_the_sentence_states_the_owners_rate_and_no_delay():
    """The owner's choice of 2026-12-16: 0.5% a second, continuous. The row said "unless damaged" until 2026-09-05."""
    assert "0.5% of its maximum health every second" in script.NEW
    assert "unless damaged" not in script.NEW.lower()
    assert script.NEW.startswith("Relentless: ") and script.OLD.startswith("Relentless: ")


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


def test_a_cell_holding_a_third_sentence_is_refused_and_nothing_is_saved(taken_out):
    book = openpyxl.load_workbook(taken_out)
    sheet = book[script.ENEMY_MODIFIERS]
    column = script._column(sheet)
    row = script._relentless_row(sheet, column)
    sheet.cell(row, column).value = "Relentless: Regenerates 3% of its maximum health every second."
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="neither the old sentence nor the new one"):
        script.apply(taken_out)


def test_a_row_moved_by_another_branch_is_still_found(taken_out):
    book = openpyxl.load_workbook(taken_out)
    sheet = book[script.ENEMY_MODIFIERS]
    sheet.insert_rows(2)
    book.save(taken_out)
    assert script.main(["--workbook", str(taken_out)]) == 0
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_without_the_new_sentence(taken_out):
    with pytest.raises(script.RulingError, match="does not hold the new sentence"):
        script.take_out(taken_out)
