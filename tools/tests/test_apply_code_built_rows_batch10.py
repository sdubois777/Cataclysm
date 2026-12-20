"""`tools/apply_code_built_rows_batch10_2026_12_19.py`, run on copies of the real workbook.

SINCE 2026-12-20 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row or cell this script wrote. The script's pull request has merged and nothing runs the script again, so the tests
that ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history. They were removed when `apply_code_built_rows_batch11_2026_12_20` became the newest script in
`tools/tests/enchantment_scripts_in_order.py`, so this one is no longer the newest.

WHAT IS HELD, as `test_apply_code_built_rows_batch9.py` held its five. The repository's workbook holds the 33 skill
enchantments of War, Death and Demonic that the delivery batches of 2026-12-18 and 2026-12-19 built in code with no
workbook row. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes
them back, reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some
third value is refused with nothing saved; rows moved by another branch are still found by their keys. And the 37 effect
rows are written out below, no action and no tag row, each scoped to its one skill, at the pool's weights.

THE STATS ARE THE GAME'S. Each row's stat is named in game code outside the tests (`TEXT("<stat>")` in a `.cpp`), so a
row naming a stat the game was renamed away from fails here, not silently in play. The script's `docs/DECISIONS.md`
entry names the Unreal test that gives each row by hand.

THE SCOPE TEST READS THE SCOPE FROM THE SCRIPT, not from a tag list of its own, so a change to the script's scope
reaches it. Pall of Ending's is every Death weapon's aura, so its scope names no weapon and still reaches one skill.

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

import apply_code_built_rows_batch10_2026_12_19 as script  # noqa: E402

SKILLS = (
    'Fortify',
    'Battle Rage',
    'Headlong Charge',
    'Suppressing Fire',
    'Grapple',
    'Vanishing Trap',
    'Iron Skin',
    'Bull Rush',
    'Sundering Arc',
    'Savage Leap',
    'Annihilator',
    'Braced Guard',
    'Cavalry Charge',
    'Iron Fortress',
    'Bladestorm',
    'Entangle',
    'Pall of Ending',
    'Effigy',
    'Hemlock',
    'Shallow Graves',
    'Grave Muster',
    'Wailing Host',
    'Barrow Guard',
    'Grave Mouth',
    'Bone Choir',
    'Death Warrant',
    'Danse Macabre',
    'Death Grip',
    "Butcher's Heat",
    'Quarry',
    'Extinction',
    'Molten Crush',
    'Coil of Embers',
)


def test_the_repository_holds_the_33():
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
    """`docs/Skill_Enchantments.md` gives each of the 33 this sentence and its "Wt"."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [
        2, 2, 3, 3, 3, 1, 2, 2, 2, 1, 3, 3, 2, 2, 1, 1, 2, 2, 2, 2, 3, 3, 3, 2, 2, 2, 2, 3, 3, 2, 2, 1, 2,
    ]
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
