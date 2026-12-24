"""The Imp's body in numbers, no Blender in here: a burnt, starved animal whose back has burst, put together from parts.

THE JOINTS ARE OUR OWN, `JOINTS` and `PARENT`, the same for every imp, so that one set of movements fits all. They stand even on both sides;
that an imp stands crooked comes from its parts and from the way it is posed. The front is towards minus y, the creature's left is plus x, the
lengths are centimetres. `pack` draws the parts for as many imps as wanted: no two get the same ones.

EVERY IMP HAS ITS OWN SKIN AND ALL SHARE ONE PICTURE of burnt crust. What is different from place to place is written into the corners: how open
it lies, how hot it is and how thick the ash is (`colours`). Only the burst back, the chest and the mouth are ever hot.
"""

from __future__ import annotations

from dataclasses import dataclass, field

import numpy as np
from field import Ball, Cone, Field, Tube, bone_weights, noise, spline


def v(*p):
    return np.array(p, float)


#: The bones of the middle and of the left side: where each starts. The right side is the left one turned over.
MIDDLE = {"root": v(0, 0, 0), "pelvis": v(0, 16, 50), "spine_1": v(0, 18, 62), "spine_2": v(0, 12, 79), "spine_3": v(0, -3, 89), "neck": v(0, -17, 82), "head": v(0, -29, 70), "jaw": v(0, -27, 67),
          "tail_1": v(0, 22, 48), "tail_2": v(0, 36, 40), "tail_3": v(0, 50, 31)}
SIDE = {"collar": v(5, 0, 91), "upperarm": v(19, -5, 85), "forearm": v(33, 5, 57), "hand": v(29, -14, 32), "claws": v(29, -18, 27), "thumb": v(26, -16, 29),
        "thigh": v(9, 16, 48), "calf": v(17, -4, 33), "foot": v(13, 19, 16), "toes": v(15, 6, 4)}
PARENT = {"root": None, "pelvis": "root", "spine_1": "pelvis", "spine_2": "spine_1", "spine_3": "spine_2", "neck": "spine_3", "head": "neck", "jaw": "head", "tail_1": "pelvis", "tail_2": "tail_1", "tail_3": "tail_2",
          "collar": "spine_3", "upperarm": "collar", "forearm": "upperarm", "hand": "forearm", "claws": "hand", "thumb": "hand", "thigh": "pelvis", "calf": "thigh", "foot": "calf", "toes": "foot"}
JOINTS = MIDDLE | {f"{name}_{s}": p * (sign, 1, 1) for s, sign in (("l", 1), ("r", -1)) for name, p in SIDE.items()}
BONES = tuple(JOINTS)


def parent(bone):
    name, _, s = bone.rpartition("_")
    if s in ("l", "r"):
        above = PARENT[name]
        return f"{above}_{s}" if above in SIDE else above
    return PARENT[bone]


#: The parts, and how often each lies in the pile that a pack is drawn from.
PARTS = {
    "head": {"long_jaw": 1, "crushed": 1, "torn_jaw": 1, "ridged": 1},
    "horns": {"stumps": 3, "one_broken": 3, "swept": 2, "curled": 1, "upright": 1},
    "back": {"split": 1, "crater": 1, "ribs_out": 1},
    "arm": {"claw": 1, "boulder": 1, "spur": 1},
    "heavy": {"l": 1, "r": 1},
    "tail": {"none": 1, "stump": 1, "hook": 1, "whip": 1},
    "wound": {"none": 1, "ribs": 1, "finger": 1, "thigh": 1, "shoulder": 1},
    "tone": {"black": 1, "brown": 1, "grey": 1},
}


@dataclass
class Imp:
    head: str = "long_jaw"
    horns: str = "one_broken"
    back: str = "split"
    arm: str = "claw"
    heavy: str = "r"
    tail: str = "stump"
    wound: str = "none"
    tone: str = "black"
    seed: int = 1

    def parts(self):
        return tuple(getattr(self, k) for k in PARTS)


def pack(count: int, seed: int = 0) -> list[Imp]:
    """Imps for a pack. Each kind of part is dealt out like cards, so that all of them turn up and none too often."""
    rng = np.random.default_rng(seed)
    hands = {}
    for kind, cards in PARTS.items():
        pile = [name for name, many in cards.items() for _ in range(many)]
        dealt = []
        while len(dealt) < count:
            dealt += rng.permutation(pile).tolist()
        hands[kind] = dealt[:count]
    imps, seen = [], set()
    for k in range(count):
        one = Imp(**{kind: hands[kind][k] for kind in PARTS}, seed=int(rng.integers(1, 10**6)))
        while one.parts() in seen:
            one.head, one.tail = (str(rng.choice(list(PARTS[n]))) for n in ("head", "tail"))
        seen.add(one.parts())
        imps.append(one)
    return imps


@dataclass
class Grown:
    """A horn, claw or tooth: a row of points, how thick it is at each, the bone it stands on and which part of its picture it shows."""

    kind: str
    row: np.ndarray
    thick: np.ndarray
    bone: str
    shown: tuple = (0.0, 1.0)


@dataclass
class Made:
    field: Field
    grown: list = field(default_factory=list)
    hot: list = field(default_factory=list)  # place, how far the heat reaches, how hot
    cold: list = field(default_factory=list)  # place and how far: never hot
    eyes: list = field(default_factory=list)  # where the coals in the sockets lie
    heavy: str = "r"


# the head -----------------------------------------------------------------------------------------------------------------


#: Each head: how large, how far it looks down, how far the mouth is open, how long and how broad the jaws, how far the lower one hangs to a side.
HEADS = {"long_jaw": (1.24, 16, 44, 14.5, 1.08, 0.0), "crushed": (1.24, 8, 52, 11.5, 1.30, 0.0), "torn_jaw": (1.20, 18, 56, 13.5, 1.12, 4.0), "ridged": (1.26, 22, 38, 13.5, 1.0, 0.0)}


