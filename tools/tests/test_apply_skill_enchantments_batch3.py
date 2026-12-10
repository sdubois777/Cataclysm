"""`tools/apply_skill_enchantments_batch3_2026_12_09.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_skill_enchantments_batch2.py` holds batch 2. The repository's workbook holds the fourteen.
Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes them back,
reproducing the repository's two sheets value for value, and reads them back; a second run writes nothing; a cell
holding some third value is refused with nothing saved; rows moved by another branch are still found by their keys. And
every effect row is written out below, so a change to a figure, an action, a wait, a share or a scope shows here.

NO LONGER THE LATEST OF THE ENCHANTMENT SCRIPTS: the thrown mine of 2026-12-10 (`tools/apply_thrown_mine_2026_12_10.py`)
and the Shield Bash throw
(`tools/apply_shield_bash_throw_2026_12_09.py`) append after this one, so this round trip compares with a copy
that has both taken out. The earlier scripts' tests take this one out after the thrown mine (`take_out` here, called from their fixtures and from
`without_the_war_trees_rows.py`).

THE SKIRMISH SPLIT'S SCRIPT WROTE THE WORKBOOK BEFORE THIS ONE (`tools/apply_skirmish_split_2026_12_09.py`, #3248), and
its test fixture takes this batch out before its own rows.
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

import apply_skill_enchantments_batch3_2026_12_09 as script  # noqa: E402
import apply_thrown_mine_2026_12_10 as thrown_mine  # noqa: E402
import apply_shield_bash_throw_2026_12_09 as shield_bash  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")


@pytest.fixture(scope="module")
def repository(tmp_path_factory) -> pathlib.Path:
    """The repository's workbook with the Shield Bash throw, then the thrown mine of 2026-12-10 taken out, the latest first: what
    this one was written against. Both append after this, so a round trip of this would append its own after them."""
    workbook = tmp_path_factory.mktemp("without_the_thrown_mine") / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    shield_bash.take_out(workbook)
    thrown_mine.take_out(workbook)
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


def test_the_repository_holds_the_fourteen():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_them_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    # What the plan writes: every cell of the 14 benefits and 16 effect rows that is not already as planned.
    assert report[-1] == "175 cell(s) written, and read back", report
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
    with pytest.raises(script.RulingError, match="DEM-AXE-H-7 weight is 4"):
        script.apply(taken_out)


def test_rows_moved_by_another_branch_are_still_found_by_their_keys(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    for name in SHEETS:
        book[name].insert_rows(2, amount=2)
    book.save(taken_out)
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_that_does_not_hold_them(taken_out):
    with pytest.raises(script.RulingError, match="cannot take batch 3 out"):
        script.take_out(taken_out)


#: Every effect row, in order: the pool code, then Stat, Value Kind, Value Low, Value High, Action, Action Event,
#: Trigger Cooldown, Ailment, Event Value, Damage Share.
EFFECT_ROWS = [
    ("DEM-AXE-H-7", None, None, 40, 80, "dot_remaining_target", "critical_strike", 0, "Burn", None, None),
    ("DEM-SPR-S-7", "zone_at_impact_seconds", "flat", 3, 5, None, None, None, None, None, None),
    ("DEM-SPR-P-7", None, None, 60, 100, "smite_nearby", "skill_use", None, None, None, None),
    ("DEM-HAM-S-6", "knockdown_seconds", "flat", 1, 2, None, None, None, None, None, None),
    ("DEM-WHP-S-5", "madness_chance", "flat", 100, 100, None, None, None, None, None, None),
    ("WAR-SHD-H-4", None, None, 60, 80, "smite_line_by_hit", "hit_dealt", None, None, 6, None),
    ("WAR-HAM-H-2", None, None, 100, 100, "repeat_skill", "skill_use", None, None, None, 50),
    ("WAR-SHD-U-1", None, None, 40, 60, "smite_nearby_of_recent_damage_taken", "skill_end", None, None, 6, None),
    ("WAR-AXE-S-7", None, None, 50, 50, "explode_victim_for_killing_blow", "kill", None, None, None, None),
    ("WAR-HAM-M-5", "zone_at_impact_seconds", "flat", 4, 6, None, None, None, None, None, None),
    ("DTH-DAG-H-7", None, None, 100, 100, "repeat_skill", "skill_use", None, None, None, None),
    ("DTH-DAG-H-7", "attack_damage", "more", -25, -25, None, None, None, None, None, None),
    ("DTH-DAG-H-7", "spell_damage", "more", -25, -25, None, None, None, None, None, None),
    ("DTH-GAX-H-8", "zone_at_impact_seconds", "flat", 3, 5, None, None, None, None, None, None),
    ("DTH-GAX-M-6", None, None, 100, 100, "apply_status", "hit_dealt", 0, "Silence", None, None),
    ("DTH-XB-M-2", "shape_max_targets", "flat", 2, 4, None, None, None, None, None, None),
]


def test_every_effect_row_is_written_as_planned_with_its_skill_s_scope(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    columns = ("Stat", "Value Kind", "Value Low", "Value High", "Action", "Action Event", "Trigger Cooldown",
               "Ailment", "Event Value", "Damage Share")
    written = []
    for each in script.SKILL_ENCHANTMENTS:
        for row in rows[1:]:
            if row[headers["Enchantment"]] == each.key:
                assert row[headers["Required Tags"]] == each.skill_tags, each.pool_id
                written.append((each.pool_id, *(row[headers[name]] for name in columns)))
    assert written == EFFECT_ROWS


def test_the_weights_are_the_pool_s():
    assert [(each.pool_id, each.weight) for each in script.SKILL_ENCHANTMENTS] == [
        ("DEM-AXE-H-7", 3), ("DEM-SPR-S-7", 4), ("DEM-SPR-P-7", 4), ("DEM-HAM-S-6", 4), ("DEM-WHP-S-5", 3),
        ("WAR-SHD-H-4", 2), ("WAR-HAM-H-2", 2), ("WAR-SHD-U-1", 1), ("WAR-AXE-S-7", 3),
        ("WAR-HAM-M-5", 4), ("DTH-DAG-H-7", 2), ("DTH-GAX-H-8", 4), ("DTH-GAX-M-6", 3), ("DTH-XB-M-2", 3)]


def test_each_scope_names_exactly_one_skill_and_the_sentence_names_it():
    """The tags of each row pick one weapon skill, and it is the one the sentence is about. Searing Lash's repeat, The
    Gathering's Madness, Slipstream's Shred window and Flaying Lash's echo are not among them: the coordinating session
    left them out."""
    skills = _skills()
    for each in script.SKILL_ENCHANTMENTS:
        wanted = {tag.strip() for tag in each.skill_tags.split(",")}
        named = [skill["SkillName"] for skill in skills
                 if wanted <= {tag.strip() for tag in skill["Tags"].split(",")}]
        assert len(named) == 1, (each.pool_id, named)
        assert named[0] in each.sentence, (each.pool_id, named[0])
    assert not {"DEM-WHP-H-5", "DEM-WHP-U-6", "DEM-DAG-P-4", "WAR-WHP-H-4"} & {each.pool_id for each in script.SKILL_ENCHANTMENTS}


def test_the_skills_hold_what_the_sentences_lean_on():
    """Read from `game/Data/WeaponSkills.csv`. A skill row that changes any of these makes a sentence false."""
    # "where the spear comes to rest", "where you land", "around you": a row's ground is left only by a skill that
    # states none of its own (`UCataclysmSkillTemplate::LeaveRowZoneAt`)
    for name in ("Skewer", "Shockwave Leap", "Grim Swath"):
        assert "GroundDuration" not in _params(_skill(name)), name
    # "where the spear comes to rest": Skewer is a thrown spear that pierces its line
    assert _skill("Skewer")["Shape"] == "Projectile" and int(_params(_skill("Skewer"))["Pierce"]) > 0
    # "Enemies Upthrust throws": its blow throws
    assert _params(_skill("Upthrust"))["ForcedMovement"] == "Launch"
    # "every enemy it strikes": Tether's bolt binds two
    assert _params(_skill("Tether"))["TetherTargets"] == "2"
    # "a second time at once": both repeats are skills a row may cast again -- not a self buff, no charge time, no
    # requirement (`UCataclysmTriggeredSkill::RepeatsFromARow`)
    for name in ("Earthquake", "Gravepoint"):
        params = _params(_skill(name))
        assert _skill(name)["Shape"] == "Strike" and "ChargeTime" not in params and "Requires" not in params, name
    # "When your Fortress ends ... all the damage you took during it": the action reads the last 5 seconds, Fortress's
    # whole length
    assert _skill("Fortress")["Shape"] == "SelfBuff" and _params(_skill("Fortress"))["Duration"] == "5"
    # "Enemies your Thrown Axe kills burst": a thrown axe that strikes several enemies
    assert _skill("Thrown Axe")["Shape"] == "Projectile"
    # "Open Grave's landing strikes": a leap that lands on everything within its radius
    assert _params(_skill("Open Grave"))["Mode"] == "Leap"
    # "2-4 more of the nearest enemies within 10 meters as you land": Parting Shot states one target in a 10 m radius,
    # and Movement is a shape MaxTargets acts on
    parting_shot = _params(_skill("Parting Shot"))
    assert parting_shot["MaxTargets"] == "1" and parting_shot["Radius"] == "10", parting_shot
    assert _skill("Parting Shot")["Shape"] == "Movement"
