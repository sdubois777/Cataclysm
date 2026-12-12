"""`tools/apply_rending_strike_line_2026_12_11.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history. They were removed when `apply_code_built_rows_2026_12_11` became the newest script in
`tools/tests/enchantment_scripts_in_order.py`, so this one is no longer the newest.

WHAT IS HELD, as `test_apply_flaying_lash_echo.py` holds the second crack. The repository's workbook holds the one. Taken out by
the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back, reproducing the
repository's two sheets value for value; a second run writes nothing; a cell holding some third value is refused with
nothing saved; rows moved by another branch are still found by their keys. And the line is one `strike_line_metres`
row, flat 6, with no action, scoped to Rending Strike alone, at the pool's weight of 3.

THE SCOPE TEST READS THE SCOPE FROM THE SCRIPT, not from a tag list of its own, so a change to the script's scope
reaches it.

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

import apply_rending_strike_line_2026_12_11 as script  # noqa: E402
import generate_datatables as generator  # noqa: E402


def test_the_repository_holds_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_the_stat_is_the_one_the_generator_refuses_bad_rows_of():
    assert generator.STRIKE_LINE_METRES_STAT == "strike_line_metres"
    assert generator.refuse_a_strike_line_row_the_game_cannot_read(
        "EnchantmentEffects", [{"Name": "Line#1", "Stat": "strike_line_metres", "ValueKind": "flat", "ValueLow": 6.0,
                                "ValueHigh": 6.0, "RequiredTags": script.RENDING_STRIKE, "Action": ""}]) == []


def test_it_is_the_pool_s_sentence_and_weight_of_three():
    """`docs/Skill_Enchantments.md` gives WAR-SW-H-1 this sentence and a "Wt" of 3."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [3]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    (line,) = [each for each in pool.splitlines() if each.startswith("| WAR-SW-H-1 |")]
    cells = [cell.strip() for cell in line.strip("|").split("|")]
    assert cells[1] == script.SKILL_ENCHANTMENTS[0].sentence
    assert cells[6] == "3", cells


def test_the_scope_names_rending_strike_alone():
    """The script's own scope, read against `game/Data/WeaponSkills.csv`: every skill carrying all its tags is Rending
    Strike. The other War sword skills and the other swords' heavies each lack one of the three."""
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        skills = list(csv.DictReader(handle))
    required = {tag.strip() for tag in script.SKILL_ENCHANTMENTS[0].skill_tags.split(",")}
    reached = [row["SkillName"] for row in skills if required <= {tag.strip() for tag in row["Tags"].split(",")}]
    assert reached == ["Rending Strike"], reached
