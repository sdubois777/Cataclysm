"""The Corrupted Sentinel: a horned beast on all fours into whose tail somebody drove an iron gun barrel. Shapes and joints, no Blender in here.

HOW IT IS BUILT. The trunk is ONE smooth form through a row of cross sections: high shoulders, a deep chest, a rib cage that narrows to a thin waist.
On it lie few large masses: two shoulder blades that stand above the spine, one mass for each thigh. Small forms are only at the joints, on the tail and
at the wounds. Crust plates lie on back, shoulders and tail, each with a torn edge.

THE TAIL IS BUILT STRAIGHT, pointing backward, and is bent by its bones: so its nine segments never grow into one another. What points down here is the
OUTER side when it stands over the back, so the plates are there.

Lengths are centimetres, the front is towards minus y, the creature's left is plus x and z is up. The Imp is the measure for its surface: `imp_shapes.py`.
"""

from __future__ import annotations

from dataclasses import dataclass, field

import numpy as np
from field import Ball, Cone, Field, Tube, bone_weights, noise, spline
from imp_shapes import Grown


def v(*p):
    return np.array(p, float)


def unit(p):
    return np.asarray(p, float) / max(np.linalg.norm(p), 1e-9)


# the joints ---------------------------------------------------------------------------------------------------------------

#: The tail: where it leaves the hips, how long each segment is, how thick it is there, and how much of a segment is the gap in which the sinews show.
ROOT = v(0, 88, 88)
LENGTHS = (30, 30, 29, 28, 27, 26, 25, 24, 23)
FAT = (31, 30, 28, 26, 24.5, 23, 21.5, 20, 18.5)
GAP = 0.27
SEGMENTS = len(LENGTHS)
STARTS = ROOT[1] + np.concatenate(((0,), np.cumsum(LENGTHS)))
#: The barrel: where it leaves the flesh, how long it is from there and how thick.
GUN, GUN_LONG, GUN_THICK = STARTS[-1], 118.0, 18.0
#: The torn end of the chain: at which turn round the barrel it hangs, and how long each of its two bones is.
CHAINED, CHAIN = 92.0, 26.0

MIDDLE = {"root": v(0, 0, 0), "pelvis": v(0, 72, 88), "waist": v(0, 46, 88), "chest": v(0, 10, 94), "neck": v(0, -72, 88), "head": v(0, -100, 76), "jaw": v(0, -102, 68)}
MIDDLE |= {f"tail_{k + 1}": v(0, STARTS[k], ROOT[2]) for k in range(SEGMENTS)} | {"gun": v(0, GUN, ROOT[2])}
MIDDLE |= {f"chain_{k + 1}": v(np.sin(np.radians(CHAINED)), 0, -np.cos(np.radians(CHAINED))) * (27.0 + CHAIN * k) + (0, GUN + 9, ROOT[2]) for k in range(2)}
SIDE = {"blade": v(22, -14, 140), "upperarm": v(33, -52, 92), "forearm": v(45, -34, 58), "hand": v(44, -80, 27), "claws": v(43, -94, 9),
        "thigh": v(22, 70, 92), "calf": v(37, 42, 60), "foot": v(36, 92, 36), "toes": v(39, 78, 9)}
PARENT = {"root": None, "pelvis": "root", "waist": "pelvis", "chest": "waist", "neck": "chest", "head": "neck", "jaw": "head", "tail_1": "pelvis", "gun": f"tail_{SEGMENTS}", "chain_1": "gun", "chain_2": "chain_1",
          "blade": "chest", "upperarm": "blade", "forearm": "upperarm", "hand": "forearm", "claws": "hand", "thigh": "pelvis", "calf": "thigh", "foot": "calf", "toes": "foot"}
PARENT |= {f"tail_{k + 1}": f"tail_{k}" for k in range(1, SEGMENTS)}
JOINTS = MIDDLE | {f"{name}_{s}": p * (sign, 1, 1) for s, sign in (("l", 1), ("r", -1)) for name, p in SIDE.items()}
BONES = tuple(JOINTS)


def parent(bone):
    name, _, s = bone.rpartition("_")
    if s in ("l", "r"):
        above = PARENT[name]
        return f"{above}_{s}" if above in SIDE else above
    return PARENT[bone]


@dataclass
class Made:
    flesh: Field
    grown: list = field(default_factory=list)
    #: Places that are hot: where, how far the heat reaches, how hot it always is, when in the mortar's warning it lights up (0 at the belly to 1 in the
    #: barrel), and how hot it is then.
    hot: list = field(default_factory=list)
    eyes: list = field(default_factory=list)
    #: Where the skull lies bare: place and how far.
    bare: list = field(default_factory=list)


# forms --------------------------------------------------------------------------------------------------------------------


