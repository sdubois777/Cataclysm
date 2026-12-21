"""`tools/apply_foul_wake_decoy_type_2026_12_19.py`, run on copies of the real workbook.

WHAT IS HELD. The repository's workbook holds Foul Wake's decoy's own Minion Types row, `FoulWakeDecoy`, written by the
script; taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it
back, reproducing the repository's sheet value for value; a second run writes nothing; a row holding some third value
is refused with nothing saved; and no other sheet is touched.

THE ROW IS THE EFFIGY'S BUT FOR WHAT THE RULING CHANGES, read against the Effigy's own row rather than restated, so a
later change to the Effigy shows here as a difference to be judged: its name, its health per level (nought, the decoy's
300 is fixed), and its tags (no `Type.Deployable`, no `Type.Gadget`).

THE GAME SPAWNS IT BY THAT NAME: `ACataclysmMinion::FoulWakeDecoyTypeName` names the row, and the 300 the row states is
`FoulWakeDecoyHealth`, the health the game sets.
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

import apply_foul_wake_decoy_type_2026_12_19 as script  # noqa: E402

MINION = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmMinion"


@pytest.fixture
def taken_out(tmp_path) -> pathlib.Path:
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    script.take_out(workbook)
    return workbook


def _values(path: pathlib.Path, name: str) -> list[tuple]:
    """A sheet's rows, trailing empty cells and trailing empty rows dropped."""
    book = openpyxl.load_workbook(path, read_only=True)
    rows = []
    for row in book[name].iter_rows(values_only=True):
        row = list(row)
        while row and row[-1] is None:
            row.pop()
        rows.append(tuple(row))
    while rows and not rows[-1]:
        rows.pop()
    return rows


def _csv_types() -> dict[str, dict[str, str]]:
    with (REPO_ROOT / "game" / "Data" / "MinionTypes.csv").open(encoding="utf-8-sig", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


def test_the_repository_holds_the_row():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_it_and_writes_nothing(taken_out):
    assert script.NAME not in [row[0] for row in _values(taken_out, script.SHEET)]
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out):
    report = script.apply(taken_out)
    assert report[-1] == "14 cell(s) written, and read back", report
    assert _values(taken_out, script.SHEET) == _values(script.WORKBOOK, script.SHEET)
    after_first = taken_out.read_bytes()
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"
    assert taken_out.read_bytes() == after_first


def test_no_other_sheet_is_written(taken_out):
    book = openpyxl.load_workbook(taken_out, read_only=True)
    others = [name for name in book.sheetnames if name != script.SHEET]
    before = {name: _values(taken_out, name) for name in others}
    assert script.main(["--workbook", str(taken_out)]) == 0
    assert {name: _values(taken_out, name) for name in others} == before


def test_a_row_holding_a_third_value_is_refused_and_nothing_is_saved(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    sheet = book[script.SHEET]
    header = [cell.value for cell in sheet[1]]
    (row,) = [r for r in range(2, sheet.max_row + 1) if sheet.cell(r, 1).value == script.NAME]
    sheet.cell(row, header.index("Base Health") + 1).value = 999
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="holds 999 for 'Base Health'"):
        script.apply(taken_out)


def test_take_out_refuses_a_copy_that_does_not_hold_it(taken_out):
    with pytest.raises(script.RulingError, match="cannot take it out"):
        script.take_out(taken_out)


def test_it_is_the_effigy_s_row_but_for_what_the_ruling_changes():
    """Read against the Effigy's row in `game/Data/MinionTypes.csv`: every column the same but the name, the health per
    level and the tags. The tags are the Effigy's without `Type.Deployable` and `Type.Gadget`."""
    types = _csv_types()
    effigy, decoy = types["Effigy"], types[script.NAME]
    differing = {column for column in effigy if effigy[column] != decoy[column]}
    assert differing == {"Name", "HealthPerLevel", "Tags"}, differing
    assert float(decoy["HealthPerLevel"]) == 0.0
    effigy_tags = [tag.strip() for tag in effigy["Tags"].split(",")]
    decoy_tags = [tag.strip() for tag in decoy["Tags"].split(",")]
    assert decoy_tags == [tag for tag in effigy_tags if tag not in ("Type.Deployable", "Type.Gadget")]
    assert decoy["Family"] == "Machine" and float(decoy["MoveSpeed"]) == 0.0 and float(decoy["BaseDamage"]) == 0.0


def test_the_game_spawns_it_by_this_name_at_this_health():
    """The game's type name is the row's, and the 300 the row states is the health the game sets on it."""
    source = MINION.with_suffix(".cpp").read_text(encoding="utf-8")
    assert re.search(r'FoulWakeDecoyTypeName = TEXT\("' + script.NAME + r'"\);', source)
    header = MINION.with_suffix(".h").read_text(encoding="utf-8")
    (health,) = re.findall(r"FoulWakeDecoyHealth = ([0-9.]+)f;", header)
    assert float(health) == float(_csv_types()[script.NAME]["BaseHealth"]) == 300.0


def test_the_tags_are_no_longer_taken_off_in_code():
    """With a row of its own, nothing strips the Effigy's machine tags: `DecoyTagsFrom` is gone."""
    for suffix in (".h", ".cpp"):
        assert "DecoyTagsFrom" not in MINION.with_suffix(suffix).read_text(encoding="utf-8"), suffix
