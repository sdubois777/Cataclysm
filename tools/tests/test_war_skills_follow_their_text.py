"""Six skills of War do what their sentences say, on the generator's side. 2026-12-23.

Shield Bash, Ballista, Shockwave Leap, Whip Swing, Iron Fortress and Gut Wire each promised something the game did not
do. The game's own tests are `CataclysmWarFollowsItsTextTests.cpp`; here each generated row states the figure its
sentence names, that file holds the same cells, and a figure nothing would read is refused.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402

UNREAL_TESTS = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Tests" / "CataclysmWarFollowsItsTextTests.cpp")

#: (row, what its sentence says, the keys that say it, the Unreal test's cell)
ROWS = (
    ("War_Shield_Heavy", "If you have blocked an attack in the last 3 seconds, the bash also deals bonus damage equal to "
     "the largest amount you blocked in that time.", {"BlockedDamageWithin": "3"}, "BashCell"),
    ("War_Spear_Special", "pinning struck enemies in place for 1 second",
     {"ForcedMovement": "Pin", "ForcedMovementDuration": "1"}, "BallistaCell"),
    ("War_Warhammer_Movement", "stuns enemies directly beneath you for 1 second",
     {"StunRadius": "1.5", "StunSeconds": "1"}, "LeapCell"),
    ("War_Whip_Movement", "If hooked to an enemy", {"StunRadius": "1.5", "StunTargets": "1"}, "SwingCell"),
    ("War_Spear_Ultimate", "arranged around your position", {"RingRadius": "2.5"}, "FortressCell"),
    ("War_Dagger_Heavy", "directly in front of you", {"PlacesTrap": "1", "LaidAsWire": "1", "LaidAhead": "1",
                                                     "TriggerRadius": "1.25"}, "WireCell"),
)


def rows() -> dict[str, dict[str, str]]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


@pytest.mark.parametrize(("name", "sentence", "keys", "constant"), ROWS, ids=[row[0] for row in ROWS])
def test_the_row_states_what_its_sentence_says(name, sentence, keys, constant):
    row = rows()[name]
    assert sentence in row["SkillDescription"]
    stated = gen.parse_shape_params(row["ShapeParams"], row["Shape"], name)
    assert {key: stated.get(key) for key in keys} == keys
    found = re.search(rf'\b{constant}\s*=\s*TEXT\(((?:\s*"[^"]*")+)\s*\)', UNREAL_TESTS.read_text(encoding="utf-8"))
    assert found, f"{constant} was not found in {UNREAL_TESTS.name}"
    assert "".join(re.findall(r'"([^"]*)"', found.group(1))) == row["ShapeParams"]


def test_iron_fortress_pins_nobody_because_its_sentence_promises_no_pin():
    row = rows()["War_Spear_Ultimate"]
    assert "pin" not in row["SkillDescription"].lower() and "ForcedMovement" not in row["ShapeParams"]


@pytest.mark.parametrize(("cell", "shape", "says"), [
    ("Radius=1; Angle=60; BlockedDamageWithin=0", "Strike", "BlockedDamageWithin=0 must be above nought"),
    ("Mode=Leap; Range=9; Radius=5; StunRadius=1.5", "Movement", "StunRadius needs a StunSeconds"),
    ("Mode=Leap; Range=9; Radius=5; StunSeconds=1; StunRadius=0", "Movement", "StunRadius=0 must be above nought"),
    ("Mode=Leap; Range=9; Radius=5; StunSeconds=1; StunTargets=1", "Movement", "StunTargets needs a StunRadius"),
    ("Mode=Leap; Range=9; Radius=5; StunSeconds=1; StunRadius=1; StunTargets=1.5", "Movement", "whole number"),
    ("Radius=1; Angle=360; LaidAsWire=1", "Strike", "LaidAsWire needs PlacesTrap=1"),
    ("Radius=1; Angle=360; LaidAhead=1", "Strike", "LaidAhead needs PlacesTrap=1"),
    ("PlacesTrap=1; Radius=1; Angle=360; LaidAhead=0", "Strike", "LaidAhead=0 must be above nought"),
    ("PlacesTrap=1; Radius=1; Angle=360; LaidAsWire=1", "Strike", "LaidAsWire needs a TriggerRadius"),
    ("PlacesTrap=1; TriggerRadius=1; Radius=1; Angle=360; LaidAsWire=2", "Strike", "LaidAsWire=2 must be 1"),
    ("Duration=5; RingRadius=2.5", "SelfBuff", "RingRadius needs LeavesTrapsInARing"),
    ("Radius=1; Angle=60; StunRadius=1", "Strike", "has no parameter 'StunRadius'"),
])
def test_a_figure_nothing_would_read_is_refused(cell, shape, says):
    with pytest.raises(gen.DataError, match=re.escape(says)):
        gen.parse_shape_params(cell, shape, "a row")
