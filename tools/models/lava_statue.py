"""The fallen statue on the last floor of Demonic's lava islands: broken by its fall it lies on its back in the lava, seen from above. The roaring horned face, the
chest and one claw stand out, a heavy chain runs from the claw's cuff over the chest into the lava. HEWN STONE, NOT CLAY: it is built from blocks with flat faces, as a
mason cuts them. EVERY PART HAS BROKEN FROM THE NEXT and lies at an angle of its own, with lava in the gaps.

The model is one field of distances. `x` is to the right on the screen, `y` up the screen (the camera's way, +X in the game), `z` up; the lava is at 0. Its lengths are
centimetres before `SCALE`. Pure numpy: `python tools/models/lava_statue.py <picture.png> [step]` draws it in plain grey from the game's camera without Blender and
without the graphics card, with a man of 180 cm on the shore, and beside it the black outline and the face at 60 dots.
"""

from __future__ import annotations

import itertools
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from field import noise, shards  # noqa: E402

LOW, HIGH = np.array([-960.0, -620.0, -24.0]), np.array([990.0, 600.0, 580.0])
SCALE = 0.5


def turned(x: float, y: float, z: float) -> np.ndarray:
    """A turn by so many degrees round each axis, x first."""
    a, b, c = np.radians((x, y, z))
    return (np.array(((np.cos(c), -np.sin(c), 0), (np.sin(c), np.cos(c), 0), (0, 0, 1))) @ np.array(((np.cos(b), 0, np.sin(b)), (0, 1, 0), (-np.sin(b), 0, np.cos(b))))
            @ np.array(((1, 0, 0), (0, np.cos(a), -np.sin(a)), (0, np.sin(a), np.cos(a)))))


def planes(points: np.ndarray) -> np.ndarray:
    """The faces of the block that has these corners, as normals and distances."""
    found = []
    for a, b, c in itertools.combinations(points, 3):
        n = np.cross(b - a, c - a)
        size = np.linalg.norm(n)
        if size < 1e-6:
            continue
        n = n / size
        off = points @ n - a @ n
        if off.max() > 1e-4 and off.min() < -1e-4:
            continue
        n = -n if off.max() > 1e-4 else n
        row = (*n, a @ n)
        if not any(np.allclose(row, f, atol=1e-3) for f in found):
            found.append(row)
    return np.array(found)


