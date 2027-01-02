"""The giant's movements: for each clip of the names page every bone's turn and place in every picture.

    python light_moves.py <folder> <clip> [<clip> ...]      writes <folder>/moves/<clip>.npz and prints its table of sliding

Needs `bones.json` and `body_0.npz` (light_build.py) in the folder. No Blender: numpy alone.

A clip is a function of time that gives a few figures (how far it has risen from creeping to upright, where the pelvis
is, how pelvis, chest and head are turned, where each hand and foot is and whether it carries). From them:

  1. the 22 large bones, the limbs by reaching for their hand's or foot's place (so a carrying one stays where it is);
  2. the pelvis is lowered where a carrying limb would otherwise not reach its place, and that lowering is smoothed;
  3. every corpse rides on its large bone, breathes out of step and is a little late; its head and free limbs, the
     fingers and the veils hang on bones of their own and follow late, each by another amount and delay.

`turn` and `place` of a bone are in the giant's own space (it looks toward -Y, its left is +X, the floor is Z = 0, cm):
a corner x that hangs on the bone lies at turn @ (x - at) + place. A walk stays on the spot: the floor runs backward
under it by `travel` cm a loop, and a carrying foot runs with the floor.
"""

import json
import sys
from pathlib import Path

import numpy as np

FPS = 30
#: name: (seconds, loops, blow in seconds or None, metres covered in one loop) -- deaths_boss_names.md, binding
CLIPS = {
    "Creep_Stand": (4.0, True, None, 0), "Creep_Walk": (1.6, True, None, 4.0), "Creep_Run": (0.8, True, None, 7.2),
    "Creep_Sweep_Right": (2.4, False, 1.5, 0), "Creep_Sweep_Left": (2.4, False, 1.5, 0), "Creep_Fall": (2.6, False, 2.0, 0),
    "Lie": (2.5, True, None, 0), "Lie_GetsUp": (1.0, False, None, 0),
    "Chest_Opens": (0.5, False, None, 0), "Chest_Held": (2.0, True, None, 0), "Chest_Closes": (0.6, False, None, 0),
    "Creep_ArmIn": (2.2, False, 1.1, 0), "Rises": (2.0, False, None, 0), "Up_Stand": (4.0, True, None, 0),
    "Up_Walk": (2.0, True, None, 4.0), "Up_Sweep_Right": (2.4, False, 1.5, 0), "Up_Sweep_Left": (2.4, False, 1.5, 0),
    "Up_Fall": (2.6, False, 2.0, 0), "Up_Throw": (2.0, False, 0.7, 0), "Up_ArmIn": (2.4, False, 1.1, 0),
    "Up_GoesDown": (0.5, False, None, 0), "Creep_GoesUp": (0.8, False, None, 0), "Up_BeatsSteps": (2.7, True, 2.0, 0),
    "Up_Roars": (2.9, False, None, 0), "Heap_GetsUp": (2.0, False, None, 0), "Dies": (2.0, False, None, 0),
}
BODY = None             # the body that is being played
STANCES = None          # the creeping and the upright stance of the body that is being played
LIMBS = {"arm_l": ("clavicle_l", "upperarm_l", "lowerarm_l", "hand_l"), "arm_r": ("clavicle_r", "upperarm_r", "lowerarm_r", "hand_r"),
         "leg_l": ("pelvis", "thigh_l", "calf_l", "foot_l"), "leg_r": ("pelvis", "thigh_r", "calf_r", "foot_r")}
