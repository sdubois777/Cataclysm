"""The four Hellhounds' numbers: the same bones under the same names, legs of the same length in every pose, broken bones that are whole meshes, and a size the game can take."""

from __future__ import annotations

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import hound_clips as clips  # noqa: E402
import hound_rig as rig  # noqa: E402
import hound_shapes as shapes  # noqa: E402
import openings  # noqa: E402
from hound_pack import HOUNDS  # noqa: E402
from moving import angles, as_row, circle, turned  # noqa: E402


@pytest.fixture(scope="module")
def pack():
    return {name: make() for name, make in HOUNDS.items()}


@pytest.mark.parametrize("name", HOUNDS)
def test_each_has_the_same_bones_and_fits_the_room_a_hound_gets(pack, name):
    m = pack[name]
    assert set(m.joints) == set(shapes.BONES) and len(shapes.BONES) == len(set(shapes.BONES))
    inside = m.flesh.d < 0
    for axis in range(3):  # nothing is cut off at the edge of the box it was worked out in
        assert not inside.take(0, axis).any() and not inside.take(-1, axis).any()
    around = [m.flesh.low[0] + m.flesh.step * np.flatnonzero(inside.any((1, 2)))]
    around += [shapes.bare_bone(m, one)[0][:, 0] for one in m.bones] + [piece.points[:, 0] if hasattr(piece, "points") else piece.row[:, 0] for piece in m.grown]
    assert max(np.max(k) for k in around) - min(np.min(k) for k in around) < 140


@pytest.mark.parametrize("name", HOUNDS)
def test_every_bone_keeps_its_length_and_every_paw_stands(pack, name):
    joints = pack[name].joints
    bones = rig.solve(joints, rig.WALKS)
    for bone in shapes.BONES[1:]:
        turn, place = bones[bone]
        assert np.allclose(turn @ turn.T, np.eye(3), atol=1e-6) and np.linalg.det(turn) > 0, bone
        if bone != "pelvis":
            above = shapes.parent(bone)
            assert np.linalg.norm(place - bones[above][1]) == pytest.approx(np.linalg.norm(joints[bone] - joints[above]), abs=0.3), bone
    for s in "lr":
        for paw, goal in (("claws", "hand"), ("toes", "foot")):
            assert np.linalg.norm(bones[f"{paw}_{s}"][1] - joints[f"{paw}_{s}"] - getattr(rig.WALKS, f"{goal}_{s}")) < 1.0


@pytest.mark.parametrize("name", HOUNDS)
def test_a_dogs_elbow_points_back_and_its_knee_forward(pack, name):
    j = pack[name].joints
    for s in "lr":
        assert j[f"forearm_{s}"][1] > j[f"upperarm_{s}"][1] + 15 and j[f"calf_{s}"][1] < j[f"thigh_{s}"][1] - 10
        assert j[f"foot_{s}"][1] > j[f"calf_{s}"][1] + 20  # the heel stands behind


@pytest.mark.parametrize("name", HOUNDS)
def test_the_back_hands_over_from_bone_to_bone(pack, name):
    m = pack[name]
    share = shapes.along_the_back(m, np.array([m.joints[k] * 0.5 + m.joints[above] * 0.5 for k, above in (("loin", "pelvis"), ("waist", "loin"), ("chest", "waist"), ("neck_1", "chest"))]))
    assert np.allclose(share.sum(1), 1)
    for row, bones in zip(share, ({"pelvis", "loin"}, {"loin", "waist"}, {"waist", "chest"}, {"chest", "neck_1"}), strict=True):
        assert sum(row[shapes.ALONG.index(k)] for k in bones) > 0.8
    # The hips stay with the pelvis: a wagging tail must not pull at them.
    hips = shapes.along_the_back(m, m.joints["pelvis"][None])[0]
    assert sum(hips[shapes.ALONG.index(f"tail_{k}")] for k in range(1, 5)) < 0.1