class Stone:
    """The field, on a grid."""

    def __init__(self, step: float):
        self.step = step
        self.axes = [np.arange(a, b + step, step, dtype=np.float32) for a, b in zip(LOW, HIGH, strict=True)]
        self.d = np.full([len(a) for a in self.axes], 60.0, np.float32)
        self.tint = np.zeros(self.d.shape, np.uint8)

    def lie(self, about=(0, 0, 0), turn=(0, 0, 0), move=(0, 0, 0), grow=1.0):
        """How the part that is built next lies: turned round a point, made larger there, and moved."""
        self.now = (np.array(about, float), turned(*turn), np.array(move, float), grow)

    def put(self, p):
        about, turn, move, grow = getattr(self, "now", (0, np.eye(3), 0, 1))
        return (p - about) * grow @ turn.T + about + move

    def part(self, low, high, room=26.0):
        cut = tuple(slice(max(0, int((a - room - o) / self.step)), max(0, int((b + room - o) / self.step) + 2)) for a, b, o in zip(low, high, LOW, strict=True))
        return cut, np.meshgrid(*[axis[c] for axis, c in zip(self.axes, cut, strict=True)], indexing="ij", sparse=True)

    def join(self, cut, d, soft, tint=0):
        old = self.d[cut]
        if soft > 0:
            h = np.clip(0.5 + 0.5 * (old - d) / soft, 0, 1)
            new = old + (d - old) * h - soft * h * (1 - h)
        else:
            new = np.minimum(old, d)
        self.tint[cut] = np.where(d < old, tint, self.tint[cut])
        self.d[cut] = new

    @staticmethod
    def of(faces, grid, worn):
        """Distance to a block; `worn` rounds its edges by about so much, as weather does."""
        x, y, z = grid
        far = [n[0] * x + n[1] * y + n[2] * z - n[3] for n in faces]
        top = far[0]
        for f in far[1:]:
            h = np.clip(0.5 + 0.5 * (f - top) / worn, 0, 1)
            top = top + (f - top) * h + worn * h * (1 - h)
        return top

    def block(self, points, soft=0.0, worn=3.0, away=False, both=False, tint=0):
        points = np.array(points, float)
        tint = tint or getattr(self, "fine", 0)
        for side in (1, -1) if both else (1,):
            p = self.put(points * (side, 1, 1))
            if (p.min(0) > HIGH).any() or (p.max(0) < LOW).any():
                continue
            cut, grid = self.part(p.min(0), p.max(0))
            d = self.of(planes(p), grid, worn)
            if away:
                old = self.d[cut]
                self.tint[cut] = np.where(-d > old - 1.5 * self.step, tint if tint == 5 else 2, self.tint[cut])
                self.d[cut] = np.maximum(old, -d)
            else:
                self.join(cut, d, soft, tint)

    def beam(self, line, wide, around=6, soft=0.0, worn=3.0, turn=0.0, tint=0, flat=1.0):
        """A limb hewn along a line: one block for each stretch, `around` faces."""
        line, wide = np.array(line, float), np.array(wide, float)
        if len(line) > 2:
            # THE JOINTS are filled, so that no slit opens at the outside of a bend.
            for p, w in zip(line[1:-1], wide[1:-1], strict=True):
                self.block([p + w * 0.80 * np.array(c) for c in itertools.product((-1, 1), repeat=3) for c in (np.array(c) / 1.35,)], soft, worn, tint=tint)
        for k in range(len(line) - 1):
            way = line[k + 1] - line[k]
            way /= np.linalg.norm(way)
            u = np.cross(way, (0, 0, 1.0) if abs(way[2]) < 0.9 else (0, 1.0, 0))
            u /= np.linalg.norm(u)
            v = np.cross(way, u)
            a = np.arange(around) * 2 * np.pi / around + turn
            ring = np.outer(np.cos(a), u) + np.outer(np.sin(a) * flat, v)
            self.block(np.r_[line[k] + ring * wide[k], line[k + 1] + ring * wide[k + 1]], soft, worn, tint=tint)

    def ring(self, at, way, up, long, wide, r, tint=1):
        """One link of a chain: a bar bent to a long ring in the plane of `way` and `up`."""
        at, way, up = (np.array(v, float) for v in (at, way, up))
        way /= np.linalg.norm(way)
        up -= way * (up @ way)
        up /= np.linalg.norm(up)
        cut, (x, y, z) = self.part(at - long, at + long, 6)
        q = [x - at[0], y - at[1], z - at[2]]
        a = sum(c * w for c, w in zip(q, way, strict=True))
        b = sum(c * w for c, w in zip(q, up, strict=True))
        c = np.sqrt(np.maximum(sum(k * k for k in q) - a * a - b * b, 0))
        flat = np.hypot(np.maximum(np.abs(a) - (long - wide), 0), b) - wide
        self.join(cut, np.hypot(flat, c) - r, 0, tint)

    def height(self, x, y):
        """How high the stone stands at a place."""
        i, j = (int(round((v - o) / self.step)) for v, o in zip((x, y), LOW, strict=False))
        column = np.nonzero(self.d[i, j] < 0)[0]
        return self.axes[2][column[-1]] if len(column) else 0.0


