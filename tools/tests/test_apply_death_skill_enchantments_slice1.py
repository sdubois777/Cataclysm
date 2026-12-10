"""`tools/apply_death_skill_enchantments_slice1_2026_12_05.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_skill_enchantments.py` holds the first five. The repository's workbook holds the nine.
Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes them back,
reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some third value
is refused with nothing saved; rows moved by another branch are still found by their keys. AND, AS THIS SCRIPT IS THE
FIRST TO WRITE MORE THAN ONE EFFECT ROW FOR AN ENCHANTMENT: an enchantment holding some but not all of its effect rows
is refused, and the thirteen effect rows are written in the order stated.
"""

from __future__ import annotations

import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_conflagration_burn_count_2026_12_06 as conflagration  # noqa: E402
import apply_none_spared_kill_throws_2026_12_09 as none_spared  # noqa: E402
import apply_war_skill_enchantments_batch1_2026_12_09 as war_batch1  # noqa: E402
import apply_skill_enchantments_batch2_2026_12_09 as batch2  # noqa: E402
import apply_skill_enchantments_batch3_2026_12_09 as batch3  # noqa: E402
import apply_thrown_mine_2026_12_10 as thrown_mine  # noqa: E402
import apply_shield_bash_throw_2026_12_09 as shield_bash  # noqa: E402
import apply_skirmish_split_2026_12_09 as skirmish_split  # noqa: E402
import apply_death_skill_enchantments_slice1_2026_12_05 as script  # noqa: E402
import apply_death_skill_enchantments_slice2_2026_12_05 as later  # noqa: E402
import apply_shotgun_enchantments_2026_12_05 as shotgun  # noqa: E402
import apply_siege_bolt_end_burst_2026_12_06 as siege_bolt  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")


@pytest.fixture(scope="module")
def repository(tmp_path_factory) -> pathlib.Path:
    """The repository's workbook with the three shotgun rows and then slice 2's three taken out, the latest first: what
    the nine were written against."""
    workbook = tmp_path_factory.mktemp("without_slice_2") / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    # THE SHIELD BASH THROW OF 2026-12-09 FIRST, the latest: it appends after the thrown mine.
    shield_bash.take_out(workbook)
    # THEN THE THROWN MINE OF 2026-12-10: it appends after batch 3.
    thrown_mine.take_out(workbook)
    # THEN BATCH 3 OF SKILL ENCHANTMENTS OF 2026-12-09: it appends after Skirmish's split.
    batch3.take_out(workbook)
    # THEN SKIRMISH'S SPLIT OF 2026-12-09: it appends after batch 2.
    skirmish_split.take_out(workbook)
    # THEN BATCH 2 OF SKILL ENCHANTMENTS OF 2026-12-09: it appends after War's batch 1.
    batch2.take_out(workbook)
    # THEN WAR'S BATCH 1 OF SKILL ENCHANTMENTS OF 2026-12-09: it appends after None Spared's kill throws.
    war_batch1.take_out(workbook)
    # THEN NONE SPARED'S KILL THROWS OF 2026-12-09: it appends after Conflagration's burn count.
    none_spared.take_out(workbook)
    # THEN CONFLAGRATION'S BURN COUNT OF 2026-12-06: it appends after Siege Bolt's end burst.
    conflagration.take_out(workbook)
    # THEN SIEGE BOLT'S END BURST OF 2026-12-06: it appends after the shotgun three.
    siege_bolt.take_out(workbook)
    shotgun.take_out(workbook)
    later.take_out(workbook)
    return workbook


@pytest.fixture
def taken_out(tmp_path, repository) -> pathlib.Path:
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(repository, workbook)
    script.take_out(workbook)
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


def _effect_rows(path: pathlib.Path, key: str) -> list[int]:
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantment Effects"]
    column = script._headers(sheet)["Enchantment"]
    return script._rows_where(sheet, column, key)


def test_the_repository_holds_the_nine():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_them_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_and_a_second_run_writes_nothing(taken_out, repository):
    assert script.main(["--workbook", str(taken_out)]) == 0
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
              if sheet.cell(r, script.POSITIVES).value == script.SKILL_ENCHANTMENTS[0].sentence]
    sheet.cell(row, script.WEIGHT).value = 3
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="DTH-SPR-H-1 weight is 3"):
        script.apply(taken_out)


