"""`tools/reapply_death_finish_soul_collector_workbook.py`, the Death finish slice A's rows and tag, and the data they
rest on: Soul Fuel's skip of Cold Blood and Requiem (issue #2937), Spirit Volley's row (issue #2908) and the Effigy's
`SiphonsAround` key.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

THE WORKBOOK IN `docs/` HOLDS THE ROWS, the first test says. The rest work on copies: a second run writes nothing, a
copy with this slice's rows taken out is put back exactly, and a row or a tag somebody changed is refused with nothing
written.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402
import reapply_death_finish_soul_collector_workbook as script  # noqa: E402

WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
DATA = REPO_ROOT / "game" / "Data"
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"


def _rows(name: str) -> list[dict]:
    with (DATA / f"{name}.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


# ---------------------------------------------------------------------------
# The script
# ---------------------------------------------------------------------------

def test_the_committed_workbook_holds_this_slices_rows_and_tag():
    book = openpyxl.load_workbook(WORKBOOK)
    plan = script.base.plan_effects(book[script.base.EFFECTS_SHEET], script.NODES)
    assert plan.changed == 0, "\n".join(plan.report)
    assert script.plan_tag(book) == []


def test_it_writes_soul_collector_rows_only():
    assert all(node.key.startswith("SoulCollector_") for node in script.NODES)


# ---------------------------------------------------------------------------
# What the rows rest on
# ---------------------------------------------------------------------------

def test_the_tag_the_rows_name_is_declared_for_unreal():
    ini = (REPO_ROOT / "game" / "Config" / "Tags" / "CataclysmTags.ini").read_text(encoding="utf-8")
    assert f'Tag="{script.SPENT_FERVOUR_TAG[0]}"' in ini
    named = {row["RequiredTags"] for row in _rows("PassiveEffects") if row["Node"].startswith("SoulCollector_basic_d_a")}
    assert script.SPENT_FERVOUR_TAG[0] in named


def test_the_tag_the_code_puts_on_a_use_is_the_one_the_rows_name():
    code = _code_of((SOURCE / "CataclysmSkillTemplate.cpp").read_text(encoding="utf-8"),
                    "FGameplayTag UCataclysmSkillTemplate::SpentFervourTag()")
    assert f'FCataclysmNamedTag Named(TEXT("{script.SPENT_FERVOUR_TAG[0]}"));' in code, code


def _code_of(text: str, signature: str) -> str:
    """The body of the function whose definition starts with `signature`, with every comment line taken out."""
    start = text.index(signature)
    body = text[start:text.index("\n}", start)]
    return "\n".join(line for line in body.splitlines() if not line.strip().startswith("//"))


def test_soul_fuel_skips_the_two_keys_cold_blood_and_requiem_carry():
    """ISSUE #2937, RULING 2: Soul Fuel skips a skill whose own row holds or spends Fervour. Read from the generated
    rows: Cold Blood states `HoldsFervour=1` and Requiem `SpendsAllFervour=1`, and they are the only rows stating
    either; and the rule's code tests those two keys (comments taken out, so a comment naming them does not pass)."""
    rows = {row["SkillName"]: gen.parse_shape_params(row["ShapeParams"], row["Shape"], row["Name"])
            for row in _rows("WeaponSkills") if row["Shape"]}
    holding = {name for name, params in rows.items() if float(params.get("HoldsFervour", 0)) != 0}
    spending = {name for name, params in rows.items() if float(params.get("SpendsAllFervour", 0)) != 0}
    assert holding == {"Cold Blood"} and spending == {"Requiem"}
    code = _code_of((SOURCE / "CataclysmSkillTemplate.cpp").read_text(encoding="utf-8"),
                    "bool UCataclysmSkillTemplate::SoulFuelReaches() const")
    assert re.search(r"Params\.bHoldsFervour\s*\|\|\s*Params\.bSpendsAllFervour", code), code
    assert "ECataclysmAbilitySlot::Movement" in code and "ECataclysmAbilitySlot::Ultimate" in code


def test_spirit_volley_is_option_two_of_the_vow_at_fifty_at_thirty_percent():
    rows = [row for row in _rows("PassiveEffects") if row["Stat"] == "spirit_volley_weapon_percent"]
    assert [(row["Node"], row["Option"], float(row["ValuePerPoint"])) for row in rows] == [
        ("SoulCollector_capstone_50", "2", 30.0)]


def test_the_effigy_is_written_whole_with_its_siphon_and_its_reserve():
    effigy = next(row for row in _rows("WeaponSkills") if row["Name"] == "Death_Crossbow_Special")
    params = gen.parse_shape_params(effigy["ShapeParams"], effigy["Shape"], effigy["Name"])
    assert effigy["Shape"] == "Deployable"
    assert params["SiphonsAround"] == "1" and params["Taunts"] == "1" and params["FervourReserve"] == "5"
    assert params["Minions"] == "Effigy:1" and "MaxActive" not in params
    kinds = {row["Name"]: row for row in _rows("MinionTypes")}
    assert "Type.Gadget" in kinds["Effigy"]["Tags"] and float(kinds["Effigy"]["BaseDamage"]) == 0.0


def test_siphons_around_is_refused_on_a_row_that_places_nothing():
    """THE CONTROL is the same cell with a machine named, which passes."""
    with pytest.raises(gen.DataError, match="places nothing"):
        gen.parse_shape_params("Count=1; Duration=5; SiphonsAround=1", "Deployable", "a test row")
    gen.parse_shape_params("Count=1; Duration=5; Minions=Effigy:1; SiphonsAround=1", "Deployable", "a test row")


def test_siphons_around_is_refused_on_any_shape_but_a_deployable():
    with pytest.raises(gen.DataError, match="SiphonsAround"):
        gen.parse_shape_params("Count=1; Duration=5; Minions=Husk:1; SiphonsAround=1", "Summon", "a test row")