class Loft:
    """One smooth form through cross sections along y: at each how wide it is, and how high its middle, its top and its underside lie."""

    def __init__(self, rows, power=2.25):
        rows = np.array(rows, float)
        y, w, mid, top, low = (spline(np.stack((rows[:, 0], rows[:, k], 0 * rows[:, 0]), 1), 160)[:, 1 if k else 0] for k in range(5))
        self.y, self.w, self.mid, self.top, self.low = y, w, mid, top, low
        self.power = power

    def box(self):
        return v(-self.w.max(), self.y[0], self.low.min()), v(self.w.max(), self.y[-1], self.top.max())

    def __call__(self, p):
        y = np.clip(p[..., 1], self.y[0], self.y[-1])
        w, mid, top, low = (np.interp(y, self.y, row) for row in (self.w, self.mid, self.top, self.low))
        high = np.where(p[..., 2] > mid, top - mid, mid - low)
        k = (np.abs(p[..., 0] / w) ** self.power + np.abs((p[..., 2] - mid) / high) ** self.power) ** (1 / self.power)
        inside = (k - 1) * np.minimum(w, high)
        return np.sqrt(np.maximum(inside, 0) ** 2 + (p[..., 1] - y) ** 2) + np.minimum(inside, 0)


class Shell:
    """A curved plate round the tail's or barrel's axis: from `start` to `end`, turned to `at` degrees (0 is the outer side), `half` degrees to each side, with a torn far edge."""

    def __init__(self, start, end, at, half, near, far, thick, seed, torn=5.0):
        self.s, self.e, self.at, self.half, self.near, self.far, self.thick, self.seed, self.torn = start, end, at, half, near, far, thick, seed, torn

    def box(self):
        r = max(self.near, self.far) + self.thick
        return v(-r, self.s - 1, ROOT[2] - r), v(r, self.e + self.torn + 1, ROOT[2] + r)

    def __call__(self, p):
        x, y, z = p[..., 0], p[..., 1], p[..., 2] - ROOT[2]
        rho = np.sqrt(x * x + z * z)
        angle = (np.degrees(np.arctan2(x, -z)) - self.at + 180) % 360 - 180
        share = np.clip((y - self.s) / (self.e - self.s), 0, 1.3)
        middle = self.near + (self.far - self.near) * share**1.4
        ragged = self.torn * (noise(np.stack((angle / 14, np.full_like(angle, self.seed), 0 * angle), -1), 1.0, self.seed) + 0.6 * noise(np.stack((angle / 5, 0 * angle, 0 * angle), -1), 1.0, self.seed + 1))
        side = (np.abs(angle) - self.half * (1 - 0.35 * np.clip(share, 0, 1) ** 2) - 9 * noise(np.stack((y / 7, 0 * y + self.seed, 0 * y), -1), 1.0, self.seed + 2)) * np.radians(1) * np.maximum(rho, 4)
        edge = np.maximum(self.s - y, y - self.e - ragged)
        return np.maximum(np.maximum(np.abs(rho - middle) - self.thick * (1 - 0.35 * np.clip(share, 0, 1)), side), edge)


def slab(f: Field, place, way, wide, long, turn, thick, lift, seed, bone=None):
    """A plate of crust on the skin as it is now: thicker towards one side, its outline broken, its edge steep. `way` is how it looks outward."""
    way = unit(way)
    a = unit(np.cross((0, 0, 1) if abs(way[2]) < 0.9 else (0, 1, 0), way))
    b = np.cross(way, a)
    c, s = np.cos(np.radians(turn)), np.sin(np.radians(turn))
    a, b = a * c + b * s, b * c - a * s
    reach = max(wide, long) * 1.25
    part, p = f._part(Ball(place, reach), 0)
    q = p - np.asarray(place, float)
    x, y, deep = q @ a / wide, q @ b / long, q @ way
    angle = np.arctan2(y, x)
    ring = np.stack((np.cos(angle), np.sin(angle), 0 * angle + seed), -1)
    # FEW STRAIGHT EDGES and not a round spot: the outline is a broken many-sided figure.
    sides = 5 + seed % 3
    flat = np.cos(np.pi / sides) / np.cos((angle + seed) % (2 * np.pi / sides) - np.pi / sides)
    far = (np.hypot(x, y) - flat * (1 + 0.22 * noise(ring, 0.5, seed))) * min(wide, long)
    skin = f.d[part].copy()
    high = thick + lift * np.clip(y, -1, 1)
    plate = np.maximum(np.maximum(skin - high, far), np.abs(deep) - reach * 0.75)
    f.d[part] = np.minimum(skin, plate)
    if bone:
        f.hung.append((Ball(place, (wide * 0.6, long * 0.6, 4)), bone))


