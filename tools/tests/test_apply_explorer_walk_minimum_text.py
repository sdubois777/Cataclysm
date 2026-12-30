"""`tools/apply_explorer_walk_minimum_text_2026_12_17.py`: the Explorer upgrade "4 less days" states the walk minimum.

Only tests that need no copy of the workbook, by the owner's choice of 2026-12-11 recorded in `docs/DECISIONS.md`
(the workbook-script tests).

WHAT IS HELD. The repository's workbook and `game/Data/CityUpgrades.csv` both say "to a minimum of half the dungeon's
starting depth", the minimum the game has used since the owner's edit of 2026-12-17 (`FCataclysmDungeon::
MinimumWalkDays`). The row keeps its name and its numbers, so the C++ that maps it still finds it and the upgrade is
worth what it was. That script left "5 fewer floors, to a minimum of 1." as it was, because the owner said then that
floors may go down to 1. SINCE 2026-12-30 THEY MAY NOT: the owner limited the floors to half the starting floors, and
the cell says so (`docs/DECISIONS.md` of that day; the last test here held the old sentence until then).
"""

from __future__ import annotations

import csv
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
CSV = REPO_ROOT / "game" / "Data" / "CityUpgrades.csv"
MAPPING = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Data" / "CataclysmCityUpgradeMapping.cpp"
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_explorer_walk_minimum_text_2026_12_17 as script  # noqa: E402

ROW = "Explorer_Dungeons_here_take_4_less_days_to_beat"


def test_the_repository_workbook_holds_the_new_sentence():
    lines = script.apply(script.WORKBOOK, check_only=True)
    assert lines[-1] == "0 of 1 cells to change; nothing written", lines
    assert script.find_cell(openpyxl.load_workbook(script.WORKBOOK), script.OLD, script.NEW).value == script.NEW


def test_the_csv_row_keeps_its_name_and_numbers_and_says_the_new_minimum():
    with CSV.open(encoding="utf-8", newline="") as handle:
        rows = {row["Name"]: row for row in csv.DictReader(handle)}
    row = rows[ROW]
    assert row["Effect"] == script.NEW
    assert (row["Tier1Kind"], float(row["Tier1Value"])) == ("Flat", 4.0), row
    assert f'TEXT("{ROW}")' in MAPPING.read_text(encoding="utf-8"), "the C++ no longer maps the row by this name"


def test_the_floor_upgrade_says_half_the_starting_floors():
    ws = openpyxl.load_workbook(script.WORKBOOK, read_only=True)[script.SHEET]
    texts = [row[1] for row in ws.iter_rows(min_row=2, values_only=True) if row[0] == "Explorer"]
    assert "Dungeons here have 5 fewer floors, to a minimum of half the dungeon's starting floors." in texts, texts
    assert "Dungeons here have 5 fewer floors, to a minimum of 1." not in texts, texts
    assert script.OLD not in texts
