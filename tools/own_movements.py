"""The arithmetic behind `tools/generate_own_movements.py`: a body's pose at each picture of a clip, from a few key poses.

Plain Python without Unreal, so a movement can be drawn and tested without the editor. Everything is in the space of the mesh, in
centimetres: +Y is forward, +Z is up, and the right hand is on the side of negative X. A rotation is (x, y, z, w).
"""
from __future__ import annotations

import math

SPINE = ("spine_01", "spine_02", "spine_03", "spine_04", "spine_05")
#: How far the wrist bends to lay the blade where it is wanted, in degrees. The blade leaves a fist across the forearm.
MOST_WRIST = 55.0
#: Around this a positive turn goes to the left: +Y is forward and -X is right.
TO_THE_LEFT = (0.0, 0.0, -1.0)


def add(a, b):
    return tuple(x + y for x, y in zip(a, b, strict=True))


def less(a, b):
    return tuple(x - y for x, y in zip(a, b, strict=True))


def times(a, by):
    return tuple(x * by for x in a)


def dot(a, b):
    return sum(x * y for x, y in zip(a, b, strict=True))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def size(a):
    return math.sqrt(dot(a, a))


def unit(a):
    long = size(a)
    return times(a, 1.0 / long) if long > 1e-9 else (0.0, 0.0, 0.0)


def across(a, along):
    """What of `a` stands square to the unit vector `along`."""
    return less(a, times(along, dot(a, along)))


def turn(axis, degrees):
    half = math.radians(degrees) / 2.0
    return (*times(unit(axis), math.sin(half)), math.cos(half))


def after(second, first):
    """The rotation that does `first` and then `second`."""
    (ax, ay, az, aw), (bx, by, bz, bw) = second, first
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def back(q):
    return (-q[0], -q[1], -q[2], q[3])


def turned(q, v):
    inner = times(cross(q[:3], v), 2.0)
    return add(v, add(times(inner, q[3]), cross(q[:3], inner)))


def from_to(a, b):
    """The shortest turn that lays `a` along `b`."""
    a, b = unit(a), unit(b)
    axis = cross(a, b)
    if size(axis) < 1e-6:
        return (0.0, 0.0, 0.0, 1.0) if dot(a, b) > 0 else turn(across((0.0, 0.0, 1.0), a) or (1.0, 0.0, 0.0), 180.0)
    return turn(axis, math.degrees(math.atan2(size(axis), dot(a, b))))


def angle_about(axis, a, b):
    """The signed degrees from `a` to `b`, seen along the unit vector `axis`."""
    a, b = across(a, axis), across(b, axis)
    return math.degrees(math.atan2(dot(cross(a, b), axis), dot(a, b)))


def between(keys, name, second):
    """One figure of the key poses at a moment, eased in and out from key to key. A key that does not name it is passed over."""
    named = [(key["at"], key[name]) for key in keys if name in key]
    if second <= named[0][0]:
        return named[0][1]
    for (at, was), (until, then) in zip(named, named[1:], strict=False):
        if second <= until:
            part = (second - at) / (until - at)
            part = part * part * (3.0 - 2.0 * part)
            if isinstance(was, tuple):
                return tuple(a + (b - a) * part for a, b in zip(was, then, strict=True))
            return was + (then - was) * part
    return named[-1][1]


