"""Bodies to choose from for the Demonic side, rough but in the imps' own skin: outline, weight and where the light sits.

    python blender_slot.py --background --factory-startup -t 4 --python demon_ideas.py -- <folder> <creature> [idea ...] [grey]

NOT MODELS FOR THE GAME: no bones, no measured count of triangles. The one that is picked is then built finely, as the Corrupted Sentinel was.
The front is towards minus y, the creature's left is plus x, lengths are centimetres.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import imp_models  # noqa: E402
import imp_pictures as pictures  # noqa: E402
import sentinel_models as sentinel  # noqa: E402
import skill_models as shared  # noqa: E402
from field import Ball, Cone, Field, Tube, noise, ridges, sides_for, spline  # noqa: E402
from imp_shapes import Grown  # noqa: E402
from sentinel_shapes import Loft, slab, unit, v  # noqa: E402

bpy = kit.bpy
ROWS = {"horn": 14, "claw": 6, "tooth": 3, "eye": 9}


class Idea:
    """One body: its flesh, what grows from it, where it is hot, and its eyes."""

    def __init__(self, low, high, seed, step=1.2):
        self.flesh, self.rng, self.seed = Field(low, high, step), np.random.default_rng(seed), seed
        self.grown, self.hot, self.eyes = [], [], []

    def muscle(self, *points, thick, soft=1.3):
        self.flesh.add(Tube(spline(np.array(points, float), 7), np.asarray(thick) * np.array((0.45, 0.8, 1.0, 1.0, 0.85, 0.6, 0.4))), soft)

    def bone(self, points, thick, kind="horn", shown=(0.0, 1.0)):
        points, thick = np.array(points, float), np.array(thick, float)
        if kind == "horn":  # its thickness runs on a smooth line too
            line = spline(np.column_stack((points, thick)), ROWS[kind])
            points, thick = line[:, :3], np.maximum(line[:, 3], 0.2)
        self.grown.append(Grown(kind, points, thick, "", shown))

    def coal(self, place, far, heat=1.0):
        self.hot.append((np.asarray(place, float), far, heat))

    def eye(self, place, ahead, size=2.4, socket=1.9):
        """A coal deep in a socket that is cut into the flesh, open a little upward so that it is seen from the game's camera."""
        place, ahead = np.asarray(place, float), unit(ahead)
        self.flesh.cut(Cone(place - ahead * size * 0.4, place + (ahead + (0, 0, 0.35)) * size * 3.0, size * 1.25, size * socket), 0.8)
        self.eyes.append(place)
        turn = np.radians(np.linspace(18, 162, 9))
        self.bone(place - np.cos(turn)[:, None] * 1.05 * size * ahead, np.sin(turn) * 1.05 * size, "eye")


def paw(m, ball, s, ways, long, thick, claw, lead=(0, -1)):
    """Long splayed toes, each with a knuckle that stands up and a claw that goes down into the stone."""
    turn = np.degrees(np.arctan2(lead[0] * s, -lead[1]))
    for k, degrees in enumerate(ways):
        a = np.radians(degrees + turn + m.rng.uniform(-4, 4))
        way = v(np.sin(a) * s, -np.cos(a), 0)
        out = long * (0.86, 1.05, 1.0, 0.84, 0.7)[k] * m.rng.uniform(0.92, 1.08)
        root = ball + v(np.sin(a) * s * thick, 0, 0.5)
        knuckle, end = root + way * out * 0.45 + v(0, 0, thick * 0.9), root * (1, 1, 0) + way * out + v(0, 0, thick * 0.7)
        m.flesh.add(Tube((root, knuckle, end), (thick, thick * 0.92, thick * 0.66)), 1.2)
        m.bone((end - way * 2 + v(0, 0, 1), end + way * claw * 0.38 + v(0, 0, 2.4), end + way * claw * 0.8, end + way * claw * 1.05 - v(0, 0, thick * 0.8)), np.array((0.62, 0.62, 0.42, 0.04)) * thick, "claw")


