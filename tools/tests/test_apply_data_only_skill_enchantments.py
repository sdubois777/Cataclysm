"""`tools/apply_data_only_skill_enchantments_2026_12_14.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_skip_held_bank.py` held its three. The repository's workbook holds the ten. Taken out by the
script's own `take_out`, `--check` reports work pending and writes nothing; a run writes them back, reproducing the
repository's two sheets value for value; a second run writes nothing; a cell holding some third value is refused with
nothing saved; rows moved by another branch are still found by their keys. And the ten effect rows are written out
below, each enchantment scoped to its one skill, at the pool's weights.

DATA ONLY: every stat and action the ten use was in the game before this script. So the check here that the skills hold
what the sentences lean on -- Bolt Trap's 2 second pin, Armor Piercing Bolt's 40 armour ignored, Snare Line's bleed --
is what keeps a sentence true when a skill row changes, since no new code reads them.

THE SCOPE TEST READS THE SCOPE FROM THE SCRIPT, not from a tag list of its own, so a change to the script's scope
reaches it.

THE SCRIPTS THAT WROTE AFTER THIS ONE are taken out of a copy first, the latest first, from the one list in
`tools/tests/enchantment_scripts_in_order.py`, so this round trip compares with the workbook as this script found it.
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

import apply_data_only_skill_enchantments_2026_12_14 as script  # noqa: E402
from apply_skill_enchantments_2026_12_04 import POSITIVES, WEIGHT  # noqa: E402
from enchantment_scripts_in_order import take_out_after, take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")
SKILLS = ("Bolt Trap", "Armor Piercing Bolt", "Executioner's Arc", "Shield Bash", "Shield Wall", "Rending Strike",
          "Lunge", "Catapult Stone", "Snare Line", "Whip Swing")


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


def _skills() -> dict[str, dict[str, str]]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return {row["SkillName"]: row for row in csv.DictReader(handle)}


def _params(skill: str) -> dict[str, str]:
    cell = _skills()[skill]["ShapeParams"]
    return dict(part.strip().split("=", 1) for part in cell.split(";") if part.strip())


def test_the_repository_holds_the_ten():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_them_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    assert report[-1] == "120 cell(s) written, and read back", report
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
    with pytest.raises(script.RulingError, match="WAR-XB-H-2 weight is 1"):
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


def test_the_ten_effect_rows_are_written_as_ruled(taken_out):
    """Written out, so a change to a figure, the kind, a tag, an action or a wait shows here. The figures are the pool
    sentences' as the coordinating session approved them on 2026-12-14, Executioner's Arc's threshold at 12. AN EMPTY
    TRIGGER COOLDOWN on Rending Strike's line is the generator's quarter second, so several criticals of one swing drive
    one line; the two throws and the bleed state 0, so every enemy struck is thrown or bled. No tag row: none of the ten
    changes what kind of skill it is."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    keys = [each.key for each in script.SKILL_ENCHANTMENTS]
    columns = ("Stat", "Value Kind", "Value Low", "Value High", "Action", "Action Event", "Condition",
               "Condition Value", "Event Value", "Trigger Cooldown", "Ailment", "Stack Seconds", "Scale Max Steps",
               "Adds Tags", "Removes Tags")
    written = [(keys.index(row[headers["Enchantment"]]),) + tuple(row[headers[name]] for name in columns)
               for row in rows[1:] if row[headers["Enchantment"]] in keys]
    no = None
    assert written == [
        (0, "projectile_bounces", "flat", 2, 2, no, no, no, no, no, no, no, no, no, no, no),
        (1, no, no, 40, 40, "enemy_armor_removed", "hit_dealt", no, no, no, no, no, 6, 1, no, no),
        (2, no, no, 100, 100, "execute_target", "hit_dealt", "target_health_below", 12, no, no, no, no, no, no, no),
        (3, no, no, 50, 70, "echo_hit_later", "hit_dealt", no, no, 0.5, no, no, no, no, no, no),
        (4, no, no, 150, 200, "smite_nearby", "skill_end", no, no, no, no, no, no, no, no, no),
        (5, no, no, 60, 100, "smite_line_by_hit", "critical_strike", no, no, 6, no, no, no, no, no, no),
        (6, no, no, 4, 6, "knock_back_target", "hit_dealt", no, no, no, 0, no, no, no, no, no),
        (7, "zone_at_impact_seconds", "flat", 3, 4, no, no, no, no, no, no, no, no, no, no, no),
        (8, no, no, 3, 3, "apply_status_sized", "hit_dealt", no, no, no, 0, "Bleed", no, no, no, no),
        (9, no, no, 4, 6, "knock_back_target", "hit_dealt", no, no, no, 0, no, no, no, no, no),
    ]


def test_the_skills_hold_what_the_sentences_lean_on():
    """Bolt Trap's "pinning each for 2 seconds" is its own bolt's pin, and its bolt can ricochet only while it does not
    pierce. Armor Piercing Bolt's "the armour it ignores" is its 40. Snare Line's "bleed" is its own ailment, which the
    triple-strength bleed outranks. Rending Strike can critically strike; Catapult Stone lands somewhere."""
    bolt_trap = _params("Bolt Trap")
    assert bolt_trap.get("ForcedMovement") == "Pin", bolt_trap
    assert bolt_trap.get("ForcedMovementDuration") == "2", bolt_trap
    assert "Pierce" not in bolt_trap and "PierceAll" not in bolt_trap, bolt_trap
    assert _params("Armor Piercing Bolt").get("ArmourIgnored") == "40"
    assert _params("Snare Line").get("Ailment") == "Bleed"
    assert float(_skills()["Rending Strike"]["CritChancePercent"]) != 0.0
    assert _skills()["Catapult Stone"]["Shape"] in {"Lob", "Projectile", "Leap"}, _skills()["Catapult Stone"]["Shape"]


def test_they_are_the_pool_s_sentences_and_weights():
    """`docs/Skill_Enchantments.md` gives each of the ten this sentence and its "Wt"."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [3, 4, 2, 3, 3, 2, 4, 4, 4, 4]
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
    required = {tag.strip() for tag in script.SKILL_ENCHANTMENTS[index].skill_tags.split(",")}
    reached = [name for name, row in _skills().items()
               if required <= {tag.strip() for tag in row["Tags"].split(",")}]
    assert reached == [skill], reached
