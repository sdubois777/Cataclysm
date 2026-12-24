"""The other three Hellhounds of a pack in numbers: the heavy one, the ram, and the long thin one. The starved one and all that they share stands in `hound_shapes.py`.

All four have the same bones under the same names, the legs of a dog, the same hide, the same fire inside, and crust only on forehead and shoulders.
"""

from __future__ import annotations

import numpy as np
from field import Ball, Tube, noise, spline
from hound_shapes import Bone, Hound, Skull, foreleg, hindleg, round_the_chest, slab, starved, teeth, v
from sentinel_shapes import Loft


def tail(m: Hound, thick, end):
    """A bare tail whose joints stand out under the hide."""
    line = np.array((m.joints["tail_1"], m.joints["tail_2"], m.joints["tail_3"], m.joints["tail_4"], m.tail_end), float)
    m.add(Tube(spline(line, 13), np.interp(np.linspace(0, 1, 13), (0, 0.25, 0.92, 1), (thick, 0.68 * thick, end, 0.5 * end))), 2.4)
    for k, p in enumerate(spline(line, 13)[1:-1]):
        r = np.interp(k, (0, 10), (0.84 * thick, 1.35 * end))
        m.add(Ball(p, (r * 0.95, r * 1.05, 0.62 * r), (np.interp(k, (0, 4, 10), (50, 25, 8)), 0, 0)), 0.6)


def on_the_skin(m: Hound, points, deep=0.0):
    """The points moved straight up or down until they lie on the skin as it is now, `deep` below it."""
    f, out = m.flesh, np.array(points, float)
    for p in out:
        x, y = (int(round((p[k] - f.low[k]) / f.step)) for k in (0, 1))
        p[2] = f.low[2] + f.step * np.flatnonzero(f.d[x, y] < 0)[-1] - deep
    return out


def ribs_under_the_hide(m: Hound, rows, places, end=146, thick=1.0):
    """The ribs stand up under tight hide, with hollows between them."""
    for s in (1, -1):
        for y in places:
            turn = np.linspace(58, end, 10)
            m.add(Tube(round_the_chest(y, turn, s, 0.5, rows), thick * np.array((0.8, 1.6, 2.0, 2.2, 2.2, 2.0, 1.8, 1.5, 1.2, 0.6))), 0.8)
            m.flesh.cut(Tube(round_the_chest(y + 0.5 * (places[1] - places[0]), turn[1:-1], s, 1.6, rows), thick * np.array((0.6, 1.4, 1.8, 1.9, 1.8, 1.5, 1.1, 0.5))), 1.4)


def knobs(m: Hound, line, many, tall):
    """The backbone: one knob for each joint, uneven."""
    for p in spline(np.array(line, float), many):
        m.add(Tube((p - v(0, 1, 3), p + v(m.rng.uniform(-0.8, 0.8), 1.4, tall * m.rng.uniform(0.7, 1.3))), (2.7, 1.3)), 0.8)


def shoulder_crust(m: Hound, places, thick=1.8):
    for place, way, wide, long, lean, seed in places:
        slab(m.flesh, place, way, wide, long, lean, thick, 0.7, seed)
        m.crust.append((place, 0.95 * max(wide, long)))


def torn_round(m: Hound, root, way, wide):
    """The hide is torn round a bone that has come through it: a pit, and shreds that stand up against the bone."""
    m.flesh.cut(Ball(root + 1.2 * way, np.array((1.25, 1.5, 1.2)) * wide), 0.5)
    for k in range(4):
        a = k * np.pi / 2 + m.rng.uniform(-0.5, 0.5)
        foot = root + 1.45 * wide * v(np.cos(a), np.sin(a), 0) - 0.6 * way
        m.add(Tube((foot, foot + m.rng.uniform(1.2, 2.6) * way + 0.3 * v(np.cos(a), np.sin(a), 0)), (0.36 * wide, 0.16 * wide)), 0.6)


