"""`tools/apply_data_only_drawbacks_2026_12_18.py`, run on copies of the real workbook.

SINCE 2026-12-18 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row or cell this script wrote. The script's pull request has merged and nothing runs the script again, so the tests
that ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history. They were removed when `apply_code_built_rows_batch7_2026_12_18` became the newest script in
`tools/tests/enchantment_scripts_in_order.py`, so this one is no longer the newest.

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
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import apply_data_only_drawbacks_2026_12_18 as script  # noqa: E402


def test_the_repository_holds_the_eight():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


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
