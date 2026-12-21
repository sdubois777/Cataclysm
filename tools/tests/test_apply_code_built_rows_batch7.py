"""`tools/apply_code_built_rows_batch7_2026_12_18.py`, run on copies of the real workbook.

SINCE 2026-12-18 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row or cell this script wrote. The script's pull request has merged and nothing runs the script again, so the tests
that ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history. They were removed when `apply_molten_cleave_line_across_arc_2026_12_18` became the newest script in
`tools/tests/enchantment_scripts_in_order.py`, so this one is no longer the newest. So were the two tests that held
Molten Cleave's row and its forward-line enchantment back: that script writes both.

WHAT IS HELD, as `test_apply_code_built_rows_batch6.py` held its five before it stopped being the newest. The
repository's workbook holds four of the five skill enchantments of Demonic's second delivery batch, built in code on
2026-12-18: Buried Fire, Reel, Compel and Thicket. Taken out by the script's own `take_out`, `--check` reports work
pending and writes nothing; a run writes them back, reproducing the repository's two sheets value for value; a second
run writes nothing; a cell holding some third value is refused with nothing saved; rows moved by another branch are
still found by their keys. And the four effect rows are written out below, no action and no tag row, each scoped to
its one skill, at the pool's weights.

MOLTEN CLEAVE IS NOT CHANGED HERE, NEITHER ITS OWN ROW NOR ITS ENCHANTMENT. The coordinating session ruled on
2026-12-18 that its two cells, `GroundAcrossArc=1` and `GroundRadius=1.5`, and the repricing they bring are their own
change after this batch, because they move the base skill's damage for every player; and that the forward-line row
(DEM-GAX-H-1) goes with them, because it is laid `GroundRadius` wide either side and at 4 m it would lay a round patch,
not its 8 m line. Tests below hold that this script leaves Molten Cleave's row alone and writes no forward-line row.

THE STATS ARE THE GAME'S. Each row's stat is named in game code outside the tests (`TEXT("<stat>")` in a `.cpp`), so a
row naming a stat the game was renamed away from fails here, not silently in play. The Unreal group
`Cataclysm.DemonicDeliveryTwo.` gives each row by hand.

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
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import apply_code_built_rows_batch7_2026_12_18 as script  # noqa: E402

SKILLS = ("Buried Fire", "Reel", "Compel", "Thicket")


def test_the_repository_holds_the_four():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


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
    """`docs/Skill_Enchantments.md` gives each of the four this sentence and its "Wt": 2, 2, 3 and 3."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [2, 2, 3, 3]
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