def head(s: Stone) -> None:
    """A face that roars: brow like a beam, deep pits under it, broad nose, the lip drawn up in folds, the jaw fallen open, few large teeth."""
    s.block([(x, y, z) for a, y, z in ((104, 262, 0), (72, 336, 0), (62, 326, 116), (92, 256, 146), (48, 282, 174), (108, 150, 0), (104, 158, 122), (84, 20, 0), (76, 60, 116)) for x in (a, -a)], worn=4)
    # THE PITS, black with soot, cut before the brow is laid over them.
    s.block([(12, 170, 240), (22, 214, 240), (100, 236, 240), (110, 200, 240), (60, 160, 240), (24, 176, -20), (30, 206, -20), (90, 222, -20), (96, 196, -20), (58, 170, -20)], away=True, both=True, tint=5, worn=1.5)
    # THE BROW: low at the nose, high outside, and it hangs over the pits.
    s.block([(0, 196, 212), (0, 256, 212), (22, 192, 226), (30, 250, 224), (112, 246, 196), (118, 292, 180), (134, 256, 150), (128, 282, 130), (16, 210, 150), (100, 256, 128), (0, 270, 160), (60, 296, 178)], both=True, worn=4)
    s.block([(-15, 188, 222), (15, 188, 222), (-20, 234, 224), (20, 234, 224), (0, 210, 238), (-22, 196, 170), (22, 196, 170), (0, 260, 190)], worn=2)
    s.block([(0, 256, 206), (0, 336, 150), (30, 260, 198), (52, 322, 132), (74, 282, 176), (0, 336, 100), (70, 306, 100), (84, 276, 130)], both=True, worn=4)
    s.block([(x, y, z) for a, y, z in ((30, 258, 208), (40, 338, 148), (18, 302, 206), (30, 258, 100), (40, 338, 90)) for x in (a, -a)], worn=3)
    # Nose, short and broad, its wings drawn up.
    s.block([(-14, 186, 206), (14, 186, 206), (-20, 134, 228), (20, 134, 228), (-46, 122, 190), (46, 122, 190), (-20, 116, 204), (20, 116, 204), (-26, 180, 150), (26, 180, 150), (-48, 122, 140), (48, 122, 140)], worn=3)
    s.block([(12, 120, 210), (32, 126, 196), (28, 108, 200), (14, 108, 204), (18, 140, 176), (30, 136, 172)], away=True, both=True, worn=1.5)
    # Cheekbones, and the folds from the nose past the mouth.
    s.block([(48, 158, 180), (112, 196, 172), (134, 188, 138), (122, 130, 134), (84, 112, 150), (58, 128, 176), (92, 160, 190), (56, 150, 90), (128, 184, 90), (90, 108, 90)], both=True, worn=4)
    s.block([(38, 146, 200), (54, 142, 194), (92, 84, 172), (106, 40, 150), (90, 34, 146), (66, 92, 178), (44, 120, 150), (110, 70, 120), (92, 30, 110)], both=True, worn=3)
    # The upper lip, a thick arch, high under the nose.
    s.block([(0, 118, 204), (0, 94, 206), (38, 124, 198), (44, 92, 196), (78, 84, 172), (72, 56, 160), (0, 112, 130), (76, 80, 120), (0, 92, 140), (70, 54, 120)], both=True, worn=3)
    # THE JAW, fallen open: a square chin and two bars that go up to the cheeks.
    s.block([(x, y, z) for a, y, z in ((38, -58, 186), (56, -18, 178), (36, -10, 184), (30, -84, 158), (64, -34, 130), (40, -88, 60), (66, -30, 60)) for x in (a, -a)], worn=4)
    s.block([(48, -48, 172), (66, -20, 166), (62, -8, 160), (114, 74, 150), (126, 90, 128), (96, 96, 140), (60, -40, 60), (124, 96, 60), (84, 60, 60)], both=True, worn=3)
    s.block([(x, y, z) for a, y, z in ((58, 84, 260), (72, 40, 260), (52, -8, 260), (30, -14, 260), (44, 80, -40), (56, 40, -40), (42, 0, -40), (24, -4, -40)) for x in (a, -a)], away=True, tint=5, worn=2)
    # TEETH: four like fingers, and two blunt ones between the upper pair.
    s.fine = 3
    s.block([(38, 92, 184), (64, 82, 172), (62, 90, 150), (40, 96, 150), (46, 24, 196), (52, 26, 190)], both=True, worn=2)
    s.block([(6, 98, 184), (28, 98, 182), (8, 96, 156), (27, 96, 154), (11, 66, 184), (22, 66, 183), (14, 68, 172)], both=True, worn=2)
    s.block([(18, -16, 178), (42, -14, 174), (40, -8, 146), (20, -10, 146), (30, 44, 194), (34, 42, 188)], both=True, worn=2)
    s.fine = 0
    # A beard cut as three wedges below the chin.
    for x, long in ((0, 74), (40, 52)):
        s.block([(x - 17, -72, 168), (x + 17, -70, 164), (x, -78, 184), (x - 15, -80, 110), (x + 15, -78, 110), (x + 3, -78 - long, 128)], both=x > 0, worn=2)


def horn(s: Stone, line, wide, seed) -> None:
    """Six faces, cut in broad steps as a horn's rings are."""
    rng = np.random.default_rng(seed)
    line, wide = np.array(line, float), np.array(wide, float)
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    at = np.linspace(0, run[-1], max(3, int(run[-1] / 62)))
    points = np.stack([np.interp(at, run, line[:, k]) for k in range(3)], 1)
    size = np.interp(at, run, wide)
    s.beam(points, size * 0.93, 6, worn=3)
    for a, b, big, small in zip(points[:-1], points[1:], size[:-1], size[1:], strict=True):
        s.beam([a, b - 0.12 * (b - a)], [big * rng.uniform(1.06, 1.16), 0.5 * (big + small) * 0.98], 6, worn=3)


