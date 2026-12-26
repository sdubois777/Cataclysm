"""The three models for War's Spear: triangles, round things, nothing in the air, and room for five bolts side by side."""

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


def pieces(pile):
    """The corners of every piece that is joined by its faces."""
    root = list(range(pile.count))

    def top(k):
        while root[k] != k:
            root[k] = root[root[k]]
            k = root[k]
        return k

    for face in pile.faces:
        for k in face[1:]:
            root[top(k)] = top(face[0])
    name = np.array([top(k) for k in range(pile.count)])
    return [np.flatnonzero(name == k) for k in np.unique(name)]


@pytest.mark.parametrize("name", MADE)
def test_it_keeps_to_its_triangles(name):
    assert sum(pile.triangles() for pile, _ in MADE[name].values()) <= things.MOST[name]


@pytest.mark.parametrize("name", MADE)
def test_no_round_edge_is_more_than_two_millimeters_off(name):
    for pile, _ in MADE[name].values():
        for radius, sides in pile.circles:
            assert radius * (1 - np.cos(np.pi / sides)) <= 0.2001


@pytest.mark.parametrize("name", [n for n in MADE if n not in ("WideBallista", "LightBolt")])
def test_nothing_floats(name):
    """Every piece reaches into the floor, or comes to within 1 cm of a piece that is held."""
    all_of_it = things.Things(1)
    for pile, _ in MADE[name].values():
        all_of_it.add(*[np.vstack(pile.corners), pile.faces, pile.places])
    at, _, owner = all_of_it.samples(0.8)
    corners, whole = np.vstack(all_of_it.corners), pieces(all_of_it)
    of = np.zeros(all_of_it.count, int)
    for k, one in enumerate(whole):
        of[one] = k
    piece_of_point = of[[face[0] for face in all_of_it.faces]][owner]
    points = [at[piece_of_point == k] for k in range(len(whole))]
    held = {k for k, one in enumerate(whole) if corners[one, 2].min() < 0.5}
    grew = True
    while grew:
        grew = False
        for k in set(range(len(whole))) - held:
            if any(np.linalg.norm(points[k][:, None] - points[h][None], axis=2).min() < 1.0 for h in held):
                held.add(k)
                grew = True
    assert not set(range(len(whole))) - held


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


@pytest.mark.parametrize("name", ["BarbedStake1", "BarbedStake2", "BarbedStake3"])
def test_each_barb_and_the_point_have_bright_edges(name):
    pile, _ = MADE[name]["stake"]
    both = sum(surfaces_of(pile, k) == {"steel", "rust"} for k in range(len(pile.faces)))
    assert both == 7 * 2 * 4  # seven blades, two lengths each, four sides


def test_the_torn_cloth_is_held_above_moves_below_and_hangs_clear_of_the_planks():
    cloth, about = MADE["PlankShield"]["cloth"]
    corners, held = np.vstack(cloth.corners), np.zeros(cloth.count)
    for face, colour in zip(cloth.faces, cloth.colours, strict=True):
        held[list(face)] = np.asarray(colour)[:, 0]
    top = corners[:, 2] > about[2] - 0.5
    assert held[top].max() < 0.02
    assert 0.3 < held.max() <= things.CLOTH_SWINGS + 1e-6
    assert all(surfaces_of(cloth, k) == {"cloth"} for k in range(len(cloth.faces)))
    points = cloth.samples(1.0)[0]
    wood = np.vstack(MADE["PlankShield"]["shield"][0].corners)
    assert points[points[:, 2] < about[2] - 5][:, 0].min() > np.median(wood[wood[:, 0] > 1][:, 0])


def test_the_shields_stay_under_the_turning_head():
    top = max(pile.size()[1][2] for pile, _ in MADE["PlankShield"].values())
    lowest = min(np.vstack(war_machines.ballista()["head"][0].corners)[:, 2].min(), MADE["WideBallista"]["head"][0].size()[0][2])
    beam = things.HIGH - 17 / 2
    assert top < beam - 2
    assert lowest > 45  # only the hub in the middle hangs lower than the beam