#: What `openings.py` takes for the head: its middle in its own directions, where it ends behind its joint, how wide the picture is and how far the head reaches.
HEAD_LOOKED_AT = {"at": (0, 4, -3), "back": -6.0, "half": 24, "far": 19.0}


class Head:
    """The head's own directions: side, ahead and up, in centimetres from the joint at the back of the skull."""

    def __init__(self, kind):
        self.size, self.pitch, self.gape, self.long, self.broad, self.askew = HEADS[kind]
        a = np.radians(self.pitch)
        self.ways = np.array(((1, 0, 0), (0, -np.cos(a), -np.sin(a)), (0, -np.sin(a), np.cos(a))))

    def __call__(self, side, ahead, up):
        return JOINTS["head"] + self.size * (np.array((side * self.broad, ahead, up), float) @ self.ways)

    def ball(self, place, radii):
        return Ball(self(*place), np.array(radii, float) * self.size * (self.broad, 1, 1), (self.pitch, 0, 0))

    def jaw(self, x, along, up=0.0):
        """A point of the lower jaw: how far to the side, how far from the hinge, how far above its line."""
        a = np.radians(self.gape)
        return self(x + self.askew * along / self.long, -3 + along * np.cos(a) + up * np.sin(a), -2.0 - along * np.sin(a) + up * np.cos(a))


def _head(one: Imp, m: Made, rng):
    f, h = m.field, Head(one.head)
    jaw, size = h.long, h.size
    f.add(h.ball((0, -2.0, 3.2), (6.0, 7.0, 4.8)), 2.5, "head")
    f.add(Tube(np.array((h(0, 2, 3.2), h(0, 9, 3.0), h(0, jaw - 2.5, 1.6))), np.array((4.4, 3.1, 2.7)) * size), 2.0, "head")
    f.add(h.ball((0, 5.0, 0.6), (4.8, 6.5, 2.4)), 1.6, "head")
    f.add(Cone(h(-2.2, jaw - 3, 1.2), h(2.2, jaw - 3, 1.0), 2.1 * size, 1.9 * size), 1.6, "head")
    for side in (1, -1):
        # THE BROW and the cheekbone stand far out over deep eye sockets.
        high, thick = rng.uniform(-0.9, 0.7), rng.uniform(0.8, 1.2)
        f.add(Tube(np.array((h(side * 2.6, 8.6, 4.4), h(side * 5.2, 4.2, 6.7 + high), h(side * 8.4, -0.6, 6.2 + 0.5 * high))), np.array((1.0, 2.2 * thick, 1.7)) * size), 2.2, "head")
        f.add(Tube(np.array((h(side * 3.4, 10.5, 0.4), h(side * 8.0, 5.5, -0.2), h(side * 8.2, -2.5, 0.6))), np.array((1.3, 1.9, 1.7)) * size), 1.4, "head")
        torn = one.head == "torn_jaw" and side < 0
        f.add(Tube(np.array((h(side * 6.6, -3, 1.0), h.jaw(side * 6.6, 1.5), h.jaw(side * 5.6, 0.45 * jaw), h.jaw(side * 2.4, 0.96 * jaw))), np.array((2.2, 2.7, 2.3, 1.8)) * size), 1.8, "jaw")
        if not torn:
            f.add(Tube(np.array((h(side * 5.8, 3.6, -1.4), h.jaw(side * 5.8, 0.42 * jaw, 1.0))), (1.3, 1.1)), 1.6, "jaw")
    f.add(Cone(h.jaw(-2.2, 0.95 * jaw), h.jaw(2.2, 0.95 * jaw), 2.1 * size, 1.9 * size), 1.4, "jaw")
    f.add(Tube(np.array((JOINTS["neck"] + v(0, -1, -4), h.jaw(0, 0.35 * jaw, -1.0))), (3.2, 2.0)), 2.5, "jaw")
    if one.head == "crushed":
        f.cut(h.ball((-4.6, 1.5, 9.4), (4.4, 6.0, 4.0)), 1.2)
    if one.head == "ridged":
        for k in range(5):
            f.add(Cone(h(0, 9 - 4.0 * k, 5.2 + 0.7 * k), h(0.5 * (-1) ** k, 7.0 - 4.2 * k, 9.0 + 0.9 * k), 2.0, 0.9), 1.4, "head")
    for side in (1, -1):
        # THE SOCKET is open upwards and outwards: the game looks down on them, and the eye has to be seen from there.
        f.cut(h.ball((side * 5.7, 7.6, 3.6), (2.8, 3.4, 2.7)), 0.6)
        f.cut(h.ball((side * 6.9, 8.0, 5.4), (2.5, 2.9, 2.6)), 0.9)
        # THE TEMPLES are sunken: from above the skull is narrow behind the brows.
        f.cut(h.ball((side * 7.0, -3.5, 7.2), (2.8, 3.6, 3.0)), 1.2)
        f.cut(h.ball((side * 1.3, jaw - 2.0, 2.9), (0.95, 2.2, 1.3)), 0.4)
    # A CLOSED WALL behind the eyes and behind the teeth, and a floor in the lower jaw: nobody sees the ground through a head (`openings.py`).
    for side in (1, -1):
        f.add(Tube(np.array((h(side * 4.0, 10.0, -0.2), h(side * 5.6, 6.4, -0.6), h(side * 6.0, 1.0, 0.0), h(side * 5.6, -3.0, 0.2))), np.array((1.3, 1.9, 2.5, 2.4)) * size), 0.6, "head")
    f.add(Tube(np.array((h(0, 1.5, -1.0), (h(0, 1.0, -2.5) + h.jaw(0, 1.8)) / 2, h.jaw(0, 2.2, -0.4))), 3.0 * size), 0.6, "jaw")
    for side in (1, -1):
        f.add(Tube(np.array((h(side * 4.2, 0.5, -1.0), h.jaw(side * 4.4, 1.6, -0.2))), 2.5 * size), 0.6, "jaw")
    f.add(Ball(h.jaw(0, 0.5 * jaw, -1.0), np.array((4.9 * h.broad, 0.56 * jaw, 1.5)) * size, (h.pitch + h.gape, 0, 0)), 0.5, "jaw")
    # TEETH: short, thick and hooked, of any length, some broken off. They stand in two rows that do not meet.
    for lower in (False, True):
        for side in (1, -1):
            for k in range(5):
                t = (k + rng.uniform(0.2, 0.8)) / 5
                if rng.random() < 0.12:
                    continue
                along, x = 3.5 + (jaw - 4.6) * t, side * np.interp(t, (0, 0.7, 1), (5.0, 3.6, 1.5))
                long, broken = rng.uniform(3.0, 4.4) * (1.35 if k == 4 - lower else 1.0) * (0.8 if t < 0.3 else 1), rng.random() < 0.28
                if lower:
                    root, tip = h.jaw(x, along + 2.2, 0.4), h.jaw(x * 1.02, along + 1.0, 1.8 + long)
                else:
                    root, tip = h(x, along, -0.8), h(x * 0.98, along - 1.4, -2.0 - long)
                bend = (root + tip) / 2 + v(side * 0.5, -0.9, 0)
                row, thick = np.array((root, bend, tip)), np.array((1.45, 1.10, 0.12))
                if broken:
                    row, thick = np.array((root, bend * 0.75 + root * 0.25, bend * 0.8 + tip * 0.2)), np.array((1.45, 1.25, 0.95))
                m.grown.append(Grown("tooth", row, thick, "jaw" if lower else "head", (0.0, 0.55 if broken else 1.0)))
    # A COAL in each socket, brightest in the middle.
    for side in (1, -1):
        eye = h(side * 5.02, 6.55, 3.42)
        m.cold.append((eye, 7.0))
        m.eyes.append(eye)
        looks = (h(side * 0.62, 0.55, 0.56) - h(0, 0, 0)) / h.size
        looks /= np.linalg.norm(looks)
        m.grown.append(Grown("eye", eye + np.outer((-1.7, -0.9, 0.3, 1.3, 1.9), looks), np.array((1.0, 1.6, 1.75, 1.2, 0.35)), "head"))
    _horns(one, m, h, rng)
    m.hot.append((h(0, 6.0, -5.5), 9.0, 1.0))


