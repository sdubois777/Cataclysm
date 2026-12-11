"""`tools/apply_flaying_lash_echo_2026_12_10.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_earthquake_star.py` holds the star. The repository's workbook holds the one. Taken out by
the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back, reproducing the
repository's two sheets value for value; a second run writes nothing; a cell holding some third value is refused with
nothing saved; rows moved by another branch are still found by their keys. And the second crack is one
`echo_hit_later` row on `hit_dealt`, 50 to 70, 0.4 seconds later, with no Trigger Cooldown, scoped to Flaying Lash
alone, at the pool's weight of 3.

THE SCOPE TEST READS THE SCOPE FROM THE SCRIPT, not from a tag list of its own, so a change to the script's scope
reaches it. Earthquake's scope test names its tags itself, so a break in that script's scope never reached it.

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
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import apply_flaying_lash_echo_2026_12_10 as script  # noqa: E402
import generate_datatables as generator  # noqa: E402

def test_the_repository_holds_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_the_action_is_the_generators_and_takes_no_default_trigger_cooldown():
    assert generator.ECHO_HIT_LATER_ACTION == "echo_hit_later"
    assert "echo_hit_later" in generator.ACTIONS_WITH_NO_DEFAULT_TRIGGER_COOLDOWN


def test_it_is_the_pool_s_sentence_and_weight_of_three():
    """`docs/Skill_Enchantments.md` gives WAR-WHP-H-4 this sentence and a "Wt" of 3."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [3]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    (line,) = [each for each in pool.splitlines() if each.startswith("| WAR-WHP-H-4 |")]
    cells = [cell.strip() for cell in line.strip("|").split("|")]
    assert cells[1] == script.SKILL_ENCHANTMENTS[0].sentence
    assert cells[6] == "3", cells


def test_the_scope_names_flaying_lash_alone():
    """The script's own scope, read against `game/Data/WeaponSkills.csv`: every skill carrying all its tags is Flaying
    Lash. The other War whip skills and the other whips' heavies each lack one of the three."""
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        skills = list(csv.DictReader(handle))
    required = {tag.strip() for tag in script.SKILL_ENCHANTMENTS[0].skill_tags.split(",")}
    reached = [row["SkillName"] for row in skills if required <= {tag.strip() for tag in row["Tags"].split(",")}]
    assert reached == ["Flaying Lash"], reached
