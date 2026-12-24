"""A stiff part must stay where it stands in the skin, and the skin of a limb that only passes near it must not follow it."""

from __future__ import annotations

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import stuck_parts  # noqa: E402
from moving import turned  # noqa: E402

NAMES, ROUND, LONG = ("hips", "chest", "leg"), 24, 41


def tube(middle, radius, high, step, first):
    """A tube along y whose faces look outward."""
    a = np.arange(ROUND) / ROUND * 2 * np.pi
    corners = np.array([(middle[0] + radius * np.cos(k), y, middle[1] + radius * np.sin(k)) for y in np.linspace(*high, step) for k in a])
    faces = [(first + i * ROUND + k, first + (i + 1) * ROUND + k, first + (i + 1) * ROUND + (k + 1) % ROUND, first + i * ROUND + (k + 1) % ROUND) for i in range(step - 1) for k in range(ROUND)]
    return corners, faces


def body():
    """A trunk that bends in its middle, a leg close beside it that is not joined to it there, and a spine of eight sides that stands on the bend."""
    trunk, faces = tube((0, 0), 10, (-40, 40), LONG, 0)
    share = np.zeros((len(trunk), 3))
    share[:, 1] = np.clip(0.5 - trunk[:, 1] / 30, 0, 1)
    share[:, 0] = 1 - share[:, 1]
    rings = [(z, 2.0 * (1 - k / 6)) for k, z in enumerate((7, 9, 11, 14, 18, 22))]
    a = np.arange(8) / 8 * 2 * np.pi
    spine = np.array([(r * np.cos(k), 3 + r * np.sin(k), z) for z, r in rings for k in a])
    first = len(trunk)
    faces = faces + [(first + i * 8 + k, first + i * 8 + (k + 1) % 8, first + (i + 1) * 8 + (k + 1) % 8, first + (i + 1) * 8 + k) for i in range(5) for k in range(8)]
    own = np.zeros((len(spine), 3))
    own[:, 1] = 1
    return np.vstack((trunk, spine)), faces, np.vstack((share, own))


JOINTS = {"hips": np.zeros(3), "chest": np.zeros(3), "leg": np.zeros(3)}
POSES = [("bent", {"hips": (np.eye(3), np.zeros(3)), "chest": (turned(25, 0, 10), np.zeros(3)), "leg": (np.eye(3), np.zeros(3))})]


def test_a_spine_on_one_bone_slides_and_a_held_one_does_not():
    corners, faces, share = body()
    before = stuck_parts.slides(corners, faces, share, NAMES, JOINTS, POSES)
    assert len(before) == 1
    assert before[0][3] > stuck_parts.SLIDES
    after = stuck_parts.slides(corners, faces, stuck_parts.held(corners, faces, share, (), (0, 1)), NAMES, JOINTS, POSES)
    assert after[0][3] < 0.3
    assert after[0][5] < stuck_parts.BENDS


def test_a_claw_keeps_its_bone_and_the_skin_goes_with_it():
    corners, faces, share = body()
    out = stuck_parts.held(corners, faces, share, (1,), (0, 1))
    skin, (spine,) = stuck_parts.parts(corners, faces)
    assert np.allclose(out[spine.corners], (0, 1, 0))
    assert np.allclose(out[spine.feet[0][3]], (0, 1, 0))
    far = np.linalg.norm(corners[:skin] - spine.feet[0][1], axis=1) > stuck_parts.GONE * spine.feet[0][2]
    assert np.array_equal(out[:skin][far], share[:skin][far])


@pytest.mark.parametrize("stays", [(), (1,)])
def test_every_corner_still_hangs_wholly_on_at_most_four_bones(stays):
    corners, faces, share = body()
    out = stuck_parts.held(corners, faces, share, stays, (0, 1))
    assert np.allclose(out.sum(1), 1)
    assert (out > 0).sum(1).max() <= 4


