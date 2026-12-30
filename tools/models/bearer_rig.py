"""How the Pallbearer stands and moves, worked out in numbers: a broad dead man, the coffin on his back and the two chains that carry it. No Blender in here.

A `Pose` says where hips, feet and fists are, how the back bends and where the coffin lies; `solve` finds the turn and the place of every bone. THE CHAINS are
not posed at all: `hang_chains` lets them hang and swing between the coffin and the fists for a whole movement, held off his body, the coffin and the floor.

Lengths are centimetres, the front is towards minus y, his left is plus x. No bone is turned at rest, and at rest he stands bent under the coffin.
WHERE THE JOINTS ARE is read from the body's own folder (`joints.json`), not from the repository.
"""

from __future__ import annotations

import json
import pathlib
from dataclasses import dataclass

import numpy as np
from moving import bent_along, limb, turned

SIDES = ("L", "R")
PARENT = {"root": None, "pelvis": "root", "waist": "pelvis", "chest": "waist", "neck": "chest", "head": "neck"}
for _s in SIDES:
    PARENT |= {f"collar_{_s}": "chest", f"upperarm_{_s}": f"collar_{_s}", f"lowerarm_{_s}": f"upperarm_{_s}", f"hand_{_s}": f"lowerarm_{_s}"}
    PARENT |= {f"thigh_{_s}": "pelvis", f"shin_{_s}": f"thigh_{_s}", f"foot_{_s}": f"shin_{_s}", f"toes_{_s}": f"foot_{_s}"}
PARENT["coffin"] = "root"


@dataclass
class Pose:
    """Angles are degrees, against the stand he was built in: pitch, roll, yaw."""

    #: How far the hips have moved and how they lean, then how the back bends on.
    body: tuple = (0.0, 0.0, 0.0)
    lean: tuple = (0.0, 0.0, 0.0)
    waist: tuple = (0.0, 0.0, 0.0)
    chest: tuple = (0.0, 0.0, 0.0)
    neck: tuple = (0.0, 0.0, 0.0)
    head: tuple = (0.0, 0.0, 0.0)
    #: Each shoulder: forward and up, in cm.
    shrug_L: tuple = (0.0, 0.0)
    shrug_R: tuple = (0.0, 0.0)
    #: How far each wrist stands from where it was built, as the chest carries it, and how the hand turns against the forearm.
    hand_L: tuple = (0.0, 0.0, 0.0)
    hand_R: tuple = (0.0, 0.0, 0.0)
    wrist_L: tuple = (0.0, 0.0, 0.0)
    wrist_R: tuple = (0.0, 0.0, 0.0)
    #: How far each foot stands from where it was built, how far its heel is raised and how far it is turned out.
    foot_L: tuple = (0.0, 0.0, 0.0)
    foot_R: tuple = (0.0, 0.0, 0.0)
    heels: tuple = (0.0, 0.0)
    outward: tuple = (0.0, 0.0)
    #: On his back: how far the coffin has slid and how it has turned about the place where it touches his shoulders.
    slid: tuple = (0.0, 0.0, 0.0)
    rocked: tuple = (0.0, 0.0, 0.0)
    #: How many links have run through each fist.
    slip: tuple = (0.0, 0.0)
    #: 0: it rides on his back. 1: it lies where `box` says: its middle, and its turn against how it was built.
    free: float = 0.0
    box: tuple = (0.0, 0.0, 0.0, 0.0, 0.0, 0.0)
    #: 0: the feet stand on the floor. 1: they turn with the shin, for one who lies.
    limp: float = 0.0
    #: How each elbow is swung round the line from shoulder to wrist, in degrees; above nought it goes up on the left and down on the right.
    elbows: tuple = (0.0, 0.0)


class Man:
    """What the movements have to know of the body: joints, the coffin and the links of the two chains."""

    def __init__(self, folder):
        d = json.loads((pathlib.Path(folder) / "joints.json").read_text(encoding="utf-8"))
        self.J = {k: np.array(q, float) for k, q in d["joints"].items()}
        self.J["root"], self.J["coffin"] = np.zeros(3), np.array(d["coffin"], float)
        self.turn, self.size = np.array(d["coffin_turn"], float), np.array(d["coffin_size"], float)
        self.links = {s: np.array(d["links"][s], float) for s in SIDES}
        self.held = {s: int(np.linalg.norm(self.links[s] - np.array(d["fists"][s]), axis=1).argmin()) for s in SIDES}
        self.fist = {s: self.links[s][self.held[s]] - self.J[f"hand_{s}"] for s in SIDES}
        self.round = [(a, b, float(r)) for a, b, r in d["round"]]
        self.touch = (self.J["upperarm_L"] + self.J["upperarm_R"]) / 2