def crack(m: Made, points, thick, hot, when):
    """A deep split in the flesh that glows at its bottom: `when` it lights up at its beginning and at its end."""
    line = spline(np.asarray(points, float), max(6, 3 * len(points)))
    rng = np.random.default_rng(int(abs(line.sum()) * 7) % 9999)
    line[1:-1] += rng.uniform(-1.6, 1.6, line[1:-1].shape)
    for _ in range(3):  # onto the skin
        line = line - m.flesh.slope(line) * m.flesh.at(line)[:, None]
    row = np.interp(np.linspace(0, 1, len(line)), (0, 0.3, 0.7, 1), (0.5, 1.0, 0.85, 0.3)) * thick
    line = line - m.flesh.slope(line) * 0.35 * row[:, None]
    m.flesh.cut(Tube(line, row), 0.9)
    for k, p in enumerate(line[::2]):
        m.hot.append((p, 1.9 * thick, hot, float(np.interp(2 * k / (len(line) - 1), (0, 1), when)), 1.0))


# the parts ----------------------------------------------------------------------------------------------------------------


def _trunk(m: Made, rng):
    f = m.flesh
    #        y    wide middle top  low
    rows = ((-106, 18, 78, 96, 58), (-84, 27, 84, 117, 50), (-60, 36, 88, 137, 41), (-34, 42, 90, 147, 36), (-6, 40, 88, 137, 40), (22, 31, 88, 119, 52), (46, 22, 86, 108, 66), (66, 25, 87, 110, 66), (86, 27, 88, 114, 62), (100, 24, 88, 110, 66))
    f.add(Loft(rows), 1)
    for bone, a, b, r in (("neck", v(0, -98, 80), v(0, -78, 86), 20), ("chest", v(0, -58, 92), v(0, 6, 92), 38), ("waist", v(0, 24, 88), v(0, 42, 88), 25), ("pelvis", v(0, 60, 88), v(0, 90, 88), 27)):
        f.hung.append((Cone(a, b, r, r), bone))
    # THE NECK'S CREST runs from the hump to the skull: that is what carries so heavy a head so low.
    f.add(Tube((v(0, -34, 134), v(0, -62, 121), v(0, -86, 104), v(0, -102, 90)), (13, 17, 16, 12)), 9, "chest")
    for s in (1, -1):
        x = v(s, 1, 1)
        f.add(Tube((v(12, -44, 120) * x, v(17, -72, 98) * x, v(13, -96, 82) * x), (9, 9, 7)), 7, "neck")
        # CORDS of the neck, from behind the jaw to the shoulder and to the breast.
        for a, b, c, fat in ((v(18, -98, 84), v(30, -76, 100), v(36, -48, 122), 6.5), (v(20, -96, 74), v(33, -74, 85), v(42, -54, 100), 5.5), (v(17, -94, 64), v(24, -74, 66), v(22, -54, 62), 5.5)):
            f.add(Tube((a * x, b * x, c * x), (0.6 * fat, fat, 0.7 * fat)), 1.4, "neck")
        # RIBS: broad, flat, slanting back, only where the chest narrows to the waist.
        for k, y in enumerate((-2, 12, 25, 36)):
            wide = np.interp(y, (-6, 22, 46), (40, 31, 22)) + 0.6
            a = np.radians(np.linspace(52, 128 - 6 * k, 8))
            row = np.stack((s * wide * np.sin(a) ** 0.9, y + 11 * (a - 1.3), 88 + np.where(np.cos(a) > 0, 40 - 5 * k, 38 - 6 * k) * np.cos(a)), 1)
            f.add(Tube(row, (2.0, 2.6, 3.0, 3.1, 3.0, 2.8, 2.3, 1.4)), 2.2, "chest" if k < 2 else "waist")
    # A RIDGE OF VERTEBRAE from the hump to the tail: high over the shoulders, each leaning back; no two of one height.
    line = spline(np.array(((0, -58, 126), (0, -34, 141), (0, -6, 134), (0, 22, 117), (0, 46, 106), (0, 66, 108), (0, 84, 112)), float), 13)
    for k, p in enumerate(line):
        tall = np.interp(k, (0, 2, 5, 9, 12), (7, 11, 14, 12, 8)) * rng.uniform(0.65, 1.2)
        lean = rng.uniform(-2.5, 2.5)
        bone = "chest" if p[1] < 14 else "waist" if p[1] < 52 else "pelvis"
        f.add(Tube((p - v(0, 0, 4), p + v(lean * 0.5, 4, tall * 0.5), p + v(lean, 9, tall)), (6.0, 4.2, 1.6 if k % 4 else 3.0)), 2.0, bone)