def jaws(m: Hound, h: Skull, long, wide, folds=3):
    """The muzzle and the jaws of a dog, `long` from the back of the head to the nose, with the lips drawn up off the teeth in folds and torn shreds."""
    f, rng, z = m.flesh, m.rng, h.size
    t = long / 35
    m.add(Tube((h(0, 12 * t, 2), h(0, 24 * t, -0.5), h(0, long, -2)), np.array((0.66, 0.52, 0.46)) * wide * z), 1.6, "head")
    for s in (1, -1):
        m.add(Tube((h(0.42 * wide * s, 13 * t, -2), h(0.50 * wide * s, 24 * t, -3), h(0.32 * wide * s, long, -3)), np.array((0.40, 0.34, 0.34)) * wide * z), 0.9, "head")
        m.add(Tube((h(wide * s, -3, -2), h.jaw(0.92 * wide * s, 4, -1), h.jaw(0.72 * wide * s, 19 * t, -0.5), h.jaw(0.27 * wide * s, long - 2, 0.5)), np.array((0.31, 0.42, 0.32, 0.31)) * wide * z), 0.9, "jaw")
        along = np.linspace(9 * t, long - 2, 11)
        side = np.interp(along / t, (6, 20, 30, 35), (0.80, 0.74, 0.62, 0.46)) * wide
        lift = rng.uniform(-0.4, 1.4, 11)
        lift[[folds + (s > 0), 8]] += 2.0
        m.add(Tube(np.array([h(a * s, b, c - 1.6) for a, b, c in zip(side, along, lift, strict=True)]), rng.uniform(0.8, 1.4, 11) * wide / 11), 0.45, "head")
        for n in (2, 6, 9):
            a = h(side[n] * s, along[n], -2.2)
            m.add(Tube((a, a + z * (-2.6 * h.ways[2] + rng.uniform(-0.8, 0.8) * h.ways[1] + 0.5 * s * h.ways[0]), a - z * rng.uniform(4.0, 6.0) * h.ways[2]), (0.95, 0.65, 0.35)), 0.4, "head")
        f.cut(h.ball((0.14 * wide * s, long + 2.2, 0.6), (0.13 * wide, 3.6, 2.2)), 0.3)  # the nostrils


def rows_of_teeth(m: Hound, h: Skull, upper, lower):
    for jaw, rows in ((False, upper), (True, lower)):
        for s in (1, -1):
            teeth(m, h, [(x * s, a + m.rng.uniform(-0.6, 0.6), long * m.rng.uniform(0.82, 1.12), r) for x, a, long, r in rows], jaw)


# A, the heavy one ------------------------------------------------------------------------------------------------------------

HEAVY = np.array(((-60, 14, 75, 95, 56), (-46, 22, 77, 106, 49), (-26, 25, 75, 107.5, 42), (0, 20, 71, 99, 45), (22, 12, 69, 86, 56), (42, 9.5, 66, 79.5, 57), (58, 8.0, 63, 72, 55)), float)