SPINE = ("pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "head")
A = lambda *q: np.array(q, float)  # noqa: E731
#: the share of a limb's length that it gives only slowly when it is stretched
STRETCH = 0.05
FLOOR_CORPSE, FLOOR_LIMB = 15.0, 5.0     # how high the middle of a lying corpse and the end of a free limb stay above the floor


def unit(v):
    return np.asarray(v, float) / max(np.linalg.norm(v), 1e-9)


def about(axis, degrees):
    x, y, z = unit(axis)
    c, s = np.cos(np.radians(degrees)), np.sin(np.radians(degrees))
    return np.array(((c + x * x * (1 - c), x * y * (1 - c) - z * s, x * z * (1 - c) + y * s), (y * x * (1 - c) + z * s, c + y * y * (1 - c), y * z * (1 - c) - x * s),
                     (z * x * (1 - c) - y * s, z * y * (1 - c) + x * s, c + z * z * (1 - c))))


def arc(a, b):
    """The shortest turn that takes the direction a to b."""
    a, b = unit(a), unit(b)
    v, c = np.cross(a, b), float(a @ b)
    if c < -.9999:
        n = unit(np.cross(a, (1, 0, 0)) if abs(a[0]) < .9 else np.cross(a, (0, 1, 0)))
        return -np.eye(3) + 2 * np.outer(n, n)
    k = np.array(((0, -v[2], v[1]), (v[2], 0, -v[0]), (-v[1], v[0], 0)))
    return np.eye(3) + k + k @ k / (1 + c)


def between(a, b, t):
    """The turn a share t of the way from a to b."""
    d = a.T @ b
    angle = np.arccos(np.clip((np.trace(d) - 1) / 2, -1, 1))
    if angle < 1e-6:
        return a.copy()
    if angle > np.pi - 1e-4:                                       # half a turn: its axis from the symmetric part
        w, v = np.linalg.eigh((d + np.eye(3)) / 2)
        axis = v[:, np.argmax(w)]
    else:
        axis = A(d[2, 1] - d[1, 2], d[0, 2] - d[2, 0], d[1, 0] - d[0, 1]) / (2 * np.sin(angle))
    return a @ about(axis, np.degrees(angle) * t)


def turned(yaw=0.0, pitch=0.0, roll=0.0):
    """Degrees: yaw to its own left (seen from above, counter-clockwise), pitch forward (the head goes toward -Y), roll to its left."""
    return about((0, 0, 1), yaw) @ about((1, 0, 0), pitch) @ about((0, 1, 0), -roll)


def ease(s):
    s = np.clip(s, 0, 1)
    return s * s * s * (s * (6 * s - 15) + 10)


def key(t, *keys):
    """A figure over time from (time, value) or (time, value, how): between two keys it runs smoothly ('s', starts and
    stops softly), 'a' ever faster (a blow: it arrives at full speed), 'd' from full speed to rest (it settles)."""
    if t <= keys[0][0]:
        return np.asarray(keys[0][1], float)
    for a, b in zip(keys, keys[1:], strict=False):
        if t <= b[0]:
            s = (t - a[0]) / max(b[0] - a[0], 1e-9)
            how = b[2] if len(b) > 2 else "s"
            s = ease(s) if how == "s" else s ** 3 if how == "a" else 1 - (1 - s) ** 3 if how == "d" else s
            return np.asarray(a[1], float) * (1 - s) + np.asarray(b[1], float) * s
    return np.asarray(keys[-1][1], float)


def wave(p, at=0.0):
    """Minus one to one, once for each whole number of p, highest at p = at."""
    return np.cos(2 * np.pi * (p - at))


# the body ---------------------------------------------------------------------------------------------------------------
class Body:
    """The bones as they stand upright (their rest), and what the clips need to know of the skin on them."""

    def __init__(self, folder):
        saved = json.load(open(f"{folder}/bones.json"))
        self.bones = saved["bones"]
        self.sockets = {x["name"]: np.array(x["at"], float) for x in saved["sockets"]}
        self.names = [b["name"] for b in self.bones]
        self.index = {n: k for k, n in enumerate(self.names)}
        self.parent = np.array([self.index[b["parent"]] if b["parent"] else -1 for b in self.bones])
        self.at = np.array([b["at"] for b in self.bones], float)
        self.large = np.array([b["part"] is None for b in self.bones])
        body = np.load(f"{folder}/body_0.npz")
        main = body["bone"][np.arange(len(body["corners"])), body["weight"].argmax(1)]
        self.lever = np.zeros((len(self.bones), 3))                 # from a bone's joint to the middle of the skin it carries
        self.axes = {}                                              # the long and the thin way of that skin, for what comes to lie somewhere
        for k in range(len(self.bones)):
            mine = body["corners"][main == k]
            self.lever[k] = mine.mean(0) - self.at[k] if len(mine) else A(0, 0, -10)
            if len(mine) >= 10:
                ways = np.linalg.eigh(np.cov((mine - mine.mean(0)).T))[1]
                self.axes[k] = (ways[:, 2], ways[:, 0])
        self.head = body["corners"][np.isin(main, [self.index["head"], self.index["jaw"]])]      # the giant's own head with its jaw
        self.under = {}                                             # the skin that a hand or a foot carries, as its joint sees it
        for n in ("hand_l", "hand_r", "foot_l", "foot_r"):
            ids = [k for k in range(len(self.bones)) if self.below(k, self.index[n])]
            self.under[n] = body["corners"][np.isin(main, ids)] - self.at[self.index[n]]
        i = self.index
        self.rest = {n: self.at[i[n]] for n in self.names if self.large[i[n]]}
        self.seed = np.array([sum(ord(c) * (7 + j) for j, c in enumerate(n)) % 1000 / 1000 for n in self.names])

    def below(self, k, root):
        while k >= 0:
            if k == root:
                return True
            k = self.parent[k]
        return False

    def floor(self, joint, turn):
        """How high a hand's or a foot's joint stands when the skin it carries, turned so, touches the floor."""
        return float(-(self.under[joint] @ turn.T)[:, 2].min()) - 1.0


def reach(root, goal, first, second, pole):
    """Two bones from `root` to `goal`: their turns from rest, and where the end comes to lie (the goal, if it can be reached)."""
    l1, l2 = np.linalg.norm(first), np.linalg.norm(second)
    way = goal - root
    d, full = max(np.linalg.norm(way), abs(l1 - l2) + 1), l1 + l2
    soft = STRETCH * full                                            # the last of its length it gives only slowly: no knee snaps straight
    if d > full - soft:
        d = full - soft + soft * .6 * (1 - np.exp(-(d - (full - soft)) / (soft * .6)))
    way = unit(way)
    along = (l1 * l1 - l2 * l2 + d * d) / (2 * d)
    side = pole - way * (pole @ way)
    middle = root + way * along + unit(side) * np.sqrt(max(l1 * l1 - along * along, 0))
    end = root + way * d
    return arc(first, middle - root), arc(second, end - middle), middle, end


def base(body):
    """The two stances everything is made of: creeping (0) and upright (1, the bones' rest)."""
    r = body.rest
    stand = dict(pelvis=r["pelvis"].copy(), spine={n: np.eye(3) for n in SPINE}, pole={}, at={}, hand={}, ground={})
    creep = dict(pelvis=A(0, 112, 124), spine=dict(zip(SPINE, (turned(pitch=p) for p in (48, 57, 64, 62, 34, 8)), strict=True)), pole={}, at={}, hand={}, ground={})
    for s, e in (("l", 1), ("r", -1)):
        for limb, (a, b, c) in (("arm_" + s, ("upperarm_" + s, "lowerarm_" + s, "hand_" + s)), ("leg_" + s, ("thigh_" + s, "calf_" + s, "foot_" + s))):
            way = unit(r[c] - r[a])                                  # where its elbow or knee stands out from the line to its end, at rest
            stand["pole"][limb] = unit((r[b] - r[a]) - way * ((r[b] - r[a]) @ way))
        creep["pole"]["arm_" + s], creep["pole"]["leg_" + s] = unit(A(.9 * e, .35, .25)), unit(A(.6 * e, -.3, .75))
        stand["at"]["arm_" + s] = r["hand_" + s] - r["spine_03"]                       # a free hand is placed as the chest sees it
        stand["at"]["leg_" + s] = A(r["foot_" + s][0], r["foot_" + s][1], body.floor("foot_" + s, np.eye(3)))
        stand["hand"]["arm_" + s] = stand["hand"]["leg_" + s] = creep["hand"]["leg_" + s] = np.eye(3)
        axis = unit(r["hand_" + s] - r["lowerarm_" + s])
        flat = arc(axis, A(.12 * e, -1, -.32))                                         # the hand lies forward on the floor, its fingers ahead
        creep["hand"]["arm_" + s] = flat
        creep["at"]["arm_" + s] = A(150 * e, -92 - (12 if s == "r" else 0), body.floor("hand_" + s, flat))      # under its shoulder: room to step both ways
        creep["at"]["leg_" + s] = A(132 * e, 104 + (8 if s == "r" else 0), stand["at"]["leg_" + s][2])
    return creep, stand


def large(body, stances, q):
    """The large bones for one picture's figures `q`: name -> (turn, place), and where each limb's end came to lie."""
    creep, stand = stances
    u = float(q.get("up", 0.0))
    mix = lambda a, b: a * (1 - u) + b * u  # noqa: E731
    r, out = body.rest, {"root": (np.eye(3), np.zeros(3))}
    extra = {"pelvis": turned(*q.get("pelvis_turn", (0, 0, 0))), "chest": turned(*q.get("chest_turn", (0, 0, 0))), "head": turned(*q.get("head_turn", (0, 0, 0)))}
    share = {"pelvis": ("pelvis", "chest", 0), "spine_01": ("pelvis", "chest", 1 / 3), "spine_02": ("pelvis", "chest", 2 / 3), "spine_03": ("pelvis", "chest", 1),
             "neck_01": ("chest", "head", .5), "head": ("chest", "head", 1)}
    where = mix(creep["pelvis"], stand["pelvis"]) + np.asarray(q.get("pelvis", (0, 0, 0)), float)
    last = None
    for n in SPINE:
        a, b, t = share[n]
        turn = between(extra[a], extra[b], t) @ between(creep["spine"][n], stand["spine"][n], u)
        where = where if last is None else out[last][1] + out[last][0] @ (r[n] - r[last])
        out[n] = (turn, where)
        last = n
    out["jaw"] = (out["head"][0] @ about((1, 0, 0), -float(q.get("jaw", 0))), out["head"][1] + out["head"][0] @ (r["jaw"] - r["head"]))
    chest_turn, chest_at = out["spine_03"]
    ends = {}
    for limb, (start, upper, lower, end) in LIMBS.items():
        arm = limb.startswith("arm")
        figures = q.get(limb, {})
        if arm:
            shrug = about((0, 1, 0), -float(figures.get("shrug", 0)) * (1 if limb.endswith("l") else -1))
            out[start] = (chest_turn @ shrug, chest_at + chest_turn @ (r[start] - r["spine_03"]))
        turn, at = out[start]
        root = at + turn @ (r[upper] - r[start])
        carries = float(figures.get("ground", 1.0 - u if arm else 1.0))                # how much the floor holds it (a free hand goes with the chest)
        if True:
            low = creep["at"][limb] + np.asarray(figures.get("move", (0, 0, 0)), float) if arm else mix(creep["at"][limb], stand["at"][limb]) + np.asarray(figures.get("move", (0, 0, 0)), float)
            free = chest_at + chest_turn @ (stand["at"][limb] + np.asarray(figures.get("swing", (0, 0, 0)), float)) if arm else low
            goal = low * carries + free * (1 - carries)
        if "at" in figures:                                          # led to a place of its own, as much as `weight` says
            w = float(figures.get("weight", 1.0))
            goal = np.asarray(figures["at"], float) * w + goal * (1 - w)
        own = 1 - carries if arm else u                              # creeping, elbows and knees stand out as the floor sees it; upright, as the body does
        pole = unit(creep["pole"][limb] * (1 - own) + ((chest_turn if arm else out["pelvis"][0]) @ stand["pole"][limb]) * own + np.asarray(figures.get("pole", (0, 0, 0)), float))
        first, second, middle, finish = reach(root, goal, r[lower] - r[upper], r[end] - r[lower], pole)
        out[upper], out[lower] = (first, root), (second, middle)
        held = creep["hand"][limb] if arm else np.eye(3)
        loose = second if arm else np.eye(3)
        hand = between(loose, held, carries) if arm else np.eye(3)
        out[end] = (about((0, 0, 1), float(figures.get("yaw", 0))) @ hand @ turned(*figures.get("turn", (0, 0, 0))), finish)
        ends[limb] = (goal, finish)
    return out, ends


# clips ------------------------------------------------------------------------------------------------------------------
def step(p, phase, duty, stride, lift, side=0.0):
    """A hand or foot of a walk: where it is (forward, sideways, up) against its middle place, and whether it carries.
    While it carries it runs back with the floor; then it swings forward, starting and landing at the floor's speed."""
    tau = (p - phase) % 1.0
    if tau < duty:
        return A(0, -(stride * duty / 2 - stride * tau), 0), True
    s = (tau - duty) / (1 - duty)
    ahead = stride * duty / 2 - stride * tau + stride * ease(s)
    return A(side * np.sin(np.pi * s), -ahead, lift * np.sin(np.pi * s) ** 1.5), False


def creep_stand(t):
    p = t / 4.0
    return dict(up=0, pelvis=(9 * wave(p, .1), 2 * wave(p, .4), 4.5 * wave(2 * p, .15)), pelvis_turn=(1.5 * wave(p, .3), 2.0 * wave(2 * p, .2), 2.2 * wave(p, .1)),
                chest_turn=(4 * wave(p, .3), 3.5 * wave(2 * p, .05), -2.2 * wave(p, .2)), head_turn=(14 * wave(p, .45), -4 + 5 * wave(2 * p, .3), 4 * wave(p, .6)),
                jaw=4 + 4 * wave(2 * p, .1), carries=dict(arm_l=True, arm_r=True, leg_l=True, leg_r=True))


def creep_walk(t):
    seconds, stride = 1.6, 400.0
    p = t / seconds
    q = dict(up=0, carries={})
    for limb, phase, duty, lift in (("leg_l", 0.0, .5, 30), ("arm_l", .28, .6, 42), ("leg_r", .5, .5, 30), ("arm_r", .78, .6, 42)):
        move, on = step(p, phase, duty, stride, lift, side=(10 if limb.endswith("l") else -10))
        q[limb] = dict(move=move, ground=1.0)
        q["carries"][limb] = on
    q["pelvis"] = (7 * wave(p, .25), 0, -3 + 3 * wave(2 * p, .25))
    q["pelvis_turn"] = (-7 * wave(p, 0.0), 2.0 * wave(2 * p, .1), 3 * wave(p, .25))
    q["chest_turn"] = (-9 * wave(p, .28), 2.5 * wave(2 * p, .45), 3.5 * wave(p, .58))
    q["head_turn"] = (4 * wave(p, .4), -3 + 2.5 * wave(2 * p, .55), -2 * wave(p, .6))
    q["jaw"] = 4
    return q


def creep_run(t):
    seconds, stride = 0.8, 720.0
    p = t / seconds
    q = dict(up=0, carries={})
    for limb, phase, duty, lift in (("arm_r", 0.0, .30, 55), ("arm_l", .10, .30, 55), ("leg_l", .46, .25, 50), ("leg_r", .56, .25, 50)):
        move, on = step(p, phase, duty, stride, lift)
        q[limb] = dict(move=move, ground=1.0)
        q["carries"][limb] = on
    q["pelvis"] = (0, 6 * wave(p, .75), -4 - 12 * wave(p, .62))
    q["pelvis_turn"] = (3 * wave(p, .5), 9 * wave(p, .22), 2 * wave(p, .5))
    q["chest_turn"] = (-4 * wave(p, .05), 16 * wave(p, .20), -2 * wave(p, .05))
    q["head_turn"] = (0, -10 + 5 * wave(p, .30), 0)
    q["jaw"] = 8 + 4 * wave(p, .2)
    return q


def stride(t, start, end, a, b, lift):
    """A hand or foot that is set from a to b between `start` and `end`: its place, and whether it carries."""
    x = float(np.clip((t - start) / (end - start), 0, 1))
    return np.asarray(a, float) + (np.asarray(b, float) - a) * ease(x) + A(0, 0, lift * np.sin(np.pi * x) ** 1.5), not 0 < x < 1


def rising(t, seconds, gather, hands, feet, settle, sinks=11.0):
    """From creeping to upright. `gather`: until when it sinks and presses down; `hands`: when they leave the floor;
    `feet`: when the left and then the right foot step in under the body; `settle`: from when it is up and sways out.
    It comes up evenly over the whole time between, one shoulder ahead of the other, the head last."""
    x = float(np.clip((t - gather) / (settle - gather), 0, 1))
    up = .5 * x + .5 * float(ease(x))
    sink = sinks / 11 * float(key(t, (0, 0), (gather, 1), (gather + .35 * (settle - gather), 0)))
    over = float(key(t, (gather + .6 * (settle - gather), 0), (settle + .1 * (seconds - settle), 1), (seconds, 0)))      # it sways back as it arrives
    late = 1 - float(key(t, (gather + .45 * (settle - gather), 0), (settle + .6 * (seconds - settle), 1)))               # the head comes up last
    ahead = np.sin(np.pi * x) * (1 - .4 * x)
    q = dict(up=up, pelvis=(-9 * ahead, 0, -11 * sink), pelvis_turn=(5 * ahead, 5 * sink - 3 * over, 2 * ahead), chest_turn=(15 * ahead, 7 * sink - 8 * over, 5 * ahead),
             head_turn=(6 * ahead, 10 * sink + 30 * late * x - 6 * over, 0), jaw=4 + 10 * np.sin(np.pi * up), carries={})
    creep, stand = STANCES
    for limb, (start, end) in (("leg_l", feet[0]), ("leg_r", feet[1])):
        at, on = stride(t, start, end, creep["at"][limb], stand["at"][limb], 16)
        q[limb] = dict(at=at)
        q["carries"][limb] = on
    hold = 1 - float(key(t, (hands[0], 0), (hands[1], 1)))
    for limb in ("arm_l", "arm_r"):
        e = 1 if limb.endswith("l") else -1
        q[limb] = dict(ground=hold, shrug=10 * np.sin(np.pi * up), swing=(14 * e * np.sin(np.pi * up), -30 * np.sin(np.pi * up) + 18 * over, 0))
        q["carries"][limb] = t <= hands[0]
    return q


def up_stand(t):
    p = t / 4.0
    return dict(up=1, pelvis=(11 * wave(p, .1), 3 * wave(p, .3), -3 + 3.5 * wave(2 * p, .15)), pelvis_turn=(2.5 * wave(p, .2), 1.5 * wave(2 * p, .2), 2.4 * wave(p, .1)),
                chest_turn=(5 * wave(p, .35), 3.0 * wave(2 * p, .05), -2 * wave(p, .2)), head_turn=(15 * wave(p, .5), 4 * wave(2 * p, .3), 4 * wave(p, .65)),
                jaw=4 + 4 * wave(2 * p, .1), arm_l=dict(swing=(5 * wave(p, .4), 10 * wave(2 * p, .2), 0)), arm_r=dict(swing=(-5 * wave(p, .5), 10 * wave(2 * p, .35), 0)),
                carries=dict(leg_l=True, leg_r=True))


def up_walk(t):
    seconds, stride = 2.0, 400.0
    p = t / seconds
    q = dict(up=1, carries={})
    for limb, phase in (("leg_l", 0.0), ("leg_r", .5)):
        move, on = step(p, phase, .52, stride, 22)
        q[limb] = dict(move=move + A(0, 10 if limb == "leg_l" else -30, 0))              # it walks with each foot's middle place under its hip
        q["carries"][limb] = on
    q["pelvis"] = (13 * wave(p, .27), 0, 0)                                           # over the leg that carries
    q["pelvis_turn"] = (-13 * wave(p, 0.0), 3 + 1.5 * wave(2 * p, .1), 3.5 * wave(p, .27))
    q["chest_turn"] = (9 * wave(p, .06), 5 + 2.5 * wave(2 * p, .2), -2.5 * wave(p, .3))
    q["head_turn"] = (3 * wave(p, .2), 2 * wave(2 * p, .35), 0)
    q["jaw"] = 4
    q["arm_l"] = dict(swing=(0, -42 * wave(p, .56), 6 * wave(2 * p, .1)), shrug=3 * wave(p, .27))      # each arm swings against its leg, a little late
    q["arm_r"] = dict(swing=(0, -42 * wave(p, .06), 6 * wave(2 * p, .6)), shrug=-3 * wave(p, .27))
    return q


# poses, and clips made of poses -------------------------------------------------------------------------------------------
def whole(q):
    """Every figure of a pose written out, so that two poses can be mixed."""
    out = {k: np.asarray(q.get(k, 4.0 if k == "jaw" else 0.0 if k == "up" else (0, 0, 0)), float) for k in ("up", "pelvis", "pelvis_turn", "chest_turn", "head_turn", "jaw")}
    for limb in LIMBS:
        f = q.get(limb, {})
        g = {k: np.asarray(f.get(k, d), float) for k, d in (("move", (0, 0, 0)), ("swing", (0, 0, 0)), ("pole", (0, 0, 0)), ("turn", (0, 0, 0)), ("shrug", 0), ("yaw", 0))}
        g["ground"] = np.asarray(f.get("ground", 1 - float(out["up"]) if limb.startswith("arm") else 1.0), float)
        g["weight"] = np.asarray(f.get("weight", 1.0) if "at" in f else 0.0, float)
        if "at" in f:
            g["at"] = np.asarray(f["at"], float)
        out[limb] = g
    return out


def mixed(a, b, s):
    a, b = whole(a), whole(b)
    out = {}
    for k, v in a.items():
        if k in LIMBS:
            out[k] = {n: v[n] * (1 - s) + b[k][n] * s for n in v if n != "at"}
            p, r = v.get("at"), b[k].get("at")
            if p is not None or r is not None:
                out[k]["at"] = p if r is None else r if p is None else p * (1 - s) + r * s
        else:
            out[k] = v * (1 - s) + b[k] * s
    return out


def track(t, *keys):
    """The pose at t out of (time, pose) or (time, pose, how); `how` as in `key`, and 'l' evenly."""
    if t <= keys[0][0]:
        return whole(keys[0][1])
    for a, b in zip(keys, keys[1:], strict=False):
        if t <= b[0]:
            x = (t - a[0]) / max(b[0] - a[0], 1e-9)
            how = b[2] if len(b) > 2 else "s"
            return mixed(a[1], b[1], float(ease(x)) if how == "s" else x ** 3 if how == "a" else 1 - (1 - x) ** 3 if how == "d" else x)
    return whole(keys[-1][1])


def flow(t, *keys):
    """As `track`, but it runs through its keys without stopping at them; it rests only at the first and the last."""
    times, poses = [k[0] for k in keys], [whole(k[1]) for k in keys]
    if t <= times[0] or t >= times[-1]:
        return poses[0 if t <= times[0] else -1]
    i = max(j for j in range(len(times) - 1) if times[j] <= t)
    h = times[i + 1] - times[i]
    x = (t - times[i]) / h
    share = {i: 2 * x ** 3 - 3 * x ** 2 + 1, i + 1: -2 * x ** 3 + 3 * x ** 2}
    if i > 0:                                                        # the speed at a key: from the key before it to the one after it
        d = h * (x ** 3 - 2 * x ** 2 + x) / (times[i + 1] - times[i - 1])
        share[i + 1], share[i - 1] = share[i + 1] + d, -d
    if i + 2 < len(times):
        d = h * (x ** 3 - x ** 2) / (times[i + 2] - times[i])
        share[i + 2], share[i] = d, share[i] - d
    out = {}
    for k, v in poses[i].items():
        if k in LIMBS:
            out[k] = {n: sum(poses[j][k][n] * w for j, w in share.items()) for n in v if n != "at"}
            have = [(poses[j][k]["at"], w) for j, w in share.items() if "at" in poses[j][k]]
            if have:
                out[k]["at"] = sum(p * w for p, w in have) / sum(w for _, w in have) if abs(sum(w for _, w in have)) > .2 else poses[i + (x > .5)][k].get("at", have[0][0])
        else:
            out[k] = sum(poses[j][k] * w for j, w in share.items())
    return out


def feet(which, **more):
    """Both feet held at the places of the creeping (0) or the upright (1) stance, whatever the body does."""
    at = STANCES[which]["at"]
    return dict(leg_l=dict(at=at["leg_l"], **more), leg_r=dict(at=at["leg_r"], **more))


def during(t, *spans):
    return any(a <= t <= b for a, b in spans)


LIE_Z = 103.0


def lie():
    """Flat on its front, the arms ahead and wide, the legs behind. Both Falls end in it, Lie holds it."""
    return dict(up=0, pelvis=(0, -52, LIE_Z - 124), pelvis_turn=(0, 36, 0), chest_turn=(0, 27, 0), head_turn=(0, 34, 0), jaw=12,
                arm_l=dict(move=(45, -225, 0), ground=1.0), arm_r=dict(move=(-40, -215, 0), ground=1.0),
                leg_l=dict(at=(98, 236, 17), turn=(0, 172, 0)), leg_r=dict(at=(-106, 228, 17), turn=(0, 168, 0)))        # the backs of the feet on the floor, the toes behind


def added(q, **more):
    """A pose with figures added to it: numbers are added, a limb's figures are laid over its own."""
    out = whole(q)
    for k, v in more.items():
        if k in LIMBS:
            out[k] = out[k] | {n: np.asarray(x, float) for n, x in v.items()}
        else:
            out[k] = out[k] + np.asarray(v, float)
    return out


def sweep(t, side, upright):
    """One arm is drawn out and back on its own side, then goes round the front in a half circle, low over the floor.
    side -1: the right arm, from its right to its left. It passes straight ahead at 1.5 s, at its fastest."""
    arm, far = ("arm_r", "arm_l") if side < 0 else ("arm_l", "arm_r")
    creep = STANCES[0]["at"][arm]
    def angle(t):
        """Drawn back until 1.0 s; then ever faster round to straight ahead at 1.5 s; spent at 1.9 s."""
        if t <= 1.0:
            return float(key(t, (0, 55), (.9, 104), (1.0, 108)))
        return 108 * (1 - ((t - 1.0) / .5) ** 2) if t <= 1.5 else -86 * (1 - (1 - min((t - 1.5) / .4, 1)) ** 2)
    phi = angle(t)
    round_ = float(np.clip(1 - abs(phi) / 100, 0, 1)) ** .7 if 1.0 < t else 0.0          # 1 while it passes the front
    round_ *= 1 - float(key(t, (1.9, 0), (2.3, 1)))
    far_out = float(key(t, (0, 182), (1.0, 255))) + (125 if upright else 85) * round_
    high = float(key(t, (0, creep[2]), (.5, 185 if upright else 170), (1.0, 190 if upright else 150))) - (105 if upright else 68) * round_
    weight = float(key(t, (.05, 0), (.5, 1), (1.9, 1), (2.4, 0)))
    at = A(side * far_out * np.sin(np.radians(phi)), -far_out * np.cos(np.radians(phi)), high)
    twist = float(key(t, (.1, 0), (.95, 1))) if t <= .95 else angle(t + .05) / 108 if t <= 1.85 else -86 / 108 * (1 - float(key(t, (1.85, 0), (2.4, 1))))
    lean = float(key(t, (.5, 0), (1.3, 1), (1.65, 1), (2.35, 0)))
    yaws = (50, 17, 22, 16) if upright else (22, 8, 12, 9)           # chest and pelvis turn with the arm, the pelvis goes to its side, the head turns less
    deep = (38, 14, 34, 40) if upright else (11, 4, 7, 16)           # chest and pelvis bend forward, the pelvis goes down and ahead
    q = dict(up=1.0 if upright else 0.0, pelvis=(side * yaws[2] * twist, -deep[3] * lean, -deep[2] * lean), pelvis_turn=(side * yaws[1] * twist, deep[1] * lean, -side * 3 * twist),
             chest_turn=(side * yaws[0] * twist, deep[0] * lean, -side * 8 * twist), head_turn=(side * yaws[3] * twist, (14 if upright else 2) * lean, 0), jaw=4 + 14 * round_)
    q[arm] = dict(at=at, weight=weight, shrug=14 * weight, **({} if upright else {"ground": 1 - weight}))
    if upright:
        q[far] = dict(swing=(-side * 22 * round_, -42 * twist, 16 * round_))
    still = t < .05 or t >= 2.4
    q["carries"] = {"leg_l": True, "leg_r": True} | ({} if upright else {far: True, arm: still})
    return q


def arm_grows(arm, far=58.0):
    """At the end of the sweep the arm grows longer: its corpses only hold each other's hands, and each one is flung
    out along the arm as far as the next lets it, the last ones farthest, each at its own moment."""
    end, before = LIMBS[arm][3], LIMBS[arm][2]

    def own(body, k, turn, place, times):
        p = body.names[body.parent[k]]
        if p not in (end, before):
            return
        along = place[:, body.index[end]] - place[:, body.index[before]]
        along = along / np.maximum(np.linalg.norm(along, axis=1, keepdims=True), 1e-9)
        late = .05 * body.seed[k]
        out = np.array([float(key(t, (1.2 + late, 0), (1.5 + late, 1, "a"), (1.62 + late, .9), (2.2 + late, 0))) for t in times])
        reach = (far * (.45 + .55 * ((body.seed[k] * 19) % 1)) if p == end else .22 * far * (.5 + body.seed[k]))
        place[:, k] += along * (reach * out)[:, None]
    return own


def fall(t, upright):
    """It rears up (or leans back), hangs, and throws itself flat on its front. The chest meets the floor at 2.0 s."""
    flat = lie()
    if upright:
        start = dict(up=1) | feet(1)
        reared = added(start, pelvis=(0, 10, 4), pelvis_turn=(0, -5, 0), chest_turn=(0, -15, 0), head_turn=(0, -22, 0), jaw=14,
                       arm_l=dict(swing=(50, -30, 330), shrug=16), arm_r=dict(swing=(-50, -30, 320), shrug=16))
    else:
        start = dict(up=0) | feet(0)
        reared = added(dict(up=.78) | feet(0), pelvis=(0, 20, 6), pelvis_turn=(0, -6, 0), chest_turn=(0, -16, 0), head_turn=(0, -22, 0), jaw=14,
                       arm_l=dict(swing=(55, -30, 330), shrug=16, ground=0), arm_r=dict(swing=(-55, -30, 320), shrug=16, ground=0))
    hung = added(reared, pelvis=(0, -14, 3), chest_turn=(0, 7, 0), head_turn=(0, 6, 0))
    bounce = added(flat, pelvis=(0, 0, 7), chest_turn=(0, -3, 0), head_turn=(0, -9, 0))
    def at(t):
        return track(t, (0.0, start), (1.25, reared), (1.58, hung), (2.0, flat, "a"), (2.14, bounce, "d"), (2.45, flat), (2.6, flat))
    q = at(t)
    if t > 1.58:                                                     # the pelvis meets the floor first, the chest at 2.0 s, the head and the hands after it
        early, late, later = at(t + .05), at(t - .04), at(t - .08)
        q = q | {"pelvis": early["pelvis"], "pelvis_turn": early["pelvis_turn"], "leg_l": early["leg_l"], "leg_r": early["leg_r"], "head_turn": later["head_turn"], "jaw": later["jaw"],
                 "arm_l": late["arm_l"], "arm_r": later["arm_r"]}
    q["carries"] = {"leg_l": t <= 1.58, "leg_r": t <= 1.58} | ({} if upright else {"arm_l": t <= .12, "arm_r": t <= .12})
    for limb in ("leg_l", "leg_r"):
        if t <= 1.58:                                                # the feet stand until it lets itself go
            q[limb] = q[limb] | {"at": np.asarray(start[limb]["at"], float), "turn": np.zeros(3)}
        else:                                                        # then they roll over their toes and slip out behind
            q[limb] = q[limb] | {"at": q[limb]["at"] + A(0, 0, 50 * np.sin(np.pi * np.clip((t - 1.58) / .40, 0, 1)) ** 1.3)}
    return q


def lies(t):
    p = t / 2.5
    q = added(lie(), pelvis=(0, 0, 2.5 * wave(p, .2)), pelvis_turn=(1.5 * wave(p, .4), 0, 1.5 * wave(p, .1)), chest_turn=(2 * wave(p, .5), -2.5 * wave(p, .25), -1.5 * wave(p, .6)),
              head_turn=(11 * wave(p, .55), -5 * wave(2 * p, .3), 3 * wave(p, .8)), jaw=5 * wave(2 * p, .1))
    q["carries"] = {}
    return q


def gets_up(t):
    """From lying to creeping: the hands come in under the shoulders, it presses itself up, the feet step in."""
    flat, creep = whole(lie()), STANCES[0]
    q = track(t, (0.0, flat), (.16, added(flat, pelvis=(0, 0, -3), head_turn=(0, -10, 0))), (.86, added({}, pelvis=(0, 0, 7), chest_turn=(0, -5, 0))), (1.0, {}))
    q["carries"] = {}
    for limb, (a, b) in (("arm_l", (.0, .3)), ("arm_r", (.12, .42)), ("leg_l", (.34, .64)), ("leg_r", (.52, .82))):
        arm = limb.startswith("arm")
        lying = creep["at"][limb] + flat[limb]["move"] if arm else flat[limb]["at"]
        at, on = stride(t, a, b, lying, creep["at"][limb], 26)
        x = float(np.clip((t - a) / (b - a), 0, 1))
        q[limb] = q[limb] | {"at": at, "weight": np.asarray(1.0), "move": np.zeros(3), "turn": flat[limb]["turn"] * (1 - ease(x))} | ({"ground": np.asarray(1.0)} if arm else {})
        q["carries"][limb] = t >= b
    return q


def goes_down(t):
    """From upright down on all arms in half a second: it lets itself drop forward, the hands catch it, the feet step out."""
    creep, stand = STANCES
    q = flow(t, (0.0, dict(up=1)), (.40, added({}, pelvis=(0, 0, -7), chest_turn=(0, 4, 0), head_turn=(0, 7, 0))), (.5, {}))
    q["up"] = np.clip(q["up"], 0, 1)
    q["carries"] = {}
    for limb, (a, b) in (("leg_l", (.03, .27)), ("leg_r", (.2, .44))):
        at, on = stride(t, a, b, stand["at"][limb], creep["at"][limb], 14)
        q[limb] = q[limb] | {"at": at, "weight": np.asarray(1.0)}
        q["carries"][limb] = on
    for limb in ("arm_l", "arm_r"):
        q[limb]["ground"] = np.asarray(float(key(t, (.08, 0), (.40, 1))))
        q["carries"][limb] = t >= .40
    return q


def throw(t):
    """The left hand reaches across into the right shoulder, tears one whole corpse out of it and throws it overhand.
    It leaves the hand at 0.7 s."""
    k = BODY.index[THROWN]
    corpse = BODY.at[k] + BODY.lever[k]
    grip = corpse - unit(corpse - BODY.rest["upperarm_l"]) * np.linalg.norm(BODY.lever[BODY.index["hand_l"]]) * .55      # the hand closes round the corpse in the shoulder
    held = dict(at=grip, weight=1.0, shrug=12)
    q = flow(t, (0.0, dict(up=1)),
              (.30, added(dict(up=1), pelvis=(-8, 0, -4), pelvis_turn=(-8, 2, 0), chest_turn=(-24, 6, -5), head_turn=(-26, 6, 0), jaw=6, arm_l=held, arm_r=dict(shrug=14, swing=(20, -20, 10)))),
              (.40, added(dict(up=1), pelvis=(-6, 2, -6), pelvis_turn=(-6, 0, 0), chest_turn=(-16, 2, -4), head_turn=(-20, 4, 0), jaw=12, arm_l=dict(at=grip + A(30, -40, 10), weight=1.0, shrug=14),
                          arm_r=dict(shrug=4, swing=(-10, 25, 0)))),
              (.52, added(dict(up=1), pelvis=(6, 14, -2), pelvis_turn=(6, -5, 0), chest_turn=(15, -16, 5), head_turn=(4, -6, 0), jaw=16, arm_l=dict(swing=(60, 150, 320), shrug=18, pole=(1.5, .6, 1.0)),
                          arm_r=dict(swing=(-20, -50, 20)))),
              (.70, added(dict(up=1), pelvis=(0, -16, -5), pelvis_turn=(-3, 6, 0), chest_turn=(-5, 10, -2), head_turn=(-2, 8, 0), jaw=18, arm_l=dict(swing=(10, -170, 365), shrug=20, pole=(1.5, .6, 1.0)),
                          arm_r=dict(swing=(-30, 50, 10)))),
              (.82, added(dict(up=1), pelvis=(-3, -26, -12), pelvis_turn=(-7, 11, 0), chest_turn=(-13, 26, -4), head_turn=(-5, 14, 0), jaw=16, arm_l=dict(swing=(-25, -280, 270), shrug=16, pole=(1.5, .6, 1.0)),
                          arm_r=dict(swing=(-36, 75, 14)))),
              (1.05, added(dict(up=1), pelvis=(-8, -34, -20), pelvis_turn=(-12, 14, 0), chest_turn=(-24, 40, -6), head_turn=(-8, 20, 0), jaw=10, arm_l=dict(swing=(-80, -230, 90), shrug=8, pole=(1.0, .4, .6)),
                          arm_r=dict(swing=(-40, 90, 20)))),
              (1.4, added(dict(up=1), pelvis=(-3, -10, -6), pelvis_turn=(-4, 4, 0), chest_turn=(-9, 12, -2), head_turn=(-3, 6, 0), arm_l=dict(swing=(-30, -30, 0)), arm_r=dict(swing=(-10, 20, 0)))),
              (2.0, dict(up=1)))
    q["carries"] = {"leg_l": True, "leg_r": True}
    return q


THROWN = "c_arm_r_6"      # the bone of the corpse arm_R_6


def torn_out(body, k, turn, place, times):
    """The corpse of the right shoulder goes with the left hand from the grip to the throw, is gone while the thrown
    model flies, and another one pushes out into its place at the end."""
    if body.names[k] != THROWN:
        return
    hand = body.index["hand_l"]
    in_hand = place[:, hand] + np.einsum("fij,j->fi", turn[:, hand], body.lever[hand] * .55)
    for f, t in enumerate(times):
        if t < .30:
            continue
        if t <= .70:
            w = float(key(t, (.30, 0), (.40, 1)))
            mid = place[f, k] + turn[f, k] @ body.lever[k]
            place[f, k] += (in_hand[f] - mid) * w
            turn[f, k] = between(turn[f, k], turn[f, hand], w)
        else:
            size = float(key(t, (1.45, 0), (1.95, 1)))
            turn[f, k] = turn[f, k] * max(size, 1e-3)               # so small that nothing is seen of it


def arm_in(t, upright):
    """The right arm is lifted, driven into the ground before it as far as the elbow (1.1 s), and pulled out again."""
    creep, stand = STANCES
    into = A(-78, -200 if upright else -215, -124)
    up = 1.0 if upright else 0.0
    rest = dict(up=up)
    brace = dict(at=A(165, -175, creep["at"]["arm_l"][2]), weight=1.0, ground=1.0) if upright else {}
    bend = (dict(pelvis=(-14, -70, -128), pelvis_turn=(-10, 30, -4), chest_turn=(-18, 92, -14), head_turn=(-6, 40, 0)) if upright
            else dict(pelvis=(-8, -24, -46), pelvis_turn=(-6, 8, 0), chest_turn=(-14, 27, -12), head_turn=(-6, 10, 0)))
    half = {k: tuple(np.asarray(v) * .55) for k, v in bend.items()}
    end = CLIPS["Up_ArmIn" if upright else "Creep_ArmIn"][0]
    up_arm = dict(arm_l=dict(swing=(20, -40, 30))) if upright else {}
    lifted = added(rest, pelvis=(12, 8, 4), pelvis_turn=(8, -3, 0), chest_turn=(20, -9, 8), head_turn=(8, -6, 0), jaw=8, **up_arm)
    knee = dict(leg_r=dict(pole=(-.4, -1.3, -1.1))) if upright else {}           # upright it goes down on its right knee
    driven = added(rest, jaw=16, **bend, **knee)
    pulls = added(rest, jaw=12, **half, **knee)
    free = added(rest, pelvis=(10, 6, 0), chest_turn=(10, -6, 5), head_turn=(0, -4, 0), jaw=6)
    q = flow(t, (0.0, rest), (.74, lifted), (1.16, driven), (1.3, added(driven, pelvis=(0, 0, 6), chest_turn=(0, -4, 0))), (1.55, pulls), (1.74, added(driven, pelvis=(0, 0, 3))),
             (end - .36, free), (end, rest))
    home = creep["at"]["arm_r"] if not upright else None
    high, out = A(-175, -10, 520 if upright else 390), A(-150, -150, 150 if upright else 120)
    if t <= 1.1:
        at = key(t, (0.0, home if home is not None else high), (.74, high), (1.1, into, "a"))
        weight = float(key(t, (.03, 0), (.4, 1)))
    else:
        at = key(t, (1.1, into), (1.3, into + A(0, 0, 3)), (1.55, into + A(4, 6, 22)), (1.74, into + A(0, 0, 8)), (end - .36, out), (end, home if home is not None else out))
        weight = float(key(t, (end - .36, 1), (end, 0)))
    q["arm_r"] = q["arm_r"] | {"at": at, "weight": np.asarray(weight), "ground": np.asarray(0.0 if upright else 1 - weight), "shrug": np.asarray(20 * weight * float(key(t, (.74, 1), (1.1, -.3)))),
                           "pole": A(-2.0, 1.3, .5) * weight}                 # its elbow stays out to its right and behind the hand
    if upright:                                                      # it catches itself on its left hand while the arm is in the ground
        back = float(key(t, (1.78, 0), (2.2, 1)))
        q["arm_l"] = q["arm_l"] | {"at": np.asarray(brace["at"], float), "weight": np.asarray(float(key(t, (.78, 0), (1.08, 1))) * (1 - back)),
                                   "ground": np.asarray(float(key(t, (.9, 0), (1.08, 1))) * (1 - back))}
    q["carries"] = {"leg_l": True, "leg_r": True} | ({"arm_l": during(t, (1.08, 1.78))} if upright else {"arm_l": True, "arm_r": t <= .03 or t >= end})
    return q


def beats(t):
    """Both arms go up over the head and come down together on the steps before it, once a loop (2.0 s)."""
    rest = dict(up=1)
    low = added(rest, pelvis=(0, -10, -14), pelvis_turn=(0, 10, 0), chest_turn=(0, 26, 0), head_turn=(0, 10, 0), jaw=8, arm_l=dict(swing=(0, -150, 60), shrug=6), arm_r=dict(swing=(0, -150, 70), shrug=6))
    high = added(rest, pelvis=(0, 12, 5), pelvis_turn=(0, -6, 0), chest_turn=(0, -17, 0), head_turn=(0, -20, 0), jaw=14, arm_l=dict(swing=(45, -20, 335), shrug=18), arm_r=dict(swing=(-45, -20, 325), shrug=18))
    hung = added(high, pelvis=(0, -8, 3), chest_turn=(0, 5, 0))
    down = added(rest, pelvis=(0, -46, -70), pelvis_turn=(0, 22, 0), chest_turn=(0, 62, 0), head_turn=(0, 34, 0), jaw=18,
                 arm_l=dict(at=A(78, -268, 80), weight=1.0, shrug=-4), arm_r=dict(at=A(-82, -264, 80), weight=1.0, shrug=-4))
    q = track(t, (0.0, low), (1.3, high), (1.62, hung), (2.0, down, "a"), (2.16, added(down, pelvis=(0, 0, 8), chest_turn=(0, -4, 0)), "d"), (2.7, low))
    q["carries"] = {"leg_l": True, "leg_r": True}
    return q


def roars(t):
    """It gathers itself, throws the chest out and the head back, the jaw wide, the arms out and back, and shakes."""
    rest = dict(up=1)
    gather = added(rest, pelvis=(0, -12, -22), pelvis_turn=(0, 10, 0), chest_turn=(0, 24, 0), head_turn=(0, 26, 0), jaw=-2, arm_l=dict(swing=(-30, -60, 40), shrug=10), arm_r=dict(swing=(30, -60, 40), shrug=10))
    out = added(rest, pelvis=(0, 8, 4), pelvis_turn=(0, -6, 0), chest_turn=(0, -16, 0), head_turn=(0, -26, 0), jaw=32, arm_l=dict(swing=(70, 70, 40), shrug=-6), arm_r=dict(swing=(-70, 70, 40), shrug=-6))
    lean = added(rest, pelvis=(0, -14, -6), pelvis_turn=(0, 4, 0), chest_turn=(0, 10, 0), head_turn=(0, -8, 0), jaw=34, arm_l=dict(swing=(90, 40, 20)), arm_r=dict(swing=(-90, 40, 20)))
    q = flow(t, (0.0, rest), (.7, gather), (1.08, out), (1.65, lean), (2.2, added(lean, head_turn=(0, 6, 0), jaw=-12)), (2.9, rest))
    shake = float(key(t, (1.0, 0), (1.25, 1), (2.0, 1), (2.35, 0)))
    q["head_turn"] = q["head_turn"] + A(6 * np.sin(2 * np.pi * 3.0 * t), 0, 2.5 * np.sin(2 * np.pi * 3.0 * t + 1)) * shake
    q["chest_turn"] = q["chest_turn"] + A(2.2 * np.sin(2 * np.pi * 3.0 * t + 2), 0, 0) * shake
    q["jaw"] = q["jaw"] + 3 * np.sin(2 * np.pi * 6.0 * t) * shake
    q["carries"] = {"leg_l": True, "leg_r": True}
    return q


def heap(flat=0.0):
    """A still heap: the body folded down on itself, the head under, hands and feet drawn in. `flat` 1: spread out lower (what is left when it dies)."""
    foot = STANCES[1]["at"]["leg_l"][2]
    return dict(up=0, pelvis=(6 * flat, -35, -52 - 18 * flat), pelvis_turn=(0, 10 + 12 * flat, 4 + 10 * flat), chest_turn=(8, 34, 6 + 12 * flat), head_turn=(14, 62, 10 + 14 * flat), jaw=0,
                arm_l=dict(move=(-70 + 60 * flat, 34 - 50 * flat, 0), ground=1.0, pole=(2.0, .5, -.3)), arm_r=dict(move=(66 - 50 * flat, 44 - 70 * flat, 0), ground=1.0, pole=(-2.0, .5, -.3)),
                leg_l=dict(at=(182, 150 + 40 * flat, foot), pole=(2.0, -.2, .3)), leg_r=dict(at=(-178, 162 + 40 * flat, foot), pole=(-2.0, -.2, .3)))


def from_heap(t):
    """The heap lies still, then unfolds: the hands come out and take the floor, the chest comes up, the feet step out, the head last."""
    still, creep = whole(heap()), STANCES[0]
    q = track(t, (0.0, still), (.2, still), (1.05, added({}, pelvis=(0, -14, -22), chest_turn=(3, 10, 2), head_turn=(8, 40, 4))), (1.78, added({}, pelvis=(0, 0, 6), chest_turn=(0, -4, 0), head_turn=(0, -6, 0))),
              (2.0, {}))
    q["carries"] = {}
    for limb, (a, b) in (("arm_l", (.3, .72)), ("arm_r", (.55, .97)), ("leg_l", (1.0, 1.36)), ("leg_r", (1.28, 1.64))):
        arm = limb.startswith("arm")
        lying = creep["at"][limb] + still[limb]["move"] if arm else still[limb]["at"]
        at, on = stride(t, a, b, lying, creep["at"][limb], 24)
        x = float(np.clip((t - a) / (b - a), 0, 1))
        q[limb] = q[limb] | {"at": at, "weight": np.asarray(1.0), "move": np.zeros(3), "pole": still[limb]["pole"] * (1 - ease(x))} | ({"ground": np.asarray(1.0)} if arm else {})
        q["carries"][limb] = on
    return q


def slumped(body, k, turn, place, times):
    """In the heap the corpses hang down and out of their places; as it gets up each one is drawn back into its place, at its own moment."""
    p = body.parent[k]
    if not body.large[p]:
        return
    begin = .25 + .95 * ((body.seed[k] * 31) % 1)
    loose = np.array([1 - float(key(t, (begin, 0), (begin + .5, 1))) for t in times])
    low = place[:, k, 2] + np.einsum("fij,j->fi", turn[:, p], body.lever[k])[:, 2]
    away = np.einsum("fij,j->fi", turn[:, p], unit(A(body.lever[k][0], body.lever[k][1], 0) + A(0, 1e-3, 0)))
    place[:, k] += away * (16 * body.seed[k] * loose)[:, None]
    place[:, k, 2] -= np.minimum((18 + 40 * body.seed[k]) * loose, np.maximum(low - FLOOR_CORPSE, 0))


def chest(t, part):
    """The hole in the chest opens, stays open, closes. Only the chest, the neck and the arms round the hole move."""
    open_ = chest_open(t, part)
    return dict(up=1, chest_turn=(0, -5 * open_, 0), head_turn=(0, -11 * open_, 0), jaw=4 + 9 * open_, carries={"leg_l": True, "leg_r": True})


def chest_open(t, part):
    return float(key(t, (0, 0), (.5, 1))) if part == "opens" else float(key(t, (0, 1), (.6, 0))) if part == "closes" else 1 + .07 * wave(t / 2.0, .25)


def round_the_hole(part):
    """The arms round the hole fold outward and the corpses of its rim lean away from it, each a little after the other."""
    def own(body, k, turn, place, times):
        name, p = body.names[k], body.parent[k]
        rim = name.startswith("c_rim_") and body.large[p]
        arm = name.startswith("hole_") or (body.names[p].startswith("c_rim_") and not name.endswith("_head"))
        if not rim and not arm:
            return
        late = .12 * body.seed[k] if part != "held" else 0.0
        wide = np.array([chest_open(max(t - late, 0) if part == "opens" else min(t + late, .6) if part == "closes" else t + 2 * body.seed[k], part) for t in times])
        away = (body.at[k] + body.lever[k]) - body.sockets["chest_light"]
        away = unit(A(away[0], 0, away[2]) + A(1e-3, 0, 0))
        if rim:
            place[:, k] += np.einsum("fij,j->fi", turn[:, p], away + A(0, -.5, 0)) * (9 * wide)[:, None]
        else:
            axis = unit(np.cross(unit(body.lever[k]), away) + A(0, 1e-3, 0))
            for f in range(len(times)):
                turn[f, k] = turn[f, k] @ about(axis, (52 if name.startswith("hole_") else 26) * (.7 + .6 * body.seed[k]) * wide[f])
    return own


def dies(t):
    """Nobody holds anybody any more: the knees give, what is left of the body folds down where it stood. What becomes of the
    corpses is `falls_apart`; what becomes of the giant's own bones and of its head is `core_goes`."""
    stand = dict(up=1) | feet(1)
    sag = added(stand, pelvis=(4, -6, -46), pelvis_turn=(3, 8, 3), chest_turn=(6, 20, 6), head_turn=(10, 34, 8), jaw=16, arm_l=dict(swing=(10, 10, -10)), arm_r=dict(swing=(-10, 14, -10)))
    down = heap(1.0)
    q = track(t, (0.0, stand), (.5, sag), (1.3, down, "a"), (1.42, added(down, pelvis=(0, 0, 5)), "d"), (1.7, down), (2.0, down))
    q["carries"] = {"leg_l": t <= .5, "leg_r": t <= .5}
    return q


HEAP = A(0, 15, 0)                        # where the heap of the dead lies: under the chest as the body folds down
TORSO = ("pelvis", "spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r")
CORE_OWN = ("hole_", "veil_")             # the rim of the hole in its chest and its veils are the giant's own: they go with its bones
#: THE HEAP'S LAYERS from the floor up: how many corpses, how high their middles lie, how far from the heap's middle (from, to), how steeply
#: they lie (degrees, the inner end up), how far they are turned away from pointing at the middle (degrees), when they have come down (from, to)
LAYERS = ((7, 18, (50, 92), 4, 78, (1.05, 1.22)), (6, 46, (42, 68), 20, 48, (1.18, 1.36)), (5, 74, (28, 48), 32, 26, (1.32, 1.48)), (2, 104, (3, 10), 5, 0, (1.48, 1.56)))
CORE_GOES = (1.0, 1.4, .05, 30.0)         # from when to when the giant's own bones shrink and sink, to what size, and how far under the floor
HEAD_FALLS, HEAD_ROLLS, HEAD_ROUND = 1.0, (.36, 95.0), 58.0     # when its head comes off, how long and how far (degrees) it rolls, and its radius as it rolls


def lying(body, k, was, along, up=(0, 0, 1)):
    """How the corpse k lies with its length along `along` and its flat side on what is under it: of the four ways the one nearest to how it was."""
    along = unit(along)
    if k not in body.axes:
        return arc(was @ unit(body.lever[k]), along) @ was
    long, thin = body.axes[k]
    up = unit(A(*up) - (A(*up) @ along) * along)
    own = np.stack((long, np.cross(thin, long), thin), 1)
    ways = [np.stack((a * along, np.cross(b * up, a * along), b * up), 1) @ own.T for a in (1, -1) for b in (1, -1)]
    return max(ways, key=lambda lies: np.trace(lies @ was.T))


def clear_of(point, a, b, room):
    """The point, pushed away from the way from a to b (on the floor) until it is `room` off it."""
    along = b - a
    away = point - (a + np.clip((point - a) @ along / max(along @ along, 1e-9), 0, 1) * along)
    far = np.linalg.norm(away)
    return point if far >= room else point + unit(away + A(1e-3, 0)) * (room - far)


def heap_plan(body, turn, place, times):
    """What the end of its death needs to know before any corpse moves, worked out once for a clip from the large bones alone:
    where each corpse of the torso comes to lie in the heap, and how the head falls, lands and rolls to one side."""
    if getattr(body, "plan", (None, None))[0] is turn:
        return body.plan[1]
    first = [k for k in range(len(body.names)) if not body.large[k] and body.large[body.parent[k]]]
    torso = sorted((k for k in first if body.names[k].startswith("c_") and body.names[body.parent[k]] in TORSO), key=lambda k: (body.at[k] + body.lever[k])[2])
    assert len(torso) == sum(layer[0] for layer in LAYERS), len(torso)
    lies, done = {}, 0
    for level, (count, high, (near, far), steep, turned, (soon, late)) in enumerate(LAYERS):        # the lowest corpses lie lowest
        mine = torso[done:done + count]
        done += count
        angle = {k: float(np.arctan2(*((body.at[k] + body.lever[k])[:2] - HEAP[:2])[::-1])) for k in mine}
        mine.sort(key=angle.get)                                    # round the heap in the order in which they hung round the body
        steps = 2 * np.pi * np.arange(count) / count
        off = np.array([angle[k] for k in mine]) - steps
        start = np.arctan2(np.sin(off).mean(), np.cos(off).mean())
        for j, k in enumerate(mine):
            seed = body.seed[k]
            out = about((0, 0, 1), np.degrees(start + steps[j])) @ A(1, 0, 0)
            way = about((0, 0, 1), 35 + 75 * j) @ A(1, 0, 0) if count == 2 else about((0, 0, 1), (1 if j % 2 else -1) * turned * (.7 + .3 * ((seed * 19) % 1))) @ out
            lies[k] = dict(at=HEAP + out * (near + (far - near) * ((seed * 53) % 1)) + A(0, 0, high + 5 * ((seed * 11) % 1)), out=out,
                           along=unit(A(way[0], way[1], -np.tan(np.radians(steep)) * (way @ out))),
                           goes=.78 + .07 * level + .12 * ((seed * 31) % 1), down=soon + (late - soon) * ((seed * 43) % 1))
    h = body.index["head"]
    middle = body.head.mean(0)
    skin = body.head - middle
    low = lambda r: float(np.percentile((skin @ r.T)[:, 2], .5))       # noqa: E731 -- how far under its middle its lowest skin is
    was = turn[:, h].copy()
    mid = np.einsum("fij,j->fi", was, middle - body.at[h]) + place[:, h]
    f0 = int(round(HEAD_FALLS * FPS))
    speed = (mid[f0] - mid[f0 - 2]) * FPS / 2 * A(.8, .8, 1)
    head_turn, head_mid, lands = was.copy(), mid.copy(), None
    for f in range(f0 + 1, len(times)):
        if lands is None:                                           # it falls as the folding body threw it
            t = times[f] - times[f0]
            r, at = was[f], mid[f0] + speed * t - A(0, 0, 490) * t * t
            if at[2] + low(r) <= 0:
                crown = r @ A(0, 0, 1)
                axis = unit(A(crown[0], crown[1], 0))
                lands = dict(t=times[f], turn=r, at=A(at[0], at[1], 0), axis=axis, rolls=np.cross(axis, A(0, 0, 1)))
        if lands is not None:                                       # it rolls on over its crown's side, ever slower, rocks back and lies
            t = times[f] - lands["t"]
            angle = HEAD_ROLLS[1] * (1 - (1 - min(t / HEAD_ROLLS[0], 1.0)) ** 2)
            if t > HEAD_ROLLS[0]:
                angle -= 4 * np.sin(2 * np.pi * (t - HEAD_ROLLS[0]) / .4) * np.exp(-(t - HEAD_ROLLS[0]) / .07) * (1 - float(ease((t - HEAD_ROLLS[0]) / .2)))
            r = about(lands["axis"], angle) @ lands["turn"]
            at = lands["at"] + lands["rolls"] * np.radians(angle) * HEAD_ROUND
            at[2] = -low(r)
        head_turn[f], head_mid[f] = r, at
    assert lands is not None, "the head never reaches the floor"
    plan = dict(lies=lies, head_turn=head_turn, head_place=head_mid - np.einsum("fij,j->fi", head_turn, middle - body.at[h]),
                head_way=(lands["at"][:2], head_mid[-1][:2]), head_lands=lands["t"], head_mid=head_mid)
    body.plan = (turn, plan)
    return plan


def falls_apart(body, k, turn, place, times):
    """Nobody holds anybody: each corpse lets go at its own moment, the upper ones first. Those of the arms and the legs fall as
    things of their own and lie round the foot of the heap. Those of the torso slip down the body and come down ON it as it
    gives way, the lowest first, so that the end is one heap, highest in the middle."""
    p = body.parent[k]
    if not body.large[p] or body.names[k].startswith(CORE_OWN):
        return
    plan = heap_plan(body, turn, place, times)
    lever, seed = body.lever[k], body.seed[k]
    mid = place[:, k] + np.einsum("fij,j->fi", turn[:, k], lever)
    begin = .08 + .5 * ((seed * 37) % 1) + .35 * (1 - min((body.at[k] + lever)[2] / 450, 1))
    f0 = int(np.ceil(begin * FPS))
    if f0 >= len(times) - 1:
        return
    if k in plan["lies"]:
        lies = plan["lies"][k]
        flat = lying(body, k, turn[f0, k], lies["along"])
        goes = max(lies["goes"], begin + .05)
        down = max(lies["down"], goes + .28)
        slip = A(0, 0, -(22 + 30 * ((seed * 61) % 1))) + lies["out"] * (8 + 14 * ((seed * 67) % 1))
        for f in range(f0 + 1, len(times)):
            loose = float(ease((times[f] - begin) / .5))            # it lets go and slips a little down the body and away from it
            share = float(np.clip((times[f] - goes) / (down - goes), 0, 1))
            share = .5 * float(ease(share)) + .5 * share * share    # then it comes down on the heap, ever faster, and lands
            here = between(between(turn[f, k], flat, .35 * loose), flat, share)
            at = (mid[f] + slip * loose) * (1 - share) + lies["at"] * share + lies["out"] * 22 * np.sin(np.pi * share)
            at[2] = max(at[2], FLOOR_CORPSE)
            turn[f, k], place[f, k] = here, at - here @ lever
        return
    out = unit(A(mid[f0][0], mid[f0][1] - 20, 0) + A(1e-3, 0, 0))
    speed = (mid[f0] - mid[f0 - 1]) * FPS * .6 + out * (50 + 130 * seed)
    lies_at = FLOOR_CORPSE + 7 * ((seed * 11) % 1)
    fall = lambda: (speed[2] + np.sqrt(speed[2] ** 2 + 1960 * max(mid[f0][2] - lies_at, 0))) / 980       # noqa: E731
    lands = fall()
    # ROUND THE FOOT OF THE HEAP: where it would have come down, drawn in to a ring round the heap, and clear of where the head lands and rolls
    would = (mid[f0] + speed * lands)[:2] - HEAP[:2]
    ring = float(np.clip(130 + (np.linalg.norm(would) - 90) * .5, 125, 255))
    goal = clear_of(HEAP[:2] + unit(would) * ring, *plan["head_way"], 85)
    leans = ring < 170 and (seed * 7) % 1 > .5                       # every other one of the innermost lies on the foot of the heap
    if leans:
        lies_at += 28
        lands = fall()
    speed[:2] = (goal - mid[f0][:2]) / max(lands + .08, .35)
    was = turn[f0, k] @ (body.axes[k][0] if k in body.axes else unit(lever))
    way = about((0, 0, 1), (seed - .5) * 120) @ unit(A(was[0], was[1], 0) + A(1e-3, 0, 0))
    inward = unit(A(*(HEAP[:2] - goal), 0))
    flat = lying(body, k, turn[f0, k], A(way[0], way[1], np.tan(np.radians(14)) * (way @ inward) if leans else 0))
    for f in range(f0 + 1, len(times)):
        t = times[f] - times[f0]
        fell = min(t, lands)
        at = mid[f0] + speed * fell - A(0, 0, 490) * fell ** 2
        if t > lands:
            at = A(*(at[:2] + speed[:2] * .08 * (1 - np.exp(-(t - lands) / .08))), lies_at)
        here = between(turn[f0, k], flat, float(ease(min(t / (lands + .12), 1))))
        turn[f, k], place[f, k] = here, at - here @ lever


def core_goes(body, turn, place, times):
    """What was in the middle of it all: the giant's own bones, with the rim of its hole and its veils, shrink to nothing and sink
    under the floor while the corpses come down on them, so that no filling lies in the open. Its head comes off as the body
    folds, lands in front of the heap, rolls to one side and stays whole."""
    plan = heap_plan(body, turn, place, times)
    h, j = body.index["head"], body.index["jaw"]
    for f in range(len(times)):                                     # the jaw stays on the head as it hung
        hangs = turn[f, h].T @ turn[f, j], turn[f, h].T @ (place[f, j] - place[f, h])
        turn[f, h], place[f, h] = plan["head_turn"][f], plan["head_place"][f]
        turn[f, j], place[f, j] = turn[f, h] @ hangs[0], turn[f, h] @ hangs[1] + place[f, h]
    own = np.zeros(len(body.names), bool)
    for k, name in enumerate(body.names):                           # parents come first in bones.json
        own[k] = (body.large[k] and name not in ("root", "head", "jaw")) or name.startswith(CORE_OWN) or (not body.large[k] and own[body.parent[k]] and not body.large[body.parent[k]])
    start, end, least, deep = CORE_GOES
    under = HEAP - A(0, 0, deep)
    for f, t in enumerate(times):
        size = 1 - (1 - least) * float(ease((t - start) / (end - start)))
        if size < 1:
            place[f, own] = under + size * (place[f, own] - under)
            turn[f, own] = turn[f, own] * size


CHEST = ("spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r")


def chest_lets_go(start, spread, far=13.0, opens=38.0):
    """While it rises the corpses of the chest let go, slip down a hand's breadth and take hold higher up, one after
    another: each corpse's own bone slips along the spine and comes back, and its free arms open meanwhile."""
    def own(body, k, turn, place, times):
        p = body.parent[k]
        on_chest = body.names[p] in CHEST
        corpse = k if on_chest else p
        if not on_chest and not (body.names[body.parent[p]] in CHEST and body.names[k].rsplit("_", 2)[-2] == "arm"):
            return
        begin = start + spread * ((body.seed[corpse] * 23) % 1)
        loose = np.array([float(key(t, (begin, 0), (begin + .25, 1), (begin + .30, 1), (begin + .65, 0))) for t in times])
        if on_chest:
            place[:, k] += np.einsum("fij,j->fi", turn[:, p], A(0, 0, -1)) * (far * (.7 + .6 * body.seed[k]) * loose)[:, None]
        else:
            out = unit(A(body.at[k][0], body.at[k][1] - 10, 0) + A(0, 1e-3, 0))
            axis = unit(np.cross(unit(body.lever[k]), out) + A(1e-3, 0, 0))
            for f in range(len(times)):
                turn[f, k] = turn[f, k] @ about(axis, opens * loose[f])
    return own


OWN = {"Creep_Sweep_Right": arm_grows("arm_r"), "Creep_Sweep_Left": arm_grows("arm_l"), "Up_Sweep_Right": arm_grows("arm_r"), "Up_Sweep_Left": arm_grows("arm_l"),
       "Up_Throw": torn_out, "Heap_GetsUp": slumped, "Dies": falls_apart,
       "Chest_Opens": round_the_hole("opens"), "Chest_Held": round_the_hole("held"), "Chest_Closes": round_the_hole("closes"), "Rises": chest_lets_go(.45, .75), "Creep_GoesUp": chest_lets_go(.12, .25, far=7.0, opens=22.0)}
#: WHAT IS DONE TO A CLIP WHEN EVERY BONE HAS MOVED
AFTER = {"Dies": core_goes}
MOVES = {"Creep_Sweep_Right": lambda t: sweep(t, -1, False), "Creep_Sweep_Left": lambda t: sweep(t, 1, False),
         "Up_Sweep_Right": lambda t: sweep(t, -1, True), "Up_Sweep_Left": lambda t: sweep(t, 1, True),
         "Creep_Fall": lambda t: fall(t, False), "Up_Fall": lambda t: fall(t, True), "Lie": lies, "Lie_GetsUp": gets_up, "Up_GoesDown": goes_down, "Up_Throw": throw,
         "Creep_ArmIn": lambda t: arm_in(t, False), "Up_ArmIn": lambda t: arm_in(t, True),
         "Up_BeatsSteps": beats, "Up_Roars": roars, "Heap_GetsUp": from_heap, "Dies": dies,
         "Chest_Opens": lambda t: chest(t, "opens"), "Chest_Held": lambda t: chest(t, "held"), "Chest_Closes": lambda t: chest(t, "closes"),
         "Creep_Stand": creep_stand, "Creep_Walk": creep_walk, "Creep_Run": creep_run, "Up_Stand": up_stand, "Up_Walk": up_walk,
         "Creep_GoesUp": lambda t: rising(t, .8, 0.0, (.0, .28), ((.08, .42), (.40, .74)), .66, sinks=0.0),
         "Rises": lambda t: rising(t, 2.0, .40, (.42, .85), ((.55, 1.0), (.95, 1.4)), 1.5)}


# all bones --------------------------------------------------------------------------------------------------------------
def lowered(body, stances, clip, times, loops):
    """How far the pelvis must go down in each picture so that every hand and foot that carries reaches its place, smoothed."""
    need = np.zeros(len(times))
    for f, t in enumerate(times):
        q = clip(t)
        for _ in range(12):
            out, ends = large(body, stances, q | {"pelvis": np.asarray(q.get("pelvis", (0, 0, 0)), float) - A(0, 0, need[f])})
            short = max([np.linalg.norm(ends[limb][0] - ends[limb][1]) for limb in LIMBS if q.get("carries", {}).get(limb, False)], default=0.0)
            if short < .05:
                break
            need[f] += short * 1.5 + .3
    smooth = need.copy()
    span = max(int(round(.18 * FPS)), 1)
    for _ in range(3):                                               # a soft widening: never less than needed, no corners
        wide = np.array([np.max(np.take(smooth, range(f - span, f + span + 1), mode="wrap" if loops else "clip")) for f in range(len(times))])
        smooth = np.array([np.mean(np.take(wide, range(f - span, f + span + 1), mode="wrap" if loops else "clip")) for f in range(len(times))])
    return np.maximum(smooth, need)


def follow(target, start, loops, hertz, damping, limit=None):
    """A point that follows `target` (pictures x 3) like a weight on a spring: late, and swinging out."""
    rounds = 3 if loops else 1
    n = len(target)
    at, speed, out = target[0].copy() if start is None else start, np.zeros(3), np.zeros_like(target)
    w, sub = 2 * np.pi * hertz, 4
    for k in range(rounds * n):
        for j in range(sub):
            s = (j + 1) / sub
            goal = target[k % n] * s + target[(k - 1) % n if loops or k else 0] * (1 - s)
            speed += (w * w * (goal - at) - 2 * damping * w * speed) / (FPS * sub)
            at = at + speed / (FPS * sub)
        if limit is not None:
            away = at - target[k % n]
            far = np.linalg.norm(away)
            if far > limit:
                at = target[k % n] + away * limit / far
        if k >= (rounds - 1) * n:
            out[k % n] = at
    return out


def play(body, name):
    """Every bone's turn and place in every picture of a clip, with what the tables need."""
    seconds, loops, blow, metres = CLIPS[name]
    clip = MOVES[name]
    stances = base(body)
    global STANCES, BODY
    STANCES, BODY = stances, body
    n = int(round(seconds * FPS))
    times = np.arange(n if loops else n + 1) / FPS
    down = lowered(body, stances, clip, times, loops)
    nb = len(body.names)
    turn, place = np.tile(np.eye(3), (len(times), nb, 1, 1)), np.zeros((len(times), nb, 3))
    carries, goals = {limb: np.zeros(len(times), bool) for limb in LIMBS}, {limb: np.zeros((len(times), 3)) for limb in LIMBS}
    for f, t in enumerate(times):
        q = clip(t)
        out, ends = large(body, stances, q | {"pelvis": np.asarray(q.get("pelvis", (0, 0, 0)), float) - A(0, 0, down[f])})
        for bone, (r, p) in out.items():
            turn[f, body.index[bone]], place[f, body.index[bone]] = r, p
        for limb in LIMBS:
            carries[limb][f] = q.get("carries", {}).get(limb, False)
            goals[limb][f] = ends[limb][0]
    small(body, turn, place, times, loops, OWN.get(name), quiet=name.startswith("Chest_"))
    if name in AFTER:
        AFTER[name](body, turn, place, times)
    return dict(turn=turn, place=place, times=times, lowered=down, travel=metres * 100.0, **{"carries_" + k: v for k, v in carries.items()})


def small(body, turn, place, times, loops, own=None, quiet=False):
    """The bones of the corpses. A corpse rides on its large bone, breathes, and is a little late; its head and its
    free limbs, the fingers and the veils swing on their own joints, each with its own weight and delay."""
    seed = body.seed
    order = [k for k in range(len(body.names)) if not body.large[k]]
    for k in order:                                                  # parents come first in bones.json
        p = body.parent[k]
        offset = body.at[k] - body.at[p]
        ride = place[:, p] + np.einsum("fij,j->fi", turn[:, p], offset)
        first = body.large[p]                                        # a corpse's own bone hangs on a large one; its head and limbs on it
        lever = body.lever[k]
        if first:
            out = unit(A(lever[0], lever[1], 0) + A(0, 0, 1e-3))
            breath = (.9 + .9 * seed[k]) * np.sin(2 * np.pi * (times / (4.0 if not loops or times[-1] > 3 else (times[-1] + 1 / FPS)) + seed[k] * 7.3))
            target = ride + np.einsum("fij,j->fi", turn[:, p], out)[:, :] * breath[:, None]
            late = ride.copy() if quiet else follow(target, None, loops, 2.6 + 2.2 * seed[k], .55 + .3 * ((seed[k] * 13) % 1), limit=5.0)
            low = late[:, 2] + np.einsum("fij,j->fi", turn[:, p], lever)[:, 2]
            late[:, 2] += np.maximum(FLOOR_CORPSE - low, 0) * (late[:, 2] > -40)             # a corpse lies on the floor, not in it (an arm in the ground stays there)
            place[:, k], turn[:, k] = late, turn[:, p]
        else:
            stiff = turn[:, p]
            keep = .18 + .3 * ((seed[k] * 17) % 1)                    # how much it goes on hanging the way it hung when the giant stood
            long = max(np.linalg.norm(lever), 8.0)
            want = np.einsum("fij,j->fi", stiff, lever) * (1 - keep) + lever[None] * keep
            want = want / np.maximum(np.linalg.norm(want, axis=1, keepdims=True), 1e-9) * long
            tip = ride + want if quiet else follow(ride + want, None, loops, 1.1 + 1.9 * ((seed[k] * 29) % 1), .28 + .3 * ((seed[k] * 41) % 1), limit=(.3 if body.names[k].endswith("_head") else .75) * long)      # a head is hard: it nods on its neck, it does not swing into its neighbours
            tip[:, 2] = np.where(ride[:, 2] > -40, np.maximum(tip[:, 2], FLOOR_LIMB), tip[:, 2])
            place[:, k] = ride
            for f in range(len(times)):
                turn[f, k] = arc(stiff[f] @ lever, tip[f] - ride[f]) @ stiff[f]
        if own is not None:
            own(body, k, turn, place, times)


def moved(x, bone, weight, body, turn, place):
    out = np.zeros_like(x)
    for k in range(4):
        b = bone[:, k]
        out += weight[:, k, None] * (np.einsum("nij,nj->ni", turn[b], x - body.at[b]) + place[b])
    return out


def slides(body, name, made):
    """For each hand or foot and each time it carries: how far its joint and a point of its sole move over the floor (cm)."""
    rows = []
    ground = made["travel"] * made["times"] / CLIPS[name][0]          # the floor has run this far backward (+Y)
    for limb, (_, _, _, end) in LIMBS.items():
        on = made["carries_" + limb]
        k = body.index[end]
        sole = A(0, -35, -30) if limb.startswith("leg") else body.lever[k] * .6
        points = np.stack([made["place"][:, k], made["place"][:, k] + np.einsum("fij,j->fi", made["turn"][:, k], sole)], 1) - ground[:, None, None] * A(0, 1, 0)
        f, n = 0, len(on)
        while f < n:
            if not on[f]:
                f += 1
                continue
            e = f
            while e + 1 < n and on[e + 1]:
                e += 1
            if e > f:
                span = points[f:e + 1]
                rows.append((limb, float(made["times"][f]), float(made["times"][e]), float(np.linalg.norm(span - span[0], axis=2).max())))
            f = e + 1
    return rows


PARTS = {"head": "head", "chest": "spine_03", "pelvis": "pelvis", "elbow l": "lowerarm_l", "elbow r": "lowerarm_r", "hand l": "hand_l", "hand r": "hand_r",
         "knee l": "calf_l", "knee r": "calf_r", "foot l": "foot_l", "foot r": "foot_r"}


def parts(body, name, made):
    """For each large part: how far it gets about in the clip (the two places farthest apart, cm) and its hardest push (m/s^2)."""
    loops = CLIPS[name][1]
    out = {}
    for title, bone in PARTS.items():
        p = made["place"][:, body.index[bone]]
        wide = float(np.linalg.norm(p[:, None] - p[None], axis=2).max())
        q = np.concatenate([p[-1:], p, p[:1]]) if loops else p
        push = np.linalg.norm(q[2:] - 2 * q[1:-1] + q[:-2], axis=1) * FPS * FPS / 100 if len(q) > 2 else np.zeros(1)
        out[title] = (wide, float(push.max()))
    return out


def limb_end(body, skin, made, limb, frames):
    """The end of an arm in the given pictures: the middle of the farthest twentieth of the skin its hand carries."""
    (corners, bone, weight, main), (_, _, lower, hand) = skin, LIMBS[limb]
    mine = np.isin(main, [k for k in range(len(body.names)) if body.below(k, body.index[hand])])
    out = []
    for f in frames:
        x = moved(corners[mine], bone[mine], weight[mine], body, made["turn"][f], made["place"][f])
        along = (x - made["place"][f, body.index[lower]]) @ unit(made["place"][f, body.index[hand]] - made["place"][f, body.index[lower]])
        out.append(x[along >= np.quantile(along, .95)].mean(0))
    return np.array(out)


def struck(body, skin, name, made):
    """For a clip with a blow: where the striking limb's end is at the blow's second against the middle of what is
    struck, and how far it came in the last 0.12 s."""
    blow = CLIPS[name][2]
    if blow is None:
        return
    f = int(round(blow * FPS))
    frames = range(f - 4, f + 1)

    def last(path):                                                  # the way of the last 0.12 s, cm
        way = np.linalg.norm(np.diff(path, axis=0), axis=1)
        return float(way[1:].sum() + way[0] * .6)
    if "Sweep" in name:
        limb = "arm_r" if name.endswith("Right") else "arm_l"
        span = range(int(1.0 * FPS), int(1.9 * FPS) + 1)
        path = limb_end(body, skin, made, limb, span)
        rim = np.hypot(path[:, 0], path[:, 1])
        turn = np.degrees(np.arctan2(path[:, 0] * (1 if limb == "arm_l" else -1), -path[:, 1]))
        front = np.abs(turn) <= 90
        e = path[f - span[0]]
        print(f"    BLOW {blow} s: end of the arm at ({e[0]:.0f}, {e[1]:.0f}, {e[2]:.0f}); {np.linalg.norm(e[:2] - A(0, -170)):.0f} cm from the middle of the half circle (its centre of area, 170 cm ahead), "
              f"{np.linalg.norm(e[:2] - A(0, -400)):.0f} cm from its rim straight ahead; last 0.12 s: {last(path[f - span[0] - 4:f - span[0] + 1]):.0f} cm")
        print(f"    the end is over the half circle from {made['times'][span[0]] + np.argmax(front) / FPS:.2f} to {made['times'][span[0]] + (len(front) - 1 - np.argmax(front[::-1])) / FPS:.2f} s, "
              f"from {turn[front][0]:.0f} to {turn[front][-1]:.0f} degrees, {rim[front].min():.0f} to {rim[front].max():.0f} cm out, {path[front][:, 2].min():.0f} to {path[front][:, 2].max():.0f} cm high")
    elif "Fall" in name:
        chest = made["place"][:, body.index["spine_03"]]
        hands = {limb: limb_end(body, skin, made, limb, [f])[0] for limb in ("arm_l", "arm_r")}
        low = moved(skin[0], skin[1], skin[2], body, made["turn"][f], made["place"][f])
        print(f"    BLOW {blow} s: chest at ({chest[f][0]:.0f}, {chest[f][1]:.0f}, {chest[f][2]:.0f}), {np.linalg.norm(chest[f][:2]):.0f} cm from the circle's middle (the place it stands on); last 0.12 s: {last(chest[f - 4:f + 1]):.0f} cm; "
              f"hands' ends {np.linalg.norm(hands['arm_l'][:2]):.0f} and {np.linalg.norm(hands['arm_r'][:2]):.0f} cm out, head {np.linalg.norm(made['place'][f, body.index['head']][:2]):.0f}; "
              f"skin farthest out {np.hypot(low[:, 0], low[:, 1]).max():.0f} cm, lowest {low[:, 2].min():.0f} cm ({(low[:, 2] < -6).mean() * 100:.1f}% deeper than 6)")
    elif "Throw" in name:
        k = body.index[THROWN]
        mid = made["place"][:, k] + np.einsum("fij,j->fi", made["turn"][:, k], body.lever[k])
        hand = limb_end(body, skin, made, "arm_l", [f])[0]
        joint = made["place"][f, body.index["hand_l"]]
        speed = (mid[f] - mid[f - 1]) * FPS / 100
        print(f"    LEAVES THE HAND {blow} s: the corpse's middle at ({mid[f][0]:.0f}, {mid[f][1]:.0f}, {mid[f][2]:.0f}), {np.linalg.norm(mid[f] - hand):.0f} cm from the hand's end, {np.linalg.norm(mid[f] - joint):.0f} cm from the bone hand_l; "
              f"it goes at {np.linalg.norm(speed):.1f} m/s toward ({speed[0]:.1f}, {speed[1]:.1f}, {speed[2]:.1f}); last 0.12 s: {last(mid[f - 4:f + 1]):.0f} cm")
    elif "Beats" in name:
        ends = {limb: limb_end(body, skin, made, limb, frames) for limb in ("arm_l", "arm_r")}
        print(f"    BLOW {blow} s: ends of the arms at ({ends['arm_l'][-1][0]:.0f}, {ends['arm_l'][-1][1]:.0f}, {ends['arm_l'][-1][2]:.0f}) and ({ends['arm_r'][-1][0]:.0f}, {ends['arm_r'][-1][1]:.0f}, {ends['arm_r'][-1][2]:.0f}); "
              f"last 0.12 s: {last(ends['arm_l']):.0f} and {last(ends['arm_r']):.0f} cm")
    else:
        path = limb_end(body, skin, made, "arm_r", frames)
        elbow, wrist = made["place"][f, body.index["lowerarm_r"]], made["place"][f, body.index["hand_r"]]
        print(f"    BLOW {blow} s: end of the arm at ({path[-1][0]:.0f}, {path[-1][1]:.0f}, {path[-1][2]:.0f}), wrist {wrist[2]:.0f}, elbow {elbow[2]:.0f} cm high; it goes in at ({wrist[0]:.0f}, {wrist[1]:.0f}); last 0.12 s: {last(path):.0f} cm")


def main():
    folder, *names = sys.argv[1:]
    body = Body(folder)
    saved = np.load(f"{folder}/body_0.npz")
    skin = (saved["corners"], saved["bone"], saved["weight"], saved["bone"][np.arange(len(saved["corners"])), saved["weight"].argmax(1)])
    Path(f"{folder}/moves").mkdir(exist_ok=True)
    for name in names or MOVES:
        made = play(body, name)
        np.savez_compressed(f"{folder}/moves/{name}.npz", **made)
        rows = slides(body, name, made)
        worst = max((r[3] for r in rows), default=0.0)
        print(f"MOVES {name}: {len(made['times'])} pictures, pelvis lowered by up to {made['lowered'].max():.1f} cm; carrying limbs slide at most {worst:.2f} cm")
        for limb, a, b, far in rows:
            print(f"    {limb} carries {a:.2f} to {b:.2f} s: {far:.2f} cm")
        table = parts(body, name, made)
        print("    gets about, cm:    " + ", ".join(f"{k} {v[0]:.0f}" for k, v in table.items()))
        print("    hardest push, m/s2: " + ", ".join(f"{k} {v[1]:.0f}" for k, v in table.items()))
        struck(body, skin, name, made)


if __name__ == "__main__":
    main()
