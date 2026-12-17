"""`tools/apply_borrowed_relentless_2026_12_16.py`, run on copies of the real workbook.

WHAT IS HELD. The repository's workbook holds Wearer of the Dead's fifth worn row as the flag
`relentless_regeneration_held` at 1, so a borrowed Relentless regenerates the creature's share of maximum health
(ruled 2026-12-16). On a copy holding the old row, `health_regen` flat 2: `--check` reports work pending and writes
nothing; a run writes the flag, reproducing the repository's Passive Effects sheet value for value; a second run writes
nothing; a row holding some third figure is refused with nothing saved; a row moved by another branch is still found.
The generated table the game reads is checked by `test_passive_effects_match_the_node_text.py`, whose entry for the
vow's Relentless row is the flag at 1.

THE ROUND TRIP NEEDS NO OTHER SCRIPT TAKEN OUT FIRST. This script appends no row, so it is not in
`tools/tests/enchantment_scripts_in_order.py`; it changes two cells of one row that no other script writes.
"""

from __future__ import annotations

import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_borrowed_relentless_2026_12_16 as script  # noqa: E402


@pytest.fixture
def taken_out(tmp_path) -> pathlib.Path:
    """A copy of the repository's workbook holding the OLD row, whichever the repository holds."""
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    if script.apply(workbook, check_only=True)[-1] == "everything is already written; nothing written":
        script.take_out(workbook)
    return workbook


def _values(path: pathlib.Path) -> list[tuple]:
    """The Passive Effects sheet's rows, trailing empty cells and trailing empty rows dropped."""
    book = openpyxl.load_workbook(path, read_only=True)
    rows = []
    for row in book[script.PASSIVE_EFFECTS].iter_rows(values_only=True):
        row = list(row)
        while row and row[-1] is None:
            row.pop()
        rows.append(tuple(row))
    while rows and not rows[-1]:
        rows.pop()
    return rows


def test_the_repository_holds_the_flag():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_the_new_row_is_a_flag_and_the_old_one_the_flat_two():
    """The data holds no rate: the share is the creature's constant, read in code."""
    assert script.NEW == ("relentless_regeneration_held", 1.0)
    assert script.OLD == ("health_regen", 2.0)
    assert script.PLACE == 5


def test_relentless_is_the_fifth_worn_modifier():
    import generate_datatables as gen
    assert gen.WORN_ENEMY_MODIFIERS[script.PLACE - 1] == "Generic_Relentless"


def test_check_reports_work_pending_on_a_copy_without_it_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_writes_the_flag_reads_it_back_and_a_second_run_writes_nothing(taken_out):
    assert script.apply(taken_out)[-1] == "2 cell(s) written, and read back"
    assert script.apply(taken_out, check_only=True)[-1] == "everything is already written; nothing written"
    after_first = taken_out.read_bytes()
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"
    assert taken_out.read_bytes() == after_first


def test_a_run_reproduces_the_repository(taken_out):
    """Holds once the repository's workbook has been run; until then it says so by failing with the first test."""
    script.apply(taken_out)
    assert _values(taken_out) == _values(script.WORKBOOK)


def test_a_row_holding_a_third_figure_is_refused_and_nothing_is_saved(taken_out):
    book = openpyxl.load_workbook(taken_out)
    sheet = book[script.PASSIVE_EFFECTS]
    columns = script._columns(sheet)
    row = script._relentless_row(sheet, columns)
    sheet.cell(row, columns["Value Per Point"]).value = 3
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="neither the old row nor the new one"):
        script.apply(taken_out)


def test_a_row_moved_by_another_branch_is_still_found(taken_out):
    book = openpyxl.load_workbook(taken_out)
    sheet = book[script.PASSIVE_EFFECTS]
    sheet.insert_rows(2)
    book.save(taken_out)
    assert script.main(["--workbook", str(taken_out)]) == 0
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_without_the_new_row(taken_out):
    with pytest.raises(script.RulingError, match="does not hold the new row"):
        script.take_out(taken_out)