def heavy():
    """Weight in front. The back has burst open over the fire, and the ribs have come through the hide: broken bones, no two alike."""
    m = Hound("heavy", 34, (-56, -128, -3), (56, 114, 138),
              {"pelvis": (0, 44, 72), "loin": (0, 30, 74.5), "waist": (0, 13, 78.5), "chest": (0, -7, 84), "neck_1": (0, -44, 88), "neck_2": (0, -60, 83), "head": (0, -76, 77), "jaw": (0, -77, 70),
               "tail_1": (0, 56, 67), "tail_2": (0, 70, 64), "tail_3": (0, 83, 54), "tail_4": (0, 92, 43)},
              {"blade": (15.5, -30, 101), "upperarm": (21.5, -51, 71), "forearm": (27, -28, 52), "hand": (27.5, -34, 21), "claws": (28, -41, 5.2), "thigh": (12.5, 44, 66), "calf": (19, 27, 47), "foot": (17.5, 59, 26), "toes": (19, 53, 4.7)}, (0, 100, 32))
    f, rng = m.flesh, m.rng
    m.add(Loft(tuple(map(tuple, HEAVY))), 1)
    m.add(Tube((v(0, -44, 91), v(0, -60, 85), v(0, -73, 77)), (13, 12, 10)), 7)
    ribs_under_the_hide(m, HEAVY, (-21, -11, -1, 9, 19), thick=1.4)
    for s in (1, -1):
        # THE NECK: three cords on each side with hollows between them.
        m.muscle("back", v(5 * s, -75, 86), v(12 * s, -59, 98), v(17 * s, -36, 106), thick=6.0, soft=0.9)
        m.muscle("back", v(11 * s, -75, 76), v(18 * s, -59, 81), v(23 * s, -44, 82), thick=5.2, soft=0.9)
        m.muscle("back", v(8 * s, -77, 63), v(12 * s, -61, 62), v(14 * s, -44, 57), thick=4.6, soft=0.9)
        m.cord("back", v(4 * s, 32, 82), v(12 * s, 39, 81), v(13 * s, 50, 74), thick=np.array((2.4, 3.2, 3.5, 3.2, 2.4)), soft=1.2)  # the edge of the hip bone
        f.cut(Ball(v(14 * s, 25, 66), (4.5, 8, 9)), 2.5)
        foreleg(m, "l" if s > 0 else "r", 1.22)
        hindleg(m, "l" if s > 0 else "r", 1.0)
    # THE BACK HAS BURST: a trough full of coals; the backbone runs through it, burnt bare.
    line = spline(np.array(((0, -40, 107), (0, -16, 107), (0, 8, 97), (0, 31, 84)), float), 12)
    wide = np.interp(np.arange(12), (0, 3, 7, 11), (6, 13.5, 11.5, 5)) * rng.uniform(0.93, 1.07, 12)
    f.cut(Tube(line + v(0, 0, 3), wide), 1.0)
    for k, p in enumerate(line):
        for x in (-0.6, -0.1, 0.45):
            m.add(Ball(p + v(x * wide[k] + rng.uniform(-1, 1), rng.uniform(-2, 2), -0.70 * wide[k]), rng.uniform(2.4, 4.4, 3)), 0.6)
        m.coal(p - v(0, 0, 0.55 * wide[k]), 0.55 * wide[k] + 7.5, 1.0)
        if 0 < k < 11:  # the backbone in the fire
            knob = p + v(rng.uniform(-0.4, 0.4), 0, -0.36 * wide[k])
            m.add(Tube((knob - v(0, 1.4, 1.5), knob + v(rng.uniform(-0.8, 0.8), 1.8, rng.uniform(2.6, 4.8))), (2.7, 1.3)), 0.6)
            for s in (1, -1):
                m.add(Tube((knob, knob + v(3.6 * s, 1.0, 0.6)), (1.5, 0.8)), 0.4)
    # THE RIBS THROUGH THE HIDE. How much of each is left, left and right by themselves; two are snapped off low.
    left = {1: (0.62, 0.82, 0.55, 0.95, 0.30, 0.70), -1: (0.75, 0.28, 0.90, 0.56, 0.80, 0.52)}
    for s in (1, -1):
        for k, y in enumerate((-35, -23, -11, 1, 13, 24)):
            y = y + rng.uniform(-2.4, 2.4)
            long = (22, 32, 37, 34, 27, 19)[k] * rng.uniform(0.92, 1.08)
            root = v(s * np.interp(y, (-36, -14, 24), (13, 17.5, 9.5)), y, np.interp(y, (-36, -14, 24), (101, 98, 81)))
            back, out, over = rng.uniform(0.05, 0.55), rng.uniform(0.34, 0.66), rng.uniform(-0.02, 0.16)  # each leans its own way
            curve = spline(np.array((root - v(3 * s, 0, 9), root, root + v(s * 0.78 * out * long, 0.3 * back * long, 0.38 * long), root + v(s * out * long, 0.7 * back * long, 0.74 * long), root + v(s * (out - over) * long, back * long, 1.04 * long)), float), 30)
            row = curve[: int(8 + 22 * min(left[s][k], 1.0))][:: 3 if left[s][k] > 0.5 else 2]
            broad = np.linspace(3.9, 2.7 if left[s][k] > 0.5 else 3.5, len(row)) * rng.uniform(0.85, 1.12)
            m.bones.append(Bone(row, broad, 0.52 * broad, v(0, 1, 0.15), 40 + 2 * k + (s > 0), 7.0 if left[s][k] > 0.5 else 4.4, (0.35, 0.80), (0.40, 0.0)))
            way = (row[3] - row[1]) / np.linalg.norm(row[3] - row[1])
            torn_round(m, root, way, broad[0])
    knobs(m, ((0, -72, 88), (0, -58, 98), (0, -46, 105)), 5, 2.6)
    knobs(m, ((0, 36, 82), (0, 47, 77), (0, 56, 72)), 4, 2.6)
    tail(m, 6.4, 1.6)
    # THE HEAD: low, short and broad; the forehead is one broken crust, the eyes lie free under its edge.
    h = m.skull = Skull((0, -76, 77), 27, 1.04, 30)
    z = h.size
    m.add(h.ball((0, 4, 2), (12.2, 13.5, 10.2)), 3, "head")
    jaws(m, h, 35, 11.6)
    for s in (1, -1):
        m.add(Tube((h(2.6 * s, 20, 5.8), h(9.2 * s, 14.8, 9.2), h(13.6 * s, 5, 7.4)), np.array((1.9, 3.0, 2.4)) * z), 0.7, "head")  # the brow
        m.add(Tube((h(12.4 * s, -3, -2), h(13.8 * s, 8, -3.2), h(9 * s, 20, -4.2)), np.array((3.3, 2.8, 1.8)) * z), 0.7, "head")
        m.muscle("jaw", h(12 * s, -5, 5), h(14 * s, 2, -3), h.jaw(11.4 * s, 8, -1), thick=3.4, soft=0.7)
        m.eye(h(8.4 * s, 15.6, 4.8), 0.8 * h.ways[1] + 0.9 * s * h.ways[0] + 0.5 * h.ways[2], 2.5, 1.9)
    m.add(Tube((h(9.5, -3, 9), h(15, -10, 11.5), h(18, -19, 10)), np.array((2.7, 2.8, 0.8)) * z), 0.9, "head")  # ears: one torn, one a stump
    f.cut(Tube((h(12.8, -5, 12.8), h(17, -12, 13.8), h(18.6, -17, 12)), np.array((1.1, 2.1, 1.0)) * z), 0.4)
    m.add(Tube((h(-9.5, -3, 9), h(-14, -8, 11)), np.array((2.8, 1.8)) * z), 0.9, "head")
    f.cut(h.ball((-15, -9.5, 12.5), (2.4, 2.6, 2.2)), 0.4)
    rows_of_teeth(m, h, ((4.0, 33.5, 10.5, 1.9), (5.9, 28, 6, 1.45), (6.9, 23, 7, 1.5), (7.7, 17.5, 5.5, 1.4), (8.3, 12, 4.5, 1.3)), ((3.1, 30.5, 10, 1.9), (5.8, 24.5, 5.5, 1.4), (7.4, 18, 6, 1.4), (8.8, 11, 5, 1.3)))
    slab(f, h(0, 1.5, 11.2), h.ways[2] - 0.1 * h.ways[1], 14.5, 15, -8, 2.0, 0.3, 14)
    slab(f, h(1.4, 14.5, 8.6), h.ways[2] + 0.25 * h.ways[1], 8, 7.5, 12, 1.6, 0.3, 6)
    m.crust += [(h(0, 1, 11), 12.5), (h(1, 14, 9), 7.0)]
    m.coal(h.jaw(0, 12, 3), 9, 0.9)
    m.coal(h.jaw(0, 21, 3), 7, 0.7)
    shoulder_crust(m, ((v(25 * 1, -42, 91), (1, -0.1, 0.55), 9, 12, 12, 4), (v(19, -27, 103), (0.7, 0.2, 1.0), 8, 11, -16, 9), (v(-25, -44, 90), (-1, -0.1, 0.5), 9.5, 11, -14, 12), (v(-18, -30, 104), (-0.7, 0.1, 1.0), 8, 9, 18, 7)))
    m.torn = [(v(26, -8, 68), 15), (v(-24, 4, 73), 18), (v(16, 38, 58), 13), (v(-18, 42, 60), 12), (v(16, -61, 82), 12), (v(-14, -60, 70), 13), (v(29, -36, 60), 10), (v(-29, -30, 62), 11), (v(-19, 58, 34), 8), (v(0, -46, 54), 13), (v(10, 56, 72), 8), (v(-20, 16, 74), 11), (v(21, 10, 80), 11), (v(-9, 34, 82), 8), (v(28, -33, 34), 8), (v(5, -62, 97), 7),
              (h(8, 24, -2), 9), (h(-7, 28, -2), 8), (h(-12.5, 5, -4), 8), (h.jaw(8, 14, -1), 8), (h.jaw(-7, 24, -1), 7), (h(-11, -4, 6), 6)]
    return m


