"""What the pictures of the skill bar are made of: a dagger, a warhammer, a gloved hand, a cloaked figure, stone. Numbers only, no Blender.

Lengths are centimetres. A weapon points along +Z and the hand holds the origin. A figure stands on the origin and looks toward -Y.
"""

from __future__ import annotations

import numpy as np
from field import Ball, Cone, Field, Tube, _rotation, noise, ridges, spline


class Box:
    """A box with rounded edges: `half` its half sizes, `turn` in degrees about x, y and z."""

    def __init__(self, centre, half, edge=0.6, turn=(0, 0, 0)):
        self.c, self.h, self.e, self.m = np.array(centre, float), np.array(half, float), edge, _rotation(turn)

    def box(self):
        reach = np.abs(self.m) @ self.h
        return self.c - reach, self.c + reach

    def __call__(self, p):
        q = np.abs((p - self.c) @ self.m) - self.h + self.e
        return np.sqrt((np.maximum(q, 0) ** 2).sum(-1)) + np.minimum(q.max(-1), 0) - self.e


class Blade:
    """A two-edged blade along +Z: `wide` and `thick` are half sizes at the heights `at`; across, it is a flat diamond with a groove."""

    def __init__(self, at, wide, thick, groove=(0, 0), aside=None):
        self.at, self.wide, self.thick, self.groove, self.aside = np.array(at, float), wide, thick, groove, aside

    def box(self):
        w, t = max(self.wide), max(self.thick)
        return np.array((-w - 2, -t, self.at[0])), np.array((w + 2, t, self.at[-1]))

    def __call__(self, p):
        z = p[..., 2]
        w, t = np.interp(z, self.at, self.wide), np.interp(z, self.at, self.thick)
        x = p[..., 0] - (np.interp(z, self.at, self.aside) if self.aside is not None else 0)
        w = np.maximum(w, 0.02)
        y = np.abs(p[..., 1])
        d = (np.abs(x) / w + y / np.maximum(t, 0.02) - 1) * w * t / np.hypot(w, np.maximum(t, 0.02))
        inside = (z > self.groove[0]) & (z < self.groove[1])
        d = np.where(inside, np.maximum(d, y - t * (0.42 + 0.5 * np.clip(np.abs(x) / (0.30 * w), 0, 1) ** 2)), d)
        return np.maximum(d, np.maximum(self.at[0] - z, z - self.at[-1]))


def dagger():
    """A field for the steel and one for the grip. The blade is 33 cm long and broader than a real one, so that it still reads small."""
    steel = Field((-10, -4, -15), (10, 4, 40), 0.14)
    at = (3.0, 5.0, 7.5, 11.0, 16.0, 22.0, 28.0, 33.0, 36.5, 37.6)
    steel.add(Blade(at, (2.3, 2.5, 3.3, 3.6, 3.15, 3.0, 2.7, 1.8, 0.65, 0.05), (0.62, 0.72, 0.75, 0.74, 0.70, 0.62, 0.55, 0.42, 0.25, 0.05), (6, 27)), 0.1)
    # TWO HOOKS cut into the blade's foot, and chips out of its edges.
    for side in (-1, 1):
        steel.cut(Ball((side * 4.35, 0, 6.1), (1.5, 3, 1.25)), 0.2)
        steel.add(Tube(spline(((0, 0, 3.2), (side * 2.6, 0, 3.0), (side * 5.2, 0, 3.7), (side * 7.3, 0, 6.3)), 12), np.interp(np.linspace(0, 1, 12), (0, 0.7, 1), (1.35, 0.95, 0.12))), 0.5)
    for z, side, deep in ((13.4, 1, 0.32), (19.2, -1, 0.42), (24.9, 1, 0.38), (29.4, -1, 0.28), (10.2, -1, 0.25)):
        wide = np.interp(z, at, (2.3, 2.5, 3.3, 3.6, 3.15, 3.0, 2.7, 1.8, 0.65, 0.05))
        steel.cut(Ball((side * (wide + 0.25), 0, z), (0.35 + deep, 2, 0.55), (0, side * 25, 0)), 0.1)
    steel.add(Ball((0, 0, 2.9), (2.1, 1.7, 1.1)), 0.7)
    steel.add(Ball((0, 0, -9.6), (1.75, 1.65, 1.3)), 0.3)
    steel.add(Cone((0, 0, -10), (0, 0, -13.2), 1.25, 0.15), 0.6)
    grip = Field((-3, -3, -10), (3, 3, 4), 0.1)
    grip.add(Tube(((0, 0, -9), (0, 0, -4), (0, 0, 2.6)), (1.15, 1.4, 1.2)), 0.1)
    turns = np.linspace(0, 1, 160)
    a = turns * 2 * np.pi * 8.5
    grip.add(Tube(np.stack((1.12 * np.cos(a), 1.12 * np.sin(a), -8.6 + 10.8 * turns), 1), 0.42), 0.12)
    return steel, grip


