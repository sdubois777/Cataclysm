"""How the Nailer stands and moves, worked out in numbers: a tall lean dead man with nails in his shoulders and back and loose chains. No Blender in here.

He is posed like the Pallbearer (`bearer_rig.Pose`), only without a coffin. What is his own:
THE NAIL is one piece shown twice, at two bones. `nail_hand` is the one in his left fist, `nail_next` the one that stands in his right shoulder. When he has
thrown, `nail_hand` waits inside `nail_next`, where nobody can see that there are two; when he takes hold, it leaves with his fist, and `nail_next` begins
again deep inside him and works its way out of the wound. So he never runs out, and no piece has to be hidden or shown.
THE LOOSE ENDS of his chains (hip `T`, right wrist `R`, left wrist `L`) and the long rag of the cloth nailed over his face (`H`, at his left cheek) are
not posed: they swing for a whole movement, held off his body and on the floor.

Lengths are centimetres, the front is towards minus y, his left is plus x. No bone is turned at rest.
"""

from __future__ import annotations

import json
import pathlib

import bearer_rig as base
import numpy as np
from bearer_rig import SIDES, Pose
from moving import ease

ENDS = ("T", "R", "L", "H")
PARENT = {k: v for k, v in base.PARENT.items() if k != "coffin"} | {"nail_hand": "hand_L", "nail_next": "collar_R"}
#: How far a nail is drawn along its own axis before the fist may take it anywhere, and how deep the next one begins.
DRAWN, DEEP = 17.0, 45.0
#: How much of a nail stands out of the wound.
OUT = 41.0
#: How high the middle of a loose link lies on the floor.
LIES = 2.9
#: What is left of a loose end's speed after each of 240 steps a second: a short one that swung freely would stand out from him at every step.
AIR = {"T": 0.983, "R": 0.987, "L": 0.983, "H": 0.975}


class Man:
    """What the movements have to know of the body: joints, loose chain ends and where the two nails stand."""

    def __init__(self, folder):
        d = json.loads((pathlib.Path(folder) / "nailer_joints.json").read_text(encoding="utf-8"))
        self.J = {k: np.array(q, float) for k, q in d["joints"].items()}
        self.J["root"] = np.zeros(3)
        # the outermost points of every part, nails included, seen from its joint: what the floor may not cover
        hull = json.loads((pathlib.Path(folder) / "nailer_hull.json").read_text(encoding="utf-8"))
        self.hull = {k: np.array(q, float) - self.J[k] for k, q in hull["parts"].items()}
        # the skin round his neck and left shoulder, points and their outward way: what the rag slides over
        self.skin = {k: np.array(q, float) for k, q in hull["skin"].items()}
        self.links = {k: np.array(q["links"], float) for k, q in d["chains"].items()}
        self.on = {k: q["on"] for k, q in d["chains"].items()}
        self.round = [(a, b, float(r)) for a, b, r in d["round"]]
        self.fist = {s: np.array(d["fists"][s]) - self.J[f"hand_{s}"] for s in SIDES}
        self.nail = {k: (np.array(d["nail"][k]["head"]), np.array(d["nail"][k]["way"])) for k in ("hand", "next")}
        self.J["nail_hand"], self.J["nail_next"] = self.nail["hand"][0], self.nail["next"][0]
        # the turn that lays the nail of his hand upon the one in his shoulder
        self.swap = base._shortest(self.nail["hand"][1], self.nail["next"][1])
        # `bearer_rig.solve` carries a coffin along: his is a point nobody asks for
        self.J["coffin"], self.turn, self.touch = np.zeros(3), np.eye(3), (self.J["upperarm_L"] + self.J["upperarm_R"]) / 2


def solve(man, pose: Pose, throws=(), takes=(), t=0.0):
    """Every bone but the chains': name to (3x3, place). `throws` and `takes`: when a nail leaves his hand and when he takes hold of the next."""
    bones = base.solve(man, pose)
    del bones["coffin"]
    turn, at = bones["collar_R"]
    head, way = at + turn @ (man.J["nail_next"] - man.J["collar_R"]), turn @ man.nail["next"][1]
    since = min((t - k for k in takes if t >= k), default=9.0)
    # deep inside him it lies along his spine, or its point would stand out of his belly; as it rises it turns into the wound
    sunk, wound = 1 - float(ease(since / 0.42)), head + way * OUT
    inward = bones["pelvis"][1] - wound
    lay = base._between(np.eye(3), base._shortest(way, inward / np.linalg.norm(inward)), min(1.0, 1.6 * sunk))
    bones["nail_next"] = lay @ turn, wound + lay @ (way * (DEEP * sunk - OUT))
    hold = bones["hand_L"][0]
    grip = hold, bones["hand_L"][1] + hold @ (man.J["nail_hand"] - man.J["hand_L"])
    thrown, taken = max((k for k in throws if t >= k), default=None), max((k for k in takes if t >= k), default=None)
    waits = turn @ man.swap, head
    if thrown is not None and (taken is None or taken < thrown):
        bones["nail_hand"] = waits
    elif taken is not None and since < 0.24:
        share = float(ease((since - 0.05) / 0.19))
        out = waits[1] - way * DRAWN * float(ease(since / 0.10))
        bones["nail_hand"] = base._between(waits[0], grip[0], share), out * (1 - share) + grip[1] * share
    else:
        bones["nail_hand"] = grip
    return bones


