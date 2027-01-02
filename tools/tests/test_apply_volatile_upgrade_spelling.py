"""`tools/apply_volatile_upgrade_spelling_2026_12_21.py`: the Volatile upgrade says "this city", under its old row name.

Only tests that need no copy of the workbook, by the owner's choice of 2026-12-11 recorded in `docs/DECISIONS.md`
(the workbook-script tests).

WHAT IS HELD (issue #1285, ruled 2026-09-14: "fix the description text only; do not rename the identifier"). The
repository's workbook and `game/Data/CityUpgrades.csv` say "this city". The row keeps the name it had while it said
"thie", because the C++ finds the upgrade by that name and a saved run holds it. And every sentence the generator keeps a
name for is one the sheet holds, so a later rewording cannot leave an entry that does nothing.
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

import apply_volatile_upgrade_spelling_2026_12_21 as script  # noqa: E402
import generate_datatables  # noqa: E402

ROW = "Explorer_Increases_the_chance_of_dungeons_on_thie"


def test_the_repository_workbook_says_this_city():
    lines = script.apply(check_only=True)
    assert lines[-1] == "0 of 1 cells to change; nothing written", lines


def test_the_csv_row_keeps_its_name_and_numbers_and_is_spelled_right():
    with CSV.open(encoding="utf-8", newline="") as handle:
        rows = {row["Name"]: row for row in csv.DictReader(handle)}
    assert rows[ROW]["Effect"] == script.NEW
    assert (rows[ROW]["Tier1Kind"], float(rows[ROW]["Tier1Value"])) == ("Percent", 0.25), rows[ROW]
    assert not [name for name, row in rows.items() if "thie" in row["Effect"].lower().split()], "still misspelled"
    assert f'TEXT("{ROW}")' in MAPPING.read_text(encoding="utf-8"), "the C++ no longer maps the row by this name"


def test_every_kept_row_name_belongs_to_a_sentence_the_sheet_holds():
    ws = openpyxl.load_workbook(script.WORKBOOK, read_only=True)[script.SHEET]
    sentences = {row[1] for row in ws.iter_rows(min_row=2, values_only=True)}
    kept = generate_datatables.CITY_UPGRADE_KEPT_ROW_NAMES
    # AND THE THREE OF 2027-01-01, whose effects are others under the names a saved run holds.
    assert kept == {
        script.NEW: ROW,
        "Dungeons here wait 3 days longer before they hit.": "Explorer_Dungeons_here_take_4_less_days_to_beat",
        "Dungeons here have 10% more enemies. The Hollow's waves and the last boss stay as they are.": "Explorer_Dungeons_here_have_5_more_floors",
        "Enemies in dungeons here have 5% less health.": "Explorer_Dungeons_here_have_5_fewer_floors_to_a"}
    assert set(kept) <= sentences, set(kept) - sentences
