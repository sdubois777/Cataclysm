"""The clothes a character wears without gear (`tools/models/player_clothes*.py`): what needs neither Blender nor a body."""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import player_clothes as pc  # noqa: E402
import player_clothes_worn as worn  # noqa: E402


def numbered(fine: int) -> dict:
    """The nets' numbers as the cuts give them, without a body."""
    count = iter(range(10**7))

    def grid(rows, columns):
        return np.array([[next(count) for _ in range(columns)] for _ in range(rows)])

    half = (pc.QUARTER - pc.GAP) * fine
    told = {"trousers_ring": grid(pc.RISE * fine + 1, pc.HIPS * fine)}
    for leg in ("left", "right"):
        told[f"trousers_{leg}"] = grid(pc.LEG * fine + 1, (pc.HIPS // 2 + pc.BRIDGE) * fine)
    count = iter(range(10**7))
    told["shirt_ring"] = grid(pc.UNDER * fine + 1, pc.ROUND * fine)
    for side in ("front", "back"):
        told[f"shirt_{side}"] = grid(pc.OVER * fine + 1, 2 * half + 1)
    told["shirt"] = np.zeros((next(count), 3))
    return told


def test_the_games_nets_keep_to_their_triangles_and_do_not_depend_on_the_fine_net():
    counts = {fine: {piece: 2 * len(faces) for piece, faces in pc.light_faces(numbered(fine), fine).items()} for fine in (1, 2, 3)}
    assert counts[1] == counts[2] == counts[3]
    for fine in (1, 2):
        hers = pc.light_faces(numbered(fine), fine, "Woman")
        assert {piece: 2 * len(faces) for piece, faces in hers.items()} == counts[1]
    assert counts[1]["trousers"] <= 6000
    # the shirt's 7,000 hold its turned edges, the cord and the lace as well
    assert counts[1]["shirt"] <= 5300


def open_edges(faces):
    edges = np.sort(np.vstack([faces[:, [k, (k + 1) % 4]] for k in range(4)]), 1)
    numbers, many = np.unique(edges, axis=0, return_counts=True)
    return numbers[many == 1]


def test_her_skirt_is_open_at_both_sides():
    man, woman = (open_edges(pc.light_faces(numbered(2), 2, sex)["shirt"]) for sex in ("Man", "Woman"))
    assert len(woman) - len(man) == 2 * 2 * pc.SIDE_SLIT["Woman"]


def test_the_slit_at_the_neck_has_two_edges():
    told = numbered(2)
    faces = pc.light_faces(told, 2)["shirt"]
    half = told["shirt_front"].shape[1] // 2
    low = told["shirt_front"].shape[0] - 1 - pc.SLIT * 2
    slit = set(told["shirt_front"][low::2, half].tolist())
    open_ones = [pair for pair in open_edges(faces).tolist() if set(pair) <= slit]
    assert len(open_ones) == pc.SLIT


def test_a_point_is_held_by_at_most_four_bones():
    w = worn.fewest(np.random.default_rng(1).random((50, 9)))
    assert (w > 0).sum(1).max() == 4
    assert np.allclose(w.sum(1), 1)


def test_a_pose_turns_what_hangs_on_the_bone_about_its_joint():
    class Arm:
        bones, parents, joints = ["spine", "upperarm_l", "hand_l"], [-1, 0, 1], np.array([[0, 0, 100.0], [20, 0, 140], [60, 0, 140]])

    worn.POSES["down"] = [("upperarm_l", worn.Y, 90)]
    try:
        frames = worn.frames_of(Arm, "down")
    finally:
        del worn.POSES["down"]
    hand = worn.posed(Arm.joints[2:], np.array([[0, 0, 1.0]]), frames)
    assert np.allclose(hand, [[20, 0, 100]])