def _shoulder(m: Made, rng, s):
    f, x = m.flesh, v(1 if s == "l" else -1, 1, 1)
    up, low, hand, claws = (JOINTS[f"{n}_{s}"] for n in ("upperarm", "forearm", "hand", "claws"))
    # THE BLADE: a broad flat bone under the skin whose upper edge stands above the spine. The barrel lies between the two.
    f.add(Ball(v(27, -31, 122) * x, (8.5, 21, 40), (-27, 9 * x[0], 0)), 3.5, f"blade_{s}")
    f.add(Tube((v(25, -8, 154) * x, v(32, -28, 128) * x, up), (4.2, 4.5, 6)), 2.0, f"blade_{s}")  # the ridge on it
    # MUSCLES one can tell apart, each a long body that runs into a cord: over the point of the shoulder, behind it, and from the breast into the arm.
    f.add(Tube((v(34, -30, 124) * x, v(46, -46, 104) * x, v(47, -47, 86) * x, up * 0.35 + low * 0.65 + v(4, -5, 0) * x), (4, 9.5, 9, 3.5)), 1.3, f"upperarm_{s}")
    f.add(Tube((v(36, -10, 122) * x, v(47, -18, 100) * x, v(50, -24, 80) * x, low + v(3, 5, 7) * x), (5, 9, 8.5, 4)), 1.3, f"upperarm_{s}")
    f.add(Tube((v(16, -78, 74) * x, v(27, -72, 80) * x, v(37, -60, 78) * x, low + v(-2, -8, 12) * x), (7, 10, 9, 4)), 1.6, "chest")
    # ONE MASS behind the arm, from the blade's hind edge to the elbow.
    f.add(Tube((v(27, -4, 122) * x, v(38, -16, 92) * x, low + v(1, 4, 6) * x), (13, 16, 10)), 5, f"upperarm_{s}")
    f.add(Tube((up, up * 0.5 + low * 0.5 + v(2, -7, 0) * x, low), (16, 14.5, 12)), 4, f"upperarm_{s}")
    f.add(Ball(low + v(1, 5, 3) * x, (8.5, 10, 9.5)), 2.5, f"forearm_{s}")
    # THE FORELEG is stretched ahead: thick below the elbow, two bones and hard cords at the wrist.
    f.add(Tube((low, low * 0.65 + hand * 0.35 + v(2, 0, 4) * x, low * 0.25 + hand * 0.75, hand), (14, 15, 12, 10.5)), 3, f"forearm_{s}")
    f.add(Tube((low + v(4, -2, 12) * x, low * 0.68 + hand * 0.32 + v(9, -3, 8) * x, low * 0.3 + hand * 0.7 + v(7, -1, 7) * x, hand + v(3, 0, 8) * x), (4.5, 8.0, 4.0, 2.4)), 1.0, f"forearm_{s}")
    f.add(Tube((low + v(8, 4, 2) * x, low * 0.6 + hand * 0.4 + v(12, 3, -1) * x, hand + v(8, 3, 1) * x), (4.5, 6.0, 2.2)), 1.0, f"forearm_{s}")
    f.add(Tube((low + v(-5, 5, -2) * x, low * 0.6 + hand * 0.4 + v(-8, 3, -1) * x, hand + v(-5, 5, 0) * x), (5, 6.5, 2.6)), 1.0, f"forearm_{s}")
    f.add(Ball(hand + v(0, 1, 1) * x, (9.5, 9.5, 9)), 2, f"hand_{s}")
    f.add(Cone(hand, claws + v(0, 2, 3) * x, 8.5, 9.5), 3, f"hand_{s}")
    _paw(m, rng, claws, s, (-32, -11, 12, 34), 26, 6.2, f"claws_{s}", 14)


def _paw(m: Made, rng, ball, s, ways, long, thick, bone, claw):
    """Long splayed toes, each with a knuckle that stands up and a claw that goes down into the stone."""
    f, side = m.flesh, 1 if s == "l" else -1
    for k, degrees in enumerate(ways):
        a = np.radians(degrees + rng.uniform(-3, 3) + 4)
        way = v(np.sin(a) * side, -np.cos(a), 0)
        out = long * (0.86, 1.05, 1.0, 0.84)[k] * rng.uniform(0.94, 1.06)
        root = ball + v(np.sin(a) * side * thick * 1.1, 0, 1)
        knuckle, end = root + way * out * 0.45 + v(0, 0, 5.5), root * (1, 1, 0) + way * out + v(0, 0, 4.0)
        f.add(Tube((root, knuckle, end), (thick * 1.0, thick * 0.92, thick * 0.66)), 1.4, bone)
        f.add(Ball(knuckle + v(0, 0, 0.8), (thick * 0.95, thick * 1.05, thick * 0.85)), 1.0, bone)
        row = np.array((end - way * 2 + v(0, 0, 1.2), end + way * claw * 0.38 + v(0, 0, 3.0), end + way * claw * 0.80 + v(0, 0, 0.2), end + way * claw * 1.05 - v(0, 0, 5.5)))
        m.grown.append(Grown("claw", row, np.array((3.6, 3.7, 2.5, 0.2)) * thick / 5.6, bone))


