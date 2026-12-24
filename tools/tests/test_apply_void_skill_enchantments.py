"""`tools/apply_void_skill_enchantments_2026_12_23.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_code_built_rows_batch14.py` held its ten before it stopped being the newest. The repository's
workbook holds the 59 enchantments for single Void skills that the owner approved on 2026-12-23. Taken out
by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes them back, reproducing the
repository's two sheets value for value; a second run writes nothing; a cell holding some third value is refused with nothing
saved; rows moved by another branch are still found by their keys. And the 100 effect rows are written out below, each
scoped to its one skill, at the pool's weights; one has a condition and Crush's two of less damage are not flat.

THE STATS ARE THE GAME'S. Each row's stat is named in game code outside the tests (`TEXT("<stat>")` in a `.cpp`), so a row
naming a stat the game was renamed away from fails here, not silently in play. The Unreal groups
`Cataclysm.VoidSkillEnchantment.`, `Cataclysm.VoidDragEnchantment.`,
`Cataclysm.VoidDeathEnchantment.`, `Cataclysm.VoidStandingEnchantment.` and `Cataclysm.VoidHeldEnchantment.` wear each of them from the generated table and use the
skill.

THE SCOPE TEST READS THE SCOPE FROM THE SCRIPT, not from a tag list of its own, so a change to the script's scope reaches it.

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

import apply_void_skill_enchantments_2026_12_23 as script  # noqa: E402
import generate_datatables  # noqa: E402
from apply_skill_enchantments_2026_12_04 import POSITIVES, WEIGHT  # noqa: E402
from enchantment_scripts_in_order import take_out_after, take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")
SKILLS = (
    'Erasure',
    'Slip Out',
    'Lance of Nothing',
    'Anchor',
    'Pounce',
    'Rip Away',
    'Collapse',
    'Dark Star',
    'Dark Star',
    'Vanishing Point',
    'Beckon',
    'Swallow',
    'Crush',
    'Many Arms',
    'Snatch',
    'Weight',
    'Dent',
    'Swallowed Light',
    'Swallowed Light',
    'Fall Inward',
    'Hollow Edge',
    'Absent Cut',
    'Appetite',
    'Swallow',
    'Unmaking',
    'Null Bolt',
    'Silence',
    'Dread Whisper',
    'Shard Rain',
    'Many Arms',
    'Feeding Dark',
    'Feeding Dark',
    'Erasure',
    'Long Dark',
    'Lance of Nothing',
    'Axis',
    'Anchor',
    'Beckon',
    'Step Between',
    'Gravity Well',
    'Gravity Well',
    'Crush',
    'Grasping Dark',
    'Crack Together',
    'Dent',
    'Under Its Skin',
    'Under Its Skin',
    'Trade Places',
    'Trade Places',
    'Null Bolt',
    'No Way Out',
    'Fold Space',
    'Shard Rain',
    'Dragged Under',
    'Snatch',
    'Fallen Moon',
    'Gravity Drop',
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


def test_the_repository_holds_them():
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
    with pytest.raises(script.RulingError, match="VOI-HAM-H-2 weight is 9"):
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


def test_the_effect_rows_are_written_as_ruled(taken_out):
    """Written out, so a change to a stat, a figure, the kind, the condition or a tag shows here. No action and no
    tag row."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    keys = [each.key for each in script.ALL_ENCHANTMENTS]
    stated = ("Enchantment", "Effect", "Stat", "Value Kind", "Value Low", "Value High", "Required Tags", "Condition",
              "Condition Value")
    own = [row for row in rows[1:] if row[headers["Enchantment"]] in keys]
    assert [(keys.index(row[headers["Enchantment"]]),) + tuple(row[headers[name]] for name in stated[2:]) for row in own] == [
        (0, "melee_arc_full_circle", "flat", 1, 1, "Item.Weapon.Greatsword, Element.Void, Slot.Heavy",
         "seconds_after_movement_skill_ends", 2),  # VOI-GS-H-1
        (1, "charge_extends_per_kill_metres", "flat", 3, 3, "Item.Weapon.Dagger, Element.Void, Slot.Movement", None,
         None),  # VOI-DAG-M-1
        (2, "shape_returns", "flat", 1, 1, "Item.Weapon.Spear, Element.Void, Slot.Heavy", None, None),  # VOI-SPR-H-1
        (3, "projectile_hooks_furthest", "flat", 1, 1, "Item.Weapon.Spear, Element.Void, Slot.Special", None,
         None),  # VOI-SPR-S-1
        (4, "movement_leap_chain_reach_metres", "flat", 8, 8, "Item.Weapon.Fist, Element.Void, Slot.Movement", None,
         None),  # VOI-FST-M-1
        (4, "movement_leap_chain_leaps", "flat", 2, 2, "Item.Weapon.Fist, Element.Void, Slot.Movement", None,
         None),  # VOI-FST-M-1
        (5, "madness_chance", "flat", 100, 100, "Item.Weapon.Fist, Element.Void, Slot.Special", None, None),  # VOI-FST-S-1
        (6, "leaves_a_hole_seconds", "flat", 4, 4, "Item.Weapon.Greatsword, Element.Void, Slot.Ultimate", None, None),  # VOI-GS-U-1
        (6, "hole_draws_within_metres", "flat", 8, 8, "Item.Weapon.Greatsword, Element.Void, Slot.Ultimate", None, None),  # VOI-GS-U-1
        (6, "hole_draws_metres_per_second", "flat", 2, 2, "Item.Weapon.Greatsword, Element.Void, Slot.Ultimate", None, None),  # VOI-GS-U-1
        (7, "pulls_to_where_it_bursts", "flat", 1, 1, "Item.Weapon.Greatsword, Element.Void, Slot.Special", None, None),  # VOI-GS-S-1
        (8, "hangs_before_it_bursts_seconds", "flat", 3, 3, "Item.Weapon.Greatsword, Element.Void, Slot.Special", None, None),  # VOI-GS-S-2
        (8, "hole_draws_within_metres", "flat", 5, 5, "Item.Weapon.Greatsword, Element.Void, Slot.Special", None, None),  # VOI-GS-S-2
        (8, "hole_draws_metres_per_second", "flat", 1.5, 1.5, "Item.Weapon.Greatsword, Element.Void, Slot.Special", None, None),  # VOI-GS-S-2
        (9, "pulls_to_its_arrival", "flat", 1, 1, "Item.Weapon.Spear, Element.Void, Slot.Movement", None, None),  # VOI-SPR-M-1
        (10, "strike_drags_the_splintered_within_metres", "flat", 10, 10, "Item.Weapon.Fist, Element.Void, Slot.Heavy", None, None),  # VOI-FST-H-2
        (10, "strike_drags_the_splintered_metres", "flat", 2, 2, "Item.Weapon.Fist, Element.Void, Slot.Heavy", None, None),  # VOI-FST-H-2
        (11, "strike_drags_its_target_from_metres", "flat", 8, 8, "Item.Weapon.Fist, Element.Void, Slot.Ultimate", None, None),  # VOI-FST-U-1
        (12, "projectile_drags_first_within_metres", "flat", 5, 5, "Item.Weapon.Staff, Element.Void, Slot.Heavy", None, None),  # VOI-STF-H-1
        (12, "attack_damage", "more", -20, -20, "Item.Weapon.Staff, Element.Void, Slot.Heavy", None, None),  # VOI-STF-H-1
        (12, "spell_damage", "more", -20, -20, "Item.Weapon.Staff, Element.Void, Slot.Heavy", None, None),  # VOI-STF-H-1
        (13, "strike_cast_at_aim_metres", "flat", 10, 10, "Item.Weapon.Whip, Element.Void, Slot.Ultimate", None, None),  # VOI-WHP-U-1
        (14, "pulls_to_its_user", "flat", 1, 1, "Item.Weapon.Whip, Element.Void, Slot.Special", None, None),  # VOI-WHP-S-1
        (15, "buff_end_drags_within_metres", "flat", 6, 6, "Item.Weapon.Warhammer, Element.Void, Slot.Support", None, None),  # VOI-HAM-P-1
        (15, "buff_end_knocks_down_seconds", "flat", 1, 1, "Item.Weapon.Warhammer, Element.Void, Slot.Support", None, None),  # VOI-HAM-P-1
        (16, "ground_draws_metres_per_second", "flat", 1, 1, "Item.Weapon.Warhammer, Element.Void, Slot.Special", None, None),  # VOI-HAM-S-1
        (17, "store_bursts_at_end_within_metres", "flat", 6, 6, "Item.Weapon.Greatsword, Element.Void, Slot.Support", None, None),  # VOI-GS-P-1
        (18, "buff_swallows_a_shot_within_metres", "flat", 3, 3, "Item.Weapon.Greatsword, Element.Void, Slot.Support", None, None),  # VOI-GS-P-2
        (18, "buff_swallowed_shot_stores_percent", "flat", 40, 40, "Item.Weapon.Greatsword, Element.Void, Slot.Support", None, None),  # VOI-GS-P-2
        (19, "movement_ready_again_dragging", "flat", 4, 4, "Item.Weapon.Greatsword, Element.Void, Slot.Movement", None, None),  # VOI-GS-M-1
        (19, "movement_ready_again_times", "flat", 2, 2, "Item.Weapon.Greatsword, Element.Void, Slot.Movement", None, None),  # VOI-GS-M-1
        (20, "hits_again_passes_on_within_metres", "flat", 6, 6, "Item.Weapon.Dagger, Element.Void, Slot.Support", None, None),  # VOI-DAG-P-1
        (21, "strike_also_cuts_splintered_most", "flat", 8, 8, "Item.Weapon.Dagger, Element.Void, Slot.Heavy", None, None),  # VOI-DAG-H-1
        (21, "strike_also_cuts_splintered_within_metres", "flat", 6, 6, "Item.Weapon.Dagger, Element.Void, Slot.Heavy", None, None),  # VOI-DAG-H-1
        (21, "strike_also_cuts_splintered_percent", "flat", 40, 40, "Item.Weapon.Dagger, Element.Void, Slot.Heavy", None, None),  # VOI-DAG-H-1
        (22, "kill_below_passes_health_within_metres", "flat", 4, 4, "Item.Weapon.Fist, Element.Void, Slot.Support", None, None),  # VOI-FST-P-1
        (23, "kill_frightens_within_metres", "flat", 8, 8, "Item.Weapon.Fist, Element.Void, Slot.Ultimate", None, None),  # VOI-FST-U-2
        (23, "kill_frightens_seconds", "flat", 2, 2, "Item.Weapon.Fist, Element.Void, Slot.Ultimate", None, None),  # VOI-FST-U-2
        (24, "curse_passes_on_within_metres", "flat", 6, 6, "Item.Weapon.Wand, Element.Void, Slot.Support", None, None),  # VOI-WND-P-1
        (24, "curse_passes_on_seconds", "flat", 8, 8, "Item.Weapon.Wand, Element.Void, Slot.Support", None, None),  # VOI-WND-P-1
        (25, "projectile_seeks_unsplintered", "flat", 1, 1, "Item.Weapon.Wand, Element.Void, Slot.Heavy", None, None),  # VOI-WND-H-1
        (26, "silence_ends_in_a_scream_within_metres", "flat", 3, 3, "Item.Weapon.Wand, Element.Void, Slot.Ultimate", None, None),  # VOI-WND-U-1
        (26, "silence_scream_percent", "flat", 60, 60, "Item.Weapon.Wand, Element.Void, Slot.Ultimate", None, None),  # VOI-WND-U-1
        (26, "silence_screams_taken_most", "flat", 3, 3, "Item.Weapon.Wand, Element.Void, Slot.Ultimate", None, None),  # VOI-WND-U-1
        (27, "fear_draws_to_its_user", "flat", 1, 1, "Item.Weapon.Wand, Element.Void, Slot.Special", None, None),  # VOI-WND-S-1
        (28, "projectile_flies_on_after_a_kill_metres", "flat", 6, 6, "Item.Weapon.Staff, Element.Void, Slot.Special", None, None),  # VOI-STF-S-2
        (29, "strike_lashes_added_by_deaths", "flat", 6, 6, "Item.Weapon.Whip, Element.Void, Slot.Ultimate", None, None),  # VOI-WHP-U-2
        (30, "aura_pays_below_half_health_percent", "flat", 50, 50, "Element.Void, Slot.Aura", None, None),  # VOI-ALL-A-1
        (31, "aura_deaths_lengthen_support_seconds", "flat", 1, 1, "Element.Void, Slot.Aura", None, None),  # VOI-ALL-A-2
        (31, "aura_deaths_lengthen_support_most_seconds", "flat", 8, 8, "Element.Void, Slot.Aura", None, None),  # VOI-ALL-A-2
        (32, "strike_stays_seconds", "flat", 2, 2, "Item.Weapon.Greatsword, Element.Void, Slot.Heavy", None, None),  # VOI-GS-H-2
        (32, "strike_stays_percent", "flat", 50, 50, "Item.Weapon.Greatsword, Element.Void, Slot.Heavy", None, None),  # VOI-GS-H-2
        (33, "buff_blows_throw_the_near_within_metres", "flat", 5, 5, "Item.Weapon.Spear, Element.Void, Slot.Support", None, None),  # VOI-SPR-P-1
        (33, "buff_blows_throw_the_near_metres", "flat", 3, 3, "Item.Weapon.Spear, Element.Void, Slot.Support", None, None),  # VOI-SPR-P-1
        (34, "projectile_also_from_own_ground_percent", "flat", 50, 50, "Item.Weapon.Spear, Element.Void, Slot.Heavy", None, None),  # VOI-SPR-H-2
        (35, "ground_recalled_within_metres", "flat", 8, 8, "Item.Weapon.Spear, Element.Void, Slot.Ultimate", None, None),  # VOI-SPR-U-1
        (35, "ground_recalled_percent", "flat", 150, 150, "Item.Weapon.Spear, Element.Void, Slot.Ultimate", None, None),  # VOI-SPR-U-1
        (36, "pin_flies_on_within_metres", "flat", 8, 8, "Item.Weapon.Spear, Element.Void, Slot.Special", None, None),  # VOI-SPR-S-2
        (36, "pin_flies_on_times", "flat", 3, 3, "Item.Weapon.Spear, Element.Void, Slot.Special", None, None),  # VOI-SPR-S-2
        (37, "strike_throws_the_near_within_metres", "flat", 2, 2, "Item.Weapon.Fist, Element.Void, Slot.Heavy", None, None),  # VOI-FST-H-1
        (37, "strike_throws_the_near_metres", "flat", 5, 5, "Item.Weapon.Fist, Element.Void, Slot.Heavy", None, None),  # VOI-FST-H-1
        (37, "knockback_throws_into_others_percent", "flat", 50, 50, "Item.Weapon.Fist, Element.Void, Slot.Heavy", None, None),  # VOI-FST-H-1
        (37, "strike_knockback_toward_aim_degrees", "flat", 180, 180, "Item.Weapon.Fist, Element.Void, Slot.Heavy", None, None),  # VOI-FST-H-1
        (38, "blink_leaves_a_tear_seconds", "flat", 3, 3, "Item.Weapon.Wand, Element.Void, Slot.Movement", None, None),  # VOI-WND-M-1
        (39, "ground_follows_aim_metres_per_second", "flat", 3, 3, "Item.Weapon.Staff, Element.Void, Slot.Support", None, None),  # VOI-STF-P-1
        (40, "ground_closes_within_metres", "flat", 2, 2, "Item.Weapon.Staff, Element.Void, Slot.Support", None, None),  # VOI-STF-P-2
        (40, "ground_closes_percent", "flat", 150, 150, "Item.Weapon.Staff, Element.Void, Slot.Support", None, None),  # VOI-STF-P-2
        (41, "strikes_all_in_own_pulling_ground", "flat", 1, 1, "Item.Weapon.Staff, Element.Void, Slot.Heavy", None, None),  # VOI-STF-H-2
        (42, "aura_grows_where_enemies_die_within_metres", "flat", 3, 3, "Item.Weapon.Whip, Element.Void, Slot.Support", None, None),  # VOI-WHP-P-1
        (42, "aura_grows_most_places", "flat", 4, 4, "Item.Weapon.Whip, Element.Void, Slot.Support", None, None),  # VOI-WHP-P-1
        (43, "strike_binds_seconds", "flat", 3, 3, "Item.Weapon.Whip, Element.Void, Slot.Heavy", None, None),  # VOI-WHP-H-1
        (43, "strike_binds_most", "flat", 6, 6, "Item.Weapon.Whip, Element.Void, Slot.Heavy", None, None),  # VOI-WHP-H-1
        (43, "bound_share_percent", "flat", 20, 20, "Item.Weapon.Whip, Element.Void, Slot.Heavy", None, None),  # VOI-WHP-H-1
        (44, "strike_own_ground_widens_metres", "flat", 1, 1, "Item.Weapon.Warhammer, Element.Void, Slot.Special", None, None),  # VOI-HAM-S-2
        (44, "strike_own_ground_widest_metres", "flat", 8, 8, "Item.Weapon.Warhammer, Element.Void, Slot.Special", None, None),  # VOI-HAM-S-2
        (45, "inside_steps_on_within_metres", "flat", 6, 6, "Item.Weapon.Dagger, Element.Void, Slot.Ultimate", None, None),  # VOI-DAG-U-1
        (45, "inside_steps_on_percent", "flat", 400, 400, "Item.Weapon.Dagger, Element.Void, Slot.Ultimate", None, None),  # VOI-DAG-U-1
        (45, "inside_steps_on_times", "flat", 2, 2, "Item.Weapon.Dagger, Element.Void, Slot.Ultimate", None, None),  # VOI-DAG-U-1
        (46, "inside_stay_seconds", "flat", 4, 4, "Item.Weapon.Dagger, Element.Void, Slot.Ultimate", None, None),  # VOI-DAG-U-2
        (46, "inside_host_obeys", "flat", 1, 1, "Item.Weapon.Dagger, Element.Void, Slot.Ultimate", None, None),  # VOI-DAG-U-2
        (47, "movement_returns_within_seconds", "flat", 4, 4, "Item.Weapon.Dagger, Element.Void, Slot.Special", None, None),  # VOI-DAG-S-1
        (48, "swap_sets_on_partner_seconds", "flat", 3, 3, "Item.Weapon.Dagger, Element.Void, Slot.Special", None, None),  # VOI-DAG-S-2
        (48, "swap_sets_on_partner_within_metres", "flat", 8, 8, "Item.Weapon.Dagger, Element.Void, Slot.Special", None, None),  # VOI-DAG-S-2
        (49, "projectile_opens_an_eye_seconds", "flat", 4, 4, "Item.Weapon.Wand, Element.Void, Slot.Heavy", None, None),  # VOI-WND-H-2
        (49, "eye_bolt_within_metres", "flat", 10, 10, "Item.Weapon.Wand, Element.Void, Slot.Heavy", None, None),  # VOI-WND-H-2
        (49, "eye_bolt_percent", "flat", 25, 25, "Item.Weapon.Wand, Element.Void, Slot.Heavy", None, None),  # VOI-WND-H-2
        (49, "eyes_at_once", "flat", 3, 3, "Item.Weapon.Wand, Element.Void, Slot.Heavy", None, None),  # VOI-WND-H-2
        (50, "landing_drags_back_seconds", "flat", 4, 4, "Item.Weapon.Staff, Element.Void, Slot.Ultimate", None, None),  # VOI-STF-U-1
        (50, "landing_drags_back_beyond_metres", "flat", 6, 6, "Item.Weapon.Staff, Element.Void, Slot.Ultimate", None, None),  # VOI-STF-U-1
        (51, "blink_changes_the_two_places", "flat", 1, 1, "Item.Weapon.Staff, Element.Void, Slot.Movement", None, None),  # VOI-STF-M-1
        (52, "rack_gathers_while_held", "flat", 1, 1, "Item.Weapon.Staff, Element.Void, Slot.Special", None, None),  # VOI-STF-S-1
        (53, "blink_held_under_seconds", "flat", 2, 2, "Item.Weapon.Whip, Element.Void, Slot.Movement", None, None),  # VOI-WHP-M-1
        (53, "blink_held_under_percent_per_second", "flat", 50, 50, "Item.Weapon.Whip, Element.Void, Slot.Movement", None, None),  # VOI-WHP-M-1
        (54, "landing_seizes_the_next_seconds", "flat", 5, 5, "Item.Weapon.Whip, Element.Void, Slot.Special", None, None),  # VOI-WHP-S-2
        (54, "landing_seizes_the_next_within_metres", "flat", 3, 3, "Item.Weapon.Whip, Element.Void, Slot.Special", None, None),  # VOI-WHP-S-2
        (55, "landing_rolls_on_metres", "flat", 10, 10, "Item.Weapon.Warhammer, Element.Void, Slot.Ultimate", None, None),  # VOI-HAM-U-1
        (55, "landing_rolls_on_percent", "flat", 150, 150, "Item.Weapon.Warhammer, Element.Void, Slot.Ultimate", None, None),  # VOI-HAM-U-1
        (56, "leap_held_hang_seconds", "flat", 1.5, 1.5, "Item.Weapon.Warhammer, Element.Void, Slot.Movement", None, None),  # VOI-HAM-M-1
        (56, "leap_hang_draws_within_metres", "flat", 8, 8, "Item.Weapon.Warhammer, Element.Void, Slot.Movement", None, None),  # VOI-HAM-M-1
        (56, "leap_hang_draws_metres_per_second", "flat", 3, 3, "Item.Weapon.Warhammer, Element.Void, Slot.Movement", None, None),  # VOI-HAM-M-1
        (57, "later_blow_where_you_stand", "flat", 1, 1, "Item.Weapon.Warhammer, Element.Void, Slot.Heavy", None, None),  # VOI-HAM-H-1
        (58, "later_blow_drags_within_metres", "flat", 6, 6, "Item.Weapon.Warhammer, Element.Void, Slot.Heavy", None, None),  # VOI-HAM-H-2
        (58, "later_blow_drags_metres", "flat", 3, 3, "Item.Weapon.Warhammer, Element.Void, Slot.Heavy", None, None),  # VOI-HAM-H-2
    ]
    # EVERY OTHER CELL OF THEM IS EMPTY: no action, cooldown or tag is written.
    assert [name for row in own for name, index in headers.items() if name not in stated and row[index] is not None] == []


