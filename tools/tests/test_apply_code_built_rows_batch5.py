"""`tools/apply_code_built_rows_batch5_2026_12_16.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_code_built_rows_batch4.py` held its ten. The repository's workbook holds the four skill
enchantments of Death's batch 4, built in code in #3374, and the generic "Your hits cannot be evaded" for weapons and
gloves (2026-12-16). Taken out by the script's own `take_out`, `--check` reports
work pending and writes nothing; a run writes them back, reproducing the repository's two sheets value for value; a
second run writes nothing; a cell holding some third value is refused with nothing saved; rows moved by another branch
are still found by their keys. And the seven effect rows are written out below, no action and no tag row, each skill
enchantment scoped to its one skill, at the pool's weights, and the generic one bound to two gear slots and reaching
every hit.

THE STATS ARE THE GAME'S. Each row's stat is a code-built stat named in game code outside the tests (`TEXT("<stat>")` in
a `.cpp`), so a row naming a stat the game was renamed away from fails here, not silently in play. The Unreal group
`Cataclysm.DeathDelivery.` gives each row by hand.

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

import apply_code_built_rows_batch5_2026_12_16 as script  # noqa: E402
from apply_skill_enchantments_2026_12_04 import POSITIVES, WEIGHT  # noqa: E402
from enchantment_scripts_in_order import take_out_after, take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")
SKILLS = ("Gravebell", "Grim Swath", "Hungering Soul", "Mercy Stroke")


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


def test_the_repository_holds_the_five():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_them_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    assert report[-1] == "68 cell(s) written, and read back", report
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
    sheet.cell(row, WEIGHT).value = 3
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="DTH-WND-H-4 weight is 3"):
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


def test_the_seven_effect_rows_are_written_as_ruled(taken_out):
    """Written out, so a change to a stat, a figure, the kind or a tag shows here. The first six are the ones the
    2026-12-14 entry "Death skill enchantments batch 4" of `docs/DECISIONS.md` lists for session A to write; the last
    is "Your hits cannot be evaded", whose Required Tags are EMPTY so it reaches every hit. No range, no action, no
    condition, no tag row."""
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
    gravebell = "Item.Weapon.Greatsword, Element.Death, Slot.Heavy"
    grim_swath = "Item.Weapon.Greataxe, Element.Death, Slot.Heavy"
    hungering_soul = "Item.Weapon.Wand, Element.Death, Slot.Heavy"
    mercy_stroke = "Item.Weapon.Sword, Element.Death, Slot.Heavy"
    assert written == [
        (0, "strike_thrown_metres", "flat", 10, 10, gravebell, no, no, no, no, no, no),
        (0, "strike_thrown_returns", "flat", 1, 1, gravebell, no, no, no, no, no, no),
        (1, "strike_wave_metres", "flat", 10, 10, grim_swath, no, no, no, no, no, no),
        (1, "strike_wave_damage_percent", "flat", 50, 50, grim_swath, no, no, no, no, no, no),
        (2, "projectile_soul_returns", "flat", 1, 1, hungering_soul, no, no, no, no, no, no),
        (3, "strike_dealt_by_minion_metres", "flat", 10, 10, mercy_stroke, no, no, no, no, no, no),
        (4, "hit_evasion_suppressed", "flat", 1, 1, no, no, no, no, no, no, no),
    ]


def test_gravebell_carries_no_necrosis_chance_row():
    """Its sentence states "100% Necrosis chance", and Gravebell's own skill cell already lays Necrosis on every blow
    of the skill that lands (`Ailment=Necrosis`), so no chance row is written: only the throw's two."""
    (bell,) = [each for each in script.SKILL_ENCHANTMENTS if each.pool_id == "DTH-GS-H-2"]
    assert [dict(row)["Stat"] for row in bell.effects] == ["strike_thrown_metres", "strike_thrown_returns"]
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        (gravebell,) = [row for row in csv.DictReader(handle) if row["SkillName"] == "Gravebell"]
    assert "Ailment=Necrosis" in gravebell["ShapeParams"], gravebell["ShapeParams"]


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
    """`docs/Skill_Enchantments.md` gives each of the four this sentence and its "Wt": 1, 2, 2 and 2."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [1, 2, 2, 2]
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


def test_your_hits_cannot_be_evaded_is_bound_to_weapons_and_gloves_and_reaches_every_hit():
    """The coordinating session's ruling of 2026-12-16: "Your hits cannot be evaded", a positive Generic enchantment,
    weapons and gloves only, weight 2 (the writing session proposed 1). Its tags are two `Item.Slot.` tags and nothing
    else, so it names no skill and binds to those two gear slots, both of which item bases occupy. Its one effect row
    states the switch 1 and overrides the planner's Required Tags with nothing, so every hit asks it."""
    (row,) = script.GENERIC_ENCHANTMENTS
    assert row.sentence == "Your hits cannot be evaded"
    assert row.weight == 2
    tags = [tag.strip() for tag in row.skill_tags.split(",")]
    assert tags == ["Item.Slot.Weapon", "Item.Slot.Gloves"]
    with (REPO_ROOT / "game" / "Data" / "ItemBases.csv").open(encoding="utf-8-sig", newline="") as handle:
        slots = {base["Slot"] for base in csv.DictReader(handle)}
    assert {tag.removeprefix("Item.Slot.") for tag in tags} <= slots, slots
    (effect,) = row.effects
    cells = dict(effect)
    assert cells == {"Stat": "hit_evasion_suppressed", "Value Kind": "flat", "Value Low": 1, "Value High": 1,
                     "Required Tags": None}, cells
