"""`tools/apply_heavy_no_cooldown_2026_12_16.py`, the Heavy skills' loss of their cooldowns, ruled 2026-12-16.

WHAT IS HELD:
  - the repository's workbook and the Berserker's tree file already hold the edit, and a run writes nothing;
  - taken out of a copy by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes
    it back, reproducing the repository's workbook value for value in every sheet and its tree file byte for byte, and
    a second run writes nothing. The copy leaves out the Heavy skills written since (`before_heavy_no_cooldown.py`);
  - a cell holding some third value is refused, and nothing is saved;
  - the script's literals are the two methods' figures: each built Heavy row's mana is 10 x its use time over its
    weapon's base attacks per second (`skill_costs.price`), its damage is `skill_damage.figures`', and the generated
    table holds each row as written;
  - the 38 rows are built Heavy rows, every one there was that day, and no built Heavy keeps a cooldown, the two traps
    included since the owner's "Players shouldn't have to test and figure out every little thing" (2026-12-16).

The game side is `Cataclysm.HeavyNoCooldown.`: `CataclysmHeavyNoCooldownTests.cpp` and five tests beside the fixtures
they use.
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

import apply_heavy_no_cooldown_2026_12_16 as script  # noqa: E402
import skill_costs  # noqa: E402
import skill_damage  # noqa: E402
from before_heavy_no_cooldown import empty_the_heavies_written_since  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"
TRAPS = {"Gut Wire", "Impaler"}


def _values(path: pathlib.Path) -> dict[str, list[tuple]]:
    """Every sheet's values, trailing empty rows dropped."""
    book = openpyxl.load_workbook(path, read_only=True)
    out = {}
    for sheet in book.worksheets:
        rows = [tuple(row) for row in sheet.iter_rows(values_only=True)]
        while rows and all(value is None for value in rows[-1]):
            rows.pop()
        out[sheet.title] = rows
    return out


@pytest.fixture(scope="module")
def as_then(tmp_path_factory) -> pathlib.Path:
    """The repository's workbook without the Heavy skills written since, whose Use Time the script does not write."""
    path = tmp_path_factory.mktemp("as_then") / script.WORKBOOK.name
    shutil.copyfile(script.WORKBOOK, path)
    empty_the_heavies_written_since(path)
    return path


@pytest.fixture(scope="module")
def taken_out(tmp_path_factory, as_then) -> pathlib.Path:
    """A folder holding copies of that workbook and the Berserker's tree file, with the script taken out."""
    folder = tmp_path_factory.mktemp("heavy_no_cooldown")
    shutil.copyfile(as_then, folder / script.WORKBOOK.name)
    shutil.copyfile(script.DOCS / script.BERSERKER_TREE, folder / script.BERSERKER_TREE)
    script.take_out(folder / script.WORKBOOK.name, folder)
    return folder


def _copy(taken_out: pathlib.Path, tmp_path: pathlib.Path) -> pathlib.Path:
    for name in (script.WORKBOOK.name, script.BERSERKER_TREE):
        shutil.copyfile(taken_out / name, tmp_path / name)
    return tmp_path


def _built_heavy_rows() -> dict[str, dict[str, str]]:
    with (DATA / "WeaponSkills.csv").open(encoding="utf-8", newline="") as handle:
        return {row["SkillName"]: row for row in csv.DictReader(handle) if row["Slot"] == "Heavy" and row["SkillName"]}


def test_the_repository_holds_the_edit():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_taken_out_a_check_reports_work_and_writes_nothing(taken_out, tmp_path):
    folder = _copy(taken_out, tmp_path)
    before = (folder / script.WORKBOOK.name).read_bytes(), (folder / script.BERSERKER_TREE).read_bytes()
    assert script.main(["--check", "--workbook", str(folder / script.WORKBOOK.name), "--trees", str(folder)]) == 1
    assert ((folder / script.WORKBOOK.name).read_bytes(), (folder / script.BERSERKER_TREE).read_bytes()) == before


