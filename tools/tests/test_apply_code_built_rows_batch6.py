"""`tools/apply_code_built_rows_batch6_2026_12_17.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_code_built_rows_batch5.py` held its five. The repository's workbook holds the five skill
enchantments of Demonic's first delivery batch, built in code on 2026-12-16: Pyroclasm, Unbroken, Ashwalk, Emberhurl
and Living Pyre. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run
writes them back, reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding
some third value is refused with nothing saved; rows moved by another branch are still found by their keys. And the six
effect rows are written out below, no action and no tag row, each scoped to its one skill, at the pool's weights.

THE STATS ARE THE GAME'S. Each row's stat is named in game code outside the tests (`TEXT("<stat>")` in a `.cpp`), so a
row naming a stat the game was renamed away from fails here, not silently in play. The Unreal group
`Cataclysm.DemonicDelivery.` gives each row by hand.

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

import apply_code_built_rows_batch6_2026_12_17 as script  # noqa: E402
from apply_skill_enchantments_2026_12_04 import POSITIVES, WEIGHT  # noqa: E402
from enchantment_scripts_in_order import take_out_after, take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")
SKILLS = ("Pyroclasm", "Unbroken", "Ashwalk", "Emberhurl", "Living Pyre")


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
    assert report[-1] == "62 cell(s) written, and read back", report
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
    sheet.cell(row, WEIGHT).value = 3
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="DEM-GAX-S-1 weight is 3"):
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


def test_the_six_effect_rows_are_written_as_ruled(taken_out):
    """Written out, so a change to a stat, a figure, the kind or a tag shows here. They are the ones the 2026-12-16
    entry "Demonic skill enchantments, the first delivery batch" of `docs/DECISIONS.md` lists under "the rows to
    write". No range, no action, no condition, no tag row."""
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
    pyroclasm = "Item.Weapon.Greataxe, Element.Demonic, Slot.Ultimate"
    unbroken = "Item.Weapon.Greatsword, Element.Demonic, Slot.Support"
    ashwalk = "Item.Weapon.Dagger, Element.Demonic, Slot.Movement"
    emberhurl = "Item.Weapon.Greataxe, Element.Demonic, Slot.Special"
    living_pyre = "Item.Weapon.Fist, Element.Demonic, Slot.Ultimate"
    assert written == [
        (0, "strike_turns_carry_you_metres", "flat", 1.5, 1.5, pyroclasm, no, no, no, no, no, no),
        (1, "buff_leaps_metres", "flat", 8, 8, unbroken, no, no, no, no, no, no),
        (2, "movement_blink_flies_seconds", "flat", 1, 1, ashwalk, no, no, no, no, no, no),
        (2, "burn_chance", "flat", 100, 100, ashwalk, no, no, no, no, no, no),
        (3, "projectile_carries_you", "flat", 1, 1, emberhurl, no, no, no, no, no, no),
        (4, "aura_set_on_enemy_within_metres", "flat", 8, 8, living_pyre, no, no, no, no, no, no),
    ]


def test_ashwalk_s_burn_chance_is_read_for_every_landed_hit():
    """Ashwalk's "100% burn chance" is a `burn_chance` row on Ashwalk's tags, not a code-built stat: the game's
    ailment table names `burn_chance` as the chance a landed hit rolls for Burn, and the flight's crossed enemies take
    landed hits. Ashwalk's own cell's `Burn=1` burns what the blink strikes at its two ends; the hit on each enemy the
    flight crosses does not carry it (the 2026-12-16 entry, and the Unreal test's flight-only lane), so that burn is
    the row's alone."""
    ailments = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmAilments.cpp")
    assert re.search(r'\{TEXT\("Burn"\), TEXT\("burn_chance"\)', ailments.read_text(encoding="utf-8"))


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
    """`docs/Skill_Enchantments.md` gives each of the five this sentence and its "Wt": 3, 3, 3, 2 and 2."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [3, 3, 3, 2, 2]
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
