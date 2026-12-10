"""A skill enchantment script's `take_out` finds its rows by row name, so a sentence reworded after its first
48 characters is still taken out.

WHY. Until 2026-12-10 each script found its benefit by the whole sentence. Shield Bash's sentence was reworded that
day ("stunning each as the bash does" became "stunning each for 1.5 seconds as the bash does"), and the edited script
then refused to take out the row it had written before: "Enchantments: 0 rows hold ...; cannot take it out". The row
name is built from the first 48 characters, as the generator builds it, so it is the key a reword keeps.
`take_out_rows` in `tools/apply_skill_enchantments_2026_12_04.py` is the one implementation every script calls.
"""

from __future__ import annotations

import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_shield_bash_throw_2026_12_09 as script  # noqa: E402
from apply_skill_enchantments_2026_12_04 import NAME_CHARACTERS, POSITIVES, RulingError  # noqa: E402


def _reword(path: pathlib.Path, at: int) -> str:
    """Change the benefit's sentence at character `at`, and return the new sentence."""
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantments"]
    sentence = script.SKILL_ENCHANTMENTS[0].sentence
    (row,) = [row for row in range(2, sheet.max_row + 1) if sheet.cell(row, POSITIVES).value == sentence]
    reworded = sentence[:at] + "X" + sentence[at + 1:]
    sheet.cell(row, POSITIVES).value = reworded
    book.save(path)
    return reworded


def _holds(path: pathlib.Path, text: str) -> bool:
    book = openpyxl.load_workbook(path, read_only=True)
    return any(row[POSITIVES - 1] == text for row in book["Enchantments"].iter_rows(values_only=True))


@pytest.fixture
def copy(tmp_path) -> pathlib.Path:
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    return workbook


def test_a_sentence_reworded_after_its_first_48_characters_is_still_taken_out(copy):
    reworded = _reword(copy, NAME_CHARACTERS + 5)
    script.take_out(copy)
    assert not _holds(copy, reworded)
    book = openpyxl.load_workbook(copy, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    column = list(rows[0]).index("Enchantment")
    assert not [row for row in rows if row[column] == script.SKILL_ENCHANTMENTS[0].key]


def test_a_sentence_changed_inside_its_first_48_characters_is_refused_and_nothing_is_saved(copy):
    """A change there renames the row, so the copy no longer holds the row this script wrote."""
    _reword(copy, 10)
    before = copy.read_bytes()
    with pytest.raises(RulingError, match="0 rows are named Positive_Your_Shield_Bash.*cannot take it out"):
        script.take_out(copy)
    assert copy.read_bytes() == before