@pytest.mark.parametrize("name", HOUNDS)
def test_broken_bones_are_whole_uneven_and_lie_on_their_picture(pack, name):
    m = pack[name]
    long = []
    for one in m.bones:
        points, faces, places, lit, inside = shapes.bare_bone(m, one)
        assert np.isfinite(points).all() and len(lit) == len(points) == len(inside)
        assert {k for f in faces for k in f} <= set(range(len(points)))
        assert all(len(f) == len(p) for f, p in zip(faces, places, strict=True))
        spots = np.array([p for f in places for p in f])
        assert spots.min() >= 0 and spots.max() <= 1
        long.append(np.linalg.norm(np.diff(one.row, axis=0), axis=1).sum())
    assert np.std(long) > 0.1 * np.mean(long)  # no row of equal ones


@pytest.mark.parametrize("name", HOUNDS)
def test_the_movements_close_and_keep_the_games_times(pack, name):
    h = clips.size(name, pack[name].joints)
    for clip, (make, whole, repeats, _) in clips.CLIPS.items():
        first, last = as_row(make(h, 0.0)), as_row(make(h, whole))
        if repeats:
            assert np.allclose(first, last, atol=0.6), clip  # the first picture follows the last
        elif not clip.startswith("Death"):
            assert np.isfinite(last).all()
    assert clips.CLIPS["Bite_Left"][1] < 1.1 and clips.CLIPS["Rush_WindUp"][1] == 0.83  # the game's: a bite each 1.1 s, 0.83 s of warning


@pytest.mark.parametrize("clip,speed", (("Run", 750.0), ("Rush", 1000 / 0.7), ("Prowl", 200.0)))
def test_a_paw_on_the_floor_goes_back_as_fast_as_the_hound_runs(pack, clip, speed):
    h = clips.size("starved", pack["starved"].joints)
    make, whole, *_ = clips.CLIPS[clip]
    times = np.linspace(0, whole, 400, endpoint=False)
    seen = 0
    for paw in clips.PAWS:
        at = np.array([getattr(make(h, t), paw) for t in times])
        down = (at[1:, 2] == 0) & (at[:-1, 2] == 0)
        rates = np.diff(at[:, 1])[down] / (times[1] - times[0])
        seen += down.sum()
        assert np.allclose(rates, speed, rtol=0.02), paw
    assert seen > 40


def seen(h, clip, count=49):
    make, whole, *_ = clips.CLIPS[clip]
    poses = [make(h, t) for t in np.linspace(0, whole, count)]
    return poses, [rig.solve(h.joints, pose) for pose in poses]


def pitch(turn):
    ahead = turn @ np.array((0, -1.0, 0))
    return np.degrees(np.arctan2(ahead[2], np.hypot(*ahead[:2])))


@pytest.mark.parametrize("name", HOUNDS)
def test_in_the_gallop_the_back_works_and_the_head_stays_quiet(pack, name):
    """The owner on the first gallop, 2026-12-24: "Like they're just moving their legs, which isn't natural." These are the coordinator's measures."""
    h = clips.size(name, pack[name].joints)
    _, bones = seen(h, "Run")
    hips, chest, head = (np.array([b[k][1] for b in bones]) for k in ("pelvis", "chest", "head"))
    long = np.linalg.norm(chest - hips, axis=1)
    assert np.ptp(long) > 0.07 * long.mean()  # it folds and stretches
    assert 70 <= np.ptp([pitch(b["pelvis"][0]) - pitch(b["chest"][0]) for b in bones]) <= 85
    assert np.ptp(hips[:, 2]) > 9 and np.ptp(chest[:, 2]) > 9 and np.corrcoef(hips[:, 2], chest[:, 2])[0, 1] < -0.5  # front and rear in turn
    assert np.ptp(head[:, 2]) < 3
    over = np.array([b["blade_l"][1][2] - b["blade_r"][1][2] for b in bones])
    assert over.max() > 3 and over.min() < -3  # the shoulder blades stand up one after the other
    nose = np.array([b["tail_1"][1][1] - (b["head"][0] @ (0, -36, -8) + b["head"][1])[1] for b in bones])
    assert np.ptp(nose) > 0.12 * nose.mean()


