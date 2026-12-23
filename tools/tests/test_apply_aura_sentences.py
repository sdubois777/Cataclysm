"""`tools/apply_aura_sentences_2026_12_05.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD. The repository's workbook holds the three corrected sentences. Taken out by the script's own
`take_out`, `--check` reports work pending and writes nothing; a run writes them back, reproducing the repository's
Weapon Skills sheet value for value; a second run writes nothing; a cell holding some third value is refused with
nothing saved. And the five unbuilt auras kept the drain sentence, because the owner's scope was Demonic, War and Death.

SINCE 2026-12-23 THE FOUR THAT STILL SAID IT SAY THAT THEY RESERVE MANA, by `tools/reapply_bug_batch_9_workbook.py`: no aura
has drained any since 2026-11-27.
"""

from __future__ import annotations

import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_aura_sentences_2026_12_05 as script  # noqa: E402

LATER_AURAS = ("Exposing Light", "Miasma", "Unreason", "Gnawing Want")


def _description(path: pathlib.Path, name: str) -> str:
    return script.find_cell(openpyxl.load_workbook(path), name).value


def test_the_repository_holds_the_three():
    lines = script.apply(script.WORKBOOK, check_only=True)
    assert lines[-1] == "0 of 3 cells to change; nothing written"
    for name, _, after in script.EDITS:
        assert _description(script.WORKBOOK, name) == after
        assert after.endswith(" Reserves part of your maximum mana while active.")


def test_only_the_last_sentence_differs():
    for _, before, after in script.EDITS:
        assert before.removesuffix(script.OLD_SENTENCE) == after.removesuffix(script.NEW_SENTENCE)


def test_the_four_others_say_they_reserve_too():
    for name in LATER_AURAS:
        assert _description(script.WORKBOOK, name).endswith(script.NEW_SENTENCE), name
