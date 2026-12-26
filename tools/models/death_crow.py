"""A ragged carrion crow for Death: one mesh of rigid parts whose wings a material turns, its angle tables, and the pictures to judge it by.

    blender --background --factory-startup --python crow.py -- build                     writes Death_crow.fbx and turns.json
    blender --background --factory-startup --python crow.py -- shape <pictures>          grey: side, front, above, the game's camera
    blender --background --factory-startup --python crow.py -- move <pictures> [a:b]     the beat, gliding and folded, from both sides
    blender --background --factory-startup --python crow.py -- game <pictures>           the game's camera with a grey figure of 180 cm

<pictures> is the folder with death_reach_colour.png, _normal.png and _orm.png: the set this model wears. Lengths are centimetres, +x is the front,
+y is LEFT, +z is up, the zero is the middle of the body. Every picture is taken of the FBX that was read back in, and turned with nothing but
the numbers its corners carry, so what is seen is what the file holds.
"""
# ruff: noqa -- as its maker wrote it (2026-12-26); it is run by hand, in a folder of its own.

import json
import math
import pathlib
import subprocess
import sys

import bpy
import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
FBX = HERE / "Death_crow.fbx"
MOST = 3000
#: x, y (as a distance from the middle) and z of the two joints of a wing, spread level.
SHOULDER, WRIST = np.array((6.0, 4.5, 3.0)), np.array((9.5, 22.0, 2.9))
BODY, INNER, OUTER = 0, 128, 255

#: Places on the pictures (u, v; v = 0 is the lowest row), all of them with a whole cover. The dark cloth's upper band is safe over its whole length.
CLOTH = (0.01, 0.99, 0.885, 0.992)
BROWN = ((0.272, 0.032), (0.343, 0.029))  # dried brown ends of two old bones, each 0.055 long and 0.012 high
DUSTY = ((0.603, 0.880), (0.476, 0.865), (0.720, 0.953))  # where the dark cloth is dusty: grey, a little lighter than the rest
GREY = (0.207, 0.262, 0.031, 0.046)  # the same bone where it goes over from grey to brown

#: ONE BEAT IN TWELVE PHASES of 0.03 s: phase 0 is the top. Down with the wing stretched and the hand lagging, up with the wrist bent and drawn back.
BEAT = {"shoulder_up": [40, 31, 15, -4, -20, -30, -28, -14, 6, 24, 36, 42],
        "wrist_up": [-6, 5, 11, 11, 7, -3, -20, -36, -44, -40, -29, -16],
        "shoulder_back": [-3, -6, -8, -8, -6, -2, 4, 8, 10, 8, 4, 0],
        "wrist_back": [6, 0, -3, -3, 0, 5, 15, 27, 33, 29, 20, 12]}
GLIDING = {"shoulder_up": 9, "wrist_up": 4, "shoulder_back": -3, "wrist_back": 3}
FOLDED = {"shoulder_up": -17, "wrist_up": 2, "shoulder_back": 80, "wrist_back": 5}
KEYS = ("shoulder_up", "wrist_up", "shoulder_back", "wrist_back")


def unit(a):
    a = np.asarray(a, float)
    return a / np.linalg.norm(a)