class Body:
    """A pose of the whole skeleton that can be bent. `base` is {bone: (place, rotation)} in the space of the mesh."""

    def __init__(self, base, parents):
        self.at = {bone: (tuple(place), tuple(rotation)) for bone, (place, rotation) in base.items()}
        self.parents = parents
        self.children = {}
        for bone, parent in parents.items():
            self.children.setdefault(parent, []).append(bone)

    def below(self, bone):
        found = [bone]
        for one in found:
            found.extend(self.children.get(one, []))
        return found

    def turn_at(self, bone, q):
        """Turns a bone and everything that hangs from it, around the bone's own place."""
        middle = self.at[bone][0]
        for one in self.below(bone):
            place, rotation = self.at[one]
            self.at[one] = (add(middle, turned(q, less(place, middle))), after(q, rotation))

    def move(self, bone, by):
        for one in self.below(bone):
            place, rotation = self.at[one]
            self.at[one] = (add(place, by), rotation)

    def reach(self, first, second, last, goal, toward):
        """Bends a limb of two bones so that its last joint is at `goal`, its middle joint on the side `toward`."""
        a, b, c = (self.at[bone][0] for bone in (first, second, last))
        upper, lower = size(less(b, a)), size(less(c, b))
        way = less(goal, a)
        far = min(max(size(way), abs(upper - lower) + 0.02), upper + lower - 0.02)
        way = unit(way)
        along = (upper * upper - lower * lower + far * far) / (2.0 * far)
        out = math.sqrt(max(upper * upper - along * along, 0.0))
        middle = add(a, add(times(way, along), times(unit(across(toward, way)), out)))
        self.turn_at(first, from_to(less(b, a), less(middle, a)))
        b, c = self.at[second][0], self.at[last][0]
        self.turn_at(second, from_to(less(c, b), less(add(a, times(way, far)), b)))

    def lay_blade(self, elbow, hand, blade, wanted):
        """Rolls the forearm and bends the wrist, at most `MOST_WRIST`, so that `blade`, a direction in the hand, lies along `wanted`."""
        along = unit(less(self.at[hand][0], self.at[elbow][0]))
        self.turn_at(hand, turn(along, angle_about(along, turned(self.at[hand][1], blade), wanted)))
        now = turned(self.at[hand][1], blade)
        axis = cross(now, wanted)
        far = math.degrees(math.atan2(size(axis), dot(now, unit(wanted))))
        self.turn_at(hand, turn(axis, min(far, MOST_WRIST)))


def pose(base, parents, keys, second, blade):
    """The whole body at one moment of a clip."""
    body = Body(base, parents)
    feet = {side: (body.at[f"foot_{side}"], body.at[f"ball_{side}"][1]) for side in "lr"}

    def key(name):
        return between(keys, name, second)

    body.move("pelvis", key("pelvis"))
    body.turn_at("pelvis", turn(TO_THE_LEFT, key("hips_turn")))
    spine = [bone for bone in SPINE if bone in body.at]
    for bone in spine:
        body.turn_at(bone, turn(TO_THE_LEFT, (key("chest_turn") - key("hips_turn")) / len(spine)))
        body.turn_at(bone, turn((1.0, 0.0, 0.0), -key("lean") / len(spine)))
    # THE HEAD LOOKS WHERE THE STRIKE GOES, whatever the chest does.
    body.turn_at("neck_01", turn((1.0, 0.0, 0.0), key("lean") * 0.6))
    body.turn_at("neck_01", turn(TO_THE_LEFT, -key("chest_turn") * 0.9))
    for side in "lr":
        (place, rotation), _ = feet[side]
        goal = add(place, key(f"foot_{side}"))
        # THE KNEE STAYS ON THE SIDE IT IS BENT TO, so a leg that need not move does not.
        hip = body.at[f"thigh_{side}"][0]
        knee, foot = (less(body.at[f"{bone}_{side}"][0], hip) for bone in ("calf", "foot"))
        body.reach(f"thigh_{side}", f"calf_{side}", f"foot_{side}", goal, across(knee, unit(foot)))
        body.turn_at(f"foot_{side}", after(rotation, back(body.at[f"foot_{side}"][1])))
        share = key(f"by_key_{side}")
        if share > 0.0:
            hung = body.at[f"hand_{side}"][0]
            elbow = (-0.5 if side == "r" else 0.5, -0.5, -0.8)
            body.reach(f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}",
                       add(times(hung, 1.0 - share), times(key(f"hand_{side}"), share)), elbow)
    if key("by_key_r") > 0.0:
        hangs = turned(body.at["hand_r"][1], blade)
        share = key("by_key_r")
        body.lay_blade("lowerarm_r", "hand_r", blade, add(times(hangs, 1.0 - share), times(unit(key("blade")), share)))
    for bone, follows in (("ik_foot_l", "foot_l"), ("ik_foot_r", "foot_r"), ("ik_hand_l", "hand_l"), ("ik_hand_r", "hand_r"),
                          ("ik_hand_gun", "hand_r")):
        if bone in body.at:
            body.at[bone] = body.at[follows]
    return body.at


def local(at, parents):
    """Each bone against its parent, as a clip stores it."""
    answer = {}
    for bone, (place, rotation) in at.items():
        parent = parents.get(bone)
        if parent in at:
            there, faces = at[parent]
            answer[bone] = (turned(back(faces), less(place, there)), after(back(faces), rotation))
        else:
            answer[bone] = (place, rotation)
    return answer