def _marks(path: pathlib.Path) -> dict[str, object]:
    """Each of the script's rows by its pool id, and what column M holds beside it."""
    sheet = openpyxl.load_workbook(path)["Enchantments"]
    by_sentence = {each.sentence: each.pool_id for each in script.ALL_ENCHANTMENTS}
    return {by_sentence[sheet.cell(row, POSITIVES).value]: sheet.cell(row, script.LOOK).value
            for row in range(2, sheet.max_row + 1) if sheet.cell(row, POSITIVES).value in by_sentence}


def test_each_waits_for_its_look_until_the_script_says_it_is_in_the_game(taken_out, monkeypatch):
    """Ruled 2026-12-23. The header and one mark for each row; a pool id in `LOOK_IS_IN_THE_GAME` loses its mark on the
    next run and no other does; a second run writes nothing; an id the script does not write is refused."""
    monkeypatch.setattr(script, "LOOK_IS_IN_THE_GAME", frozenset())
    assert script.main(["--workbook", str(taken_out)]) == 0
    assert openpyxl.load_workbook(taken_out)["Enchantments"].cell(1, script.LOOK).value == "Waits For Its Look"
    every = {each.pool_id: "yes" for each in script.ALL_ENCHANTMENTS}
    assert _marks(taken_out) == every

    monkeypatch.setattr(script, "LOOK_IS_IN_THE_GAME", frozenset({"VOI-GS-S-1"}))
    assert script.apply(taken_out)[-1] == "1 cell(s) written, and read back"
    assert _marks(taken_out) == every | {"VOI-GS-S-1": None}
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"

    monkeypatch.setattr(script, "LOOK_IS_IN_THE_GAME", frozenset({"VOI-GS-S-9"}))
    with pytest.raises(script.RulingError, match="VOI-GS-S-9"):
        script.apply(taken_out)


