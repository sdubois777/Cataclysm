"""The arithmetic behind `tools/generate_own_movements.py`: a body's pose at each picture of a clip, from a few key poses.

Plain Python without Unreal, so a movement can be drawn and tested without the editor. Everything is in the space of the mesh, in
centimetres: +Y is forward, +Z is up, and the right hand is on the side of negative X. A rotation is (x, y, z, w).
"""
from __future__ import annotations

import importlib
import math
import pathlib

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


def faces(at, left, right):
    """The degrees to the left of straight ahead that a pair of bones faces, seen from above, from -180 to 180: `clavicle` the chest, `thigh` the hips."""
    across_it = less(at[left][0], at[right][0])
    return math.degrees(math.atan2(-across_it[1], across_it[0]))


#: As far as the chest may turn over legs that run on, in degrees. WHAT IS MORE THE ROOT TAKES, and `ABP_Player` turns the running legs with the root.
MOST_AT_THE_WAIST = 75.0


def the_root_takes(chest, spins=0.0):
    """How far the root is turned to the left for a chest that faces so far to the left in a body that has turned so far on the spot."""
    over = (chest - spins + 180.0) % 360.0 - 180.0
    return spins + math.copysign(max(abs(over) - MOST_AT_THE_WAIST, 0.0), over)


def root_of_a_bought_clip(at):
    """How far to the left the root of a clip from a pack is turned. No key says that its body turns, so the hips are asked: up to 30 degrees they only sway,
    from 90 on the root goes with them."""
    hips = faces(at, "thigh_l", "thigh_r")
    goes = math.copysign(min(max(abs(hips) - 30.0, 0.0) * 1.5, abs(hips)), hips)
    return the_root_takes(faces(at, "clavicle_l", "clavicle_r"), goes)


def between(keys, name, second):
    """One figure of the key poses at a moment, eased in and out from key to key. A key that does not name it is passed over.

    A KEY WITH `through` IS NOT STOPPED AT: a weapon that passes through the enemy is at its fastest there, and one that hits the floor is not.
    """
    named = [(key["at"], key[name]) for key in keys if name in key]
    fast = {key["at"] for key in keys if key.get("through")}
    if second <= named[0][0]:
        return named[0][1]
    for (at, was), (until, then) in zip(named, named[1:], strict=False):
        if second <= until:
            part = (second - at) / (until - at)
            # A WHOLE TURN OF THE BODY goes on evenly, so that one clip of it can follow another.
            if name != "spins":
                eased = part * part * (3.0 - 2.0 * part)
                eased += 1.5 * (part ** 3 - part ** 2) if until in fast else 0.0
                eased += 1.5 * (part ** 3 - 2.0 * part ** 2 + part) if at in fast else 0.0
                part = eased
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
    # THE LEFT HAND ON THE SHAFT, `shaft_at` cm from the right one toward the head; below nought is toward the butt.
    share = key("on_shaft")
    if share > 0.0:
        shaft = turned(body.at["hand_r"][1], blade)
        hung = body.at["hand_l"][0]
        goal = add(body.at["hand_r"][0], times(shaft, key("shaft_at")))
        body.reach("upperarm_l", "lowerarm_l", "hand_l", add(times(hung, 1.0 - share), times(goal, share)), (0.6, -0.4, -0.8))
        # THE LEFT HAND'S BONES ARE THE RIGHT'S MIRRORED, so what points along the shaft in the one points against it in the other.
        mine = times(blade, -1.0)
        hangs = turned(body.at["hand_l"][1], mine)
        body.lay_blade("lowerarm_l", "hand_l", mine, add(times(hangs, 1.0 - share), times(shaft, share)))
    for bone, follows in (("ik_foot_l", "foot_l"), ("ik_foot_r", "foot_r"), ("ik_hand_l", "hand_l"), ("ik_hand_r", "hand_r"),
                          ("ik_hand_gun", "hand_r")):
        if bone in body.at:
            body.at[bone] = body.at[follows]
    # THE WHOLE BODY TURNED ON THE SPOT, feet and weapon with it.
    if key("spins"):
        whole = turn(TO_THE_LEFT, key("spins"))
        # ROUND THE LEFT FOOT for a clip that says so, which then stays where it is: round the middle a foot that carries the weight slides in a circle.
        about = times(feet["l"][0][0], key("turns_on_left")) if any("turns_on_left" in one for one in keys) else (0.0, 0.0, 0.0)
        for bone, (place, rotation) in body.at.items():
            if bone != "root":
                body.at[bone] = (add(about, turned(whole, less(place, about))), after(whole, rotation))
    # THE ROOT SAYS HOW FAR THE BODY HAS TURNED, for a player who runs meanwhile: the legs are the run's then, and only the root tells them.
    # Standing nothing is seen of it, because every other bone stays where it is.
    if "root" in body.at and "clavicle_l" in body.at:
        place, rotation = body.at["root"]
        body.at["root"] = (place, after(turn(TO_THE_LEFT, the_root_takes(faces(body.at, "clavicle_l", "clavicle_r"), key("spins"))), rotation))
    # AND MOVED OFF THE SPOT after that, for one that is not the user and stands beside them.
    if any("stands" in one for one in keys):
        beside = key("stands")
        for bone, (place, rotation) in body.at.items():
            if bone != "root":
                body.at[bone] = (add(place, beside), rotation)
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
           "foot_r": (0.0, 0.0, 0.0), "by_key_l": 0.0, "by_key_r": 0.0, "on_shaft": 0.0, "shaft_at": -17.0, "spins": 0.0}