def trunk(s: Stone) -> None:
    half = [(8, -70, 150), (14, -322, 138), (60, -92, 200), (74, -300, 196), (200, -66, 204), (232, -336, 172), (384, -110, 152), (394, -292, 112), (150, -190, 226), (286, -196, 206),
            (8, -60, -20), (10, -344, -20), (404, -106, -20), (404, -314, -20), (228, -356, 30)]
    side = [(34, -40, 158), (104, 44, 118), (366, -74, 176), (352, -30, 104), (200, -66, 196), (60, -84, 150), (30, 40, -20), (370, -20, -20), (380, -90, -20), (34, -90, -20)]
    ribs = [(14, -352, 142), (250, -356, 116), (352, -330, 66), (330, -420, 24), (200, -486, 6), (70, -548, 0), (14, -520, 18), (120, -400, 132), (10, -350, -24), (360, -330, -24), (330, -440, -24), (70, -590, -24), (10, -560, -24)]
    for way, about, turn, move in ((1, (200, -200, 60), (3, 4, -4), (12, 4, 4)), (-1, (-200, -200, 60), (-3, -11, 5), (-16, -22, -34))):
        flip = np.array((way, 1, 1))
        s.lie(about, turn, move)
        s.block(np.array(half) * flip, worn=5)
        s.lie(about, (0, turn[1] * 0.7, turn[2] - 3 * way), np.array(move) * 0.6 + (0, 16, -6))
        s.block(np.array(side) * flip, worn=5)
        # RIBS: three broad bands on a block that goes down into the lava.
        s.lie((way * 160, -360, 40), (7, 5 * way - 3, -6 * way), (way * 6, -14, -20 + 10 * way))
        s.block(np.array(ribs) * flip, worn=5)
        for k in range(3):
            y, z = -366 - 50 * k, 146 - 36 * k
            s.block(np.array([(30, y - 22, z + 2), (130, y + 2, z + 12), (300 - 34 * k, y + 26, z - 34), (308 - 34 * k, y + 4, z - 48), (134, y - 30, z), (34, y - 50, z - 14), (40, y - 30, z - 60), (310 - 34 * k, y + 20, z - 90)]) * flip, worn=4)
    s.lie((0, -20, 60), (0, -8, 3), (0, -6, -4))
    s.beam([(0, -84, 66), (0, 66, 74)], [138, 132], 8, worn=6)


