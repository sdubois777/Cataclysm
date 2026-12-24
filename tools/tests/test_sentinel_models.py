"""The Corrupted Sentinel's numbers: its joints hold together in both postures, its paws stand, and its ironwork is made of whole pieces."""

from __future__ import annotations

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import sentinel_iron as iron  # noqa: E402
import sentinel_rig as rig  # noqa: E402
from field import sides_for  # noqa: E402
from sentinel_shapes import BONES, JOINTS, parent  # noqa: E402


@pytest.mark.parametrize("posture", rig.STANDS)
def test_every_bone_keeps_its_length_and_every_paw_stands(posture):
    pose = rig.STANDS[posture]
    bones = rig.solve(pose)
    for name in BONES[1:]:
        turn, place = bones[name]
        assert np.allclose(turn @ turn.T, np.eye(3), atol=1e-6) and np.linalg.det(turn) > 0, name
        if name != "pelvis":
            above = parent(name)
            assert np.linalg.norm(place - bones[above][1]) == pytest.approx(np.linalg.norm(JOINTS[name] - JOINTS[above]), abs=0.3), name
    for s in "lr":
        for paw, goal in (("claws", "hand"), ("toes", "foot")):
            assert np.linalg.norm(bones[f"{paw}_{s}"][1] - JOINTS[f"{paw}_{s}"] - getattr(pose, f"{goal}_{s}")) < 1.0


def test_the_barrel_looks_ahead_for_the_bolt_and_up_for_the_mortar():
    place, way = rig.muzzle(rig.solve(rig.STANDS["bolt"]))
    assert way[1] < -0.95 and 150 < place[2] < 175
    place, way = rig.muzzle(rig.solve(rig.STANDS["mortar"]))
    assert way[2] > 0.90 and 330 < place[2] < 355


@pytest.mark.parametrize("posture", rig.STANDS)
def test_the_torn_end_of_the_chain_hangs_down_in_every_posture(posture):
    turn, _ = rig.solve(rig.STANDS[posture])["chain_1"]
    assert (turn @ rig.hangs())[2] < -0.95


def test_the_ironwork_is_whole_and_lies_on_its_picture():
    corners, faces, places, ways, inner, share = iron.made()
    assert sum(len(f) - 2 for f in faces) < 7500
    assert len(places) == len(faces) and all(len(p) == len(f) for p, f in zip(places, faces, strict=True))
    spots = np.array([p for f in places for p in f])
    assert spots.min() >= 0 and spots.max() <= 1
    assert np.allclose(np.linalg.norm(ways, axis=1), 1, atol=1e-6) and np.allclose(share.sum(1), 1)
    assert {BONES[k] for k in np.flatnonzero(share.any(0))} == {"gun", "chain_1", "chain_2"}
    # EVERY FACE larger than two square centimetres looks the way its corners do: one that is turned inside out is invisible in the game.
    for f in faces:
        a, b, c = corners[list(f[:3])]
        flat = np.cross(b - a, c - a)
        if np.linalg.norm(flat) > 4:
            assert flat @ ways[list(f)].sum(0) > 0


def off_the_circle(points):
    """How far the middle of the longest edge lies inside the true circle on which the points of a ring lie, in centimetres."""
    middle = points.mean(0)
    edges = np.linalg.norm((points + np.roll(points, -1, 0)) / 2 - middle, axis=1)
    return np.linalg.norm(points - middle, axis=1).max() - edges.min()


@pytest.mark.parametrize(("radius", "sides"), [(2, 7), (4, 10), (6, 13), (10, 16), (20, 23), (30, 28), (55, 37), (100, 50)])
def test_no_edge_of_a_round_thing_leaves_the_true_circle_by_more_than_two_millimetres(radius, sides):
    assert sides_for(radius) == sides
    turns = 2 * np.pi * np.arange(sides) / sides
    ring = radius * np.stack((np.cos(turns), np.sin(turns), 0 * turns), 1)
    assert off_the_circle(ring) <= 0.2 + 1e-6


def test_rivets_and_links_are_round_enough():
    one = iron.Iron()
    iron.rivet(one, np.zeros(3), (0, 0, 1), 2.6, 1.35)
    assert off_the_circle(one.corners[0][:8]) <= 0.21
    one = iron.Iron()
    iron.link(one, np.zeros(3), (0, 1, 0), (0, 0, 1))
    sections = one.corners[0].reshape(-1, 7, 3)
    assert max(off_the_circle(k) for k in sections) <= 0.2
    # The bends at both ends, at the rod's outer side.
    outer = np.array([k[np.argmax(np.linalg.norm(k - (0, np.sign(k[:, 1].mean()) * iron.LINK, 0), axis=1))] for k in sections])
    for end in (1, -1):
        bend = outer[outer[:, 1] * end > iron.LINK - 0.5] - (0, end * iron.LINK, 0)
        bend = bend[np.argsort(np.arctan2(bend[:, 0], bend[:, 1] * end))]
        reach = np.linalg.norm(bend, axis=1)
        assert (np.minimum(reach[1:], reach[:-1]) - np.linalg.norm((bend[1:] + bend[:-1]) / 2, axis=1)).max() <= 0.25


def test_the_barrel_has_a_column_wherever_a_circle_needs_one():
    corners = iron.made()[0]
    ring = corners[np.isclose(corners[:, 1], iron.GUN + 60, atol=1e-6)]
    far = np.hypot(ring[:, 0], ring[:, 2] - iron.ROOT[2])
    turns = np.sort(np.degrees(np.arctan2(ring[far > 15, 0], ring[far > 15, 2] - iron.ROOT[2])))
    assert np.diff(np.concatenate((turns, [turns[0] + 360]))).max() <= 360 / sides_for(far.max()) + 0.5