HORNS = {
    # Rows of points in the head's own directions, and how thick the root is. A row that ends early is a broken horn.
    "stumps": (((6, -3, 5), (9, -5, 7), (11, -7, 8)), ((-6, -3, 5), (-9, -4, 8), (-10, -5, 10)), (2.9, 2.6), (0.42, 0.34)),
    "one_broken": (((6, -3, 4), (12, -5, 5), (17, 0, 4), (18, 7, 7)), ((-6, -3, 5), (-10, -6, 7), (-12, -8, 8)), (2.8, 3.0), (1.0, 0.4)),
    "swept": (((6, -3, 5), (10, -10, 8), (12, -17, 8), (11, -23, 11)), ((-6, -3, 5), (-10, -9, 9), (-12, -15, 10), (-12, -18, 13)), (2.6, 2.6), (1.0, 0.8)),
    "curled": (((6, -4, 4), (13, -9, 4), (17, -4, -1), (14, 4, -3), (11, 5, 1)), ((-6, -4, 4), (-13, -8, 5), (-16, -3, 0), (-14, 3, -1)), (3.1, 3.1), (1.0, 0.75)),
    "upright": (((6, -2, 5), (12, -5, 11), (15, -10, 18), (12, -13, 25)), ((-6, -2, 5), (-12, -6, 11), (-15, -12, 16), (-16, -16, 19)), (2.8, 2.8), (1.0, 0.85)),
}


def _horns(one, m, h, rng):
    left, right, thick, whole = HORNS[one.horns]
    rows = [(left, thick[0], whole[0]), (right, thick[1], whole[1])]
    if rng.random() < 0.5:
        rows = [([(-x, y, z) for x, y, z in row], t, w) for row, t, w in rows]
    for row, root, share in rows:
        points = spline([h(*p) for p in row], 6 if share < 0.5 else 8)
        t = np.linspace(0, share, len(points))
        m.grown.append(Grown("horn", points, root * (1 - 0.94 * t**1.4) * (1 + 0.07 * np.sin(t * 30)), "head", (0.0, share)))
        m.field.add(Cone(points[0], points[1], root * 1.45, root * 1.1), 1.6, "head")


# the trunk ----------------------------------------------------------------------------------------------------------------


