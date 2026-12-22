"""`tools/apply_grave_shroud_rear_hits_2026_12_21.py`: Grave Shroud's five seconds of hits from behind. Issue #2885.

Only tests that need no copy of the workbook, by the owner's choice of 2026-12-11 recorded in `docs/DECISIONS.md` (the
workbook-script tests).

WHAT IS HELD. The repository's workbook and `game/Data/WeaponSkills.csv` carry both texts, the sentence and the parameter
the game reads. The aura's own figures are the ones it had. And only an aura may state `RearHitsSeconds`, in the generator
and in the simulation's copy of the lists.
"""

from __future__ import annotations

import csv
import pathlib
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
CSV = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "sim"))

import apply_grave_shroud_rear_hits_2026_12_21 as script  # noqa: E402
import generate_datatables as gen  # noqa: E402
from cataclysm_sim import enemy_abilities  # noqa: E402

KEY = "RearHitsSeconds"


def test_the_repository_workbook_holds_both_texts():
    lines = script.apply(check_only=True)
    assert lines[-1] == "0 of 2 cells to change; nothing written", lines


def test_the_csv_row_holds_both_texts():
    with CSV.open(encoding="utf-8", newline="") as handle:
        row = next(row for row in csv.DictReader(handle) if row["Name"] == "Death_Dagger_Support")
    assert row["SkillName"] == "Grave Shroud"
    assert script.NEW_SENTENCE in row.values(), row
    assert script.NEW_PARAMS in row.values(), row


def test_the_window_is_five_of_the_auras_six_seconds():
    params = gen.parse_shape_params(script.NEW_PARAMS, "Aura", "Grave Shroud")
    assert (params[KEY], params["Duration"]) == ("5", "6")
    assert gen.parse_shape_params(script.OLD_PARAMS, "Aura", "before") == {
        key: value for key, value in params.items() if key != KEY}


@pytest.mark.parametrize("shape", sorted(gen.SHAPE_PARAMS))
def test_only_an_aura_may_state_it(shape):
    assert (KEY in gen.SHAPE_PARAMS[shape]) == (shape == "Aura")
    assert (KEY in enemy_abilities.SHAPE_PARAMS[shape]) == (shape == "Aura")