def _haunch(m: Made, rng, s):
    f, x = m.flesh, v(1 if s == "l" else -1, 1, 1)
    hip, knee, hock, toes = (JOINTS[f"{n}_{s}"] for n in ("thigh", "calf", "foot", "toes"))
    # ONE MASS FOR THE THIGH, flat to the side, from the hip bone to the knee.
    f.add(Ball(v(27, 64, 79) * x, (15, 25, 35), (38, 8 * x[0], 0)), 5, f"thigh_{s}")
    f.add(Tube((hip, hip * 0.4 + knee * 0.6 + v(3, -2, 2) * x, knee), (17, 15, 10.5)), 4, f"thigh_{s}")
    f.add(Ball(v(20, 58, 112) * x, (7, 11, 6), (20, 24 * x[0], 0)), 3, "pelvis")  # the hip bone stands out
    f.add(Ball(knee + v(0, -2.5, 1) * x, (8.5, 9, 9.5)), 2.5, f"calf_{s}")
    f.add(Tube((knee, knee * 0.6 + hock * 0.4 + v(1, 3, 1) * x, hock), (12, 12, 7.2)), 3, f"calf_{s}")
    f.add(Tube((knee + v(0, 12, 6) * x, hock + v(0, 3, 3) * x), (6, 2.6)), 1.2, f"calf_{s}")  # the long sinew to the heel
    f.add(Tube((v(33, 82, 96) * x, v(41, 74, 78) * x, v(42, 58, 64) * x, knee + v(4, 6, 0) * x), (5, 9, 8, 3)), 1.3, f"thigh_{s}")
    f.add(Tube((v(33, 52, 104) * x, v(42, 48, 84) * x, knee + v(3, -3, 6) * x), (4, 8, 4)), 1.3, f"thigh_{s}")
    f.add(Tube((knee + v(5, 2, -4) * x, knee * 0.6 + hock * 0.4 + v(6, 2, -2) * x, hock + v(4, -2, 0) * x), (4, 6, 2.2)), 1.0, f"calf_{s}")
    f.add(Ball(hock + v(0, 2.5, 1) * x, (7.2, 8.4, 7.6)), 1.6, f"foot_{s}")
    f.add(Tube((hock, toes + v(0, 2, 3) * x), (7.8, 9.0)), 2, f"foot_{s}")
    _paw(m, rng, toes, s, (-30, -9, 13, 33), 23, 5.6, f"toes_{s}", 12)


def _plates(m: Made):
    """Few and large, only on shoulders, back and hips; between them the burnt flesh shows."""
    f = m.flesh
    for s, x, seeds in (("l", 1, (3, 4, 5, 6)), ("r", -1, (11, 13, 14, 9))):
        turn = 12 * x
        slab(f, v(37 * x, -36, 128), (x, -0.15, 0.35), 17, 21, 12 + turn, 2.6, 1.8, seeds[0], f"blade_{s}")
        slab(f, v(39 * x, -10, 108), (x, 0.3, 0.3), 13, 15, 40 + turn, 2.2, 1.6, seeds[1], f"upperarm_{s}")
        slab(f, v(40 * x, 66, 92), (x, 0.1, 0.35), 15, 18, -18 + turn, 2.4, 1.8, seeds[2], f"thigh_{s}")
        slab(f, v(20 * x, 18, 114), (0.7 * x, 0, 1), 11, 13, 8 - turn, 2.0, 1.3, seeds[3], "waist")
    slab(f, v(-17, 42, 104), (-0.6, 0, 1), 8, 10, 30, 1.8, 1.0, 21, "waist")
    slab(f, v(14, -66, 116), (0.6, -0.4, 1), 10, 12, 0, 2.0, 1.3, 23, "neck")
    slab(f, v(48, -56, 58), (1, -0.2, 0.3), 8, 12, 50, 1.8, 1.0, 26, "forearm_l")


#: As `HEAD_LOOKED_AT` in `imp_shapes.py`.
HEAD_LOOKED_AT = {"at": (0, 25, -8), "back": -9.0, "half": 52, "far": 40.0}


class Head:
    """The head's own directions: side, ahead and up, from the joint at the back of the skull. It looks down; its jaw hangs open."""

    size, pitch, gape = 1.20, 24.0, 27.0

    def __init__(self):
        a = np.radians(self.pitch)
        self.ways = np.array(((1, 0, 0), (0, -np.cos(a), -np.sin(a)), (0, -np.sin(a), np.cos(a))))

    def __call__(self, side, ahead, up):
        return JOINTS["head"] + self.size * (v(side, ahead, up) @ self.ways)

    def ball(self, place, radii, turn=0.0):
        return Ball(self(*place), np.array(radii, float) * self.size, (self.pitch, 0, turn))

    def jaw(self, side, along, up=0.0):
        a = np.radians(self.gape)
        return self(side + 0.05 * along, 0 + along * np.cos(a) + up * np.sin(a), -8 - along * np.sin(a) + up * np.cos(a))