def test_skin_that_is_near_but_not_joined_does_not_follow():
    corners, faces, share = body()
    leg, more = tube((6.8, 12), 3.0, (-8, 14), 12, 0)
    many = len(leg)  # the leg comes first: what comes before the largest piece is skin too
    joined = np.vstack((leg, corners))
    shares = np.vstack((np.tile((0.0, 0, 1), (many, 1)), share))
    faces = more + [tuple(k + many for k in f) for f in faces]
    skin, (spine,) = stuck_parts.parts(joined, faces)
    assert skin == many + ROUND * LONG
    _, place, wide, near = spine.feet[0]
    assert np.linalg.norm(leg - place, axis=1).min() < stuck_parts.GONE * wide  # near enough that it would follow if nearness alone counted
    assert near.min() >= many
    out = stuck_parts.held(joined, faces, shares, (), (0, 1))
    assert np.array_equal(out[:many], shares[:many])
    assert not np.array_equal(out[many:skin], shares[many:skin])


def test_a_horn_of_many_corners_is_still_a_hard_part():
    corners, faces, share = body()
    trunk = ROUND * LONG
    rings = np.linspace(7, 22, 40)
    a = np.arange(8) / 8 * 2 * np.pi
    horn = np.array([((2.4 - z / 11) * np.cos(k), 3 + (2.4 - z / 11) * np.sin(k), z) for z in rings for k in a])
    assert len(horn) >= stuck_parts.LARGE
    faces = [f for f in faces if max(f) < trunk] + [(trunk + i * 8 + k, trunk + i * 8 + (k + 1) % 8, trunk + (i + 1) * 8 + (k + 1) % 8, trunk + (i + 1) * 8 + k) for i in range(39) for k in range(8)]
    corners, share = np.vstack((corners[:trunk], horn)), np.vstack((share[:trunk], np.tile((0.0, 1, 0), (len(horn), 1))))
    out = stuck_parts.held(corners, faces, share, (), (0, 1))
    assert not np.allclose(out[trunk:], (0, 1, 0))
    assert stuck_parts.slides(corners, faces, out, NAMES, JOINTS, POSES)[0][3] < 0.3


def arch():
    """A trunk, and over it a horn that is thick where it grows and whose thin end curves back into the skin, on a bone the skin at its root follows by half."""
    trunk, faces = tube((0, 0), 10, (-40, 40), LONG, 0)
    share = np.zeros((len(trunk), 3))
    share[:, 1] = np.clip(0.5 - trunk[:, 1] / 30, 0, 1)
    share[:, 0] = 1 - share[:, 1]
    a, rings = np.arange(8) / 8 * 2 * np.pi, []
    for k in np.linspace(0, np.pi, 24):
        middle, thick = np.array((0, 8 - 8 * np.cos(k), 9 + 9 * np.sin(k))), 1.8 - k * 0.4
        out = np.array((0, -np.cos(k), np.sin(k)))
        rings.append([middle + thick * (np.cos(q) * np.array((1.0, 0, 0)) + np.sin(q) * out) for q in a])
    first, horn = len(trunk), np.array(rings).reshape(-1, 3)
    faces = faces + [(first + i * 8 + k, first + i * 8 + (k + 1) % 8, first + (i + 1) * 8 + (k + 1) % 8, first + (i + 1) * 8 + k) for i in range(23) for k in range(8)]
    return np.vstack((trunk, horn)), faces, np.vstack((share, np.tile((0.0, 1, 0), (len(horn), 1))))


def test_a_horn_grows_from_its_thick_end_only_when_roots_are_asked_for():
    corners, faces, share = arch()
    _, (both,) = stuck_parts.parts(corners, faces)
    assert len(both.feet) == 2
    _, (one,) = stuck_parts.parts(corners, faces, share=share)
    assert len(one.feet) == 1
    assert abs(one.feet[0][1][1]) < 1.5  # the thick end stands at y 0, the thin one at y 16
    out = stuck_parts.held(corners, faces, share, (), (), roots=True)
    skin = ROUND * LONG
    thin = np.linalg.norm(corners[:skin] - (0, 16, 10), axis=1) < 3
    assert thin.any()
    assert np.array_equal(out[:skin][thin], share[:skin][thin])
    assert np.allclose(out.sum(1), 1)
    before = stuck_parts.slides(corners, faces, share, NAMES, JOINTS, POSES, roots=True)[0][3]
    after = stuck_parts.slides(corners, faces, out, NAMES, JOINTS, POSES, roots=True)[0][3]
    assert before > stuck_parts.SLIDES > after