def foreleg(m, s, shoulder, elbow, wrist, ball, k=1.0, claws=(-28, -9, 11, 30)):
    x = v(s, 1, 1)
    up, low, hand, ball = (np.asarray(p, float) * x for p in (shoulder, elbow, wrist, ball))
    f, back = m.flesh, v(0, 1, 0)
    f.add(Tube((up + v(-4 * s, 12, 16) * k, up), (6.5 * k, 9 * k)), 5)
    f.add(Tube((up, up * 0.5 + low * 0.5, low), np.array((10.5, 9.5, 7)) * k), 4)
    m.muscle(up + v(-3 * s, 6, 14) * k, up + v(4 * s, -3, 2) * k, up * 0.3 + low * 0.7 + v(3 * s, -3, 0) * k, thick=6.5 * k)
    m.muscle(up + v(-2 * s, 14, 10) * k, up * 0.5 + low * 0.5 + v(3 * s, 8, 2) * k, low + v(1 * s, 4, 3) * k, thick=6.8 * k)
    f.add(Ball(low + back * 2 * k, np.array((5.6, 6.6, 6.2)) * k), 2)
    f.add(Tube((low, low * 0.6 + hand * 0.4, hand), np.array((6.8, 6.6, 4.6)) * k), 2.5)
    m.muscle(low + v(1 * s, -3, 6) * k, low * 0.65 + hand * 0.35 + v(4 * s, -2, 2) * k, hand + v(1.5 * s, -1, 3) * k, thick=4.2 * k, soft=1.0)
    m.muscle(low + v(-2 * s, 3, 0) * k, low * 0.55 + hand * 0.45 + v(-3 * s, 2, 0) * k, hand + v(-2 * s, 2, 1) * k, thick=3.4 * k, soft=1.0)
    f.add(Ball(hand, np.array((5.2, 5.2, 5.0)) * k), 1.6)
    f.add(Cone(hand, ball + v(0, 0, 1), 4.6 * k, 5.6 * k), 2)
    paw(m, ball, s, claws, 13 * k, 3.5 * k, 8 * k)


def hindleg(m, s, hip, knee, hock, ball, k=1.0, claws=(-26, -8, 11, 28)):
    x = v(s, 1, 1)
    hip, knee, hock, ball = (np.asarray(p, float) * x for p in (hip, knee, hock, ball))
    f = m.flesh
    f.add(Tube((hip, hip * 0.45 + knee * 0.55 + v(2 * s, 2, 0) * k, knee), np.array((12.5, 11, 6.8)) * k), 5)
    m.muscle(hip + v(3 * s, 10, 6) * k, hip * 0.5 + knee * 0.5 + v(5 * s, 9, 0) * k, knee + v(2 * s, 5, 0) * k, thick=7.5 * k)
    m.muscle(hip + v(3 * s, -8, 6) * k, hip * 0.5 + knee * 0.5 + v(5 * s, -5, 1) * k, knee + v(1 * s, -2, 3) * k, thick=6.5 * k)
    f.add(Ball(hip + v(1 * s, -4, 11) * k, np.array((4, 7, 4)) * k), 2.5)
    f.add(Ball(knee + v(0, -2, 0) * k, np.array((5.6, 6, 6.4)) * k), 2)
    f.add(Tube((knee, knee * 0.6 + hock * 0.4 + v(1 * s, 2, 0) * k, hock), np.array((7, 7, 3.8)) * k), 2.5)
    f.add(Tube((knee + v(0, 9, 3) * k, hock + v(0, 2, 2) * k), np.array((3.8, 1.8)) * k), 1.2)
    f.add(Ball(hock + v(0, 2, 1) * k, np.array((4.2, 5, 4.6)) * k), 1.4)
    f.add(Tube((hock, ball + v(0, 1, 2) * k), np.array((4.2, 4.8)) * k), 1.6)
    paw(m, ball, s, claws, 11.5 * k, 3.2 * k, 7 * k)


class Skull:
    """The directions of a head: side, ahead, up, from the joint at its back; `down` is how far it looks down, `turn` to its left."""

    def __init__(self, at, down, turn=0.0, size=1.0, gape=20.0):
        a, b = np.radians(down), np.radians(turn)
        ahead = v(np.sin(b) * np.cos(a), -np.cos(b) * np.cos(a), -np.sin(a))
        side = v(np.cos(b), np.sin(b), 0)
        self.at, self.size, self.gape = np.asarray(at, float), size, gape
        self.ways = np.array((side, ahead, np.cross(side, -ahead)))
        if self.ways[2][2] < 0:
            self.ways[2] *= -1
        self.angles = (down, 0, turn)

    def __call__(self, side, ahead, up):
        return self.at + self.size * (v(side, ahead, up) @ self.ways)

    def ball(self, place, radii):
        return Ball(self(*place), np.array(radii, float) * self.size, self.angles)

    def jaw(self, side, along, up=0.0):
        a = np.radians(self.gape)
        return self(side, along * np.cos(a) + up * np.sin(a), -6 - along * np.sin(a) + up * np.cos(a))


