"""`tools/apply_aura_reservation_2026_11_27.py`, run on copies of the real workbook and tree files.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD. The script is idempotent and refusing, and finds every row by its key: so on a copy of the workbook as it
stood BEFORE the ruling, `--check` reports work pending; a run writes it; a second run writes nothing; and a cell holding
some third value is refused with nothing saved. The copy is put back into its unruled state here, from the script's own
old values, so the test exercises the transformation whatever state `docs/` is in by the time it runs.

AND A WORKBOOK ANOTHER BRANCH HAS CHANGED. The Soul Collector rework rewrites the same workbook, so rows move; the
script is run on a copy with rows inserted above every row it edits, and must still find each by its key.
"""

from __future__ import annotations

import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_aura_reservation_2026_11_27 as ruling  # noqa: E402

def test_the_new_keys_are_the_generator_s_row_names():
    """The keys are computed with the generator's own `row_name`, from the first 48 characters."""
    assert ruling.NEW_POSITIVE == "Positive_Your_auras_reserve_30_50_less_mana"
    assert ruling.NEW_NEGATIVE == "Negative_Your_auras_reserve_50_100_increased_mana"
    assert [b.key for b in ruling.NEW_BENEFITS] == [
        "Positive_Your_auras_reserve_15_30_reduced_mana",
        "Positive_Each_aura_you_hold_reserves_5_15_less_mana",
        "Positive_Your_gadgets_reserve_15_30_reduced_Fervour"]


def test_the_repository_holds_the_ruling():
    """The committed workbook and tree files already hold everything the ruling writes: the check that still fails if
    a later edit changes a cell or a tree line this ruling wrote."""
    report = ruling.apply(ruling.WORKBOOK, ruling.DOCS, check_only=True)
    assert report[-1] == "everything is already written; nothing written", report