@pytest.mark.parametrize("name", HOUNDS)
@pytest.mark.parametrize("clip", ("Run", "Rush", "Prowl"))
def test_a_paw_that_carries_is_where_it_should_be(pack, name, clip):
    h = clips.size(name, pack[name].joints)
    for pose, bones in zip(*seen(h, clip, 41), strict=True):
        for paw in clips.PAWS:
            toe = paw.replace("hand", "claws").replace("foot", "toes")
            if getattr(pose, paw)[2] < 0.01:
                assert np.linalg.norm(bones[toe][1] - h.joints[toe] - getattr(pose, paw)) < 2.0, paw


@pytest.mark.parametrize("name", HOUNDS)
def test_the_bite_lands_where_the_game_was_told(pack, name):
    """The skull at 0.30 s, as it was before the back bent along (hellhound_handover.md gives the mouth's place)."""
    place = {"starved": (-19.9, -110.8, 74.3), "heavy": (-16.4, -96.7, 71.3), "ram": (-17.4, -102.2, 65.1), "long": (-16.2, -95.4, 54.0)}[name]
    h = clips.size(name, pack[name].joints)
    for clip, side in (("Bite_Left", 1), ("Bite_Right", -1)):
        at = rig.solve(h.joints, clips.CLIPS[clip][0](h, clips.BITE_LANDS))["head"][1]
        assert np.linalg.norm(at * (side, 1, 1) - place) < 4


def test_what_notices_runs_straight_into_the_gallop(pack):
    for name in HOUNDS:
        h = clips.size(name, pack[name].joints)
        ends, begins = (as_row(clips.CLIPS[clip][0](h, t)) for clip, t in (("Notices", clips.NOTICES), ("Run", 0.0)))
        assert np.abs(ends - begins).max() < 7  # only the jaws are open wider


def test_into_a_curve_the_head_goes_first_and_nothing_goes_too_far():
    straight = rig.Pose()
    turned_in = rig.into_a_curve(straight, lambda late: 100.0)
    assert sum(getattr(turned_in, name)[2] for name in rig.CURVE) == pytest.approx(12.0) and turned_in.lean[1] == pytest.approx(3.2)
    most = rig.into_a_curve(straight, lambda late: -480.0)  # the game's fastest
    assert sum(getattr(most, name)[2] for name in rig.CURVE) == pytest.approx(-30.0) and most.lean[1] == pytest.approx(-8.0)
    begins = rig.into_a_curve(straight, lambda late: 0.0 if late > 0.01 else 200.0)
    assert begins.head[2] > 0 and begins.loin[2] == 0


def test_the_numbers_of_a_turn_come_back_also_beyond_the_upright():
    for numbers in ((20, -30, 50), (-88, 4, 5), (-104, 6, -9), (101, 0, 3)):
        assert np.allclose(turned(*angles(turned(*numbers))), turned(*numbers), atol=1e-9)
        assert np.allclose(angles(turned(*numbers)), numbers, atol=1e-6)
    keys = ((0.1, 1.0), (0.4, -2.0), (0.8, 3.0))
    assert circle(keys, 0.0) == pytest.approx(circle(keys, 1.0)) and circle(keys, 0.4) == pytest.approx(-2.0) and circle(keys, 0.95) == pytest.approx(circle(keys, -0.05))


def test_the_see_through_test_finds_a_gap_and_only_a_gap():
    corners = np.array([(x, y, z) for x in (-10, 10) for y in (-10, 10) for z in (0, 20)], float)
    walls = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    points = np.array([(0, 0, 10), (4, 3, 12)], float)
    for look in openings.views((0, -0.2, 1.0), (0, 1, 0), 40, 80):
        assert not openings.missed(corners, walls, points, look).any()
    up = np.array((0, 0, 1.0))
    assert not openings.missed(corners, walls[:-1], points, up).any()  # one lid is enough to hide the floor
    assert openings.missed(corners, walls[:-2], points, up).all()  # without both one looks through
