"""`tools/apply_warcry_gallows_carom_2026_12_12.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_code_built_rows.py` held its three. The repository's workbook holds the three. Taken out by
the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes them back, reproducing the
repository's two sheets value for value; a second run writes nothing; a cell holding some third value is refused with
nothing saved; rows moved by another branch are still found by their keys. And the three effect rows are written out
below: four flat stat rows with no action, each enchantment scoped to its one skill, at the pool's weights of 3, 3
and 3.

THE SCOPE TEST READS THE SCOPE FROM THE SCRIPT, not from a tag list of its own, so a change to the script's scope
reaches it.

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

import apply_warcry_gallows_carom_2026_12_12 as script  # noqa: E402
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


def test_the_repository_holds_the_three():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_them_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    assert report[-1] == "40 cell(s) written, and read back", report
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
              if sheet.cell(r, POSITIVES).value == script.SKILL_ENCHANTMENTS[1].sentence]
    sheet.cell(row, WEIGHT).value = 1
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="DTH-WHP-S-7 weight is 1"):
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
    """Written out, so a change to a figure, the kind, a tag or an action shows here. The figures are the pool
    sentences': a 20 metre, 60 degree cone, and two flat 1s that are on or off."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    keys = [each.key for each in script.SKILL_ENCHANTMENTS]
    columns = ("Stat", "Value Kind", "Value Low", "Value High", "Required Tags", "Action", "Action Event",
               "Condition", "Adds Tags", "Removes Tags")
    written = [(keys.index(row[headers["Enchantment"]]),) + tuple(row[headers[name]] for name in columns)
               for row in rows[1:] if row[headers["Enchantment"]] in keys]
    warcry = "Item.Weapon.Warhammer, Element.War, Slot.Support"
    gallows = "Item.Weapon.Whip, Element.Death, Slot.Special"
    carom = "Item.Weapon.Axe, Element.Demonic, Slot.Heavy"
    assert written == [
        (0, "taunt_cone_metres", "flat", 20, 20, warcry, None, None, None, None, None),
        (0, "taunt_cone_degrees", "flat", 60, 60, warcry, None, None, None, None, None),
        (1, "projectile_hooks_furthest", "flat", 1, 1, gallows, None, None, None, None, None),
        (2, "projectile_glances_between_first_two", "flat", 1, 1, carom, None, None, None, None, None),
    ]


def test_the_stats_are_the_ones_the_generator_refuses_bad_rows_of():
    """The new stats' rows as the generator reads them pass the refusals that name them."""
    rows = [{"Name": f"{each.key}#{index}", "Stat": dict(effect).get("Stat", ""), "ValueKind": "flat",
             "ValueLow": float(dict(effect).get("Value Low", 0)), "ValueHigh": float(dict(effect).get("Value High", 0)),
             "RequiredTags": each.skill_tags, "Action": ""}
            for each in script.SKILL_ENCHANTMENTS for index, effect in enumerate(each.effects, 1)]
    assert generator.TAUNT_CONE_METRES_STAT == "taunt_cone_metres"
    assert generator.TAUNT_CONE_DEGREES_STAT == "taunt_cone_degrees"
    assert generator.PROJECTILE_HOOKS_FURTHEST_STAT == "projectile_hooks_furthest"
    assert generator.PROJECTILE_GLANCES_BETWEEN_FIRST_TWO_STAT == "projectile_glances_between_first_two"
    assert {row["Stat"] for row in rows} == {generator.TAUNT_CONE_METRES_STAT,
                                             generator.TAUNT_CONE_DEGREES_STAT,
                                             generator.PROJECTILE_HOOKS_FURTHEST_STAT,
                                             generator.PROJECTILE_GLANCES_BETWEEN_FIRST_TWO_STAT}
    assert generator.refuse_a_taunt_cone_row_the_game_cannot_read("EnchantmentEffects", rows) == []
    assert generator.refuse_a_hook_furthest_row_the_game_cannot_read("EnchantmentEffects", rows) == []
    assert generator.refuse_a_glance_between_two_row_the_game_cannot_read("EnchantmentEffects", rows) == []


def test_they_are_the_pool_s_sentences_and_weights():
    """`docs/Skill_Enchantments.md` gives each of the three this sentence and its "Wt": 3, 3 and 3."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [3, 3, 3]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    for each in script.SKILL_ENCHANTMENTS:
        (line,) = [one for one in pool.splitlines() if one.startswith(f"| {each.pool_id} |")]
        cells = [cell.strip() for cell in line.strip("|").split("|")]
        assert cells[1] == each.sentence, each.pool_id
        assert cells[6] == str(each.weight), (each.pool_id, cells)


@pytest.mark.parametrize("index, skill", [(0, "Warcry"), (1, "Gallows Chain"), (2, "Carom")])
def test_each_scope_names_its_one_skill(index, skill):
    """The script's own scope, read against `game/Data/WeaponSkills.csv`: every skill carrying all its tags is the one
    named. Another skill of the same weapon and element lacks the slot, and another of the same weapon and slot lacks
    the element."""
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        skills = list(csv.DictReader(handle))
    required = {tag.strip() for tag in script.SKILL_ENCHANTMENTS[index].skill_tags.split(",")}
    reached = [row["SkillName"] for row in skills if required <= {tag.strip() for tag in row["Tags"].split(",")}]
    assert reached == [skill], reached
