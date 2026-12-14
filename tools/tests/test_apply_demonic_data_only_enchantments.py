"""`tools/apply_demonic_data_only_enchantments_2026_12_14.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_code_built_rows_batch2.py` held its ten. The repository's workbook holds the six Demonic
enchantments the coordinating session approved on 2026-12-14. Taken out by the script's own `take_out`, `--check` reports
work pending and writes nothing; a run writes them back, reproducing the repository's two sheets value for value; a
second run writes nothing; a cell holding some third value is refused with nothing saved; rows moved by another branch
are still found by their keys. And the eleven effect rows are written out below, no action and no tag row, each
enchantment scoped to its one skill, at the pool's weights.

THE STATS ARE THE GAME'S. Every row's stat is named in game code outside the tests (`TEXT("<stat>")` in a `.cpp`), so a
row naming a stat the game was renamed away from fails here, not silently in play. The shape stats are read by
`CataclysmShapeParamRows.cpp` (issue #3098). In `CataclysmDemonicDataOnlyTests.cpp`, the Unreal group
`Cataclysm.SkillEnchantmentRows.` reads each worn row reaching its one skill, and `Cataclysm.DemonicDataOnly.` shows each
shape stat no shipped row had used before doing what its sentence says in a world.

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

import apply_demonic_data_only_enchantments_2026_12_14 as script  # noqa: E402
from apply_skill_enchantments_2026_12_04 import POSITIVES, WEIGHT  # noqa: E402
from enchantment_scripts_in_order import take_out_after, take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")
SKILLS = ("Nail Down", "Anathema", "Inexorable", "Summon Imp", "Butcher's Bill", "Crater")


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


def test_the_repository_holds_the_six():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_them_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    assert report[-1] == "101 cell(s) written, and read back", report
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
              if sheet.cell(r, POSITIVES).value == script.SKILL_ENCHANTMENTS[2].sentence]
    sheet.cell(row, WEIGHT).value = 2
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="DEM-GS-M-3 weight is 2"):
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


def test_the_eleven_effect_rows_are_written_as_ruled(taken_out):
    """Written out, so a change to a stat, a figure, the kind or a tag shows here. The values are the coordinating
    session's approval of 2026-12-14: Nail Down's leap and 3 more targets, Anathema's pull, Inexorable's and Crater's
    100% increased range, Summon Imp's one more imp at 40% less duration, Butcher's Bill's interval at 50% less, and
    Crater's 60% more damage and 10% of current health. No action, no condition, no tag row."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    keys = [each.key for each in script.SKILL_ENCHANTMENTS]
    columns = ("Stat", "Value Kind", "Value Low", "Value High", "Required Tags", "Action", "Action Event",
               "Condition", "Trigger Cooldown", "Adds Tags", "Removes Tags")
    written = [(keys.index(row[headers["Enchantment"]]),) + tuple(row[headers[name]] for name in columns)
               for row in rows[1:] if row[headers["Enchantment"]] in keys]
    no = None
    nail_down = "Item.Weapon.Spear, Element.Demonic, Slot.Movement"
    imp = "Item.Weapon.Staff, Element.Demonic, Slot.Special"
    crater = "Item.Weapon.Warhammer, Element.Demonic, Slot.Movement"
    assert written == [
        (0, "shape_mode_leap", "flat", 1, 1, nail_down, no, no, no, no, no, no),
        (0, "shape_max_targets", "flat", 3, 3, nail_down, no, no, no, no, no, no),
        (1, "shape_forced_movement_pull", "flat", 1, 1, "Item.Weapon.Wand, Element.Demonic, Slot.Ultimate",
         no, no, no, no, no, no),
        (2, "skill_range", "increased", 100, 100, "Item.Weapon.Greatsword, Element.Demonic, Slot.Movement",
         no, no, no, no, no, no),
        (3, "shape_count", "flat", 1, 1, imp, no, no, no, no, no, no),
        (3, "shape_duration", "more", -40, -40, imp, no, no, no, no, no, no),
        (4, "shape_interval", "more", -50, -50, "Item.Weapon.Axe, Element.Demonic, Slot.Ultimate",
         no, no, no, no, no, no),
        (5, "skill_range", "increased", 100, 100, crater, no, no, no, no, no, no),
        (5, "attack_damage", "more", 60, 60, crater, no, no, no, no, no, no),
        (5, "spell_damage", "more", 60, 60, crater, no, no, no, no, no, no),
        (5, "added_health_cost_of_current", "flat", 10, 10, crater, no, no, no, no, no, no),
    ]


@pytest.mark.parametrize("stat", sorted({dict(row)["Stat"] for each in script.SKILL_ENCHANTMENTS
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
    """`docs/Skill_Enchantments.md` gives each of the six this sentence and its "Wt": 2, 2, 1, 3, 3 and 2."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [2, 2, 1, 3, 3, 2]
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
