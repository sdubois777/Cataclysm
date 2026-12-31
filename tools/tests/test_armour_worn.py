"""How the outfit rides on the body's bones (`tools/models/player_armour_worn.py`). No body is read here."""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))

import player_armour  # noqa: E402
import player_armour_worn as worn  # noqa: E402
import player_clothes_worn  # noqa: E402

BONES = ["root", "clavicle_l", "upperarm_l", "clavicle_r", "upperarm_r", "spine_03", "spine_04"]
JOINTS = np.array(((0.0, 0.0, 0.0), (3.0, 0.0, 150.0), (19.0, 0.0, 144.0), (-3.0, 0.0, 150.0), (-19.0, 0.0, 144.0), (0.0, 0.0, 120.0), (0.0, 0.0, 130.0)))


def frames(turn_of_the_left_arm: float) -> np.ndarray:
    """Every bone still but the left upper arm, turned about the line through its joint that points forward."""
    out = np.tile(np.hstack((np.eye(3), np.zeros((3, 1)))), (len(BONES), 1, 1))
    q, joint = player_clothes_worn.turned(player_clothes_worn.Y, turn_of_the_left_arm), JOINTS[2]
    out[2] = np.hstack((q, (joint - q @ joint)[:, None]))
    return out


def test_the_helper_bone_takes_half_the_upper_arm_s_turn_about_the_shoulder_s_joint():
    bones, more = worn.with_helpers(BONES, JOINTS, frames(-90.0))
    assert bones[-2:] == ["clavicle_out_l", "clavicle_out_r"] and more.shape == (len(BONES) + 2, 3, 4)
    half = player_clothes_worn.turned(player_clothes_worn.Y, -45.0)
    assert np.allclose(more[-2, :, :3], half, atol=1e-9)
    assert np.allclose(more[-2, :, :3] @ JOINTS[2] + more[-2, :, 3], JOINTS[2], atol=1e-9)        # the joint itself stays where it is
    assert np.allclose(more[-1], np.hstack((np.eye(3), np.zeros((3, 1)))), atol=1e-9)              # the right arm was not turned


def test_a_plate_rides_stiff_on_one_bone_and_the_shoulder_on_the_collar_bone_without_the_helper():
    cup = {"corners": np.zeros((4, 3)), "bone": player_armour.SHOULDER_BONE, "held": None}
    breast = {"corners": np.zeros((5, 3)), "bone": player_armour.CHEST_BONE, "held": {"upperarm_l": [0, 1]}}
    plain, tried = worn.weights_of(BONES, [cup, breast], "spine_03")
    assert (plain.sum(axis=1) == 1.0).all() and (plain[:, BONES.index("clavicle_l")] == 1.0).all()
    assert (tried[2:, BONES.index("spine_03")] == 1.0).all() and (tried[:2, BONES.index("upperarm_l")] == 1.0).all()
    bones, _ = worn.with_helpers(BONES, JOINTS, frames(0.0))
    helped = worn.weights_of(bones, [cup], helper=True)[0]
    assert (helped[:, bones.index("clavicle_out_l")] == 1.0).all()


def test_skin_under_a_plate_that_hides_it_is_not_counted_as_seen():
    by = {"sabaton left foot": (12, 0.6), "breastplate": (40, 1.9), "collar plate 1": (3, 0.4), "fauld lame 2": (2, 0.7)}
    assert worn.drawn(by) == (5, 0.7)
    assert worn.drawn({"cuisse right": (9, 1.0)}) == (0, 0.0)


def test_every_pose_names_a_bone_a_turn_and_degrees_and_the_mixes_are_the_four_corners_twice():
    for pose, turns in worn.POSES.items():
        assert turns, pose
        for bone, axis, degrees in turns:
            assert isinstance(bone, str) and len(axis) == 3 and abs(degrees) <= 135, (pose, bone)
    assert {"arms up", "lunge", "head turned"} <= set(worn.POSES) and len(worn.POSES) == 10
    assert len(worn.MIXES) == 8 and sorted({share for mix in worn.MIXES for share in mix.values()}) == [0.5, 1.0]
    assert all(len(mix) == 2 for mix in worn.MIXES)