def solve(man, pose: Pose):
    """Every bone but the chains': name to (3x3, place)."""
    J = man.J
    turn, place = {"root": np.eye(3)}, {"root": np.zeros(3)}

    def hang(name, own, slid=(0, 0, 0)):
        above = PARENT[name]
        turn[name] = turn[above] @ own
        place[name] = place[above] + turn[above] @ (J[name] - J[above] + np.asarray(slid, float))

    hang("pelvis", turned(*pose.lean), pose.body)
    for name in ("waist", "chest", "neck", "head"):
        hang(name, turned(*getattr(pose, name)))
    for k, s in enumerate(SIDES):
        ahead, up = getattr(pose, f"shrug_{s}")
        hang(f"collar_{s}", turned(0, (-1 if s == "L" else 1) * up * 2.2, (-1 if s == "L" else 1) * ahead * 2.2))
        arm = [f"{n}_{s}" for n in ("upperarm", "lowerarm", "hand")]
        rest = J[arm[1]] - J[arm[0]], J[arm[2]] - J[arm[1]]
        place[arm[0]] = place[f"collar_{s}"] + turn[f"collar_{s}"] @ (J[arm[0]] - J[f"collar_{s}"])
        goal = place["chest"] + turn["chest"] @ (J[arm[2]] - J["chest"] + np.array(getattr(pose, f"hand_{s}"), float))
        turn[arm[0]], turn[arm[1]] = limb(place[arm[0]], goal, *rest, bent_along(*rest, goal - place[arm[0]], turn["chest"]))
        if pose.elbows[k]:
            swung = _about(goal - place[arm[0]], pose.elbows[k])
            turn[arm[0]], turn[arm[1]] = swung @ turn[arm[0]], swung @ turn[arm[1]]
        place[arm[1]] = place[arm[0]] + turn[arm[0]] @ rest[0]
        hang(arm[2], turned(*getattr(pose, f"wrist_{s}")))
        leg = [f"{n}_{s}" for n in ("thigh", "shin", "foot", "toes")]
        rest = J[leg[1]] - J[leg[0]], J[leg[2]] - J[leg[1]]
        place[leg[0]] = place["pelvis"] + turn["pelvis"] @ (J[leg[0]] - J["pelvis"])
        flat, up = turned(0, 0, (1 if s == "L" else -1) * pose.outward[k]), turned(pose.heels[k])
        ball = J[leg[3]] + np.array(getattr(pose, f"foot_{s}"), float)
        goal = ball + flat @ up @ (J[leg[2]] - J[leg[3]])
        turn[leg[0]], turn[leg[1]] = limb(place[leg[0]], goal, *rest, bent_along(*rest, goal - place[leg[0]], turn["pelvis"]))
        place[leg[1]] = place[leg[0]] + turn[leg[0]] @ rest[0]
        place[leg[2]] = place[leg[1]] + turn[leg[1]] @ rest[1]
        turn[leg[2]] = _between(flat @ up, turn[leg[1]] @ turned(18), pose.limp)
        place[leg[3]] = place[leg[2]] + turn[leg[2]] @ (J[leg[3]] - J[leg[2]])
        turn[leg[3]] = _between(flat, turn[leg[2]], pose.limp)
    # THE COFFIN: on his back it follows the shoulders and, by a third, the hips, so that it does not swing like a part of his chest.
    rides = _between(turn["chest"], turn["pelvis"], 0.35) @ turned(*pose.rocked)
    at = place["chest"] + turn["chest"] @ (man.touch - J["chest"]) + rides @ (J["coffin"] - man.touch + np.array(pose.slid, float))
    turn["coffin"], place["coffin"] = _between(rides, turned(*pose.box[3:]), pose.free), at * (1 - pose.free) + np.array(pose.box[:3], float) * pose.free
    return {k: (turn[k], place[k]) for k in PARENT}


def _between(a, b, share):
    """A turn that lies between two, by the shortest way."""
    if share <= 0 or share >= 1:
        return b if share >= 1 else a
    way = a.T @ b
    angle = np.arccos(np.clip((np.trace(way) - 1) / 2, -1, 1))
    if angle < 1e-6:
        return a
    axis = np.array((way[2, 1] - way[1, 2], way[0, 2] - way[2, 0], way[1, 0] - way[0, 1])) / (2 * np.sin(angle))
    return a @ _about(axis, np.degrees(angle * share))


def _about(axis, degrees):
    """A turn about any axis."""
    axis, angle = np.asarray(axis, float) / np.linalg.norm(axis), np.radians(degrees)
    k = np.array(((0, -axis[2], axis[1]), (axis[2], 0, -axis[0]), (-axis[1], axis[0], 0)))
    return np.eye(3) + np.sin(angle) * k + (1 - np.cos(angle)) * k @ k


