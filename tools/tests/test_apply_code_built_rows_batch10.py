"""`tools/apply_code_built_rows_batch10_2026_12_19.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_code_built_rows_batch9.py` held its five. The repository's workbook holds the 33 skill
enchantments of War, Death and Demonic that the delivery batches of 2026-12-18 and 2026-12-19 built in code with no
workbook row. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes
them back, reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some
third value is refused with nothing saved; rows moved by another branch are still found by their keys. And the 37 effect
rows are written out below, no action and no tag row, each scoped to its one skill, at the pool's weights.

THE STATS ARE THE GAME'S. Each row's stat is named in game code outside the tests (`TEXT("<stat>")` in a `.cpp`), so a
row naming a stat the game was renamed away from fails here, not silently in play. The script's `docs/DECISIONS.md`
entry names the Unreal test that gives each row by hand.

THE SCOPE TEST READS THE SCOPE FROM THE SCRIPT, not from a tag list of its own, so a change to the script's scope
reaches it. Pall of Ending's is every Death weapon's aura, so its scope names no weapon and still reaches one skill.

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

import apply_code_built_rows_batch10_2026_12_19 as script  # noqa: E402
from apply_skill_enchantments_2026_12_04 import POSITIVES, WEIGHT  # noqa: E402
from enchantment_scripts_in_order import take_out_after, take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")
SKILLS = (
    'Fortify',
    'Battle Rage',
    'Headlong Charge',
    'Suppressing Fire',
    'Grapple',
    'Vanishing Trap',
    'Iron Skin',
    'Bull Rush',
    'Sundering Arc',
    'Savage Leap',
    'Annihilator',
    'Braced Guard',
    'Cavalry Charge',
    'Iron Fortress',
    'Bladestorm',
    'Entangle',
    'Pall of Ending',
    'Effigy',
    'Hemlock',
    'Shallow Graves',
    'Grave Muster',
    'Wailing Host',
    'Barrow Guard',
    'Grave Mouth',
    'Bone Choir',
    'Death Warrant',
    'Danse Macabre',
    'Death Grip',
    "Butcher's Heat",
    'Quarry',
    'Extinction',
    'Molten Crush',
    'Coil of Embers',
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


def test_the_repository_holds_the_33():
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
    with pytest.raises(script.RulingError, match="DEM-WHP-P-6 weight is 9"):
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


def test_the_37_effect_rows_are_written_as_ruled(taken_out):
    """Written out, so a change to a stat, a figure, the kind or a tag shows here. Each row's stat, value and scope are
    the ones its own `docs/DECISIONS.md` entry records. No action, no condition, no tag row. Flat, except Pall of
    Ending's width, which is `area_of_effect` increased 30-50."""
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
    assert written == [
        (0, "buff_lasts_until_you_move", "flat", 1, 1, "Item.Weapon.2HCrossbow, Element.War, Slot.Support", no, no, no, no, no, no),  # WAR-2HXB-P-4
        (1, "buff_press_again_blow_percent_per_second", "flat", 25, 25, "Item.Weapon.Axe, Element.War, Slot.Support", no, no, no, no, no, no),  # WAR-AXE-P-6
        (2, "knockback_throws_into_others_percent", "flat", 50, 50, "Item.Weapon.Axe, Element.War, Slot.Movement", no, no, no, no, no, no),  # WAR-AXE-M-4
        (3, "ground_sweeps_forward_metres", "flat", 8, 8, "Item.Weapon.Crossbow, Element.War, Slot.Support", no, no, no, no, no, no),  # WAR-XB-P-4
        (4, "movement_hauls_the_enemy_in", "flat", 1, 1, "Item.Weapon.Crossbow, Element.War, Slot.Movement", no, no, no, no, no, no),  # WAR-XB-M-1
        (5, "movement_traps_beside_passed_enemies", "flat", 4, 4, "Item.Weapon.Dagger, Element.War, Slot.Movement", no, no, no, no, no, no),  # WAR-DAG-M-6
        (6, "buff_stagger_shockwave_metres", "flat", 4, 4, "Item.Weapon.Fist, Element.War, Slot.Support", no, no, no, no, no, no),  # WAR-FST-P-1
        (7, "charge_rebounds_metres", "flat", 5, 5, "Item.Weapon.Fist, Element.War, Slot.Movement", no, no, no, no, no, no),  # WAR-FST-M-3
        (8, "strike_recalls_the_thrown_axe_metres", "flat", 12, 12, "Item.Weapon.Greataxe, Element.War, Slot.Heavy", no, no, no, no, no, no),  # WAR-GAX-H-1
        (9, "movement_leap_chain_reach_metres", "flat", 8, 8, "Item.Weapon.Greataxe, Element.War, Slot.Movement", no, no, no, no, no, no),  # WAR-GAX-M-1
        (9, "movement_leap_chain_leaps", "flat", 2, 2, "Item.Weapon.Greataxe, Element.War, Slot.Movement", no, no, no, no, no, no),  # WAR-GAX-M-1
        (10, "strike_final_hit_reaches_struck_metres", "flat", 10, 10, "Item.Weapon.Greataxe, Element.War, Slot.Ultimate", no, no, no, no, no, no),  # WAR-GAX-U-5
        (11, "buff_store_spread_over_hits", "flat", 3, 3, "Item.Weapon.Shield, Element.War, Slot.Support", no, no, no, no, no, no),  # WAR-SHD-P-2
        (12, "shape_max_targets", "flat", 2, 2, "Item.Weapon.Spear, Element.War, Slot.Movement", no, no, no, no, no, no),  # WAR-SPR-M-3
        (13, "deployable_press_again_recalls", "flat", 1, 1, "Item.Weapon.Spear, Element.War, Slot.Ultimate", no, no, no, no, no, no),  # WAR-SPR-U-6
        (14, "strike_throws_beyond_reach_metres", "flat", 10, 10, "Item.Weapon.Sword, Element.War, Slot.Ultimate", no, no, no, no, no, no),  # WAR-SW-U-1
        (15, "debuff_ties_to_nearest_metres", "flat", 6, 6, "Item.Weapon.Whip, Element.War, Slot.Support", no, no, no, no, no, no),  # WAR-WHP-P-3
        (16, "aura_stands_around_permanent_minion", "flat", 1, 1, "Element.Death, Slot.Aura", no, no, no, no, no, no),  # DTH-ALL-A-4
        (16, "area_of_effect", "increased", 30, 50, "Element.Death, Slot.Aura", no, no, no, no, no, no),  # DTH-ALL-A-4
        (17, "deployable_shoots_weapon_percent", "flat", 40, 60, "Item.Weapon.Crossbow, Element.Death, Slot.Special", no, no, no, no, no, no),  # DTH-XB-S-2
        (18, "buff_set_on_enemy_within_metres", "flat", 8, 8, "Item.Weapon.Fist, Element.Death, Slot.Support", no, no, no, no, no, no),  # DTH-FST-P-3
        (19, "summon_rises_at_enemies_pin_seconds", "flat", 1, 1, "Item.Weapon.Greataxe, Element.Death, Slot.Special", no, no, no, no, no, no),  # DTH-GAX-S-3
        (20, "aura_becomes_one_call", "flat", 1, 1, "Item.Weapon.Greatsword, Element.Death, Slot.Support", no, no, no, no, no, no),  # DTH-GS-P-6
        (21, "summon_passes_through_enemies", "flat", 1, 1, "Item.Weapon.Greatsword, Element.Death, Slot.Special", no, no, no, no, no, no),  # DTH-GS-S-5
        (22, "summon_charges_farthest_within_metres", "flat", 12, 12, "Item.Weapon.Greatsword, Element.Death, Slot.Ultimate", no, no, no, no, no, no),  # DTH-GS-U-4
        (23, "summon_released_by_your_hits", "flat", 1, 1, "Item.Weapon.Staff, Element.Death, Slot.Special", no, no, no, no, no, no),  # DTH-STF-S-6
        (24, "summon_joined_by_a_line_cripple_percent", "flat", 40, 40, "Item.Weapon.Staff, Element.Death, Slot.Ultimate", no, no, no, no, no, no),  # DTH-STF-U-4
        (25, "debuff_signed_on_within_metres", "flat", 4, 4, "Item.Weapon.Sword, Element.Death, Slot.Special", no, no, no, no, no, no),  # DTH-SW-S-2
        (25, "shape_max_targets", "flat", 3, 3, "Item.Weapon.Sword, Element.Death, Slot.Special", no, no, no, no, no, no),  # DTH-SW-S-2
        (26, "movement_arrival_brings_a_minion", "flat", 1, 1, "Item.Weapon.Sword, Element.Death, Slot.Ultimate", no, no, no, no, no, no),  # DTH-SW-U-4
        (27, "blows_throw_instead_of_drag_metres", "flat", 1, 1, "Item.Weapon.Whip, Element.Death, Slot.Support", no, no, no, no, no, no),  # DTH-WHP-P-6
        (27, "thrown_into_wall_damage_percent", "flat", 100, 100, "Item.Weapon.Whip, Element.Death, Slot.Support", no, no, no, no, no, no),  # DTH-WHP-P-6
        (28, "kill_drops_a_cut_seconds", "flat", 5, 5, "Item.Weapon.Axe, Element.Demonic, Slot.Support", no, no, no, no, no, no),  # DEM-AXE-P-6
        (29, "quarry_brings_commanded", "flat", 1, 1, "Item.Weapon.Staff, Element.Demonic, Slot.Support", no, no, no, no, no, no),  # DEM-STF-P-1
        (30, "consumed_into_one_enemy", "flat", 1, 1, "Item.Weapon.Sword, Element.Demonic, Slot.Ultimate", no, no, no, no, no, no),  # DEM-SW-U-5
        (31, "knockback_throws_into_others_percent", "flat", 50, 50, "Item.Weapon.Warhammer, Element.Demonic, Slot.Heavy", no, no, no, no, no, no),  # DEM-HAM-H-1
        (32, "buff_catches_projectiles_metres", "flat", 3, 3, "Item.Weapon.Whip, Element.Demonic, Slot.Support", no, no, no, no, no, no),  # DEM-WHP-P-6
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
    """`docs/Skill_Enchantments.md` gives each of the 33 this sentence and its "Wt"."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [
        2, 2, 3, 3, 3, 1, 2, 2, 2, 1, 3, 3, 2, 2, 1, 1, 2, 2, 2, 2, 3, 3, 3, 2, 2, 2, 2, 3, 3, 2, 2, 1, 2,
    ]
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
