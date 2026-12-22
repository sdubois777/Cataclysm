"""`tools/apply_code_built_rows_batch14_2026_12_22.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_code_built_rows_batch13.py` held its seven before it stopped being the newest. The
repository's workbook holds the ten skill enchantments of the fourth batch, accepted 2026-12-21, a second one for each of
ten Heavy skills that had one. Taken out by the script's own `take_out`, `--check` reports work pending and writes
nothing; a run writes them back, reproducing the repository's two sheets value for value; a second run writes nothing; a
cell holding some third value is refused with nothing saved; rows moved by another branch are still found by their keys.
And the fifteen effect rows are written out below, each flat, with no action, no condition and no tag row, scoped to its
one skill, at the pool's weights.

THE STATS ARE THE GAME'S. Each row's stat is named in game code outside the tests (`TEXT("<stat>")` in a `.cpp`), so a
row naming a stat the game was renamed away from fails here, not silently in play. The Unreal group
`Cataclysm.FourthSkillEnchantment.` gives the ten by hand.

THE SCOPE TEST READS THE SCOPE FROM THE SCRIPT, not from a tag list of its own, so a change to the script's scope
reaches it.

THE SCRIPTS THAT WROTE AFTER THIS ONE are taken out of a copy first, the latest first, from the one list in
`tools/tests/enchantment_scripts_in_order.py`, so this round trip compares with the workbook as this script found it.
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
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import apply_code_built_rows_batch14_2026_12_22 as script  # noqa: E402
from apply_skill_enchantments_2026_12_04 import POSITIVES, WEIGHT  # noqa: E402
from enchantment_scripts_in_order import take_out_after, take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")
SKILLS = (
    'Sundering Arc',
    'Gut Wire',
    'Molten Crush',
    'Emberpierce',
    'Molten Cleave',
    'Searing Hook',
    'Soul Lash',
    'Backswing',
    'Compel',
    'Marrow Lance',
)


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


def test_the_repository_holds_the_ten():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_them_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    assert report[-1].endswith("cell(s) written, and read back"), report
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
              if sheet.cell(r, POSITIVES).value == script.SKILL_ENCHANTMENTS[-1].sentence]
    sheet.cell(row, WEIGHT).value = 9
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="DTH-STF-H-1 weight is 9"):
        script.apply(taken_out)


def test_rows_moved_by_another_branch_are_still_found_by_their_keys(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    for name in SHEETS:
        book[name].insert_rows(2, amount=2)
    book.save(taken_out)
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_that_does_not_hold_them(taken_out):
    with pytest.raises(script.RulingError, match="cannot take them out"):
        script.take_out(taken_out)


def test_the_15_effect_rows_are_written_as_ruled(taken_out):
    """Written out, so a change to a stat, a figure, the kind or a tag shows here. Each row's stat, value and scope are
    the ones its own `docs/DECISIONS.md` entry records. No action, no condition, no tag row, all flat."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    keys = [each.key for each in script.ALL_ENCHANTMENTS]
    stated = ("Enchantment", "Effect", "Stat", "Value Kind", "Value Low", "Value High", "Required Tags")
    own = [row for row in rows[1:] if row[headers["Enchantment"]] in keys]
    assert [(keys.index(row[headers["Enchantment"]]),) + tuple(row[headers[name]] for name in stated[2:]) for row in own] == [
        (0, "strike_onto_one_armoured_percent_per_other", "flat", 25, 25, "Item.Weapon.Greataxe, Element.War, Slot.Heavy"),  # WAR-GAX-H-6
        (1, "trap_cuts_each_for_seconds", "flat", 5, 5, "Item.Weapon.Dagger, Element.War, Slot.Heavy"),  # WAR-DAG-H-2
        (2, "strike_more_to_the_downed_percent", "flat", 60, 60, "Item.Weapon.Warhammer, Element.Demonic, Slot.Heavy"),  # DEM-HAM-H-5
        (2, "strike_keeps_down_longer_seconds", "flat", 2, 2, "Item.Weapon.Warhammer, Element.Demonic, Slot.Heavy"),  # DEM-HAM-H-5
        (3, "strike_wound_bursts_percent", "flat", 60, 80, "Item.Weapon.Dagger, Element.Demonic, Slot.Heavy"),  # DEM-DAG-H-1
        (3, "strike_wound_burst_metres", "flat", 2.5, 2.5, "Item.Weapon.Dagger, Element.Demonic, Slot.Heavy"),  # DEM-DAG-H-1
        (4, "strike_from_own_ground_metres", "flat", 8, 8, "Item.Weapon.Greataxe, Element.Demonic, Slot.Heavy"),  # DEM-GAX-H-6
        (4, "strike_from_own_ground_percent", "flat", 50, 50, "Item.Weapon.Greataxe, Element.Demonic, Slot.Heavy"),  # DEM-GAX-H-6
        (5, "strike_carries_you_to_last_striker_metres", "flat", 10, 10, "Item.Weapon.Fist, Element.Demonic, Slot.Heavy"),  # DEM-FST-H-1
        (6, "strike_moves_necrosis_metres", "flat", 4, 4, "Item.Weapon.Whip, Element.Death, Slot.Heavy"),  # DTH-WHP-H-7
        (7, "hold_walk_speed_percent", "flat", 30, 30, "Item.Weapon.Greatsword, Element.Demonic, Slot.Heavy"),  # DEM-GS-H-2
        (7, "shape_charge_time", "flat", 1, 1, "Item.Weapon.Greatsword, Element.Demonic, Slot.Heavy"),  # DEM-GS-H-2
        (8, "projectile_arcs_on_to", "flat", 2, 3, "Item.Weapon.Staff, Element.Demonic, Slot.Heavy"),  # DEM-STF-H-2
        (8, "projectile_arcs_on_metres", "flat", 6, 6, "Item.Weapon.Staff, Element.Demonic, Slot.Heavy"),  # DEM-STF-H-2
        (9, "detonated_minions_lance_metres", "flat", 8, 8, "Item.Weapon.Staff, Element.Death, Slot.Heavy"),  # DTH-STF-H-1
    ]
    # EVERY OTHER CELL OF THE FIFTEEN IS EMPTY: no action, condition, cooldown or tag is written.
    assert [name for row in own for name, index in headers.items() if name not in stated and row[index] is not None] == []