def _trunk(one: Imp, m: Made, rng):
    f = m.field
    line = spline([MIDDLE[n] for n in ("pelvis", "spine_1", "spine_2", "spine_3", "neck", "head")], 40)
    lean = rng.uniform(1.5, 3.5) * (1 if one.heavy == "r" else -1)
    line[:, 0] += lean * np.sin(np.linspace(0, np.pi * 1.5, 40))  # the backbone is crooked, the joints are not
    ahead = np.gradient(line, axis=0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    under = np.cross((1.0, 0, 0), ahead)
    under *= np.sign((under * (0, -0.6, -1)).sum(1))[:, None]
    owner = ("pelvis", "spine_1", "spine_2", "spine_3", "neck")
    thick = np.interp(np.arange(40), (0, 8, 20, 30, 39), (4.6, 3.2, 4.4, 4.8, 3.6))
    for k, bone in enumerate(owner):
        cut = slice(8 * k, min(8 * k + 9, 40))
        f.add(Tube(line[cut], thick[cut]), 3, bone)
    wide, deep = 17.0, 16.0
    # THE CHEST: a cage that stands clear of a sunken belly. The ribs lie outside a thin core, so that each one shows.
    for k, share, bone in ((19, 0.80, "spine_2"), (23, 0.98, "spine_2"), (27, 0.92, "spine_3")):
        f.add(Ball(line[k] + under[k] * deep * 0.46, (wide * share * 0.68, deep * 0.50, deep * 0.44)), 3, bone)
    gone = 1 if rng.random() < 0.5 else -1
    for k in range(7):
        i = 13.5 + 2.4 * k
        p = np.array([np.interp(i, np.arange(40), line[:, n]) for n in range(3)])
        d, h = under[int(i)], ahead[int(i)]
        grow = np.interp(k, (0, 2, 4, 6), (0.82, 1.0, 1.0, 0.78))
        for side in (1, -1):
            end = (112, 126, 150, 158, 160, 156, 150)[k] + rng.uniform(-8, 8)
            if one.wound == "ribs" and side == gone and k in (1, 2, 3):
                end = rng.uniform(42, 66)
            a = np.radians(np.linspace(8, end, 8))
            rib = p + side * (wide * grow * np.sin(a))[:, None] * v(1, 0, 0) + (deep * grow * 0.60 * (1 - np.cos(a)))[:, None] * d - (4.0 * np.sin(a / 1.6))[:, None] * h
            f.add(Tube(rib, np.array((1.7, 1.75, 1.7, 1.65, 1.6, 1.5, 1.35, 1.0)) * rng.uniform(0.88, 1.2)), 0.8, "spine_1" if k < 1 else "spine_2" if k < 5 else "spine_3")
    f.add(Ball(line[7] + under[7] * 2.0, (6.2, 5.2, 7.5)), 4, "spine_1")
    f.add(Ball(MIDDLE["pelvis"] + (0, 0, -1), (9.0, 6.0, 5.5)), 4, "pelvis")
    for side in (1, -1):
        f.add(Tube(MIDDLE["pelvis"] + np.array(((side * 2, 5, 5), (side * 8, 3, 7), (side * 11, -4, 3))), (2.0, 2.5, 1.8)), 2, "pelvis")
    # THE KNOBS of the lower back, before the burst, and the few spines of the neck.
    for k in (3, 6, 9, 12, 34):
        here = line[k] - under[k] * 4.6
        tip = here - under[k] * rng.uniform(2.5, 5) - ahead[k] * rng.uniform(1.5, 4)
        f.add(Cone(line[k] - under[k] * 1.5, here, 2.8, 2.2), 1.8, owner[min(k // 8, 4)])
        f.add(Cone(here, tip, 2.2, 0.8), 1.2, owner[min(k // 8, 4)])
    {"split": _split, "crater": _crater, "ribs_out": _ribs_out}[one.back](m, rng, line, ahead, under)
    chest = (MIDDLE["spine_3"] + MIDDLE["spine_2"]) / 2 + v(0, -5, -8)
    m.hot.append((chest, 15.0, 0.60))
    _tail(one, m, rng)


def _plate(m, root, tip, thick, bone):
    """A slab of crust that the burst has stood on end."""
    m.field.add(Cone(root, root * 0.45 + tip * 0.55, thick, thick * 0.72), 2.0, bone)
    m.field.add(Cone(root * 0.45 + tip * 0.55, tip, thick * 0.72, thick * 0.2), 1.0, bone)


def _bone_at(i):
    return "spine_1" if i < 13 else "spine_2" if i < 24 else "spine_3"


def _split(m, rng, line, ahead, under):
    """Burst along the backbone: one long torn trench with slabs of crust standing up on both sides."""
    for k in range(10):
        i, side = 15 + int(1.7 * k), 1 if k % 2 else -1
        root = line[i] + v(side * rng.uniform(9.5, 12), 0, 0) - under[i] * 1.5
        high = rng.uniform(8, 17) * np.interp(i, (15, 23, 30), (0.9, 1.1, 0.6))
        tip = root - under[i] * high + v(side * rng.uniform(4, 9), 0, 0) - ahead[i] * rng.uniform(1, 8)
        _plate(m, root, tip, rng.uniform(3.2, 4.8), _bone_at(i))
    way = np.arange(15, 33)
    trench = line[way] - under[way] * 5.0 + v(1, 0, 0) * (1.6 * np.sin(way * 0.8))[:, None]
    m.field.cut(Tube(trench, np.interp(way, (15, 20, 26, 32), (2.0, 7.6, 9.2, 2.6))), 1.4)
    _coals(m, rng, [line[i] + under[i] * rng.uniform(1, 2.5) + v(s * rng.uniform(2.5, 6), 0, 0) for i in (20, 23, 26, 29) for s in (1, -1)])
    _bars(m, rng, line, under, (18, 22, 26, 30), 10.0)
    m.hot.append((line[26] + under[26] * 1.0, 13.0, 1.0))
    m.hot.append((line[20] - under[20] * 1.0, 9.5, 0.75))


def _coals(m, rng, places):
    """Single coals at the bottom of the hollow, of any size, so that the light comes from between them."""
    for place in places:
        far = rng.uniform(1.9, 3.3)
        m.field.add(Ball(place, far * rng.uniform(0.75, 1.15, 3), tuple(rng.uniform(0, 90, 3))), 0.4, "spine_2")


def _bars(m, rng, line, under, places, wide):
    """What still crosses the hollow: the bare backbone and the broken roots of a few ribs. Against the glow they are black bars."""
    way = np.arange(places[0] - 3, min(places[-1] + 5, 36))
    m.field.add(Tube(line[way] - under[way] * 1.2, 2.0 + 0.6 * (way % 3 == 0)), 1.0, "spine_2")
    for i in places:
        for side in (1, -1):
            share = 1.0 if rng.random() < 0.6 else rng.uniform(0.35, 0.6)
            a = np.array((0.0, 0.5, 1.0))[:, None] * share
            m.field.add(Tube(line[i] - under[i] * (1.2 + 3.4 * np.sin(a * 1.9)) + v(side * wide, 0, 0) * a, (1.9, 1.7, 1.3)), 0.8, _bone_at(i))


def _crater(m, rng, line, ahead, under):
    """Blown out in one place, high on one side: a round hole with a ring of broken slabs."""
    side = 1 if rng.random() < 0.5 else -1
    middle = line[26] - under[26] * 5.0 + v(side * 4, 0, 0)
    for k in range(8):
        a = k * np.pi / 4 + rng.uniform(-0.25, 0.25)
        way = np.cos(a) * v(1, 0, 0) + np.sin(a) * ahead[26]
        root = middle + way * 11.0 + under[26] * (3.5 - 1.5 * abs(np.cos(a)))
        _plate(m, root, root + way * rng.uniform(3, 8) - under[26] * rng.uniform(6, 16) * (0.55 if np.sin(a) > 0.5 else 1.0), rng.uniform(3.2, 4.8), "spine_3" if np.sin(a) > 0.2 else "spine_2")
    m.field.cut(Ball(middle, (9.0, 10.0, 8.0)), 1.5)
    _coals(m, rng, [middle + under[26] * rng.uniform(5.5, 7) + v(x * 3.6 + rng.uniform(-1, 1), 0, 0) + ahead[26] * (y * 4.0 + rng.uniform(-1, 1)) for x in (-1, 0, 1) for y in (-1, 0, 1)])
    _bars(m, rng, line, under, (21, 24, 27, 30), 9.0)
    m.hot.append((middle + under[26] * 6.0, 11.0, 1.0))
    m.hot.append((line[17] - under[17] * 3.5, 4.0, 0.35))


def _ribs_out(m, rng, line, ahead, under):
    """The ribs have been driven out through the back: long broken ends stand up in two uneven rows over a deep hollow."""
    way = np.arange(17, 31)
    m.field.cut(Tube(line[way] - under[way] * 5.0 + v(1.5, 0, 0), np.interp(way, (17, 24, 30), (3.4, 9.4, 4.0))), 1.4)
    _coals(m, rng, [line[i] + under[i] * rng.uniform(1, 2.5) + v(1.5 + s * rng.uniform(2.5, 5.5), 0, 0) for i in (20, 23, 26, 29) for s in (1, -1)])
    _bars(m, rng, line, under, (19, 23, 27), 9.0)
    for k in range(5):
        i = 16 + 3 * k
        for side in (1, -1):
            if rng.random() < 0.12:
                continue
            long = rng.uniform(9, 20) * np.interp(k, (0, 2, 4), (0.8, 1.15, 0.8))
            root = line[i] + v(side * rng.uniform(9, 11), 0, 0) - under[i] * 1.0
            a = np.array((0.0, 0.35, 0.7, 1.0))[:, None]
            row = root - under[i] * long * a + v(side * 0.55 * long, 0, 0) * np.sin(a * 2.0) - ahead[i] * long * 0.35 * a**2
            m.field.add(Tube(row, np.array((2.5, 2.0, 1.6, 0.9)) * rng.uniform(0.9, 1.15)), 1.4, _bone_at(i))
    m.hot.append((line[25] + under[25] * 1.0, 13.5, 1.0))


TAILS = {"stump": ((0, 21, 48), (2, 29, 46), (4, 36, 41)), "hook": ((0, 21, 49), (-3, 32, 44), (-7, 43, 36), (-4, 52, 35), (2, 55, 41)), "whip": ((0, 21, 49), (3, 33, 42), (9, 45, 30), (5, 58, 19), (-6, 67, 15))}


def _tail(one, m, rng):
    if one.tail == "none":
        return
    side = 1 if rng.random() < 0.5 else -1
    points = spline([v(x * side, y, z) for x, y, z in TAILS[one.tail]], 16)
    share = np.linspace(0, 1, 16)
    thick = (3.6 if one.tail == "stump" else 3.4) * (1 - 0.72 * share) * (1 + 0.14 * np.sin(share * 26))
    # ITS THREE BONES each move the points behind them, so that it swings and lies on the floor.
    on = ["pelvis" if p[1] < 23 else f"tail_{min(int(1 + (p[1] - 22) / 14), 3)}" for p in points]
    for bone in dict.fromkeys(on):
        mine = [k for k, name in enumerate(on) if name == bone]
        upto = min(mine[-1] + 2, len(points))
        if upto - mine[0] > 1:
            m.field.add(Tube(points[mine[0] : upto], thick[mine[0] : upto]), 2.5, bone)
    if one.tail != "stump":
        end = points[-1] - points[-2]
        end /= np.linalg.norm(end)
        m.grown.append(Grown("horn", np.array((points[-1] - end, points[-1] + end * 3.5 + v(0, 0, 0.8), points[-1] + end * 7)), np.array((1.5, 1.2, 0.1)), on[-1]))


# the limbs ----------------------------------------------------------------------------------------------------------------


#: How thick the two arms are, how much longer the heavy one is than its bones, and how large each hand.
LIGHT, HEAVY = 0.80, 1.60


def _arm(one: Imp, m: Made, rng, s):
    f, side, heavy = m.field, 1 if s == "l" else -1, one.heavy == s
    t = HEAVY if heavy else LIGHT
    up, low, hand = (JOINTS[f"{n}_{s}"].copy() for n in ("upperarm", "forearm", "hand"))
    s3 = MIDDLE["spine_3"]
    collar, upper, fore, palm = (f"{n}_{s}" for n in ("collar", "upperarm", "forearm", "hand"))
    f.add(Cone(s3 + v(side * 5, 3, 2), up + v(-side * 2, 4, 2), 3.2, 3.8), 3, collar)
    f.add(Ball(s3 * 0.45 + up * 0.55 + v(0, 8, 0), (7.4, 3.0, 8.5), (24, 0, side * 14)), 3, collar)
    f.add(Ball(up + v(side * 1.5 * heavy, 0, 1.5 * heavy), np.array((5.0, 5.4, 5.0)) * (0.55 + 0.5 * t)), 4, upper)
    f.add(Tube(np.array((up, up * 0.62 + low * 0.38 + v(side * 0.8, 1, 0), low)), np.array((3.7, 3.1, 2.3)) * t), 2.5, upper)
    f.add(Tube(np.array((up + v(0, 3.2, -1) * t, up * 0.45 + low * 0.55 + v(0, 3.4, 0) * t, low + v(0, 1.8, 1) * t)), np.array((1.5, 1.2, 1.0)) * t), 1.0, upper)
    f.add(Ball(low + v(0, 1.2, 0), 3.4 * (0.3 + 0.7 * t)), 1.8, fore)
    way = (hand - low) / np.linalg.norm(hand - low)
    # THE HEAVY FOREARM swells towards the hand like a club; the light one is two bones and a sinew.
    swell = np.array((2.7, 4.2, 4.4, 3.2)) if heavy else np.array((2.6, 3.3, 2.3, 2.1))
    f.add(Tube(np.array((low, low * 0.7 + hand * 0.3 + v(side * 1.0, 0.8, 0), low * 0.3 + hand * 0.7, hand)), swell * t), 2, fore)
    if not heavy:
        f.add(Tube(np.array((low + v(-side * 2.0, 1, 0), hand + v(-side * 1.6, 0, 0.5))), (1.3, 1.1)), 1.0, fore)
    f.add(Ball(hand + way * (2.0 + 2.5 * heavy), np.array((4.0, 4.2, 3.6)) * (0.35 + 0.72 * t)), 2, palm)
    if heavy:
        _weight(one, m, rng, side, up, low, hand, way, t, fore)
    lost = int(rng.integers(0, 3)) if one.wound == "finger" and not heavy else -1
    for k, across in enumerate((-1.0, 0.0, 1.0, 1.25)):
        thumb = k == 3
        long = (21.0 if heavy else 14.0) * (0.70 if thumb else (0.92, 1.06, 0.95)[k]) * rng.uniform(0.92, 1.08)
        goes = v(across * side * (0.50 if not thumb else -0.95), -0.55, -0.80)
        goes /= np.linalg.norm(goes)
        spread = (0.35 + 0.75 * t) * (3.1 if heavy else 2.6)
        root = hand + way * (3.0 + 2.0 * heavy) + v(across * spread * side * (1 if not thumb else -1), 0, 0)
        knuckle = root + goes * long * 0.36 + v(0, -1.2, 0.6)
        joint = root + goes * long * 0.66
        bone, big = (f"thumb_{s}" if thumb else f"claws_{s}"), 0.30 + 0.72 * t
        if k == lost:
            f.add(Cone(root, root * 0.6 + knuckle * 0.4, 2.2 * big, 1.7 * big), 1.2, bone)
            continue
        for p in (knuckle, joint):
            p[2] = max(p[2], 2.2 * big)
        f.add(Tube(np.array((root, knuckle, joint)), np.array((2.3, 1.75, 1.5)) * big), 0.9, bone)
        # A CLAW is short, thick and hooked back; some have lost their point.
        back = v(-goes[0] * 0.3, 0.55, -0.55)
        hook = np.array((joint + (knuckle - joint) * 0.3, joint + goes * long * 0.17 + v(0, -1.1, 0.3), joint + goes * long * 0.36 + v(0, -0.6, 0), joint + goes * long * 0.47 + back * long * 0.26))
        hook[:, 2] = np.maximum(hook[:, 2], (1.6, 1.2, 0.8, 0.3))
        thick, shown = np.array((1.42, 1.34, 0.86, 0.08)) * big, 1.0
        if rng.random() < 0.25:
            hook[3], thick[3], shown = hook[2] * 0.75 + hook[3] * 0.25, 0.62 * big, 0.7
        m.grown.append(Grown("claw", hook, thick, bone, (0.0, shown)))


def _weight(one, m, rng, side, up, low, hand, way, t, fore):
    """What the heavy arm carries: nothing but its claws, boulders of crust, or a spur of bone behind the elbow."""
    f = m.field
    if one.arm == "boulder":
        for _ in range(7):
            p = low + (hand - low) * rng.uniform(0.1, 0.95) + v(side * rng.uniform(1, 5), rng.uniform(-3, 4), rng.uniform(-1, 3))
            f.add(Ball(p, rng.uniform(3.0, 5.0, 3), rng.uniform(0, 90, 3)), 1.2, fore)
    elif one.arm == "spur":
        _plate(m, low + v(0, 1, 0), low + v(side * 4, 15, 9), 4.2, fore)
        _plate(m, low * 0.7 + hand * 0.3 + v(side * 3, 3, 0), low * 0.7 + hand * 0.3 + v(side * 9, 11, 5), 3.4, fore)
    else:
        for k in range(3):
            p = low + (hand - low) * (0.25 + 0.28 * k) + v(side * 3.5, 1, 1)
            _plate(m, p, p + v(side * rng.uniform(4, 7), rng.uniform(1, 4), rng.uniform(3, 7)), 3.2, fore)


def _leg(one: Imp, m: Made, rng, s):
    f, side = m.field, 1 if s == "l" else -1
    hip, knee, heel, toe = (JOINTS[f"{n}_{s}"] for n in ("thigh", "calf", "foot", "toes"))
    thigh, calf, foot, toes = (f"{n}_{s}" for n in ("thigh", "calf", "foot", "toes"))
    f.add(Tube(np.array((hip, hip * 0.6 + knee * 0.4 + v(side * 1.0, 1.5, 0), knee)), (5.0, 4.3, 2.6)), 3, thigh)
    f.add(Tube(np.array((hip + v(0, 4.5, -1), hip * 0.45 + knee * 0.55 + v(0, 4.6, -1), knee + v(0, 2.6, 0))), (1.8, 1.4, 1.1)), 1.0, thigh)
    f.add(Ball(knee + v(0, -0.8, 0.4), (3.4, 3.6, 3.9)), 1.8, calf)
    f.add(Tube(np.array((knee, knee * 0.65 + heel * 0.35 + v(0, 1.4, 0), heel)), (2.6, 2.6, 1.7)), 1.6, calf)
    f.add(Ball(heel, (2.5, 3.0, 2.6)), 1.5, foot)
    f.add(Cone(heel, toe + v(0, 2, 0), 2.3, 2.6), 1.8, foot)
    for across in (-1, 0.05, 1):
        root, tip = toe + v(across * 1.8, 0, -0.4), toe + v(across * 5.0, -8.5 + abs(across) * 2, 0)
        tip[2] = 1.7
        f.add(Tube(np.array((root, (root + tip) / 2 + v(0, 0, 1.6), tip)), (2.4, 2.1, 1.7)), 1.2, toes)
        m.grown.append(Grown("claw", np.array((tip + v(0, 1.2, 0.3), tip + v(across * 0.7, -2.6, 0.7), tip + v(across * 1.1, -5.0, -1.3))), np.array((1.6, 1.35, 0.12)), toes))


def made(one: Imp) -> Made:
    """The whole creature: the skin as a field with its bones, what stands on it, and where it is hot."""
    rng = np.random.default_rng(one.seed)
    m = Made(Field((-62, -78, -2), (62, 76, 124), 0.6), heavy=one.heavy)
    _trunk(one, m, rng)
    for s in ("l", "r"):
        _arm(one, m, rng, s)
        _leg(one, m, rng, s)
    _head(one, m, rng)
    if one.wound == "thigh":
        s = "l" if rng.random() < 0.5 else "r"
        m.field.cut(Ball(JOINTS[f"thigh_{s}"] * 0.55 + JOINTS[f"calf_{s}"] * 0.45 + v(5 if s == "l" else -5, 1, 2), (3.0, 4.5, 3.2)), 1.0)
    if one.wound == "shoulder":
        x = -1 if one.heavy == "l" else 1
        m.field.cut(Ball(JOINTS["upperarm_l"] * (x, 1, 1) + v(3.5 * x, 0, 4.5), (3.6, 5.0, 3.4)), 1.2)
    return m


# what the corners know -------------------------------------------------------------------------------------------------------


def colours(m: Made, corners, away, seed) -> np.ndarray:
    """Red: how open the place lies. Green: how hot it is. Blue: how thick the ash is. Alpha: 0 for the eyes, else from 0.2, bare flesh, to 1, thick crust."""
    corners, away = np.asarray(corners, float), np.asarray(away, float)
    # ONLY THE SKIN KNOWS how open it lies; the slope of the light mesh can point a little into the fine one.
    open_ = m.field.shade(corners + 0.3 * away, away, (2.0, 4.0, 8.0))
    heat = np.zeros(len(corners))
    for place, far, most in m.hot:
        near = np.linalg.norm(corners - place, axis=1) / far
        heat = np.maximum(heat, most * np.clip(1.25 - near, 0, 1) ** 1.3)
    for place, far in m.cold:
        heat *= np.clip(np.linalg.norm(corners - place, axis=1) / far * 2 - 1, 0, 1)
    heat *= np.clip((0.78 - open_) * 2.8, 0, 1)  # what lies in the open has cooled
    # UNEVEN: brightest deep in one place, dead in others and at the edges.
    heat *= np.clip(0.55 + 1.30 * noise(corners, 7, seed + 3) + 0.35 * noise(corners, 2.6, seed + 4), 0.05, 1)
    skull = np.clip(1.5 - np.linalg.norm(corners - JOINTS["head"] - (0, -5, 5), axis=1) / 11, 0, 1)
    ash = np.clip(0.70 * away[:, 2] - 0.05 + 0.75 * noise(corners, 9, seed + 5) + 0.3 * noise(corners, 3, seed + 6), 0, 1) * np.clip(open_ * 1.4 - 0.2, 0, 1) * np.clip((corners[:, 2] - 8) / 40, 0.15, 1)
    # HEAD AND BODY HAVE ONE COLOUR: the owner's word of 2026-12-23. Dry ash lies thin on all that looks up, thicker only along the upper EDGES of back and brow,
    # so that the body is read on a dark floor.
    edge = np.clip((m.field.at(corners - 4.0 * away) / 4.0 + 1 - 0.10) / 0.35, 0, 1) * np.clip(away[:, 2] * 1.6 + 0.1, 0, 1) * np.clip((corners[:, 2] - 45) / 25, 0, 1)
    ash = np.maximum(0.45 * ash * (1 - 0.8 * skull), (0.85 - 0.30 * skull) * edge * np.clip(0.75 + 0.9 * noise(corners, 5, seed + 9), 0, 1))
    # THE CRUST HAS HELD on the back, the skull and the heavy arm. On the inner sides, the belly and the legs most of it has come off.
    held = 0.30 + 0.48 * away[:, 2] + 0.22 * away[:, 1] + 0.75 * noise(corners, 9, seed + 7) + 0.25 * noise(corners, 3.5, seed + 8)
    held += 0.45 * np.clip((corners[:, 2] - 70) / 25, -0.8, 1) + 0.35 * near_arm(corners, m.heavy)
    held -= 0.62 * np.clip(skull * 1.3, 0, 1)  # as much burnt flesh shows on the head as on the arms
    # THE EYES' LIGHT falls on what lies round them and is turned to them: the edge of the socket and a little of the cheek.
    for eye in m.eyes:
        to = eye - corners
        far = np.linalg.norm(to, axis=1)
        heat = np.maximum(heat, 0.30 * np.clip(1 - (far - 1.6) / 5.5, 0, 1) ** 1.6 * np.clip(0.35 + (to * away).sum(1) / np.maximum(far, 1e-6), 0, 1))
    held = np.maximum(held, np.clip(heat * 5, 0, 1))  # what burns is coal, not flesh
    return np.stack((np.clip(open_, 0, 1), heat, ash * (1 - np.clip(heat * 3, 0, 1)), 0.2 + 0.8 * np.clip(held, 0, 1)), 1)


def near_arm(corners, s):
    """1 on the forearm and hand of that side, 0 some way off."""
    a, b = JOINTS[f"forearm_{s}"], JOINTS[f"claws_{s}"]
    return np.clip(1.6 - Cone(a, b, 0, 0)(corners) / 9, 0, 1)


def weights(m: Made, corners, faces) -> np.ndarray:
    """The share of each bone of `BONES` in each corner: from the shapes it was made of, evened out over its neighbours."""
    names, share = bone_weights(m.field.hung, corners, 2.6, 99)
    pairs = np.array([(f[k], f[(k + 1) % len(f)]) for f in faces for k in range(len(f))])
    for _ in range(3):
        total, many = share.copy(), np.ones(len(share))
        for a, b in (pairs.T, pairs.T[::-1]):
            np.add.at(total, a, share[b])
            np.add.at(many, a, 1)
        share = total / many[:, None]
    limit = np.sort(share, 1)[:, -4][:, None]
    share = np.where((share >= limit) & (share > 0.02), share, 0)
    out = np.zeros((len(corners), len(BONES)))
    out[:, [BONES.index(n) for n in names]] = share / share.sum(1, keepdims=True)
    return out


# standing ---------------------------------------------------------------------------------------------------------------------


def _about(axis, degrees):
    x, y, z = np.asarray(axis, float) / np.linalg.norm(axis)
    c, s = np.cos(np.radians(degrees)), np.sin(np.radians(degrees))
    k = np.array(((0, -z, y), (z, 0, -x), (-y, x, 0)))
    return np.eye(3) + s * k + (1 - c) * k @ k


#: One foot before the other, both flat on the floor: the foot turns back what the thigh and the calf turned.
LEGS = (("thigh_l", "x", -15), ("calf_l", "x", 2.5), ("foot_l", "x", 12.5), ("thigh_r", "x", 13), ("calf_r", "x", -6.5), ("foot_r", "x", -6.5))
#: How an imp stands whose right arm is the heavy one: bone, axis, degrees. Plus about X leans back, plus about Y tips to its right.
STAND = (("pelvis", "y", 5), ("spine_2", "y", 6), ("spine_3", "y", 5), ("neck", "z", 14), ("neck", "x", 6), ("head", "y", -16), ("head", "x", 16), ("upperarm_r", "x", -10), ("forearm_r", "x", -14), ("hand_r", "x", 26),
         ("upperarm_l", "y", -14), ("upperarm_l", "x", 14), ("forearm_l", "x", -20), ("hand_l", "x", -6), *LEGS)


def varied(stand, seed):
    """The same way of standing a little otherwise, so that a pack does not stand like soldiers. The feet stay where they are."""
    rng = np.random.default_rng(seed)
    return stand + tuple((bone, axis, float(rng.uniform(-most, most))) for bone, axis, most in (("spine_2", "z", 9), ("spine_3", "y", 6), ("neck", "z", 20), ("neck", "x", 5), ("head", "y", 10), ("head", "z", 10), ("upperarm_l", "x", 16), ("upperarm_r", "x", 16), ("forearm_l", "x", 12), ("forearm_r", "x", 12)))


def turned_over(stand):
    """The same way of standing with left and right exchanged."""
    other = {"_l": "_r", "_r": "_l"}
    return tuple((bone[:-2] + other[bone[-2:]] if bone[-2:] in other else bone, axis, degrees if axis == "x" else -degrees) for bone, axis, degrees in stand)


def posed(corners, share, stand):
    """The corners in a way of standing. The lower foot is put on the floor."""
    turns = {}
    for bone, axis, degrees in stand:
        turns[bone] = _about({"x": (1, 0, 0), "y": (0, 1, 0), "z": (0, 0, 1)}[axis], degrees) @ turns.get(bone, np.eye(3))
    where = {}
    for bone in BONES:
        above = parent(bone)
        m, at = where[above] if above else (np.eye(3), np.zeros(3))
        here = at + m @ (JOINTS[bone] - (JOINTS[above] if above else 0))
        where[bone] = (m @ turns.get(bone, np.eye(3)), here)
    out = np.zeros_like(corners)
    for k, bone in enumerate(BONES):
        m, at = where[bone]
        out += share[:, k : k + 1] * ((corners - JOINTS[bone]) @ m.T + at)
    out[:, 2] -= np.percentile(out[:, 2], 0.3) - 0.3
    return out