def arms(s: Stone) -> None:
    ball = [(-104, 74, 96), (20, 96, 110), (112, 20, 74), (84, -96, 70), (-96, -110, 104), (-10, -10, 152), (56, 40, 126), (-60, -40, 146), (-116, 84, -110), (120, 50, -110), (110, -110, -110), (-110, -120, -110)]
    column = [(-70, 70, 80), (60, 90, 88), (-80, -96, 82), (54, -80, 86), (0, 0, 120), (-90, 80, -90), (80, 96, -90), (-90, -100, -90), (74, -90, -90)]
    # THE RIGHT ARM: shoulder, upper arm like a column, and the elbow under the lava.
    s.lie((0, 0, 0), (4, 6, -14), (526, -158, 72))
    s.block(ball, worn=6)
    s.lie((0, 0, 0), (0, 9, -44), (668, -282, 24))
    s.block(np.array(column) * (1.35, 1.0, 1.0), worn=6)
    # THE LEFT ONE lies deeper; behind the elbow it is gone.
    s.lie((0, 0, 0), (-6, -14, 16), (-548, -176, 26))
    s.block(ball, worn=6)
    s.lie((0, 0, 0), (0, -11, 38), (-706, -312, -8))
    s.block(np.array(column) * (1.45, 1.0, 1.0), worn=6)
    # THE CLAW breaks out of the lava at a slant: forearm, cuff, and a hand as large as the face, half closed.
    s.lie()
    palm = np.array((716.0, 40.0, 206.0))
    # As the camera sees it: right, up, toward it. The hand goes up and leans to the left, its fingers hook down and toward the shore.
    seen = np.array(((1, 0, 0), (0, 0.866, 0.5), (0, -0.5, 0.866)))
    v = np.array((-0.42, 0.78, 0.46)) @ seen
    v /= np.linalg.norm(v)
    n = np.array((-0.62, -0.74, 0.42)) @ seen
    n -= v * (n @ v)
    n /= np.linalg.norm(n)
    u = np.cross(v, n)

    def on(a, b, c):
        return palm + 1.22 * (a * u + b * v + c * n)

    foot, wrist = np.array((812.0, -250.0, -80.0)), on(0, -70, -6)
    s.beam([foot, wrist], [112, 92], 6, worn=6, turn=0.2)
    s.beam([foot + 0.60 * (wrist - foot), foot + 0.80 * (wrist - foot)], [122, 114], 8, worn=3, tint=1)
    s.block([on(a, b, c) for a, b in ((-70, -84), (66, -84), (104, 20), (92, 84), (-88, 92), (-106, 20)) for c in (-42, 26)], worn=5)
    s.block([on(*p) for p in ((-98, -50, 26), (-34, -70, 26), (-20, 10, 26), (-92, 30, 26), (-66, -24, 62), (-46, -36, 58))], worn=4)
    s.block([on(*p) for p in ((96, -40, 26), (40, -66, 26), (24, 0, 26), (90, 30, 26), (66, -14, 52))], worn=4)
    s.fine = 3
    for k, (a, b, long, out) in enumerate(((-80, 80, 1.10, -0.62), (-28, 94, 1.34, -0.20), (28, 92, 1.28, 0.18), (80, 76, 1.30, 0.50))):
        at, way = on(a, b, -8), v + out * u + 0.15 * n
        for size, r, end, bend in ((92, 41, 0.92, 1.05), (72, 36, 0.86, 0.85), (112, 30, 0.06, 0)):
            way = way / np.linalg.norm(way)
            to = at + way * size * long
            # ONE FINGER BROKE OFF past its first joint.
            if k == 2 and r == 36:
                # Solid, and torn off at a slant: a stump whose rim stands at five heights.
                side = np.cross(way, n)
                side /= np.linalg.norm(side)
                over = np.cross(side, way)
                rim = [np.cos(q) * side + np.sin(q) * over for q in np.arange(5) * 2 * np.pi / 5 + 0.3]
                s.block([at - 30 * way + 39 * r for r in rim] + [at + high * way + 33 * r for r, high in zip(rim, (6, 44, 58, 26, 2), strict=True)], worn=2)
                break
            s.beam([at - way * 8, to], [r * 1.10, r * end], 5, worn=3, turn=0.3)
            at, way = to, way * np.cos(bend) + n * np.sin(bend)
    s.beam([on(-92, -30, 10), on(-150, 22, 44), on(-150, 74, 96)], [46, 41, 33], 5, worn=3)
    s.beam([on(-150, 70, 92), on(-84, 116, 150)], [33, 3], 5, worn=3)
    s.fine = 0
    # The finger lies in the lava.
    s.beam([(560, 150, 6), (612, 206, 22)], [31, 28], 5, worn=3)
    s.beam([(612, 206, 22), (640, 280, 4)], [28, 4], 5, worn=3)


def crust(s: Stone) -> None:
    """Plates of cooled lava that lie over the edges where the stone goes under."""
    rng = np.random.default_rng(17)
    s.lie()
    for x, y, wide in ((-60, -520, 92), (96, -546, 96), (230, -478, 88), (-226, -470, 90), (336, -408, 74), (-352, -400, 78), (20, -588, 80), (160, -570, 70), (-150, -560, 78), (-846, -396, 84), (-770, -430, 74),
                       (838, -232, 74), (742, -196, 60), (860, -150, 58), (784, -390, 78), (-190, 330, 64), (-330, 90, 60), (470, 20, 66), (330, 60, 60), (-420, 0, 70)):
        a = np.sort(rng.uniform(0, 2 * np.pi, 7))
        r = wide * rng.uniform(0.65, 1.0, 7)
        lean = rng.uniform(-0.16, 0.16, 2)
        rim = np.c_[r * np.cos(a), r * np.sin(a)]
        z = rim @ lean + rng.uniform(6, 14)
        s.block(np.r_[np.c_[rim + (x, y), z], np.c_[rim * 0.92 + (x, y), z - 20]], worn=2, tint=4)


