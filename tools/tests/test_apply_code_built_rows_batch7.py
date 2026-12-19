"""`tools/apply_code_built_rows_batch7_2026_12_18.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_code_built_rows_batch6.py` held its five before it stopped being the newest. The
repository's workbook holds four of the five skill enchantments of Demonic's second delivery batch, built in code on
2026-12-18: Buried Fire, Reel, Compel and Thicket. Taken out by the script's own `take_out`, `--check` reports work
pending and writes nothing; a run writes them back, reproducing the repository's two sheets value for value; a second
run writes nothing; a cell holding some third value is refused with nothing saved; rows moved by another branch are
still found by their keys. And the four effect rows are written out below, no action and no tag row, each scoped to
its one skill, at the pool's weights.

MOLTEN CLEAVE IS NOT CHANGED HERE, NEITHER ITS OWN ROW NOR ITS ENCHANTMENT. The coordinating session ruled on
2026-12-18 that its two cells, `GroundAcrossArc=1` and `GroundRadius=1.5`, and the repricing they bring are their own
change after this batch, because they move the base skill's damage for every player; and that the forward-line row
(DEM-GAX-H-1) goes with them, because it is laid `GroundRadius` wide either side and at 4 m it would lay a round patch,
not its 8 m line. Tests below hold that this script leaves Molten Cleave's row alone and writes no forward-line row.

THE STATS ARE THE GAME'S. Each row's stat is named in game code outside the tests (`TEXT("<stat>")` in a `.cpp`), so a
row naming a stat the game was renamed away from fails here, not silently in play. The Unreal group
`Cataclysm.DemonicDeliveryTwo.` gives each row by hand.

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

import apply_code_built_rows_batch7_2026_12_18 as script  # noqa: E402
from apply_skill_enchantments_2026_12_04 import POSITIVES, WEIGHT  # noqa: E402
from enchantment_scripts_in_order import take_out_after, take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")
SKILLS = ("Buried Fire", "Reel", "Compel", "Thicket")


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


def test_the_repository_holds_the_four():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_them_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    assert report[-1] == "44 cell(s) written, and read back", report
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
              if sheet.cell(r, POSITIVES).value == script.SKILL_ENCHANTMENTS[3].sentence]
    sheet.cell(row, WEIGHT).value = 9
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="DEM-SPR-U-5 weight is 9"):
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


def test_the_four_effect_rows_are_written_as_ruled(taken_out):
    """Written out, so a change to a stat, a figure, the kind or a tag shows here. They are the ones the 2026-12-18
    entry "Demonic skill enchantments, the second delivery batch" of `docs/DECISIONS.md` lists under "The rows, as the
    workbook turn is to write them". No range, no action, no condition, no tag row."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    keys = [each.key for each in script.ALL_ENCHANTMENTS]
    columns = ("Stat", "Value Kind", "Value Low", "Value High", "Required Tags", "Action", "Action Event",
               "Condition", "Trigger Cooldown", "Adds Tags", "Removes Tags")
    written = [(keys.index(row[headers["Enchantment"]]),) + tuple(row[headers[name]] for name in columns)
               for row in rows[1:] if row[headers["Enchantment"]] in keys]
    no = None
    buried_fire = "Item.Weapon.Greatsword, Element.Demonic, Slot.Special"
    reel = "Item.Weapon.Whip, Element.Demonic, Slot.Movement"
    compel = "Item.Weapon.Staff, Element.Demonic, Slot.Heavy"
    thicket = "Item.Weapon.Spear, Element.Demonic, Slot.Ultimate"
    assert written == [
        (0, "planted_weapon_recall_strikes_the_line", "flat", 1, 1, buried_fire, no, no, no, no, no, no),
        (1, "movement_hauls_the_enemy_in", "flat", 1, 1, reel, no, no, no, no, no, no),
        (2, "projectile_cast_through_commanded", "flat", 1, 1, compel, no, no, no, no, no, no),
        (3, "terrain_thicket_line_metres", "flat", 30, 30, thicket, no, no, no, no, no, no),
    ]


def test_the_forward_line_row_waits_for_the_width_it_needs():
    """DEM-GAX-H-1's row is not written here: the coordinating session's ruling of 2026-12-18 moves it to
    `fix/molten-cleave-line-across-arc`, with Molten Cleave's `GroundRadius=1.5`. No row of this script names its stat,
    and the repository's effect table holds none either until that change."""
    assert all(dict(row)["Stat"] != "ground_forward_line_metres"
               for each in script.ALL_ENCHANTMENTS for row in each.effects)
    with (REPO_ROOT / "game" / "Data" / "EnchantmentEffects.csv").open(encoding="utf-8-sig", newline="") as handle:
        assert [row["Name"] for row in csv.DictReader(handle) if row["Stat"] == "ground_forward_line_metres"] == []


def test_molten_cleave_s_own_row_is_left_as_it_was(taken_out):
    """The two cells of Molten Cleave's own row, `GroundAcrossArc=1` and `GroundRadius=1.5`, are a later change of
    their own (the coordinating session's ruling of 2026-12-18), so this script writes no cell of the Weapon Skills
    sheet: that sheet is the same before and after a run."""
    before = _values(taken_out, "Weapon Skills")
    assert script.main(["--workbook", str(taken_out)]) == 0
    assert _values(taken_out, "Weapon Skills") == before


@pytest.mark.parametrize("stat", sorted({dict(row)["Stat"] for each in script.ALL_ENCHANTMENTS
                                         for row in each.effects}))
def test_each_stat_is_named_in_game_code(stat):
    """The game names every row's stat in a `.cpp` outside the tests, as a string the code passes, not only in a
    comment."""
    source = REPO_ROOT / "game" / "Source" / "Cataclysm"
    named = sorted(path.name for path in source.rglob("*.cpp")
                   if "Tests" not in path.parts and re.search(rf'TEXT\("{stat}"\)', path.read_text(encoding="utf-8")))
    # `CataclysmPlayerClassStats.cpp` only lists the stat; the reader is in another file.
    assert set(named) - {"CataclysmPlayerClassStats.cpp"}, (stat, named)


def test_they_are_the_pool_s_sentences_and_weights():
    """`docs/Skill_Enchantments.md` gives each of the four this sentence and its "Wt": 2, 2, 3 and 3."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [2, 2, 3, 3]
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