def _head(m: Made, rng):
    """A long heavy skull: bare bone on its left side, burnt flesh on its right."""
    f, h = m.flesh, Head()
    z = h.size
    f.add(h.ball((0, 3, 4), (16.5, 18, 14)), 3, "head")
    f.add(Tube((h(0, 12, 10), h(0, 27, 6.5), h(0, 42, 3.5)), z * v(9, 6.5, 4.6)), 1.6, "head")
    f.add(Tube((h(0, 12, -1), h(0, 34, -5), h(0, 52, -6)), z * v(10, 8, 7.5)), 2, "head")
    for x in (1, -1):
        # THE LONG UPPER JAW is broad and blunt, with a hollow along its side.
        f.add(Tube((h(x * 8, 14, -2), h(x * 8.5, 34, -5), h(x * 7.0, 54, -6)), z * v(7.5, 6.4, 7.0)), 1.4, "head")
        f.add(Tube((h(x * 4, 26, 11), h(x * 11, 19, 14.5), h(x * 18, 8, 11)), z * v(2.8, 4.4, 3.4)), 1.0, "head")  # the brow
        f.add(Tube((h(x * 16.5, -2, -3), h(x * 20, 10, -5), h(x * 17, 22, -6), h(x * 10, 31, -7)), z * v(3.6, 3.6, 3.4, 2.4)), 1.0, "head")  # the cheek bone, free of the skull
        f.cut(h.ball((x * 13.5, 18.5, 5.5), (6.6, 7.4, 6.4)), 0.8)
        f.cut(h.ball((x * 17, 6.0, 2.0), (4.4, 8, 5.0)), 0.8)  # behind the socket the skull is hollow
        f.cut(h.ball((x * 15.5, 31, 1.5), (4.0, 8, 3.4), -8 * x), 1.0)
        f.cut(h.ball((x * 3.6, 58, 0.5), (3.0, 7.0, 4.4)), 0.6)  # the nose is open bone
        eye = h(x * 10.8, 17.0, 5.0)
        m.eyes.append(eye)
        turn = np.radians(np.linspace(18, 162, 9))  # a ball
        m.grown.append(Grown("eye", eye + np.cos(turn)[:, None] * -3.5 * h.ways[1], 3.5 * np.sin(turn), "head"))
        # THE JAW: two heavy, deep beams that meet at a blunt chin.
        f.add(Tube((h(x * 15.5, -3, -2), h.jaw(x * 15, 3, -3), h.jaw(x * 13, 22, -5), h.jaw(x * 10, 40, -4), h.jaw(x * 4, 54, -2)), z * v(5.5, 8.0, 7.6, 6.8, 7.4)), 1.4, "jaw")
        f.add(Tube((h.jaw(x * 13.5, 12, 0), h.jaw(x * 11, 34, 1), h.jaw(x * 5, 52, 2.5)), z * v(4.6, 4.4, 4.8)), 1.2, "jaw")
    f.cut(Tube((h(0, 20, -12), h(0, 50, -13)), z * v(7, 4.5)), 1.0)  # the roof of the mouth
    # THE RIGHT SIDE HAS KEPT ITS FLESH: a slab of muscle from the temple to the jaw, in torn strings at its end.
    f.add(h.ball((-14, 0, -4), (6.5, 12, 12)), 2.5, "head")
    for a, b, r in ((h(-17, 6, 3), h.jaw(-13, 16, 1), 2.6), (h(-16, 12, -4), h.jaw(-11.5, 25, 1), 1.8), (h(-18, -2, 0), h.jaw(-15, 8, 0), 3.2), (h(-13, 26, -4), h.jaw(-9.5, 33, 2), 1.2)):
        f.add(Tube(np.array((a, (a + b) / 2 + v(-1.5, 0, 0), b)), z * v(r, 0.7 * r, r)), 1.2, "jaw")
    slab(f, h(-8, 34, 4), h.ways[2] + v(-0.6, 0, 0), 9, 13, 20, 1.8, 0.8, 31, "head")
    m.bare += [(h(14, 6, 6), 16 * z), (h(9, 34, 0), 15 * z), (h(6, 54, 0), 13 * z), (h.jaw(12, 30, -2), 13 * z), (h.jaw(7, 50, 0), 10 * z)]
    # FEW LARGE TEETH, uneven; two are missing.
    for side, along, long, r in ((7.5, 55, 21, 4.4), (-7.5, 55, 14, 4.0), (11.5, 44, 11, 3.2), (-11.5, 43, 16, 3.6), (12.6, 32, 13, 3.4), (-12.8, 30, 9, 3.0), (12.8, 22, 8, 2.8)):
        root = h(side, along, -9)
        m.grown.append(Grown("tooth", np.array((root, root + z * long * (0.92 * -h.ways[2] + 0.18 * h.ways[1]))), np.array((r, 0.2)) * z, "head"))
    for side, along, long, r in ((7.0, 50, 17, 4.3), (-7.5, 49, 19, 4.4), (11.6, 36, 11, 3.2), (-12.2, 33, 13, 3.3), (13.6, 21, 9, 2.8)):
        root = h.jaw(side, along, 2.5)
        way = unit(h.jaw(side * 1.1, along + 2, 12) - root)
        m.grown.append(Grown("tooth", np.array((root, root + z * long * way)), np.array((r, 0.2)) * z, "jaw"))
    # THE HORNS: one whole and as thick as a wrist, the other broken off short.
    bend = spline(np.column_stack((np.array((h(9, 2, 12), h(20, -4, 20), h(34, -3, 26), h(44, 9, 26), h(43, 27, 22), h(33, 42, 23))), z * np.array((7.6, 7.2, 6.2, 4.8, 3.0, 0.3)))), 18)
    m.grown.append(Grown("horn", bend[:, :3], np.maximum(bend[:, 3], 0.2), "head"))
    m.grown.append(Grown("horn", np.array((h(-9, 2, 12), h(-18, -3, 19), h(-26, -3, 23))), z * np.array((7.4, 6.9, 5.8)), "head", (0.0, 0.4)))
    for x in (1, -1):
        f.add(h.ball((x * 10, 2, 13), (8.5, 8.5, 6)), 1.5, "head")  # what the horn grows out of
    # SLAG runs out of the mouth.
    for along, side, long in ((52, 1, 12), (40, -8, 9), (48, -5, 6)):
        a = h.jaw(side, along, -8)
        f.add(Tube(np.array((a, a - v(0, 0, long * 0.6), a - v(0.5, -0.5, long))), (2.0, 1.1, 1.5)), 1.0, "jaw")
        m.hot.append((a - v(0, 0, long * 0.4), 6.0, 0.5, 0.0, 0.7))
    m.hot.append((h.jaw(0, 22, 3), 15.0, 0.9, 0.0, 1.0))
    f.add(Tube((h.jaw(0, 8, -1), h.jaw(0, 30, -2), h.jaw(0, 46, -1)), z * v(9, 7, 4)), 2, "jaw")  # it lies in the jaw
    # A CLOSED WALL behind the teeth, so that nobody sees the ground through the head (`openings.py`): the throat, and slag heaped up on the tongue.
    f.add(Ball((h(0, 9, -9) + h.jaw(0, 10, 0)) / 2, z * v(14, 9.5, 11), (h.pitch, 0, 0)), 1.0, "jaw")
    f.add(Ball(h.jaw(0, 25, 3.5), z * v(9.5, 15, 7.5), (h.pitch + h.gape, 0, 0)), 1.0, "jaw")
    f.add(Ball(h(0, 25, -13), z * v(11, 17, 8), (h.pitch + 0.5 * h.gape, 0, 0)), 1.0, "jaw")