def test_an_effect_row_holding_a_third_value_is_refused_by_its_number(taken_out):
    """The second of Coffin Nail's three rows, the less attack damage, named by its number in the refusal."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    coffin_nail = next(each for each in script.SKILL_ENCHANTMENTS if each.pool_id == "DTH-XB-H-3")
    book = openpyxl.load_workbook(taken_out)
    sheet = book["Enchantment Effects"]
    headers = script._headers(sheet)
    second = script._rows_where(sheet, headers["Enchantment"], coffin_nail.key)[1]
    sheet.cell(second, headers["Value High"]).value = -40
    book.save(taken_out)
    with pytest.raises(script.RulingError, match="DTH-XB-H-3 row 2 Value High is -40"):
        script.apply(taken_out)


def test_an_enchantment_holding_only_some_of_its_effect_rows_is_refused(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    none_spared = next(each for each in script.SKILL_ENCHANTMENTS if each.pool_id == "DTH-XB-U-4")
    book = openpyxl.load_workbook(taken_out)
    sheet = book["Enchantment Effects"]
    sheet.delete_rows(script._rows_where(sheet, script._headers(sheet)["Enchantment"], none_spared.key)[-1])
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="2 rows hold Positive_None_Spared"):
        script.apply(taken_out)


def test_the_thirteen_effect_rows_are_written_in_the_order_stated(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    sheet = book["Enchantment Effects"]
    rows = list(sheet.iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    keys = {each.key for each in script.SKILL_ENCHANTMENTS}
    written = [(row[headers["Enchantment"]], row[headers["Stat"]] or row[headers["Action"]])
               for row in rows[1:] if row[headers["Enchantment"]] in keys]
    assert written == [
        ("Positive_Your_Reaping_Arc_also_cleaves_a_line_17_meters_s", "smite_line_by_hit"),
        ("Positive_Your_Reaping_Arc_sweeps_a_full_circle_when_you_u", "melee_arc_full_circle"),
        ("Positive_Your_Coffin_Nail_passes_through_every_enemy_in_i", "projectile_pierce_all"),
        ("Positive_Your_Coffin_Nail_passes_through_every_enemy_in_i", "attack_damage"),
        ("Positive_Your_Coffin_Nail_passes_through_every_enemy_in_i", "spell_damage"),
        ("Positive_None_Spared_s_bolts_pass_through_every_enemy_bet", "projectile_pierce_all"),
        ("Positive_None_Spared_s_bolts_pass_through_every_enemy_bet", "attack_damage"),
        ("Positive_None_Spared_s_bolts_pass_through_every_enemy_bet", "spell_damage"),
        ("Positive_When_Carrion_Crows_ends_the_flock_strikes_every", "smite_nearby"),
        ("Positive_When_Grave_Shroud_ends_every_Necrosis_you_have", "dot_remaining_nearby"),
        ("Positive_Your_Gravebell_leaves_a_patch_of_grave_cold_3_me", "zone_at_impact_seconds"),
        ("Positive_Your_Last_Toll_leaves_a_patch_of_grave_cold_3_me", "zone_at_impact_seconds"),
        ("Positive_Veilstep_takes_you_behind_the_enemy_you_aim_at_w", "movement_targets_an_enemy_within_metres"),
    ]


def test_rows_moved_by_another_branch_are_still_found_by_their_keys(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    for name in SHEETS:
        book[name].insert_rows(2, amount=2)
    book.save(taken_out)
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_that_does_not_hold_them(taken_out):
    with pytest.raises(script.RulingError, match="cannot take the nine out"):
        script.take_out(taken_out)


def test_the_weights_are_the_pool_s(taken_out):
    """Each is the "Wt" column of its row in `docs/Skill_Enchantments.md`, read from the document."""
    text = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    for each in script.SKILL_ENCHANTMENTS:
        (line,) = [line for line in text.splitlines() if line.startswith(f"| {each.pool_id} |")]
        assert int(line.split("|")[7].strip()) == each.weight, each.pool_id


def test_the_keys_are_the_generator_s_row_names():
    """Computed with the generator's own `row_name`, from the first 48 characters: written out, so a change shows."""
    assert [each.key for each in script.SKILL_ENCHANTMENTS] == [
        "Positive_Your_Reaping_Arc_also_cleaves_a_line_17_meters_s",
        "Positive_Your_Reaping_Arc_sweeps_a_full_circle_when_you_u",
        "Positive_Your_Coffin_Nail_passes_through_every_enemy_in_i",
        "Positive_None_Spared_s_bolts_pass_through_every_enemy_bet",
        "Positive_When_Carrion_Crows_ends_the_flock_strikes_every",
        "Positive_When_Grave_Shroud_ends_every_Necrosis_you_have",
        "Positive_Your_Gravebell_leaves_a_patch_of_grave_cold_3_me",
        "Positive_Your_Last_Toll_leaves_a_patch_of_grave_cold_3_me",
        "Positive_Veilstep_takes_you_behind_the_enemy_you_aim_at_w",
    ]