class Mesh:
    """Corners with what each of them knows, and faces with the place of each of their corners on the pictures."""

    def __init__(self, seed):
        self.rng = np.random.default_rng(seed)
        self.v, self.f, self.uv, self.know = [], [], [], []
        self.part, self.left = BODY, True

    def add(self, corners, faces, places, luck=None):
        corners = np.array(corners, float)
        start, luck = len(self.v), self.rng.uniform(0.02, 0.98) if luck is None else luck
        if not self.left:
            corners = corners * (1, -1, 1)
        for face, place in zip(faces, places, strict=True):
            order = range(len(face)) if self.left else range(len(face) - 1, -1, -1)
            self.f.append([start + face[k] for k in order])
            self.uv.append([place[k] for k in order])
        self.v.extend(corners.tolist())
        self.know.extend([(self.part, 0 if self.left else 255, round(luck * 255))] * len(corners))

    def cloth(self, long, wide):
        """A free place on the dark cloth for something so large, as its lowest corner."""
        u0, u1, v0, v1 = CLOTH
        return np.array((self.rng.uniform(u0, max(u0 + 1e-3, u1 - long)), self.rng.uniform(v0, max(v0 + 1e-3, v1 - wide))))

    def loft(self, rings, places=None, ends=(True, True), luck=None):
        """Rings of the same number of corners, each counter-clockwise seen from the FIRST ring's outside turned along the way."""
        rings = np.asarray(rings, float)
        n, m = rings.shape[:2]
        if places is None:
            along = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(rings.mean(1), axis=0), axis=1))))
            around = np.linalg.norm(np.roll(rings, -1, 1) - rings, axis=2).max(0).sum()
            wide = min(0.10, around * 0.0045)
            at = self.cloth(along[-1] * 0.0045, wide)
            places = lambda i, j: at + (along[i] * 0.0045, j / m * wide)  # noqa: E731
        faces, spots = [], []
        for i in range(n - 1):
            for j in range(m):
                k = (j + 1) % m
                faces.append((i * m + j, i * m + k, (i + 1) * m + k, (i + 1) * m + j))
                spots.append((places(i, j), places(i, j + 1), places(i + 1, j + 1), places(i + 1, j)))
        for i, use in ((0, ends[0]), (n - 1, ends[1])):
            if use:
                ring = list(range(m))[::-1] if i == 0 else list(range(m))
                faces.append(tuple(i * m + j for j in ring))
                spots.append([places(i, j) for j in ring])
        self.add(rings.reshape(-1, 3), faces, spots, luck)

    def feather(self, base, way, lead, long, wide, kind="round", vane=0.3, bend=0.0, thick=0.42, roll=8.0, cut=1.0, bare=0.0, kink=0.0, ragged=0.5, few=False, worn=True):
        """One feather: a low roof whose ridge is the shaft, closed below. `lead` is its narrow side, which lies on top and shows the pale edge.

        `cut` is where it is broken off, `bare` how many centimetres of naked shaft stand out beyond that, `kink` by how many degrees it hangs there.
        """
        rng, base, way = self.rng, np.asarray(base, float), unit(way)
        lead = unit(np.asarray(lead, float) - way * (way @ np.asarray(lead, float)))
        up = np.cross(way, lead) * np.sign(np.cross(way, lead)[2])
        a = math.radians(roll)
        lead, up = lead * math.cos(a) + up * math.sin(a), up * math.cos(a) - lead * math.sin(a)
        shape = {"finger": ((0, .40), (.34, 1.0), (.52, .62), (.80, .56), (.94, .42), (1, .16)),
                 "round": ((0, .35), (.25, .85), (.62, 1.0), (.90, .82), (1, .34)),
                 "tail": ((0, .40), (.35, .75), (.72, 1.0), (.93, .86), (1, .36)),
                 "small": ((0, .55), (.62, 1.0), (1, .30))}[kind]
        s, w = np.array(shape).T
        if cut < 1:
            keep = s < cut - 0.06
            s, w = np.append(s[keep], cut), np.append(w[keep], np.interp(cut, s, w) * 0.9)
        n = len(s)
        # THE LINE OF THE SHAFT: bent evenly, and hanging down and aside behind a kink.
        line, d, at = [base], way, base
        for k in range(1, n):
            t = math.radians(bend) * (s[k] - s[k - 1]) * 2
            d = unit(d + up * math.tan(t))
            if kink and k == n - 2:
                b = math.radians(kink)
                d = unit(d * math.cos(b) - lead * math.sin(b) * 0.8 - up * math.sin(b) * 0.5)
            at = at + d * long * (s[k] - s[k - 1])
            line.append(at)
        line = np.array(line)
        ways = np.gradient(line, axis=0)
        ways /= np.linalg.norm(ways, axis=1)[:, None]
        out = wide * vane * w * (1 + 0.10 * rng.uniform(-1, 1, n))
        back = wide * (1 - vane) * w * (1 + 0.12 * rng.uniform(-1, 1, n))
        slip_out, slip_back = np.zeros(n), np.zeros(n)
        if ragged and n > 3:
            # A BITE out of the broad side, where the barbs have come apart, and at times one out of the narrow side.
            if rng.uniform() < 0.35 + 0.5 * ragged:
                back[rng.integers(2, n - 1)] *= rng.uniform(0.40, 0.68)
            if rng.uniform() < 0.4 * ragged:
                out[rng.integers(2, n - 1)] *= 0.35
        # ITS END IS FRAYED: the two sides and the shaft do not end together.
        fray = long * 0.035 + 0.5 * ragged
        slip_out[-1], slip_back[-1] = rng.uniform(-1.6, 0.5) * fray, rng.uniform(-2.0, 0.7) * fray
        if cut < 1:
            slip_out[-1], slip_back[-1] = -rng.uniform(0.6, 1.6), -rng.uniform(1.0, 2.6)
        high = thick * np.interp(s, (0, 0.3, 1), (1.0, 1.0, 0.45))
        rings = np.stack((line + lead * out[:, None] + ways * slip_out[:, None], line + up * high[:, None], line - lead * back[:, None] + ways * slip_back[:, None]), 1)
        # WHICH WAY ROUND: the ring has to run counter-clockwise seen from the tip.
        turn = np.cross(rings[1, 1] - rings[1, 0], rings[1, 2] - rings[1, 1]) @ ways[1]
        if turn < 0:
            rings = rings[:, ::-1]
        # THREE EDGES OF FOUR are only dusty, one is worn brown: brown on all of them made it a brown bird.
        edge = np.array(BROWN[rng.integers(2)] if rng.uniform() < 0.27 and kind != "small" else DUSTY[rng.integers(3)])
        broad, below = self.cloth(long * 0.0045, wide * 0.006), self.cloth(long * 0.0045, wide * 0.006)
        faces, spots = [], []
        for i in range(n - 1):
            for j in range(3):
                k = (j + 1) % 3
                faces.append((i * 3 + j, i * 3 + k, (i + 1) * 3 + k, (i + 1) * 3 + j))
                ids = [(i, j), (i, k), (i + 1, k), (i + 1, j)]
                pair = {j, k}
                narrow = pair == ({0, 1} if turn >= 0 else {1, 2})
                under = pair == {0, 2}
                if under:
                    place = [below + (s[p] * long * 0.0045, wide * 0.006 * (q == j)) for p, q in ids]
                elif narrow or (worn and i == n - 2 and cut == 1):
                    place = [edge + (s[p] * 0.052, 0.010 * (q == 1)) for p, q in ids]
                else:
                    place = [broad + (s[p] * long * 0.0045, wide * 0.006 * (q == 1)) for p, q in ids]
                spots.append(place)
        for ring in ((2, 1, 0), tuple(3 * (n - 1) + k for k in range(3))):
            faces.append(ring)
            spots.append([edge + (0.05 * (ring[0] > 2), 0.010 * (k % 3 == 1)) for k in ring])
        luck = rng.uniform(0.02, 0.98)
        self.add(rings.reshape(-1, 3), faces, spots, luck)
        if bare:
            # THE NAKED SHAFT goes on where the vane has gone; its root lies inside the vane.
            d, root = ways[-1], line[-1] - ways[-1] * 1.5 + up * high[-1] * 0.3
            side = np.cross(up, d)
            r = 0.30
            three = [(math.cos(t), math.sin(t)) for t in (0.5, 2.6, 4.7)]
            rows = [root + side * c * r + up * z * r for c, z in three] + [root + d * (bare + 1.5) * 0.7 + up * 0.2 + side * c * r * 0.75 + up * z * r * 0.75 for c, z in three]
            tip = root + d * (bare + 1.5) - up * 0.3
            faces = [(0, 1, 4, 3), (1, 2, 5, 4), (2, 0, 3, 5), (3, 4, 6), (4, 5, 6), (5, 3, 6), (2, 1, 0)]
            if np.cross(rows[1] - rows[0], rows[4] - rows[1]) @ (rows[0] - root) < 0:
                faces = [f[::-1] for f in faces]
            places = [[edge + (0.05 * (k > 2), 0.004 * (k % 3)) for k in f] for f in faces]
            self.add(np.array([*rows, tip]), faces, places, luck)

    def tuft(self, base, way, out, long, wide, high):
        """A flake of small feathers: it rises out of the skin to a low ridge and ends torn, its two halves not equally long. Its root is in the skin."""
        way = unit(np.asarray(way, float) - np.asarray(out, float) * (np.asarray(way, float) @ out))
        side = np.cross(out, way)
        one, other = self.rng.uniform(0.72, 1.0), self.rng.uniform(0.72, 1.0)
        corners = [base + side * wide / 2 - out * 0.8, base - side * wide / 2 - out * 0.8, base + out * high * 0.7 + way * long * 0.3,
                   base + way * long * one + out * high * 0.45 + side * wide * 0.20, base + way * long * other + out * high * 0.45 - side * wide * 0.20, base + way * long * 0.80 + out * high]
        faces = [(0, 3, 5, 2), (2, 5, 4, 1), (3, 4, 5), (0, 1, 4, 3)]
        middle = np.mean(corners, 0)
        faces = [f if np.cross(corners[f[1]] - corners[f[0]], corners[f[2]] - corners[f[0]]) @ (corners[f[0]] - middle) > 0 else f[::-1] for f in faces]
        spot = self.cloth(long * 0.0045, 0.03)
        flat = np.array(((0, 0), (0, 0.022), (0.004, 0.011), (long * 0.0045, 0.005), (long * 0.0045, 0.017), (long * 0.0036, 0.011))) + spot
        self.add(corners, faces, [[flat[k] for k in f] for f in faces])


