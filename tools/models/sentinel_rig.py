"""How the Corrupted Sentinel stands and moves, worked out in numbers: no clip of an art pack, and no Blender in here.

A `Pose` says where the hips are, how the back bends, where the four paws stand and along which line the tail and the barrel lie. `solve` finds the turn
and the place of every bone from it. The paws stay where they stand while the body sinks: that is how it takes the recoil.
"""

from __future__ import annotations

from dataclasses import dataclass

import numpy as np
from field import spline
from moving import limb, turned
from sentinel_shapes import BONES, GUN_LONG, JOINTS, LENGTHS, ROOT, SEGMENTS, parent

SIDES = (("l", 1), ("r", -1))
#: The line of the tail from the hips to the barrel's root, then to its mouth: low over the back for the bolt, stretched up for the mortar.
BOLT = ((0, 88, 88), (3, 122, 91), (6, 151, 117), (6, 153, 158), (3, 128, 191), (0, 87, 200), (0, 40, 184), (0, -78, 166))
MORTAR = ((0, 88, 88), (-5, 124, 84), (-15, 155, 102), (-15, 163, 142), (-2, 145, 181), (10, 118, 212), (7, 97, 250), (-4, 60, 362))
#: Which way the elbow and the knee point.
BENDS = {"upperarm": (0.55, 1.0, 0.1), "thigh": (0.55, -1.0, 0.2)}

#: The outermost points of the head and the jaw on the finished body, against their joints, and how far a link of the chain reaches round its line.
CHIN = {"head": np.array(((9, -51, -60), (-9, -52, -52), (-9, -63, -39))), "jaw": np.array(((4, -25, -67), (-8, -33, -59), (7, -44, -57), (-8, -54, -34), (15, -34, -56)))}
LINK, CHAIN_ENDS = 5.5, {"chain_1": 26.0, "chain_2": 50.0}


@dataclass
class Pose:
    """Angles are degrees, against the stand it was built in."""

    #: How far the hips have moved, and how they lean: pitch, roll, yaw. Then how much the back bends on to the shoulders, the neck and the head.
    body: tuple = (0.0, 0.0, 0.0)
    lean: tuple = (0.0, 0.0, 0.0)
    back: tuple = (0.0, 0.0, 0.0)
    neck: tuple = (0.0, 0.0, 0.0)
    head: tuple = (0.0, 0.0, 0.0)
    jaw: float = 0.0
    #: How far each paw stands from where it was built, and how far its heel is raised.
    hand_l: tuple = (0.0, 0.0, 0.0)
    hand_r: tuple = (0.0, 0.0, 0.0)
    foot_l: tuple = (0.0, 0.0, 0.0)
    foot_r: tuple = (0.0, 0.0, 0.0)
    heels: tuple = (0.0, 0.0, 0.0, 0.0)
    #: How far the claws close: fore left, fore right, hind left, hind right.
    claws: tuple = (0.0, 0.0, 0.0, 0.0)
    #: The line of the tail and the barrel, as if the hips stood where they were built.
    tail: tuple = BOLT
    #: How far the chain's torn end swings: forward and sideways, for its upper and its lower half.
    chain: tuple = (4.0, 0.0, 9.0, 3.0)
    #: 0: the paws stand flat on the floor. 1: they hang as the body lies, for one that has fallen on its side.
    limp: float = 0.0


#: The bolt: braced, the forelegs ahead, one before the other. The mortar: the body has gone down and back, the claws have dug in, the head is lower.
STANDS = {
    "bolt": Pose(hand_l=(0, -5, 0), hand_r=(0, 8, 0), foot_l=(0, 6, 0), foot_r=(0, -7, 0), neck=(0, 0, 3), head=(0, 4, 5)),
    "mortar": Pose(body=(0, 8, -16), lean=(-5, 0, 0), back=(4, 0, 0), neck=(-16, 0, -5), head=(-10, -5, -7), jaw=8, hand_l=(0, -7, 0), hand_r=(0, 6, 0), foot_l=(0, 6, 0), foot_r=(0, -7, 0), claws=(16, 16, 14, 14), tail=MORTAR),
}