def hammer():
    """Fields for the iron head, the bands and nails on it, and the shaft. The head lies along X; its flat face looks to +X, its beak to -X."""
    head = Field((-26, -12, -12), (21, 12, 12), 0.22)
    head.add(Box((3, 0, 0), (13, 8.6, 8.6), 1.1), 0.1)
    head.add(Box((13.5, 0, 0), (5.2, 10.2, 10.2), 1.3), 0.8)
    head.cut(Box((7.0, 0, 0), (1.0, 20, 20), 0.2), 0.4)
    head.add(Box((7.0, 0, 0), (2, 7.8, 7.8), 0.6), 0.2)
    beak = spline(((-6, 0, 0.6), (-13, 0, 1.6), (-19, 0, -0.6), (-24.5, 0, -6.0)), 14)
    head.add(Tube(beak, np.interp(np.linspace(0, 1, 14), (0, 0.5, 1), (8.0, 4.6, 0.35))), 2.2)
    for x, y, z, r in ((18.6, 9.4, 8.8, 2.4), (18.8, -9.6, -7.6, 2.0), (17.8, -4.0, 10.6, 1.7), (-7.6, -8.8, 7.6, 2.2), (4.0, -9.2, 8.8, 1.4), (18.9, -10.4, 3.0, 1.2), (9.5, -10.2, -9.8, 1.8)):
        head.cut(Ball((x, y, z), (r, r * 0.8, r * 0.9), (30, 20, 40)), 0.5)
    iron = Field((-11, -11.5, -12), (6, 11.5, 14), 0.2)
    for x in (-6.5, 2.4):
        iron.add(Box((x, 0, 0), (1.25, 9.4, 9.4), 0.5), 0.1)
        for y in (-5.4, 0, 5.4):
            iron.add(Ball((x, y, 9.5), (1.0, 1.0, 0.75)), 0.2)
            iron.add(Ball((x, -9.5, y), (1.0, 0.75, 1.0)), 0.2)
    iron.add(Tube(((-2, 0, 7), (-2, 0, 12.5)), (3.9, 3.1)), 0.4)
    shaft = Field((-6, -4, -112), (3, 4, 16), 0.22)
    shaft.add(Tube(((-2, 0, -108), (-2, 0, -70), (-2, 0, -30), (-2, 0, 14.5)), (2.3, 2.0, 2.15, 2.5)), 0.1)
    turns = np.linspace(0, 1, 260)
    a = turns * 2 * np.pi * 15
    shaft.add(Tube(np.stack((-2 + 1.75 * np.cos(a), 1.75 * np.sin(a), -92 + 44 * turns), 1), 0.75), 0.2)
    shaft.add(Ball((-2, 0, -108), (3.4, 3.4, 2.6)), 0.6)
    return head, iron, shaft


