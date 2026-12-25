"""The fallen statue on the last floor of Demonic's lava islands: it lies on its back in the lava, seen from above. Horned face, chest and one raised hand stand
out, chains lie across it. HEWN STONE, NOT CLAY: it is built from blocks with flat faces, as a mason cuts them, and nothing of it is round.

The model is one field of distances. `x` is to the right on the screen, `y` up the screen (the camera's way, +X in the game), `z` up; the lava is at 0. Lengths are
centimetres. Pure numpy, so `python tools/models/lava_statue.py <picture.png>` draws it in plain grey without Blender and without the graphics card.
"""

from __future__ import annotations

import itertools
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from field import noise, shards  # noqa: E402

LOW, HIGH = np.array([-600.0, -640.0, -24.0]), np.array([680.0, 520.0, 470.0])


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

    def put(self, p):
        """Where a point of the part that is being built goes: `about`, `grow` and `move` make the head larger and shift what broke off."""
        about, grow, move = getattr(self, "now", (0, 1, 0))
        return (p - about) * grow + about + move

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
            cut, grid = self.part(p.min(0), p.max(0))
            d = self.of(planes(p), grid, worn)
            if away:
                old = self.d[cut]
                self.tint[cut] = np.where(-d > old, 2, self.tint[cut])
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
    # THE SKULL, then what stands out of it: brow, cheeks, nose, muzzle, jaw.
    s.block([(x, y, z) for x, y, z in ((92, 262, 0), (-92, 262, 0), (70, 330, 0), (-70, 330, 0), (60, 322, 118), (-60, 322, 118), (84, 250, 142), (-84, 250, 142), (44, 268, 176), (-44, 268, 176),
                                      (98, 160, 0), (-98, 160, 0), (90, 160, 118), (-90, 160, 118), (60, 40, 0), (-60, 40, 0), (52, 46, 118), (-52, 46, 118))])
    # Forehead in three planes with a ridge down the middle.
    s.block([(0, 316, 158), (0, 206, 206), (24, 218, 186), (-24, 218, 186), (16, 316, 130), (-16, 316, 130), (26, 196, 140), (-26, 196, 140), (0, 192, 180)])
    s.block([(20, 300, 160), (62, 296, 146), (76, 250, 160), (26, 250, 182), (20, 300, 110), (76, 250, 110)], both=True)
    s.block([(4, 206, 206), (12, 186, 196), (112, 256, 172), (118, 232, 160), (104, 274, 134), (18, 240, 180), (100, 214, 120), (14, 194, 130)], both=True)
    # Eyes: deep, slanted, cut under the brow; a dull stone ball in each.
    s.block([(18, 186, 230), (84, 214, 230), (88, 194, 230), (28, 162, 230), (24, 184, 128), (78, 206, 128), (80, 192, 128), (34, 168, 128)], away=True, both=True)
    s.fine = 3
    s.block([(30, 180, 141), (72, 204, 141), (74, 194, 141), (38, 170, 141), (50, 186, 153), (56, 190, 153), (30, 180, 110), (72, 204, 110), (74, 194, 110), (38, 170, 110)], both=True)
    s.fine = 0
    # Cheekbones, sharp and high.
    s.block([(30, 158, 166), (88, 188, 162), (104, 184, 132), (94, 140, 118), (58, 108, 126), (34, 128, 158), (40, 150, 90), (96, 176, 90), (60, 112, 90)], both=True)
    # Nose: a wedge with cut nostrils.
    s.block([(-9, 206, 178), (9, 206, 178), (-10, 128, 216), (10, 128, 216), (-26, 120, 168), (26, 120, 168), (-16, 200, 140), (16, 200, 140), (-7, 116, 196), (7, 116, 196), (-24, 126, 140), (24, 126, 140)])
    s.block([(8, 122, 190), (20, 124, 172), (12, 108, 178), (10, 134, 168), (16, 120, 160)], away=True, both=True, worn=1.5)
    # Muzzle: the lip drawn up over the teeth.
    s.block([(0, 118, 176), (30, 122, 166), (60, 104, 146), (66, 74, 128), (0, 94, 180), (28, 96, 172), (54, 80, 150), (0, 120, 100), (60, 104, 100), (66, 74, 100), (0, 90, 100)], both=True)
    # Jaw and chin, pushed forward, with hewn beard plates below.
    s.block([(-26, 8, 170), (26, 8, 170), (-42, 30, 158), (42, 30, 158), (-22, -14, 142), (22, -14, 142), (-52, 34, 90), (52, 34, 90), (-24, -16, 80), (24, -16, 80)])
    s.block([(36, 28, 158), (52, 34, 146), (92, 120, 138), (100, 132, 112), (78, 122, 142), (40, 40, 140), (58, 34, 90), (98, 130, 80), (38, 30, 90)], both=True)
    # THE MOUTH, open in a snarl, and its teeth.
    s.block([(-50, 82, 210), (50, 82, 210), (-60, 60, 210), (60, 60, 210), (-36, 40, 210), (36, 40, 210), (0, 90, 210), (-46, 80, 112), (46, 80, 112), (-54, 60, 112), (54, 60, 112), (-32, 42, 112), (32, 42, 112), (0, 86, 112)], away=True)
    s.fine = 3
    for x, big in ((9, 0.9), (26, 0.95), (45, 1.6)):
        s.block([(x - 7 * big, 90, 168 - 0.45 * x), (x + 7 * big, 88, 164 - 0.45 * x), (x, 90, 142 - 0.45 * x), (x + 1, 88 - 30 * big, 158 - 0.5 * x)], both=True, worn=1.2)
    for x, big in ((14, 0.6), (33, 1.75)):
        s.block([(x - 7 * big, 36, 148), (x + 7 * big, 40, 144), (x, 40, 124), (x + 3, 38 + 27 * big, 160 + 8 * big)], both=True, worn=1.2)
    s.fine = 0
    for k, x in enumerate((0, 24, 46)):
        s.block([(x - 11, 14 + 8 * k, 160 - 14 * k), (x + 11, 18 + 8 * k, 156 - 14 * k), (x - 9, -44 + 16 * k, 128 - 10 * k), (x + 7, -44 + 18 * k, 126 - 10 * k), (x, -58 + 18 * k, 112 - 8 * k), (x, 6 + 8 * k, 96)], both=True, worn=2)
    # EARS, long and pointed, laid back.
    s.fine = 3
    s.block([(84, 166, 126), (88, 226, 116), (80, 196, 70), (170, 252, 96), (120, 226, 122), (118, 186, 138), (160, 232, 104)], both=True)
    s.fine = 0


