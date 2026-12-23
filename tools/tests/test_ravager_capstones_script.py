"""The Ravager's six new capstone options of 2026-12-21: `tools/apply_ravager_capstones_2026_12_22.py` and what it wrote.

These tests hold that the tree file and the generated tables hold the six sentences and the rows behind them and nothing
of what they replaced, that the script writes once and can be taken out again, and that a row somebody changed since is
refused with nothing written. The game's half is `game/Source/Cataclysm/Tests/CataclysmRavagerCapstonesTests.cpp`.
"""

from __future__ import annotations

import csv
import functools
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_ravager_capstones_2026_12_22 as edit  # noqa: E402
import generate_datatables as gen  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"

#: Every stat, condition and scale only the six options' old effects used.
GONE = ("metres_moved_before_attack", "health_restored_on_kill_at_no_cost", "ultimate_fervour_cost_reduction",
        "lethal_hit_survived_every_seconds")


def _csv(name: str) -> list[dict]:
    with open(DATA / name, encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


def _cells(path: pathlib.Path) -> dict:
    return {(sheet.title, cell.coordinate): cell.value for sheet in openpyxl.load_workbook(path)
            for line in sheet.iter_rows() for cell in line if cell.value is not None}


@functools.lru_cache(maxsize=1)
def _before() -> pathlib.Path:
    """A folder with the workbook and the tree file as they were before the edit. Made once a run."""
    folder = pathlib.Path(tempfile.mkdtemp(prefix="before_the_ravager_capstones_"))
    for name in (edit.BOOK, edit.TREE):
        shutil.copyfile(edit.DOCS / name, folder / name)
    edit.take_out(folder / edit.BOOK, folder)
    return folder


def test_the_documents_hold_the_edit():
    assert edit.apply(check_only=True) == 0


def test_the_generated_node_table_holds_the_six_sentences():
    held = {(row["Name"], option): row[f"Option{option}Description"] for row in _csv("PassiveNodes.csv")
            for option in (1, 2, 3)}
    for tier, option, (before, after) in zip((25, 25, 50, 50, 100, 200), (2, 3, 1, 3, 2, 3), edit.WORDS, strict=True):
        assert held[(f"Ravager_capstone_{tier}", option)] == after
        assert before not in held.values()


def test_the_generated_table_holds_the_edits_rows():
    def as_row(row: dict) -> tuple:
        return (row["Node"], int(row["Option"]), row["Stat"], row["ValueKind"], float(row["ValuePerPoint"]),
                row["RequiredTags"], row["Scale"], float(row["ScaleStep"]), int(row["ScaleMaxSteps"]))

    held = [as_row(row) for row in _csv("PassiveEffects.csv") if row["Node"].startswith("Ravager_capstone_")]
    for wanted in [after for _, after in edit.CHANGED] + edit.ADDED:
        row = (wanted["Node"], wanted["Option"], wanted["Stat"], wanted["Value Kind"], float(wanted["Value Per Point"]),
               wanted.get("Required Tags", ""), wanted.get("Scale", ""), float(wanted.get("Scale Step", 0)),
               int(wanted.get("Scale Max Steps", 0)))
        assert held.count(row) == 1, row


def test_nothing_reads_the_old_effects_any_more():
    """No generated table, no part of the generator, and no line of the game's code outside its comments."""
    for table in DATA.glob("*.csv"):
        text = table.read_text(encoding="utf-8")
        assert not re.findall(rf"\b(?:{'|'.join(GONE)})\b", text), table.name
    assert not set(GONE) & (set(gen.CONDITIONS) | set(gen.SCALES))
    listed = subprocess.run(["git", "grep", "-nE", "|".join(f'"{name}"' for name in GONE), "--", "game/Source"],
                            cwd=REPO_ROOT, capture_output=True, text=True, encoding="utf-8")
    assert listed.stdout == ""


def test_the_script_writes_once_and_take_out_puts_everything_back(tmp_path):
    for name in (edit.BOOK, edit.TREE):
        shutil.copyfile(_before() / name, tmp_path / name)
    before = _cells(tmp_path / edit.BOOK)

    assert edit.apply(tmp_path) == len(edit.CHANGED) + len(edit.ADDED) + len(edit.WORDS)
    assert edit.apply(tmp_path) == 0
    assert (tmp_path / edit.TREE).read_bytes() == (edit.DOCS / edit.TREE).read_bytes()
    assert _cells(tmp_path / edit.BOOK) != before

    edit.take_out(tmp_path / edit.BOOK, tmp_path)
    assert _cells(tmp_path / edit.BOOK) == before
    assert (tmp_path / edit.TREE).read_bytes() == (_before() / edit.TREE).read_bytes()


def test_a_row_somebody_changed_is_refused_and_nothing_is_written(tmp_path):
    for name in (edit.BOOK, edit.TREE):
        shutil.copyfile(_before() / name, tmp_path / name)
    book = openpyxl.load_workbook(tmp_path / edit.BOOK)
    header = [cell.value for cell in book[edit.SHEET][1]]
    (found,) = [row for row in book[edit.SHEET].iter_rows(min_row=2)
                if row[header.index("Stat")].value == "lethal_hit_survived_every_seconds"]
    found[header.index("Value Per Point")].value = 30
    book.save(tmp_path / edit.BOOK)
    held = {name: (tmp_path / name).read_bytes() for name in (edit.BOOK, edit.TREE)}
    with pytest.raises(edit.EditError, match="lethal_hit_survived_every_seconds"):
        edit.apply(tmp_path)
    assert {name: (tmp_path / name).read_bytes() for name in held} == held
