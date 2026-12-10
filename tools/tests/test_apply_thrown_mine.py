"""`tools/apply_thrown_mine_2026_12_10.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_skirmish_split.py` holds Skirmish's split. The repository's workbook holds the one. Taken
out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back,
reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some third value
is refused with nothing saved; rows moved by another branch are still found by their keys. And it is one flat row of
10 on `trap_thrown_metres`, scoped to "Item.Weapon.Dagger, Element.War, Slot.Special", at the pool's weight of 4.

NO LONGER THE LATEST OF THE ENCHANTMENT SCRIPTS: the Shield Bash throw (`tools/apply_shield_bash_throw_2026_12_09.py`)
appends after this one, so this round trip compares with a copy that has it taken out. The earlier scripts' tests take
this one out after the Shield Bash throw (`take_out` here, called from their fixtures and from
`without_the_war_trees_rows.py`).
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

import apply_shield_bash_throw_2026_12_09 as shield_bash  # noqa: E402
import apply_thrown_mine_2026_12_10 as script  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")


@pytest.fixture(scope="module")
def repository(tmp_path_factory) -> pathlib.Path:
    """The repository's workbook with the Shield Bash throw taken out: what this one was written against. It appends
    after this, so a round trip of this would append its own after it."""
    workbook = tmp_path_factory.mktemp("without_the_shield_bash_throw") / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    shield_bash.take_out(workbook)
    return workbook


@pytest.fixture
def taken_out(tmp_path, repository) -> pathlib.Path:
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(repository, workbook)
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


def test_the_repository_holds_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_it_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    assert report[-1] == "11 cell(s) written, and read back", report
    for name in SHEETS:
        assert _values(taken_out, name) == _values(repository, name), name
    after_first = taken_out.read_bytes()
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"
    assert taken_out.read_bytes() == after_first


def test_a_cell_holding_a_third_value_is_refused_and_nothing_is_saved(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    sheet = book["Enchantments"]
    (row,) = [r for r in range(2, sheet.max_row + 1)
              if sheet.cell(r, script.POSITIVES).value == script.SKILL_ENCHANTMENTS[0].sentence]
    sheet.cell(row, script.WEIGHT).value = 2
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="WAR-DAG-S-3 weight is 2"):
        script.apply(taken_out)


def test_rows_moved_by_another_branch_are_still_found_by_their_keys(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    for name in SHEETS:
        book[name].insert_rows(2, amount=2)
    book.save(taken_out)
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_that_does_not_hold_it(taken_out):
    with pytest.raises(script.RulingError, match="cannot take it out"):
        script.take_out(taken_out)


def test_it_is_one_flat_row_of_ten_scoped_to_proximity_mine(taken_out):
    """Written out, so a change to a figure, a tag or a stat shows here. The pool's "up to 10 metres"."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    key = script.SKILL_ENCHANTMENTS[0].key
    written = [tuple(row[headers[name]] for name in ("Stat", "Value Kind", "Value Low", "Value High",
                                                     "Required Tags"))
               for row in rows[1:] if row[headers["Enchantment"]] == key]
    assert written == [("trap_thrown_metres", "flat", 10, 10, "Item.Weapon.Dagger, Element.War, Slot.Special")]


def test_it_is_the_pool_s_weight_of_four():
    """`docs/Skill_Enchantments.md` gives WAR-DAG-S-3 a "Wt" of 4."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [4]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    (line,) = [each for each in pool.splitlines() if each.startswith("| WAR-DAG-S-3 |")]
    cells = [cell.strip() for cell in line.strip("|").split("|")]
    assert cells[1] == script.SKILL_ENCHANTMENTS[0].sentence
    assert cells[6] == "4", cells


def _skills() -> list[dict]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _tags(row: dict) -> set[str]:
    return {tag.strip() for tag in row["Tags"].split(",")}


def test_the_scope_names_proximity_mine_alone_and_keeps_gut_wire_out():
    """What the scope leans on, read from `game/Data/WeaponSkills.csv`: every skill carrying all three required tags is
    Proximity Mine, and Gut Wire, the other War dagger skill stating `PlacesTrap=1`, lacks `Slot.Special`. A War dagger
    special added later shows here, because the row would then reach it too."""
    required = {"Item.Weapon.Dagger", "Element.War", "Slot.Special"}
    reached = {row["SkillName"] for row in _skills() if required <= _tags(row)}
    assert reached == {"Proximity Mine"}, reached
    (gut_wire,) = [row for row in _skills() if row["SkillName"] == "Gut Wire"]
    assert {"Item.Weapon.Dagger", "Element.War"} <= _tags(gut_wire)
    assert "Slot.Special" not in _tags(gut_wire)
    assert "PlacesTrap=1" in gut_wire["ShapeParams"]


def test_proximity_mine_places_a_trap_so_it_has_a_trap_to_throw():
    """Only a row stating `PlacesTrap=1` reads the throw (`UCataclysmSkillTemplate::TrapThrownCm`)."""
    (row,) = [each for each in _skills() if each["SkillName"] == "Proximity Mine"]
    params = {piece.split("=", 1)[0].strip(): piece.split("=", 1)[1].strip()
              for piece in row["ShapeParams"].split(";") if "=" in piece}
    assert params.get("PlacesTrap") == "1", row["ShapeParams"]
