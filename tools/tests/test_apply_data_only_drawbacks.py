"""`tools/apply_data_only_drawbacks_2026_12_18.py`, run on copies of the real workbook.

WHAT IS HELD. The repository's workbook holds the eight data-only drawbacks the owner approved on 2026-12-18. Taken out
by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes them back, reproducing
the repository's two sheets value for value; a second run writes nothing; a cell holding some third value is refused
with nothing saved; rows moved by another branch are still found by their keys. And the nine effect rows are written
out below.

THE STATS ARE THE GAME'S. Each row's stat is named in game code outside the tests (`TEXT("<stat>")` in a `.cpp`), so a
row naming a stat the game was renamed away from fails here, not silently in play.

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

import apply_data_only_drawbacks_2026_12_18 as script  # noqa: E402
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


def test_the_repository_holds_the_eight():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_them_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    assert report[-1] == "110 cell(s) written, and read back", report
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
              if sheet.cell(r, script.NEGATIVES).value == script.DRAWBACKS[3].sentence]
    sheet.cell(row, script.WEIGHT).value = 3
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="D2-7 weight is 3"):
        script.apply(taken_out)


def test_rows_moved_by_another_branch_are_still_found_by_their_keys(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    for name in SHEETS:
        book[name].insert_rows(2, amount=2)
    book.save(taken_out)
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_that_does_not_hold_them(taken_out):
    with pytest.raises(script.RulingError, match="cannot take the drawbacks out"):
        script.take_out(taken_out)


def test_the_drawbacks_go_in_the_drawback_list_and_leave_the_benefit_list_alone(taken_out):
    """Columns F to J hold each drawback; A to E of the same row are what they were before the run."""
    before = openpyxl.load_workbook(taken_out, read_only=True)
    benefits_before = [row[:5] for row in before["Enchantments"].iter_rows(values_only=True)]
    assert script.main(["--workbook", str(taken_out)]) == 0
    after = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(after["Enchantments"].iter_rows(values_only=True))
    assert [row[:5] for row in rows][:len(benefits_before)] == benefits_before
    written = [(row[5], row[6], row[7], row[8], row[9]) for row in rows
               if row[5] in {each.sentence for each in script.DRAWBACKS}]
    assert written == [(each.sentence, "Generic", each.weight, each.tags, None) for each in script.DRAWBACKS]


def test_the_nine_effect_rows_are_written_as_ruled(taken_out):
    """Written out, so a change to a stat, a figure, the kind, a scale or an event shows here. D2-7's trigger cooldown
    is 0, written, because a hit-fired action row takes 0.25 seconds unless it says otherwise (ruled 2026-12-18). D1-7's
    -100 lowers the critical strike ceiling of 100 to 0."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    keys = [each.key for each in script.DRAWBACKS]
    columns = ("Stat", "Value Kind", "Value Low", "Value High", "Required Tags", "Condition", "Condition Value",
               "Scale", "Scale Step", "Scale Max Steps", "Action", "Action Event", "Event Value", "Fraction Of",
               "Stack Seconds", "Stack Seconds High", "Trigger Cooldown")
    written = [(keys.index(row[headers["Enchantment"]]),) + tuple(row[headers[name]] for name in columns)
               for row in rows[1:] if row[headers["Enchantment"]] in keys]
    no = None
    assert written == [
        (0, "skill_locked", "flat", 1, 1, no, no, no, "own_stacks", 1, 1, no, "health_falls_below", 50, no, 2, 3, 10),
        (1, "max_crit_chance", "flat", -100, -100, no, no, no, no, no, no, no, no, no, no, no, no, no),
        (2, "attack_speed", "increased", -4, -6, no, no, no, "own_stacks", 1, 8, no, "skill_use", no, no, 4, no, no),
        (3, no, no, -10, -20, no, no, no, no, no, no, "mana", "hit_taken", no, "current", no, no, 0),
        (4, "skill_cost_paid_from_health", "flat", 1, 1, no, no, no, no, no, no, no, no, no, no, no, no, no),
        (5, "area_of_effect", "more", -30, -50, no, no, no, no, no, no, no, no, no, no, no, no, no),
        (6, "attack_damage", "more", -3, -5, "Type.Ranged", no, no, "metres_to_target", 1, 10, no, no, no, no, no, no,
         no),
        (6, "spell_damage", "more", -3, -5, "Type.Ranged", no, no, "metres_to_target", 1, 10, no, no, no, no, no, no,
         no),
        (7, "damage_taken", "more", 20, 35, no, "seconds_after_hit_taken", 4, no, no, no, no, no, no, no, no, no, no),
    ]


def test_a_ceiling_of_100_less_100_is_a_ceiling_of_0():
    """D1-7's -100 is a cap of 0 because the ceiling it lowers is 100 (`CritChanceCap`). If that constant moved, the row
    would no longer say what it says."""
    header = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmCombatAttributeSet.h"
    assert re.search(r"static constexpr float CritChanceCap = 100\.0f;", header.read_text(encoding="utf-8"))
    (row,) = [dict(cells) for each in script.DRAWBACKS if each.ident == "D1-7" for cells in each.effects]
    assert row["Value Low"] == row["Value High"] == -100


@pytest.mark.parametrize("stat", sorted({dict(row)["Stat"] for each in script.DRAWBACKS for row in each.effects
                                         if "Stat" in dict(row)}))