def lay_chain(s: Stone, line, long, wide, r, sag, drawn) -> None:
    """A heavy chain, link after link, every second one nearly on its edge. It hangs through between what holds it up, by `sag` a link, and lies half in the lava."""
    line = np.array(line, float)
    run = np.r_[0, np.cumsum(np.hypot(*np.diff(line[:, :2], axis=0).T))]
    at = np.arange(0, run[-1], 2 * long - 2.7 * r)
    xy = np.c_[np.interp(at, run, line[:, 0]), np.interp(at, run, line[:, 1])]
    rng = np.random.default_rng(8)
    xy[1:-1] += rng.normal(0, 5, xy[1:-1].shape)
    z = np.array([max(s.height(*np.clip(p + (dx, dy), LOW[:2] + 9, HIGH[:2] - 9)) for dx in (-16, 0, 16) for dy in (-16, 0, 16)) for p in xy]) + 0.9 * r
    z = np.where(z < 1.5 * r, -0.4 * r, z)
    if line.shape[1] > 2:
        z[0] = line[0, 2]
    for _ in range(40):
        z[1:-1] = np.maximum(z[1:-1], 0.5 * (z[:-2] + z[2:]) - sag)
    for k in range(len(xy)):
        a, b = max(k - 1, 0), min(k + 1, len(xy) - 1)
        way = np.array((*(xy[b] - xy[a]), z[b] - z[a]))
        side = np.cross(way, (0, 0, 1.0))
        side /= np.linalg.norm(side)
        up = np.cross(side, way)
        up /= np.linalg.norm(up)
        turn = (0.25 if k % 2 else 1.15) + rng.normal(0, 0.12)
        link = (np.array((*xy[k], z[k] + wide * 0.35 * (k % 2 == 0))), way, np.cos(turn) * side + np.sin(turn) * up, long, wide, r)
        s.links.append(link)
        if drawn:
            s.ring(*link)


def breaks(s: Stone) -> None:
    """What the fall broke off: pieces out of edges, and one crack through the chest's right half."""
    rng = np.random.default_rng(5)
    s.lie()
    for at, size, many in (((-600, -90, 110), 92, 4), ((250, -330, 170), 70, 4), ((-60, -90, 160), 56, 3), ((-390, -290, 60), 80, 3), ((590, -90, 170), 60, 3), ((-150, 330, 120), 60, 3), ((400, -120, 170), 56, 2)):
        for _ in range(many):
            middle = np.array(at) + rng.normal(0, size * 0.32, 3)
            s.block(middle + rng.normal(0, 1, (9, 3)) * size * 0.55, away=True, worn=2)
    line = np.array([(96, -60), (130, -122), (104, -186), (182, -238), (168, -300), (214, -372)], float)
    for a, b in itertools.pairwise(line):
        side = np.array((b - a)[::-1] * (1, -1)) / np.linalg.norm(b - a) * rng.uniform(5, 10)
        s.block([(*(a - side), 290), (*(a + side), 290), (*(b - side), 290), (*(b + side), 290), (*a, 90), (*b, 90)], away=True, worn=1.0)


def hew(s: Stone) -> None:
    """Large faces broken out of the blocks, and the strokes of the mason's tool: single ones, a hand wide, on some of them. Thin parts (tint 3) lose little."""
    band = np.nonzero((np.abs(s.d) < 4 * s.step) & (s.tint != 1) & (s.tint != 4))
    n = np.stack([g[band] for g in np.gradient(s.d, s.step)], -1)
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)
    p = np.stack([axis[i] for axis, i in zip(s.axes, band, strict=True)], -1).astype(float)
    k = np.round(n * 1.6)
    turn = 0.5 + (k[:, 0] * 0.6 + k[:, 1] * 0.9) % 1.5
    along = p[:, 0] * np.cos(turn) + p[:, 1] * np.sin(turn) + 0.5 * p[:, 2]
    across = -p[:, 0] * np.sin(turn) + p[:, 1] * np.cos(turn)
    # EACH STROKE its own depth and its own end, so that no row is regular.
    row = (along + 14 * noise(p, 120, 3)) / 27.0
    each = np.floor(row)
    luck = np.sin(each * 91.7 + np.floor(across / 95.0 + 0.37 * each) * 47.3) * 0.5 + 0.5
    stroke = (1 - np.abs((row - each) * 2 - 1)) * np.clip(luck * 1.8 - 0.7, 0, 1)
    large, _ = shards(p, 124, 11)
    small, _ = shards(p, 46, 12)
    large, small = (v - np.median(v) for v in (large, small))
    lost = 3.6 * stroke + 9.0 * large + 2.6 * small + 1.5
    s.d[band] += (lost * np.where(s.tint[band] == 3, 0.22, 1.0)).astype(np.float32)
    # THE GRID'S OWN STEPS are taken out: they looked like cuts of a machine.
    for axis in range(3):
        d = np.moveaxis(s.d, axis, 0)
        d[1:-1] = 0.12 * d[:-2] + 0.76 * d[1:-1] + 0.12 * d[2:]