def test_taken_out_the_tree_and_the_use_time_columns_are_gone(taken_out):
    assert script.BERSERKER_BEFORE in (taken_out / script.BERSERKER_TREE).read_bytes()
    book = openpyxl.load_workbook(taken_out / script.WORKBOOK.name, read_only=True)
    for name in ("Skill Slots", "Weapon Skills"):
        headers = {value for row in book[name].iter_rows(max_row=3, values_only=True) for value in row}
        assert script.USE_TIME not in headers, name


def test_a_run_reproduces_the_repository_and_a_second_writes_nothing(as_then, taken_out, tmp_path):
    folder = _copy(taken_out, tmp_path)
    workbook = folder / script.WORKBOOK.name
    assert _values(workbook) != _values(as_then)
    assert script.main(["--workbook", str(workbook), "--trees", str(folder)]) == 0
    assert _values(workbook) == _values(as_then)
    assert (folder / script.BERSERKER_TREE).read_bytes() == (script.DOCS / script.BERSERKER_TREE).read_bytes()
    assert script.apply(workbook, trees=folder)[-1] == "everything is already written; nothing written"


def test_a_third_value_is_refused_and_nothing_is_saved(taken_out, tmp_path):
    folder = _copy(taken_out, tmp_path)
    workbook = folder / script.WORKBOOK.name
    book = openpyxl.load_workbook(workbook)
    sheet = book["Skill Slots"]
    header_row, note = next((row[0].row, cell.column) for row in sheet.iter_rows(max_row=5) for cell in row
                            if cell.value == "Note")
    heavy = next(row[0].row for row in sheet.iter_rows(min_row=header_row + 1) if row[0].value == "Heavy")
    sheet.cell(heavy, note).value = "Some third note."
    book.save(workbook)
    before = workbook.read_bytes()
    assert script.main(["--workbook", str(workbook), "--trees", str(folder)]) == 2
    assert workbook.read_bytes() == before


def test_the_rows_are_built_heavies_and_no_built_heavy_keeps_a_cooldown():
    """The 38 were every built Heavy on 2026-12-16; a skill written since is not the script's and has none either."""
    built = _built_heavy_rows()
    assert {row.name for row in script.HEAVY_ROWS} <= set(built)
    assert len(script.HEAVY_ROWS) == 38
    with_a_cooldown = {name for name, row in built.items() if float(row["Cooldown"]) != 0}
    assert with_a_cooldown == set()
    # THE TWO TRAPS ARE AMONG THE ROWS, so the line above is asked of them too.
    assert TRAPS <= set(built)


def test_the_generated_table_holds_each_row_as_written():
    built = _built_heavy_rows()
    for row in script.HEAVY_ROWS:
        table = built[row.name]
        assert float(table["UseTime"]) == row.use_time, row.name
        assert float(table["Cooldown"]) == row.cooldown[1], row.name
        assert float(table["ManaCost"]) == row.mana[1], row.name
        if row.damage[1] is not None:
            assert float(table["DamagePercent"]) == row.damage[1], row.name
        assert table["ShapeParams"] == row.params[1], row.name
        assert table["SkillDescription"] == row.description[1], row.name


def test_each_mana_is_ten_a_second_of_use_at_its_weapons_base_speed():
    built = _built_heavy_rows()
    speeds = skill_costs.weapon_attacks_per_second()
    for row in script.HEAVY_ROWS:
        weapon = built[row.name]["WeaponType"]
        assert row.mana[1] == skill_costs.round_mana(10 * row.use_time / speeds[weapon]), row.name


def test_each_damage_is_the_methods_figure():
    figures = skill_damage.figures(skill_damage.csv_rows(), "Heavy")
    checked = 0
    for row in script.HEAVY_ROWS:
        if row.damage[1] is None:
            continue
        assert figures[row.name].damage == row.damage[1], row.name
        checked += 1
    # EVERY ROW OF THE SCRIPT BUT WILD LASH, WHOSE ROLL IS IN ITS PARAMS: 37, the two traps among them.
    assert checked == 37
