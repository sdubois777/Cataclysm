"""The Imp's movements: hands and feet that stand do not slide, nothing jumps, and each blow falls when the game deals it."""

from __future__ import annotations

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import imp_rig as rig  # noqa: E402
import moving  # noqa: E402
from imp_shapes import BONES, JOINTS, parent  # noqa: E402

FINE = 240


def poses(clip):
    make, whole, _, _ = rig.CLIPS[clip]
    times = np.linspace(0, whole, round(whole * FINE) + 1)
    return times, [make(t) for t in times]


@pytest.mark.parametrize("clip", rig.CLIPS)
def test_every_bone_keeps_its_length_and_turns_without_bending(clip):
    for pose in poses(clip)[1][::9]:
        bones = rig.solve(pose)
        for name in BONES[1:]:
            turn, place = bones[name]
            assert np.allclose(turn @ turn.T, np.eye(3), atol=1e-6) and np.linalg.det(turn) > 0
            above = parent(name)
            if name != "pelvis":  # the hips are put where the pose says
                assert abs(np.linalg.norm(place - bones[above][1]) - np.linalg.norm(JOINTS[name] - JOINTS[above])) < 0.35, name


@pytest.mark.parametrize("clip", rig.CLIPS)
def test_a_hand_or_foot_that_stands_is_where_the_pose_puts_it(clip):
    for t, pose in zip(*poses(clip), strict=True):
        bones = rig.solve(pose)
        for n, s in enumerate("lr"):
            hand = np.array(getattr(pose, f"hand_{s}"), float)
            if abs(hand[2]) < 0.5:
                there = hand + (0, 0, rig.deep(pose.hands[n], s == "r"))
                assert np.linalg.norm(bones[f"hand_{s}"][1] - there) < 1.5, (clip, t, s)
            foot = np.array(getattr(pose, f"foot_{s}"), float)
            if abs(foot[2]) < 0.5:
                assert np.linalg.norm(bones[f"toes_{s}"][1] - foot - (0, 0, rig.TOES)) < 1.5, (clip, t, s)


@pytest.mark.parametrize("clip", rig.CLIPS)
def test_nothing_jumps_from_one_moment_to_the_next(clip):
    times, all_ = poses(clip)
    places = np.array([[rig.solve(p)[name][1] for name in BONES] for p in all_])
    assert np.linalg.norm(np.diff(places, axis=0), axis=2).max() * FINE < 2600  # cm a second: a claw in a blow
    if rig.CLIPS[clip][2]:
        assert np.allclose(places[0], places[-1], atol=1e-6)


def test_a_standing_limb_goes_back_as_fast_as_the_imp_runs():
    down = {name: 0 for name in rig.RUNS}
    step = 1e-4
    for t in np.linspace(0, rig.BOUND, 400, endpoint=False):
        a, b = rig.run(t), rig.run(t + step)
        for name in down:
            one, two = np.array(getattr(a, name)), np.array(getattr(b, name))
            if one[2] == two[2] == 0:
                down[name] += 1
                assert (two - one)[1] / step == pytest.approx(rig.RUN_SPEED, rel=1e-3)
    assert min(down.values()) > 60
    # FOR A MOMENT nothing touches the floor, and the heavy hand comes down first.
    leaps = [t for t in np.linspace(0, rig.BOUND, 400, endpoint=False) if min(getattr(rig.run(t), name)[2] for name in rig.RUNS) > 0]
    assert 0.02 < len(leaps) / 400 < 0.35
    assert min(rig.RUNS, key=lambda name: rig.RUNS[name][0]) == "hand_r"


@pytest.mark.parametrize(("clip", "blow", "hands"), [("Swipe_1", 0.242, "l"), ("Swipe_2", 0.276, "r"), ("Swipe_3", 0.308, "lr")])
def test_a_blow_falls_when_the_game_deals_it(clip, blow, hands):
    """The striking hand is as far in front as it ever is while it is quick, within a twentieth of a second of the blow."""
    make, whole, _, _ = rig.CLIPS[clip]
    times = np.linspace(0, whole, 400)
    for s in hands:
        ahead = np.array([-rig.solve(make(t))[f"hand_{s}"][1][1] for t in times])
        assert abs(times[ahead.argmax()] - blow) < 0.05
        assert ahead.max() > 80


def test_the_other_side_is_the_same_movement_in_a_mirror():
    pose = rig.swipe_heavy(0.2)
    one, two = rig.solve(pose), rig.turned_over(rig.solve(pose))
    assert np.allclose(two["hand_l"][1], one["hand_r"][1] * (-1, 1, 1))
    corners = np.random.default_rng(1).uniform(-30, 30, (40, 3)) + (0, 0, 50)
    share = np.zeros((40, len(BONES)))
    share[:, BONES.index("hand_r")] = 1
    other = np.zeros_like(share)
    other[:, BONES.index("hand_l")] = 1
    assert np.allclose(rig.moved(corners, share, one) * (-1, 1, 1), rig.moved(corners * (-1, 1, 1), other, two))


def test_a_soft_line_meets_its_poses_and_never_swings_beyond_them():
    times, values = (0, 0.2, 0.3, 1.0), np.array(((0.0, 5), (4, 5), (4.5, 1), (0, 0)))
    for t, there in zip(times, values, strict=True):
        assert np.allclose(moving.through(times, values, t), there)
    line = np.array([moving.through(times, values, t) for t in np.linspace(0, 1, 500)])
    assert (line >= values.min(0) - 1e-9).all() and (line <= values.max(0) + 1e-9).all()


@pytest.mark.parametrize("clip", rig.CLIPS)
def test_the_tail_never_goes_through_the_floor_unless_the_hips_do(clip):
    if clip == "Climb":  # it comes up out of the ground
        return
    for pose in poses(clip)[1][::4]:
        bones = rig.solve(pose)
        if bones["tail_1"][1][2] > rig.LIES[0]:
            for k, name in enumerate(("tail_1", "tail_2", "tail_3")):
                turn, place = bones[name]
                end = place + turn @ (rig.TAIL_ENDS[k] - JOINTS[name])
                assert end[2] > rig.LIES[k] - 0.5, (clip, name)
