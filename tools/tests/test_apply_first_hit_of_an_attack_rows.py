"""`tools/apply_first_hit_of_an_attack_rows_2026_12_18.py`, the rows moved onto `first_hit_of_an_attack` on 2026-12-18.

WHAT IS HELD:
  - the repository's workbook already holds the new values, and a run writes nothing;
  - taken out of a copy by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes
    them back, reproducing the repository's sheets value for value, and a second run writes nothing;
  - a cell holding some third value is refused, and nothing is saved;
  - the generated tables hold each row on the new event with no trigger cooldown, and no row of the script is left on
    the event it moved from;
  - the script that first wrote each row states the new event too.

The game side is `Cataclysm.FirstHitOfAnAttack.` in `CataclysmDeathEnchantmentActionsInPlayTests.cpp`, and Seismic
Slam's own row played in `SeismicSlamsShockwaveRunsEightMetresAtThirtyPercentOfAFullFervourHit` there.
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

import apply_first_hit_of_an_attack_rows_2026_12_18 as script  # noqa: E402
from apply_skill_enchantments_2026_12_04 import RulingError  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"
SHEETS = ("Passive Effects", "Enchantment Effects")
#: The generated table each sheet becomes, and the column its key is in there.
TABLES = {"Passive Effects": ("PassiveEffects.csv", "Node"), "Enchantment Effects": ("EnchantmentEffects.csv", "Enchantment")}


def _values(path: pathlib.Path) -> dict[str, list[tuple]]:
    book = openpyxl.load_workbook(path, read_only=True)
    out = {}
    for name in SHEETS:
        rows = [tuple(row) for row in book[name].iter_rows(values_only=True)]
        while rows and all(value is None for value in rows[-1]):
            rows.pop()
        out[name] = rows
    return out


@pytest.fixture(scope="module")
def taken_out(tmp_path_factory) -> pathlib.Path:
    """A copy of the workbook with the script taken out."""
    path = tmp_path_factory.mktemp("first_hit_of_an_attack") / script.WORKBOOK.name
    shutil.copyfile(script.WORKBOOK, path)
    script.take_out(path)
    return path


def test_the_repository_holds_the_rows():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_taken_out_a_check_reports_work_and_writes_nothing(taken_out, tmp_path):
    path = tmp_path / script.WORKBOOK.name
    shutil.copyfile(taken_out, path)
    before = path.read_bytes()
    assert script.main(["--check", "--workbook", str(path)]) == 1
    assert path.read_bytes() == before


def test_a_run_reproduces_the_repository_and_a_second_writes_nothing(taken_out, tmp_path):
    path = tmp_path / script.WORKBOOK.name
    shutil.copyfile(taken_out, path)
    assert _values(path) != _values(script.WORKBOOK)
    assert script.main(["--workbook", str(path)]) == 0
    assert _values(path) == _values(script.WORKBOOK)
    assert script.apply(path)[-1] == "everything is already written; nothing written"


def test_a_third_value_is_refused_and_nothing_is_saved(taken_out, tmp_path):
    path = tmp_path / script.WORKBOOK.name
    shutil.copyfile(taken_out, path)
    book = openpyxl.load_workbook(path)
    sheet = book[script.SEISMIC_SLAM.sheet]
    headers = {cell.value: cell.column for cell in sheet[1]}
    (row,) = [r for r in range(2, sheet.max_row + 1)
              if sheet.cell(r, headers["Node"]).value == script.SEISMIC_SLAM.key
              and sheet.cell(r, headers["Action"]).value == script.LINE_ACTION]
    sheet.cell(row, headers["Action Event"]).value = "hit_dealt"
    book.save(path)
    before = path.read_bytes()
    with pytest.raises(RulingError, match="neither"):
        script.apply(path)
    assert path.read_bytes() == before


def _csv(name: str) -> list[dict[str, str]]:
    with (DATA / name).open(encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


@pytest.mark.parametrize("change", script.CHANGES, ids=lambda change: change.key)
def test_the_generated_row_is_on_the_new_event_with_no_wait(change):
    """ONE ROW, ON THE NEW EVENT, WITH NO TRIGGER COOLDOWN: the event fires once an attack, so it takes no default wait
    (`HIT_FIRED_EVENTS`), and the 0.5 second wait the line enchantments held stood in for "the swing's first hit"."""
    table, key = TABLES[change.sheet]
    rows = [row for row in _csv(table) if row[key] == change.key and row["Action"] == script.LINE_ACTION]
    assert [(row["ActionEvent"], float(row["TriggerCooldown"])) for row in rows] == [(script.NEW_EVENT, 0.0)]


def test_seismic_slam_keeps_its_size_its_line_and_its_conditions():
    """Only the event moved: 30% a point, 8 metres, two-handed, at full Fervour."""
    (row,) = [row for row in _csv("PassiveEffects.csv")
              if row["Node"] == script.SEISMIC_SLAM.key and row["Action"] == script.LINE_ACTION]
    assert (float(row["ValuePerPoint"]), float(row["EventValue"]), row["Condition"], row["Condition2"]) == (
        30.0, 8.0, "wielding_two_handed_weapon", "attack_at_full_fervour")


def test_the_script_that_first_wrote_seismic_slam_states_the_new_event():
    """Its test checks the repository holds what it writes, so it must state what this script wrote."""
    import reapply_war_trees_data_rows_workbook as war

    (rows,) = [rows for node, _, rows in war.NODES if node == script.SEISMIC_SLAM.key]
    assert [row.action_event for row in rows if row.action == script.LINE_ACTION] == [script.NEW_EVENT]