def teeth(m, h, rows, jaw=False):
    for side, along, long, r in rows:
        if jaw:
            root = h.jaw(side, along, 1.0)
            way = unit(h.jaw(side * 1.12, along + 1.5, 10) - root)
        else:
            root = h(side, along, -4)
            way = unit(0.95 * -h.ways[2] + 0.15 * h.ways[1])
        m.bone((root, root + h.size * long * way), (r * h.size, 0.15), "tooth")


# the Hellhound ------------------------------------------------------------------------------------------------------------


def spine(m, line, tall, thick, lean=6):
    """A row of vertebrae that stand up, no two alike."""
    for k, p in enumerate(line):
        t = np.interp(k / (len(line) - 1), np.linspace(0, 1, len(tall)), tall) * m.rng.uniform(0.7, 1.2)
        a = m.rng.uniform(-2, 2)
        m.flesh.add(Tube((p - v(0, 0, 3), p + v(a * 0.4, lean * 0.4, t * 0.5), p + v(a, lean, t)), (thick, thick * 0.7, thick * 0.25)), 1.6)


def furnace(m, points, wide, deep, far):
    """The back is torn open to the coals: a trough with lumps in it that glow."""
    points = np.asarray(points, float)
    m.flesh.cut(Tube(points + (0, 0, deep * 0.35), wide), 1.6)
    row = spline(points, 9)[1:-1]
    for k, p in enumerate(row):
        for s in (1, -1):
            q = p + v(s * m.rng.uniform(1, 4.5), m.rng.uniform(-2, 2), -deep * 0.55)
            m.flesh.add(Ball(q, m.rng.uniform(3.2, 5.6, 3)), 1.0)
        m.coal(p - v(0, 0, deep * 0.5), far * (0.8 + 0.2 * (k % 2)), 1.0)


