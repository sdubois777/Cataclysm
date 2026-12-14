"""`tools/apply_data_only_skill_enchantments_2026_12_14.py`, run on copies of the real workbook.

SINCE 2026-12-14 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history. They were removed when `apply_code_built_rows_batch2_2026_12_14` became the newest script in
`tools/tests/enchantment_scripts_in_order.py`, so this one is no longer the newest.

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
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import apply_data_only_skill_enchantments_2026_12_14 as script  # noqa: E402

SKILLS = ("Bolt Trap", "Armor Piercing Bolt", "Executioner's Arc", "Shield Bash", "Shield Wall", "Rending Strike",
          "Lunge", "Catapult Stone", "Snare Line", "Whip Swing")


def _skills() -> dict[str, dict[str, str]]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return {row["SkillName"]: row for row in csv.DictReader(handle)}


def _params(skill: str) -> dict[str, str]:
    cell = _skills()[skill]["ShapeParams"]
    return dict(part.strip().split("=", 1) for part in cell.split(";") if part.strip())


def test_the_repository_holds_the_ten():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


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