# the body --------------------------------------------------------------------------------------------------------------------

#: From the tail's root to the forehead: x, middle z, half as wide, how far up, how far down. The chest is deep, the crown flat.
TRUNK = np.array(((-19.5, 0.9, 1.5, 0.8, 0.9), (-15.5, 0.9, 2.7, 1.5, 1.9), (-9.5, 0.6, 4.3, 3.3, 4.0), (-3, 0.3, 5.7, 4.6, 6.0), (4, 0.2, 6.0, 5.0, 7.2), (9.8, 0.8, 5.0, 4.3, 6.0),
                  (14.2, 1.9, 3.7, 3.0, 4.0), (17.8, 2.6, 3.25, 2.3, 3.2), (20.8, 2.6, 2.75, 1.85, 2.4), (23.1, 2.35, 1.5, 1.15, 1.25)))
ROUND = 12


def skin(x, angle):
    """A place on the body's skin and the way straight out of it; the angle runs from the left side over the back."""
    z, w, up, down = (np.interp(x, TRUNK[:, 0], TRUNK[:, k]) for k in (1, 2, 3, 4))
    c, s = math.cos(angle), math.sin(angle)
    high = up if s > 0 else down
    flat = 0.80 if s > 0 and x > 16 else 0.92
    p = np.array((x, w * math.copysign(abs(c) ** flat, c), z + high * math.copysign(abs(s) ** (1.12 if s > 0 and x > 16 else 1.0), s)))
    return p, unit((0, c / w, s / high))


def body(m):
    m.part, m.left = BODY, True
    rings = [[skin(x, -math.pi / 2 + j / ROUND * 2 * math.pi)[0] for j in range(ROUND)] for x in TRUNK[:, 0]]
    m.loft(rings, luck=0.5)
    # FLAKES OF PLUMAGE in rows, no two as long, thickest at the throat, the nape and the thighs.
    for x, many, long, wide, first, last in ((18.6, 3, 3.8, 2.8, 30, 150), (15.0, 5, 5.0, 3.4, 12, 168), (10.8, 4, 6.0, 4.4, 42, 138), (5.2, 4, 7.0, 4.6, 48, 132), (-1.5, 4, 7.0, 4.6, 40, 140), (-8.0, 4, 7.2, 4.2, 25, 155),
                                              (16.6, 4, 4.6, 3.2, 210, 330), (12.0, 4, 5.6, 4.4, 200, 340), (5.5, 4, 6.6, 5.2, 198, 342), (-1.5, 4, 7.0, 5.0, 198, 342), (-8.5, 4, 6.6, 4.2, 205, 335)):
        for a in np.linspace(first, last, many):
            a = math.radians(a + m.rng.uniform(-7, 7))
            at, long_ = x + m.rng.uniform(-0.8, 0.8), long * m.rng.uniform(0.85, 1.2)
            spot, out = skin(at, a)
            # IT FOLLOWS THE BODY, which grows thinner behind the chest: straight back it would stand off like a plate.
            way = unit(skin(at - long_, a + m.rng.uniform(-0.12, 0.12))[0] - spot)
            m.tuft(spot, way, unit(out - way * (out @ way)), long_, wide, m.rng.uniform(0.35, 0.65))