def test_no_other_sheet_is_written(taken_out):
    """The script writes the two enchantment sheets and nothing else: every other sheet is the same before and after a
    run."""
    book = openpyxl.load_workbook(taken_out, read_only=True)
    others = [name for name in book.sheetnames if name not in SHEETS]
    before = {name: _values(taken_out, name) for name in others}
    assert script.main(["--workbook", str(taken_out)]) == 0
    assert {name: _values(taken_out, name) for name in others} == before


@pytest.mark.parametrize("stat", sorted({dict(row)["Stat"] for each in script.ALL_ENCHANTMENTS
                                         for row in each.effects if "Stat" in dict(row)}))
def test_each_stat_is_named_in_game_code(stat):
    """The game names every row's stat in a `.cpp` outside the tests, as a string the code passes, not only in a
    comment."""
    source = REPO_ROOT / "game" / "Source" / "Cataclysm"
    named = sorted(path.name for path in source.rglob("*.cpp")
                   if "Tests" not in path.parts and re.search(rf'TEXT\("{stat}"\)', path.read_text(encoding="utf-8")))
    # `CataclysmPlayerClassStats.cpp` only lists the stat; the reader is in another file.
    assert set(named) - {"CataclysmPlayerClassStats.cpp"}, (stat, named)


def test_they_are_the_pool_s_sentences_and_weights():
    """`docs/Skill_Enchantments.md` gives each of the ten this sentence and its "Wt"."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [3, 3, 3, 2, 2, 3, 3, 3, 2, 1]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    for each in script.SKILL_ENCHANTMENTS:
        (line,) = [one for one in pool.splitlines() if one.startswith(f"| {each.pool_id} |")]
        cells = [cell.strip() for cell in line.strip("|").split("|")]
        assert cells[1] == each.sentence, each.pool_id
        assert cells[6] == str(each.weight), (each.pool_id, cells)


@pytest.mark.parametrize("index, skill", list(enumerate(SKILLS)))
def test_each_scope_names_its_one_skill(index, skill):
    """The script's own scope, read against `game/Data/WeaponSkills.csv`: every skill carrying all its tags is the one
    named."""
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        skills = list(csv.DictReader(handle))
    required = {tag.strip() for tag in script.SKILL_ENCHANTMENTS[index].skill_tags.split(",")}
    reached = [row["SkillName"] for row in skills if required <= {tag.strip() for tag in row["Tags"].split(",")}]
    assert reached == [skill], reached