def horn(s: Stone, line, wide, seed) -> None:
    """Six faces, cut in steps that stand over each other as a horn's rings do."""
    rng = np.random.default_rng(seed)
    line, wide = np.array(line, float), np.array(wide, float)
    t = np.linspace(0, 1, len(line))
    at = np.linspace(0, 1, 13)
    points = np.c_[[np.interp(at, t, line[:, k]) for k in range(3)]].T
    size = np.interp(at, t, wide)
    s.beam(points, size * 0.94, 7, worn=3)
    for k in range(len(at) - 1):
        s.beam([points[k], points[k + 1]], [size[k] * 1.10, size[k + 1] * 0.98], 6, worn=2, turn=0.3 + rng.uniform(-0.1, 0.1))


def trunk(s: Stone) -> None:
    # Neck and collar.
    s.beam([(0, 60, 40), (0, -90, 44)], [78, 104], 8, worn=4)
    # Shoulders: from the neck down to both sides.
    s.block([(30, -20, 96), (60, -70, 122), (270, -96, 104), (300, -150, 92), (262, -80, 20), (40, -10, 20), (80, -130, 110), (300, -180, 10), (60, -140, 10)], both=True)
    # The chest: two slabs, each in five planes, that meet in a cut a hand deep.
    s.block([(3, -100, 128), (3, -268, 134), (34, -112, 152), (40, -262, 160), (120, -92, 148), (128, -282, 132), (232, -128, 112), (226, -262, 92), (84, -186, 176), (160, -190, 160), (0, -96, 0), (0, -290, 0),
             (250, -140, 0), (228, -286, 0), (130, -300, 60), (10, -284, 80)], both=True, worn=4)
    s.block([(196, -100, 96), (262, -140, 90), (252, -330, 40), (190, -310, 78), (216, -200, 116), (180, -110, -20), (276, -140, -20), (262, -350, -20), (180, -330, -20)], both=True, worn=4)
    # THE FALL BROKE IT ACROSS below the chest: the belly lies a little lower, turned and shifted.
    s.now = (np.array((0.0, -330.0, 0.0)), np.array(((0.995, 0.0, 0.0), (0.0, 0.995, 0.0), (0.0, 0.0, 1.0))).diagonal(), np.array((20.0, -14.0, -10.0)))
    s.block([(-160, -290, 84), (160, -296, 82), (-120, -400, 62), (124, -410, 58), (-96, -560, -14), (92, -570, -14), (0, -296, 100), (0, -430, 66), (-190, -290, -20), (190, -300, -20), (-100, -600, -24), (100, -600, -24)], worn=4)
    # Its muscles in two broad pairs, low, and a cut down the middle.
    for y, z, wide, long, low in ((-300, 106, 82, 84, 20), (-392, 84, 72, 92, 30)):
        s.block([(3, y, z - 6), (3, y - long, z - low), (30, y + 2, z + 4), (34, y - long + 8, z - low + 8), (wide, y + 6, z - 12), (wide - 8, y - long + 4, z - low - 8), (3, y, z - 60), (wide + 14, y + 6, z - 60), (3, y - long - 8, z - 80), (wide, y - long, z - 80)], both=True, worn=3)
    for k in range(4):
        y, z = -286 - 44 * k, 84 - 19 * k
        s.block([(84 - 5 * k, y - 26, z + 8), (196 - 14 * k, y + 26, z - 14), (204 - 14 * k, y + 4, z - 26), (90 - 5 * k, y - 58, z - 4), (140 - 9 * k, y - 4, z + 8), (84, y - 20, z - 50), (206 - 14 * k, y + 28, z - 60), (90, y - 62, z - 50)], both=True, worn=3)
    s.now = (0, 1, 0)