def beak(m):
    m.part, m.left = BODY, True
    u0, u1, v0, v1 = GREY

    def half(rows, n, luck=0.5):
        rings = []
        for x, w, top, low in rows:
            t = np.arange(n) / n * 2 * np.pi - np.pi / 2
            rings.append(np.stack((np.full(n, x), w * np.cos(t), (top + low) / 2 + (top - low) / 2 * np.sin(t)), 1))
        first, last = rows[0][0], rows[-1][0]
        m.loft(rings, lambda i, j: np.array((u1 - (rows[i][0] - first) / (last - first) * (u1 - u0), v0 + (v1 - v0) * abs(j / n * 2 - 1))), luck=luck)

    # THICK AND STRAIGHT: the ridge runs level for half its length and falls only at the point.
    half(((21.6, 1.55, 3.80, 2.10), (24.8, 1.25, 3.72, 2.00), (27.6, 0.88, 3.15, 1.82), (29.4, 0.28, 2.05, 1.50)), 8)
    half(((21.6, 1.35, 2.02, 0.70), (25.6, 0.98, 1.90, 0.82), (28.5, 0.28, 1.58, 1.22)), 7)
    # BRISTLES over its root.
    for y, z in ((0.0, 3.62), (1.15, 3.0), (-1.15, 3.0)):
        m.tuft(np.array((22.2, y, z)), (1, y * 0.12, 0), unit((0, y, 0.9 if y else 1)), 2.7, 1.5, 0.35)
    # THE EYES: small, dull, sunk under the brow, each in a ring of dry skin.
    for m.left in (True, False):
        spot, out = skin(20.3, math.radians(24))
        x, z = unit(np.cross((0, 0, 1), out)), None
        z = np.cross(out, x)
        t = np.arange(7) / 7 * 2 * np.pi
        rings = [spot + out * h + r * (np.cos(t)[:, None] * x + np.sin(t)[:, None] * z) for r, h in ((0.85, -0.35), (0.62, 0.10), (0.36, 0.04))]
        m.loft(rings, lambda i, j: np.array(((0.605, 0.300, 0.80)[i] + 0.002 * j, (0.885, 0.034, 0.10)[i])), (False, True), luck=0.5)
    m.left = True


def feet(m):
    """Drawn up under the belly: the shanks lie back, the toes are shut. Two toes of the right foot are gone."""
    m.part = BODY

    def bone(points, radii, n):
        points = np.asarray(points, float)
        rings = []
        for k, p in enumerate(points):
            d = unit(points[min(k + 1, len(points) - 1)] - points[max(k - 1, 0)])
            a = unit(np.cross(d, (0, 0.2, 1)))
            b = np.cross(d, a)
            t = np.arange(n) / n * 2 * np.pi
            rings.append(p + radii[k] * (np.cos(t)[:, None] * a + np.sin(t)[:, None] * b))
        m.loft(rings, lambda i, j: np.array((0.235 + 0.02 * i, 0.031 + 0.012 * j / n)), luck=0.5)

    for m.left in (True, False):
        more = 0.0 if m.left else -1.1
        knee, heel = np.array((-1.5, 2.7, -5.4)), np.array((-9.0 - more, 2.5, -5.0 + 0.5 * more))
        bone((knee, heel), (0.70, 0.55), 6)
        for k, (side, long) in enumerate(((-1.0, 3.2), (0.1, 3.8), (1.1, 3.1), (0.3, 2.4))):
            if not m.left and k in (0,):
                continue
            back = -1 if k < 3 else 0.5
            mid = heel + (back * long * 0.55, side * 0.75, -0.75)
            bone((heel, mid, mid + (back * long * 0.25, side * 0.15, 1.1 if k < 3 else -0.6)), (0.42, 0.36, 0.08), 4)
    m.left = True


# the wings and the tail ------------------------------------------------------------------------------------------------------

#: The flesh of the arm and of the hand: how far out, front edge, how deep, middle height, how thick.
ARM = ((2.5, 9.0, 10.5, 2.6, 3.4), (7.5, 10.8, 9.6, 3.0, 2.9), (13.5, 10.9, 8.2, 3.0, 2.3), (19.5, 12.3, 6.6, 2.9, 1.9), (23.0, 12.2, 4.6, 2.9, 1.2))
HAND = ((20.6, 12.0, 4.6, 2.9, 1.2), (23.2, 12.7, 5.4, 2.9, 1.9), (27.2, 12.3, 4.6, 2.9, 1.5), (31.2, 11.2, 3.2, 2.9, 1.0), (34.2, 9.8, 1.3, 2.9, 0.5))
CUT = ((0, 0.0), (0.10, 0.42), (0.38, 0.52), (0.75, 0.26), (1, 0.0), (0.75, -0.18), (0.38, -0.36), (0.10, -0.34))
#: The ten hand feathers from the outermost: where the root lies (x, out), degrees back from straight out, long, wide.
PRIMARIES = ((9.4, 32.6, 5, 17.0, 3.5), (9.0, 31.6, 13, 24.2, 4.0), (8.8, 30.4, 22, 26.8, 4.3), (8.7, 29.2, 31.5, 26.8, 4.4), (8.6, 28.0, 41.5, 25.0, 4.4), (8.5, 26.8, 52, 21.8, 4.4),
             (8.4, 25.6, 61, 19.6, 4.3), (8.3, 24.4, 69, 18.4, 4.3), (8.2, 23.2, 76, 17.6, 4.3), (8.2, 22.2, 82, 17.0, 4.3))
#: WHAT THE YEARS HAVE DONE, each side by itself: gone feathers, and those that are broken (where, how much bare shaft, how far it hangs).
GONE = {"left": {"hand": (7,), "arm": ()}, "right": {"hand": (3,), "arm": (4,)}}
BROKEN = {"left": {("hand", 2): {"cut": 0.66, "bare": 4.6}, ("hand", 4): {"kink": 34}, ("arm", 3): {"cut": 0.70, "bare": 3.4}},
          "right": {("hand", 1): {"kink": -26}, ("hand", 5): {"cut": 0.58, "bare": 5.2}, ("arm", 1): {"cut": 0.80, "bare": 2.6}, ("hand", 8): {"cut": 0.8}}}


def flesh(m, rows):
    """An arm's section along the way out: round in front, flat below, thin behind."""
    rings = [[(front - deep * a, out, z + thick * h) for a, h in CUT] for out, front, deep, z, thick in rows]
    m.loft([ring[::-1] for ring in rings], luck=0.5)


def on_the(rows, out, share):
    """A place on top of the flesh: so far out, and that share of its depth from the front."""
    rows = np.array(rows)
    front, deep, z, thick = (np.interp(out, rows[:, 0], rows[:, k]) for k in (1, 2, 3, 4))
    a, h = np.array(CUT[:5]).T
    return np.array((front - deep * share, out, z + thick * np.interp(share, a, h)))