NOTHING = {"pelvis": (0.0, 0.0, 0.0), "hips_turn": 0.0, "chest_turn": 0.0, "lean": 0.0, "foot_l": (0.0, 0.0, 0.0),
           "foot_r": (0.0, 0.0, 0.0), "by_key_l": 0.0, "by_key_r": 0.0}

#: Our own clips. `seconds` MUST BE WHOLE THIRTIETHS: the engine stores a clip at 30 poses a second and ends the editor with an error when
#: the clip does not end on one (seen 2026-12-22 with 0.95 s). A TURN IS POSITIVE TO THE LEFT, seen from above, and `lean` is positive forward. `by_key_r` is how much of an arm the
#: keys hold: nought is the standing pose's. `strike` is the second the blow waits for; a clip without a blow has none.
CLIPS = {
    # Emberpierce: the dagger is drawn back to the hip and driven forward at the height of the belly, the right foot stepping after it.
    "PM_Own_Dagger_Stab": {"seconds": 29 / 30, "strike": 0.34, "keys": [
        {"at": 0.0, **NOTHING, "hand_r": (-30.0, 0.0, 95.0), "hand_l": (25.0, 20.0, 110.0), "blade": (0.0, 1.0, 0.3)},
        {"at": 0.20, "pelvis": (0.0, -9.0, -7.0), "hips_turn": -25.0, "chest_turn": -52.0, "lean": 4.0, "by_key_l": 1.0, "by_key_r": 1.0,
         "hand_r": (-30.0, -26.0, 104.0), "hand_l": (12.0, 40.0, 126.0), "blade": (0.1, 1.0, 0.1), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.27, "foot_r": (2.0, 44.0, 9.0)},
        {"at": 0.34, "pelvis": (0.0, 34.0, -21.0), "hips_turn": 22.0, "chest_turn": 42.0, "lean": 20.0, "by_key_l": 1.0, "by_key_r": 1.0,
         "hand_r": (2.0, 104.0, 108.0), "hand_l": (42.0, -8.0, 98.0), "blade": (0.0, 1.0, 0.0), "foot_r": (4.0, 80.0, 0.0)},
        {"at": 0.50, "pelvis": (0.0, 36.0, -22.0), "hips_turn": 22.0, "chest_turn": 44.0, "lean": 21.0, "by_key_l": 1.0, "by_key_r": 1.0,
         "hand_r": (2.0, 106.0, 107.0), "hand_l": (42.0, -10.0, 97.0), "blade": (0.0, 1.0, 0.0), "foot_r": (4.0, 80.0, 0.0)},
        {"at": 0.70, "foot_r": (2.0, 40.0, 8.0)},
        {"at": 29 / 30, **NOTHING, "hand_r": (-30.0, 10.0, 95.0), "hand_l": (28.0, 5.0, 98.0), "blade": (0.0, 1.0, 0.3)},
    ]},
    # Slipstream: the hand comes up before the chest and the dagger is turned over from right to left and back. Nothing below the hips.
    "PM_Own_Dagger_Turn": {"seconds": 0.8, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, "hand_r": (-28.0, 12.0, 105.0), "hand_l": (22.0, 12.0, 100.0), "blade": (-0.6, 1.0, 0.0)},
        {"at": 0.18, "chest_turn": 12.0, "lean": 5.0, "by_key_r": 1.0, "by_key_l": 0.7, "hand_r": (-16.0, 42.0, 128.0),
         "hand_l": (30.0, 14.0, 104.0), "blade": (-1.0, 0.3, 0.1)},
        {"at": 0.32, "blade": (0.0, 0.7, 1.0)},
        {"at": 0.44, "chest_turn": -8.0, "by_key_r": 1.0, "hand_r": (-12.0, 45.0, 130.0), "blade": (1.0, 0.3, 0.1)},
        {"at": 0.56, "lean": 5.0, "by_key_r": 1.0, "by_key_l": 0.7, "hand_r": (-18.0, 42.0, 124.0), "blade": (0.0, 1.0, 0.6)},
        {"at": 0.8, **NOTHING, "hand_r": (-28.0, 12.0, 105.0), "hand_l": (22.0, 12.0, 100.0), "blade": (-0.3, 1.0, 0.0)},
    ]},
}
