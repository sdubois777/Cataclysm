"""`tools/apply_aura_percentage_2026_12_21.py`, run on copies of the real workbook.

WHAT IS HELD. The repository's workbook holds the ruling. On a copy with it taken out, `--check` reports work pending and
writes nothing; a run writes the eight cells and gives back the repository's workbook cell for cell; a second run writes
nothing; a cell holding some third value is refused with nothing saved. The new row name is the generator's own, and the
share of an aura the enchantment takes is the share it took. The generated table is checked by
`test_skill_slot_reservation_refusals.py` and the drift checks.
"""

from __future__ import annotations

import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_aura_percentage_2026_12_21 as script  # noqa: E402
import generate_datatables as generator  # noqa: E402

DONE = "everything is already written; nothing written"


@pytest.fixture(scope="module")
def without(tmp_path_factory) -> pathlib.Path:
    """A copy of the repository's workbook without the ruling, whichever the repository holds. Made once; never written."""
    workbook = tmp_path_factory.mktemp("aura_percentage") / "without.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    if script.apply(workbook, check_only=True)[-1] == DONE:
        script.take_out(workbook)
    return workbook


def test_the_repository_holds_the_ruling():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == DONE


def test_a_run_gives_back_the_repository_and_a_second_run_writes_nothing(without, tmp_path):
    workbook = shutil.copyfile(without, tmp_path / "book.xlsx")
    before = workbook.read_bytes()
    assert script.main(["--check", "--workbook", str(workbook)]) == 1
    assert workbook.read_bytes() == before

    assert script.apply(workbook)[-1] == "8 cell(s) written and read back; no other cell changed"
    assert (script._snapshot(openpyxl.load_workbook(workbook))
            == script._snapshot(openpyxl.load_workbook(script.WORKBOOK)))
    after = workbook.read_bytes()
    assert script.apply(workbook)[-1] == DONE
    assert workbook.read_bytes() == after


def test_a_cell_holding_a_third_value_is_refused_and_nothing_is_saved(without, tmp_path):
    workbook = shutil.copyfile(without, tmp_path / "book.xlsx")
    book = openpyxl.load_workbook(workbook)
    script._find(book, script.EDITS[0]).value = 40
    book.save(workbook)
    before = workbook.read_bytes()
    assert script.main(["--workbook", str(workbook)]) == 2
    assert workbook.read_bytes() == before


def test_the_row_names_are_the_generators_own():
    """Computed by the generator's `row_name`, from the first 48 characters of each sentence."""
    assert script.OLD_ROW == generator.row_name("Positive", script.OLD_SENTENCE[:48])
    assert script.NEW_ROW == generator.row_name("Positive", script.NEW_SENTENCE[:48])


def test_the_enchantment_takes_the_share_of_an_aura_it_took():
    edits = {(edit.sheet, edit.column): edit for edit in script.EDITS}
    slot = edits["Skill Slots", "Mana Reserved"]
    for column in ("Value Low", "Value High"):
        value = edits["Enchantment Effects", column]
        assert value.old / slot.old == value.new / slot.new, column
