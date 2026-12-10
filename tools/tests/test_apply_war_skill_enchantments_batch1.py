"""`tools/apply_war_skill_enchantments_batch1_2026_12_09.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_siege_bolt_end_burst.py` holds Siege Bolt's. The repository's workbook holds the sixteen.
Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes them back,
reproducing the repository's two sheets value for value, and reads them back; a second run writes nothing; a cell
holding some third value is refused with nothing saved; rows moved by another branch are still found by their keys.
And every effect row is written out below, so a change to a figure, an action, a wait or a scope shows here.

NO LONGER THE LATEST OF THE ENCHANTMENT SCRIPTS: batch 2 of 2026-12-09
(`tools/apply_skill_enchantments_batch2_2026_12_09.py`), then Skirmish's split of the same day
(`tools/apply_skirmish_split_2026_12_09.py`), then batch 3 (`tools/apply_skill_enchantments_batch3_2026_12_09.py`),
the thrown mine of 2026-12-10 (`tools/apply_thrown_mine_2026_12_10.py`) and the Shield Bash throw
(`tools/apply_shield_bash_throw_2026_12_09.py`) append after this one, so this round trip
compares with a copy that has all five taken out. The earlier scripts'
tests take this one out after batch 2 (`take_out` here, called from their fixtures and from
`without_the_war_trees_rows.py`).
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

import apply_skill_enchantments_batch2_2026_12_09 as batch2  # noqa: E402
import apply_skill_enchantments_batch3_2026_12_09 as batch3  # noqa: E402
import apply_thrown_mine_2026_12_10 as thrown_mine  # noqa: E402
import apply_shield_bash_throw_2026_12_09 as shield_bash  # noqa: E402
import apply_skirmish_split_2026_12_09 as skirmish_split  # noqa: E402
import apply_war_skill_enchantments_batch1_2026_12_09 as script  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")


@pytest.fixture(scope="module")
def repository(tmp_path_factory) -> pathlib.Path:
    """The repository's workbook with the Shield Bash throw, then the thrown mine of 2026-12-10, then batch 3, Skirmish's split and batch 2 of
    2026-12-09 taken out, the latest first: what this one was written against. All five append after this, so a round trip of this would append its
    own after them."""
    workbook = tmp_path_factory.mktemp("without_batches_3_and_2") / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    shield_bash.take_out(workbook)
    thrown_mine.take_out(workbook)
    batch3.take_out(workbook)
    skirmish_split.take_out(workbook)
    batch2.take_out(workbook)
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


def _skills() -> list[dict[str, str]]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _params(skill: dict[str, str]) -> dict[str, str]:
    return {part.split("=")[0].strip(): part.split("=")[1].strip()
            for part in skill["ShapeParams"].split(";") if "=" in part}


def _skill(name: str) -> dict[str, str]:
    (found,) = [each for each in _skills() if each["SkillName"] == name]
    return found


def test_the_repository_holds_the_sixteen():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_them_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    # What the plan writes: every cell of the 16 benefits and 20 effect rows that is not already as planned.
    assert report[-1] == "211 cell(s) written, and read back", report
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
    with pytest.raises(script.RulingError, match="WAR-2HXB-H-1 weight is 4"):
        script.apply(taken_out)


def test_rows_moved_by_another_branch_are_still_found_by_their_keys(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    for name in SHEETS:
        book[name].insert_rows(2, amount=2)
    book.save(taken_out)
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_that_does_not_hold_them(taken_out):
    with pytest.raises(script.RulingError, match="cannot take the sixteen out"):
        script.take_out(taken_out)


#: Every effect row, in order: the pool code, then Stat, Value Kind, Value Low, Value High, Action, Action Event,
#: Event Value, Trigger Cooldown, Ailment.
EFFECT_ROWS = [
    ("WAR-2HXB-H-1", "projectile_pierce_all", "flat", 1, 1, None, None, None, None, None),
    ("WAR-2HXB-H-1", "projectile_later_hit_damage", "more", -15, -15, None, None, None, None, None),
    ("WAR-2HXB-S-1", "projectile_count", "flat", 2, 2, None, None, None, None, None),
    ("WAR-2HXB-S-3", "projectile_pierce_all", "flat", 1, 1, None, None, None, None, None),
    ("WAR-2HXB-M-6", None, None, 100, 100, "cooldown_reset_heavy", "skill_use", None, None, None),
    ("WAR-AXE-U-5", "strike_arc_at_least_degrees", "flat", 90, 90, None, None, None, None, None),
    ("WAR-AXE-U-5", "attack_damage", "more", -30, -30, None, None, None, None, None),
    ("WAR-AXE-U-5", "spell_damage", "more", -30, -30, None, None, None, None, None),
    ("WAR-DAG-P-6", None, None, 100, 100, "cooldown_reset_movement", "skill_use", None, None, None),
    ("WAR-DAG-H-7", "strike_arc_at_least_degrees", "flat", 360, 360, None, None, None, None, None),
    ("WAR-GS-P-1", None, None, 100, 100, "cooldown_reset_others", "skill_use", None, None, None),
    ("WAR-GS-P-1", "cooldown_lengthening", "flat", 50, 80, None, None, None, None, None),
    ("WAR-GS-P-5", None, None, 150, 250, "smite_nearby", "skill_end", None, None, None),
    ("WAR-GS-H-4", None, None, 40, 60, "smite_line_by_hit", "hit_dealt", 8, 0.5, None),
    ("WAR-GS-M-2", None, None, 50, 80, "smite_line_by_hit", "hit_dealt", 8, 0.5, None),
    ("WAR-SHD-M-4", None, None, 3, 5, "knock_back_target", "hit_dealt", None, 0, None),
    ("WAR-SW-P-4", None, None, 150, 250, "smite_nearby", "skill_end", None, None, None),
    ("WAR-WHP-H-2", "strike_arc_at_least_degrees", "flat", 60, 60, None, None, None, None, None),
    ("WAR-WHP-H-3", None, None, 100, 100, "dot_remaining_target", "critical_strike", None, None, "Bleed"),
    ("WAR-WHP-U-4", None, None, 30, 50, "smite_nearby_by_hit", "critical_strike", 12, None, None),
]


def test_every_effect_row_is_written_as_planned_with_its_skill_s_scope(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    columns = ("Stat", "Value Kind", "Value Low", "Value High", "Action", "Action Event", "Event Value",
               "Trigger Cooldown", "Ailment")
    written = []
    for each in script.SKILL_ENCHANTMENTS:
        for row in rows[1:]:
            if row[headers["Enchantment"]] == each.key:
                assert row[headers["Required Tags"]] == each.skill_tags, each.pool_id
                written.append((each.pool_id, *(row[headers[name]] for name in columns)))
    assert written == EFFECT_ROWS


def test_the_weights_are_the_pool_s():
    assert [(each.pool_id, each.weight) for each in script.SKILL_ENCHANTMENTS] == [
        ("WAR-2HXB-H-1", 3), ("WAR-2HXB-S-1", 3), ("WAR-2HXB-S-3", 4), ("WAR-2HXB-M-6", 3), ("WAR-AXE-U-5", 2),
        ("WAR-DAG-P-6", 3), ("WAR-DAG-H-7", 3), ("WAR-GS-P-1", 1), ("WAR-GS-P-5", 3), ("WAR-GS-H-4", 2),
        ("WAR-GS-M-2", 3), ("WAR-SHD-M-4", 4), ("WAR-SW-P-4", 3), ("WAR-WHP-H-2", 3), ("WAR-WHP-H-3", 2),
        ("WAR-WHP-U-4", 3)]


def test_each_scope_names_exactly_one_war_skill_and_the_sentence_names_it():
    """The three tags of each row pick one weapon skill, and it is the one the sentence is about. Rending Strike
    (WAR-SW-H-1) is not among them: its reword lost the line thrust, so it waits for code."""
    skills = _skills()
    for each in script.SKILL_ENCHANTMENTS:
        wanted = {tag.strip() for tag in each.skill_tags.split(",")}
        named = [skill["SkillName"] for skill in skills
                 if wanted <= {tag.strip() for tag in skill["Tags"].split(",")}]
        assert len(named) == 1, (each.pool_id, named)
        assert named[0] in each.sentence, (each.pool_id, named[0])
    assert "WAR-SW-H-1" not in {each.pool_id for each in script.SKILL_ENCHANTMENTS}


def test_the_skills_hold_what_the_sentences_lean_on():
    """Read from `game/Data/WeaponSkills.csv`. A skill row that changes any of these makes a sentence false."""
    skull_splitter = _params(_skill("Skull Splitter"))
    # "within 2.5 meters", "each one it kills bursts in gore, as its kills already do"
    assert skull_splitter["Radius"] == "2.5" and skull_splitter["OnDeath"] == "Gore", skull_splitter
    # "within 1 meter of the enemy that sets it off"
    gut_wire = _params(_skill("Gut Wire"))
    assert gut_wire["Radius"] == "1" and gut_wire["PlacesTrap"] == "1", gut_wire
    # "in a 6 meter, 60 degree fan": the lash's own reach, and an arc narrower than the row's
    flaying_lash = _params(_skill("Flaying Lash"))
    assert flaying_lash["Radius"] == "6" and float(flaying_lash["Angle"]) < 60, flaying_lash
    # "each bolt pinning the enemy it hits", "in a 14 meter line"
    bolt_trap = _params(_skill("Bolt Trap"))
    assert bolt_trap["ForcedMovement"] == "Pin" and bolt_trap["Range"] == "14", bolt_trap
    assert "Pierce" not in bolt_trap and "ProjectileCount" not in bolt_trap, bolt_trap
    # Skull Splitter's 90 degrees widens it, and every least arc lifts a one-target limit
    assert float(skull_splitter["Angle"]) < 90 and skull_splitter["MaxTargets"] == "1", skull_splitter
    # the War Shout, Combat Stance and Smoke Bomb rows hang on a skill's end or use; each is a SelfBuff, which ends
    for name in ("War Shout", "Combat Stance", "Smoke Bomb"):
        assert _skill(name)["Shape"] == "SelfBuff", name