def arms(s: Stone) -> None:
    # THE LEFT one is pulled down: the shoulder in four planes, the upper arm with its muscle, and the elbow that goes under.
    s.block([(-232, -66, 116), (-322, -76, 112), (-378, -150, 74), (-330, -232, 84), (-248, -214, 122), (-300, -146, 152), (-352, -110, 108), (-226, -60, 0), (-386, -100, 0), (-396, -200, 0), (-250, -240, 0)], worn=4)
    s.beam([(-330, -176, 50), (-404, -336, 26), (-452, -402, 0)], [74, 60, 50], 6, worn=4, turn=0.25)
    s.block([(-300, -190, 108), (-352, -180, 112), (-404, -262, 92), (-396, -330, 72), (-340, -320, 80), (-352, -236, 126), (-300, -190, 30), (-420, -270, 30), (-400, -340, 30), (-330, -330, 30)], worn=3)
    s.beam([(-436, -392, 4), (-324, -516, -20)], [52, 42], 6, worn=4)
    # THE RIGHT one is raised: out of the shoulder, the elbow in the lava, the forearm up, the hand open.
    s.block([(232, -66, 116), (330, -76, 114), (384, -146, 80), (340, -232, 84), (248, -214, 122), (306, -142, 154), (356, -104, 112), (226, -60, 0), (392, -100, 0), (398, -196, 0), (250, -240, 0)], worn=4)
    s.beam([(326, -164, 56), (446, -222, 22)], [72, 62], 6, worn=4, turn=0.25)
    s.block([(330, -120, 112), (392, -140, 104), (452, -190, 70), (430, -250, 62), (352, -220, 96), (392, -178, 122), (330, -120, 20), (460, -190, 20), (430, -258, 20), (350, -230, 20)], worn=3)
    s.block([(404, -250, 0), (486, -254, 0), (508, -160, 0), (412, -146, 0), (416, -238, 72), (480, -236, 76), (494, -166, 92), (420, -158, 88)], worn=4)
    s.beam([(450, -200, 20), (462, -156, 120)], [62, 72], 6, worn=4, turn=0.2)
    s.beam([(462, -158, 116), (468, -118, 224)], [72, 44], 6, worn=4, turn=0.2)
    # THE HAND, half as large again as it should be, turned to the one who looks: a palm of three planes, four fingers and a thumb, each of three
    # blocks with the knuckle standing out, bent as claws.
    palm = np.array((472.0, -84.0, 274.0))
    u, v = np.array((1.0, 0.10, -0.05)), np.array((-0.02, 0.72, 0.70))
    u, v = u / np.linalg.norm(u), v / np.linalg.norm(v)
    n = np.cross(u, v)
    s.block([palm + a * u + b * v + c * n for a, b in ((-46, -48), (46, -48), (72, 22), (62, 60), (-58, 64), (-70, 14)) for c in (-24, 14)], worn=4)
    s.block([palm + np.array((a, b)) @ np.stack((u, v)) + c * n for a, b, c in ((-66, -30, 14), (-20, -42, 14), (-12, 10, 14), (-62, 26, 14), (-44, -10, 34), (-30, -24, 32))], worn=3)
    s.block([palm + np.array((a, b)) @ np.stack((u, v)) + c * n for a, b, c in ((-56, 34, 12), (60, 30, 12), (60, 60, 12), (-56, 62, 12), (-46, 46, 26), (50, 44, 26))], worn=3)
    s.fine = 3
    for a, b, long, bend, out in ((-46, 58, 0.95, 0.50, -0.26), (-15, 66, 1.12, 0.36, -0.07), (17, 65, 1.05, 0.58, 0.10), (49, 56, 0.86, 0.46, 0.30)):
        at, way = palm + a * u + b * v - 4 * n, v + out * u
        for k, (size, r) in enumerate(((50, 23), (38, 20), (40, 17))):
            way = way / np.linalg.norm(way)
            to = at + way * size * long
            s.beam([at - way * 4, to], [r * 1.06, r * (0.86 if k < 2 else 0.16)], 5 if k < 2 else 4, worn=2, turn=0.3)
            at, way = to, way * np.cos(bend) + n * np.sin(bend)
    s.beam([palm - 50 * u - 26 * v, palm - 104 * u + 8 * v + 14 * n, palm - 122 * u + 48 * v + 36 * n], [29, 24, 18], 5, worn=2)
    s.beam([palm - 122 * u + 48 * v + 36 * n, palm - 112 * u + 86 * v + 62 * n], [18, 2.5], 4, worn=2)
    s.fine = 0


