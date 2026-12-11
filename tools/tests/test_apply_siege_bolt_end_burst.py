"""`tools/apply_siege_bolt_end_burst_2026_12_06.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_shotgun_enchantments.py` holds the shotgun three. The repository's workbook holds the
one. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it
back, reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some third
value is refused with nothing saved; rows moved by another branch are still found by their keys. And it is two flat
rows, the burst's 3 metres and its 50%, scoped to Siege Bolt's three tags, at the pool's weight of 3.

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

import apply_siege_bolt_end_burst_2026_12_06 as script  # noqa: E402
from enchantment_scripts_in_order import take_out_after, take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")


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


def test_the_repository_holds_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_it_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    assert report[-1] == "18 cell(s) written, and read back", report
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
    sheet.cell(row, script.WEIGHT).value = 4
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="WAR-2HXB-H-4 weight is 4"):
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


def test_it_is_the_burst_s_two_flat_rows_scoped_to_siege_bolt(taken_out):
    """Written out, so a change to a figure, a tag or a stat shows here. The pool's 3 metres and 50%."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    key = script.SKILL_ENCHANTMENTS[0].key
    written = [tuple(row[headers[name]] for name in ("Stat", "Value Kind", "Value Low", "Value High",
                                                     "Required Tags"))
               for row in rows[1:] if row[headers["Enchantment"]] == key]
    tags = "Item.Weapon.2HCrossbow, Element.War, Slot.Heavy"
    assert written == [
        ("projectile_end_burst_metres", "flat", 3, 3, tags),
        ("projectile_end_burst_damage", "flat", 50, 50, tags),
    ]


def test_it_is_the_pool_s_weight_of_three():
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [3]


def test_siege_bolt_carries_the_row_s_tags_pierces_and_bleeds_on_every_blow():
    """What the sentence leans on, read from `game/Data/WeaponSkills.csv`: Siege Bolt carries the three tags the rows
    require and `Type.Projectile`, which scopes the stat lines it is asked with; its shot pierces, so it is one a burst
    is read for; and it states `Ailment=Bleed` with no `AilmentChance`, so every blow of it, the burst's included,
    bleeds. A skill row that changes any of these shows here."""
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        (row,) = [each for each in csv.DictReader(handle) if each["SkillName"] == "Siege Bolt"]
    tags = {tag.strip() for tag in row["Tags"].split(",")}
    assert {"Item.Weapon.2HCrossbow", "Element.War", "Slot.Heavy", "Type.Projectile"} <= tags, tags
    params = {part.split("=")[0].strip(): part.split("=")[1].strip()
              for part in row["ShapeParams"].split(";") if "=" in part}
    assert int(params.get("Pierce", "0")) > 0, params
    assert params.get("Ailment") == "Bleed", params
    assert "AilmentChance" not in params, params