def cage(_=None):
    """A: THE CAGE. A hyena's build, high in front, low behind. The back has burst; the ribs stand out of it like the bars of a broken cage over a bed of coals."""
    m = Idea((-48, -122, -3), (48, 118, 132), 31)
    f = m.flesh
    f.add(Loft(((-60, 12, 76, 92, 60), (-44, 19, 74, 103, 48), (-24, 24, 70, 106, 38), (0, 23, 68, 97, 40), (24, 17, 65, 84, 49), (44, 14, 62, 78, 49), (60, 11, 59, 71, 49))), 1)
    f.add(Tube((v(0, -40, 98), v(0, -62, 90), v(0, -78, 80)), (10, 11, 9)), 7)  # the neck, thick and low
    for s in (1, -1):
        m.muscle(v(8 * s, -78, 78), v(16 * s, -60, 86), v(20 * s, -38, 96), thick=6.5)
        m.muscle(v(8 * s, -76, 68), v(14 * s, -58, 68), v(16 * s, -40, 66), thick=5)
        for y in (-22, -8, 6, 19):  # ribs under the skin
            a = np.radians(np.linspace(70, 140, 7))
            f.add(Tube(np.stack((s * (np.interp(y, (-24, 24), (24, 17)) + 0.4) * np.sin(a), y + 7 * (a - 1.5), 69 + 30 * np.cos(a)), 1), (1.2, 2.0, 2.3, 2.3, 2.2, 1.8, 1.0)), 1.6)
    foreleg(m, 1, (20, -34, 72), (26, -24, 44), (25, -50, 21), (25, -57, 5), 1.0)
    foreleg(m, -1, (20, -34, 72), (26, -18, 43), (25, -32, 20), (25, -40, 5), 1.0)
    hindleg(m, 1, (14, 48, 62), (23, 28, 42), (21, 62, 25), (23, 52, 5), 0.95)
    hindleg(m, -1, (14, 48, 62), (23, 36, 41), (21, 74, 25), (23, 65, 5), 0.95)
    furnace(m, ((0, -40, 103), (0, -16, 102), (0, 10, 93), (0, 34, 80)), (9, 16, 15, 7.5), 14, 17)
    # THE BARS: long ribs, bent outward and up, some broken off.
    for s in (1, -1):
        for k, y in enumerate((-36, -24, -12, 0, 12, 23)):
            long = (17, 29, 35, 32, 25, 15)[k] * m.rng.uniform(0.85, 1.12) * (0.5 if (k, s) in ((2, -1), (4, 1)) else 1)
            root = v(s * np.interp(y, (-36, -14, 24), (12, 17, 11)), y, np.interp(y, (-36, -14, 24), (97, 95, 79)))
            broken = (k, s) in ((2, -1), (4, 1), (0, 1))
            row = root - v(s * 1, 0, 10), root, root + v(s * 0.52 * long, 0.10 * long, 0.40 * long), root + v(s * 0.55 * long, 0.24 * long, 0.78 * long), root + v(s * 0.22 * long, 0.38 * long, 1.02 * long)
            m.bone(row[: 4 if broken else 5], (3.6, 3.6, 3.0, 2.2, 0.3)[: 4 if broken else 5], shown=(0.0, 0.5) if broken else (0.0, 1.0))
    # THE HEAD: long jaws, ears burnt to stumps, two short horns that lie back.
    h = Skull((0, -76, 80), 22, 6, 0.92, 26)
    f.add(h.ball((0, 4, 3), (11.5, 13, 10.5)), 4)
    f.add(Tube((h(0, 12, 4), h(0, 26, 0), h(0, 41, -2)), np.array((8, 6.2, 5.6)) * h.size), 2)
    for s in (1, -1):
        f.add(Tube((h(5 * s, 14, -3), h(5.5 * s, 28, -4), h(4 * s, 41, -4)), np.array((5, 4.2, 4.4)) * h.size), 1.2)
        f.add(Tube((h(3 * s, 19, 9), h(9 * s, 12, 11), h(12 * s, 3, 8)), np.array((2, 3.4, 2.4)) * h.size), 1.0)
        f.add(Tube((h(12 * s, -2, -3), h(13.5 * s, 8, -4), h(9 * s, 20, -5)), np.array((3.4, 3, 2)) * h.size), 1.0)
        f.add(Tube((h(11 * s, -2, -3), h.jaw(10 * s, 4, -1), h.jaw(8 * s, 20, -1), h.jaw(3 * s, 36, 0)), np.array((3.6, 5, 4.2, 4)) * h.size), 1.2)
        m.eye(h(7.8 * s, 13.5, 5.5), h.ways[1] + 0.8 * s * h.ways[0], 2.2)
        f.cut(h.ball((2.6 * s, 45, 0), (1.8, 4, 2.6)), 0.5)
        m.bone((h(8 * s, -2, 10), h(13 * s, -10, 15), h(16 * s, -22, 17)), (3.6, 2.8, 0.3))
        teeth(m, h, [(5.2 * s, 39, 9, 1.9), (6.4 * s, 31, 6, 1.5), (7 * s, 24, 6.5, 1.6), (7.4 * s, 17, 4.5, 1.4)])
        teeth(m, h, [(3.8 * s, 35, 8.5, 1.9), (6 * s, 27, 5, 1.5), (7.4 * s, 18, 5.5, 1.5)], True)
    m.coal(h.jaw(0, 14, 3), 10, 0.9)
    f.add(Tube(spline(np.array(((0, 58, 62), (0, 74, 60), (4, 92, 46), (9, 106, 40)), float), 7), (8, 6, 4.6, 3.8, 3.0, 2.3, 1.0)), 4)
    for s in (1, -1):
        slab(f, v(23 * s, -34, 90), (s, 0, 0.5), 11, 14, 10 * s, 1.8, 1.2, 3 + s)
        slab(f, v(17 * s, 46, 74), (s, 0.1, 0.5), 9, 12, -14 * s, 1.6, 1.1, 8 + s)
    return m


