"""How a Hellhound stands and moves, worked out in numbers: one kind of pose for all four bodies. No Blender in here."""

from __future__ import annotations

from dataclasses import dataclass

import numpy as np
from hound_shapes import BONES, parent
from moving import bent_along, limb, turned

SIDES = (("l", 1), ("r", -1))


@dataclass
class Pose:
    """Angles are degrees, against the stand it was built in: pitch, roll, yaw."""

    #: How far the hips have moved and how they lean, then how the back bends on.
    body: tuple = (0.0, 0.0, 0.0)
    lean: tuple = (0.0, 0.0, 0.0)
    loin: tuple = (0.0, 0.0, 0.0)
    chest: tuple = (0.0, 0.0, 0.0)
    neck: tuple = (0.0, 0.0, 0.0)
    nape: tuple = (0.0, 0.0, 0.0)
    head: tuple = (0.0, 0.0, 0.0)
    jaw: float = 0.0
    tail: tuple = ((0.0, 0.0, 0.0),) * 4
    #: How far each paw stands from where it was built, and how far its heel is raised.
    hand_l: tuple = (0.0, 0.0, 0.0)
    hand_r: tuple = (0.0, 0.0, 0.0)
    foot_l: tuple = (0.0, 0.0, 0.0)
    foot_r: tuple = (0.0, 0.0, 0.0)
    heels: tuple = (0.0, 0.0, 0.0, 0.0)
    claws: tuple = (0.0, 0.0, 0.0, 0.0)
    #: 0: the paws stand flat on the floor. 1: they turn with the body, for one that lies on its side.
    limp: float = 0.0


#: A slow walk caught in the middle of a step: the left forepaw ahead, the right hind foot pushing off, the head low and turned.
WALKS = Pose(body=(0, 0, -2), lean=(2, 0, 2), loin=(0, 0, -2), chest=(2, 2, -2), neck=(4, 0, 5), nape=(3, 0, 4), head=(-3, -5, 6), tail=((0, 0, 5), (-4, 0, 7), (-6, 0, 8), (-8, 0, 8)),
             hand_l=(0, -25, 0), hand_r=(0, 9, 0), foot_l=(0, -14, 0), foot_r=(0, 15, 0), heels=(0, 6, 0, 14))


#: Two more stands, so that a pack does not stand like one hound eight times: one waits with its head up, one creeps with its breast low.
WAITS = Pose(body=(0, 2, -1), lean=(0, 0, -4), loin=(1, 0, 3), chest=(1, -2, 3), neck=(-10, 0, -8), nape=(-6, 0, -8), head=(9, 6, -9), jaw=6, tail=((4, 0, -6), (2, 0, -8), (-4, 0, -8), (-6, 0, -6)),
             hand_l=(1, 4, 0), hand_r=(-2, -9, 0), foot_l=(2, 9, 0), foot_r=(-1, -5, 0))
STALKS = Pose(body=(0, -4, -5), lean=(3, 0, -3), loin=(2, 0, -2), chest=(4, -3, -3), neck=(6, 0, 4), nape=(2, 0, 5), head=(-9, 3, 6), tail=((-6, 0, 6), (-3, 0, 10), (2, 0, 10), (6, 0, 8)),
              hand_l=(1, 10, 0), hand_r=(-2, -22, 0), foot_l=(1, 13, 0), foot_r=(-2, -13, 0), heels=(6, 0, 14, 0))


def solve(joints, pose: Pose):
    """The place and the turn of every bone: name to (3x3, place)."""
    turn, place = {"root": np.eye(3)}, {"root": np.zeros(3)}

    def hang(name, own):
        above = parent(name)
        turn[name] = turn[above] @ own
        place[name] = place[above] + turn[above] @ (joints[name] - joints[above])

    turn["pelvis"], place["pelvis"] = turned(*pose.lean), joints["pelvis"] + pose.body
    for name, bend in (("loin", pose.loin), ("chest", pose.chest), ("neck_1", pose.neck), ("neck_2", pose.nape), ("head", pose.head), ("jaw", (pose.jaw, 0, 0)), *((f"tail_{k + 1}", bend) for k, bend in enumerate(pose.tail))):
        hang(name, turned(*bend))
    for n, (s, _) in enumerate(SIDES):
        # THE SHOULDER BLADE swings with the leg: that is half of a dog's reach.
        hang(f"blade_{s}", turned(np.clip(0.42 * getattr(pose, f"hand_{s}")[1], -20, 20), 0, 0))
        for upper, lower, end, paw, heel, close in (("upperarm", "forearm", "hand", "claws", pose.heels[n], pose.claws[n]), ("thigh", "calf", "foot", "toes", pose.heels[2 + n], pose.claws[2 + n])):
            u, w, e, p = (f"{name}_{s}" for name in (upper, lower, end, paw))
            hang(u, np.eye(3))
            foot = turned(0, pose.lean[1] * pose.limp, pose.lean[2]) @ turned(heel, 0, 0)
            there = joints[p] + getattr(pose, f"{end}_{s}") - foot @ (joints[p] - joints[e])
            rest = joints[w] - joints[u], joints[e] - joints[w]
            # NO LEG FOLDS to less than 0.42 of its length: a paw that would come nearer to its hip is let down from it, but never into
            # the floor: a hound whose hip is as low as that puts its leg aside.
            way, least = there - place[u], 0.42 * sum(np.linalg.norm(k) for k in rest)
            if way @ way < least * least:
                down = turned(0, pose.lean[1] * pose.limp, 0) @ np.array((0, 0, -1.0))
                much = np.sqrt((way @ down) ** 2 + least * least - way @ way) - way @ down
                if down[2] < 0:
                    much = min(much, max(getattr(pose, f"{end}_{s}")[2], 0) / -down[2])
                way = way + down * much
                if way @ way < least * least - 1e-9:
                    aside = way / least + down + np.array((0.7 * np.sign(joints[u][0]) * abs(down[2]), 0, 0))
                    aside[2] = 0
                    aside /= np.linalg.norm(aside)
                    way = way + aside * (np.sqrt((way @ aside) ** 2 + least * least - way @ way) - way @ aside)
                there = place[u] + way
            turn[u], turn[w] = limb(place[u], there, *rest, bent_along(*rest, there - place[u], turned(0, pose.lean[1] * pose.limp, 0)))
            place[w] = place[u] + turn[u] @ (joints[w] - joints[u])
            place[e] = place[w] + turn[w] @ (joints[e] - joints[w])
            turn[e] = foot
            hang(p, turned(-min(heel, 45) if heel > 0 else 0, 0, 0) @ turned(close * 0.4, 0, 0))
    return {name: (turn[name], place[name]) for name in BONES}


def moved(joints, corners, share, bones):
    """Where the corners go in a pose, as the game works it out."""
    out = np.zeros_like(corners)
    for k, name in enumerate(BONES):
        mine = np.flatnonzero(share[:, k])
        if len(mine):
            turn, place = bones[name]
            out[mine] += share[mine, k][:, None] * ((corners[mine] - joints[name]) @ turn.T + place)
    return out


def looks(ways, share, bones):
    """How the corners look outward in a pose."""
    out = sum(share[:, k][:, None] * (ways @ bones[name][0].T) for k, name in enumerate(BONES) if share[:, k].any())
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)
