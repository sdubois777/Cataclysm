"""The Corrupted Sentinel's numbers: its joints hold together in both postures, its paws stand, and its ironwork is made of whole pieces."""

from __future__ import annotations

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import sentinel_iron as iron  # noqa: E402
import sentinel_rig as rig  # noqa: E402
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
    assert sum(len(f) - 2 for f in faces) < 4800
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
