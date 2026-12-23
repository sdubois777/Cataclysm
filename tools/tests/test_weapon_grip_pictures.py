"""The picture tool for issue #1131 asks for placements the editor can make. Its pictures need the editor and are not tested."""
from __future__ import annotations

import csv
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import weapon_grip_pictures as pictures  # noqa: E402


def test_the_weapons_it_photographs_draw_the_meshes_of_the_table():
    with (ROOT / "game" / "Data" / "WeaponMeshes.csv").open(encoding="utf-8", newline="") as file:
        meshes = {row["Name"]: row["Mesh"] for row in csv.DictReader(file)}
    for base in pictures.MESHES:
        assert meshes[base] == pictures.path_of(base), f"{base} is not drawn with {pictures.path_of(base)}"


def test_every_first_placement_says_how_the_weapon_lies():
    trials = pictures.first_trials()
    assert {trial["base"] for trial in trials} == set(pictures.MESHES)
    for trial in trials:
        assert trial["hand"] in "RL" and trial["scale"] > 0 and len(trial["point"]) == 3
        assert ("turn" in trial) != ("lay" in trial), trial
        for axis, direction in trial.get("lay", {}).items():
            assert axis in ("+X", "-X", "+Y", "-Y", "+Z", "-Z") and direction in pictures.DIRECTIONS
        assert len(trial.get("lay", {1: 1, 2: 2})) == 2, "a lay is two axes: one leaves the turn about it open"


def test_a_folder_inside_the_repository_is_refused():
    assert pictures.main([str(ROOT), str(ROOT / "game" / "Saved" / "grips")]) == 2
    assert not (ROOT / "game" / "Saved" / "grips").exists()
