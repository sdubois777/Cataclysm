"""`tools/apply_infernal_sacrifice_text_2026_12_21.py`: Infernal Sacrifice's sentence, issue #2876.

WHAT IS HELD. The repository's workbook and the table generated from it hold the new sentence, and every figure in that
sentence is the one the game uses, so a change to either alone fails here. On a copy of the workbook with the sentence taken
out: `--check` reports it and writes nothing, a run writes it back, also when another branch has moved the row, a second run
writes nothing, and a cell holding some third sentence is refused with nothing saved.

`Cataclysm.EnemyModifiers.InfernalSacrificeHealsThroughTheHealingRulesSoAReductionCutsIt` checks the healing in play.
"""

from __future__ import annotations

import csv
import pathlib
import re
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_infernal_sacrifice_text_2026_12_21 as script  # noqa: E402

CHARACTER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character"
DATA = REPO_ROOT / "game" / "Data"


@pytest.fixture
def taken_out(tmp_path) -> pathlib.Path:
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    script.take_out(workbook)
    return workbook


def _constant(header: str, name: str) -> float:
    found = re.findall(rf"static constexpr float {name} = ([0-9.]+)f;", (CHARACTER / header).read_text(encoding="utf-8"))
    assert len(found) == 1, (name, found)
    return float(found[0])


def _description(table: str, row: str) -> str:
    with (DATA / table).open(encoding="utf-8-sig", newline="") as handle:
        return {each["Name"]: each["Description"] for each in csv.DictReader(handle)}[row]


def test_the_workbook_and_the_table_the_game_reads_hold_the_new_sentence():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"
    assert "Infernal Sacrifice: " + _description("EnemyModifiers.csv", "Demonic_Infernal_Sacrifice") == script.NEW


def test_every_figure_in_the_sentence_is_the_one_the_game_uses():
    modifiers = "CataclysmEnemyModifiers.h"
    share = {0.25: "a quarter"}[_constant(modifiers, "SacrificeHealShareOfHealth")]
    commander = _constant("CataclysmEnemyCharacter.h", "CommanderIncreasePercent")
    assert script.NEW == (
        f"Infernal Sacrifice: Sacrifice a nearby ally that is not a Boss every {_constant(modifiers, 'SacrificeIntervalSeconds'):g} seconds "
        f"to heal yourself for {share} of your maximum health and gain Commander ({commander:g}% increased movement speed "
        f"and attack speed) for {_constant(modifiers, 'SacrificeBuffSeconds'):g} seconds.")
    # AND IT IS WHAT COMMANDER'S OWN ROW SAYS IT GIVES, in the same words.
    assert f"{commander:g}% increased movement speed and attack speed" in _description("StatusEffects.csv",
                                                                                      "Buff_Commander")


def test_a_run_writes_it_back_where_the_row_now_stands_and_a_second_run_writes_nothing(taken_out):
    book = openpyxl.load_workbook(taken_out)
    book[script.SHEET].insert_rows(2)
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before
    assert script.apply(taken_out)[-1] == "1 cell(s) written, and read back"
    after = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 0
    assert taken_out.read_bytes() == after


def test_a_third_sentence_is_refused_and_nothing_is_saved(taken_out):
    with pytest.raises(script.RulingError, match="does not hold the new sentence"):
        script.take_out(taken_out)
    book = openpyxl.load_workbook(taken_out)
    script._cell(book).value = "Infernal Sacrifice: Eats an ally every 3 seconds."
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