def gloved_hand(step=0.13):
    """A right hand closed around a grip along Z, its arm going away toward -X. Fields for the glove, the plates on it, and the sleeve."""
    glove = Field((-24, -7.5, -9.5), (8, 9, 9.5), step)
    glove.add(Ball((-4.3, 1.4, 0.2), (3.1, 3.0, 4.9), (0, 0, -18)), 1)
    glove.add(Ball((-2.6, 3.9, 0.2), (2.5, 1.7, 4.8), (0, 0, 30)), 1.4)
    glove.add(Tube(((-5.5, 0.9, 0), (-9.0, 0.2, 0.2), (-13, 0, 0.3), (-23, 0, 0.6)), (3.3, 2.75, 3.3, 4.0)), 2.5)
    for k, z in enumerate((3.75, 1.3, -1.15, -3.5)):
        r = (1.22, 1.30, 1.24, 1.08)[k]
        way = (0.1, 0.0, -0.05, -0.15)[k]
        line = ((-3.4, 4.4, z), (-0.3, 5.0 + way, z * 1.02), (2.8, 3.7 + way, z), (3.95, 0.8, z * 0.98), (2.7, -2.1, z * 0.96), (0.7, -3.0, z * 0.95))
        glove.add(Tube(spline(line, 16), np.interp(np.linspace(0, 1, 16), (0, 0.5, 1), (r * 1.06, r, r * 0.86))), 0.35)
        glove.add(Ball((2.9, 3.6 + way, z), r * 1.13), 0.5)
    glove.add(Tube(spline(((-5.6, -1.2, 3.0), (-3.6, -3.4, 4.1), (-0.6, -4.3, 3.7), (2.2, -4.0, 2.4)), 12), (1.75, 1.7, 1.65, 1.55, 1.5, 1.5, 1.48, 1.45, 1.4, 1.35, 1.25, 1.1)), 0.7)
    plates = Field((-24, -8, -10), (7, 9, 10), step)
    for z in (3.75, 1.3, -1.15, -3.5):
        plates.add(Ball((-1.5, 5.6, z), (1.75, 1.0, 1.15), (0, 0, 8)), 0.1)
        plates.add(Ball((1.6, 5.4, z), (1.3, 0.75, 0.98), (0, 0, -22)), 0.1)
        plates.add(Cone((-1.4, 6.2, z), (-1.1, 7.8, z), 0.7, 0.1), 0.3)
    plates.add(Ball((-5.6, 3.7, 0.2), (2.7, 1.2, 4.2), (0, 0, 12)), 0.3)
    cuff = Tube(((-10.4, 0.2, 0.2), (-14, 0.1, 0.3), (-23, 0, 0.6)), (3.9, 4.0, 5.1))
    plates.add(cuff, 0.3)
    for x, r in ((-10.6, 4.35), (-15.2, 4.6), (-19.6, 5.1)):
        a = np.linspace(0, 2 * np.pi, 40)
        plates.add(Tube(np.stack((0 * a + x, 0.1 + r * np.cos(a), 0.3 + r * np.sin(a)), 1), 0.55), 0.5)
    return glove, plates


