"""`tools/apply_minion_attack_intervals_2026_12_22.py`, run on copies of the real workbook.

WHAT IS HELD. The repository's workbook and the table the game reads hold each kind's new seconds between attacks, every kind
is either changed or named as kept, a copy with the change taken out is written back in 15 cells and a second run writes
nothing, and a cell holding a third value is refused with nothing saved.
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

import apply_minion_attack_intervals_2026_12_22 as script  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"


@pytest.fixture
def taken_out(tmp_path) -> pathlib.Path:
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    script.take_out(workbook)
    return workbook


def _rows(name: str) -> list[dict[str, str]]:
    with (DATA / name).open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def test_the_repository_holds_the_intervals():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_the_generated_table_carries_them_and_every_kind_is_accounted_for():
    seconds = {row["Name"]: float(row["AttackIntervalSeconds"]) for row in _rows("MinionTypes.csv")}
    expected = {name: becomes for name, _was, becomes in script.INTERVALS}
    expected.update(dict.fromkeys(script.KEPT, 1.0))
    assert seconds == expected


def test_the_two_sentences_state_what_their_machines_do():
    seconds = {row["Name"]: float(row["AttackIntervalSeconds"]) for row in _rows("MinionTypes.csv")}
    said = {row["SkillName"]: row["SkillDescription"] for row in _rows("WeaponSkills.csv")}
    assert f"every {seconds['BoltTurret']:g} seconds" in said["Bolt Turret"]
    assert f"every {seconds['Ballista']:g} seconds" in said["Ballista"]


def test_a_run_writes_fifteen_cells_and_a_second_run_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before
    assert script.apply(taken_out)[-1] == "15 cell(s) written, and read back"
    after = taken_out.read_bytes()
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"
    assert taken_out.read_bytes() == after


def test_a_third_value_is_refused_and_nothing_is_saved(taken_out):
    book = openpyxl.load_workbook(taken_out)
    sheet = book[script.MINION_TYPES]
    headers = script._headers(sheet)
    sheet.cell(script._the_row(sheet, headers["Minion Type"], "Husk"), headers[script.INTERVAL_COLUMN]).value = 1.3
    book.save(taken_out)
    before = taken_out.read_bytes()
    with pytest.raises(script.RulingError, match="Husk"):
        script.apply(taken_out)
    assert taken_out.read_bytes() == before
