"""The script that writes Necrotic Ground's ruled regeneration sentence into the design workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

2026-12-03. `tools/reapply_necrotic_ground_workbook.py` replaces "Enemies standing in the fog regen their health at
10%/s." with the coordinating session's ruled sentence, "Enemies standing in the fog regen their health at 3%/s, and
bosses at 0.5%/s.", in the Description of the Death row Necrotic Ground, and nothing else. These tests hold that the
shipped workbook and the generated table carry it, that the script writes only that cell on a copy that does not, and
that it refuses a cell carrying neither sentence. The figures the game reads off the sentence are held by
`tools/tests/test_dungeon_modifier_rules_are_the_rows.py`.
"""
from __future__ import annotations

import csv
import pathlib
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import reapply_necrotic_ground_workbook as script  # noqa: E402

WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
MODIFIERS_CSV = REPO_ROOT / "game" / "Data" / "DungeonModifiers.csv"

#: The rest of the Description, which the ruling keeps word for word.
REST = ("The dungeon floor is covered in a spreading necrotic fog. The fog deals damage over time and reduces your "
        "healing effectiveness by 50% while standing in it. ")


def description(path: pathlib.Path) -> str:
    return script.find_cell(openpyxl.load_workbook(path)).value


def test_the_shipped_workbook_and_table_carry_the_ruled_sentence_and_the_script_finds_nothing_to_do(capsys):
    """The positive control: the row says the ruled sentence, once, after the rest kept word for word."""
    assert description(WORKBOOK) == REST + script.AFTER
    with MODIFIERS_CSV.open(encoding="utf-8", newline="") as handle:
        rows = [row for row in csv.DictReader(handle) if row["Name"] == "Death_Necrotic_Ground"]
    assert len(rows) == 1
    assert rows[0]["Description"] == REST + script.AFTER
    assert rows[0]["Weight"] == "10.0", "the ruling keeps the row's Weight"

    assert script.main(["--workbook", str(WORKBOOK), "--check"]) == 0
    out = capsys.readouterr().out
    assert "already set" in out and "0 of 1 cells to change; nothing written" in out, out


@pytest.mark.parametrize("text", [
    REST + script.BEFORE + " " + script.AFTER,
    REST + script.BEFORE + " " + script.BEFORE,
    REST + script.AFTER + " " + script.AFTER,
    REST,
    None,
])
def test_a_cell_with_both_sentences_either_twice_or_neither_is_neither(text):
    assert script.edited(text) == ("neither", None)