def statue(step: float, chain: bool = True) -> Stone:
    """`chain` false leaves its links out of the field; where they lie is in `links` either way."""
    s = Stone(step)
    s.links = []
    trunk(s)
    # THE HEAD is rolled to one side and its back lies on broken stone, so that the face is turned to the camera.
    s.lie((0, 20, 40), (12, -8, 16), (-6, -44, 30), 1.5)
    s.face = s.put(np.array([(x, y, 170.0) for x in (-120, 120) for y in (-90, 290)]))
    head(s)
    horn(s, [(84, 270, 120), (150, 326, 142), (214, 312, 166), (262, 270, 180), (276, 212, 200), (252, 160, 232)], [44, 42, 36, 30, 20, 4], 1)
    horn(s, [(-84, 270, 120), (-146, 322, 150), (-196, 340, 168)], [44, 42, 38], 2)
    arms(s)
    # The end of the broken horn.
    horn(s, [(-470, 330, 4), (-560, 262, 30), (-592, 160, 34), (-556, 70, 10)], [54, 44, 28, 4], 3)
    breaks(s)
    hew(s)
    crust(s)
    lay_chain(s, [(742, -128, 128), (590, -226, 0), (360, -250, 0), (90, -268, 0), (-170, -312, 0), (-330, -400, 0), (-440, -500, 0), (-520, -610, 0)], 64, 36, 14.5, 9.0, chain)
    return s