def _tail(m: Made, rng):
    """Segments like a scorpion's: a ring of burnt flesh, then a gap where only the core and its sinews go on; over each gap reaches a torn plate."""
    f, z = m.flesh, ROOT[2]
    axis = v(0, 1, 0)
    for k in range(SEGMENTS):
        a, long, r, bone = STARTS[k], LENGTHS[k], FAT[k], f"tail_{k + 1}"
        after = FAT[k + 1] if k + 1 < SEGMENTS else GUN_THICK
        solid = long * (1 - GAP)
        middle = v(0, a, z)
        f.add(Tube((middle - axis * 3, middle + axis * long * 0.5, middle + axis * (long + 3)), (r * 0.66, r * 0.68, after * 0.68)), 2, bone)
        f.add(Tube((middle + axis * 2.5, middle + axis * solid * 0.55, middle + axis * (solid - 1)), (r * 0.80, r * 0.93, r * 0.86)), 1.5, bone)
        # A HARD LIP at the end of the ring, broken in places.
        for turn in np.arange(0, 360, 45) + rng.uniform(-9, 9, 8):
            if rng.random() < 0.8:
                w = np.radians(turn)
                f.add(Ball(middle + v(np.sin(w) * r * 0.90, solid - 2.5, -np.cos(w) * r * 0.90), (r * 0.34, 3.4, r * 0.34)), 1.6, bone)
        # SINEWS cross the gap; two are torn.
        for n, turn in enumerate(np.arange(0, 360, 36) + rng.uniform(-10, 10, 10)):
            w = np.radians(turn)
            way = v(np.sin(w), 0, -np.cos(w))
            t = rng.uniform(1.3, 2.4) * r / 24
            row = np.array((middle + way * r * 0.80 + axis * (solid - 3), middle + way * r * 0.70 + axis * (solid + long * GAP * 0.5), middle + way * after * 0.80 + axis * (long + 4)))
            if n in (3, 7) and k % 2:
                row[2] = row[1] + way * 4 + axis * 2
            f.add(Tube(row, (t * 1.3, t * 0.9, t * 1.3)), 0.8, bone)
        # THE PLATES: a broad one outside, smaller ones to the sides, none of one length.
        last = a + solid + long * GAP * rng.uniform(0.35, 0.95)
        f.add(Shell(a + 1, last, rng.uniform(-10, 10), rng.uniform(46, 58), r * 0.90, r * 1.17, 2.3, 40 + k), 0.8, bone)
        for side in (1, -1):
            if (k * 2 + side) % 5 != 2:
                f.add(Shell(a + rng.uniform(2, 5), last - rng.uniform(1, 7), side * rng.uniform(98, 112), rng.uniform(26, 34), r * 0.90, r * 1.08, 1.9, 60 + 2 * k + side), 0.8, bone)
        # A SPUR on every second one.
        if k % 2 == 0:
            root = middle + v(rng.uniform(-3, 3), solid * 0.55, -r * 0.95)
            m.grown.append(Grown("horn", np.array((root, root + v(0, 5, -r * 0.34), root + v(rng.uniform(-3, 3), 13, -r * 0.56))), np.array((5.4, 3.6, 0.3)) * r / 27, bone, (0.3, 1.0)))
    # THE TAIL GROWS OUT OF THE HIPS without a step.
    f.add(Cone(v(0, 66, z), v(0, 96, z), 25, 29), 8, "pelvis")


