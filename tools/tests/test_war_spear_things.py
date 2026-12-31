"""The wider bow of the Ballista and its lighter bolt: triangles, round things, and room for five bolts side by side."""

from __future__ import annotations

import importlib.util
import os
import pathlib
import sys

import numpy as np
import pytest

MODELS = pathlib.Path(__file__).resolve().parents[1] / "models"
sys.path.insert(0, str(MODELS))
if os.environ.get("CATACLYSM_WAR_PARTS"):
    sys.path.append(os.environ["CATACLYSM_WAR_PARTS"])
if importlib.util.find_spec("war_parts") is None:
    pytest.skip("war_parts.py, the building methods of War's machines, is not on this branch yet; CATACLYSM_WAR_PARTS can name its folder", allow_module_level=True)
import war_machines  # noqa: E402
import war_spear_things as things  # noqa: E402
from war_surfaces import STRIPS  # noqa: E402

MADE = {name: make() for name, make in things.THINGS.items()}


@pytest.mark.parametrize("name", MADE)
def test_it_keeps_to_its_triangles(name):
    assert sum(pile.triangles() for pile, _ in MADE[name].values()) <= things.MOST[name]


@pytest.mark.parametrize("name", MADE)
def test_no_round_edge_is_more_than_two_millimeters_off(name):
    for pile, _ in MADE[name].values():
        for radius, sides in pile.circles:
            assert radius * (1 - np.cos(np.pi / sides)) <= 0.2001


def test_five_bolts_lie_side_by_side_and_clear_of_the_frame():
    bolt, middle = MADE["LightBolt"]["bolt"]
    points = bolt.samples(1.2)[0] - middle
    shapes = []
    for k in range(-2, 3):
        place, degrees = things.bolt_place(k)
        shapes.append(things.turn(points, (0, 0, 1), degrees) + place)
    for one, other in zip(shapes, shapes[1:], strict=False):
        for low in range(-36, 130, 6):  # slice by slice along the machine
            a, b = (s[(s[:, 0] >= low) & (s[:, 0] < low + 6)] for s in (one, other))
            if len(a) and len(b):
                assert np.linalg.norm(a[:, None] - b[None], axis=2).min() > 0.8
    outermost = shapes[-1]
    in_frame = outermost[np.abs(outermost[:, 0] - 46) < 9]
    assert in_frame[:, 1].max() < 53 - 6.5 / 2


def test_the_lighter_bolt_is_as_long_and_thick_as_todays_and_turns_about_the_same_point():
    (new, about), (old, same) = MADE["LightBolt"]["bolt"], war_machines.ballista()["bolt"]
    assert np.allclose(about, same)
    assert np.abs(np.array(new.size()) - np.array(old.size())).max() < 1.0


def test_the_wide_ballista_with_five_bolts_keeps_to_a_machines_limit():
    whole = war_machines.ballista()["base"][0].triangles() + MADE["WideBallista"]["head"][0].triangles() + 5 * MADE["LightBolt"]["bolt"][0].triangles()
    assert whole < war_machines.MOST["Ballista"]


def surfaces_of(pile, k):
    """The strips of War's picture that the face number `k` lies in."""
    v = np.asarray(pile.places[k])[:, 1]
    return {name for name, (low, high) in STRIPS.items() if v.min() < high - 1e-6 and v.max() > low + 1e-6}


@pytest.mark.parametrize("name", MADE)
def test_every_face_wears_one_surface_and_only_a_blade_joins_steel_to_iron(name):
    for pile, _ in MADE[name].values():
        for k in range(len(pile.faces)):
            assert len(surfaces_of(pile, k)) == 1 or surfaces_of(pile, k) == {"steel", "rust"}