def test_each_stat_is_named_in_game_code(stat):
    """The game names every row's stat in a `.cpp` outside the tests, as a string the code passes, not only in a
    comment."""
    source = REPO_ROOT / "game" / "Source" / "Cataclysm"
    named = sorted(path.name for path in source.rglob("*.cpp")
                   if "Tests" not in path.parts and re.search(rf'TEXT\("{stat}"\)', path.read_text(encoding="utf-8")))
    # `CataclysmPlayerClassStats.cpp` only lists the stat; the reader is in another file.
    assert set(named) - {"CataclysmPlayerClassStats.cpp"}, (stat, named)


def test_the_two_moved_rows_are_not_here():
    """D2-2 (the first hit's damage) and D3-2 (melee reach) moved to the new-code slices on 2026-12-18: neither does
    what its words say as data."""
    assert [each.ident for each in script.DRAWBACKS] == ["D1-6", "D1-7", "D2-3", "D2-7", "D2-8", "D3-1", "D3-3",
                                                          "D3-6"]
    words = " ".join(each.sentence for each in script.DRAWBACKS)
    assert "first hit" not in words and "reach" not in words


# THE GENERATED TABLES, which the game loads. The tests above read the workbook; these read what the generator made of
# it, so a generator change that drops or alters a cell fails here.
DATA = REPO_ROOT / "game" / "Data"
SLOTS = {
    "D1-6": ["Weapon", "Gloves", "Ring", "Necklace", "Relic"],
    "D1-7": ["Weapon", "Gloves", "Ring", "Necklace", "Relic"],
    "D2-3": ["Weapon", "Gloves", "Ring", "Necklace", "Relic"],
    "D2-7": ["Head", "Chest", "Belt", "Ring", "Necklace", "Relic"],
    "D2-8": ["Head", "Chest", "Belt", "Ring", "Necklace", "Relic"],
    "D3-1": ["Weapon", "Gloves", "Ring", "Necklace", "Relic"],
    "D3-3": ["Weapon", "Gloves", "Ring", "Necklace", "Relic"],
    "D3-6": ["Head", "Chest", "Shoulders", "Pants", "Boots", "Belt"],
}


def _table(name: str) -> list[dict]:
    with (DATA / name).open(encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


def _slots(row: dict) -> list[str]:
    return [tag.strip()[len("Item.Slot."):] for tag in row["Tags"].split(",") if tag.strip().startswith("Item.Slot.")]


def test_the_generated_drawback_table_holds_each_with_its_words_weight_and_slots():
    """The slots are the generator's (`tools/enchantment_slots.py`): each drawback rolls on the gear slots of the affix
    that changes the same thing, as the 2026-12-17 slot rule says."""
    rows = {row["Name"]: row for row in _table("EnchantmentsNegative.csv")}
    for each in script.DRAWBACKS:
        row = rows[each.key]
        assert row["Effect"] == each.sentence, each.ident
        assert float(row["Weight"]) == each.weight, each.ident
        assert row["IsNegative"] == "True", each.ident
        assert _slots(row) == SLOTS[each.ident], (each.ident, _slots(row))


def test_the_generated_effect_table_holds_each_row_as_ruled():
    """Every cell the script writes, read back from the generated table. D2-7's trigger cooldown is a written 0: blank
    would be read as 0.25 seconds (ruled 2026-12-18)."""
    rows = _table("EnchantmentEffects.csv")
    header = {"Value Kind": "ValueKind", "Value Low": "ValueLow", "Value High": "ValueHigh",
              "Required Tags": "RequiredTags", "Condition Value": "ConditionValue", "Scale Step": "ScaleStep",
              "Action Event": "ActionEvent", "Event Value": "EventValue", "Fraction Of": "FractionOf",
              "Scale Max Steps": "ScaleMaxSteps", "Stack Seconds": "StackSeconds",
              "Stack Seconds High": "StackSecondsHigh", "Trigger Cooldown": "TriggerCooldown"}
    for each in script.DRAWBACKS:
        written = [row for row in rows if row["Enchantment"] == each.key]
        assert len(written) == len(each.effects), each.ident
        for row, cells in zip(written, each.effects, strict=True):
            for name, value in cells:
                cell = row[header.get(name, name)]
                if isinstance(value, str):
                    assert cell == value, (each.ident, name, cell)
                else:
                    assert cell != "" and float(cell) == value, (each.ident, name, cell)
    (drain,) = [row for row in rows if row["Enchantment"] == script.DRAWBACKS[3].key]
    assert drain["TriggerCooldown"] != "" and float(drain["TriggerCooldown"]) == 0.0


def test_each_jewellery_and_weapon_slot_holds_at_least_five_drawbacks_of_weight_one():
    """The new weight-1 drawbacks give Weapon, Gloves, Necklace and Relic more than four each (3, 4, 4 and 4 before
    2026-12-18). A floor, so a later drawback does not break it."""
    counts: dict[str, int] = {}
    for row in _table("EnchantmentsNegative.csv"):
        if float(row["Weight"] or 0) == 1.0:
            for slot in _slots(row):
                counts[slot] = counts.get(slot, 0) + 1
    assert counts.get("Weapon", 0) >= 5 and counts.get("Gloves", 0) >= 6, counts
    assert counts.get("Necklace", 0) >= 6 and counts.get("Relic", 0) >= 6, counts
