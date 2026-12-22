"""`tools/apply_code_built_rows_batch12_2026_12_21.py`, run on copies of the real workbook.

SINCE THE SAME DAY ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row or cell this script wrote. Nothing runs the script again, so the tests that ran it on a copy were removed, by the
owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE
THIS FILE AS IT WAS BEFORE THAT; the removed tests are in git history. They were removed when
`apply_code_built_rows_batch13_2026_12_21` became the newest script in `tools/tests/enchantment_scripts_in_order.py`, so
this one is no longer the newest.

WHAT IS HELD, as `test_apply_code_built_rows_batch11.py` held its seven before it stopped being the newest. The
repository's workbook holds the fourteen skill enchantments of War, Death and Demonic built in code with no workbook row:
the two batches of 2026-12-21 for skills no item could enchant, and Smoke Bomb's and Shield Charge's from 2026-12-10 and
2026-12-09. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes
them back, reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some
third value is refused with nothing saved; rows moved by another branch are still found by their keys. And the seventeen
effect rows are written out below, no condition and no tag row, each scoped to its one skill, at the pool's weights.

AND THE FOUR ROWS OF ISSUE #3265, each one more row on an enchantment written by an earlier script: they add
`Type.AOE.PointBlank` to its skill and write nothing else. The scripts that wrote those four still say their own rows
stand, which their own tests hold.

THE STATS ARE THE GAME'S. Each row's stat is named in game code outside the tests (`TEXT("<stat>")` in a `.cpp`), so a
row naming a stat the game was renamed away from fails here, not silently in play. The Unreal groups
`Cataclysm.FirstSkillEnchantment.` and `Cataclysm.SecondSkillEnchantment.` give the twelve by hand, and the two older
ones' own groups give theirs.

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

import apply_code_built_rows_batch12_2026_12_21 as script  # noqa: E402

SKILLS = (
    'Slipstream',
    'Vesselstep',
    'The Gathering',
    'Whisper of Madness',
    'Phalanx Stance',
    'Pale Rider',
    'Smoke Bomb',
    'Shield Charge',
    'Ashen Edge',
    'Hex of Cinders',
    'Blood Frenzy',
    'Cold Blood',
    'Exhume',
    'Grim Reach',
)


def test_the_repository_holds_the_fourteen():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


@pytest.mark.parametrize("stat", sorted({dict(row)["Stat"] for each in script.ALL_ENCHANTMENTS
                                         for row in each.effects if "Stat" in dict(row)}))
def test_each_stat_is_named_in_game_code(stat):
    """The game names every row's stat in a `.cpp` outside the tests, as a string the code passes, not only in a
    comment."""
    source = REPO_ROOT / "game" / "Source" / "Cataclysm"
    named = sorted(path.name for path in source.rglob("*.cpp")
                   if "Tests" not in path.parts and re.search(rf'TEXT\("{stat}"\)', path.read_text(encoding="utf-8")))
    # `CataclysmPlayerClassStats.cpp` only lists the stat; the reader is in another file.
    assert set(named) - {"CataclysmPlayerClassStats.cpp"}, (stat, named)


def test_they_are_the_pool_s_sentences_and_weights():
    """`docs/Skill_Enchantments.md` gives each of the fourteen this sentence and its "Wt"."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [2, 4, 3, 1, 2, 2, 3, 2, 2, 2, 2, 3, 2, 3]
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


def test_the_four_area_tag_rows_are_on_the_pool_s_enchantments():
    """Issue #3265: each of the four is named by the pool's own sentence. That the rows stand in the workbook is held by
    the first test above, and what they add by `test_enchantment_tag_rows.py`."""
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    assert len(script.AREA_TAG_ROWS) == 4 and script.AREA_TAG == "Type.AOE.PointBlank"
    for pool_id, sentence, _ in script.AREA_TAG_ROWS:
        assert f"| {pool_id} | {sentence} |" in pool, pool_id
