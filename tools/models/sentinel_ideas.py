"""The Corrupted Sentinel: three rough bodies in plain grey, to decide on weight and outline only.

    python blender_slot.py --background --factory-startup -t 4 --python sentinel_ideas.py -- <folder> [side] [game] [bison|low|haunch ...]

A beast on all fours whose tail is the gun: an iron barrel was driven into it and the flesh has closed over it. Tail bent low over the back: the bolt.
Tail stretched up: the mortar. The three differ in where the weight lies: `bison` in the shoulders, `low` spread flat over the floor, `haunch` behind.

NOT MODELS FOR THE GAME. The front is towards minus y, the creature's left is plus x, the lengths are centimetres.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import skill_models as shared  # noqa: E402
from field import Ball, Cone, Field, Tube, noise, ridges, spline  # noqa: E402

bpy = kit.bpy
#: What the row of tail points is, from the hips to where the barrel begins and then to its mouth: the bolt and the mortar.
POSTURES = ("bolt", "mortar")


def v(*p):
    return np.array(p, float)


def unit(p):
    return np.asarray(p, float) / max(np.linalg.norm(p), 1e-9)


class Beast:
    def __init__(self, seed):
        self.flesh, self.iron = (Field((-105, -190, -4), (105, 230, 345), 1.7) for _ in range(2))
        self.rng = np.random.default_rng(seed)

    def cord(self, a, b, c, thick, soft=3.0):
        """A muscle or sinew that swells between its ends."""
        self.flesh.add(Tube(spline(np.array((a, b, c), float), 7), thick * np.array((0.55, 0.85, 1.0, 1.0, 0.9, 0.7, 0.5))), soft)


def leg(one, joints, thick, toes, foot, spread=0.33, claws=4):
    """A bent, heavy leg: `joints` from the body to the ankle. The toes are splayed and each claw digs into the floor."""
    a, b, c, d = (np.asarray(k, float) for k in joints)
    t = np.asarray(thick, float)
    f, rng = one.flesh, one.rng
    f.add(Tube((a, a * 0.5 + b * 0.5, b), (t[0], t[0] * 0.92, t[1])), 9)
    f.add(Tube((b, b * 0.6 + c * 0.4, c), (t[1], t[1] * 0.95, t[2])), 5)
    f.add(Tube((c, d), (t[2], t[2] * 1.08)), 4)
    f.add(Ball(b, t[1] * 1.12), 4)  # the joint stands out
    out = unit(b - (a + c) / 2)
    side = unit(np.cross(c - a, out))
    for s in (1, -1):
        one.cord(a + side * s * t[0] * 0.5, (a + b) / 2 + side * s * t[0] * 0.80 - out * t[0] * 0.3, b + side * s * t[1] * 0.4, t[0] * 0.42)
        one.cord(b + side * s * t[1] * 0.5, (b + c) / 2 + side * s * t[1] * 0.62 - out * t[1] * 0.35, c + side * s * t[2] * 0.4, t[1] * 0.42)
    one.cord(a - out * t[0] * 0.5, (a * 0.4 + b * 0.6) - out * t[0] * 0.85, b * 0.7 + c * 0.3 - out * t[1] * 0.6, t[0] * 0.5)
    ahead = unit(np.asarray(toes, float))
    across = unit(np.cross(ahead, (0, 0, 1)))
    f.add(Ball((d + ahead * foot * 0.2) * (1, 1, 0) + v(0, 0, t[2] * 0.62), (t[2] * 1.45, t[2] * 1.5, t[2] * 0.72)), 6)
    for k in range(claws):
        n = (k - (claws - 1) / 2) / ((claws - 1) / 2)
        way = unit(ahead + across * n * spread * 1.9)
        long = foot * (1.0 - 0.18 * abs(n)) * rng.uniform(0.92, 1.08)
        root = d * (1, 1, 0) + across * n * t[2] * 0.7 + v(0, 0, t[2] * 0.7)
        knuckle = root + way * long * 0.55 + v(0, 0, t[2] * 0.42)
        tip = root * (1, 1, 0) + way * long + v(0, 0, 4.2)
        f.add(Tube((root, knuckle, tip), np.array((0.62, 0.56, 0.42)) * t[2]), 3)
        f.add(Ball(knuckle, t[2] * 0.62), 2)
        # THE CLAW goes down into the floor.
        point = tip + way * long * 0.52 - v(0, 0, 7.0)
        f.add(Tube(spline(np.array((tip - way * 2, tip + way * long * 0.30 + v(0, 0, 3.2), point)), 6), t[2] * np.array((0.42, 0.40, 0.34, 0.26, 0.16, 0.05))), 0.8)


def head(one, at, size=1.0, down=18.0, turn=6.0):
    """Half skull, low between the front claws: one horn whole, one broken, the jaw hanging. About 54 cm long before `size`."""
    f, c, s = one.flesh, np.cos(np.radians(down)), np.sin(np.radians(down))
    a = np.radians(turn)

    def to(x, y, z):
        y, z = y * c - z * s, y * s + z * c
        x, y = x * np.cos(a) - y * np.sin(a), x * np.sin(a) + y * np.cos(a)
        return np.asarray(at, float) + size * v(x, y, z)

    f.add(Ball(to(0, 6, 5), size * v(18, 18, 17)), 5)
    f.add(Tube((to(0, -4, 3), to(0, -18, -2), to(0, -27, -6)), size * v(14, 12, 9.5)), 3)
    f.add(Tube(spline(np.array((to(0, 10, 21), to(0, -4, 17), to(0, -18, 8))), 6), size * v(5, 5.5, 5, 4.2, 3.4, 2.4)), 2)
    for way in (1, -1):
        f.add(Tube(spline(np.array((to(way * 4, -13, 11), to(way * 12, -9, 14), to(way * 18, 3, 10))), 6), size * v(3.4, 5.0, 5.8, 5.4, 4.6, 3.4)), 1.5)  # brow
        f.add(Tube((to(way * 16, 3, -3), to(way * 13, -11, -7), to(way * 7, -22, -8)), size * v(4.6, 4.0, 2.4)), 2)  # cheek
        f.cut(Ball(to(way * 12, -10.5, 4.5), size * v(6.4, 6.4, 5.2)), 1.0)
        f.cut(Ball(to(way * 3.2, -33, -2.0), size * v(2.4, 6.5, 3.6)), 0.8)
        # THE JAW hangs, crooked.
        f.add(Tube(spline(np.array((to(way * 15, 6, -8), to(way * 13, -5, -21 - way), to(way * 7, -18, -27 - 2 * way), to(0, -25, -28))), 8), size * 4.4), 1.6)
        for k in range(5):
            y = -8 - 4.2 * k
            root = to(way * (11.0 - 1.5 * k), y, -10 - 0.6 * k)
            f.add(Cone(root, root - size * v(0, 0.8, one.rng.uniform(5, 9.5)), size * 1.7, 0.3), 0.4)
            low = to(way * (12.0 - 1.4 * k), y + 1.5, -21 - 1.1 * k)
            f.add(Cone(low, low + size * v(0, -0.6, one.rng.uniform(4, 8)), size * 1.6, 0.3), 0.4)
    horn = np.array((to(12, 8, 13), to(30, 17, 20), to(48, 12, 22), to(55, -10, 24), to(46, -33, 33)))
    f.add(Tube(spline(horn, 12), size * np.linspace(9.6, 0.9, 12)), 1.6)
    stump = np.array((to(-12, 8, 13), to(-27, 16, 19), to(-39, 14, 21)))
    f.add(Tube(spline(stump, 6), size * np.linspace(9.2, 6.8, 6)), 1.6)
    f.cut(Ball(to(-45, 9, 25), size * v(9, 9, 9)), 0.5)


def frame(along):
    along = unit(along)
    side = unit(np.cross(along, (0, 0.05, 1)) if abs(along[2]) < 0.98 else np.cross(along, (0, 1, 0)))
    return along, side, np.cross(side, along)


def tail(one, row, barrel, thick, segments=8):
    """Segments like a scorpion's, thick as the hips at its root, a torn plate on each; then the barrel that was driven into it."""
    f, iron, rng = one.flesh, one.iron, one.rng
    line = spline(np.asarray(row, float), 60)
    far = np.concatenate(((0,), np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
    ends = far[-1] * np.linspace(0, 1, segments + 1) ** 0.94
    fat = np.interp(np.linspace(0, 1, segments), np.linspace(0, 1, len(thick)), thick)
    f.add(Tube(line[::4], np.interp(far[::4] / far[-1], np.linspace(0, 1, len(thick)), thick) * 0.76), 4)
    bend = np.gradient(np.gradient(line, axis=0), axis=0)
    for k in range(segments):
        a, b = (np.stack([np.interp(e, far, line[:, n]) for n in range(3)]) for e in ends[k : k + 2])
        middle, r = (a + b) / 2, fat[k]
        along, side, _ = frame(b - a)
        out = -bend[np.searchsorted(far, ends[k : k + 2].mean())]
        out = unit(out - along * (out @ along) + 1e-3 * side)
        # A SEGMENT: a thick ring that narrows to its end, over the next one's root.
        f.add(Tube((a + along * 1, middle, b - along * 3), (r * 0.94, r * 1.03, r * 0.84)), 2.5)
        for turn in (-58, 0, 52):
            c, s = np.cos(np.radians(turn)), np.sin(np.radians(turn))
            way = out * c + np.cross(along, out) * s
            back = middle + way * r * 0.86
            size = r * (0.95 if turn == 0 else 0.62) * rng.uniform(0.85, 1.1)
            edge = back + along * np.linalg.norm(b - a) * 0.55 + way * r * 0.34
            f.add(Tube((back - along * size * 0.5, back + way * r * 0.10, edge), (size * 0.42, size * 0.46, size * 0.16)), 1.2)
            if turn == 0 and k % 2 == 0:
                f.add(Cone(edge - along * 3, edge + way * r * 0.75 + along * r * 0.35, r * 0.24, 0.6), 1.5)
    # THE BARREL: thick black iron, dented, with riveted hoops; its mouth is wider than the tail and torn open.
    start, end = (np.asarray(k, float) for k in barrel)
    along, side, up = frame(end - start)
    long = np.linalg.norm(end - start)
    r = thick[-1]
    root = start - along * 18
    iron.add(Tube((root, start, start + along * long * 0.55, start + along * long * 0.86, end), (r * 0.86, r * 1.0, r * 1.06, r * 1.20, r * 1.52)), 1)
    for share, wide in ((0.10, 1.24), (0.34, 1.20), (0.60, 1.28), (0.80, 1.38)):
        place = start + along * long * share
        for w in np.linspace(-2.6, 2.6, 3):
            iron.add(Cone(place + along * (w - 0.6), place + along * (w + 0.6), r * wide - 4.0, r * wide - 4.0), 0.6)
        for k in range(9):
            a = 2 * np.pi * (k + 0.3) / 9
            iron.add(Ball(place + (np.cos(a) * side + np.sin(a) * up) * r * wide * 0.99, 2.3), 0.5)
    iron.cut(Tube((start + along * long * 0.18, start + along * long * 0.7, end + along * r * 1.6), (r * 0.72, r * 0.80, r * 1.36)), 0.8)
    for turn, deep in ((20, 0.9), (95, 0.45), (150, 0.7), (235, 0.4), (300, 1.15)):
        a = np.radians(turn)
        way = np.cos(a) * side + np.sin(a) * up
        iron.cut(Cone(end + way * r * 1.4 + along * 9, end + way * r * 1.25 - along * r * deep, r * 0.42, 1.0), 0.8)
    for turn in (55, 200):  # DENTS, where something struck it
        a = np.radians(turn)
        iron.cut(Ball(start + along * long * 0.48 + (np.cos(a) * side + np.sin(a) * up) * r * 1.62, r * 0.75), 2.0)
    # FLESH HAS GROWN OVER IT: a collar, and cords like fingers that hold it as far as its middle.
    f.add(Tube((start - along * 14, start - along * 2, start + along * 6), (r * 1.06, r * 1.24, r * 0.98)), 4)
    for turn, far_, thick_ in ((10, 0.62, 5.2), (62, 0.40, 6.4), (118, 0.75, 4.4), (178, 0.50, 6.0), (246, 0.70, 5.4), (305, 0.34, 6.6)):
        a = np.radians(turn)
        ways = [np.cos(a + t) * side + np.sin(a + t) * up for t in (0, 0.16, 0.05, -0.18)]
        points = np.array([start + along * (long * far_ * s - 6 * (s == 0)) + w * r * h for s, w, h in zip((0, 0.35, 0.72, 1.0), ways, (1.05, 1.12, 1.14, 1.14), strict=True)])
        f.add(Tube(spline(points, 8), thick_ * np.array((1.3, 1.2, 1.0, 0.9, 0.85, 0.7, 0.5, 0.25))), 2.5)
    for turn, share in ((35, -0.02), (140, 0.03), (275, -0.05)):  # NAILS through the flesh into the iron
        a = np.radians(turn)
        way = unit(np.cos(a) * side + np.sin(a) * up - 0.25 * along)
        place = start + along * long * share
        iron.add(Cone(place + way * r * 0.8, place + way * r * 1.85, 2.0, 2.4), 0.3)
        iron.add(Cone(place + way * r * 1.80, place + way * r * 1.92, 4.6, 4.2), 0.3)


def trunk(one, parts):
    for place, radii, turn, soft in parts:
        one.flesh.add(Ball(place, radii, turn), soft)


def both(place, s):
    return tuple(np.asarray(p, float) * (s, 1, 1) for p in place)


def back(one, line, high, blade):
    """What makes a body of masses: two shoulder blades with a groove between them for the barrel, the row of the spine, and the ribs."""
    place, radii, turn = blade
    for s in (1, -1):
        one.flesh.add(Ball(np.asarray(place) * (s, 1, 1), radii, (turn[0], turn[1] * s, turn[2] * s)), 5)
    row = spline(np.asarray(line, float), 9)
    for k, p in enumerate(row):
        tall = high * (0.55 + 0.45 * np.sin(np.pi * (k + 0.5) / 9)) * one.rng.uniform(0.7, 1.15)
        lean = one.rng.uniform(-3, 3)
        one.flesh.add(Tube((p - v(0, 0, 5), p + v(lean * 0.4, 3, tall * 0.55), p + v(lean, 9, tall)), (7.5, 5.0, 1.0)), 2.5)


def ribs(one, middle, wide, high, places):
    for s in (1, -1):
        for y in places:
            a = np.radians(np.linspace(38, 128, 7))
            row = np.stack((s * wide * np.sin(a), y - 9 * (a - 0.6), middle + high * np.cos(a)), 1)
            one.flesh.add(Tube(row, np.array((2.5, 4, 4.8, 4.8, 4.4, 3.6, 2.0))), 3)


def bison(posture):
    """The weight is in the shoulders: high and broad, a deep chest, the back falls away to bent haunches."""
    one = Beast(21)
    trunk(one, (((0, -34, 96), (43, 40, 40), (0, 0, 0), 4), ((0, -24, 118), (30, 42, 22), (14, 0, 0), 14), ((0, -44, 66), (33, 32, 30), (0, 0, 0), 14), ((0, 12, 74), (35, 46, 32), (-6, 0, 0), 16),
                ((0, 60, 76), (36, 34, 32), (0, 0, 0), 14), ((0, -74, 74), (24, 28, 25), (-30, 0, 0), 12)))
    for s in (1, -1):
        leg(one, both(((34, -36, 104), (48, -14 - 4 * s, 64), (42, -52, 30), (43, -60 + 6 * s, 10)), s), (27, 20, 15.5), (0.16 * s, -1, 0), 23)
        leg(one, both(((23, 62, 78), (43, 32 + 4 * s, 52), (38, 84, 33), (41, 72 + 5 * s, 9)), s), (27, 17, 11.5), (0.24 * s, -1, 0), 20)
        one.cord((s * 8, -10, 146), (s * 34, -30, 128), (s * 46, -44, 96), 10, 5)
        one.cord((s * 12, 30, 100), (s * 30, 5, 98), (s * 40, -22, 100), 8, 5)
    back(one, ((0, -58, 122), (0, -20, 136), (0, 30, 106), (0, 66, 104)), 24, ((23, -26, 126), (15, 36, 25), (16, -14, 6)))
    ribs(one, 74, 37, 36, (-2, 14, 30))
    head(one, (-3, -110, 52), 1.12, 14, 8)
    if posture == "bolt":
        tail(one, ((0, 72, 84), (3, 106, 80), (9, 136, 108), (8, 134, 152), (3, 98, 181), (0, 54, 180), (0, 20, 170)), ((0, 20, 170), (0, -52, 158)), (34, 31, 28, 24, 21, 19))
    else:
        tail(one, ((0, 72, 84), (-6, 108, 76), (-16, 142, 98), (-12, 148, 142), (8, 122, 178), (16, 98, 212), (6, 88, 250)), ((6, 88, 250), (-4, 62, 318)), (34, 31, 28, 24, 21, 19))
    return one


def low(posture):
    """The weight lies flat: it crouches like a crocodile, the elbows out, the belly just over the floor; the tail is as thick as the body."""
    one = Beast(22)
    trunk(one, (((0, -42, 62), (45, 36, 30), (0, 0, 0), 4), ((2, -34, 80), (32, 38, 18), (6, 4, 0), 12), ((0, 6, 56), (41, 50, 29), (0, 0, 0), 14), ((0, 56, 62), (45, 42, 34), (0, 0, 0), 14),
                ((0, -78, 52), (28, 26, 22), (-14, 0, 0), 12)))
    for s in (1, -1):
        leg(one, both(((33, -40, 66), (52, -18 + 5 * s, 68), (43, -62, 28), (43, -72 + 6 * s, 9)), s), (25, 18.5, 15), (0.22 * s, -1, 0), 24)
        leg(one, both(((33, 54, 62), (52, 24 + 6 * s, 64), (43, 76, 28), (44, 62 + 5 * s, 9)), s), (28, 19, 13), (0.28 * s, -1, 0), 22)
        one.cord((s * 10, 40, 92), (s * 26, 0, 80), (s * 30, -44, 84), 9, 5)
    back(one, ((0, -72, 74), (0, -34, 92), (0, 14, 86), (0, 62, 96)), 20, ((25, -34, 82), (15, 32, 16), (6, -12, 8)))
    ribs(one, 56, 42, 31, (-8, 8, 24))
    head(one, (3, -114, 41), 1.12, 6, -7)
    if posture == "bolt":
        tail(one, ((0, 70, 68), (2, 108, 62), (8, 142, 82), (8, 146, 122), (3, 114, 150), (0, 68, 148), (0, 32, 136)), ((0, 32, 136), (0, -44, 124)), (40, 38, 34, 29, 24, 21))
    else:
        tail(one, ((0, 70, 68), (-6, 110, 58), (-18, 148, 76), (-14, 156, 120), (8, 130, 158), (17, 104, 190), (6, 92, 226)), ((6, 92, 226), (-4, 64, 294)), (40, 38, 34, 29, 24, 21))
    return one


def haunch(posture):
    """The weight is behind: enormous bent haunches carry the tail, the back falls forward to short braced forelegs and the head on the floor."""
    one = Beast(23)
    trunk(one, (((0, 48, 96), (44, 44, 42), (0, 0, 0), 4), ((0, 16, 88), (37, 40, 33), (14, 0, 0), 14), ((0, -30, 66), (38, 38, 31), (16, 0, 0), 14), ((3, -34, 82), (28, 30, 18), (16, 4, 0), 10), ((0, -66, 52), (25, 26, 22), (0, 0, 0), 12)))
    for s in (1, -1):
        leg(one, both(((31, -36, 70), (50, -30 + 5 * s, 56), (43, -78, 26), (43, -86 + 6 * s, 9)), s), (25, 19, 15), (0.18 * s, -1, 0), 24)
        leg(one, both(((26, 48, 98), (48, 6 + 4 * s, 68), (39, 80, 40), (43, 64 + 5 * s, 10)), s), (34, 22, 14.5), (0.22 * s, -1, 0), 23)
        one.cord((s * 10, 62, 136), (s * 30, 18, 120), (s * 32, -30, 90), 10, 6)
    back(one, ((0, -58, 78), (0, -22, 100), (0, 20, 124), (0, 56, 140)), 22, ((23, -34, 88), (15, 32, 18), (24, -12, 8)))
    ribs(one, 80, 39, 34, (-14, 2, 18))
    head(one, (-2, -104, 42), 1.12, 10, 9)
    if posture == "bolt":
        tail(one, ((0, 62, 112), (3, 98, 114), (9, 126, 142), (8, 118, 182), (3, 82, 202), (0, 42, 194), (0, 10, 178)), ((0, 10, 178), (0, -60, 158)), (37, 34, 30, 26, 22, 20))
    else:
        tail(one, ((0, 62, 112), (-6, 100, 112), (-16, 132, 138), (-10, 130, 180), (8, 102, 210), (14, 80, 242), (5, 72, 276)), ((5, 72, 276), (-4, 46, 344)), (37, 34, 30, 26, 22, 20))
    return one


IDEAS = {"bison": bison, "low": low, "haunch": haunch}


def solid(name, field, stuff, rough):
    corners, faces = kit.quads_of(field)
    away = field.slope(corners)
    if rough:
        corners = corners + away * (1.8 * (ridges(corners * (1, 1, 0.6), 9, 71, 3) - 0.6) + 1.0 * noise(corners, 6, 72))[:, None]
    else:
        corners = corners + away * (0.6 * noise(corners, 9, 73))[:, None]
    thing = kit.new_mesh(name, corners, faces)
    thing.data.materials.append(stuff)
    return thing


def main():
    folder, *rest = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    names = [n for n in IDEAS if n in rest] or list(IDEAS)
    views = {"side", "game"} & set(rest) or {"side", "game"}
    made = {(name, posture): IDEAS[name](posture) for name in names for posture in POSTURES}
    for (name, posture), one in made.items():
        shared.stage(True)
        things = [solid("flesh", one.flesh, kit.plain("flesh", (0.17, 0.165, 0.16), 0.8), True), solid("iron", one.iron, kit.plain("iron", (0.035, 0.035, 0.04), 0.5), False)]
        spots = np.concatenate([[c.co[:] for c in t.data.vertices] for t in things])
        body = np.array([c.co[:] for c in things[0].data.vertices])
        print("SM1 sentinel", name, posture, "wide", round(np.ptp(spots[:, 0])), "long", round(np.ptp(spots[:, 1])), "high", round(spots[:, 2].max()), "shoulders", round(body[np.abs(body[:, 1] + 35) < 20][:, 2].max()), flush=True)
        if "side" in views:
            person = kit.person(place=(-20, -215, 0))
            kit.camera((-760, -60, 165), (0, -20, 150), 42)
            kit.picture(folder / f"{name}_{posture}_side.png", (1100, 900))
            kit.camera((-400, -520, 240), (0, 0, 142), 42)
            for part in person:
                part.hide_render = True
            kit.picture(folder / f"{name}_{posture}_front.png", (1100, 900))
            for part in person:
                bpy.data.objects.remove(part)
        if "game" in views:
            for thing in things:
                thing.rotation_euler = (0, 0, np.radians(38))
            kit.person(place=(190, -60, 0))
            kit.game_camera(800, (30, 0, 90))
            kit.picture(folder / f"{name}_{posture}_game.png", (2880, 1620), (0.32, 0.22, 0.68, 0.84))


if __name__ == "__main__":
    main()
