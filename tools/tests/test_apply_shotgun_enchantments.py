"""`tools/apply_shotgun_enchantments_2026_12_05.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_death_skill_enchantments_slice2.py` holds slice 2's three. The repository's workbook holds
the three. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes
them back, reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some
third value is refused with nothing saved; rows moved by another branch are still found by their keys. And each is one
`can_shotgun` row stating 1, scoped to the tag the coordinating session ruled, at weight 1.

THE SCRIPTS THAT WROTE AFTER THIS ONE are taken out of a copy first, the latest first, from the one list in
`tools/tests/enchantment_scripts_in_order.py`, so this round trip compares with the workbook as this script
found it.
"""

from __future__ import annotations

import csv
import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_shotgun_enchantments_2026_12_05 as script  # noqa: E402

def test_the_repository_holds_the_three():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_each_is_weight_one_the_coordinating_session_s_reading_of_t1():
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [1, 1, 1]


def test_every_skill_that_detonates_or_bursts_minions_carries_the_minion_row_s_tag():
    """The minion row reaches the detonations through `Keyword.Summon`, which the script's docstring says each of these
    six carries. Read from `game/Data/WeaponSkills.csv`, so a skill that loses the tag shows here."""
    named = {"Gravebell", "Barrow Leap", "Open Grave", "Grave Return", "Marrow Lance", "Grave Mouth"}
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        tags = {row["SkillName"]: {tag.strip() for tag in row["Tags"].split(",")} for row in csv.DictReader(handle)}
    assert named <= tags.keys(), named - tags.keys()
    assert {name for name in named if "Keyword.Summon" not in tags[name]} == set()
