"""The stage every look of gear is judged on (`tools/models/gear_stage.py`): its numbers are the ones that were last
photographed, what was photographed reads the film's three fixed points, and no other script holds a sun or a floor.

The photographs need Blender and the linen's work folder; `gear_stage.py check` takes them and keeps what the readers said
in `gear_stage.json` beside this file. So a stage whose numbers were changed and not photographed again fails here.
"""

from __future__ import annotations

import json
import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))

import gear_stage  # noqa: E402

HERE = pathlib.Path(__file__).resolve().parent
KEPT = json.loads((HERE / "gear_stage.json").read_text())
FILM = pathlib.Path("C:/pc1_shots/bodies/player_in_play/man_1b/Greatsword/after/in_play_near")
MODELS = HERE.parent / "models"


def test_the_stage_that_was_photographed_is_the_stage_as_it_stands():
    now = {"sun": list(gear_stage.SUN), "sky": list(gear_stage.SKY), "floor": list(gear_stage.FLOOR), "exposure": gear_stage.EXPOSURE,
           "view": gear_stage.VIEW, "look": gear_stage.LOOK}
    assert KEPT["stage"] == now, "the stage's numbers changed: run `gear_stage.py check` again"
    assert KEPT["fixed"] == {name: list(value) for name, value in gear_stage.FIXED.items()}, "the fixed points changed: run `gear_stage.py check` again"


@pytest.mark.parametrize("name", ["sun", "shade", "floor"])
def test_the_stage_reads_the_films_fixed_point(name):
    for which in ("read", "read of the shirt's own points"):
        off = np.abs(np.array(KEPT[which][name]) - gear_stage.FIXED[name])
        assert off.max() <= gear_stage.NEAR, f"{name}, {which}: {KEPT[which][name]} against the film's {gear_stage.FIXED[name]}"


def test_the_film_still_says_the_fixed_points():
    if not (FILM / "0288.png").exists():
        pytest.skip(f"the film's frames are not at {FILM}: the fixed points were not read anew")
    said = gear_stage.film(FILM)
    for name, value in gear_stage.FIXED.items():
        assert np.abs(np.array(said[name]) - value).max() <= 1.0, f"{name}: the film says {said[name]}"


def picture(*parts):
    """A box of points: each part is (how many, the colour of 255)."""
    return np.vstack([np.tile(np.array(colour, dtype=float), (count, 1)) for count, colour in parts])


def test_linen_in_the_sun_is_read_without_the_light_stone_beside_it():
    # the film's box holds a stone of (107, 103, 93) beside the man, and skin in the sun is bright too, but coloured
    box = picture((300, (107, 103, 93)), (200, (180, 120, 90)), (100, (160, 152, 136)), (100, (200, 190, 170)), (100, (215, 206, 189)))
    assert gear_stage.shirt_in_sun(box).tolist() == [200.0, 190.0, 170.0]


def test_linen_in_shade_is_read_without_its_rim_in_the_sun_and_without_dark_folds():
    box = picture((200, (60, 62, 58)), (350, (100, 106, 99)), (100, (112, 118, 111)), (150, (205, 196, 177)), (300, (70, 62, 50)))
    assert gear_stage.shirt_in_shade(box).tolist() == [100.0, 106.0, 99.0]
    more = picture((300, (100, 106, 99)), (300, (112, 118, 111)), (150, (205, 196, 177)))
    assert gear_stage.shirt_in_shade(more).tolist() == [112.0, 118.0, 111.0]


def test_the_floor_in_the_sun_is_its_stones_without_their_joints():
    box = picture((400, (30, 26, 20)), (600, (70, 62, 50)))
    assert gear_stage.floor_in_sun(box).tolist() == [70.0, 62.0, 50.0]


def test_the_old_stage_is_kept_whole_for_laying_old_beside_new():
    assert gear_stage.OLD["floor"][0] == 0.13 and gear_stage.OLD["exposure"] == -1.25 and gear_stage.OLD["view"] == "AgX"
    assert max(gear_stage.FLOOR) < 0.06 < gear_stage.OLD["floor"][0], "the game's floor is far darker than the old stage's"
    assert gear_stage.SKY[2] > gear_stage.SKY[0], "the film's shade is cooler than its sun: the sky has more blue than red"


@pytest.mark.parametrize("script", ["player_cuirass_sheet.py", "player_set_sheet.py", "player_clothes_look.py"])
def test_a_look_of_gear_takes_its_light_from_the_stage(script):
    text = (MODELS / script).read_text()
    assert "gear_stage" in text
    for word in ("SUN, SKY, FLOOR", "kit.background(dungeon_light", "cuirass_sheet.SUN", "view_settings.exposure ="):
        assert word not in text, f"{script} holds a light of its own: {word}"