def draw(s: Stone, file: str, wide: int = 1500) -> None:
    """One sheet: the statue from the game's camera, its black outline, and the face at 60 dots."""
    from PIL import Image

    d, step = s.d, s.step
    size = np.array(d.shape)
    down = np.array((0.0, np.cos(np.pi / 3), -np.sin(np.pi / 3)))
    over = np.array((0.0, np.sin(np.pi / 3), np.cos(np.pi / 3)))
    # A MAN OF 180 CM on the shore, which is 150 cm over the lava; the camera looks at him from 8 m, as in the game.
    man = np.array((-400.0, -560.0, 150.0 / SCALE))
    eye = man + (0, 0, 90 / SCALE) - down * 800 / SCALE
    limbs = [((-10, 0, 0), (-9, 0, 86), 9), ((12, 6, 0), (9, 0, 86), 9), ((0, 0, 88), (0, 0, 142), 17), ((-24, 0, 142), (24, 0, 142), 9), ((-26, 0, 140), (-32, 10, 86), 6), ((26, 0, 140), (34, 14, 96), 6), ((0, 2, 166), (0, 2, 170), 11)]

    def shore(p):
        rim = -480 + 26 * np.sin(p[..., 0] / 83) + 18 * np.sin(p[..., 0] / 31 + 1) + 40 * np.sin(p[..., 0] / 260)
        return np.maximum(p[..., 1] - rim + 0.12 * (man[2] - p[..., 2]), p[..., 2] - man[2])

    def figure(p):
        best = 1e9
        for a, b, r in limbs:
            a, b = (man + np.array(v) / SCALE for v in (a, b))
            t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
            best = np.minimum(best, np.linalg.norm(p - a - t[..., None] * (b - a), axis=-1) - r / SCALE)
        return best

    def stone(p, beyond=6.0):
        q = ((p - LOW) / step).astype(np.float32)
        i = np.floor(q).astype(np.int32)
        inside = ((i >= 0) & (i < size - 1)).all(-1)
        out = np.maximum(np.maximum(LOW - p, p - HIGH), 0).max(-1).astype(np.float32) + beyond
        i, f = i[inside], (q - i)[inside]
        total = 0
        for c in itertools.product((0, 1), repeat=3):
            total = total + np.prod(np.where(np.array(c), f, 1 - f), -1) * d[i[:, 0] + c[0], i[:, 1] + c[1], i[:, 2] + c[2]]
        out[inside] = total
        return out

    def all_of(p, beyond=6.0):
        return np.minimum(np.minimum(stone(p, beyond), p[..., 2]), np.minimum(shore(p) * 0.8, figure(p)))

    def march(p, way, far):
        t = np.zeros(len(p), np.float32)
        live = np.arange(len(p))
        hit = np.zeros(len(p), bool)
        for _ in range(420):
            v = all_of(p[live] + (way[live] if way.ndim > 1 else way) * t[live, None])
            hit[live] = v < 0.4
            t[live] += np.where(v < 0.4, 0, np.maximum(0.75 * v, 0.6))
            live = live[(v >= 0.4) & (t[live] < far)]
            if not len(live):
                break
        return t, hit

    high = int(wide * 1080 / 2560)
    a, b = np.meshgrid(np.linspace(-1, 1, wide), np.linspace(1, -1, high) * 1080 / 2560)
    way = down + a[..., None] * np.array((1.0, 0, 0)) + b[..., None] * over
    way = (way / np.linalg.norm(way, axis=-1, keepdims=True)).reshape(-1, 3)
    start = eye + 420 * way
    t, _ = march(start, way, 4200)
    p = start + t[:, None] * way
    parts = np.stack([stone(p), p[:, 2], shore(p) * 0.8, figure(p)])
    what = parts.argmin(0)
    e = 0.8 * step
    n = np.stack([all_of(p + e * v) - all_of(p - e * v) for v in np.eye(3)], -1)
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)
    # THE GAME'S SUN throws shadows toward the camera and to the right.
    sun = np.array((-0.42, 0.55, 0.72))
    sun /= np.linalg.norm(sun)
    _, dark = march(p + 3 * n + 3 * sun, sun, 700)
    lit = np.clip(n @ sun, 0, 1) * ~dark
    # HOW OPEN each point lies: along its normal, and slanting to four sides, so that pits and the mouth are dark.
    aside = np.cross(n, (0.3, 0.9, 0.2))
    aside /= np.maximum(np.linalg.norm(aside, axis=1, keepdims=True), 1e-6)
    ahead = np.cross(n, aside)
    near = np.mean([np.clip(all_of(p + 5 * n + k * v, 90.0) / (k * w), 0, 1) for v, w in ((n, 1.0), *((0.6 * n + 0.8 * u, 0.7) for u in (aside, -aside, ahead, -ahead))) for k in (15, 40, 95)], 0) ** 2.0
    i = np.clip(np.round((p - LOW) / step).astype(int), 0, size - 1)
    tint = s.tint[i[:, 0], i[:, 1], i[:, 2]]
    base = np.choose(what, (np.where(tint == 1, 0.16, np.where(tint == 4, 0.10, np.where(tint == 5, 0.035, 0.42))), 0.075, 0.30, 0.22))
    light = base * (1.35 * lit + near * (0.26 + 0.16 * n[:, 2]) + 0.10 * np.clip(-n[:, 1], 0, 1) * near)
    grey = (255 * np.clip(light, 0, 1) ** (1 / 2.2)).astype(np.uint8).reshape(high, wide)
    outline = np.where((what == 0) & (tint != 4), 0, 255).astype(np.uint8).reshape(high, wide)
    # The face as it is on a small picture: 60 dots across, then made larger so that the dots are seen.
    q = np.stack([s.face @ v for v in ((1, 0, 0), over, down)], 1) - np.array([eye @ v for v in ((1, 0, 0), over, down)])
    x, y = (q[:, 0] / q[:, 2] + 1) / 2 * wide, (high - q[:, 1] / q[:, 2] * wide / 2 - high / 2)
    r = 0.62 * max(np.ptp(x), np.ptp(y))
    box = (int(x.mean() - r), int(y.mean() - r), int(x.mean() + r), int(y.mean() + r))
    small = Image.fromarray(grey).crop(box).resize((60, 60), Image.LANCZOS)
    third = wide // 2
    lower = int(third * 1080 / 2560)
    sheet = Image.new("L", (wide, high + lower + 10), 40)
    sheet.paste(Image.fromarray(grey), (0, 0))
    sheet.paste(Image.fromarray(outline).resize((third, lower), Image.LANCZOS), (0, high + 10))
    sheet.paste(small, (third + 20, high + 10 + (lower - 60) // 2))
    sheet.paste(small.resize((lower, lower), Image.NEAREST), (third + 100, high + 10))
    sheet.save(file)
    Image.fromarray(grey).crop(box).resize((900, 900), Image.LANCZOS).save(file.replace(".png", "_face.png"))


if __name__ == "__main__":
    if sys.platform == "win32":
        import ctypes

        ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(), 0x4000)  # below everything the owner runs
    draw(statue(float(sys.argv[2]) if len(sys.argv) > 2 else 6.0), sys.argv[1], int(sys.argv[3]) if len(sys.argv) > 3 else 1500)
