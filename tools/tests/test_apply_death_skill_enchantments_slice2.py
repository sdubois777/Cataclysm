"""`tools/apply_death_skill_enchantments_slice2_2026_12_05.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_death_skill_enchantments_slice1.py` holds slice 1's nine. The repository's workbook holds
the three. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes
them back, reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some
third value is refused with nothing saved; rows moved by another branch are still found by their keys. And each row is
one `pull_toward_aim_metres` row, scoped to its skill's three tags, with the pool's sentence unchanged.

THE SCRIPTS THAT WROTE AFTER THIS ONE are taken out of a copy first, the latest first, from the one list in
`tools/tests/enchantment_scripts_in_order.py`, so this round trip compares with the workbook as this script
found it.
"""

from __future__ import annotations

import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_death_skill_enchantments_slice2_2026_12_05 as script  # noqa: E402

def test_the_repository_holds_the_three():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_the_sentences_and_weights_are_the_pool_s():
    """Each sentence and "Wt" is its row's in `docs/Skill_Enchantments.md`, read from the document: the coordinating
    session ruled on 2026-12-05 that the sentences stay as written."""
    text = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    for each in script.SKILL_ENCHANTMENTS:
        (line,) = [line for line in text.splitlines() if line.startswith(f"| {each.pool_id} |")]
        cells = [cell.strip() for cell in line.split("|")]
        assert cells[2] == each.sentence, each.pool_id
        assert int(cells[7]) == each.weight, each.pool_id


def test_slice_one_still_writes_its_own_nine():
    """Slice 1's planners now take a list of rows, defaulting to its own; its repository check still holds."""
    import apply_death_skill_enchantments_slice1_2026_12_05 as slice1
    assert slice1.apply(slice1.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"
