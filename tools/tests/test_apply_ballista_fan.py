"""`tools/apply_ballista_fan_2026_12_10.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_thrown_mine.py` holds the thrown mine. The repository's workbook holds the column and the
one. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back,
reproducing the repository's three sheets value for value; a second run writes nothing; a cell holding some third value
is refused with nothing saved; rows moved by another branch are still found by their keys. And the fan is two flat rows,
2-4 extra bolts and 40 less, scoped to "Item.Weapon.Spear, Element.War, Slot.Special", at the pool's weight of 1, and
the Ballista alone has a bolt speed, 4000.

THE SCRIPTS THAT WROTE AFTER THIS ONE are taken out of a copy first, the latest first, from the one list in
`tools/tests/enchantment_scripts_in_order.py`, so this round trip compares with the workbook as this script
found it.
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

import apply_ballista_fan_2026_12_10 as script  # noqa: E402
import generate_datatables as generator  # noqa: E402
from enchantment_scripts_in_order import take_out_after, take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects", "Minion Types")


@pytest.fixture(scope="module")
def repository(tmp_path_factory) -> pathlib.Path:
    """The repository's workbook with every enchantment script that wrote after this one taken out, the latest
    first (`enchantment_scripts_in_order.py`): what this one was written against."""
    workbook = tmp_path_factory.mktemp("as_this_script_found_it") / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    take_out_after(script.__name__, workbook)
    return workbook


@pytest.fixture
def taken_out(tmp_path, repository) -> pathlib.Path:
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(repository, workbook)
    take_out_once(script, workbook)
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


def test_the_repository_holds_the_column_and_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_it_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    assert report[-1] == "20 cell(s) written, and read back", report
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
    sheet.cell(row, script.WEIGHT).value = 3
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="WAR-SPR-S-1 weight is 3"):
        script.apply(taken_out)


def test_a_bolt_speed_holding_a_third_value_is_refused(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    sheet = book["Minion Types"]
    headers = {str(cell.value): cell.column for cell in sheet[1] if cell.value is not None}
    (row,) = [r for r in range(2, sheet.max_row + 1) if sheet.cell(r, headers["Minion Type"]).value == "Ballista"]
    sheet.cell(row, headers[script.BOLT_SPEED_COLUMN]).value = 3000
    book.save(taken_out)
    with pytest.raises(script.RulingError, match="Ballista Bolt Speed Cm Per Second is 3000"):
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


def test_the_fan_is_two_flat_rows_scoped_to_ballista(taken_out):
    """Written out, so a change to a figure, a tag or a stat shows here."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    key = script.SKILL_ENCHANTMENTS[0].key
    written = [tuple(row[headers[name]] for name in ("Stat", "Value Kind", "Value Low", "Value High",
                                                     "Required Tags"))
               for row in rows[1:] if row[headers["Enchantment"]] == key]
    scope = "Item.Weapon.Spear, Element.War, Slot.Special"
    assert written == [("machine_extra_bolts", "flat", 2, 4, scope),
                       ("machine_extra_bolt_less_percent", "flat", 40, 40, scope)]


def test_only_the_ballista_has_a_bolt_speed_and_it_is_4000():
    """Read from `game/Data/MinionTypes.csv`, which the generator writes from the sheet."""
    with (REPO_ROOT / "game" / "Data" / "MinionTypes.csv").open(encoding="utf-8-sig", newline="") as handle:
        speeds = {row["Name"]: float(row["BoltSpeedCmPerSecond"]) for row in csv.DictReader(handle)}
    assert {name: speed for name, speed in speeds.items() if speed} == {"Ballista": 4000.0}


def test_the_column_name_is_the_generators():
    assert script.BOLT_SPEED_COLUMN == generator.MINION_BOLT_SPEED_COLUMN


def test_it_is_the_pool_s_weight_of_one():
    """`docs/Skill_Enchantments.md` gives WAR-SPR-S-1 a "Wt" of 1."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [1]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    (line,) = [each for each in pool.splitlines() if each.startswith("| WAR-SPR-S-1 |")]
    cells = [cell.strip() for cell in line.strip("|").split("|")]
    assert cells[1] == script.SKILL_ENCHANTMENTS[0].sentence
    assert cells[6] == "1", cells


def _skills() -> list[dict]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _tags(row: dict) -> set[str]:
    return {tag.strip() for tag in row["Tags"].split(",")}


def test_the_scope_names_ballista_alone_and_keeps_iron_fortress_out():
    """What the scope leans on, read from `game/Data/WeaponSkills.csv`: every skill carrying all three required tags is
    Ballista, and Iron Fortress, which places ballistas too, lacks `Slot.Special` (the plan's J6)."""
    required = {"Item.Weapon.Spear", "Element.War", "Slot.Special"}
    reached = {row["SkillName"] for row in _skills() if required <= _tags(row)}
    assert reached == {"Ballista"}, reached
    (fortress,) = [row for row in _skills() if row["SkillName"] == "Iron Fortress"]
    assert {"Item.Weapon.Spear", "Element.War"} <= _tags(fortress)
    assert "Slot.Special" not in _tags(fortress)
    assert "Ballista" in fortress["ShapeParams"]