def ram(_=None):
    """B: THE RAM. A wedge: nearly all of it is neck, shoulder and forehead. A shield of fused bone between two thick horns is what hits you; coals burn in slits between the slabs of its back."""
    m = Idea((-56, -126, -3), (56, 112, 128), 32)
    f = m.flesh
    f.add(Loft(((-66, 19, 70, 94, 48), (-48, 27, 72, 107, 42), (-26, 30, 70, 109, 34), (0, 26, 66, 97, 36), (24, 18, 62, 82, 44), (44, 14, 58, 72, 45), (58, 11, 55, 66, 45))), 1)
    f.add(Ball(v(0, -38, 101), (17, 30, 13), (10, 0, 0)), 9)  # the hump
    for s in (1, -1):
        m.muscle(v(13 * s, -82, 72), v(22 * s, -66, 84), v(22 * s, -40, 100), thick=7.5)
        m.muscle(v(12 * s, -80, 58), v(20 * s, -62, 60), v(24 * s, -44, 60), thick=7)
    foreleg(m, 1, (25, -40, 68), (34, -26, 44), (31, -56, 20), (31, -63, 6), 1.22)
    foreleg(m, -1, (25, -40, 68), (34, -20, 43), (31, -38, 20), (31, -45, 6), 1.22)
    hindleg(m, 1, (14, 46, 56), (23, 30, 38), (20, 62, 22), (22, 53, 5), 0.86)
    hindleg(m, -1, (14, 46, 56), (23, 36, 37), (20, 72, 22), (22, 63, 5), 0.86)
    # SLABS across the back like the scales of an armadillo, each over the next one, with fire between them.
    for k, y in enumerate((-50, -31, -12, 7, 26)):
        wide, high = np.interp(y, (-50, -26, 26), (23, 27, 15)), np.interp(y, (-50, -30, 0, 26), (103, 112, 97, 80))
        a = np.radians(np.linspace(-72, 72, 9))
        row = np.stack((wide * np.sin(a) * 1.04, y + 5 * np.cos(a) + 2 * np.sin(5 * a + k), 66 + (high - 63) * np.cos(a) ** 0.8), 1)
        f.add(Tube(row, np.array((2.5, 5, 6, 6.6, 6.2, 6.6, 6, 5, 2.5)) * (1 - 0.07 * k)), 1.2)
        f.add(Tube(row + (0, 7, 3), np.array((1.2, 2.6, 3.4, 3.2, 3.8, 3.0, 3.4, 2.4, 1.2))), 1.0)
        if k:
            slit = row[1:-1] * (0.98, 1, 1) - v(0, 9.5, 2.0)
            f.cut(Tube(slit, (1.0, 2.0, 3.2, 2.2, 3.4, 1.8, 0.8)), 0.6)
            for x in slit[1:-1]:
                m.coal(x - v(0, 0, 3), 7.5, 1.0)
    # THE HEAD is a hammer: carried low, the shield turned to the enemy; small eyes under its rim, short crushing jaws.
    h = Skull((0, -80, 68), 40, 0, 1.08, 14)
    f.add(h.ball((0, 5, 0), (14, 15, 12)), 4)
    f.add(Tube((h(0, 14, -3), h(0, 30, -7)), np.array((9, 7.6)) * h.size), 2)
    for s in (1, -1):
        f.add(Tube((h(12 * s, 0, -6), h.jaw(11 * s, 8, -2), h.jaw(7 * s, 24, -1), h.jaw(2 * s, 30, -1)), np.array((5, 6, 5, 4.6)) * h.size), 1.4)
        f.add(Tube((h(3 * s, 30, 4), h(9 * s, 22, 9), h(14 * s, 10, 9)), np.array((3, 4.6, 4)) * h.size), 1.0)
        m.eye(h(11.8 * s, 19, 1.5), h.ways[1] + 0.9 * s * h.ways[0], 2.1)
        # HORNS as thick as an arm: out, down and forward again.
        m.bone((h(7 * s, 4, 12), h(20 * s, -1, 15), h(33 * s, 4, 8), h(37 * s, 18, 0), h(31 * s, 32, 0), h(25 * s, 38, 5)), np.array((8.2, 7.8, 6.6, 5.2, 3.2, 0.3)) * h.size)
        teeth(m, h, [(5.4 * s, 34, 6, 2.2), (7.6 * s, 26, 5, 2)])
        teeth(m, h, [(4.4 * s, 28, 9, 2.4), (8 * s, 19, 5, 2)], True)
    # THE SHIELD: broken slabs of bone grown over each other, with deep gaps.
    for x, y, z, wide, long, lean in ((-1, 3, 15, 11, 8, -8), (6, 12, 14.5, 9, 9, 6), (-7.5, 13, 14, 8.5, 9.5, -10), (0.5, 22, 11.5, 10, 7, 4), (8, 25, 7.5, 6, 6, 14), (-7, 26, 7, 7, 6, -12), (1, 31, 5, 7, 5, 0)):
        slab(f, h(x, y, z), 0.9 * h.ways[2] + 0.35 * h.ways[1] + 0.03 * x * h.ways[0], wide * h.size, long * h.size * 1.3, lean, 5.0, 0.4, abs(lean) + y)
    m.bare = [(h(0, 14, 15), 15.0), (h(0, 27, 9), 9.0)]
    f.add(Tube(spline(np.array(((0, 56, 58), (0, 68, 57), (-3, 78, 50)), float), 5), (7, 5.5, 4.2, 3, 1.2)), 4)
    return m


