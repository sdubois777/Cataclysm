"""`tools/apply_none_spared_kill_throws_2026_12_09.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_conflagration_burn_count.py` holds Conflagration's. The repository's workbook holds the one.
Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back,
reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some third value
is refused with nothing saved; rows moved by another branch are still found by their keys. And it is one flat row of
6-10 on `rack_throws_added_by_kills`, scoped to "Item.Weapon.Crossbow, Element.Death, Slot.Ultimate", at the pool's
weight of 1.

NO LONGER THE LATEST OF THE ENCHANTMENT SCRIPTS: War's batch 1 of 2026-12-09
(`tools/apply_war_skill_enchantments_batch1_2026_12_09.py`), batch 2 of the same day
(`tools/apply_skill_enchantments_batch2_2026_12_09.py`), Skirmish's split of the same day
(`tools/apply_skirmish_split_2026_12_09.py`), batch 3 (`tools/apply_skill_enchantments_batch3_2026_12_09.py`), the
thrown mine of 2026-12-10 (`tools/apply_thrown_mine_2026_12_10.py`) and the Shield Bash throw
(`tools/apply_shield_bash_throw_2026_12_09.py`) append after
this one, so this round trip compares with a copy that has all six taken out. The earlier scripts'
tests take this one out first (`take_out` here, called from their
fixtures and from `without_the_war_trees_rows.py`).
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

import apply_none_spared_kill_throws_2026_12_09 as script  # noqa: E402
import apply_war_skill_enchantments_batch1_2026_12_09 as war_batch1  # noqa: E402
import apply_skill_enchantments_batch2_2026_12_09 as batch2  # noqa: E402
import apply_skill_enchantments_batch3_2026_12_09 as batch3  # noqa: E402
import apply_thrown_mine_2026_12_10 as thrown_mine  # noqa: E402
import apply_shield_bash_throw_2026_12_09 as shield_bash  # noqa: E402
import apply_skirmish_split_2026_12_09 as skirmish_split  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")


@pytest.fixture(scope="module")
def repository(tmp_path_factory) -> pathlib.Path:
    """The repository's workbook with the Shield Bash throw, then the thrown mine of 2026-12-10, then batch 3, Skirmish's split, batch 2 and War's
    batch 1 of skill enchantments of 2026-12-09 taken out, the latest first: what this one was written against. All
    six append after this, so a round trip of this would append its own after them."""
    workbook = tmp_path_factory.mktemp("without_war_batch_1") / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    shield_bash.take_out(workbook)
    thrown_mine.take_out(workbook)
    batch3.take_out(workbook)
    skirmish_split.take_out(workbook)
    batch2.take_out(workbook)
    war_batch1.take_out(workbook)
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
    sheet.cell(row, script.WEIGHT).value = 4
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="DTH-XB-U-1 weight is 4"):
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


def test_it_is_one_flat_row_of_six_to_ten_scoped_to_none_spared(taken_out):
    """Written out, so a change to a figure, a tag or a stat shows here. The pool's "up to 6-10 more"."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    key = script.SKILL_ENCHANTMENTS[0].key
    written = [tuple(row[headers[name]] for name in ("Stat", "Value Kind", "Value Low", "Value High",
                                                     "Required Tags"))
               for row in rows[1:] if row[headers["Enchantment"]] == key]
    assert written == [("rack_throws_added_by_kills", "flat", 6, 10,
                        "Item.Weapon.Crossbow, Element.Death, Slot.Ultimate")]


def test_it_is_the_pool_s_weight_of_one():
    """`docs/Skill_Enchantments.md` gives DTH-XB-U-1 a "Wt" of 1, rarest and strongest."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [1]


def _skills() -> list[dict]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _tags(row: dict) -> set[str]:
    return {tag.strip() for tag in row["Tags"].split(",")}


def test_the_scope_names_none_spared_alone_and_keeps_every_other_death_ultimate_out():
    """What the scope leans on, read from `game/Data/WeaponSkills.csv`: every skill carrying all three required tags is
    None Spared, and at least one other Death ultimate exists and lacks `Item.Weapon.Crossbow`. A Death crossbow
    ultimate added later shows here, because the row would then reach it too."""
    required = {"Item.Weapon.Crossbow", "Element.Death", "Slot.Ultimate"}
    reached = {row["SkillName"] for row in _skills() if required <= _tags(row)}
    assert reached == {"None Spared"}, reached
    others = [row["SkillName"] for row in _skills()
              if {"Element.Death", "Slot.Ultimate"} <= _tags(row) and row["SkillName"] != "None Spared"]
    assert others, "no other Death ultimate to keep out"


def test_none_spared_is_a_rack_so_a_kill_has_a_volley_to_add_to():
    """None Spared's own row states a `Count` above 1 and an `Interval`, which is what makes a projectile skill a rack
    (`UCataclysmProjectileSkill::ThrowsRepeatedly`). Only a rack reads the cap; a single throw has no volley."""
    (row,) = [each for each in _skills() if each["SkillName"] == "None Spared"]
    params = {part.split("=")[0].strip(): part.split("=")[1].strip()
              for part in row["ShapeParams"].split(";") if "=" in part}
    assert int(params.get("Count", "0")) > 1, params
    assert float(params.get("Interval", "0")) > 0, params