def lay_chain(s: Stone, line, long, wide, r, hold=0.0) -> None:
    """A chain that lies on whatever is under it, link after link, every second one on its edge."""
    line = np.array(line, float)
    run = np.r_[0, np.cumsum(np.hypot(*np.diff(line[:, :2], axis=0).T))]
    pitch = 2 * long - 2.6 * r
    at = np.arange(0, run[-1], pitch)
    xy = np.c_[np.interp(at, run, line[:, 0]), np.interp(at, run, line[:, 1])]
    # IT HANGS OVER HOLLOWS: a link is never much lower than the ones beside it.
    z = np.array([max(s.height(*(p + (dx, dy))) for dx in (-14, 0, 14) for dy in (-14, 0, 14)) for p in xy])
    for _ in range(6):
        z[1:-1] = np.maximum(z[1:-1], 0.5 * (z[:-2] + z[2:]) - 2)
    z = z + r + 1.0 + hold
    for k in range(len(xy)):
        here = np.array((*xy[k], z[k]))
        a, b = max(k - 1, 0), min(k + 1, len(xy) - 1)
        way = np.array((*(xy[b] - xy[a]), z[b] - z[a]))
        side = np.cross(way, (0, 0, 1.0))
        side /= np.linalg.norm(side)
        up = np.cross(side, way)
        up /= np.linalg.norm(up)
        turn = 0.35 if k % 2 else 1.25
        s.ring(here + (0, 0, wide * 0.45 * (k % 2 == 0)), way, np.cos(turn) * side + np.sin(turn) * up, long, wide, r)


