"""`tools/apply_skill_enchantments_batch2_2026_12_09.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_war_skill_enchantments_batch1.py` holds War's batch 1. The repository's workbook holds the
sixteen. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes them
back, reproducing the repository's two sheets value for value, and reads them back; a second run writes nothing; a cell
holding some third value is refused with nothing saved; rows moved by another branch are still found by their keys.
And every effect row is written out below, so a change to a figure, an action, a wait, a threshold or a scope shows
here.

NO LONGER THE LATEST OF THE ENCHANTMENT SCRIPTS: Skirmish's split of 2026-12-09
(`tools/apply_skirmish_split_2026_12_09.py`), then batch 3 of the same day
(`tools/apply_skill_enchantments_batch3_2026_12_09.py`), the thrown mine of 2026-12-10
(`tools/apply_thrown_mine_2026_12_10.py`) and the Shield Bash throw
(`tools/apply_shield_bash_throw_2026_12_09.py`) append after this one, so this round trip compares with a copy that has
all four taken out. The earlier scripts' tests take this one out after them (`take_out` here, called from
their fixtures and from `without_the_war_trees_rows.py`).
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

import apply_skill_enchantments_batch2_2026_12_09 as script  # noqa: E402
import apply_skill_enchantments_batch3_2026_12_09 as batch3  # noqa: E402
import apply_thrown_mine_2026_12_10 as thrown_mine  # noqa: E402
import apply_shield_bash_throw_2026_12_09 as shield_bash  # noqa: E402
import apply_skirmish_split_2026_12_09 as skirmish_split  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")


@pytest.fixture(scope="module")
def repository(tmp_path_factory) -> pathlib.Path:
    """The repository's workbook with the Shield Bash throw, the thrown mine of 2026-12-10, batch 3 and then Skirmish's split of 2026-12-09
    taken out, the latest first: what this one was written against. All four append after this, so a round trip of this would append its own after
    them."""
    workbook = tmp_path_factory.mktemp("without_batch_3_and_the_skirmish_split") / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    shield_bash.take_out(workbook)
    thrown_mine.take_out(workbook)
    batch3.take_out(workbook)
    skirmish_split.take_out(workbook)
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
    assert report[-1] == "216 cell(s) written, and read back", report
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
    with pytest.raises(script.RulingError, match="DEM-ALL-A-6 weight is 4"):
        script.apply(taken_out)


def test_rows_moved_by_another_branch_are_still_found_by_their_keys(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    for name in SHEETS:
        book[name].insert_rows(2, amount=2)
    book.save(taken_out)
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_that_does_not_hold_them(taken_out):
    with pytest.raises(script.RulingError, match="cannot take batch 2 out"):
        script.take_out(taken_out)


#: Every effect row, in order: the pool code, then Stat, Value Kind, Value Low, Value High, Action, Action Event,
#: Trigger Cooldown, Ailment, Condition, Condition Value, Fraction Of.
EFFECT_ROWS = [
    ("DEM-ALL-A-6", "cripple_chance", "flat", 100, 100, None, None, None, None, None, None, None),
    ("DEM-FST-H-5", None, None, 100, 100, "use_hits_all_nearby", "skill_use", None, None, "health_below", 35, None),
    ("DEM-GAX-U-7", None, None, 15, 25, "apply_status", "hit_dealt", 0, "Stagger", None, None, None),
    ("DEM-GS-U-5", "strike_arc_at_least_degrees", "flat", 360, 360, None, None, None, None, None, None, None),
    ("DEM-SPR-H-5", "madness_chance", "flat", 25, 40, None, None, None, None, None, None, None),
    ("DEM-SW-H-5", "melee_arc_full_circle", "flat", 1, 1, None, None, None, None, None, None, None),
    ("DEM-SW-H-5", "attack_damage", "more", -20, -20, None, None, None, None, None, None, None),
    ("DEM-SW-H-5", "spell_damage", "more", -20, -20, None, None, None, None, None, None, None),
    ("DEM-WND-H-3", "shred_chance", "flat", 100, 100, None, None, None, None, None, None, None),
    ("DEM-WHP-H-6", "weaken_chance", "flat", 100, 100, None, None, None, None, None, None, None),
    ("WAR-SPR-H-7", "bleed_chance", "flat", 200, 200, None, None, None, None, None, None, None),
    ("DTH-XB-H-7", None, None, 2, 3, "class_resource", "critical_strike", 0, None, None, None, "points"),
    ("DTH-XB-U-6", "necrosis_chance", "flat", 100, 100, None, None, None, None, None, None, None),
    ("DTH-FST-H-6", "necrosis_chance", "flat", 100, 100, None, None, None, None, None, None, None),
    ("DTH-FST-S-7", None, None, 1, 1, "class_resource", "hit_dealt", 0, None, None, None, "points"),
    ("DTH-FST-M-7", None, None, 1, 1, "class_resource", "hit_dealt", 0, None, None, None, "points"),
    ("DTH-FST-U-5", "poison_chance", "flat", 100, 100, None, None, None, None, None, None, None),
    ("DTH-FST-U-5", "bleed_chance", "flat", 100, 100, None, None, None, None, None, None, None),
    ("DTH-FST-U-5", "necrosis_chance", "flat", 100, 100, None, None, None, None, None, None, None),
    ("DTH-SW-H-2", None, None, 100, 100, "execute_target", "hit_dealt", None, None, "target_health_below", 20, None),
]


def test_every_effect_row_is_written_as_planned_with_its_skill_s_scope(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    columns = ("Stat", "Value Kind", "Value Low", "Value High", "Action", "Action Event", "Trigger Cooldown",
               "Ailment", "Condition", "Condition Value", "Fraction Of")
    written = []
    for each in script.SKILL_ENCHANTMENTS:
        for row in rows[1:]:
            if row[headers["Enchantment"]] == each.key:
                assert row[headers["Required Tags"]] == each.skill_tags, each.pool_id
                written.append((each.pool_id, *(row[headers[name]] for name in columns)))
    assert written == EFFECT_ROWS


def test_the_weights_are_the_pool_s():
    assert [(each.pool_id, each.weight) for each in script.SKILL_ENCHANTMENTS] == [
        ("DEM-ALL-A-6", 3), ("DEM-FST-H-5", 2), ("DEM-GAX-U-7", 4), ("DEM-GS-U-5", 3), ("DEM-SPR-H-5", 3),
        ("DEM-SW-H-5", 4), ("DEM-WND-H-3", 3), ("DEM-WHP-H-6", 4), ("WAR-SPR-H-7", 4), ("DTH-XB-H-7", 4),
        ("DTH-XB-U-6", 4), ("DTH-FST-H-6", 4), ("DTH-FST-S-7", 4), ("DTH-FST-M-7", 4), ("DTH-FST-U-5", 3),
        ("DTH-SW-H-2", 2)]


def test_each_scope_names_exactly_one_skill_and_the_sentence_names_it():
    """The tags of each row pick one weapon skill, and it is the one the sentence is about. Bladestorm (WAR-SW-U-5) is
    not among them: the coordinating session left it out, because the skill already removes the armour."""
    skills = _skills()
    for each in script.SKILL_ENCHANTMENTS:
        wanted = {tag.strip() for tag in each.skill_tags.split(",")}
        named = [skill["SkillName"] for skill in skills
                 if wanted <= {tag.strip() for tag in skill["Tags"].split(",")}]
        assert len(named) == 1, (each.pool_id, named)
        assert named[0] in each.sentence, (each.pool_id, named[0])
    assert "WAR-SW-U-5" not in {each.pool_id for each in script.SKILL_ENCHANTMENTS}


def test_the_skills_hold_what_the_sentences_lean_on():
    """Read from `game/Data/WeaponSkills.csv`. A skill row that changes any of these makes a sentence false."""
    # "strikes every enemy within 3 meters and knocks each one back": the hook's own knockback rides each blow, and
    # its own reach is under the 3 m the action strikes
    searing_hook = _params(_skill("Searing Hook"))
    assert searing_hook["Knockback"] == "4" and float(searing_hook["Radius"]) < 3, searing_hook
    # "strikes a full circle", "cuts a full circle": each is a melee strike narrower than one now
    for name in ("The Whole Weight", "Quench"):
        assert _skill(name)["Shape"] == "Strike" and float(_params(_skill(name))["Angle"]) < 360, name
    assert "Type.Melee" in _skill("Quench")["Tags"]
    # "Impale ... held in place": the skill's own pin
    assert _params(_skill("Impale"))["ForcedMovement"] == "Pin"
    # "so it always has a curse to copy": Malefice spreads curses
    assert "SpreadCurses" in _params(_skill("Malefice"))
    # "+200% bleed chance, so its bleed lands at twice its strength or more": a placed trap with no bleed of its own
    impaler = _params(_skill("Impaler"))
    assert impaler["PlacesTrap"] == "1" and "Ailment" not in impaler, impaler
    # "Gravetouch also has 100% Necrosis chance": its own ailment is another one
    assert _params(_skill("Gravetouch"))["Ailment"] == "Bleed"
    # "Every bolt of None Spared": a volley of several bolts
    assert int(_params(_skill("None Spared"))["Count"]) > 1
    # "Every enemy Severing Rush passes through": it passes through enemies
    assert _params(_skill("Severing Rush"))["PassesThroughEnemies"] == "1"
    # Quietus's cash-in, which deals its own new ailments at once (recorded in docs/DECISIONS.md)
    assert "CashInRadius" in _params(_skill("Quietus"))
