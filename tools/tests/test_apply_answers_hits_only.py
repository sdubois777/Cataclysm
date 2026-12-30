"""`tools/apply_answers_hits_only_2026_12_16.py`, run on copies of the real workbook.

WHAT IS HELD. The repository's workbook holds the three sentences of 2026-12-16: Thorns of Glass, Beguiling and Funeral
Pyre each end "Auras and damage over time do not set it off." On a copy holding the old sentences, `--check` reports
work pending and writes nothing; a run writes them, reproducing the repository's Enemy Modifiers sheet value for value;
a second run writes nothing; a cell holding some third sentence is refused with nothing saved; a row moved by another
branch is still found. The generated table the game reads is checked by `test_thorns_of_glass_strikes_back.py` and
`test_answers_hits_only.py`.

THE ROUND TRIP NEEDS TWO LATER EDITS TAKEN OUT FIRST. This script appends no row, so it is not in
`tools/tests/enchantment_scripts_in_order.py`. `tools/apply_thorns_cannot_kill_2026_12_21.py` rewrote the Thorns of
Glass cell this one wrote, adding that it cannot kill you and is never delayed or turned into Bleeding (the rulings of
2026-12-21), and on 2026-12-30 the strike-back became a fifth of its attack damage, so every copy here, and the
repository's sheet it is compared with, has both taken out first.
"""

from __future__ import annotations

import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_answers_hits_only_2026_12_16 as script  # noqa: E402
import apply_thorns_cannot_kill_2026_12_21 as later  # noqa: E402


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


def _without_later(path: pathlib.Path) -> pathlib.Path:
    """Take the later edits of the Thorns of Glass sentence, of 2026-12-30 and 2026-12-21, out of the copy at `path`."""
    _without_the_fifth(path)
    if later.apply(path, check_only=True)[-1] == "everything is already written; nothing written":
        later.take_out(path)
    return path


@pytest.fixture
def repository(tmp_path) -> pathlib.Path:
    """A copy of the repository's workbook as this script left it: later edits to its cells taken out."""
    workbook = tmp_path / "repository" / "All_Things_Cataclysm.xlsx"
    workbook.parent.mkdir()
    shutil.copyfile(script.WORKBOOK, workbook)
    return _without_later(workbook)


@pytest.fixture
def taken_out(tmp_path) -> pathlib.Path:
    """A copy of the repository's workbook holding the OLD sentences, whichever the repository holds."""
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    _without_later(workbook)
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


def test_the_repository_holds_the_new_sentences(repository):
    assert script.apply(repository, check_only=True)[-1] == "everything is already written; nothing written"


def test_every_new_sentence_ends_with_the_one_rule_and_keeps_its_name():
    assert [cell.name for cell in script.CELLS] == ["Thorns of Glass", "Beguiling", "Funeral Pyre"]
    for cell in script.CELLS:
        assert cell.new.endswith(" " + script.HITS_ONLY), cell.new
        assert cell.old.startswith(cell.name + ": ") and cell.new.startswith(cell.name + ": ")
        assert cell.old != cell.new


def test_thorns_carries_the_approved_sentence_and_beguiling_no_longer_answers_any_damage():
    """The coordinating session approved Thorns of Glass's sentence on 2026-12-16; Beguiling's said "When taking damage
    from a player", which a burn tick is."""
    thorns, beguiling, _ = script.CELLS
    assert thorns.new == ("Thorns of Glass: Strikes back at whatever hits it with an attack or a skill, at most once "
                          "per its own attack interval, for its own attack damage. Auras and damage over time do not "
                          "set it off.")
    assert "taking damage" not in beguiling.new and "When hit by a player's attack or skill" in beguiling.new


def test_check_reports_work_pending_on_a_copy_without_them_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_writes_them_reads_them_back_and_a_second_run_writes_nothing(taken_out):
    assert script.apply(taken_out)[-1] == "3 cell(s) written, and read back"
    after_first = taken_out.read_bytes()
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"
    assert taken_out.read_bytes() == after_first


def test_a_run_reproduces_the_repository(taken_out, repository):
    """Holds once the repository's workbook has been run; until then it fails with the first test."""
    script.apply(taken_out)
    assert _values(taken_out) == _values(repository)


def test_a_cell_holding_a_third_sentence_is_refused_and_nothing_is_saved(taken_out):
    book = openpyxl.load_workbook(taken_out)
    sheet = book[script.ENEMY_MODIFIERS]
    row, column = script._where(sheet, script.CELLS[1])
    sheet.cell(row, column).value = "Beguiling: When anything at all happens, charm them for 9 seconds."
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


def test_take_out_refuses_a_copy_without_the_new_sentences(taken_out):
    with pytest.raises(script.RulingError, match="does not hold"):
        script.take_out(taken_out)