def spread(angle, down=0.0):
    a, d = math.radians(angle), math.radians(down)
    return np.array((-math.sin(a) * math.cos(d), math.cos(a) * math.cos(d), -math.sin(d))), np.array((math.cos(a), math.sin(a), 0.0))


def wing(m, side):
    m.left = side == "left"
    rng = m.rng
    m.part = INNER
    flesh(m, ARM)
    # THE ARM'S FEATHERS from the wrist to the elbow; the nearer to the body, the higher it lies.
    for k in range(8):
        if k in GONE[side]["arm"]:
            continue
        out = 20.6 - 1.95 * k
        known = {"ragged": 0.7} | BROKEN[side].get(("arm", k), {})
        way, lead = spread(86 + 1.3 * k + rng.uniform(-2, 2), 2.0)
        m.feather(on_the(ARM, out, 0.72) - (0, 0, 0.75 - 0.05 * k), way, lead, (16.2 - 0.22 * k) * rng.uniform(0.95, 1.05), 4.3, "round", 0.34, bend=-5, **known)
    for k in range(8):
        way, lead = spread(84 + 1.5 * k + rng.uniform(-5, 5), 5.0)
        m.feather(on_the(ARM, 21.2 - 2.15 * k, 0.42), way, lead, 9.4 * rng.uniform(0.85, 1.15), 3.7, "small", 0.38, thick=0.5, ragged=0.4)
    for k in range(7):
        way, lead = spread(80 + 2.4 * k + rng.uniform(-8, 8), 7.0)
        m.feather(on_the(ARM, 20.8 - 2.4 * k, 0.12), way, lead, 6.0 * rng.uniform(0.8, 1.25), 3.4, "small", 0.42, thick=0.6, ragged=0.4)
    m.part = OUTER
    flesh(m, HAND)
    for k, (x, out, angle, long, wide) in enumerate(PRIMARIES):
        if k in GONE[side]["hand"]:
            continue
        known = {"ragged": 0.8} | BROKEN[side].get(("hand", k), {})
        way, lead = spread(angle + rng.uniform(-1.8, 1.8), 0)
        # THE FINGERS bend up under the bird's weight, the outermost most.
        m.feather((x, out, 2.55 + 0.05 * k), way, lead, long * rng.uniform(0.97, 1.03), wide, "finger" if k < 6 else "round", 0.27, bend=max(0, 9 - 1.6 * k), thick=0.5, **known)
    for k in range(6):
        way, lead = spread(16 + 12.5 * k + rng.uniform(-4, 4), 4.0)
        m.feather(on_the(HAND, 31.0 - 1.75 * k, 0.40), way, lead, (8.2 + 0.25 * k) * rng.uniform(0.85, 1.12), 3.1, "small", 0.38, thick=0.5, ragged=0.4)
    m.left = True


def tail(m):
    """Twelve places in a fan; one feather is gone, one broken with its shaft bare, one hangs."""
    m.part = BODY
    for k in range(6):
        for m.left in (True, False):
            if (k, m.left) == (3, False):
                continue
            known = {(2, True): {"cut": 0.62, "bare": 4.2}, (5, False): {"kink": 24}, (4, True): {"cut": 0.86}}.get((k, m.left), {})
            a = math.radians(2.6 + 5.7 * k + m.rng.uniform(-0.8, 0.8))
            way, lead = np.array((-math.cos(a), math.sin(a), -0.02)), np.array((-math.sin(a), math.cos(a), 0)) * (-1, 1, 1)
            lead = np.array((math.sin(a), math.cos(a), 0))
            m.feather((-14.2, 0.35 + 0.34 * k, 1.35 - 0.13 * k + (0.06 if m.left else 0)), way, lead, (16.4 - 0.30 * k) * m.rng.uniform(0.97, 1.02), 3.5, "tail", 0.36, bend=-3, roll=6, ragged=0.7, **known)
    m.left = True


# the file --------------------------------------------------------------------------------------------------------------------