#: Where a long weapon's hands are when nothing is done with them, and both hands on its shaft.
CARRIED = {"hand_r": (-28.0, 18.0, 104.0), "hand_l": (25.0, 15.0, 100.0), "blade": (0.1, 0.6, 0.8)}
HELD = {"by_key_r": 1.0, "on_shaft": 1.0}
#: Pyroclasm's body as it spins: low, the axe held straight out ahead of it.
SPINNING = {**NOTHING, "pelvis": (0.0, -4.0, -15.0), "hips_turn": 0.0, "chest_turn": 10.0, "lean": 6.0, **HELD, "hand_r": (0.0, 56.0, 108.0),
            "blade": (0.1, 1.0, -0.06), "foot_l": (4.0, 10.0, 1.0), "foot_r": (-4.0, -10.0, 1.0)}

#: Our own clips. `seconds` MUST BE WHOLE THIRTIETHS: the engine stores a clip at 30 poses a second and ends the editor with an error when
#: the clip does not end on one (seen 2026-12-22 with 0.95 s). A TURN IS POSITIVE TO THE LEFT, seen from above, and `lean` is positive forward. `by_key_r` is how much of an arm the
#: keys hold: nought is the standing pose's. `strike` is the second the blow waits for; a clip without a blow has none. What else a clip may
#: say of itself is listed in `tools/tests/test_own_movements.py`.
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
    # A STRIKE THAT AN ENCHANTMENT OR A NODE WIDENS, 2026-12-23. To a half circle: the arm straight out, from far right to far left.
    "PM_Own_Dagger_Sweep": {"seconds": 0.8, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, "hand_r": (-30.0, 0.0, 95.0), "hand_l": (25.0, 15.0, 100.0), "blade": (0.0, 1.0, 0.3)},
        {"at": 0.15, "pelvis": (-3.0, -5.0, -9.0), "hips_turn": -28.0, "chest_turn": -66.0, "lean": 8.0, "by_key_l": 1.0, "by_key_r": 1.0,
         "hand_r": (-54.0, -10.0, 116.0), "hand_l": (4.0, 40.0, 118.0), "blade": (-0.8, -0.6, 0.0), "foot_r": (0.0, 0.0, 0.0)},
        {"at": 0.22, "foot_r": (0.0, 14.0, 6.0)},
        {"at": 0.3, "through": True, "pelvis": (0.0, 10.0, -14.0), "hips_turn": 4.0, "chest_turn": 12.0, "lean": 14.0, "by_key_l": 1.0, "by_key_r": 1.0,
         "hand_r": (-6.0, 74.0, 112.0), "hand_l": (36.0, 4.0, 108.0), "blade": (-0.1, 1.0, 0.0), "foot_r": (0.0, 28.0, 0.0)},
        {"at": 0.44, "pelvis": (3.0, 10.0, -12.0), "hips_turn": 28.0, "chest_turn": 64.0, "lean": 10.0, "by_key_l": 1.0, "by_key_r": 1.0,
         "hand_r": (48.0, 44.0, 114.0), "hand_l": (42.0, -26.0, 104.0), "blade": (0.95, 0.2, 0.0), "foot_r": (0.0, 28.0, 0.0)},
        {"at": 0.62, "foot_r": (0.0, 14.0, 6.0)},
        {"at": 0.8, **NOTHING, "hand_r": (-30.0, 0.0, 95.0), "hand_l": (25.0, 15.0, 100.0), "blade": (0.0, 1.0, 0.3)},
    ]},
    # AND TO A WHOLE CIRCLE: once round on the spot, low, both arms out. The blow falls when half the turn is made.
    "PM_Own_Dagger_Round": {"seconds": 0.9, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, "hand_r": (-30.0, 0.0, 95.0), "hand_l": (25.0, 15.0, 100.0), "blade": (0.0, 1.0, 0.3)},
        {"at": 0.12, "pelvis": (-3.0, -5.0, -14.0), "hips_turn": -26.0, "chest_turn": -58.0, "lean": 10.0, "by_key_l": 1.0, "by_key_r": 1.0,
         "hand_r": (-52.0, -6.0, 108.0), "hand_l": (6.0, 38.0, 114.0), "blade": (-0.8, -0.5, 0.0), "spins": 0.0},
        {"at": 0.2, "foot_l": (4.0, 8.0, 9.0), "foot_r": (-4.0, -8.0, 1.0)},
        {"at": 0.3, "pelvis": (0.0, 0.0, -18.0), "hips_turn": 8.0, "chest_turn": 16.0, "lean": 10.0, "by_key_l": 1.0, "by_key_r": 1.0,
         "hand_r": (-26.0, 64.0, 106.0), "hand_l": (58.0, -8.0, 106.0), "blade": (-0.3, 1.0, 0.0), "foot_l": (4.0, 8.0, 1.0), "foot_r": (-4.0, -8.0, 9.0)},
        {"at": 0.42, "foot_l": (4.0, 8.0, 9.0), "foot_r": (-4.0, -8.0, 1.0)},
        {"at": 0.5, "pelvis": (0.0, 0.0, -16.0), "hips_turn": 14.0, "chest_turn": 34.0, "lean": 8.0, "by_key_l": 1.0, "by_key_r": 1.0,
         "hand_r": (-8.0, 66.0, 108.0), "hand_l": (54.0, -14.0, 106.0), "blade": (0.1, 1.0, 0.0), "foot_l": (4.0, 8.0, 0.0), "foot_r": (-4.0, -8.0, 0.0),
         "spins": 360.0},
        {"at": 0.9, **NOTHING, "hand_r": (-30.0, 0.0, 95.0), "hand_l": (25.0, 15.0, 100.0), "blade": (0.0, 1.0, 0.3), "spins": 360.0},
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
    # SETTING A TRAP OR A GADGET DOWN, with any weapon: down on bent knees, the left hand puts it on the floor in front of the feet, and up again. The
    # right hand keeps the weapon behind, out of the way. The device stands from the first moment, so the way down is short.
    "PM_Own_Set_Down": {"seconds": 0.7, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, "hand_r": (-30.0, 0.0, 95.0), "hand_l": (25.0, 15.0, 100.0), "blade": (0.0, 1.0, 0.3)},
        {"at": 0.18, "pelvis": (0.0, -14.0, -46.0), "hips_turn": -8.0, "chest_turn": -30.0, "lean": 60.0, "by_key_l": 1.0, "by_key_r": 1.0,
         "hand_l": (4.0, 52.0, 16.0), "hand_r": (-44.0, -16.0, 62.0), "blade": (-0.3, -0.6, 0.5), "foot_l": (0.0, 20.0, 0.0), "foot_r": (-4.0, -22.0, 0.0)},
        {"at": 0.36, "pelvis": (0.0, -14.0, -48.0), "hips_turn": -8.0, "chest_turn": -32.0, "lean": 62.0, "by_key_l": 1.0, "by_key_r": 1.0,
         "hand_l": (4.0, 54.0, 12.0), "hand_r": (-44.0, -18.0, 60.0), "blade": (-0.3, -0.6, 0.5), "foot_l": (0.0, 20.0, 0.0), "foot_r": (-4.0, -22.0, 0.0)},
        {"at": 0.7, **NOTHING, "hand_r": (-30.0, 0.0, 95.0), "hand_l": (25.0, 15.0, 100.0), "blade": (0.0, 1.0, 0.3)},
    ]},
    # THE WARHAMMER'S, 2026-12-23. 145 cm long, held 20 cm above its butt; the head is 124 cm from the right hand. `blade` is the way to the head.
    # Basic attack, one: a heavy swing down from the right shoulder.
    "PM_Own_Hammer_Down": {"seconds": 0.8, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.15, "pelvis": (-3.0, -8.0, -2.0), "hips_turn": -18.0, "chest_turn": -42.0, "lean": -5.0, **HELD, "hand_r": (-30.0, 2.0, 156.0),
         "blade": (-0.25, -0.75, 0.6), "foot_l": (0.0, 8.0, 0.0)},
        {"at": 0.3, "pelvis": (0.0, 12.0, -17.0), "hips_turn": 14.0, "chest_turn": 24.0, "lean": 30.0, **HELD, "hand_r": (0.0, 58.0, 84.0),
         "blade": (0.12, 0.84, -0.53), "foot_l": (2.0, 26.0, 0.0)},
        {"at": 0.42, "pelvis": (0.0, 13.0, -19.0), "hips_turn": 14.0, "chest_turn": 26.0, "lean": 32.0, **HELD, "hand_r": (2.0, 57.0, 80.0),
         "blade": (0.15, 0.84, -0.53), "foot_l": (2.0, 26.0, 0.0)},
        {"at": 0.8, **NOTHING, **CARRIED},
    ]},
    # Basic attack, two: a short swing back up from the left hip.
    "PM_Own_Hammer_Up": {"seconds": 0.8, "strike": 0.29, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.14, "pelvis": (4.0, -4.0, -13.0), "hips_turn": 20.0, "chest_turn": 48.0, "lean": 16.0, **HELD, "hand_r": (24.0, 26.0, 88.0),
         "blade": (0.7, -0.1, -0.65), "foot_r": (0.0, 10.0, 0.0)},
        {"at": 0.29, "pelvis": (0.0, 9.0, -8.0), "hips_turn": -6.0, "chest_turn": -4.0, "lean": 6.0, **HELD, "hand_r": (-4.0, 58.0, 112.0),
         "blade": (0.0, 0.97, 0.05), "foot_r": (0.0, 24.0, 0.0)},
        {"at": 0.42, "pelvis": (-2.0, 6.0, -2.0), "hips_turn": -14.0, "chest_turn": -40.0, "lean": -4.0, **HELD, "hand_r": (-34.0, 24.0, 150.0),
         "blade": (-0.6, 0.1, 0.8), "foot_r": (0.0, 24.0, 0.0)},
        {"at": 0.8, **NOTHING, **CARRIED},
    ]},
    # Molten Crush: overhead and down with both hands.
    "PM_Own_Hammer_Crush": {"seconds": 1.0, "strike": 0.42, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.27, "pelvis": (0.0, -9.0, 2.0), "hips_turn": -8.0, "chest_turn": -14.0, "lean": -15.0, **HELD, "hand_r": (-10.0, 2.0, 192.0),
         "blade": (0.0, -0.8, 0.45), "foot_l": (0.0, 6.0, 0.0)},
        {"at": 0.36, "foot_l": (0.0, 32.0, 6.0)},
        {"at": 0.42, "pelvis": (0.0, 22.0, -30.0), "hips_turn": 6.0, "chest_turn": 10.0, "lean": 44.0, **HELD, "hand_r": (-2.0, 74.0, 72.0),
         "blade": (0.0, 0.82, -0.57), "foot_l": (0.0, 48.0, 0.0)},
        {"at": 0.6, "pelvis": (0.0, 22.0, -33.0), "hips_turn": 6.0, "chest_turn": 10.0, "lean": 47.0, **HELD, "hand_r": (-2.0, 74.0, 68.0),
         "blade": (0.0, 0.82, -0.57), "foot_l": (0.0, 48.0, 0.0)},
        {"at": 0.8, "foot_l": (0.0, 20.0, 5.0)},
        {"at": 1.0, **NOTHING, **CARRIED},
    ]},
    # Break the World: up onto the toes with the hammer straight above, a moment's stillness, and the whole body falls into the blow.
    "PM_Own_Hammer_World": {"seconds": 1.4, "strike": 0.7, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.18, "pelvis": (0.0, -4.0, -18.0), "hips_turn": -6.0, "chest_turn": -14.0, "lean": 18.0, **HELD, "hand_r": (-22.0, 26.0, 92.0),
         "blade": (-0.2, 0.3, 0.9)},
        {"at": 0.46, "pelvis": (0.0, -2.0, 6.0), "hips_turn": 0.0, "chest_turn": -4.0, "lean": -14.0, **HELD, "hand_r": (-9.0, 4.0, 202.0),
         "blade": (0.0, -0.45, 0.9), "foot_l": (0.0, 0.0, 5.0), "foot_r": (0.0, 0.0, 5.0)},
        {"at": 0.57, "pelvis": (0.0, -3.0, 7.0), "lean": -17.0, **HELD, "hand_r": (-9.0, 0.0, 202.0), "blade": (0.0, -0.75, 0.6),
         "foot_l": (0.0, 0.0, 5.0), "foot_r": (0.0, 0.0, 5.0)},
        {"at": 0.7, "pelvis": (0.0, 24.0, -48.0), "hips_turn": 0.0, "chest_turn": 6.0, "lean": 56.0, **HELD, "hand_r": (-4.0, 82.0, 46.0),
         "blade": (0.0, 0.93, -0.36), "foot_l": (6.0, 50.0, 0.0), "foot_r": (-4.0, -12.0, 0.0)},
        {"at": 1.0, "pelvis": (0.0, 24.0, -51.0), "hips_turn": 0.0, "chest_turn": 6.0, "lean": 60.0, **HELD, "hand_r": (-4.0, 82.0, 42.0),
         "blade": (0.0, 0.93, -0.34), "foot_l": (6.0, 50.0, 0.0), "foot_r": (-4.0, -12.0, 0.0)},
        {"at": 1.4, **NOTHING, **CARRIED},
    ]},
    # Upthrust: down onto the right knee, and the hammer slammed onto the floor in front of it.
    "PM_Own_Hammer_Kneel": {"seconds": 1.1, "strike": 0.38, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.2, "pelvis": (-2.0, -4.0, 1.0), "hips_turn": -14.0, "chest_turn": -26.0, "lean": -8.0, **HELD, "hand_r": (-24.0, 4.0, 180.0),
         "blade": (-0.2, -0.7, 0.6), "foot_l": (0.0, 14.0, 5.0)},
        {"at": 0.38, "pelvis": (0.0, 0.0, -49.0), "hips_turn": 0.0, "chest_turn": 12.0, "lean": 40.0, **HELD, "hand_r": (-2.0, 66.0, 40.0),
         "blade": (0.0, 0.94, -0.35), "foot_l": (4.0, 40.0, 0.0), "foot_r": (-2.0, -46.0, 4.0)},
        {"at": 0.68, "pelvis": (0.0, 0.0, -51.0), "hips_turn": 0.0, "chest_turn": 12.0, "lean": 43.0, **HELD, "hand_r": (-2.0, 66.0, 37.0),
         "blade": (0.0, 0.94, -0.33), "foot_l": (4.0, 40.0, 0.0), "foot_r": (-2.0, -46.0, 4.0)},
        {"at": 1.1, **NOTHING, **CARRIED},
    ]},
    # Crater, as the user comes down: the hammer still behind the head, and the blow at the moment the feet land.
    "PM_Own_Hammer_Land": {"seconds": 0.9, "strike": 0.1, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, -2.0, -8.0), "lean": -16.0, **HELD, "hand_r": (-9.0, 2.0, 196.0), "blade": (0.0, -0.7, 0.6),
         "hand_l": (25.0, 15.0, 100.0)},
        {"at": 0.1, "pelvis": (0.0, 14.0, -44.0), "chest_turn": 6.0, "lean": 50.0, **HELD, "hand_r": (-4.0, 74.0, 52.0),
         "blade": (0.0, 0.92, -0.38), "foot_l": (6.0, 38.0, 0.0), "foot_r": (-6.0, -20.0, 0.0)},
        {"at": 0.42, "pelvis": (0.0, 14.0, -47.0), "chest_turn": 6.0, "lean": 53.0, **HELD, "hand_r": (-4.0, 74.0, 48.0),
         "blade": (0.0, 0.92, -0.36), "foot_l": (6.0, 38.0, 0.0), "foot_r": (-6.0, -20.0, 0.0)},
        {"at": 0.9, **NOTHING, **CARRIED},
    ]},
    # Crater's way through the air: the legs drawn up, the hammer over the head, and down in the last tenth. It ends as `_Land` strikes.
    "PM_Own_Hammer_Leap": {"seconds": 0.3, "strike": None, "goes_on": True, "lands_with": "PM_Own_Hammer_Land", "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.1, "pelvis": (0.0, -4.0, -4.0), "lean": -8.0, **HELD, "hand_r": (-14.0, 14.0, 172.0), "blade": (0.0, -0.5, 0.8),
         "foot_l": (0.0, 16.0, 22.0), "foot_r": (0.0, -14.0, 16.0)},
        {"at": 0.2, "pelvis": (0.0, -2.0, -2.0), "lean": -18.0, **HELD, "hand_r": (-9.0, 2.0, 196.0), "blade": (0.0, -0.7, 0.6),
         "foot_l": (2.0, 20.0, 34.0), "foot_r": (-2.0, -16.0, 26.0)},
        {"at": 0.3, "pelvis": (0.0, 14.0, -44.0), "chest_turn": 6.0, "lean": 50.0, **HELD, "hand_r": (-4.0, 74.0, 52.0),
         "blade": (0.0, 0.92, -0.38), "foot_l": (6.0, 38.0, 0.0), "foot_r": (-6.0, -20.0, 0.0)},
    ]},
    # Groundbreaker: one foot stamped down as the hammer goes up.
    "PM_Own_Hammer_Stamp": {"seconds": 0.8, "strike": None, "lifts": 35.0, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.2, "pelvis": (5.0, 0.0, -3.0), "chest_turn": -14.0, "lean": -6.0, **HELD, "hand_r": (-14.0, 32.0, 122.0),
         "blade": (-0.1, 0.35, 0.9), "foot_r": (0.0, 20.0, 34.0)},
        {"at": 0.34, "pelvis": (0.0, 4.0, -17.0), "chest_turn": 6.0, "lean": 10.0, **HELD, "hand_r": (-18.0, 38.0, 142.0),
         "blade": (0.0, 0.2, 1.0), "foot_r": (-2.0, 20.0, 0.0)},
        {"at": 0.5, "pelvis": (0.0, 4.0, -14.0), "chest_turn": 4.0, "lean": 4.0, **HELD, "hand_r": (-18.0, 36.0, 150.0),
         "blade": (0.0, 0.15, 1.0), "foot_r": (-2.0, 20.0, 0.0)},
        {"at": 0.8, **NOTHING, **CARRIED},
    ]},
    # A STRIKE THAT IS WIDENED TO A HALF CIRCLE: level at the height of the belly, the head leading, from far right to far left.
    "PM_Own_Hammer_Sweep": {"seconds": 1.0, "strike": 0.4, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.22, "pelvis": (-5.0, -10.0, -14.0), "hips_turn": -36.0, "chest_turn": -80.0, "lean": 10.0, **HELD, "hand_r": (-50.0, -10.0, 104.0),
         "blade": (-0.45, -0.95, 0.0), "foot_l": (0.0, 6.0, 0.0)},
        {"at": 0.32, "foot_l": (4.0, 20.0, 6.0)},
        {"at": 0.4, "through": True, "pelvis": (0.0, 14.0, -20.0), "hips_turn": 4.0, "chest_turn": 12.0, "lean": 18.0, **HELD, "hand_r": (-4.0, 66.0, 92.0),
         "blade": (-0.05, 1.0, -0.04), "foot_l": (6.0, 36.0, 0.0)},
        {"at": 0.56, "pelvis": (6.0, 13.0, -18.0), "hips_turn": 34.0, "chest_turn": 80.0, "lean": 12.0, **HELD, "hand_r": (44.0, 30.0, 104.0),
         "blade": (0.9, -0.2, 0.1), "foot_l": (6.0, 36.0, 0.0)},
        {"at": 0.76, "foot_l": (4.0, 18.0, 5.0)},
        {"at": 1.0, **NOTHING, **CARRIED},
    ]},
    # AND TO A WHOLE CIRCLE: once round, the hammer pulling the body after it. It strikes when half the turn is made.
    "PM_Own_Hammer_Round": {"seconds": 1.1, "strike": 0.4, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.18, "pelvis": (-4.0, -8.0, -16.0), "hips_turn": -30.0, "chest_turn": -70.0, "lean": 10.0, **HELD, "hand_r": (-46.0, -6.0, 100.0),
         "blade": (-0.45, -0.9, 0.0), "spins": 0.0},
        {"at": 0.29, "foot_l": (4.0, 10.0, 9.0), "foot_r": (-4.0, -10.0, 1.0)},
        {"at": 0.4, **SPINNING, "foot_l": (4.0, 10.0, 1.0), "foot_r": (-4.0, -10.0, 9.0), "spins": 180.0},
        {"at": 0.51, "foot_l": (4.0, 10.0, 9.0), "foot_r": (-4.0, -10.0, 1.0)},
        {"at": 0.62, "pelvis": (0.0, 2.0, -16.0), "hips_turn": 14.0, "chest_turn": 34.0, "lean": 10.0, **HELD, "hand_r": (10.0, 58.0, 100.0),
         "blade": (0.3, 1.0, 0.0), "foot_l": (4.0, 10.0, 0.0), "foot_r": (-4.0, -10.0, 0.0), "spins": 360.0},
        {"at": 1.1, **NOTHING, **CARRIED, "spins": 360.0},
    ]},
    # THE GREATAXE'S, 2026-12-23. 159 cm long, held 33 cm above its butt; the head is 73 to 126 cm from the right hand.
    # Basic attack, one: a level swing from the right with both hands, the hips turning with it.
    "PM_Own_Axe_Level": {"seconds": 0.8, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.16, "pelvis": (-4.0, -6.0, -9.0), "hips_turn": -26.0, "chest_turn": -62.0, "lean": 6.0, **HELD, "hand_r": (-46.0, 0.0, 116.0),
         "blade": (-0.6, -0.8, 0.25), "foot_l": (0.0, 8.0, 0.0)},
        {"at": 0.3, "through": True, "pelvis": (0.0, 9.0, -14.0), "hips_turn": 6.0, "chest_turn": 14.0, "lean": 14.0, **HELD, "hand_r": (-4.0, 60.0, 106.0),
         "blade": (-0.05, 1.0, -0.06), "foot_l": (4.0, 24.0, 0.0)},
        {"at": 0.43, "pelvis": (4.0, 8.0, -12.0), "hips_turn": 26.0, "chest_turn": 60.0, "lean": 9.0, **HELD, "hand_r": (36.0, 36.0, 112.0),
         "blade": (0.9, 0.1, 0.12), "foot_l": (4.0, 24.0, 0.0)},
        {"at": 0.8, **NOTHING, **CARRIED},
    ]},
    # Basic attack, two: the swing back, from the left.
    "PM_Own_Axe_Back": {"seconds": 0.8, "strike": 0.3, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.15, "pelvis": (4.0, -4.0, -11.0), "hips_turn": 24.0, "chest_turn": 60.0, "lean": 8.0, **HELD, "hand_r": (36.0, 24.0, 112.0),
         "blade": (0.9, -0.2, 0.1), "foot_r": (0.0, 8.0, 0.0)},
        {"at": 0.3, "through": True, "pelvis": (0.0, 9.0, -13.0), "hips_turn": -4.0, "chest_turn": -6.0, "lean": 12.0, **HELD, "hand_r": (-4.0, 60.0, 108.0),
         "blade": (0.05, 1.0, -0.04), "foot_r": (-2.0, 26.0, 0.0)},
        {"at": 0.43, "pelvis": (-4.0, 6.0, -9.0), "hips_turn": -26.0, "chest_turn": -58.0, "lean": 4.0, **HELD, "hand_r": (-48.0, 16.0, 122.0),
         "blade": (-0.9, -0.1, 0.25), "foot_r": (-2.0, 26.0, 0.0)},
        {"at": 0.8, **NOTHING, **CARRIED},
    ]},
    # Molten Cleave: one great level swing, wound up far behind the right hip, a long step into it, low over the ground.
    "PM_Own_Axe_Cleave": {"seconds": 31 / 30, "strike": 0.44, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.26, "pelvis": (-6.0, -12.0, -20.0), "hips_turn": -40.0, "chest_turn": -88.0, "lean": 14.0, **HELD, "hand_r": (-50.0, -14.0, 98.0),
         "blade": (-0.2, -1.0, -0.1), "foot_l": (0.0, 6.0, 0.0)},
        {"at": 0.36, "foot_l": (4.0, 30.0, 7.0)},
        {"at": 0.44, "through": True, "pelvis": (0.0, 20.0, -30.0), "hips_turn": 6.0, "chest_turn": 14.0, "lean": 26.0, **HELD, "hand_r": (-4.0, 78.0, 78.0),
         "blade": (-0.05, 1.0, -0.12), "foot_l": (6.0, 52.0, 0.0)},
        {"at": 0.6, "pelvis": (6.0, 20.0, -26.0), "hips_turn": 36.0, "chest_turn": 84.0, "lean": 18.0, **HELD, "hand_r": (44.0, 30.0, 96.0),
         "blade": (0.85, -0.3, 0.15), "foot_l": (6.0, 52.0, 0.0)},
        {"at": 0.8, "foot_l": (4.0, 24.0, 5.0)},
        {"at": 31 / 30, **NOTHING, **CARRIED},
    ]},
    # Pyroclasm, as it begins: wound up to the right, then round. FROM THE STRIKE ON ONE TURN TAKES HALF A SECOND, as in the next clip,
    # which begins half a second after it in the same pose. What follows that moment is only seen when no turn comes.
    "PM_Own_Axe_Spin_Begin": {"seconds": 1.0, "strike": 0.3, "goes_on": True, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.15, "pelvis": (-4.0, -8.0, -16.0), "hips_turn": -30.0, "chest_turn": -70.0, "lean": 10.0, **HELD, "hand_r": (-46.0, -6.0, 104.0),
         "blade": (-0.4, -0.9, 0.1), "spins": 0.0},
        {"at": 0.3, **SPINNING},
        {"at": 0.42, "foot_l": (4.0, 10.0, 9.0), "foot_r": (-4.0, -10.0, 1.0)},
        {"at": 0.55, "foot_l": (4.0, 10.0, 1.0), "foot_r": (-4.0, -10.0, 9.0)},
        {"at": 1.0, **SPINNING, "spins": 504.0},
    ]},
    # Each further turn: once round in half a second, and on for a fifth of a second, over which the next one blends in.
    "PM_Own_Axe_Spin": {"seconds": 0.7, "strike": None, "comes_from_another": True, "goes_on": True, "keys": [
        {"at": 0.0, **SPINNING},
        {"at": 0.12, "foot_l": (4.0, 10.0, 9.0), "foot_r": (-4.0, -10.0, 1.0)},
        {"at": 0.25, "foot_l": (4.0, 10.0, 1.0), "foot_r": (-4.0, -10.0, 9.0)},
        {"at": 0.38, "foot_l": (4.0, 10.0, 9.0), "foot_r": (-4.0, -10.0, 1.0)},
        {"at": 0.5, "foot_l": (4.0, 10.0, 1.0), "foot_r": (-4.0, -10.0, 1.0)},
        {"at": 0.7, **SPINNING, "spins": 504.0},
    ]},
    # A STRIKE THAT IS WIDENED TO A WHOLE CIRCLE: once round, and the axe comes to rest. It strikes when half the turn is made.
    "PM_Own_Axe_Round": {"seconds": 1.0, "strike": 0.36, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.16, "pelvis": (-4.0, -8.0, -16.0), "hips_turn": -30.0, "chest_turn": -70.0, "lean": 10.0, **HELD, "hand_r": (-46.0, -6.0, 104.0),
         "blade": (-0.4, -0.9, 0.1), "spins": 0.0},
        {"at": 0.26, "foot_l": (4.0, 10.0, 9.0), "foot_r": (-4.0, -10.0, 1.0)},
        {"at": 0.36, **SPINNING, "foot_l": (4.0, 10.0, 1.0), "foot_r": (-4.0, -10.0, 9.0), "spins": 180.0},
        {"at": 0.46, "foot_l": (4.0, 10.0, 9.0), "foot_r": (-4.0, -10.0, 1.0)},
        {"at": 0.56, "pelvis": (0.0, 2.0, -14.0), "hips_turn": 14.0, "chest_turn": 34.0, "lean": 8.0, **HELD, "hand_r": (10.0, 58.0, 108.0),
         "blade": (0.3, 1.0, 0.0), "foot_l": (4.0, 10.0, 0.0), "foot_r": (-4.0, -10.0, 0.0), "spins": 360.0},
        {"at": 1.0, **NOTHING, **CARRIED, "spins": 360.0},
    ]},
    # Its closing blow, out of the turn: up over the head and down. The part that is played begins just before it strikes.
    "PM_Own_Axe_Spin_End": {"seconds": 0.9, "strike": 0.12, "comes_from_another": True, "keys": [
        {"at": 0.0, **SPINNING, "pelvis": (0.0, -2.0, -4.0), "chest_turn": -10.0, "lean": -8.0, "hand_r": (-10.0, 10.0, 184.0), "blade": (-0.1, -0.5, 0.8)},
        {"at": 0.12, "pelvis": (0.0, 14.0, -40.0), "chest_turn": 8.0, "lean": 46.0, **HELD, "hand_r": (-4.0, 74.0, 60.0),
         "blade": (0.0, 0.9, -0.42), "foot_l": (6.0, 38.0, 0.0), "foot_r": (-6.0, -20.0, 0.0)},
        {"at": 0.42, "pelvis": (0.0, 14.0, -43.0), "chest_turn": 8.0, "lean": 49.0, **HELD, "hand_r": (-4.0, 74.0, 56.0),
         "blade": (0.0, 0.9, -0.4), "foot_l": (6.0, 38.0, 0.0), "foot_r": (-6.0, -20.0, 0.0)},
        {"at": 0.9, **NOTHING, **CARRIED},
    ]},
    # Infernal Plunge, as the user comes down: the axe driven into the ground, held there, and torn out again.
    "PM_Own_Axe_Bury": {"seconds": 1.1, "strike": 0.1, "comes_from_another": True, "keys": [
        {"at": 0.0, **NOTHING, "pelvis": (0.0, 2.0, -4.0), "lean": -14.0, **HELD, "hand_r": (-9.0, 6.0, 194.0), "blade": (0.0, -0.8, 0.5),
         "hand_l": (25.0, 15.0, 100.0)},
        {"at": 0.1, "pelvis": (0.0, 6.0, -52.0), "chest_turn": 4.0, "lean": 58.0, **HELD, "hand_r": (-4.0, 66.0, 62.0),
         "blade": (0.0, 0.72, -0.7), "foot_l": (10.0, 26.0, 0.0), "foot_r": (-10.0, -10.0, 0.0)},
        {"at": 0.5, "pelvis": (0.0, 6.0, -55.0), "chest_turn": 4.0, "lean": 60.0, **HELD, "hand_r": (-4.0, 66.0, 58.0),
         "blade": (0.0, 0.72, -0.7), "foot_l": (10.0, 26.0, 0.0), "foot_r": (-10.0, -10.0, 0.0)},
        {"at": 0.66, "pelvis": (0.0, -8.0, -30.0), "chest_turn": -6.0, "lean": 18.0, **HELD, "hand_r": (-10.0, 40.0, 92.0),
         "blade": (0.0, 0.85, -0.3), "foot_l": (10.0, 26.0, 0.0), "foot_r": (-10.0, -10.0, 0.0)},
        {"at": 1.1, **NOTHING, **CARRIED},
    ]},
    # Infernal Plunge's way through the air. It ends as `_Bury` strikes.
    "PM_Own_Axe_Leap": {"seconds": 0.3, "strike": None, "goes_on": True, "lands_with": "PM_Own_Axe_Bury", "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.1, "pelvis": (0.0, -2.0, -6.0), "chest_turn": -10.0, "lean": -6.0, **HELD, "hand_r": (-16.0, 14.0, 168.0),
         "blade": (-0.1, -0.5, 0.8), "foot_l": (2.0, 6.0, 26.0), "foot_r": (-2.0, -18.0, 30.0)},
        {"at": 0.2, "pelvis": (0.0, 2.0, -2.0), "chest_turn": -4.0, "lean": -16.0, **HELD, "hand_r": (-9.0, 6.0, 194.0),
         "blade": (0.0, -0.8, 0.5), "foot_l": (4.0, 10.0, 34.0), "foot_r": (-4.0, -20.0, 38.0)},
        {"at": 0.3, "pelvis": (0.0, 6.0, -52.0), "chest_turn": 4.0, "lean": 58.0, **HELD, "hand_r": (-4.0, 66.0, 62.0),
         "blade": (0.0, 0.72, -0.7), "foot_l": (10.0, 26.0, 0.0), "foot_r": (-10.0, -10.0, 0.0)},
    ]},
    # Emberhurl: once round with the axe out, and both hands let go of it as the body faces the enemy again.
    "PM_Own_Axe_Throw": {"seconds": 1.1, "strike": 0.5, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.14, "pelvis": (-4.0, -6.0, -16.0), "hips_turn": -30.0, "chest_turn": -66.0, "lean": 10.0, **HELD, "hand_r": (-46.0, -4.0, 104.0),
         "blade": (-0.5, -0.9, 0.1), "spins": 0.0},
        {"at": 0.3, "foot_l": (4.0, 10.0, 10.0)},
        {"at": 0.5, "pelvis": (0.0, 16.0, -18.0), "hips_turn": 10.0, "chest_turn": 24.0, "lean": 20.0, **HELD, "hand_r": (4.0, 74.0, 118.0),
         "blade": (0.1, 1.0, 0.0), "foot_l": (4.0, 42.0, 0.0), "foot_r": (0.0, 0.0, 0.0), "spins": 360.0},
        {"at": 0.62, "pelvis": (2.0, 18.0, -18.0), "hips_turn": 22.0, "chest_turn": 48.0, "lean": 24.0, "by_key_r": 1.0, "on_shaft": 0.0, "by_key_l": 1.0,
         "hand_r": (24.0, 68.0, 124.0), "hand_l": (42.0, 40.0, 112.0), "blade": (0.6, 0.8, 0.0), "foot_l": (4.0, 42.0, 0.0), "spins": 360.0},
        {"at": 1.1, **NOTHING, **CARRIED, "spins": 360.0},
    ]},
    # Burning Wrath: the axe beaten against the chest twice, then both arms thrown wide and the head back.
    "PM_Own_Axe_Roar": {"seconds": 1.3, "strike": None, "keys": [
        {"at": 0.0, **NOTHING, **CARRIED},
        {"at": 0.16, "pelvis": (0.0, 2.0, -8.0), "lean": 10.0, **HELD, "hand_r": (-14.0, 44.0, 118.0), "blade": (0.25, 0.25, 0.9)},
        {"at": 0.26, "pelvis": (0.0, -2.0, -6.0), "lean": -2.0, **HELD, "hand_r": (-14.0, 22.0, 122.0), "blade": (0.35, 0.05, 0.9)},
        {"at": 0.38, "pelvis": (0.0, 2.0, -9.0), "lean": 10.0, **HELD, "hand_r": (-14.0, 44.0, 118.0), "blade": (0.25, 0.25, 0.9)},
        {"at": 0.48, "pelvis": (0.0, -2.0, -6.0), "lean": 0.0, "by_key_r": 1.0, "by_key_l": 1.0, "on_shaft": 1.0, "hand_l": (14.0, 26.0, 112.0),
         "hand_r": (-14.0, 22.0, 122.0), "blade": (0.35, 0.05, 0.9)},
        {"at": 0.68, "pelvis": (0.0, 4.0, -14.0), "lean": -20.0, "by_key_r": 1.0, "by_key_l": 1.0, "on_shaft": 0.0, "hand_r": (-56.0, 14.0, 128.0),
         "hand_l": (56.0, 14.0, 120.0), "blade": (-0.6, 0.3, 0.8), "foot_l": (8.0, 6.0, 0.0), "foot_r": (-8.0, -4.0, 0.0)},
        {"at": 1.0, "pelvis": (0.0, 5.0, -15.0), "lean": -23.0, "by_key_r": 1.0, "by_key_l": 1.0, "on_shaft": 0.0, "hand_r": (-58.0, 12.0, 126.0),
         "hand_l": (58.0, 12.0, 118.0), "blade": (-0.6, 0.3, 0.8), "foot_l": (8.0, 6.0, 0.0), "foot_r": (-8.0, -4.0, 0.0)},
        {"at": 1.3, **NOTHING, **CARRIED},
    ]},
}


def every_clip():
    """`CLIPS` and those of each file `own_movements_<damage type>.py` beside this one. A name used twice stops it."""
    clips = dict(CLIPS)
    for path in sorted(pathlib.Path(__file__).parent.glob("own_movements_*.py")):
        for name, clip in importlib.import_module(path.stem).CLIPS.items():
            if name in clips:
                raise ValueError(f"{name} in {path.name} is the name of another clip")
            clips[name] = clip
    return clips