def breaks(s: Stone) -> None:
    """What the fall broke: a piece out of the left shoulder, a crack across the chest, and chips from the edges."""
    rng = np.random.default_rng(5)
    for at, size, many in (((-352, -92, 128), 62, 5), ((40, 330, 176), 30, 3), ((196, -286, 124), 40, 3), ((-70, 330, 128), 30, 2)):
        for _ in range(many):
            middle = np.array(at) + rng.normal(0, size * 0.32, 3)
            s.block(middle + rng.normal(0, 1, (9, 3)) * size * 0.55, away=True, worn=1.5)
    line = np.array([(-226, -150), (-160, -168), (-118, -214), (-52, -204), (-6, -248), (60, -232), (96, -296)], float)
    for a, b in itertools.pairwise(line):
        side = np.array((b - a)[::-1] * (1, -1)) / np.linalg.norm(b - a) * rng.uniform(3.5, 6)
        s.block([(*(a - side), 260), (*(a + side), 260), (*(b - side), 260), (*(b + side), 260), (*a, 96), (*b, 96)], away=True, worn=1.0)


def hew(s: Stone) -> None:
    """The mason's tool and the years: rows of strokes across the faces, and flat chips broken out of them. Thin parts (tint 3) lose little."""
    band = np.nonzero((np.abs(s.d) < 4 * s.step) & (s.tint != 1))
    n = np.stack([g[band] for g in np.gradient(s.d, s.step)], -1)
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)
    p = np.stack([axis[i] for axis, i in zip(s.axes, band, strict=True)], -1).astype(float)
    # A FACE'S OWN DIRECTION from the way it looks, in coarse steps, so that it is one for the whole face.
    k = np.round(n * 2.2)
    turn = 0.6 + (k[:, 0] * 0.5 + k[:, 1] * 0.7) % 1.2
    along = p[:, 0] * np.cos(turn) + p[:, 1] * np.sin(turn) + 0.5 * p[:, 2]
    wave = noise(p, 90, 3)
    stroke = np.abs(((along + 9 * wave) / 15.0) % 1.0 - 0.5) * 2.0
    large, _ = shards(p, 62, 11)
    small, _ = shards(p, 20, 12)
    large, small = (v - np.median(v) for v in (large, small))
    lost = 1.8 * stroke * np.clip(0.4 + 1.2 * noise(p, 150, 4), 0, 1) + 3.4 * large + 1.3 * small + 1.2
    s.d[band] += (lost * np.where(s.tint[band] == 3, 0.3, 1.0)).astype(np.float32)


def statue(step: float) -> Stone:
    s = Stone(step)
    trunk(s)
    s.now = (np.array((0.0, 30.0, 0.0)), np.array((1.22, 1.16, 1.12)), np.array((0.0, -8.0, 0.0)))
    head(s)
    s.now = (0, 1, 0)
    arms(s)
    # THE RIGHT HORN whole, curled out and up; the left broken off short, its end beside it in the lava.
    horn(s, [(78, 290, 142), (150, 352, 164), (250, 384, 164), (336, 350, 150), (376, 270, 156), (352, 196, 200)], [50, 46, 40, 32, 22, 5], 1)
    horn(s, [(-78, 290, 142), (-150, 352, 164), (-216, 378, 160)], [50, 46, 41], 2)
    horn(s, [(-330, 300, 4), (-396, 240, 26), (-420, 150, 36), (-392, 74, 22)], [40, 34, 22, 4], 3)
    breaks(s)
    hew(s)
    # Chips at the broken horn.
    s.block([(-250, 440, 240), (-190, 440, 240), (-204, 380, 240), (-184, 350, 240), (-206, 316, 240), (-270, 310, 240), (-250, 440, 60), (-196, 440, 60), (-212, 380, 60), (-196, 350, 60), (-214, 316, 60), (-270, 310, 60)], away=True, worn=1.5)
    lay_chain(s, [(-520, -70), (-330, -210), (-120, -150), (90, -250), (270, -230), (400, -330), (520, -440)], 34, 19, 7.5)
    lay_chain(s, [(-330, -560), (-190, -420), (-20, -340), (170, -330), (330, -420), (420, -560)], 34, 19, 7.5)
    # Shackles on the raised wrist and round the neck.
    s.beam([(466, -140, 178), (468, -124, 214)], [66, 60], 8, worn=2, tint=1)
    lay = [(-126, 24, 0), (-112, -6, 78), (-62, -44, 134), (0, -62, 150), (62, -44, 134), (112, -6, 78), (126, 24, 0)]
    s.beam(lay, [15] * 7, 4, worn=2, turn=0.78, tint=1)
    return s