def fuse(_=None):
    """C: THE FUSE. Long, low and thin, bent like a drawn bow; the mouth is split back to the breast and there is fire in it. A crest of broken spines burns from the neck to the tip of the long tail."""
    m = Idea((-46, -130, -3), (46, 144, 118), 33)
    f = m.flesh
    f.add(Loft(((-66, 9, 60, 72, 48), (-48, 14, 62, 82, 40), (-28, 17, 62, 88, 33), (-4, 15, 68, 90, 45), (20, 11, 73, 90, 57), (42, 12, 68, 84, 52), (60, 9, 60, 70, 49))), 1)
    f.add(Tube((v(0, -48, 72), v(0, -68, 64), v(0, -84, 54)), (10, 8.5, 7.5)), 6)
    for s in (1, -1):
        for y in (-32, -22, -12, -2, 8):
            a = np.radians(np.linspace(40, 140, 8))
            f.add(Tube(np.stack((s * (np.interp(y, (-28, 20), (17, 11.5)) + 0.5) * np.sin(a), y + 6 * (a - 1.5), np.interp(y, (-28, 20), (61, 72)) + np.interp(y, (-28, 20), (25, 15)) * np.cos(a)), 1), (1, 1.8, 2.2, 2.3, 2.2, 2, 1.6, 0.8)), 1.0)
    foreleg(m, 1, (14, -38, 62), (27, -20, 47), (25, -64, 20), (26, -76, 4.5), 0.84, (-34, -11, 13, 36))
    foreleg(m, -1, (14, -38, 62), (27, -14, 45), (26, -34, 19), (27, -44, 4.5), 0.84, (-34, -11, 13, 36))
    hindleg(m, 1, (11, 48, 66), (25, 22, 48), (21, 62, 30), (24, 44, 4.5), 0.90, (-30, -10, 12, 32))
    hindleg(m, -1, (11, 48, 66), (25, 34, 46), (21, 82, 27), (24, 76, 4.5), 0.90, (-30, -10, 12, 32))
    # THE CREST: spines from the neck to the tail's tip; the skin between them is burnt through.
    tail = spline(np.array(((0, 58, 64), (0, 72, 65), (3, 90, 54), (8, 106, 44), (8, 122, 46), (4, 132, 56)), float), 15)
    f.add(Tube(tail, np.linspace(8, 1.6, 15) ** 0.95), 4)
    line = np.vstack((spline(np.array(((0, -78, 60), (0, -56, 78), (0, -28, 90), (0, 0, 92), (0, 24, 92), (0, 46, 82), (0, 58, 70)), float), 15), tail[1:-1:2]))
    for k, p in enumerate(line):
        tall = np.interp(k, (0, 4, 9, 14, 21), (9, 20, 23, 15, 6)) * m.rng.uniform(0.6, 1.15)
        lean = v(m.rng.uniform(-2.5, 2.5), 0.75 * tall, tall) if k < 15 else v(0, 0.6 * tall, tall)
        m.bone((p - v(0, 0, 4), p + 0.45 * lean * (1, 0.6, 1), p + lean), (2.6, 2.0, 0.3 if k % 3 else 1.2))
        if k < len(line) - 1:
            q = (p + line[k + 1]) / 2
            f.cut(Ball(q + v(0, 0, 1.5), (3.0, 3.4, 5.0) if k < 15 else (2, 3, 2.6)), 0.8)
            m.coal(q - v(0, 0, 3), 6.5 if k < 15 else 4.5, 1.0)
    # THE HEAD: flat like an eel's, the mouth split to the breast.
    h = Skull((0, -84, 55), 10, -8, 0.95, 34)
    f.add(h.ball((0, 6, 3), (10.5, 15, 7.5)), 3)
    f.add(Tube((h(0, 14, 3), h(0, 25, 0), h(0, 35, -1)), np.array((7.4, 6, 5)) * h.size), 2)
    for s in (1, -1):
        f.add(Tube((h(5 * s, 12, 0), h(6 * s, 24, -1), h(3.4 * s, 35, -2)), np.array((4.8, 4.2, 4)) * h.size), 1.2)
        f.add(Tube((h(9 * s, -4, -2), h.jaw(9 * s, 2, -1), h.jaw(8 * s, 20, 0), h.jaw(3 * s, 34, 1)), np.array((3.6, 4.4, 3.8, 3.4)) * h.size), 1.2)
        f.add(Tube((h(9 * s, -2, -7), v(9 * s, -70, 46), v(6 * s, -56, 42)), (2.6, 2.4, 1.2)), 1.0)  # torn lips that run back to the breast
        m.eye(h(7.2 * s, 15, 5.5), h.ways[1] + 0.9 * s * h.ways[0], 2.0)
        m.eye(h(8.6 * s, 6, 6.0), 0.5 * h.ways[1] + s * h.ways[0], 1.5)
        teeth(m, h, [(4.2 * s, 34, 12, 1.8), (6 * s, 28, 7, 1.4), (6.8 * s, 21, 8, 1.5), (7.4 * s, 14, 6, 1.4), (7.8 * s, 7, 5, 1.2)])
        teeth(m, h, [(3.6 * s, 33, 12, 1.8), (6 * s, 26, 7, 1.4), (7.4 * s, 18, 7, 1.4), (8 * s, 10, 6, 1.2)], True)
    for s in (1, -1):
        slab(f, h(9 * s, -4, 8), 0.4 * h.ways[2] + s * h.ways[0], 5, 15, 12 * s, 1.0, 0.8, 5 + s)
        f.add(Tube((h(8 * s, 2, 8), h(12 * s, -8, 13), h(14 * s, -20, 15)), np.array((3.2, 2.6, 0.7)) * h.size), 1.0)
    f.cut(Tube((h(0, 20, -6), h(0, 2, -7), v(0, -66, 48), v(0, -52, 45)), (5, 5.5, 5.5, 3)), 1.0)
    for p in (h(0, 14, -6), h(0, 0, -7), v(0, -70, 49), v(0, -58, 47)):
        m.coal(p, 9, 1.0)
    return m