# the chains --------------------------------------------------------------------------------------------------------------


def off_his_parts(man, bones, p):
    """Pushes points out of the round parts of his body."""
    for a, b, r in man.round:
        start = bones[a][1]
        way = bones[b][1] - start
        near = start + np.clip((p - start) @ way / (way @ way), 0, 1)[:, None] * way
        off = p - near
        far = np.maximum(np.linalg.norm(off, axis=1), 1e-6)
        p += off / far[:, None] * np.maximum(r + 2.0 - far, 0)[:, None]


def _off_the_body(man, bones, p):
    """Pushes the links out of his body, out of the coffin and up from the floor."""
    off_his_parts(man, bones, p)
    turn, at = bones["coffin"]
    turn = turn @ man.turn
    q = (p - at) @ turn
    half = man.size / 2 + 2.4
    # the coffin is narrow at both ends: its half width at each place
    wide = np.interp(q[:, 1], (-man.size[1] / 2, man.size[1] * 0.24, man.size[1] / 2), (0.6, 1.0, 0.6)) * man.size[0] / 2 + 2.4
    deep = np.stack((wide - np.abs(q[:, 0]), half[1] - np.abs(q[:, 1]), half[2] - np.abs(q[:, 2])), 1)
    inner = (deep > 0).all(1)
    side = deep.argmin(1)
    for k in np.flatnonzero(inner):
        q[k, side[k]] += np.copysign(deep[k, side[k]], q[k, side[k]])
    p[inner] = (q @ turn.T + at)[inner]
    p[:, 2] = np.maximum(p[:, 2], 1.6)


def hang_chains(man, frames, rate, slips=None, repeats=False, steps=8, rounds=16):
    """The links' places for every picture of a movement: `frames` are the solved poses, `slips` how many links have run through his fists. A movement that repeats is run three times and its last round kept."""
    out = {}
    for which, s in enumerate(SIDES):
        rest = man.links[s]
        holds = [man.held[s] + (0 if slips is None else slips[k][which]) for k in range(len(frames))]
        long = np.linalg.norm(np.diff(rest, axis=0), axis=1)[:, None]
        spike = rest[0] - man.J["coffin"]
        ends = [(b["coffin"][1] + b["coffin"][0] @ spike, b[f"hand_{s}"][1] + b[f"hand_{s}"][0] @ man.fist[s]) for b in frames]
        p = rest.copy()
        q, kept, dt = p.copy(), [], 1 / (rate * steps)
        order = [0] * (2 * rate) + (list(range(len(frames) - 1)) * 3 if repeats else []) + list(range(len(frames)))
        before = order[0]
        for n, k in enumerate(order):
            for i in range(steps):
                t = (i + 1) / steps
                a, b = (x + (y - x) * t for x, y in zip(ends[before], ends[k], strict=True))
                at = holds[before] + (holds[k] - holds[before]) * t
                one = min(int(at), len(rest) - 2)
                part = at - one
                new = p + (p - q) * 0.985 + np.array((0, 0, -981.0)) * dt * dt
                p, q = new, p
                for r in range(rounds):
                    p[0] = a
                    p[one : one + 2] += b - (1 - part) * p[one] - part * p[one + 1]
                    for odd in (0, 1):
                        way = p[odd + 1 :: 2] - p[odd:-1:2]
                        far = np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-6)
                        push = way * (0.5 * (far - long[odd::2]) / far)
                        p[odd:-1:2] += push
                        p[odd + 1 :: 2] -= push
                    if r % 5 == 0:
                        _off_the_body(man, frames[k], p)
                p[0] = a
            before = k
            if n >= len(order) - len(frames):
                kept.append(p.copy())
        out[s] = np.array(kept)
    return out


def chain_bones(man, places, s):
    """One bone for every two links: how it is turned against how it was built, and where it is."""
    rest, out = man.links[s], []
    for k in range(0, len(rest) - 1, 2):
        last = min(k + 1, len(rest) - 1)
        a, b = rest[last] - rest[k], places[last] - places[k]
        out.append((f"chain_{s}_{k // 2 + 1}", (_shortest(a, b), (places[k] + places[last]) / 2), (rest[k] + rest[last]) / 2))
    return out


def _shortest(a, b):
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    v, c = np.cross(a, b), a @ b
    if c < -0.9999:
        return np.diag((1.0, -1.0, -1.0)) if abs(a[0]) > 0.9 else 2 * np.outer((1, 0, 0), (1, 0, 0)) - np.eye(3)
    k = np.array(((0, -v[2], v[1]), (v[2], 0, -v[0]), (-v[1], v[0], 0)))
    return np.eye(3) + k + k @ k / (1 + c)