#: How the figure holds itself: each joint as x (to its left), y (minus is ahead), z, in centimetres.
POSES = {
    "stands": {"hip": (0, 0, 96), "chest": (0, -2, 136), "neck": (0, -3, 153), "head": (0, -6, 166), "shoulders": 20, "turn": 0,
               "elbows": ((29, 5, 116), (-29, 5, 116)), "hands": ((33, -5, 92), (-33, -5, 92)), "knees": ((13, -5, 51), (-13, -1, 51)), "feet": ((17, 2, 6), (-17, 6, 6))},
    "arms_back": {"hip": (0, 0, 94), "chest": (0, -7, 133), "neck": (0, -10, 151), "head": (0, -15, 163), "shoulders": 21, "turn": 0,
                  "elbows": ((41, 14, 121), (-41, 14, 121)), "hands": ((60, 24, 102), (-60, 24, 102)), "knees": ((14, -10, 50), (-14, 2, 50)), "feet": ((18, 2, 6), (-18, 14, 6))},
    # RUNS toward +X, seen from the side: its shoulders lie along Y.
    "runs": {"hip": (0, 0, 88), "chest": (21, 0, 122), "neck": (31, 0, 137), "head": (41, 0, 146), "shoulders": 19, "turn": 90,
             "elbows": ((-2, 26, 112), (36, -27, 104)), "hands": ((-28, 27, 105), (60, -20, 112)), "knees": ((36, 8, 66), (-20, -8, 52)), "feet": ((30, 9, 24), (-62, -8, 40))},
    "hunched": {"hip": (0, 0, 84), "chest": (0, -14, 122), "neck": (0, -26, 135), "head": (0, -36, 139), "shoulders": 27, "turn": 0,
                "elbows": ((45, -14, 100), (-45, -14, 100)), "hands": ((44, -36, 74), (-44, -36, 74)), "knees": ((20, -14, 46), (-20, -10, 46)), "feet": ((25, 0, 6), (-25, 4, 6))},
    # PIERCED through the chest by a blade that comes from -X, half turned toward us: the head goes back, one arm flies out behind the blow.
    "pierced": {"hip": (-3, 0, 82), "chest": (6, 0, 120), "neck": (9, -2, 139), "head": (9, -5, 152), "shoulders": 22, "turn": -42,
                "elbows": ((42, -18, 131), (-26, 24, 108)), "hands": ((64, -14, 150), (-38, 20, 84)), "knees": ((-4, -16, 46), (-16, 10, 44)), "feet": ((6, -14, 6), (-6, 14, 8))},
}


