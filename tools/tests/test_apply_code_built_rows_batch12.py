"""`tools/apply_code_built_rows_batch12_2026_12_21.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_code_built_rows_batch11.py` held its seven before it stopped being the newest. The
repository's workbook holds the fourteen skill enchantments of War, Death and Demonic built in code with no workbook row:
the two batches of 2026-12-21 for skills no item could enchant, and Smoke Bomb's and Shield Charge's from 2026-12-10 and
2026-12-09. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes
them back, reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some
third value is refused with nothing saved; rows moved by another branch are still found by their keys. And the seventeen
effect rows are written out below, no condition and no tag row, each scoped to its one skill, at the pool's weights.

AND THE FOUR ROWS OF ISSUE #3265, each one more row on an enchantment written by an earlier script: they add
`Type.AOE.PointBlank` to its skill and write nothing else. The scripts that wrote those four still say their own rows
stand, which their own tests hold.

THE STATS ARE THE GAME'S. Each row's stat is named in game code outside the tests (`TEXT("<stat>")` in a `.cpp`), so a
row naming a stat the game was renamed away from fails here, not silently in play. The Unreal groups
`Cataclysm.FirstSkillEnchantment.` and `Cataclysm.SecondSkillEnchantment.` give the twelve by hand, and the two older
ones' own groups give theirs.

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

import apply_code_built_rows_batch12_2026_12_21 as script  # noqa: E402
from apply_skill_enchantments_2026_12_04 import POSITIVES, WEIGHT  # noqa: E402
from enchantment_scripts_in_order import take_out_after, take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")
SKILLS = (
    'Slipstream',
    'Vesselstep',
    'The Gathering',
    'Whisper of Madness',
    'Phalanx Stance',
    'Pale Rider',
    'Smoke Bomb',
    'Shield Charge',
    'Ashen Edge',
    'Hex of Cinders',
    'Blood Frenzy',
    'Cold Blood',
    'Exhume',
    'Grim Reach',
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


def test_the_repository_holds_the_fourteen():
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
    with pytest.raises(script.RulingError, match="DTH-SPR-P-4 weight is 9"):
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


def test_the_17_effect_rows_are_written_as_ruled(taken_out):
    """Written out, so a change to a stat, a figure, the kind or a tag shows here. Each row's stat, value and scope are
    the ones its own `docs/DECISIONS.md` entry records. No condition and no tag row."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    keys = [each.key for each in script.ALL_ENCHANTMENTS]
    columns = ("Stat", "Value Kind", "Value Low", "Value High", "Required Tags", "Action", "Action Event",
               "Event Value", "Ailment", "Condition", "Trigger Cooldown", "Adds Tags", "Removes Tags")
    written = [(keys.index(row[headers["Enchantment"]]),) + tuple(row[headers[name]] for name in columns)
               for row in rows[1:] if row[headers["Enchantment"]] in keys]
    no = None
    assert written == [
        (0, "buff_rear_hits_after_moving_seconds", "flat", 1, 1, "Item.Weapon.Dagger, Element.Demonic, Slot.Support", no, no, no, no, no, no, no, no),  # DEM-DAG-P-2
        (1, "swap_ground_follows_partner", "flat", 1, 1, "Item.Weapon.Staff, Element.Demonic, Slot.Movement", no, no, no, no, no, no, no, no),  # DEM-STF-M-6
        (2, "gathers_at_aim_within_metres", "flat", 12, 12, "Item.Weapon.Whip, Element.Demonic, Slot.Ultimate", no, no, no, no, no, no, no, no),  # DEM-WHP-U-2
        (3, "debuff_passes_to_more_enemies", "flat", 3, 3, "Item.Weapon.Wand, Element.Demonic, Slot.Special", no, no, no, no, no, no, no, no),  # DEM-WND-S-1
        (4, "buff_gadgets_volley_metres", "flat", 10, 10, "Item.Weapon.Spear, Element.War, Slot.Support", no, no, no, no, no, no, no, no),  # WAR-SPR-P-1
        (5, "charge_extends_per_kill_metres", "flat", 2, 2, "Item.Weapon.Spear, Element.Death, Slot.Ultimate", no, no, no, no, no, no, no, no),  # DTH-SPR-U-2
        (6, "buff_ground_thrown_metres", "flat", 10, 10, "Item.Weapon.Dagger, Element.War, Slot.Support", no, no, no, no, no, no, no, no),  # WAR-DAG-P-4
        (7, "charge_turn_degrees", "flat", 90, 90, "Item.Weapon.Shield, Element.War, Slot.Movement", no, no, no, no, no, no, no, no),  # WAR-SHD-M-6
        (7, "skill_range", "increased", 40, 40, "Item.Weapon.Shield, Element.War, Slot.Movement", no, no, no, no, no, no, no, no),  # WAR-SHD-M-6
        (8, "buff_third_burning_hit_consumes_more_percent", "flat", 50, 50, "Item.Weapon.Sword, Element.Demonic, Slot.Support", no, no, no, no, no, no, no, no),  # DEM-SW-P-1
        (9, "debuff_burn_ticks_splash_percent", "flat", 20, 20, "Item.Weapon.Wand, Element.Demonic, Slot.Support", no, no, no, no, no, no, no, no),  # DEM-WND-P-6
        (10, no, no, 100, 100, "Item.Weapon.Greataxe, Element.War, Slot.Support", "roll_skill_ailments", "skill_use", 15, "Bleed", no, no, no, no),  # WAR-GAX-P-1
        (11, "buff_kills_add_seconds_not_fervour", "flat", 1, 1, "Item.Weapon.Sword, Element.Death, Slot.Support", no, no, no, no, no, no, no, no),  # DTH-SW-P-4
        (12, "shape_count", "flat", 1, 1, "Item.Weapon.Greataxe, Element.Death, Slot.Ultimate", no, no, no, no, no, no, no, no),  # DTH-GAX-U-3
        (12, "summon_health_and_damage", "more", -40, -40, "Item.Weapon.Greataxe, Element.Death, Slot.Ultimate", no, no, no, no, no, no, no, no),  # DTH-GAX-U-3
        (12, "summon_reserve_shared_with", "flat", 1, 1, "Item.Weapon.Greataxe, Element.Death, Slot.Ultimate", no, no, no, no, no, no, no, no),  # DTH-GAX-U-3
        (13, "buff_end_quick_short_grip_seconds", "flat", 5, 5, "Item.Weapon.Spear, Element.Death, Slot.Support", no, no, no, no, no, no, no, no),  # DTH-SPR-P-4
    ]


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
    """`docs/Skill_Enchantments.md` gives each of the fourteen this sentence and its "Wt"."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [2, 4, 3, 1, 2, 2, 3, 2, 2, 2, 2, 3, 2, 3]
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


def test_the_four_area_tag_rows_are_written_as_ruled(taken_out):
    """Issue #3265: one more row on each of four enchantments already on the sheet, holding its key, its sentence, the
    skill's three tags and the tag it adds, and every other cell empty. The sentences are the pool's."""
    before = list(openpyxl.load_workbook(taken_out, read_only=True)["Enchantment Effects"].iter_rows(values_only=True))
    adds = list(before[0]).index("Adds Tags")
    keys = [script.enchantment_key("Positive", sentence) for _, sentence, _ in script.AREA_TAG_ROWS]
    # CONTROL: each enchantment stands without the script, and no row of it adds a tag.
    for key in keys:
        own = [row for row in before if key in row]
        assert own and all(row[adds] is None for row in own), key
    assert script.main(["--workbook", str(taken_out)]) == 0
    rows = list(openpyxl.load_workbook(taken_out, read_only=True)["Enchantment Effects"].iter_rows(values_only=True))
    headers = list(rows[0])
    written = [{name: value for name, value in zip(headers, row, strict=True) if name and value is not None}
               for row in rows[1:] if row[adds] == "Type.AOE.PointBlank" and row[headers.index("Enchantment")] in keys]
    assert written == [
        {"Enchantment": key, "Effect": sentence, "Required Tags": tags, "Adds Tags": "Type.AOE.PointBlank"}
        for key, (_, sentence, tags) in zip(keys, script.AREA_TAG_ROWS, strict=True)]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    for pool_id, sentence, _ in script.AREA_TAG_ROWS:
        assert f"| {pool_id} | {sentence} |" in pool, pool_id
