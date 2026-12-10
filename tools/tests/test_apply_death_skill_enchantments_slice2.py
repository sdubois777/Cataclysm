"""`tools/apply_death_skill_enchantments_slice2_2026_12_05.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_death_skill_enchantments_slice1.py` holds slice 1's nine. The repository's workbook holds
the three. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes
them back, reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some
third value is refused with nothing saved; rows moved by another branch are still found by their keys. And each row is
one `pull_toward_aim_metres` row, scoped to its skill's three tags, with the pool's sentence unchanged.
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
import apply_death_skill_enchantments_slice2_2026_12_05 as script  # noqa: E402
import apply_shotgun_enchantments_2026_12_05 as shotgun  # noqa: E402
import apply_siege_bolt_end_burst_2026_12_06 as siege_bolt  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")


@pytest.fixture(scope="module")
def repository(tmp_path_factory) -> pathlib.Path:
    """The repository's workbook with the three shotgun rows of 2026-12-05 taken out: what the three were written
    against. They append after these, so a round trip of these would append its own after theirs."""
    workbook = tmp_path_factory.mktemp("without_the_shotgun_rows") / "All_Things_Cataclysm.xlsx"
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


def test_the_repository_holds_the_three():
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
    sheet.cell(row, script.WEIGHT).value = 4
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="DTH-WND-P-3 weight is 4"):
        script.apply(taken_out)


def test_rows_moved_by_another_branch_are_still_found_by_their_keys(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    for name in SHEETS:
        book[name].insert_rows(2, amount=2)
    book.save(taken_out)
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_that_does_not_hold_them(taken_out):
    with pytest.raises(script.RulingError, match="cannot take the three out"):
        script.take_out(taken_out)


def test_each_is_one_pull_toward_the_cast_point_scoped_to_its_skill(taken_out):
    """Written out, so a change to a figure, a tag or the stat shows here."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    keys = {each.key for each in script.SKILL_ENCHANTMENTS}
    written = [tuple(row[headers[name]] for name in ("Enchantment", "Stat", "Value Kind", "Value Low", "Value High",
                                                     "Required Tags"))
               for row in rows[1:] if row[headers["Enchantment"]] in keys]
    assert written == [
        ("Positive_Your_Soul_Snare_drags_every_snared_enemy_3_meter", "pull_toward_aim_metres", "flat", 3, 3,
         "Item.Weapon.Wand, Element.Death, Slot.Support"),
        ("Positive_Death_Rattle_drags_every_enemy_it_rattles_2_mete", "pull_toward_aim_metres", "flat", 2, 2,
         "Item.Weapon.Greataxe, Element.Death, Slot.Support"),
        ("Positive_Your_Grasping_Dead_drags_every_enemy_it_seizes_t", "pull_toward_aim_metres", "flat", 5, 5,
         "Item.Weapon.Staff, Element.Death, Slot.Support"),
    ]


def test_the_sentences_and_weights_are_the_pool_s():
    """Each sentence and "Wt" is its row's in `docs/Skill_Enchantments.md`, read from the document: the coordinating
    session ruled on 2026-12-05 that the sentences stay as written."""
    text = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    for each in script.SKILL_ENCHANTMENTS:
        (line,) = [line for line in text.splitlines() if line.startswith(f"| {each.pool_id} |")]
        cells = [cell.strip() for cell in line.split("|")]
        assert cells[2] == each.sentence, each.pool_id
        assert int(cells[7]) == each.weight, each.pool_id


def test_slice_one_still_writes_its_own_nine():
    """Slice 1's planners now take a list of rows, defaulting to its own; its repository check still holds."""
    import apply_death_skill_enchantments_slice1_2026_12_05 as slice1
    assert slice1.apply(slice1.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"