def test_the_generated_table_marks_exactly_the_rows_that_wait():
    """`game/Data/EnchantmentsPositive.csv`, which the game's table is made from: True for this script's rows whose look is
    not in the game, and for no other benefit; never for a drawback."""
    def marked(name: str) -> set[str]:
        with (REPO_ROOT / "game" / "Data" / name).open(encoding="utf-8-sig", newline="") as handle:
            rows = list(csv.DictReader(handle))
        assert {row["WaitsForItsLook"] for row in rows} <= {"True", "False"}
        return {row["Name"] for row in rows if row["WaitsForItsLook"] == "True"}

    assert marked("EnchantmentsPositive.csv") == {each.key for each in script.ALL_ENCHANTMENTS
                                                  if each.pool_id not in script.LOOK_IS_IN_THE_GAME}
    assert marked("EnchantmentsNegative.csv") == set()


@pytest.mark.parametrize("cell, said", [(None, "False"), ("", "False"), ("  ", "False"), ("yes", "True")])
def test_the_generator_reads_the_mark(cell, said):
    assert generate_datatables.waits_for_its_look(cell, 7) == said


@pytest.mark.parametrize("cell", ["Yes", "no", "x", 1, True])
def test_the_generator_refuses_a_mark_typed_another_way(cell):
    """So that no slip of the keyboard lets a row reach a player."""
    with pytest.raises(generate_datatables.DataError, match="row 7: Waits For Its Look"):
        generate_datatables.waits_for_its_look(cell, 7)


