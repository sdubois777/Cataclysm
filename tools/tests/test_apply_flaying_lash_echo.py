"""`tools/apply_flaying_lash_echo_2026_12_10.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_earthquake_star.py` holds the star. The repository's workbook holds the one. Taken out by
the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back, reproducing the
repository's two sheets value for value; a second run writes nothing; a cell holding some third value is refused with
nothing saved; rows moved by another branch are still found by their keys. And the second crack is one
`echo_hit_later` row on `hit_dealt`, 50 to 70, 0.4 seconds later, with no Trigger Cooldown, scoped to Flaying Lash
alone, at the pool's weight of 3.

THE SCOPE TEST READS THE SCOPE FROM THE SCRIPT, not from a tag list of its own, so a change to the script's scope
reaches it. Earthquake's scope test names its tags itself, so a break in that script's scope never reached it.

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
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import apply_flaying_lash_echo_2026_12_10 as script  # noqa: E402
import generate_datatables as generator  # noqa: E402
from apply_skill_enchantments_2026_12_04 import POSITIVES, WEIGHT  # noqa: E402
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
    assert report[-1] == "12 cell(s) written, and read back", report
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
              if sheet.cell(r, POSITIVES).value == script.SKILL_ENCHANTMENTS[0].sentence]
    sheet.cell(row, WEIGHT).value = 1
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="WAR-WHP-H-4 weight is 1"):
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


def test_the_second_crack_is_one_echo_hit_later_row_scoped_to_flaying_lash(taken_out):
    """Written out, so a change to a figure, a tag, the event or the delay shows here. The Trigger Cooldown cell is
    empty: `echo_hit_later` takes no default, so each crack has its own second crack."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    key = script.SKILL_ENCHANTMENTS[0].key
    columns = ("Stat", "Value Kind", "Value Low", "Value High", "Required Tags", "Action", "Action Event",
               "Event Value", "Trigger Cooldown")
    written = [tuple(row[headers[name]] for name in columns) for row in rows[1:] if row[headers["Enchantment"]] == key]
    assert written == [(None, None, 50, 70, "Item.Weapon.Whip, Element.War, Slot.Heavy", "echo_hit_later",
                        "hit_dealt", 0.4, None)]


def test_the_action_is_the_generators_and_takes_no_default_trigger_cooldown():
    assert generator.ECHO_HIT_LATER_ACTION == "echo_hit_later"
    assert "echo_hit_later" in generator.ACTIONS_WITH_NO_DEFAULT_TRIGGER_COOLDOWN


def test_it_is_the_pool_s_sentence_and_weight_of_three():
    """`docs/Skill_Enchantments.md` gives WAR-WHP-H-4 this sentence and a "Wt" of 3."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [3]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    (line,) = [each for each in pool.splitlines() if each.startswith("| WAR-WHP-H-4 |")]
    cells = [cell.strip() for cell in line.strip("|").split("|")]
    assert cells[1] == script.SKILL_ENCHANTMENTS[0].sentence
    assert cells[6] == "3", cells


def test_the_scope_names_flaying_lash_alone():
    """The script's own scope, read against `game/Data/WeaponSkills.csv`: every skill carrying all its tags is Flaying
    Lash. The other War whip skills and the other whips' heavies each lack one of the three."""
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        skills = list(csv.DictReader(handle))
    required = {tag.strip() for tag in script.SKILL_ENCHANTMENTS[0].skill_tags.split(",")}
    reached = [row["SkillName"] for row in skills if required <= {tag.strip() for tag in row["Tags"].split(",")}]
    assert reached == ["Flaying Lash"], reached
