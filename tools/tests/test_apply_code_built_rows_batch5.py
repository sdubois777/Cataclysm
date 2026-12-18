"""`tools/apply_code_built_rows_batch5_2026_12_16.py`, run on copies of the real workbook.

SINCE 2026-12-17 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row or cell this script wrote. The script's pull request has merged and nothing runs the script again, so the tests
that ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history. They were removed when `apply_code_built_rows_batch6_2026_12_17` became the newest script in
`tools/tests/enchantment_scripts_in_order.py`, so this one is no longer the newest.

WHAT IS HELD, as `test_apply_code_built_rows_batch4.py` held its ten. The repository's workbook holds the four skill
enchantments of Death's batch 4, built in code in #3374, and the generic "Your hits cannot be evaded" for weapons and
gloves (2026-12-16). Taken out by the script's own `take_out`, `--check` reports
work pending and writes nothing; a run writes them back, reproducing the repository's two sheets value for value; a
second run writes nothing; a cell holding some third value is refused with nothing saved; rows moved by another branch
are still found by their keys. And the seven effect rows are written out below, no action and no tag row, each skill
enchantment scoped to its one skill, at the pool's weights, and the generic one bound to two gear slots and reaching
every hit.

THE STATS ARE THE GAME'S. Each row's stat is a code-built stat named in game code outside the tests (`TEXT("<stat>")` in
a `.cpp`), so a row naming a stat the game was renamed away from fails here, not silently in play. The Unreal group
`Cataclysm.DeathDelivery.` gives each row by hand.

THE SCOPE TEST READS THE SCOPE FROM THE SCRIPT, not from a tag list of its own, so a change to the script's scope
reaches it.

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

import apply_code_built_rows_batch5_2026_12_16 as script  # noqa: E402

SKILLS = ("Gravebell", "Grim Swath", "Hungering Soul", "Mercy Stroke")


def test_the_repository_holds_the_five():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_gravebell_carries_no_necrosis_chance_row():
    """Its sentence states "100% Necrosis chance", and Gravebell's own skill cell already lays Necrosis on every blow
    of the skill that lands (`Ailment=Necrosis`), so no chance row is written: only the throw's two."""
    (bell,) = [each for each in script.SKILL_ENCHANTMENTS if each.pool_id == "DTH-GS-H-2"]
    assert [dict(row)["Stat"] for row in bell.effects] == ["strike_thrown_metres", "strike_thrown_returns"]
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        (gravebell,) = [row for row in csv.DictReader(handle) if row["SkillName"] == "Gravebell"]
    assert "Ailment=Necrosis" in gravebell["ShapeParams"], gravebell["ShapeParams"]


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
    """`docs/Skill_Enchantments.md` gives each of the four this sentence and its "Wt": 1, 2, 2 and 2."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [1, 2, 2, 2]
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


def test_your_hits_cannot_be_evaded_is_bound_to_weapons_and_gloves_and_reaches_every_hit():
    """The coordinating session's ruling of 2026-12-16: "Your hits cannot be evaded", a positive Generic enchantment,
    weapons and gloves only, weight 2 (the writing session proposed 1). Its tags are two `Item.Slot.` tags and nothing
    else, so it names no skill and binds to those two gear slots, both of which item bases occupy. Its one effect row
    states the switch 1 and overrides the planner's Required Tags with nothing, so every hit asks it."""
    (row,) = script.GENERIC_ENCHANTMENTS
    assert row.sentence == "Your hits cannot be evaded"
    assert row.weight == 2
    tags = [tag.strip() for tag in row.skill_tags.split(",")]
    assert tags == ["Item.Slot.Weapon", "Item.Slot.Gloves"]
    with (REPO_ROOT / "game" / "Data" / "ItemBases.csv").open(encoding="utf-8-sig", newline="") as handle:
        slots = {base["Slot"] for base in csv.DictReader(handle)}
    assert {tag.removeprefix("Item.Slot.") for tag in tags} <= slots, slots
    (effect,) = row.effects
    cells = dict(effect)
    assert cells == {"Stat": "hit_evasion_suppressed", "Value Kind": "flat", "Value Low": 1, "Value High": 1,
                     "Required Tags": None}, cells
