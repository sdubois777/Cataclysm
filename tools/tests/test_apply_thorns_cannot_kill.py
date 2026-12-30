"""`tools/apply_thorns_cannot_kill_2026_12_21.py`, run on copies of the real workbook.

WHAT IS HELD. The repository's workbook holds the sentence of 2026-12-21: Thorns of Glass ends
"It cannot kill you, and its damage to you is never delayed or turned into Bleeding." On a copy holding the 2026-12-16 sentence, `--check` reports work pending and writes nothing; a run writes it,
reproducing the repository's Enemy Modifiers sheet value for value; a second run writes nothing; a cell holding some
third sentence is refused with nothing saved; a row moved by another branch is still found. The generated table the
game reads is checked by `test_thorns_of_glass_strikes_back.py`. THE FIFTH OF 2026-12-30 IS TAKEN OUT OF EVERY COPY
FIRST: that day's ruling changed another part of the same sentence.
"""

from __future__ import annotations

import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_thorns_cannot_kill_2026_12_21 as script  # noqa: E402


def _without_the_fifth(path: pathlib.Path) -> pathlib.Path:
    """The copy at `path` with the strike-back's fifth taken out again: the coordinating session's ruling of 2026-12-30
    put "for a fifth of its own attack damage" where this script's sentence says "for its own attack damage"."""
    book = openpyxl.load_workbook(path)
    for row in book[script.ENEMY_MODIFIERS].iter_rows():
        for cell in row:
            if str(cell.value or "").startswith("Thorns of Glass:"):
                cell.value = cell.value.replace("for a fifth of its own attack damage", "for its own attack damage")
    book.save(path)
    return path


@pytest.fixture
def repository(tmp_path) -> pathlib.Path:
    """A copy of the repository's workbook as this script left it."""
    workbook = tmp_path / "repository" / "All_Things_Cataclysm.xlsx"
    workbook.parent.mkdir()
    shutil.copyfile(script.WORKBOOK, workbook)
    return _without_the_fifth(workbook)


@pytest.fixture
def taken_out(tmp_path, repository) -> pathlib.Path:
    """A copy of the repository's workbook holding the 2026-12-16 sentence, whichever the repository holds."""
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(repository, workbook)
    if script.apply(workbook, check_only=True)[-1] == "everything is already written; nothing written":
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


def test_the_repository_holds_the_new_sentence(repository):
    assert script.apply(repository, check_only=True)[-1] == "everything is already written; nothing written"


def test_the_new_sentence_is_the_hits_only_one_with_the_ruling_added():
    assert script.CELL.old == ("Thorns of Glass: Strikes back at whatever hits it with an attack or a skill, at most "
                               "once per its own attack interval, for its own attack damage. Auras and damage over "
                               "time do not set it off.")
    assert script.CELL.new == script.CELL.old + (" It cannot kill you, and its damage to you is never delayed or turned "
                                                 "into Bleeding.")


def test_check_reports_work_pending_on_a_copy_without_it_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_writes_it_reads_it_back_and_a_second_run_writes_nothing(taken_out):
    assert script.apply(taken_out)[-1] == "1 cell(s) written, and read back"
    after_first = taken_out.read_bytes()
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"
    assert taken_out.read_bytes() == after_first


def test_a_run_reproduces_the_repository(taken_out, repository):
    script.apply(taken_out)
    assert _values(taken_out) == _values(repository)


def test_a_cell_holding_a_third_sentence_is_refused_and_nothing_is_saved(taken_out):
    book = openpyxl.load_workbook(taken_out)
    sheet = book[script.ENEMY_MODIFIERS]
    row, column = script._where(sheet)
    sheet.cell(row, column).value = "Thorns of Glass: Strikes back twice."
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before


def test_a_row_moved_by_another_branch_is_still_found(taken_out):
    book = openpyxl.load_workbook(taken_out)
    book[script.ENEMY_MODIFIERS].insert_rows(2)
    book.save(taken_out)
    assert script.main(["--workbook", str(taken_out)]) == 0
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_without_the_new_sentence(taken_out):
    with pytest.raises(script.RulingError, match="does not hold"):
        script.take_out(taken_out)