def build():
    m = Mesh(20)
    body(m)
    beak(m)
    feet(m)
    tail(m)
    wing(m, "left")
    wing(m, "right")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 0.01
    corners = np.array(m.v)
    data = bpy.data.meshes.new("Death_crow")
    data.from_pydata(corners.tolist(), [], m.f)
    know = np.array(m.know)
    loops = np.zeros(len(data.loops), int)
    data.loops.foreach_get("vertex_index", loops)
    side = np.where(know[:, 1] == 0, 1.0, -1.0)
    joints = {"UV0": np.array([p for face in m.uv for p in face]),
              "UV1": np.column_stack((side * SHOULDER[1], np.full(len(side), SHOULDER[2])))[loops], "UV2": np.column_stack((side * WRIST[1], np.full(len(side), WRIST[2])))[loops],
              "UV3": np.tile((SHOULDER[0], WRIST[0]), (len(loops), 1))}
    for name, places in joints.items():
        data.uv_layers.new(name=name).data.foreach_set("uv", places.astype(np.float32).ravel())
    paint = data.color_attributes.new("Color", "FLOAT_COLOR", "CORNER")
    paint.data.foreach_set("color", np.column_stack((know / 255.0, np.ones(len(know))))[loops].astype(np.float32).ravel())
    data.materials.append(bpy.data.materials.new("Death_crow"))
    thing = bpy.data.objects.new("Death_crow", data)
    bpy.context.scene.collection.objects.link(thing)
    bpy.context.view_layer.objects.active = thing
    thing.select_set(True)
    data.polygons.foreach_set("use_smooth", [True] * len(data.polygons))
    data.set_sharp_from_angle(angle=math.radians(48))
    change = thing.modifiers.new("three", "TRIANGULATE")
    change.keep_custom_normals = True
    bpy.ops.object.modifier_apply(modifier=change.name)
    count = len(thing.data.polygons)
    if count > MOST:
        raise SystemExit(f"CROW {count} triangles, and it may have {MOST}")
    bpy.ops.export_scene.fbx(filepath=str(FBX), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="FACE", colors_type="LINEAR", apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_NONE")
    crow = Crow()
    size = np.ptp(crow.rest, axis=0)
    lowest = {name: round(float(crow.turned(angles)[:, 2].min()), 1) for name, angles in states().items()}
    write_turns(lowest)
    print("CROW triangles", count, "size", size.round(1), "from", crow.rest.min(0).round(1), "to", crow.rest.max(0).round(1))
    print("CROW lowest", lowest)
    floating(crow)


def floating(crow):
    """NOTHING FLOATS: every closed piece comes within 3 mm of another one, or reaches into it, in every state."""
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree

    data = crow.thing.data
    faces = [tuple(f.vertices) for f in data.polygons]
    # Corners at one place are one: the file may hold them twice.
    _, same = np.unique(crow.rest.round(4), axis=0, return_inverse=True)
    head = list(range(same.max() + 1))

    def top(k):
        while head[k] != k:
            head[k] = head[head[k]]
            k = head[k]
        return k

    for f in faces:
        for k in f[1:]:
            head[top(same[k])] = top(same[f[0]])
    piece = np.array([top(k) for k in same])
    names, worst = np.unique(piece), {}
    for name, angles in states().items():
        p = crow.turned(angles)
        for one in names:
            others = [f for f in faces if piece[f[0]] != one]
            tree = BVHTree.FromPolygons([Vector(q) for q in p], others)
            mine, gap = np.flatnonzero(piece == one), 99.0
            for k in mine:
                hit = tree.find_nearest(Vector(p[k]))
                gap = min(gap, 0.0 if (Vector(p[k]) - hit[0]).dot(hit[1]) < 0 else hit[3])
            worst[name] = max(worst.get(name, 0), gap)
            if name == "phase_0" and gap > 0.15:
                print("CROW apart by", round(gap, 2), "cm:", crow.rest[mine].mean(0).round(1), len(mine), "corners")
    print("CROW", len(names), "pieces; the largest gap between a piece and the next, in cm:", {k: round(v, 2) for k, v in worst.items()})


def states():
    out = {f"phase_{k}": tuple(BEAT[key][k] for key in KEYS) for k in range(12)}
    return out | {"gliding": tuple(GLIDING[key] for key in KEYS), "folded": tuple(FOLDED[key] for key in KEYS)}


def write_turns(lowest):
    side = lambda one: {"y_left": one[1], "y_right": -one[1], "z": one[2], "x": one[0]}  # noqa: E731
    (HERE / "turns.json").write_text(json.dumps({
        "unit": "centimetres and degrees, in the FBX file's own axes: +x front, +y LEFT, +z up, zero in the middle of the body",
        "turning_points": {"shoulder": side(SHOULDER.tolist()), "wrist": side(WRIST.tolist())},
        "corner": {"UV0": "death_reach pictures", "UV1": "(y, z) of the shoulder", "UV2": "(y, z) of the wrist", "UV3": "(x of the shoulder, x of the wrist)",
                   "R": "0 body, head, tail, feet; 128 inner wing; 255 outer wing", "G": "0 left, 255 right", "B": "random for each feather; 128 on flesh, beak and feet"},
        "how_to_turn": ["out = (y - joint.y) * s, where s is the sign of joint.y; x = x - joint.x; z = z - joint.z",
                        "first back: x1 = x*cos(back) - out*sin(back); out1 = out*cos(back) + x*sin(back)",
                        "then up: out2 = out1*cos(up) - z*sin(up); z2 = z*cos(up) + out1*sin(up)",
                        "add the joint again (y = joint.y + s*out2). R = 255 is turned about the wrist FIRST and then, like R = 128, about the shoulder. Normals the same without the joints."],
        "unreal": "its importer makes y = -y of every corner and v = 1 - v of every row of UVs: there the shoulder's y is -UV1.x and its z is 1 - UV1.y; the same for UV2; the wrist's x is 1 - UV3.y",
        "beat_seconds": 0.36, "phases": 12, "beat": BEAT, "gliding": GLIDING, "folded": FOLDED, "lowest_z_from_the_zero": lowest,
        "least_height_of_the_zero_above_the_floor": math.ceil(-min(lowest.values()))}, indent=1) + "\n", encoding="utf-8")


class Crow:
    """The FBX read back in: its corners in centimetres, and what each of them carries."""

    def __init__(self):
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=str(FBX), colors_type="LINEAR")
        self.thing = next(iter(set(bpy.data.objects) - before))
        data = self.thing.data
        n = len(data.vertices)
        raw = np.zeros(n * 3)
        data.vertices.foreach_get("co", raw)
        world = np.array(self.thing.matrix_world)
        scale = bpy.context.scene.unit_settings.scale_length
        self.rest = (raw.reshape(-1, 3) @ world[:3, :3].T + world[:3, 3]) * scale * 100
        self.thing.matrix_world = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]
        loops = np.zeros(len(data.loops), int)
        data.loops.foreach_get("vertex_index", loops)

        def of(layer, key, width):
            got = np.zeros(len(loops) * width, np.float32)
            layer.data.foreach_get(key, got)
            out = np.zeros((n, width))
            out[loops] = got.reshape(-1, width)
            return out

        self.uv = [of(data.uv_layers[k], "uv", 2) for k in range(4)]
        self.paint = of(data.color_attributes[0], "color", 4)
        # LARGER NUMBERS THAN ONE stay as they are in a file; the check is that they came through.
        if not (np.allclose(np.abs(self.uv[1]), (SHOULDER[1], SHOULDER[2]), atol=1e-3) and np.allclose(self.uv[3], (SHOULDER[0], WRIST[0]), atol=1e-3)):
            raise SystemExit("CROW the turning points did not come through the file")
        if set(np.unique((self.paint[:, 0] * 255).round())) != {0, 128, 255}:
            raise SystemExit(f"CROW red is {np.unique((self.paint[:, 0] * 255).round())}")

    def turned(self, angles):
        su, wu, sb, wb = np.radians(np.asarray(angles, float))
        p, red = self.rest.copy(), self.paint[:, 0]

        def about(p, joint, up, back):
            s = np.sign(joint[:, 1])
            q = p - joint
            x, out, z = q[:, 0], q[:, 1] * s, q[:, 2]
            x, out = x * math.cos(back) - out * math.sin(back), out * math.cos(back) + x * math.sin(back)
            out, z = out * math.cos(up) - z * math.sin(up), z * math.cos(up) + out * math.sin(up)
            return np.column_stack((x, out * s, z)) + joint

        wrist, shoulder = np.column_stack((self.uv[3][:, 1], self.uv[2])), np.column_stack((self.uv[3][:, 0], self.uv[1]))
        p = np.where(red[:, None] > 0.75, about(p, wrist, wu, wb), p)
        return np.where(red[:, None] > 0.25, about(p, shoulder, su, sb), p)

    def pose(self, angles, at=(0, 0, 0), yaw=0.0, pitch=0.0, bank=0.0):
        p = self.turned(angles)
        for a, i, j in ((bank, 1, 2), (-pitch, 0, 2), (yaw, 0, 1)):
            c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
            p[:, i], p[:, j] = p[:, i] * c - p[:, j] * s, p[:, i] * s + p[:, j] * c
        self.thing.data.vertices.foreach_set("co", (p + at).ravel())
        # The file's own normals were for the wings at rest.
        if self.thing.data.has_custom_normals:
            with bpy.context.temp_override(object=self.thing, active_object=self.thing):
                bpy.ops.mesh.customdata_custom_splitnormals_clear()
            self.thing.data.set_sharp_from_angle(angle=math.radians(48))
        self.thing.data.update()