def figure(pose="stands", *, step=0.8, hood=True, cloak=True, bulk=1.0, horns=False, seed=5):
    """A person in a hood, a torn cloak and rough armour: fields for the cloth, the plates and the cloak; from the front the face is a dark hollow."""
    j = {k: np.array(v, float) for k, v in POSES[pose].items()}
    low, high = np.full(3, 1e9), np.full(3, -1e9)
    for k in ("hip", "chest", "neck", "head"):
        low, high = np.minimum(low, j[k]), np.maximum(high, j[k])
    for k in ("elbows", "hands", "knees", "feet"):
        low, high = np.minimum(low, j[k].min(0)), np.maximum(high, j[k].max(0))
    f, plates, back = (Field(low - (34, 34, 8), high + (34, 38, 30), step) for _ in range(3))
    turn = np.radians(float(j["turn"]))
    ahead, left = np.array((np.sin(turn), -np.cos(turn), 0)), np.array((np.cos(turn), np.sin(turn), 0))
    up = j["chest"] - j["hip"]
    up /= np.linalg.norm(up)
    s = float(j["shoulders"])
    f.add(Tube((j["hip"], (j["hip"] + j["chest"]) / 2, j["chest"]), np.array((15, 14, 17)) * bulk), 4)
    f.add(Tube((j["chest"] - left * s * 0.6, j["chest"] + left * s * 0.6), np.array((13, 13)) * bulk), 7)
    f.add(Tube((j["hip"] - left * 7, j["hip"] + left * 7), (12, 12)), 6)
    f.add(Tube((j["chest"], j["neck"], j["head"]), (12, 7.5, 7)), 5)
    top = j["chest"] + up * 9
    for side, elbow, hand_ in ((1, j["elbows"][0], j["hands"][0]), (-1, j["elbows"][1], j["hands"][1])):
        shoulder = top + left * side * s
        f.add(Tube((shoulder, elbow, hand_), np.array((7.2, 5.6, 4.0)) * bulk), 3)
        f.add(Ball(hand_ + (hand_ - elbow) * 0.16, (4.6, 4.2, 5.2)), 2)
        # A PLATE on each shoulder with a raised edge, and a bracer.
        for up_, out, wide in ((-3.5, 6.0, 9.6), (0.5, 4.2, 10.0), (4.5, 1.8, 9.4)):
            plates.add(Ball(shoulder + up * up_ + left * side * out, np.array((wide, wide + 0.8, 5.2)) * bulk, (0, side * 32, np.degrees(turn))), 0.15)
        way = (hand_ - elbow) / np.linalg.norm(hand_ - elbow)
        long = np.linalg.norm(hand_ - elbow)
        plates.add(Cone(elbow + way * long * 0.22, elbow + way * long * 0.80, 6.3 * bulk, 4.9 * bulk), 0.3)
        for share, r_ in ((0.22, 6.9), (0.50, 6.2), (0.80, 5.5)):
            plates.add(Cone(elbow + way * (long * share - 0.9), elbow + way * (long * share + 0.9), r_ * bulk, r_ * bulk), 0.2)
    for side, knee, foot in ((1, j["knees"][0], j["feet"][0]), (-1, j["knees"][1], j["feet"][1])):
        start = j["hip"] + left * side * 9
        f.add(Tube((start, knee, foot), np.array((10.5, 7.2, 5.2)) * bulk), 3)
        plates.add(Ball(knee + ahead * 3.5, (6.4, 6.4, 7.8)), 0.3)
        plates.add(Cone(knee + (foot - knee) * 0.30, knee + (foot - knee) * 0.80, 7.0, 5.9), 0.2)
        f.add(Cone(knee + (foot - knee) * 0.75, foot, 6.6, 6.2), 0.5)
        shin = (foot - knee) / np.linalg.norm(foot - knee)
        toes = ahead - shin * (ahead @ shin) * (0.9 if pose == "runs" else 0)
        f.add(Tube((foot, foot + toes * 14 - (0, 0, 1.5)), (5.8, 4.4)), 2)
    for lift in (6.5, 2.0):
        plates.add(Ball(j["hip"] + up * lift, (21, 14.6, 1.7), (0, 0, np.degrees(turn))), 0.1)
    # A BREASTPLATE in two overlapping parts, and a strap across it.
    for share, wide in ((0.62, 15.5), (1.0, 18.5)):
        plates.add(Ball(j["hip"] + (j["chest"] - j["hip"]) * share + ahead * 3.0, (wide * bulk, 14.6 * bulk, 11.5), (0, 0, np.degrees(turn))), 0.15)
    plates.cut(Ball(top - up * 1 + ahead * 6, (9, 14, 7), (0, 0, np.degrees(turn))), 0.5)
    face = ahead * 0.93 - np.array((0, 0, 0.36))
    if hood:
        f.add(Ball(j["head"] + (0, 0, 1.5), (12.5, 13.5, 14.5), (0, 0, np.degrees(turn))), 4)
        f.add(Cone(j["head"] - ahead * 6 + (0, 0, 7), j["head"] - ahead * 17 + (0, 0, 7), 9.0, 2.5), 5)
        f.add(Ball(j["neck"] - (0, 0, 1), (17, 15, 8), (0, 0, np.degrees(turn))), 5)
        f.cut(Ball(j["head"] + ahead * 11 - (0, 0, 2.0), (8.4, 11.5, 11.0), (0, 0, np.degrees(turn))), 1.2)
        f.add(Ball(j["head"] + face * 1.5 - (0, 0, 1.5), (6.6, 7.0, 8.6)), 1.0)
    if horns:
        for side in (1, -1):
            root = j["head"] + left * side * 6 + (0, 0, 7)
            f.add(Tube(spline((root, root + left * side * 11 + (0, 0, 5), root + left * side * 17 + (0, 0, 17), root + left * side * 12 + ahead * 6 + (0, 0, 29)), 12), np.linspace(4.0, 0.5, 12)), 1.5)
    if cloak:
        rng = np.random.default_rng(seed)
        blown = -ahead * (46 if pose == "runs" else 7) + np.array((0, 0, 24 if pose == "runs" else 0))
        for k in np.linspace(-1, 1, 11):
            a = top + left * k * s * 0.95 - ahead * 10
            long = rng.uniform(0.86, 1.08)
            b = a * (1, 1, 0) + np.array((0, 0, a[2] - 62 * long)) + left * k * 7 - ahead * 5 + blown * 0.55
            c = a * (1, 1, 0) + np.array((0, 0, a[2] - 112 * long)) + left * k * 13 - ahead * rng.uniform(4, 11) + blown * 1.35
            back.add(Tube(spline((a, b, c), 9), np.linspace(4.8, 1.2, 9)), 3.4)
    return f, plates, back


