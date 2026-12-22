"""What the owner's Masochist tree edit of 2026-12-21 rewrote, for tests that hold an earlier script's sentences.

WHY. The same reason as `without_the_necromancer_tree_edit.py`, whose shape this has: a test holds an earlier script's
sentences against the tree files, and the edit (`tools/apply_masochist_tree_edit_2026_12_21.py`) came after it and rewrote
some of them. A copy of the workbook and the tree files is taken back whole by that script's `take_out`, which
`without_the_every_point_pays_batch.docs()` and its two siblings call first of all.
"""

from __future__ import annotations

import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_masochist_tree_edit_2026_12_21 as sentences  # noqa: E402


def sentence_now(sentence: str) -> str:
    """`sentence`, as an earlier script wrote it, as the repository holds it: the edit's own text where it rewrote it."""
    return next((after for pairs in sentences.WORDS.values() for before, after in pairs if before == sentence), sentence)