CREATURES = {"hellhound": {"cage": cage, "ram": ram, "fuse": fuse}}
MOST = 16000


# showing them -------------------------------------------------------------------------------------------------------------


def colours(m, corners, away):
    """As `colours` of the Sentinel: red how open, green how hot, blue how thick the ash, alpha how well the crust has held."""
    open_ = m.flesh.shade(corners + 0.3 * away, away, (2.0, 4.5, 9.0))
    heat = np.zeros(len(corners))
    for place, far, most in m.hot:
        heat = np.maximum(heat, most * np.clip(1.25 - np.linalg.norm(corners - place, axis=1) / far, 0, 1) ** 1.3)
    heat *= np.clip((0.88 - open_) * 2.8, 0, 1) * np.clip(0.65 + 1.0 * noise(corners, 7, 903) + 0.35 * noise(corners, 2.5, 904), 0.05, 1)
    ash = np.clip(0.70 * away[:, 2] - 0.05 + 0.75 * noise(corners, 11, 905) + 0.3 * noise(corners, 4, 906), 0, 1) * np.clip(open_ * 1.4 - 0.2, 0, 1) * np.clip((corners[:, 2] - 10) / 50, 0.1, 1)
    top = corners[:, 2].max()
    held = 0.22 + 0.48 * away[:, 2] + 0.80 * noise(corners, 11, 907) + 0.25 * noise(corners, 4, 908) + 0.35 * np.clip((corners[:, 2] - 0.6 * top) / (0.25 * top), -0.8, 1)
    for eye in m.eyes:
        to = eye - corners
        far = np.linalg.norm(to, axis=1)
        heat = np.maximum(heat, 0.30 * np.clip(1 - (far - 2.0) / 4.5, 0, 1) ** 1.6 * np.clip(0.35 + (to * away).sum(1) / np.maximum(far, 1e-6), 0, 1))
    for place, far in getattr(m, "bare", ()):
        near = np.clip((1.25 - np.linalg.norm(corners - place, axis=1) / far + 0.2 * noise(corners, 4, 912)) * 4, 0, 1)
        ash, held = np.maximum(ash, near * np.clip(open_ * 1.5, 0.2, 1)), np.maximum(held, near)
    held = np.maximum(held, np.clip(heat * 5, 0, 1))
    return np.stack((np.clip(open_, 0, 1), heat, ash * (1 - np.clip(heat * 3, 0, 1)), 0.2 + 0.8 * np.clip(held, 0, 1)), 1)


