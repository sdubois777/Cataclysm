"""The Corrupted Sentinel's movements: paws that stand do not slide, nothing jumps, nothing goes through the floor, and the gun fires when the game does."""

from __future__ import annotations

import pathlib
import re
import sys

import numpy as np
import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "models"))
import sentinel_clips as clips  # noqa: E402
import sentinel_rig as rig  # noqa: E402
from sentinel_shapes import BONES, JOINTS, parent  # noqa: E402

PAWS = {"hand_l": "claws_l", "hand_r": "claws_r", "foot_l": "toes_l", "foot_r": "toes_r"}


def moments(clip, rate=60):
    make, whole, _, _ = clips.CLIPS[clip]
    times = np.linspace(0, whole, round(whole * rate) + 1)
    return times, [make(t) for t in times]


@pytest.fixture(scope="module")
def solved():
    return {clip: [(pose, rig.solve(pose)) for pose in moments(clip)[1]] for clip in clips.CLIPS}


@pytest.mark.parametrize("clip", clips.CLIPS)
def test_every_bone_keeps_its_length_and_no_paw_is_out_of_reach(clip, solved):
    for pose, bones in solved[clip]:
        for name in BONES[1:]:
            turn, place = bones[name]
            assert np.allclose(turn @ turn.T, np.eye(3), atol=1e-6) and np.linalg.det(turn) > 0
            above = parent(name)
            if name != "pelvis":
                assert abs(np.linalg.norm(place - bones[above][1]) - np.linalg.norm(JOINTS[name] - JOINTS[above])) < 0.35, name
        for goal, paw in PAWS.items():
            if abs(getattr(pose, goal)[2]) < 0.5:  # it stands: the leg really ends there
                assert np.linalg.norm(bones[paw][1] - JOINTS[paw] - getattr(pose, goal)) < 1.5, (clip, goal)


@pytest.mark.parametrize("clip", clips.CLIPS)
def test_nothing_jumps_and_what_goes_round_closes(clip, solved):
    places = np.array([[bones[name][1] for name in BONES] for _, bones in solved[clip]])
    assert np.linalg.norm(np.diff(places, axis=0), axis=2).max() * 60 < 2600  # cm a second
    if clips.CLIPS[clip][2]:
        assert np.allclose(places[0], places[-1], atol=1e-6)


@pytest.mark.parametrize("clip", clips.CLIPS)
def test_neither_chin_nor_chain_nor_barrel_goes_into_the_floor(clip, solved):
    for pose, bones in solved[clip]:
        for name, points in rig.CHIN.items():
            turn, place = bones[name]
            assert (place + points @ turn.T)[:, 2].min() > (-0.5 if pose.limp == 0 else -11), (clip, name)
        assert min(bones[name][1][2] for name in ("chain_1", "chain_2", "gun")) > 0
        assert rig.muzzle(bones)[0][2] > 5


@pytest.mark.parametrize("clip", ["Walk", "Afraid"])
def test_a_standing_paw_goes_back_as_fast_as_the_sentinel_walks(clip):
    make, whole, _, _ = clips.CLIPS[clip]
    down, step = dict.fromkeys(PAWS, 0), 1e-4
    for t in np.linspace(0, whole, 200, endpoint=False):
        a, b = make(t), make(t + step)
        for name in down:
            one, two = np.array(getattr(a, name)), np.array(getattr(b, name))
            if one[2] == two[2] == 0:
                down[name] += 1
                assert (two - one)[1] / step == pytest.approx(clips.WALK_SPEED, rel=1e-3)
        assert sum(getattr(a, name)[2] == 0 for name in down) >= 2  # so heavy a beast never leaps
    assert min(down.values()) > 100


def test_the_gun_fires_at_the_games_own_times():
    header = (ROOT / "game/Source/Cataclysm/Character/CataclysmCorruptedSentinelCharacter.h").read_text(encoding="utf-8")
    known = {name: float(re.search(rf"{name} = ([\d.]+)f", header)[1]) for name in ("SiegeBoltWindUpSeconds", "BrimstoneMortarWindUpSeconds", "DesignedAttackIntervalSeconds")}
    assert (clips.BOLT_LEAVES, clips.MORTAR_LEAVES) == (known["SiegeBoltWindUpSeconds"], known["BrimstoneMortarWindUpSeconds"])
    assert clips.CLIPS["Bolt"][1] == known["DesignedAttackIntervalSeconds"]


def test_at_the_shot_the_barrel_looks_where_the_shot_goes():
    place, way = rig.muzzle(rig.solve(clips.CLIPS["Bolt"][0](clips.BOLT_LEAVES)))
    assert way[1] < -0.97 and abs(way[0]) < 0.08 and place[1] < -60
    place, way = rig.muzzle(rig.solve(clips.CLIPS["Mortar"][0](clips.MORTAR_LEAVES)))
    assert way[2] > 0.9 and place[2] > 320


@pytest.mark.parametrize(("clip", "shot"), [("Bolt", clips.BOLT_LEAVES), ("Mortar", clips.MORTAR_LEAVES)])
def test_the_blow_of_the_shot_goes_through_barrel_then_hips(clip, shot):
    make = clips.CLIPS[clip][0]
    before, after = make(shot), make(shot + 0.06)
    assert (after.body[1] - before.body[1], before.body[2] - after.body[2]) > (2.0, 2.0)
    assert np.linalg.norm(rig.muzzle(rig.solve(after))[0] - rig.muzzle(rig.solve(before))[0]) > 25
    for name in PAWS:
        assert np.allclose(getattr(before, name), getattr(after, name), atol=1.0)


def test_the_warning_fills_until_the_shell_leaves_and_then_dies():
    times = np.linspace(0, clips.MORTAR_LEAVES, 50)
    share = [clips.warning("Mortar", t) for t in times]
    assert share[0] == (0.0, 1.0) and share[-1] == (1.0, 1.0) and (np.diff([a for a, _ in share]) > 0).all()
    assert clips.warning("Mortar", clips.CLIPS["Mortar"][1])[1] == 0
    assert clips.warning("Bolt", 0.4) == (0.0, 1.0)


@pytest.mark.parametrize("clip", [name for name in clips.CLIPS if name.startswith("Death")])
def test_a_dead_one_lies_low_and_still(clip):
    make, whole, _, _ = clips.CLIPS[clip]
    bones = rig.solve(make(whole))
    assert bones["chest"][1][2] < 75 and bones["tail_5"][1][2] < 75 and rig.muzzle(bones)[0][2] < 75
    assert np.allclose(clips.as_row(make(whole)), clips.as_row(make(whole - 0.02)), atol=0.6)


def test_a_pose_survives_being_written_as_a_row():
    pose = clips.mortar(1.1)
    assert np.allclose(clips.as_row(clips.from_row(clips.as_row(pose))), clips.as_row(pose))
    assert clips.from_row(clips.as_row(clips.STAND)) == clips.STAND
