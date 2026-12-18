"""`tools/apply_learned_affix_crafting_text_2026_12_17.py`: the Crafting sheet states crafting slice 3's rules.

Only tests that need no copy of the workbook, by the owner's choice of 2026-12-11 recorded in `docs/DECISIONS.md`
(the workbook-script tests).

WHAT IS HELD. The repository's workbook holds the seven new values (the chosen affix at "5 CR" and 1 base day, Raise
Tier's "The tier reached", the learned cap on both notes and on the Potency Crystal, and the Chaos Stabilizer's "the
craft it is used with"), the generated CSVs say the same, and neither operation's Base Gold moved from 250.
"""

from __future__ import annotations

import csv
import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_learned_affix_crafting_text_2026_12_17 as script  # noqa: E402


def rows(name: str) -> dict[str, dict]:
    with (DATA / name).open(encoding="utf-8", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


def test_the_repository_workbook_holds_every_new_value():
    lines = script.apply(script.WORKBOOK, check_only=True)
    assert lines[-1] == f"0 of {len(script.CELLS)} cells to change; nothing written", lines
    assert len(script.CELLS) == 7


def test_the_operations_csv_says_the_new_rules_at_the_same_price():
    operations = rows("ForgeOperations.csv")
    added = operations["Operation_Deterministic_Affix"]
    raised = operations["Operation_Upgrade_Affix_Tier"]
    assert (added["CRImpact"], added["BaseDays"], float(added["BaseGold"])) == ("5 CR", "1", 250.0), added
    assert "learned" in added["Note"] and "tier 1" in added["Note"], added
    assert (raised["BaseDays"], float(raised["BaseGold"])) == ("The tier reached", 250.0), raised
    assert "never past the tier learned" in raised["Note"], raised


def test_the_materials_csv_says_the_learned_cap_and_the_stabilizers_own_craft():
    materials = rows("CraftingMaterials.csv")
    assert "never past the tier learned" in materials["Material_Potency_Crystal"]["Functions"]
    stabilizer = materials["Material_Chaos_Stabilizer"]["Functions"]
    assert "the craft it is used with" in stabilizer and "next craft" not in stabilizer, stabilizer
