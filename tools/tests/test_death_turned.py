"""Death's horse of bones and its carrion crow: turned in their materials by the numbers their makers wrote (`tools/models/death_*_turns.json`)."""
from __future__ import annotations

import json
import pathlib
import re
from unittest import mock

import pytest
from test_death_signs import MATERIALS, tables
from test_own_movements_death import fifth_file

ROOT = pathlib.Path(__file__).resolve().parents[2]
TURNS = {name: json.loads((ROOT / "tools/models" / f"death_{name}_turns.json").read_text(encoding="utf-8")) for name in ("horse", "crow")}
CODE = ROOT / "game/Source/Cataclysm/AbilitySystem"


@pytest.fixture(scope="module")
def signs():
    return tables("generate_death_signs", generate_effect_materials=MATERIALS, generate_ground_looks=mock.MagicMock())


def numbers(text: str, name: str) -> list[float]:
    """What a table of the shader holds, and as many as it says."""
    many, held = re.search(rf"static const float {name}\[(\d+)\] = \{{(.*?)\}};", text).groups()
    found = [float(one) for one in held.split(",")]
    assert len(found) == int(many)
    return found


def test_the_shaders_hold_the_makers_angles_in_the_order_they_read_them(signs):
    horse, held = TURNS["horse"], numbers(signs.STEEDS, "Turns")
    assert [one["group"] for one in signs.STEED_GROUPS] == [36 * (k + 1) for k in range(6)], "the shader counts the groups by their number"
    for one in horse["groups"].values():
        for joint, key in enumerate("ABC"):
            at = (one["group"] // 36 - 1) * 48 + joint * 16
            assert held[at:at + 16] == pytest.approx(one[key])
    assert numbers(signs.STEEDS, "Highs") == pytest.approx(horse["trunk"]["height"]) and numbers(signs.STEEDS, "Pitches") == pytest.approx(horse["trunk"]["pitch"])
    beats = numbers(signs.CROWS, "Beats")
    for k, key in enumerate(("shoulder_up", "wrist_up", "shoulder_back", "wrist_back")):
        assert beats[k::4] == TURNS["crow"]["beat"][key]


def test_the_rider_sits_on_the_horses_back_and_goes_with_its_stride():
    """THE HORSE'S SIZE is chosen so that one stride at the row's speed lasts as long as the ride does."""
    header = (CODE / "CataclysmDeathFar.h").read_text(encoding="utf-8")
    large = float(re.search(r"SteedPercent = ([\d.]+)f;", header)[1]) / 100
    fast, over = map(float, re.search(r"SteedCmPerSecond = ([\d.]+)f / ([\d.]+)f;", header).groups())
    rides = fifth_file.CLIPS["PM_Own_Spear_Ride"]
    assert TURNS["horse"]["stride_length_cm"] * large / (fast / over) == pytest.approx(rides["seconds"], abs=0.005)
    back = TURNS["horse"]["seat"]["z"] * large
    # A STANDING MAN'S HIPS ARE ABOUT 95 cm high, and a seated one's bones are a hand under them.
    assert all(0 < 95 + key["pelvis"][2] - back < 14 for key in rides["keys"])
    # HIS LEGS HANG BESIDE THE RIBS, which are 27 cm wide to each side there.
    assert all(abs(key[foot][0]) > 30 for key in rides["keys"] for foot in ("foot_l", "foot_r"))


@pytest.mark.parametrize(("name", "rows", "taken"), [("Steed", 4, True), ("Crow", 4, True), ("Steed", 2, False), ("Reach", 2, True), ("Reach", 4, False)])
def test_a_turned_model_is_taken_with_its_four_rows_and_every_other_with_two(signs, monkeypatch, name, rows, taken):
    class Stopped(Exception):
        pass

    monkeypatch.setattr(signs, "found", lambda path: path)
    monkeypatch.setattr(signs, "replace", lambda path: None)
    monkeypatch.setattr(signs.fx, "stop", mock.Mock(side_effect=Stopped))
    monkeypatch.setattr(signs.fx, "save", lambda asset: None)
    signs.unreal.get_editor_subsystem.return_value.get_num_uv_channels.return_value = rows
    signs.unreal.EditorAssetLibrary.duplicate_asset.return_value.static_materials = [None]
    if taken:
        signs.dress(name, "SM_Death_any", None)
    else:
        with pytest.raises(Stopped):
            signs.dress(name, "SM_Death_any", None)


def test_the_horse_falls_as_long_as_the_game_waits(signs):
    waits = re.search(r"SteedFallsSeconds = ([\d.]+)f;", (CODE / "CataclysmDeathFar.cpp").read_text(encoding="utf-8"))[1]
    assert f"ClosingSeconds = {waits};" in signs.STEEDS


def test_a_second_and_a_third_row_are_turned_back_once_each(signs):
    """The importer makes 1 minus the second number of each row."""
    assert signs.STEEDS.count("Piece.y = 1 - Piece.y") == 1 and "Piece.y = 1 - Piece.y" not in signs.CROWS and signs.WEARS["Crow"] != signs.PICTURES, "`material` turns the crow's"
    for text in ("1 - Second.y", "1 - Third.y"):
        assert text in signs.STEEDS and text in signs.CROWS
