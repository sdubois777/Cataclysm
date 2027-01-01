"""Bone and grave linen brought into the game's form: what its look says of skin, of rubbed bone and of neglect."""

from __future__ import annotations

import pathlib
import sys

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tools" / "models")]

import gear_look_bone as bone  # noqa: E402
import gear_wear  # noqa: E402


def test_what_is_covered_is_drawn_and_has_a_colour_of_its_own():
    for slot, places in bone.COVERED.items():
        assert not set(places) & set(bone.HIDES[slot]), slot
        colour, rough = bone.COVERS[slot]
        assert max(colour) < 0.05 and rough >= 0.62, slot                      # dark leather, and never shiny


def test_rubbed_bone_is_pale_bone_and_never_steel():
    hard = {slot for slot, material in bone.BARE if material == "Solid"}
    assert hard == set(bone.HARD)
    for colour in bone.BARE.values():
        red, green, blue, rougher = colour
        assert red > green > blue and rougher == 0.0                           # warm, and no smoother than bone
        assert tuple(colour) != tuple(gear_wear.BARES[False])


def test_neglect_names_pictures_the_look_has_and_makes_none_of_them_brighter():
    for (slot, material), told in bone.NEGLECT.items():
        assert slot in bone.HIDES and set(told) == {"Beaten" if material == "Solid" else "Faded"}
        assert max(next(iter(told.values()))) <= 1.0


def test_the_diadem_is_raised_off_the_ears_and_more_behind_them():
    was = np.array([(0.0, -9.0, 168.0), (7.5, 1.0, 168.0), (0.0, 10.0, 168.0)])
    now = bone.lifted(was)
    assert np.allclose(now[:, :2], was[:, :2])
    brow, ear, back = now[:, 2] - was[:, 2]
    assert 0 < brow < ear < back < 4.0