def roughened(corners, away, size, deep, seed=0):
    return corners + away * (deep * (ridges(corners, size, seed, 3) - 0.62) * 2 + 0.35 * deep * noise(corners, size * 0.3, seed + 9))[:, None]


def spike(rng, tall, wide, sides=6):
    """The corner points of a broken pillar of stone that comes to a slanted point; the hull of them is the stone."""
    out, a0 = [], rng.uniform(0, 6)
    top = rng.uniform(-0.25, 0.25, 2) * wide
    for z, r in ((-0.25, 1.0), (0.18, rng.uniform(0.92, 1.0)), (0.55, rng.uniform(0.60, 0.74)), (0.84, rng.uniform(0.26, 0.36))):
        for k in range(sides):
            a = a0 + 2 * np.pi * (k + rng.uniform(-0.18, 0.18)) / sides
            q = wide * r * rng.uniform(0.86, 1.08)
            out.append((q * np.cos(a) + top[0] * max(z, 0), q * np.sin(a) + top[1] * max(z, 0), tall * (z + rng.uniform(-0.03, 0.03))))
    out.append((top[0], top[1], tall))
    out.append((top[0] + 0.12 * wide, top[1], tall * 0.95))
    return np.array(out)


# broken ground ------------------------------------------------------------------------------------------------------------------------------


def near_piece(x, y, sites):
    """For each place the nearest site, and how far it is to the border with the next one."""
    first, second, which = np.full(x.shape, 1e9), np.full(x.shape, 1e9), np.zeros(x.shape, int)
    for k, (a, b) in enumerate(sites):
        far = np.hypot(x - a, y - b)
        better = far < first
        second = np.where(better, first, np.minimum(second, far))
        which = np.where(better, k, which)
        first = np.where(better, far, first)
    a, b = sites[which][..., 0], sites[which][..., 1]
    return which, (second - first) * 0.5, x - a, y - b


def jagged(rng, start, end, pieces, throw):
    """Corner points of a line that turns sharply on its way."""
    t = np.sort(np.r_[0, rng.uniform(0.04, 0.96, pieces), 1])
    line = np.outer(1 - t, start) + np.outer(t, end)
    across = np.array((-(end[1] - start[1]), end[0] - start[0])) / np.hypot(end[0] - start[0], end[1] - start[1])
    aside = rng.uniform(-throw, throw, len(t))
    aside[0] = aside[-1] = 0
    return line + aside[:, None] * across


def from_line(x, y, line):
    """How far each place is from a line of corner points, and how far along the line that is, 0 to 1."""
    best, along = np.full(x.shape, 1e9), np.zeros(x.shape)
    long = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    for k in range(len(line) - 1):
        a, b = line[k], line[k + 1]
        d = b - a
        t = np.clip(((x - a[0]) * d[0] + (y - a[1]) * d[1]) / (d @ d), 0, 1)
        far = np.hypot(x - a[0] - t * d[0], y - a[1] - t * d[1])
        closer = far < best
        best, along = np.where(closer, far, best), np.where(closer, (long[k] + t * (long[k + 1] - long[k])) / long[-1], along)
    return best, along