def test_the_generator_refuses_a_mark_beside_a_set_number(taken_out):
    """Ruled 2026-12-23: a set's drop gives its benefit without asking the mark, so the mark would keep it from nobody. The
    same workbook without the set number is read, so the refusal is of the two together."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    assert generate_datatables.enchantments(openpyxl.load_workbook(taken_out), False)
    book = openpyxl.load_workbook(taken_out)
    sheet = book["Enchantments"]
    marked = next(row for row in range(2, sheet.max_row + 1) if sheet.cell(row, script.LOOK).value == script.LOOK_MARK)
    sheet.cell(marked, generate_datatables.SET_COLUMN_POSITIVE + 1).value = 1
    book.save(taken_out)
    with pytest.raises(generate_datatables.DataError, match=f"row {marked}: it waits for its look and has set number"):
        generate_datatables.enchantments(openpyxl.load_workbook(taken_out), False)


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
    """`docs/Skill_Enchantments.md` gives each of them this sentence and its "Wt"."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [
        4, 3, 2, 4, 2, 3, 3, 4, 2, 4, 3, 3, 3, 3, 4, 3, 4, 3, 2, 2, 3, 2, 2, 3, 3, 4, 2, 2, 3, 2, 2, 2,
        2, 3, 3, 2, 2, 2, 2, 2, 3, 3, 2, 2, 2,
        2, 1, 3, 2, 1, 2, 1, 2, 1, 3, 2, 2,
        3, 3]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    for each in script.SKILL_ENCHANTMENTS:
        (line,) = [one for one in pool.splitlines() if one.startswith(f"| {each.pool_id} |")]
        cells = [cell.strip() for cell in line.strip("|").split("|")]
        assert cells[1] == each.sentence, each.pool_id
        assert cells[6] == str(each.weight), (each.pool_id, cells)


@pytest.mark.parametrize("index, skill", list(enumerate(SKILLS)))
def test_each_scope_names_its_one_skill(index, skill):
    """The script's own scope, read against `game/Data/WeaponSkills.csv`: every skill carrying all its tags is the one
    named. A row of a creature's own weapon, `Void_Stalker_Aura`, is left out: no player can hold it, and nobody else wears gear."""
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        skills = list(csv.DictReader(handle))
    required = {tag.strip() for tag in script.SKILL_ENCHANTMENTS[index].skill_tags.split(",")}
    reached = [row["SkillName"] for row in skills
               if row["WeaponType"] != "Stalker" and required <= {tag.strip() for tag in row["Tags"].split(",")}]
    assert reached == [skill], reached