# the pictures ----------------------------------------------------------------------------------------------------------------


def scene_for(samples):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.scale_length = 0.01
    scene.render.engine = "CYCLES"
    bpy.ops.preferences.addon_enable(module="cycles")
    wanted = bpy.context.preferences.addons["cycles"].preferences
    wanted.compute_device_type = "OPTIX"
    wanted.get_devices()
    for device in wanted.devices:
        device.use = device.type == "OPTIX"
    scene.cycles.device, scene.cycles.samples, scene.cycles.use_denoising, scene.cycles.max_bounces = "GPU", samples, True, 3
    scene.view_settings.view_transform = "Standard"
    scene.render.image_settings.file_format = "JPEG"
    scene.render.image_settings.quality = 93
    world = bpy.data.worlds.new("w")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.16, 0.16, 0.165, 1)
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy, sun.data.angle = 1.55, 0.15
    sun.rotation_euler = (math.radians(28), math.radians(24), 0)
    scene.collection.objects.link(sun)
    return scene


def plain(name, colour, rough=0.9, noisy=0.0):
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    skin_ = made.node_tree.nodes["Principled BSDF"]
    skin_.inputs["Base Color"].default_value = (*colour, 1)
    skin_.inputs["Roughness"].default_value = rough
    skin_.inputs["Specular IOR Level"].default_value = 0.15
    if noisy:
        tree = made.node_tree
        place, cloud, ramp = tree.nodes.new("ShaderNodeTexCoord"), tree.nodes.new("ShaderNodeTexNoise"), tree.nodes.new("ShaderNodeMapRange")
        cloud.inputs["Scale"].default_value, cloud.inputs["Detail"].default_value = 0.035, 8
        ramp.inputs["To Min"].default_value, ramp.inputs["To Max"].default_value = colour[0] * (1 - noisy), colour[0] * (1 + noisy)
        tree.links.new(place.outputs["Object"], cloud.inputs["Vector"])
        tree.links.new(cloud.outputs["Fac"], ramp.inputs["Value"])
        tree.links.new(ramp.outputs["Result"], skin_.inputs["Base Color"])
    return made


def worn(pictures):
    """The shared pictures as the game's material wears them: hardly any highlight, at least as rough as cloth."""
    made = plain("crow", (0.1, 0.1, 0.1))
    tree, skin_ = made.node_tree, made.node_tree.nodes["Principled BSDF"]
    row = tree.nodes.new("ShaderNodeUVMap")
    row.uv_map = "UV0"
    got = {}
    for kind in ("colour", "normal", "orm"):
        node = got[kind] = tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(pathlib.Path(pictures) / f"death_reach_{kind}.png"))
        node.image.colorspace_settings.name = "sRGB" if kind == "colour" else "Non-Color"
        tree.links.new(row.outputs[0], node.inputs[0])
    parts, bump = tree.nodes.new("ShaderNodeSeparateColor"), tree.nodes.new("ShaderNodeNormalMap")
    bump.uv_map, bump.inputs["Strength"].default_value = "UV0", 0.7
    tree.links.new(got["colour"].outputs[0], skin_.inputs["Base Color"])
    tree.links.new(got["orm"].outputs[0], parts.inputs[0])
    tree.links.new(parts.outputs["Green"], skin_.inputs["Roughness"])
    tree.links.new(got["normal"].outputs[0], bump.inputs["Color"])
    tree.links.new(bump.outputs[0], skin_.inputs["Normal"])
    return made


def floor(z):
    data = bpy.data.meshes.new("floor")
    a = 4000
    data.from_pydata([(-a, -a, z), (a, -a, z), (a, a, z), (-a, a, z)], [], [(0, 1, 2, 3)])
    thing = bpy.data.objects.new("floor", data)
    data.materials.append(plain("stone", (0.118,) * 3, 0.85, 0.25))
    bpy.context.scene.collection.objects.link(thing)
    return thing


