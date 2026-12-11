"""`tools/apply_aura_sentences_2026_12_05.py`, run on copies of the real workbook.

WHAT IS HELD. The repository's workbook holds the three corrected sentences. Taken out by the script's own
`take_out`, `--check` reports work pending and writes nothing; a run writes them back, reproducing the repository's
Weapon Skills sheet value for value; a second run writes nothing; a cell holding some third value is refused with
nothing saved. And the five unbuilt auras keep the drain sentence, because the owner's scope is Demonic, War and Death.
"""

from __future__ import annotations

import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_aura_sentences_2026_12_05 as script  # noqa: E402
from enchantment_scripts_in_order import take_out_once  # noqa: E402

UNBUILT_AURAS = ("Exposing Light", "Miasma", "Undertow", "Unreason", "Gnawing Want")


@pytest.fixture
def taken_out(tmp_path) -> pathlib.Path:
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    take_out_once(script, workbook)
    return workbook


def _sheet(path: pathlib.Path) -> list[tuple]:
    book = openpyxl.load_workbook(path, read_only=True)
    return [tuple(row) for row in book[script.SHEET].iter_rows(values_only=True)]


def _description(path: pathlib.Path, name: str) -> str:
    return script.find_cell(openpyxl.load_workbook(path), name).value


def test_the_repository_holds_the_three():
    lines = script.apply(script.WORKBOOK, check_only=True)
    assert lines[-1] == "0 of 3 cells to change; nothing written"
    for name, _, after in script.EDITS:
        assert _description(script.WORKBOOK, name) == after
        assert after.endswith(" Reserves part of your maximum mana while active.")


def test_only_the_last_sentence_differs():
    for _, before, after in script.EDITS:
        assert before.removesuffix(script.OLD_SENTENCE) == after.removesuffix(script.NEW_SENTENCE)


def test_the_five_unbuilt_auras_still_say_they_drain():
    for name in UNBUILT_AURAS:
        assert _description(script.WORKBOOK, name).endswith(script.OLD_SENTENCE), name


def test_check_reports_work_and_writes_nothing(taken_out):
    untouched = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out), "--check"]) == 1
    assert taken_out.read_bytes() == untouched


def test_a_run_reproduces_the_repositorys_sheet_and_a_second_writes_nothing(taken_out):
    assert _sheet(taken_out) != _sheet(script.WORKBOOK)
    assert script.apply(taken_out)[-1] == "wrote 3 cells, and no other cell changed"
    assert _sheet(taken_out) == _sheet(script.WORKBOOK)
    assert script.apply(taken_out)[-1] == "0 of 3 cells to change; nothing written"


def test_a_third_value_is_refused_and_nothing_is_saved(taken_out):
    book = openpyxl.load_workbook(taken_out)
    script.find_cell(book, "Pall of Ending").value = "Something else entirely."
    book.save(taken_out)
    untouched = taken_out.read_bytes()
    with pytest.raises(script.RefusedError, match="Pall of Ending"):
        script.apply(taken_out)
    assert taken_out.read_bytes() == untouched
    assert script.main(["--workbook", str(taken_out), "--no-generate"]) == 2
