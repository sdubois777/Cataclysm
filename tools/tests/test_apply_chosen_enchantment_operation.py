"""`tools/apply_chosen_enchantment_operation_2026_12_17.py`: the Crafting sheet prices the chosen-enchantment craft.

Only tests that need no copy of the workbook, by the owner's choice of 2026-12-11 recorded in `docs/DECISIONS.md`
(the workbook-script tests).

WHAT IS HELD. The repository's workbook has the row, the generated `ForgeOperations.csv` says the same, its gold is
the sheet's Gold Per Craft Day times its days, and the code reads the row by the name the generator gives it.
"""

from __future__ import annotations

import csv
import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"
FORGE_H = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Items" / "CataclysmForge.h"
FORGE_CPP = FORGE_H.with_suffix(".cpp")
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_chosen_enchantment_operation_2026_12_17 as script  # noqa: E402


def operations() -> dict[str, dict]:
    with (DATA / "ForgeOperations.csv").open(encoding="utf-8", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


def test_the_repository_workbook_holds_the_row():
    lines = script.apply(script.WORKBOOK, check_only=True)
    assert lines[-1] == "0 of 1 rows to add; nothing written", lines


def test_the_operations_csv_prices_the_chosen_craft_by_the_sheets_rule():
    rows = operations()
    chosen = rows["Operation_Chosen_Enchantment"]
    assert (chosen["Materials"], chosen["CRImpact"], chosen["BaseDays"]) == ("Aetherial Shard", "10 CR", "4"), chosen
    assert float(chosen["BaseGold"]) == script.BASE_GOLD == 250 * script.BASE_DAYS, chosen
    assert "learned" in chosen["Note"], chosen
    # THE LAST UNTIL 2026-12-30, when Change Base was added under it.
    assert list(rows)[-2:] == ["Operation_Chosen_Enchantment", "Operation_Change_Base"], (
        "the row is not the table's last but one, above Change Base")


def test_the_code_reads_the_row_by_its_generated_name():
    header = FORGE_H.read_text(encoding="utf-8")
    source = FORGE_CPP.read_text(encoding="utf-8")
    assert 'UCataclysmForge::ChosenEnchantmentOperationRow = TEXT("Operation_Chosen_Enchantment");' in source
    assert f"static constexpr int32 ChosenEnchantmentBaseDays = {script.BASE_DAYS};" in header