# B, the ram ------------------------------------------------------------------------------------------------------------------

RAM = np.array(((-64, 17, 74, 94, 54), (-48, 23.5, 77, 104, 48), (-26, 25, 75, 104, 42), (0, 20.5, 71, 95, 45), (24, 13.5, 67, 82.5, 53), (44, 10.5, 63, 75, 53), (58, 8.6, 59, 68, 51)), float)


def ram():
    """Neck, shoulders and forehead. Two shoulder muscles stand high beside the backbone, and along it one long tear shows the fire; the horns lie close to the cheeks."""
    m = Hound("ram", 32, (-54, -130, -3), (54, 104, 130),
              {"pelvis": (0, 42, 68), "loin": (0, 28, 71), "waist": (0, 11, 76.5), "chest": (0, -8, 83), "neck_1": (0, -46, 86), "neck_2": (0, -63, 79), "head": (0, -80, 70), "jaw": (0, -81, 62),
               "tail_1": (0, 55, 63), "tail_2": (0, 66, 60), "tail_3": (0, 75, 53), "tail_4": (0, 81, 45)},
              {"blade": (14.5, -31, 104), "upperarm": (22.5, -53, 69), "forearm": (28.5, -30, 50), "hand": (29, -36, 20.5), "claws": (29.5, -43, 5.4), "thigh": (12.5, 42, 62), "calf": (19, 25, 44), "foot": (17.5, 56, 24.5), "toes": (19, 50, 4.7)}, (0, 86, 37))
    f, rng = m.flesh, m.rng
    m.add(Loft(tuple(map(tuple, RAM))), 1)
    m.add(Tube((v(0, -46, 90), v(0, -64, 81), v(0, -77, 71)), (15, 14, 11.5)), 7)
    ribs_under_the_hide(m, RAM, (-20, -9.5, 1, 11.5, 22), thick=1.4)
    for s in (1, -1):
        # THE SHOULDER MUSCLES: from the back of the head over the blade to the last ribs, split lengthwise into strands.
        m.muscle("back", v(6 * s, -76, 82), v(12.5 * s, -46, 107), v(9 * s, -8, 101), thick=9.6, soft=1.4)
        m.muscle("back", v(12 * s, -78, 74), v(21 * s, -60, 88), v(21 * s, -38, 99), thick=7.0, soft=1.0)
        m.muscle("back", v(12 * s, -78, 62), v(19 * s, -62, 66), v(22 * s, -46, 65), thick=6.4, soft=1.0)
        m.muscle("back", v(8 * s, -22, 103), v(8.5 * s, 4, 96), v(5 * s, 32, 81), thick=5.0, soft=1.0)
        for x, thick in ((9.0, 1.2), (15.5, 1.4)):
            f.cut(Tube(on_the_skin(m, spline(np.array((v(0.7 * x * s, -72, 90), v(x * s, -50, 113), v(0.9 * x * s, -20, 109)), float), 9), 0.3), thick * np.array((0.3, 0.7, 0.9, 1, 1, 1, 0.9, 0.7, 0.3))), 1.0)
        m.cord("back", v(4 * s, 31, 79), v(12 * s, 38, 78), v(13 * s, 48, 71), thick=np.array((2.4, 3.2, 3.5, 3.2, 2.4)), soft=1.2)
        f.cut(Ball(v(15 * s, 26, 63), (4.5, 8, 9)), 2.5)
        foreleg(m, "l" if s > 0 else "r", 1.27)
        hindleg(m, "l" if s > 0 else "r", 1.0)
    # BETWEEN THEM the valley with the backbone, and beside it one long tear over the fire.
    line = spline(np.array(((0, -66, 95), (0, -46, 104), (0, -22, 104), (0, 4, 96), (0, 32, 82)), float), 19)
    f.cut(Tube(line + v(0, 0, 4), np.interp(np.arange(19), (0, 4, 10, 18), (1.5, 4.8, 4.5, 2.0))), 1.6)
    for p in line[::2]:
        q = p + v(-1.6, 0, -1.0)
        m.add(Tube((q - v(0, 1, 2), q + v(rng.uniform(-0.8, 0.4), 1.5, rng.uniform(2.4, 4.6))), (2.7, 1.3)), 0.7)
    wander = 2.4 + 1.3 * noise(np.column_stack((np.zeros(19), line[:, 1], np.zeros(19))), 9, 321)
    tear = line + np.column_stack((wander, np.zeros(19), np.full(19, 0.5)))
    wide = np.interp(np.arange(19), (0, 2, 7, 13, 18), (0.6, 2.4, 4.2, 3.4, 0.6)) * rng.uniform(0.75, 1.2, 19)
    f.cut(Tube(tear, wide), 0.4)
    f.cut(Tube(tear[1:-1] - v(0, 0, 3), 0.95 * wide[1:-1]), 0.5)
    for k in range(1, 18):
        m.add(Ball(tear[k] - v(rng.uniform(-1.5, 1.5), 0, 3.0 + 0.95 * wide[k]), rng.uniform(1.6, 2.8, 3)), 0.5)
        m.coal(tear[k] - v(0, 0, 3.5), 2.8 + 1.15 * wide[k], 1.0)
        if k in (5, 10, 14):  # strings that hold the edges together
            m.add(Tube((tear[k] + v(-1.4 * wide[k], 1, 0.4), tear[k] + v(0, 0, -0.8), tear[k] + v(1.4 * wide[k], -1.4, 0.2)), (1.0, 0.6, 1.0)), 0.3)
    tail(m, 5.6, 1.7)
    # THE HEAD is what it hits with: carried low, the forehead turned to the enemy; small eyes under its edge, short jaws.
    h = m.skull = Skull((0, -80, 70), 27, 1.10, 24)
    z = h.size
    m.add(h.ball((0, 5, 0), (13.2, 14.5, 11.5)), 3, "head")
    jaws(m, h, 31, 12.4)
    for s in (1, -1):
        m.add(Tube((h(3 * s, 22, 5.6), h(9 * s, 16.5, 9.0), h(13.4 * s, 8, 7.4)), np.array((1.8, 2.8, 2.8)) * z), 0.8, "head")
        m.muscle("jaw", h(12.6 * s, -5, 4), h(14.6 * s, 3, -5), h.jaw(11.6 * s, 9, -1), thick=4.2, soft=0.8)
        m.eye(h(8.8 * s, 18.4, 4.2), 0.9 * h.ways[1] + 0.8 * s * h.ways[0] + 0.6 * h.ways[2], 2.4, 1.9)
        # THE HORNS grow in rings, lie close to the cheeks and turn forward; the left one is broken off a hand shorter.
        curve = spline(np.array((h(5 * s, 1, 9), h(12 * s, -1.5, 13.5), h(20 * s, 0, 12), h(25.5 * s, 8, 5.5), h(26 * s, 19, 0), h(22.5 * s, 29, -0.5), h(19 * s, 35.5, 3.5)), float), 34)
        ends = 34 if s < 0 else 23
        rows = np.arange(ends)
        thick = z * np.interp(rows, (0, 6, 14, 24, 33), (5.6, 5.5, 4.7, 3.1, 1.0)) * (1 + 0.085 * np.where(rows % 3 == 0, 1.0, np.where(rows % 3 == 1, 0.1, -0.8)) * np.interp(rows, (0, 3, 28, 33), (0.3, 1, 0.8, 0.2)))
        m.bones.append(Bone(curve[:ends], thick, 0.90 * thick, h.ways[2] + 0.2 * h.ways[1], 61 + s, 1.8 if s < 0 else 4.2, (0.05, 0.95 if s < 0 else 0.6), (0, 0), "head", ends))
        f.cut(h.ball((8.0 * s, -0.5, 13.5), (7.4, 6.6, 2.0)), 0.6)  # a rim of torn hide round its foot
        m.add(h.ball((8.4 * s, 0, 10.5), (7.6, 7.2, 3.6)), 0.8, "head")
        # Small torn ears behind the horns.
        m.add(Tube((h(11 * s, -5, 5), h(17 * s, -11, 6), h(20 * s, -17 - 2 * s, 4.5)), np.array((2.2, 2.5, 0.7)) * z), 0.8, "head")
    rows_of_teeth(m, h, ((4.4, 29.5, 7.5, 2.0), (6.6, 24, 5.5, 1.6), (7.9, 18, 5.5, 1.5), (8.8, 12.5, 4.5, 1.4)), ((3.4, 27, 9, 2.1), (6.4, 21, 5.5, 1.5), (8.2, 15, 5, 1.5)))
    # THE FOREHEAD: slabs grown over each other with deep gaps, crust like that on the shoulders.
    for x, y, up, wide_, long, lean, seed in ((-2.0, 4, 12.2, 9.5, 8.5, -8, 11), (5, 11, 10.8, 7, 7, 9, 5), (-5, 13.5, 10.2, 6.5, 6.5, -13, 16)):
        slab(f, h(x, y, up), 0.9 * h.ways[2] + 0.35 * h.ways[1] + 0.04 * x * h.ways[0], wide_ * z, long * 1.2 * z, lean, 2.2, 0.35, seed)
    m.crust += [(h(0, 5, 12), 10.5), (h(0, 13, 10), 8.0)]
    m.coal(h.jaw(0, 12, 3), 9, 0.9)
    shoulder_crust(m, ((v(26, -45, 90), (1, -0.1, 0.5), 9, 12, 12, 4), (v(20.5, -26, 100), (0.8, 0.2, 0.9), 7.5, 10, -16, 9), (v(-26, -46, 89), (-1, -0.1, 0.5), 9.5, 11, -14, 12), (v(-20, -30, 101), (-0.8, 0.1, 0.9), 7.5, 9, 18, 7)))
    m.torn = [(v(26, -6, 68), 14), (v(-24, 6, 72), 16), (v(16, 38, 54), 13), (v(-18, 40, 56), 12), (v(18, -64, 82), 12), (v(-16, -64, 70), 13), (v(31, -38, 58), 10), (v(-30, -32, 60), 11), (v(-19, 55, 32), 8), (v(0, -50, 54), 13), (v(9, -38, 112), 9), (v(-10, -56, 107), 9), (v(-9, -12, 104), 8), (v(8, 14, 92), 8), (v(-14, 24, 80), 9), (v(30, -35, 33), 8),
              (h(8, 22, -2), 8), (h(-8, 25, -2), 8), (h(-13, 5, -5), 8), (h.jaw(9, 13, -1), 8), (h.jaw(-7, 22, -1), 7)]
    return m