def draw(s: Stone, file: str, wide: int = 1400) -> None:
    """The statue from the game's angle, 60 degrees down, in plain grey under one sun with its shadow; what is iron is darker."""
    from PIL import Image

    d, step = s.d, s.step
    down = np.array((0.0, np.cos(np.pi / 3), -np.sin(np.pi / 3)))
    over = np.array((0.0, np.sin(np.pi / 3), np.cos(np.pi / 3)))
    size = np.array(d.shape)

    def at(p):
        q = (p - LOW) / step
        i = np.floor(q).astype(int)
        inside = ((i >= 0) & (i < size - 1)).all(-1)
        i = np.clip(i, 0, size - 2)
        f = (q - i).astype(np.float32)
        out = 0
        for c in itertools.product((0, 1), repeat=3):
            w = np.prod(np.where(np.array(c), f, 1 - f), -1)
            out = out + w * d[i[..., 0] + c[0], i[..., 1] + c[1], i[..., 2] + c[2]]
        return np.where(inside, out, 60.0)

    def march(p, way, far):
        t = np.zeros(p.shape[:-1], np.float32)
        hit = np.zeros(t.shape, bool)
        for _ in range(110):
            here = p + way * t[..., None]
            v = np.minimum(at(here), here[..., 2])
            hit |= v < 0.35
            t = np.where(hit | (t > far), t, t + np.maximum(0.7 * v, 0.5))
        return t, hit

    across = np.linspace(LOW[0], HIGH[0], wide)
    high = int(wide * (HIGH[1] - LOW[1] + 120) * over[1] / (HIGH[0] - LOW[0]))
    up = np.linspace((HIGH[1] + 90) * over[1], LOW[1] * over[1], high)
    start = np.zeros((high, wide, 3))
    start[..., 0] = across
    start += up[:, None, None] * over - 800 * down
    t, _ = march(start + 330 * down, down, 1100)
    p = start + (330 + t[..., None]) * down
    e = 0.7 * step
    n = np.stack([at(p + e * a) - at(p - e * a) for a in np.eye(3)], -1)
    ground = p[..., 2] < 0.6
    n = np.where(ground[..., None], (0, 0, 1.0), n)
    n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-6)
    # THE GAME'S SUN throws shadows toward the camera and to the right.
    sun = np.array((-0.42, 0.55, 0.72))
    sun /= np.linalg.norm(sun)
    _, dark = march(p + 2.5 * n + 2.0 * sun, sun, 500)
    lit = np.clip(n @ sun, 0, 1) * ~dark
    near = np.mean([np.clip(at(p + k * n) / k, 0, 1) for k in (8, 20, 45)], 0)
    i = np.clip(np.round((p - LOW) / step).astype(int), 0, size - 1)
    tint = s.tint[i[..., 0], i[..., 1], i[..., 2]]
    base = np.where(ground, 0.10, np.where(tint == 1, 0.20, 0.42))
    light = base * (1.35 * lit + near * (0.26 + 0.16 * n[..., 2]) + 0.10 * np.clip(-n[..., 1], 0, 1) * near)
    Image.fromarray((255 * np.clip(light, 0, 1) ** (1 / 2.2)).astype(np.uint8)).save(file)


if __name__ == "__main__":
    draw(statue(float(sys.argv[2]) if len(sys.argv) > 2 else 5.0), sys.argv[1])