def shoot(path, look, off, view=None, wide=None, size=(960, 540)):
    """One picture. `view` is a field of view in degrees across, `wide` instead of it a flat picture so many centimetres across."""
    from mathutils import Vector

    scene = bpy.context.scene
    if not scene.camera:
        scene.camera = bpy.data.objects.new("eye", bpy.data.cameras.new("eye"))
        scene.collection.objects.link(scene.camera)
        scene.camera.data.clip_end, scene.camera.data.clip_start = 20000, 1
    eye = scene.camera
    eye.location = Vector(look) + Vector(off)
    eye.rotation_euler = (-Vector(off)).to_track_quat("-Z", "Y").to_euler()
    if wide:
        eye.data.type, eye.data.ortho_scale = "ORTHO", wide
    else:
        eye.data.type, eye.data.angle = "PERSP", math.radians(view)
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def sheet(files, words, across, out):
    inputs = [k for f in files for k in ("-i", str(f))]
    font = "C\\:/Windows/Fonts/arial.ttf"
    chain = [f"[{k}:v]drawtext=fontfile='{font}':text='{w}':x=10:y=8:fontsize=18:fontcolor=white[t{k}]" for k, w in enumerate(words)]
    rows = len(files) // across
    for r in range(rows):
        chain.append("".join(f"[t{r * across + c}]" for c in range(across)) + (f"hstack=inputs={across}[r{r}]" if across > 1 else f"null[r{r}]"))
    chain.append("".join(f"[r{r}]" for r in range(rows)) + (f"vstack=inputs={rows}[out]" if rows > 1 else "null[out]"))
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", *inputs, "-filter_complex", ";".join(chain), "-map", "[out]", "-frames:v", "1", "-q:v", "2", str(out)], check=True)
    for f in files:
        pathlib.Path(f).unlink()


#: THE GAME'S CAMERA: 60 degrees from above, 800 cm away, 90 degrees across. From behind the bird and a little from the side.
def game_eye(yaw=0.0):
    a = math.radians(yaw)
    return np.array((-math.cos(a) * 400, -math.sin(a) * 400, 800 * math.sin(math.radians(60))))


def dressed(crow, material):
    crow.thing.data.materials.clear()
    crow.thing.data.materials.append(material)


def shape():
    scene_for(48)
    crow = Crow()
    dressed(crow, plain("grey", (0.36, 0.36, 0.36)))
    crow.pose((0, 0, 0, 0))
    ground = floor(-45)
    files = [HERE / f"_s{k}.jpg" for k in range(6)]
    shoot(files[0], (0, 0, 0), (0, -900, 0), wide=74)
    shoot(files[1], (0, 0, 0), (900, 0, 60), wide=122)
    crow.pose((0, 0, 0, 0), yaw=90)
    shoot(files[2], (0, 0, 0), (0, -0.01, 900), wide=125)
    crow.pose(states()["gliding"], yaw=50)
    shoot(files[3], (0, 0, 0), game_eye(), view=11.5)
    shoot(files[4], (15, 0, 1), (160, -170, 90), view=24)
    ground.hide_render = True
    shoot(files[5], (0, 0, 0), (100, -140, -110), view=52)
    sheet(files, ("side, spread level", "front", "above", "the camera of the game, 7 times enlarged", "near", "from below"), 2, HERE / "sheet_shape.jpg")


def move(pictures, share):
    scene_for(24)
    crow = Crow()
    dressed(crow, worn(pictures))
    ground = floor(-130)
    all_ = states()
    names = ("phase_0", "phase_2", "phase_4", "phase_6", "phase_8", "phase_10", "gliding", "folded")
    files = []
    for k, name in enumerate(names):
        crow.pose(all_[name], yaw=35)
        ground.hide_render = False
        files.append(HERE / f"_m{k}.jpg")
        if k in share:
            shoot(files[-1], (0, 0, 0), game_eye(), view=11.5, size=(480, 330))
    for k, name in enumerate(names):
        crow.pose(all_[name])
        files.append(HERE / f"_m{k + 8}.jpg")
        if k + 8 in share:
            shoot(files[-1], (0, 0, 4), (420, -800, 60), wide=112, size=(480, 330))
    if max(share) == 15:
        words = [n.replace("_", " ") for n in names]
        sheet([files[i] for i in (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)], [f"game, {w}" for w in words] + [f"side, {w}" for w in words], 4, HERE / "sheet_move.jpg")


def figure(at):
    """A standing man in grey, 180 cm tall, of plain balls and rods."""
    grey = plain("figure", (0.22, 0.22, 0.22))
    for one, size, spot in (("ball", (9.5, 8, 11.5), (0, 0, 168)), ("ball", (12, 19, 30), (0, 0, 126)), ("ball", (11, 16, 14), (0, 0, 98)), ("rod", (7.5, 7.5, 47), (0, 10, 47)), ("rod", (7.5, 7.5, 47), (0, -10, 47)),
                            ("rod", (4.8, 4.8, 32), (0, 22, 114)), ("rod", (4.8, 4.8, 32), (0, -22, 114)), ("ball", (8, 24, 7), (0, 0, 145)), ("rod", (5, 5, 8), (0, 0, 155)), ("ball", (14, 6, 5), (5, 10, 5)), ("ball", (14, 6, 5), (5, -10, 5))):
        where = np.array(spot) + at
        if one == "ball":
            bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=14, radius=1, location=where)
        else:
            bpy.ops.mesh.primitive_cylinder_add(vertices=20, radius=1, depth=2, location=where)
        thing = bpy.context.object
        thing.scale = size
        for face in thing.data.polygons:
            face.use_smooth = True
        thing.data.materials.append(grey)


def game(pictures):
    scene_for(96)
    skin_ = worn(pictures)
    floor(0)
    figure(np.array((0, 0, 0)))
    all_ = states()
    for name, at, yaw, pitch, bank in (("gliding", (40, -150, 150), 60, 0, -8), ("phase_3", (150, 230, 160), 200, 0, 6), ("folded", (-40, 125, 135), -85, 48, 0)):
        crow = Crow()
        dressed(crow, skin_)
        crow.pose(all_[name], at, yaw, pitch, bank)
    shoot(HERE / "game_camera.jpg", (0, 0, 90), game_eye(), view=90, size=(1280, 720))


if __name__ == "__main__":
    what, *rest = sys.argv[sys.argv.index("--") + 1 :]
    if what == "build":
        build()
    elif what == "shape":
        shape()
    elif what == "move":
        first, last = map(int, rest[1].split(":")) if len(rest) > 1 else (0, 16)
        move(rest[0], range(first, last))
    else:
        game(rest[0])
