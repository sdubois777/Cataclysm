"""`tools/apply_skill_tags_2026_12_10.py`: the committed workbook holds its 81 tags, a second run writes nothing, and
it refuses a Tags cell somebody changed. The rules that decide each tag are held by
`test_every_skill_carries_the_tags_its_shape_requires.py`.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.
"""
from __future__ import annotations

import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_skill_tags_2026_12_10 as script  # noqa: E402

WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"


def test_the_script_names_81_tags_on_70_skills():
    assert len(script.ADDITIONS) == 70
    assert sum(len(added) for _, _, added in script.ADDITIONS) == 81
    assert len({skill for skill, _, _ in script.ADDITIONS}) == 70


def test_the_committed_workbook_holds_every_tag():
    assert script.apply(WORKBOOK, check_only=True) == ["every skill already carries these tags; nothing written"]
