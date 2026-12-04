"""The script that writes Necrotic Ground's ruled regeneration sentence into the design workbook.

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
import shutil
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


def copy_with(tmp_path: pathlib.Path, text: str) -> pathlib.Path:
    """A copy of the shipped workbook whose Necrotic Ground Description is `text`."""
    copy = tmp_path / "workbook.xlsx"
    shutil.copyfile(WORKBOOK, copy)
    book = openpyxl.load_workbook(copy)
    script.find_cell(book).value = text
    book.save(copy)
    return copy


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


def test_on_a_workbook_with_the_old_sentence_it_writes_that_cell_and_no_other(tmp_path, capsys):
    copy = copy_with(tmp_path, REST + script.BEFORE)
    before = script.snapshot(openpyxl.load_workbook(copy))

    assert script.main(["--workbook", str(copy), "--no-generate"]) == 0
    assert "wrote 1 cells, and no other cell changed" in capsys.readouterr().out

    after = script.snapshot(openpyxl.load_workbook(copy))
    changed = {key for key in set(before) | set(after) if before.get(key) != after.get(key)}
    cell = script.find_cell(openpyxl.load_workbook(copy)).coordinate
    assert changed == {(script.SHEET, cell)}, changed
    assert description(copy) == REST + script.AFTER

    assert script.main(["--workbook", str(copy), "--check"]) == 0, "a second run is a positive control"
    assert "0 of 1 cells to change" in capsys.readouterr().out


def test_it_refuses_a_cell_that_carries_neither_sentence_and_writes_nothing(tmp_path):
    copy = copy_with(tmp_path, REST + "Enemies standing in the fog regen their health at 5%/s.")
    before = copy.read_bytes()
    with pytest.raises(SystemExit) as refused:
        script.main(["--workbook", str(copy), "--no-generate"])
    assert "refusing" in str(refused.value)
    assert copy.read_bytes() == before


@pytest.mark.parametrize("text", [
    REST + script.BEFORE + " " + script.AFTER,
    REST + script.BEFORE + " " + script.BEFORE,
    REST + script.AFTER + " " + script.AFTER,
    REST,
    None,
])
def test_a_cell_with_both_sentences_either_twice_or_neither_is_neither(text):
    assert script.edited(text) == ("neither", None)