#: How far the middle of the rag stays off his skin.
RAG = 1.3
#: How strongly each point of the rag is drawn back, in every step, to where the head would carry it: cloth bends, it does not dangle like a chain.
BENDS = np.array((0, 0.05, 0.025, 0.012, 0.006))[:, None]


def _off_his_skin(man, bones, p):
    """Pushes the rag's points out of the skin next to them."""
    at = np.concatenate([(q[:, :3] - man.J[k]) @ bones[k][0].T + bones[k][1] for k, q in man.skin.items()])
    out = np.concatenate([q[:, 3:] @ bones[k][0].T for k, q in man.skin.items()])
    for i in range(1, len(p)):
        far = np.linalg.norm(at - p[i], axis=1)
        near = np.argsort(far)[:3]
        if far[near[0]] < 9:
            way = out[near].mean(0)
            way /= max(np.linalg.norm(way), 1e-6)
            p[i] += way * max(0.0, RAG - float(((p[i] - at[near]) @ way).mean()))


def swing(man, frames, rate, repeats=False, floor=(0.0, 0.0), steps=8, rounds=14):
    """The loose links' places for every picture. `floor`: how fast the floor runs under him, so that a chain that lies on it is dragged."""
    out, drag = {}, np.array(floor, float)
    for end in ENDS:
        rest, bone = man.links[end], man.on[end]
        long = np.linalg.norm(np.diff(rest, axis=0), axis=1)[:, None]
        hooks = [b[bone][1] + b[bone][0] @ (rest[0] - man.J[bone]) for b in frames]
        p = rest + hooks[0] - rest[0]
        q, kept, dt = p.copy(), [], 1 / (rate * steps)
        order = [0] * (2 * rate if not repeats else 0) + (list(range(len(frames) - 1)) * max(3, round(3 * rate / len(frames))) if repeats else []) + list(range(len(frames)))
        before = order[0]
        for n, k in enumerate(order):
            for i in range(steps):
                hook = hooks[before] + (hooks[k] - hooks[before]) * (i + 1) / steps
                new = p + (p - q) * AIR[end] + np.array((0, 0, -981.0)) * dt * dt
                if end == "H":
                    turn, at = frames[k]["head"]
                    new += ((rest - man.J["head"]) @ turn.T + at - new) * BENDS
                p, q = new, p
                for r in range(rounds):
                    p[0] = hook
                    for odd in (0, 1):
                        way = p[odd + 1 :: 2] - p[odd:-1:2]
                        far = np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-6)
                        push = way * (0.5 * (far - long[odd::2]) / far)
                        p[odd:-1:2] += push
                        p[odd + 1 :: 2] -= push
                    if r % 5 == 0:
                        (_off_his_skin if end == "H" else base.off_his_parts)(man, frames[k], p)
                        p[:, 2] = np.maximum(p[:, 2], LIES)
                p[0] = hook
                lies = p[:, 2] < LIES + 0.4
                lies[0] = False
                q[lies, :2] += ((p[lies, :2] - drag * dt) - q[lies, :2]) * 0.22  # what lies on the floor is held by it
            before = k
            if n >= len(order) - len(frames):
                kept.append(p.copy())
        out[end] = np.array(kept)
    if repeats:  # the last round does not close by itself: what is left over is spread over the whole round
        for end, k in out.items():
            k = k - (k[-1] - k[0]) * np.linspace(0, 1, len(k))[:, None, None]
            hook, long = k[:, :1].copy(), np.linalg.norm(np.diff(man.links[end], axis=0), axis=1)[:, None]
            for _ in range(200):  # and every link gets its own length again
                k[:, :1] = hook
                for odd in (0, 1):
                    way = k[:, odd + 1 :: 2] - k[:, odd:-1:2]
                    far = np.maximum(np.linalg.norm(way, axis=2, keepdims=True), 1e-6)
                    push = way * (0.5 * (far - long[odd::2]) / far)
                    k[:, odd:-1:2] += push
                    k[:, odd + 1 :: 2] -= push
                k[..., 2] = np.maximum(k[..., 2], LIES)
            k[:, :1] = hook
            out[end] = k
    return out


def _bones(rest, places, end):
    """One bone for every two loose links, the last one for what is left (two or three): name, how it is turned and where it is, where it was at rest."""
    starts = range(0, len(rest) - 1, 2)
    for k in starts:
        last = len(rest) - 1 if k == starts[-1] else k + 1
        way = base._shortest(rest[last] - rest[k], places[last] - places[k])
        yield f"chain_{end}_{k // 2 + 1}", (way, places[k : last + 1].mean(0)), rest[k : last + 1].mean(0)


def bones_of(man, frames, chains):
    """The same pictures with the bones of the loose links. The first link of an end stays on him and has none."""
    for end in ENDS:
        for bones, places in zip(frames, chains[end], strict=True):
            bones.update({name: how for name, how, _ in _bones(man.links[end][1:], places[1:], end)})
    return frames


def chain_joints(man):
    """Where each chain bone is at rest."""
    return {name: middle for end in ENDS for name, _, middle in _bones(man.links[end][1:], man.links[end][1:], end)}