# C, the long thin one ----------------------------------------------------------------------------------------------------------

LONG = np.array(((-62, 7.6, 53, 63, 42), (-48, 11, 54, 72, 35), (-28, 14, 55, 76.5, 30), (-4, 13.2, 59, 77, 40), (20, 8.8, 63, 75.5, 51), (42, 8.4, 60, 72.5, 49), (58, 7, 55, 64, 46)), float)


def long():
    """Low, long and thin. Four eyes, and a crest of eight uneven broken spines with fire at their feet."""
    m = Hound("long", 33, (-36, -122, -3), (36, 146, 113),
              {"pelvis": (0, 46, 62), "loin": (0, 31, 65.5), "waist": (0, 13, 67.5), "chest": (0, -7, 68), "neck_1": (0, -44, 66), "neck_2": (0, -60, 61), "head": (0, -75, 55), "jaw": (0, -75, 48),
               "tail_1": (0, 58, 58), "tail_2": (0, 76, 53), "tail_3": (0, 95, 42), "tail_4": (0, 112, 35)},
              {"blade": (9.0, -29, 86), "upperarm": (14, -47, 51), "forearm": (20.5, -23, 41), "hand": (19.5, -33, 19), "claws": (20, -41, 4.4), "thigh": (10, 47, 57), "calf": (19.5, 25, 44), "foot": (16.5, 63, 26), "toes": (17.5, 54, 4.4)}, (0, 136, 43))
    f, rng = m.flesh, m.rng
    m.add(Loft(tuple(map(tuple, LONG))), 1)
    m.add(Tube((v(0, -46, 67), v(0, -61, 62), v(0, -73, 55)), (8.8, 7.6, 7.4)), 5)
    ribs_under_the_hide(m, LONG, (-32, -23, -14, -5, 4, 13), thick=1.15)
    for s in (1, -1):
        m.muscle("back", v(5 * s, -73, 61), v(8 * s, -59, 71), v(9.5 * s, -40, 76), thick=4.2)
        m.muscle("back", v(7 * s, -72, 51), v(9 * s, -59, 54), v(11 * s, -46, 53), thick=3.7)
        m.cord("back", v(3 * s, 34, 73), v(9 * s, 39, 73), v(10 * s, 48, 65), thick=np.array((1.8, 2.5, 2.8, 2.5, 2.0)), soft=1.2)
        f.cut(Ball(v(11.5 * s, 27, 63), (4.0, 7.5, 8.5)), 2.5)
        foreleg(m, "l" if s > 0 else "r", 0.92)
        hindleg(m, "l" if s > 0 else "r", 0.92)
    keel = spline(np.array(((0, -60, 50), (0, -52, 39), (0, -34, 30), (0, -12, 33), (0, 6, 42)), float), 11)
    m.add(Tube(keel, 1.6 + 0.45 * np.cos(np.arange(11) * np.pi)), 1.0)
    tail(m, 5.4, 1.5)
    # THE CREST: the hide along the back is burnt open from neck to tail; out of the fire stand eight broken spines.
    line = spline(np.array(((0, -66, 67), (0, -48, 75), (0, -26, 78.5), (0, 0, 78.5), (0, 26, 76.5), (0, 46, 72), (0, 60, 63), (0, 74, 57)), float), 29)
    open_ = np.interp(np.arange(29), (0, 3, 12, 22, 28), (1.0, 3.6, 4.6, 3.8, 0.8)) * rng.uniform(0.7, 1.2, 29)
    line = on_the_skin(m, line)
    f.cut(Tube(line, open_), 0.5)
    f.cut(Tube(line[1:-1] - v(0, 0, 3.0), 0.8 * open_[1:-1]), 0.5)
    for k in range(1, 28):
        m.coal(line[k] - v(0, 0, 2.6), 2.8 + 1.1 * open_[k], 1.0)
        if k % 2:
            m.add(Ball(line[k] - v(rng.uniform(-1, 1), 0, 1.5 * open_[k] + 1.8), rng.uniform(1.3, 2.3, 3)), 0.5)
    for n, (k, tall, lean) in enumerate(((2, 11, -2), (5, 21, 1.5), (8.4, 14, 3), (12, 26, -1.5), (15.3, 10, -3), (18, 22, 2.5), (22, 13, 1), (25.4, 9, -1.5))):
        p = np.array([np.interp(k, np.arange(29), line[:, c]) for c in range(3)])
        way = v(lean, 0.60 * tall, 0.86 * tall)
        row = np.array((p - v(0, 1, 5), p + 0.30 * way, p + 0.66 * way * (1, 0.8, 1) + v(0.7 * (-1) ** n, 0, 0), p + way))
        broad = np.array((3.4, 3.0, 2.6, 2.2)) * rng.uniform(0.85, 1.15)
        m.bones.append(Bone(row, broad, np.array((1.6, 1.15, 0.95, 0.8)), v(0, 1, -0.6), 80 + n, 0.30 * tall, (0.15, 0.7), (0.42, 0.0)))
    # THE HEAD of a dog: shorter than the starved one's, four eyes, two torn ears laid back.
    h = m.skull = Skull((0, -75, 55), 14, 1.06, 27)
    z = h.size
    m.add(h.ball((0, 5, 2.6), (10.0, 12.5, 8.4)), 3, "head")
    jaws(m, h, 29, 9.6)
    for s in (1, -1):
        m.add(Tube((h(2.4 * s, 18, 5.6), h(7.4 * s, 14.5, 8.2), h(10.6 * s, 5, 8.0)), np.array((1.5, 2.3, 1.8)) * z), 0.7, "head")
        m.muscle("jaw", h(10 * s, -4, 4), h(11.4 * s, 2, -3), h.jaw(9.2 * s, 7, -1), thick=2.8, soft=0.7)
        m.eye(h(6.7 * s, 14.2, 4.8), 0.8 * h.ways[1] + 0.9 * s * h.ways[0] + 0.4 * h.ways[2], 2.2, 1.7)
        m.eye(h(8.9 * s, 6.0, 5.6), 0.3 * h.ways[1] + s * h.ways[0] + 0.5 * h.ways[2], 1.6, 1.6)
        # EARS: one long with a slit, the other bitten off half way.
        far = 1.0 if s < 0 else 0.62
        m.add(Tube((h(6.5 * s, 0, 8), h((6.5 + 4.5 * far) * s, -9 * far, 8 + 5 * far), h((6.5 + 6.5 * far) * s, -22 * far, 8 + 5.5 * far)), np.array((2.6, 3.1, 0.7 if s < 0 else 1.9)) * z), 0.9, "head")
        f.cut(Tube((h((6.5 + 3.5 * far) * s, -3 * far, 8 + 5.0 * far), h((6.5 + 6.4 * far) * s, -10 * far, 8 + 7.5 * far), h((6.5 + 7.8 * far) * s, -19 * far, 8 + 7.6 * far)), np.array((1.1, 2.3, 1.1)) * z), 0.4)
    f.cut(Tube((h(-14.5, -13, 11), h(-11.5, -14.5, 14.5)), 0.9), 0.3)
    f.cut(h.ball((11.2, -15.0, 13), (2.6, 2.0, 2.6)), 0.4)
    rows_of_teeth(m, h, ((3.3, 27.5, 10, 1.7), (4.9, 23, 5.5, 1.25), (5.7, 19, 6.5, 1.35), (6.3, 14.5, 5, 1.25), (6.9, 10, 4, 1.15)), ((2.6, 25, 9.5, 1.7), (4.8, 20, 5, 1.2), (6.1, 15, 5.5, 1.25), (7.2, 10, 4.5, 1.15)))
    slab(f, h(0, 3, 10.4), h.ways[2] - 0.1 * h.ways[1], 11, 12, 8, 1.6, 0.3, 4)
    m.crust.append((h(0, 2, 10.4), 9.5))
    m.coal(h.jaw(0, 10, 3), 8, 1.0)
    m.coal(h.jaw(0, 18, 3), 6, 0.8)
    shoulder_crust(m, ((v(14.5, -42, 65), (1, -0.1, 0.5), 6.5, 9, 14, 4), (v(9.5, -30, 79), (0.8, 0.1, 1.0), 5.5, 8, -16, 9), (v(-14.5, -43, 64), (-1, -0.1, 0.5), 7, 8, -14, 12), (v(-9.5, -33, 79), (-0.8, 0.1, 1.0), 5.5, 7.5, 16, 7)), 1.3)
    m.torn = [(v(15, -14, 55), 14), (v(-15, -4, 57), 15), (v(10, 24, 67), 10), (v(-12, 38, 53), 11), (v(14, 44, 47), 10), (v(9, -60, 65), 9), (v(-9, -58, 55), 9), (v(17, -32, 41), 8), (v(-16, -34, 47), 9), (v(15, 60, 23), 8), (v(-14, 32, 41), 8), (v(0, -52, 39), 9), (v(8, 54, 65), 8), (v(3, 84, 49), 8), (v(-17, -30, 15), 7),
              (h(6, 20, -1), 8), (h(-6, 23, -1), 8), (h(-10, 4, -3), 7), (h.jaw(6, 14, -1), 8), (h.jaw(-6, 21, -1), 7), (h(3, 16, 5), 5)]
    return m


HOUNDS = {"starved": starved, "heavy": heavy, "ram": ram, "long": long}