def _gun(m: Made, rng):
    """The flesh that has grown over the root of the barrel. The iron itself is in `sentinel_iron.py`."""
    f, z, r = m.flesh, ROOT[2], GUN_THICK
    at = lambda y, turn=0.0, out=0.0: v(np.sin(np.radians(turn)) * out, GUN + y, z - np.cos(np.radians(turn)) * out)  # noqa: E731
    for y in (30, 44, 58, 72):
        m.hot.append((at(y), r * 0.9, 1.0 - 0.012 * (y - 30), 0.86 + 0.0033 * (y - 30), 1.0))
    # THE FLESH HAS GROWN OVER IT: a torn collar, and fingers that hold it as far as the second hoop.
    f.add(Tube((at(-12), at(0), at(7)), (r * 1.10, r * 1.34, r * 1.12)), 3, "gun")
    for turn, far, t in ((8, 46, 4.4), (57, 27, 5.6), (104, 58, 3.8), (160, 33, 5.0), (213, 50, 4.2), (262, 24, 5.8), (318, 40, 4.6)):
        swing = rng.uniform(-14, 14)
        row = np.array([at(far * s, turn + swing * s, r * o) for s, o in ((-0.1, 1.15), (0.35, 1.26), (0.7, 1.28), (1.0, 1.20))])
        f.add(Tube(spline(row, 7), t * np.array((1.5, 1.3, 1.05, 0.95, 0.8, 0.62, 0.3))), 2.0, "gun")


def _cracks(m: Made):
    """Four deep ones. In the mortar's warning they light up one after another: belly, flank, hip, along the tail, barrel."""
    crack(m, ((26, -20, 50), (38, -4, 64), (40, 12, 80), (31, 28, 86), (24, 46, 98)), 4.2, 1.0, (0.0, 0.22))
    crack(m, ((-27, -6, 50), (-40, 8, 70), (-34, 24, 78), (-24, 42, 92), (-26, 62, 106)), 4.2, 1.0, (0.05, 0.32))
    crack(m, ((36, 52, 108), (44, 68, 92), (36, 86, 84)), 3.4, 0.9, (0.24, 0.34))
    crack(m, ((-30, -60, 122), (-42, -46, 104), (-50, -30, 92)), 3.6, 0.8, (0.10, 0.20))
    # ALONG THE TAIL three gaps smoulder on one side; in the warning the light stands in the gaps between the segments, one after another.
    for k in range(SEGMENTS):
        y = STARTS[k] + LENGTHS[k] * (1 - GAP / 2)
        for turn in range(0, 360, 30):
            w = np.radians(turn)
            m.hot.append((v(np.sin(w) * FAT[k] * 0.66, y, ROOT[2] - np.cos(w) * FAT[k] * 0.66), 0.32 * FAT[k], (0.42, 0.0, 0.10, 0.36, 0.0, 0.0, 0.30, 0.06, 0.0)[k] * (0.3 + 0.7 * (np.sin(w + 2.1 * k) > 0)), 0.36 + 0.5 * k / SEGMENTS, 0.85))


def made() -> Made:
    rng = np.random.default_rng(77)
    m = Made(Field((-76, -184, -3), (76, GUN + 68, 172), 1.35))
    _trunk(m, rng)
    for s in ("l", "r"):
        _shoulder(m, rng, s)
        _haunch(m, rng, s)
    _head(m, rng)
    _tail(m, rng)
    _plates(m)
    _gun(m, rng)
    _cracks(m)
    return m


def weights(hung, corners, faces, rounds=3) -> np.ndarray:
    """The share of each bone of `BONES` in each corner, evened out over its neighbours; four at most."""
    names, share = bone_weights(hung, corners, 3.0, 99)
    pairs = np.array([(f[k], f[(k + 1) % len(f)]) for f in faces for k in range(len(f))])
    for _ in range(rounds):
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
