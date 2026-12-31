"""The neck of a face's colour picture is drawn to the body's colour of the same tone (`tools/player_face_neck.py`)."""
import pathlib
import sys

import numpy as np
import pytest
from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import player_face_neck as neck  # noqa: E402

BODY = (171.0, 116.0, 95.0)


def a_face(mode: str = "RGB"):
    """A picture 200 square: cheeks of the body's colour above, a yellower neck below, and pores over both."""
    pores = np.random.default_rng(7).integers(-6, 7, (200, 200, 1))
    picture = np.empty((200, 200, 3))
    picture[:140] = (168, 114, 93)
    picture[140:] = (171, 126, 95)
    made = Image.fromarray(np.clip(picture + pores, 0, 255).astype("uint8"))
    if mode == "RGBA":
        made.putalpha(Image.fromarray(np.tile(np.arange(200, dtype="uint8"), (200, 1))))
    return made


def test_the_neck_takes_the_bodys_colour_and_the_face_above_the_chin_stays():
    before = a_face()
    after = np.asarray(neck.drawn(before, BODY), float)
    chin = int(neck.NECK_FROM * 200)
    assert np.array_equal(after[:chin], np.asarray(before, float)[:chin])
    assert after[170:].reshape(-1, 3).mean(0) == pytest.approx(BODY, abs=1.5)
    assert np.asarray(before, float)[170:].reshape(-1, 3).mean(0)[1] > BODY[1] + 8


def test_the_pores_of_the_neck_stay():
    before, after = a_face(), neck.drawn(a_face(), BODY)
    assert np.asarray(after, float)[175:195, 20:180, 0].std() == pytest.approx(np.asarray(before, float)[175:195, 20:180, 0].std(), rel=0.15)


def test_the_change_comes_in_over_a_hands_width_and_not_at_a_line():
    much = neck.how_much(1000)
    assert much[int(neck.NECK_FROM * 1000)] == 0.0 and much[int((neck.NECK_FROM + neck.NECK_SOFT) * 1000) + 1] == 1.0
    assert 0.4 < much[int((neck.NECK_FROM + neck.NECK_SOFT / 2) * 1000)] < 0.6
    assert np.all(np.diff(much) >= 0.0) and np.diff(much).max() < 0.02


def test_a_pictures_fourth_channel_is_kept():
    before = a_face("RGBA")
    after = neck.drawn(before, BODY)
    assert after.mode == "RGBA" and np.array_equal(np.asarray(after)[..., 3], np.asarray(before)[..., 3])


def test_the_bodys_colour_is_the_tones_three_numbers_as_a_picture_holds_them():
    first = {"head": {"rbias": 121.99, "gbias": 59.08, "bbias": 45.22, "rgain": 32.0}}
    third = {"head": {"rbias": 103.48, "gbias": 44.64, "bbias": 28.99}}
    assert [round(one) for one in neck.bodys_colour(third, first)] == [171, 116, 95]
    # A TONE HOLDS ONLY WHAT DIFFERS FROM THE FIRST: a number it lacks is the first's.
    assert neck.bodys_colour({"head": {"rbias": 103.48}}, first)[1:] == neck.bodys_colour(first, first)[1:]
    assert neck.as_srgb(0.0) == 0.0 and neck.as_srgb(1.0) == pytest.approx(255.0) and neck.as_srgb(2.0) == pytest.approx(255.0)