def along_line(points, start):
    """The way of each tail bone and of the barrel along a line that is as long as they are."""
    line = spline(np.asarray(points, float)[:-1], 120)
    far = np.concatenate(((0,), np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
    line = line[0] + (line - line[0]) * sum(LENGTHS) / far[-1]
    far *= sum(LENGTHS) / far[-1]
    at, out = np.asarray(start, float), []
    for long, end in zip(LENGTHS, np.cumsum(LENGTHS), strict=True):
        way = np.array([np.interp(end, far, line[:, k]) for k in range(3)]) - at
        out.append(way / np.linalg.norm(way))
        at = at + out[-1] * long
    way = np.asarray(points[-1], float) - points[-2]
    return [*out, way / np.linalg.norm(way)]


def facing(way):
    """The turn that brings a bone built along y into `way` without rolling it."""
    side = np.array((1.0, 0, 0)) - way * way[0]
    side /= np.linalg.norm(side)
    return np.stack((side, way, np.cross(side, way)), 1)


def nearest(one, other):
    """The shortest turn that brings one way into the other."""
    axis, c = np.cross(one, other), float(one @ other)
    if c < -0.999:
        axis = np.cross(one, (1.0, 0, 0) if abs(one[0]) < 0.9 else (0, 1.0, 0))
        axis /= np.linalg.norm(axis)
        return 2 * np.outer(axis, axis) - np.eye(3)
    x, y, z = axis
    cross = np.array(((0, -z, y), (z, 0, -x), (-y, x, 0)))
    return np.eye(3) + cross + cross @ cross / (1 + c)


def _chin(pose, more, turn, place):
    """How high the lowest point of the head is when the neck is raised by so many degrees more."""
    neck = turn["chest"] @ turned(pose.neck[0] - more, *pose.neck[1:])
    at = place["chest"] + turn["chest"] @ (JOINTS["neck"] - JOINTS["chest"]) + neck @ (JOINTS["head"] - JOINTS["neck"])
    head = neck @ turned(*pose.head)
    jaw, hinge = head @ turned(pose.jaw, 0, 0), at + head @ (JOINTS["jaw"] - JOINTS["head"])
    return min((at + CHIN["head"] @ head.T)[:, 2].min(), (hinge + CHIN["jaw"] @ jaw.T)[:, 2].min())


def head_up(pose, turn, place):
    """How many degrees the neck has to be raised so that neither chin nor teeth go into the floor. On its side the neck cannot help."""
    if _chin(pose, 0, turn, place) >= 0:
        return 0.0
    low, high = 0.0, 75.0
    for _ in range(12):
        half = (low + high) / 2
        low, high = (low, half) if _chin(pose, half, turn, place) >= 0 else (half, high)
    return high * (1 - pose.limp)


def laid(way, start, long):
    """The way of a hanging piece, turned up just so far that its end lies on the floor."""
    least = np.clip((LINK - start[2]) / long, -0.98, 0.98)
    if way[2] >= least:
        return way
    flat = way[:2] if np.hypot(*way[:2]) > 1e-3 else np.array((0.0, 1.0))
    return np.array((*flat / np.linalg.norm(flat) * np.sqrt(1 - least**2), least))


def solve(pose: Pose):
    """The place and the turn of every bone: name to (3x3, place)."""
    turn, place = {"root": np.eye(3)}, {"root": np.zeros(3)}

    def hang(name, own):
        above = parent(name)
        turn[name] = turn[above] @ own
        place[name] = place[above] + turn[above] @ (JOINTS[name] - JOINTS[above])

    turn["pelvis"], place["pelvis"] = turned(*pose.lean), JOINTS["pelvis"] + pose.body
    for name in ("waist", "chest"):
        hang(name, turned(*(np.asarray(pose.back, float) / 2)))
    hang("neck", turned(pose.neck[0] - head_up(pose, turn, place), *pose.neck[1:]))
    hang("head", turned(*pose.head))
    hang("jaw", turned(pose.jaw, 0, 0))
    ways = along_line(pose.tail, ROOT)
    for k in range(SEGMENTS + 1):
        name = f"tail_{k + 1}" if k < SEGMENTS else "gun"
        hang(name, np.eye(3))
        turn[name] = turn["pelvis"] @ facing(ways[k])
    # THE CHAIN'S TORN END hangs straight down, whichever way the barrel looks, and swings by `chain`.
    for name, swing in (("chain_1", pose.chain[:2]), ("chain_2", pose.chain[2:])):
        hang(name, np.eye(3))
        down = laid(turned(swing[0], swing[1], 0) @ np.array((0.0, 0.0, -1.0)), place[name], CHAIN_ENDS[name])
        turn[name] = nearest(turn["gun"] @ hangs(), down) @ turn["gun"]
    for n, (s, x) in enumerate(SIDES):
        hang(f"blade_{s}", np.eye(3))
        for upper, lower, end, paw, goal, heel, close in (("upperarm", "forearm", "hand", "claws", f"hand_{s}", pose.heels[n], pose.claws[n]), ("thigh", "calf", "foot", "toes", f"foot_{s}", pose.heels[2 + n], pose.claws[2 + n])):
            u, w, e, p = (f"{name}_{s}" for name in (upper, lower, end, paw))
            hang(u, np.eye(3))
            foot = turned(0, pose.lean[1] * pose.limp, pose.lean[2]) @ turned(heel, 0, 0)
            stands = JOINTS[p] + getattr(pose, goal)
            there = stands - foot @ (JOINTS[p] - JOINTS[e])
            turn[u], turn[w] = limb(place[u], there, JOINTS[w] - JOINTS[u], JOINTS[e] - JOINTS[w], turned(0, pose.lean[1] * pose.limp, 0) @ (np.array(BENDS[upper]) * (x, 1, 1)))
            place[w] = place[u] + turn[u] @ (JOINTS[w] - JOINTS[u])
            place[e] = place[w] + turn[w] @ (JOINTS[e] - JOINTS[w])
            turn[e] = foot
            hang(p, turned(-min(heel, 45) if heel > 0 else 0, 0, 0) @ turned(close * 0.4, 0, 0))
    return {name: (turn[name], place[name]) for name in BONES}


def held(pose):
    """Where the barrel holds the chain's torn end: the same as `solve` says, without the rest of the body."""
    whole, ways = turned(*pose.lean), along_line(pose.tail, ROOT)
    at = JOINTS["tail_1"] + sum(long * way for long, way in zip(LENGTHS, ways, strict=False)) + facing(ways[-1]) @ (JOINTS["chain_1"] - JOINTS["gun"])
    return JOINTS["pelvis"] + pose.body + whole @ (at - JOINTS["pelvis"])


def muzzle(bones):
    """Where the barrel's mouth is, and which way it looks."""
    turn, place = bones["gun"]
    return place + turn @ (0, GUN_LONG, 0), turn @ (0, 1, 0)


def hangs():
    """The way the chain's torn end points where it was built."""
    way = JOINTS["chain_2"] - JOINTS["chain_1"]
    return way / np.linalg.norm(way)


def looks(ways, share, bones):
    """How the corners look outward in a pose."""
    out = sum(share[:, k][:, None] * (ways @ bones[name][0].T) for k, name in enumerate(BONES) if share[:, k].any())
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)


def moved(corners, share, bones):
    """Where the corners go in a pose, as the game works it out."""
    out = np.zeros_like(corners)
    for k, name in enumerate(BONES):
        mine = np.flatnonzero(share[:, k])
        if len(mine):
            turn, place = bones[name]
            out[mine] += share[mine, k][:, None] * ((corners[mine] - JOINTS[name]) @ turn.T + place)
    return out