def skinned(m):
    corners, faces = kit.quads_of(m.flesh)
    away = m.flesh.slope(corners)
    corners = corners + away * (0.7 * (ridges(corners * (1, 0.6, 0.8), 6, 531, 2) - 0.62) + 0.35 * noise(corners, 14, 532))[:, None]
    corners, faces, away, uv = sentinel.lighter("flesh", corners, faces, MOST)
    known = colours(m, corners, away)
    burns = known[:, 1][faces].mean(1) > 0.10
    for eye in m.eyes:
        burns &= np.linalg.norm(corners[faces].mean(1) - eye, axis=1) > 7
    places = np.empty((len(faces), 3, 2))
    for own, box in ((burns, pictures.COALS), (~burns, pictures.BROKEN)):
        places[own] = kit.laid(corners, faces[own], uv[own], box, pictures.FINE, pictures.SIZE)
    all_corners, all_faces, all_places, all_known, first = [corners + away * (1.2 * (known[:, 3:] - 0.5))], [tuple(map(int, f)) for f in faces], [tuple(map(tuple, p)) for p in places], [known], len(corners)
    for piece in m.grown:
        sides, count = max(sides_for(piece.thick.max()), 14 * (piece.kind == "eye")), ROWS[piece.kind]
        points, quads, where = imp_models.light_grown(piece, sides, count, -np.pi / 2)
        out = points - np.repeat(points.reshape(count, sides, 3).mean(1), sides, 0)
        what = colours(m, points, out / (np.linalg.norm(out, axis=1, keepdims=True) + 1e-9))
        what[:, 0], what[:, 1], what[:, 2], what[:, 3] = np.maximum(what[:, 0], 0.4), imp_models.EYES_HEAT * (piece.kind == "eye"), what[:, 2] * 0.3 * (piece.kind == "horn"), piece.kind != "eye"
        all_corners.append(points)
        all_faces += [tuple(first + k for k in q) for q in quads]
        all_places += where
        all_known.append(what)
        first += len(points)
    return np.vstack(all_corners), all_faces, all_places, np.vstack(all_known), None


def main():
    folder, creature, *rest = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    ideas = CREATURES[creature]
    made = {name: skinned(ideas[name]()) for name in ideas if name in rest or not set(rest) & set(ideas)}
    import imp_moves

    for name, one in made.items():
        spots = one[0]
        far = max(np.ptp(spots[:, 1]), spots[:, 2].max() * 1.5, 150)
        print("SM1 idea", creature, name, "wide", round(np.ptp(spots[:, 0])), "long", round(np.ptp(spots[:, 1])), "high", round(spots[:, 2].max()), flush=True)
        middle = float(spots[:, 1].mean())
        for grey in (False, True):
            shared.stage(True)
            stuff = imp_models.material(folder)
            imp_models.put(name, one, sentinel.greyed(stuff) if grey else stuff)
            for view, eye, at in (("side", (-3.0 * far, middle - 0.35 * far, 0.62 * far), (0, middle, 0.27 * far)), ("near", (-1.5 * far, middle - 2.1 * far, 0.95 * far), (0, middle, 0.27 * far))):
                kit.camera(eye, at, 30)
                kit.picture(folder / f"{creature}_{name}_{view}{'_grey' if grey else ''}.png", (1100, 800))
        for floor in (True, False):
            shared.stage(floor)
            imp_models.put(name, one, imp_models.material(folder), place=(0, 20, 0), turn=35)
            imp = imp_moves.Actor(folder, 1)
            imp.stands(imp_moves.moment("Wait", 0.4), (150, -20, 0), 30)
            sentinel.voidling((-150, 0, 0), 25)
            kit.person(place=(235, 10, 0))
            kit.game_camera(800, (40, 0, 60))
            kit.picture(folder / f"{creature}_{name}_game_{'light' if floor else 'dark'}.png", (2560, 1440), (0.27, 0.30, 0.73, 0.78))


if __name__ == "__main__":
    main()
