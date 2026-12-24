"""Demonic things a dungeon's modifiers place: the Abyssal Rift, the Infernal Beacon, the wings of the Blood Gates and the Infernal Seal.

Lengths are centimetres, z is up, a thing's zero lies on the floor in its middle and its front looks toward +x. After the page of looks the
owner approved on 2026-12-23. A part that moves has its zero where it turns; its state says where that place is and how it is turned there.
"""

from __future__ import annotations

import numpy as np
from altar_shapes import NOWHERE, WET
from demon_parts import AHEAD, UP, Block, Crack, Dark, Rock
from field import Tube, noise
from war_parts import smooth_way, turn, unit

MOST = 15000


# the Abyssal Rift ------------------------------------------------------------------------------------------------------------

#: A fang's foot from the middle, and how far each fang is turned about it: narrow at first, wide later, crossed when the rift is closed.
#: The game draws a model as large as it was made, so this one has the size of a Boss: 2.07 times the page's 2.6 by 2.2 m.
FOOT = {"left": np.array((-12.0, 150.0, 0.0)), "right": np.array((10.0, -146.0, 0.0))}
NARROW, OPEN, CROSSED = (6.0, -7.0), (-8.0, 8.0), (33.0, -30.0)


def fang(way, thick, seed, most, shone):
    """A bent fang of black stone that broke up through the floor. Its zero is its foot; it leans in over the tear.

    THREE LONG EDGES run up it, so that it is hewn and not round, and pieces have split off along them."""
    way = smooth_way(np.asarray(way, float), 14)
    s = np.linspace(0, 1, 14)
    wide = thick * (1 - s) ** 0.62 * (1 + 0.22 * np.exp(-s * 8)) + 1.5
    reach = np.array((thick * 2.0, thick * 1.5, 0))
    rock = Rock(way.min(0) * (1, 1, 0) - reach - (0, 0, 66), way.max(0) * (1, 1, 1) + reach + (0, 0, 10), 3.9, seed)
    rock.field.add(Tube(way, wide * 0.84), 0.5)
    for edge in (20, 140, 255):
        b = np.radians(edge + 38 * s)
        rock.field.add(Tube(way + (wide * 0.66)[:, None] * np.stack((np.cos(b), np.sin(b), 0 * b), 1), wide * 0.36 + 0.6), 3.0)
    rng = np.random.default_rng(seed)
    # PIECES THAT SPLIT OFF: slanting notches at the edges, none at the same height as another.
    x, y, z = (rock.points[..., i] for i in range(3))
    for k in range(6):
        up = way[-1][2] * (0.16 + 0.115 * k + rng.uniform(-0.03, 0.03))
        middle = np.array([np.interp(up, way[:, 2], way[:, i]) for i in (0, 1)])
        b, here = rng.uniform(0, 2 * np.pi), np.interp(up, way[:, 2], wide)
        out = (x - middle[0]) * np.cos(b) + (y - middle[1]) * np.sin(b)
        cut = np.minimum(out - here * 0.66, (up - z) + 0.55 * out) / 1.15
        rock.field.d = np.maximum(rock.field.d, np.where(z > up - here * rng.uniform(1.4, 2.4), cut, -99)).astype(np.float32)
    # THE FLOOR it came through stands up round its foot in slabs.
    for k in range(5):
        b = 2 * np.pi * (k + rng.uniform(-0.25, 0.25)) / 5
        block = Block((np.cos(b) * thick * 1.12, np.sin(b) * thick * 1.12, 6), (rng.uniform(44, 74), rng.uniform(50, 82), rng.uniform(24, 34)), UP, np.degrees(b), (0.85, 0.9), 5, seed * 10 + k, 0.14)
        block.normals = turn(block.normals, (-np.sin(b), np.cos(b), 0), -rng.uniform(22, 46))
        rock.add(block)
    rock.crack(*(Crack(way[k] + np.array(off), across, 8.5, far, 24, seed + 3 + k, 15, 2.0) for k, off, across, far in ((3, (0, 0, 0), (0.4, 0.5, 1), 100), (6, (0, 0, 10), (0.5, -0.5, 1), 84), (9, (0, 0, 0), (1, 0.3, 0.7), 56))))
    p = Dark(seed * 10)
    p.sunk = False
    return p.stone(rock, most, rough=1.15, chips=17, ash=0.6, shone=shone)


def left_fang():
    """The higher one."""
    return fang(((0, 0, -58), (-6, 26, 60), (-8, 44, 180), (0, 30, 320), (10, -34, 440), (16, -118, 520)), 62, 81, 2350, (((10, -140, 190), 230, 0.75),))


def right_fang():
    """The lower one: its tip broke off long ago."""
    way = np.array(((0, 0, -58), (6, -24, 50), (6, -36, 150), (-4, -20, 270), (-14, 40, 372), (-18, 74, 408)), float)
    return fang(way, 57, 86, 1950, (((-10, 140, 170), 220, 0.75),))


def tear():
    """What stands open between them: a ragged rent in the air. It is made wider along y.

    Its lips are thick crusts of coals that burn in patches; behind them it is dark red, and only in its depth, here and there, white-hot. Black
    splinters hang about its edges, and cracks run from its foot over the floor. The depth wears the worn iron's strip with its corners' alpha at 0:
    that strip is metal everywhere, so it glows as evenly as the corners say."""
    p, rng = Dark(890), np.random.default_rng(89)
    rows = 27
    s = np.linspace(0, 1, rows)
    z = -8 + 448 * s
    rough = lambda k, size: np.array([noise(np.array([[k * 31.0, 0, h]]), size, 90 + k)[0] for h in z])  # noqa: E731
    spine = 16 * np.sin(s * 4.4 + 0.6) + 9 * rough(1, 46) + 5 * rough(2, 17)
    open_ = 34 * np.sin(np.pi * np.clip(0.10 + 0.90 * s, 0, 1)) ** 0.75
    # EACH SIDE TEARS BY ITSELF: long bays, a few deep notches, no beat.
    sides = {sign: open_ * (1 + 0.42 * rough(3 + sign, 60) + 0.30 * rough(6 + sign, 19) + 0.16 * rng.uniform(-1, 1, rows)) for sign in (-1, 1)}
    across = np.array((-1.0, -0.86, -0.62, -0.30, 0.0, 0.30, 0.62, 0.86, 1.0))
    deep = np.array((1.0, 9.0, 6.0, 1.6, 0.8, 1.6, 6.0, 9.0, 1.0))
    core = np.clip(0.34 + 0.95 * rough(11, 30), 0.06, 0.85) * np.sin(np.pi * np.clip(s * 1.02, 0, 1)) ** 0.5
    many = len(across)
    for sign in (1, -1):
        corners, hot = [], []
        for i in range(rows):
            for j, a in enumerate(across):
                side = sides[1 if a > 0 else -1][i]
                crust = 7 * min(side / 20, 1) * (abs(a) > 0.8)
                y = spine[i] + a * side + np.sign(a) * crust * (abs(a) == 1)
                corners.append((sign * deep[j] * min(side / 18, 1.0) + rng.uniform(-0.8, 0.8), y, z[i] + (abs(a) > 0.8) * rng.uniform(-4, 4)))
                hot.append((core[i], 0.14 + 0.20 * core[i], 0.12, 0.85, 0.35)[(0, 1, 2, 3, 4)[abs(j - 4)]])
        corners, hot = np.array(corners), np.array(hot)
        for name, columns in (("coal", (0, 1, 6, 7)), ("lit", (2, 5)), ("worn", (3, 4))):
            low, tall = p.strip(name)
            faces, places = [], []
            for i in range(rows - 1):
                for j in columns:
                    a, b = i * many + j, i * many + j + 1
                    face = (a, b, b + many, a + many) if sign > 0 else (a + many, b + many, b, a)
                    faces.append(face)
                    spot = corners[list(face)]
                    places.append(np.column_stack((spot[:, 2] / 200, low + np.clip((spot[:, 1] - spine[i] + sides[1][i] + 10) % 110 / 110 if name != "coal" else np.where(np.isin(face, (a, a + many)), 0.12, 0.62), 0, 1) * tall / 200)))
            p.add(corners, faces, places, shade=np.full(len(corners), 0.2), burn=np.clip(hot * (2.6 if name == "lit" else 1), 0, 1))
    # SPLINTERS of the black stone hang where the air tore, the inner side of each lit.
    for k in range(13):
        i = int(rng.integers(2, rows - 2))
        side = 1 if k % 2 else -1
        at = np.array((rng.uniform(-20, 20), spine[i] + side * (sides[side][i] + rng.uniform(12, 40)), z[i]))
        first = len(p.faces)
        p.clod(at, rng.uniform(5, 15) * (0.6 if i > rows * 0.8 else 1), "stone", 1.3)
        p.warm(first, ((0, spine[i], z[i]), 90, 0.9))
    # THE FLOOR IS SPLIT below it: low lips with heat between them, longer to the sides.
    for degrees, far in ((82, 128), (-96, 118), (12, 74), (170, 66), (-38, 58)):
        b = np.radians(degrees)
        out, over = np.array((np.cos(b), np.sin(b), 0)), np.array((-np.sin(b), np.cos(b), 0))
        t = np.linspace(0, 1, 7)
        line = out * (6 + far * t)[:, None] + over * (7 * np.sin(t * 9 + degrees) * t ** 0.5)[:, None] + (0, spine[0], 1.0)
        half = 9 * (1 - t) ** 0.7 + 0.4
        corners = np.concatenate([line + over * (half * q)[:, None] + (0, 0, up) for q, up in ((-1, 0), (0, 0.5), (1, 0))])
        faces = [(j * 7 + i, j * 7 + i + 1, (j + 1) * 7 + i + 1, (j + 1) * 7 + i) for j in range(2) for i in range(6)]
        low, tall = p.strip("coal")
        spot = np.column_stack(((np.tile(far * t, 3) + degrees) / 200, low + tall / 200 * (0.35 + np.repeat((-1, 0, 1), 7) * np.tile(half, 3) / 40)))
        p.add(corners, faces, [spot[list(f)] for f in faces], shade=np.full(21, 0.1), burn=np.concatenate((0.15 * (1 - t), 1.0 - 0.7 * t, 0.15 * (1 - t))))
    return p


def scar():
    """The closed cut: two lips of stone pressed together over the floor, cold, with ash on them."""
    rock = Rock((-96, -240, -14), (96, 240, 84), 3.6, 92)
    rng = np.random.default_rng(92)
    for k, y in enumerate(np.linspace(-190, 190, 9)):
        side = (-1) ** k
        high = 1 - 0.45 * abs(y) / 190
        block = Block((side * 21 + rng.uniform(-7, 7), y, 4), (rng.uniform(62, 88), rng.uniform(62, 92), rng.uniform(46, 66) * high), UP, rng.uniform(-30, 30), (0.7, 0.8), 5, 930 + k, 0.15)
        block.normals = turn(block.normals, (0, 1, 0), side * rng.uniform(16, 30))
        rock.add(block)
    rock.crack(Crack((0, 0, 24), (1, 0.05, 0.1), 11, 250, 30, 94, 17, 2.0))
    return Dark(940).stone(rock, 1500, rough=1.5, chips=17, heat=0.0)


def rift(turned, wide):
    def made():
        parts = {
            "fang_left": (left_fang(), FOOT["left"], (turned[0], 0.0, 0.0)),
            "fang_right": (right_fang(), FOOT["right"], (turned[1], 0.0, 0.0)),
        }
        if wide:
            parts["tear"] = (tear(), NOWHERE, NOWHERE, (1.0, wide, 1.0))
        else:
            parts["scar"] = (scar(), NOWHERE, NOWHERE)
        return parts

    return made


ABYSS = {"narrow": (rift(NARROW, 0.55), 0.6), "wide": (rift(OPEN, 1.5), 1.0), "closed": (rift(CROSSED, 0), 0.0)}


# the Infernal Beacon ---------------------------------------------------------------------------------------------------------

#: Three crooked legs: the direction of each foot, how far out it stands and how far its knee is pushed aside.
LEGS = ((14, 60, 9), (131, 53, -12), (247, 64, 7))
BED = np.array((3.0, -2.0, 206.0))
#: Where the light of the coals comes from: over the rim, so that the bars and the hoops glow on their inner sides.
GLOW = ((BED + (0, 0, 16), 58, 0.62),)


def basket():
    p = Dark(950)
    for a, far, knee in LEGS:
        a = np.radians(a)
        out, side = np.array((np.cos(a), np.sin(a), 0)), np.array((-np.sin(a), np.cos(a), 0))
        points = [out * far + (0, 0, -4), out * (far - 9) + side * knee * 0.5 + (0, 0, 44), out * 21 + side * knee + (0, 0, 112), out * 13 + (0, 0, 158), BED + out * 24 - (0, 0, 14), BED + out * 35 + side * knee * 0.4 + (0, 0, 32), BED + out * 34 + (0, 0, 56), BED + out * 47 + side * 3 + (0, 0, 76)]
        first = len(p.faces)
        p.iron(points, (10.5, 10, 9.5, 10, 9, 7.5, 5.5, 1.4), (9, 9, 8.5, 9, 8, 6.5, 5, 1.2), side, 2.0, 22, 0.8)
        p.warm(first, *GLOW)
        # IT STANDS ON CLAWS: three toes with a knuckle each, driven into the floor, and a spur behind.
        for b, long in ((-44, 25), (3, 32), (41, 28), (176, 15)):
            b = a + np.radians(b + p.rng.uniform(-6, 6))
            toe = np.array((np.cos(b), np.sin(b), 0))
            p.iron([out * far + (0, 0, 13), out * far + toe * long * 0.42 + (0, 0, 11.5), out * far + toe * long * 0.78 + (0, 0, 5.5), out * far + toe * long - (0, 0, 2)], (7.5, 7.0, 4.6, 0.9), (7.5, 7.0, 4.8, 0.9), UP, 1.7, 12, 0.5)
    p.hoop((1, 0, 134), (0.06, 0.03, 1), 17, 6, 8, 20)
    for up, radius, lean in ((-12, 25, 0.03), (10, 34, -0.05), (32, 38, 0.05)):
        first = len(p.faces)
        p.hoop(BED + (0, 0, up), (lean, -lean * 0.7, 1), radius, 4.5, 9, 24, rough=0.35)
        p.warm(first, *GLOW)
    # THE BARS bend out over the rim like claws; no two are equally long and one is broken off.
    for k in range(9):
        a = np.radians(40 * k + p.rng.uniform(-7, 7))
        if min(abs((np.degrees(a) - leg[0] + 180) % 360 - 180) for leg in LEGS) < 15:
            continue
        out, over = np.array((np.cos(a), np.sin(a), 0)), np.array((-np.sin(a), np.cos(a), 0))
        first, tip = len(p.faces), p.rng.uniform(44, 62)
        points = [BED + out * 10 - (0, 0, 19), BED + out * 25 - (0, 0, 12), BED + out * 36 + (0, 0, 14), BED + out * 39 + (0, 0, 36), BED + out * p.rng.uniform(46, 54) + over * p.rng.uniform(-6, 6) + (0, 0, tip)]
        p.iron(points[: 4 if k == 5 else 5], (5.5, 5.5, 5.2, 4.6, 1.2)[: 4 if k == 5 else 5], (4.4, 4.4, 4.2, 3.8, 1.0)[: 4 if k == 5 else 5], over, 1.2, 17, 0.5)
        p.warm(first, *GLOW)
    p.turned(BED - (0, 0, 20), UP, [(0, 12), (2.5, 23), (5, 25)], "iron", 20, 0.03)
    p.chain([BED + (34, 18, 8), (50, 25, 176), (43, 22, 116)], 18, 2.1)
    # BRIGHT where the chain hangs from the basket, on its rim where fuel is thrown in, and at the points of the toes.
    p.rubbed((BED + (34, 18, 8), 12), (BED + (38, -6, 34), 17), *[(np.array((np.cos(np.radians(a)), np.sin(np.radians(a)), 0)) * (far + 24), 13) for a, far, _ in LEGS])
    return p


def coal():
    """The heap in it, higher than the rim: black while nobody has lit it, burning by the same number that lights everything Demonic."""
    p = Dark(960)
    first = len(p.faces)
    p.turned((0, 0, 0), UP, [(0, 24), (12, 30), (30, 31), (42, 22), (52, 8)], "coal", 14, 0.07)
    for colour in p.colours[first:]:
        colour[:, 3] = 0.08
    for k in range(46):
        # THE PIECES lie on the heap in rings, the smaller ones higher up.
        s = (k + p.rng.uniform(0, 0.8)) / 46
        a, r = 2.4 * k + p.rng.uniform(-0.3, 0.3), 30 * (1 - s) ** 0.6
        at, size = (np.cos(a) * r, np.sin(a) * r, 27 + 29 * s**0.8), p.rng.uniform(5.5, 10) * (1 - 0.3 * s)
        first = len(p.faces)
        # EVERY FOURTH PIECE glows through and through; unlit it is as black as the others.
        p.clod(at, size, "coal" if k % 4 else "lit", 0.85)
        for colour in p.colours[first:]:
            colour[:, 2], colour[:, 3] = (colour[:, 2] if k % 4 else 0.0), 1 - (p.rng.uniform(0.6, 1.0) if k % 4 else 1.0)
    return p


def beacon():
    return {"basket": (basket(), NOWHERE, NOWHERE), "coal": (coal(), BED - (0, 0, 14), NOWHERE)}


BEACON = {"unlit": (beacon, 0.0), "lit": (beacon, 1.0)}


# the Blood Gates -------------------------------------------------------------------------------------------------------------

#: One wing is so wide (along y) and so long (along x). It turns about its outer edge.
WING, LONG = 196.0, 392.0
#: How far the blood is moved up: in an empty groove it lies under the groove's bottom and nobody sees it. A groove is wider the higher one looks,
#: so that the blood in it grows broader with every death.
EMPTY, HALF_WAY, BRIMFUL = -8.0, 5.0, 11.5
#: THE GROOVES OF BOTH WINGS TOGETHER ARE THE SKULL OF A RAM that looks up at whoever stands before the stairs: each a way of (from the middle seam,
#: along the wing) with its width. No mouth: with one it grinned.
FACE = {
    "horn": (((16, -52), (52, -92), (104, -110), (150, -88), (170, -36), (152, 14), (122, 22)), (18, 36, 36, 31, 25, 15, 3)),
    "eye": (((30, 12), (56, -4), (84, -26)), (4, 30, 4)),
    "cheek": (((100, -44), (92, 8), (58, 62), (46, 112), (36, 152), (4, 178)), (4, 14, 17, 15, 19, 25)),
    "nose": (((9, 108), (17, 126), (18, 146)), (3, 13, 4)),
    "brow": (((5, -20), (10, 24), (7, 72)), (16, 11, 3)),
}


def plate(p, x0, x1, y0, y1, z, thick, seed, surface="iron"):
    """A forged plate with dents and uneven edges. It lies flat, its upper side at about `z`; its back is one flat face."""
    rng = np.random.default_rng(seed)
    n, m = max(2, round((x1 - x0) / 50) + 1), max(2, round((y1 - y0) / 50) + 1)
    a, b = np.meshgrid(np.linspace(x0, x1, n), np.linspace(y0, y1, m), indexing="ij")
    inside = np.zeros(a.shape, bool)
    inside[1:-1, 1:-1] = True
    a, b = a + rng.uniform(-2.2, 2.2, a.shape), b + rng.uniform(-2.2, 2.2, a.shape)
    up = np.stack((a, b, z + rng.uniform(-1.4, 0.8, a.shape) - 1.0 * inside), -1).reshape(-1, 3)
    rim = [i * m for i in range(n)] + [(n - 1) * m + j for j in range(1, m)] + [i * m + m - 1 for i in range(n - 2, -1, -1)] + [j for j in range(m - 2, 0, -1)]
    faces = [(i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1) for i in range(n - 1) for j in range(m - 1)]
    shade = np.full(len(up), rng.uniform(0.10, 0.42))
    p.add(up, faces, [p.flat(up[list(f)], surface) for f in faces], shade=shade)
    many = len(rim)
    # A NARROW CUT EDGE between the top and the sides: that is what catches the light.
    middle = np.array(((x0 + x1) / 2, (y0 + y1) / 2, 0))
    out = np.sign(up[rim] - middle) * (1, 1, 0) * 1.4
    edge = np.vstack((up[rim], up[rim] + out - (0, 0, 1.6), up[rim] + out - (0, 0, thick)))
    sides = [(k + r * many + many, (k + 1) % many + r * many + many, (k + 1) % many + r * many, k + r * many) for r in range(2) for k in range(many)]
    p.add(edge, sides, [p.flat(edge[list(f)], surface) for f in sides], wear=np.repeat((0.9, 0.2), many), shade=np.full(3 * many, 0.35))
    back = edge[2 * many :][[0, n - 1, n + m - 2, 2 * n + m - 3]][::-1]
    p.add(back, [(0, 1, 2, 3)], [p.flat(back, surface)], shade=np.full(4, 0.55))


def on_wing(points, sign):
    """Places given from the seam, on the wing that reaches toward +y (1) or toward -y (-1)."""
    points = np.asarray(points, float)
    return np.column_stack((points[:, 1], sign * (WING - points[:, 0])))


def groove_way(name, sign, step=20):
    way, wide = FACE[name]
    way, wide = on_wing(way, sign), np.asarray(wide, float)
    far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(way, axis=0), axis=1))))
    many = max(4, round(far[-1] / step) + 1)
    fine = smooth_way(np.column_stack((way, 0 * far)), many)[:, :2]
    return fine, np.interp(np.linspace(0, 1, many), far / far[-1], wide)


def beside(way):
    ahead = unit(np.column_stack((np.gradient(way, axis=0), 0 * way[:, 0])))
    return np.column_stack((-ahead[:, 1], ahead[:, 0]))


def groove(p, name, sign, rng):
    """A trough standing up from the plate: outer slope, a rounded rim rubbed bright, inner slope, a narrow bottom."""
    way, wide = groove_way(name, sign)
    side, half = beside(way), wide / 2
    lip = np.clip(half * 0.6, 3.0, 6.0)
    profile = ((-1, 1, 1.55, 10.0), (-1, 1, 1.0, 27.0), (-1, 1, 0.45, 29.5), (-1, 1, 0.0, 28.0), (-0.32, 0, 0, 16.0), (0.32, 0, 0, 16.0), (1, 1, 0.0, 28.0), (1, 1, 0.45, 29.5), (1, 1, 1.0, 27.0), (1, 1, 1.55, 10.0))
    rows = []
    for at, over, h, w in zip(way, side, half, lip, strict=True):
        rows.append([(*(at + over * (q * h + np.sign(q) * more * w)), up + (up > 20) * rng.uniform(-0.8, 0.8)) for q, _, more, up in profile])
    rows = np.array(rows)
    # AT BOTH ENDS the bottom comes up to the brim, so that nothing could run out.
    rows[[0, -1], 4:6, 2] = 28.0
    many = len(profile)
    corners = rows.reshape(-1, 3)
    low, tall = p.strip("worn")
    dark, high = p.strip("iron")
    along = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(way, axis=0), axis=1)))) + rng.uniform(0, 200)
    turned = (0.15, 0.6, 1.0, 0.25, 0.0, 0.25, 1.0, 0.6, 0.15)
    for columns, foot, share in (((0, 3, 4, 5, 8), dark, high), ((1, 2, 6, 7), low, tall)):
        faces, places, wear = [], [], []
        for i in range(len(way) - 1):
            for j in columns:
                a = i * many + j
                faces.append((a, a + many, a + many + 1, a + 1))
                v = [foot + share * (0.08 + 0.84 * q) / 200 for q in ((j * 0.37) % 0.6, (j * 0.37) % 0.6 + 0.35)]
                places.append(((along[i] / 200, v[0]), (along[i + 1] / 200, v[0]), (along[i + 1] / 200, v[1]), (along[i] / 200, v[1])))
                wear.append(turned[j])
        shade = np.tile((0.1, 0.4, 0.75, 0.3, 0.0, 0.0, 0.3, 0.75, 0.4, 0.1), len(way))
        p.add(corners, faces, places, wear=wear, shade=shade)
    for row, turned_ in ((0, 1), (len(way) - 1, -1)):
        end = np.arange(many)[::turned_] + row * many
        p.add(corners[end], [tuple(range(many))], [p.flat(corners[end], "iron")], shade=np.full(many, 0.3))


def wing(seed, sign):
    """One half of a cellar door of black iron: its zero is its hinge, it reaches toward the seam, and stands open when it is turned about x."""
    p, rng = Dark(seed), np.random.default_rng(seed)
    cuts = ((-LONG / 2, -LONG / 2 + 124 + 9 * sign, 62 + 13 * sign, LONG / 2), (0, 104 + 5 * sign, WING))
    for i in range(3):
        for j in range(2):
            y = sorted(sign * k for k in (cuts[1][j] + 1.5, cuts[1][j + 1] - 1.5))
            plate(p, cuts[0][i] + 1.5, cuts[0][i + 1] - 1.5, *y, 14 + rng.uniform(-1.0, 1.0), 8, seed * 7 + 3 * j + i)
    for name in FACE:
        groove(p, name, sign, rng)
    # A HEAVY FRAME, a row of bolts with round heads, the hinges and a ring to lift it by.
    for a, b in (((-196, 5), (196, 5)), ((-196, 191), (196, 191)), ((-191, 5), (-191, 190)), ((191, 5), (191, 190))):
        p.iron([(a[0], sign * a[1], 17), (b[0], sign * b[1], 17)], 12, 12, UP, 2.2, 135, 0.8)
    for x in (-150, -52, 60, 146):
        p.turned((x - 13, -sign * 3, 10), AHEAD, [(0, 7), (26, 6.8)], "worn", 10, 0.03)
    for x in np.linspace(-172, 172, 7):
        p.rivet((x + rng.uniform(-6, 6), sign * 5, 22.6), UP, 4.0, 7)
    p.ring((172 - 5 * sign, sign * 150, 21), (0.2, 0.2 * sign, 1), 15, 2.8, 5, 18)
    # ITS BACK is braced: seen once it stands open.
    for a, b in (((-170, 26), (170, 26)), ((-170, 172), (170, 172)), ((-160, 32), (150, 166)), ((-120, 20), (-120, 178)), ((108, 20), (108, 178))):
        p.iron([(a[0], sign * a[1], 3.0), (b[0], sign * b[1], 3.0)], 18, 8, UP, 2.0, 300, 0.8)
    # BRIGHT round the ring, and along the seam where the three bolts are drawn and the other wing strikes.
    p.rubbed(((172 - 5 * sign, sign * 150, 20), 22), *[((x, sign * 186, 21), 26) for x in (-150, -92, 184)], ((20, sign * 192, 21), 18))
    return p


def blood_in_grooves(sign):
    """What fills them: one sheet for each groove, as wide as its brim. It rises with every death; its zero is the wing's."""
    p = Dark(990)
    low, tall = p.strip(WET)
    for name in FACE:
        way, wide = groove_way(name, sign)
        side, n = beside(way), len(way)
        # IT RUNS OVER in the last state: here and there the sheet goes on over the rim and down onto the plate. While the sheet lies lower, this
        # part of it is inside the rim and under the plate, where nobody sees it.
        lip, rng = np.clip(wide * 0.3, 3.0, 6.0), np.random.default_rng(len(name) * 7 + sign)
        over = [np.clip(1.5 * np.sin(np.arange(n) * 0.85 + rng.uniform(0, 6)) + rng.uniform(-0.5, 0.5, n) - 0.1, 0, 1) * (np.arange(n) % (n - 1) > 0) for _ in range(2)]
        rows = []
        for q, more, up in ((-1, 3.4, -12.2), (-1, 1.6, -11.0), (-1, 0.5, 3.6), (-1, 0, -0.4), (-0.4, 0, 0.3), (0.4, 0, 0.3), (1, 0, -0.4), (1, 0.5, 3.6), (1, 1.6, -11.0), (1, 3.4, -12.2)):
            g = over[int(q > 0)] if more else 0 * wide
            rows.append(np.column_stack((way + side * (q * (wide / 2 + 1.0) + np.sign(q) * g * more * lip)[:, None], 15.5 + (g * up if more else np.full(n, up)))))
        corners = np.concatenate(rows)
        faces = [(j * n + i, j * n + i + 1, (j + 1) * n + i + 1, (j + 1) * n + i) for j in range(len(rows) - 1) for i in range(n - 1)]
        faces = [f for f in faces if np.linalg.norm(np.cross(corners[f[1]] - corners[f[0]], corners[f[3]] - corners[f[0]])) + np.linalg.norm(np.cross(corners[f[1]] - corners[f[2]], corners[f[3]] - corners[f[2]])) > 0.5]
        spot = np.column_stack(((corners[:, 0] + 210) / 200, low + (tall - np.abs((np.abs(corners[:, 1]) % (2 * tall)) - tall)) / 200))
        p.add(corners, faces, [spot[list(f)] for f in faces], shade=np.full(len(corners), 0.75))
    return p


def sill():
    """The iron frame in the floor that the wings are hinged to. It stays when they stand open."""
    p = Dark(985)
    for sign in (-1, 1):
        p.iron([(-206, sign * 203, 4), (206, sign * 203, 4)], 13, 12, UP, 2.4, 200, 1.0)
        p.iron([(sign * 203, -208, 3), (sign * 203, 208, 3)], 12, 10, UP, 2.4, 200, 1.0)
    return p


def bolts(burst=False):
    """The three bolts across the middle that hold the wings shut; burst, each lies in two halves where it was thrown."""
    p = Dark(995)
    for k, (x, turned) in enumerate(((-150, 6), (-92, -4), (184, 5))):
        for sign in (-1, 1):
            first = p.piece()
            p.iron([(0, 0, 32), (0, sign * 25, 33), (0, sign * 44, 31)], (15, 14, 12), (9, 9, 7), UP, 1.8, 44, 0.6, "worn")
            p.band((0, sign * 28, 32.6), (0, 1, 0), 15, 10, 8, 1.6, rivets=1, nailed=(2,))
            p.lay(first, UP, turned)
            p.lay(first, to=(x, 0, 0))
            if burst:
                p.lay(first, UP, 50 * sign + 31 * k, about=(x, 0, 0))
                p.lay(first, to=((70 if k < 2 else 40) - 24 * k * sign, sign * (40 + 26 * k), 0))
                p.on_floor(first, 1)
    return p


def gates(level, open_=False):
    def made():
        parts = {"sill": (sill(), NOWHERE, NOWHERE)}
        for name, sign in (("left", -1), ("right", 1)):
            # `sign` is the way from the hinge to the seam.
            at = np.array((0, -sign * WING, 0.0))
            tilt = (sign * 112.0 if open_ else 0.0, 0.0, 0.0)
            parts[f"wing_{name}"] = (wing(970 + (sign < 0), sign), at, tilt)
            if not open_:
                parts[f"blood_{name}"] = (blood_in_grooves(sign), at + (0, 0, level), NOWHERE)
        parts["bolts_burst" if open_ else "bolts"] = (bolts(open_), NOWHERE, NOWHERE)
        return parts

    return made


GATES = {"shut": (gates(EMPTY), 1.0), "filling": (gates(HALF_WAY), 1.0), "full": (gates(BRIMFUL), 1.0), "open": (gates(BRIMFUL, True), 0.0)}


# the Infernal Seal -----------------------------------------------------------------------------------------------------------


#: Where the outer ring has lost a piece: the direction, how far to both sides, how deep.
BITES = ((52, 5.5, 13), (171, 4.0, 9), (286, 7.0, 15))
#: The claws that hold it to the floor: the direction, how long, how far it is bent aside. One is broken off.
CLAWS = ((9, 34, 5), (47, 27, -7), (98, 38, 6), (133, 9, 0), (176, 31, -6), (219, 36, 8), (262, 26, -4), (301, 35, 7), (334, 29, -5))
#: How crooked the seal breaks: at which distance from the middle the break lies how many centimetres aside.
BREAK = ((0, 40, 75, 110, 135, 165), (3, -8, 9, -7, 8, -3))


def round_plate(p, profile, start, stop, surface, wear, shade, dents=1.0, broken=False):
    """A part of a round plate: `profile` holds (from the middle, height) and is carried round from one angle to another.

    It is dented a little everywhere, in long waves so that no corner shows, and `BITES` are out of its rim. `broken`: its two ends follow the crooked break."""
    whole = stop - start >= 360
    many = max(3, round((stop - start) / 360 * p.sides(max(r for r, _ in profile)))) + (0 if whole else 1)
    rings, lean = [], p.rng.uniform(0, 2 * np.pi, 4)
    for k, degrees in enumerate(np.linspace(start, stop, many, endpoint=not whole)):
        ring, t = [], np.radians(degrees)
        # WHERE HAMMERS FELL: the same for the whole height of the plate.
        dent = 0.45 * dents * (np.sin(3 * t + lean[0]) + 0.7 * np.sin(7 * t + lean[1]) + 0.35 * np.sin(13 * t + lean[2]))
        bite = max((deep * np.clip(1.4 - abs((degrees - at + 180) % 360 - 180) / wide, 0, 1) for at, wide, deep in BITES), default=0)
        for r, z in profile:
            if r > 140:
                r = r - bite + dents * 1.2 * np.sin(5 * t + 1) + dent
            else:
                r = r + 0.6 * dent
            a = np.radians(degrees)
            at = np.array((np.cos(a) * r, np.sin(a) * r, z - (0.35 * bite if r > 120 and z > 8 else 0) + (z > 1) * 0.5 * dents * np.sin(4 * t + lean[3])))
            if broken and k in (0, many - 1):
                at[1] += np.interp(r, *BREAK) * (1 if np.cos(a) > 0 else -1)
            ring.append(at)
        rings.append(ring)
    first = len(p.faces)
    p.loft(np.array(rings), surface, None if whole else surface, own_sides=True, wear=wear, closed=whole)
    for colour in p.colours[first:]:
        colour[:, 2] = shade


def seal_bed(p, start, stop, broken=False):
    """The part of the seal that lies on the stairs from one angle to another: the outer ring, the deep empty bed, the hub, and the claws that hold it down."""
    first = p.piece()
    round_plate(p, ((122, 0), (150, 0), (153, 13), (148, 23), (142, 25), (131, 25), (126, 22), (123, 14)), start, stop, "iron", (0, 0.1, 0.7, 0.9, 0.12, 0.8, 0.4, 0.1), 0.30, 1.4, broken)
    round_plate(p, ((18, 0), (125, 0), (125, 6), (18, 6)), start, stop, "iron", (0, 0, 0, 0), 0.0, 0.6, broken)
    round_plate(p, ((1, 0), (31, 0), (32, 18), (27, 27), (13, 30), (1, 25)), start, stop, "iron", (0, 0.1, 0.8, 0.5, 0.2, 0), 0.42, 0.7, broken)
    inside = [c for c in CLAWS if start <= c[0] < stop]
    for degrees, long, aside in inside:
        a = np.radians(degrees)
        out, over = np.array((np.cos(a), np.sin(a), 0)), np.array((-np.sin(a), np.cos(a), 0))
        # A CLAW: broad on the ring, a hump at its rim, bent aside to a point that is driven into the floor.
        points = [out * 127 + (0, 0, 25), out * 140 + (0, 0, 31), out * 156 + (0, 0, 27), out * (156 + 0.55 * long) + over * aside * 0.6 + (0, 0, 17), out * (156 + long) + over * aside * 1.7 + (0, 0, -3)]
        keep = 3 if long < 12 else 5
        p.iron(points[:keep], (7, 17, 15, 10, 2)[:keep], (4, 11, 11, 8, 2)[:keep], UP, 2.6, 13, 0.6)
        for side in (-1, 1):
            p.rivet(out * 134 + over * side * 13 + (0, 0, 24.6), UP, 3.4, 7)
    return first


def struck():
    """Where the seal's iron is bright: at the humps of the claws, which were hammered down, and round the hub, over which feet go."""
    return [(np.array((np.cos(np.radians(a)), np.sin(np.radians(a)), 0)) * 150 + UP * 30, 13) for a, *_ in CLAWS[::2]] + [((0, 0, 28), 24)]


def horns(p, sides):
    """The cross that parts the four beds: four horns that grow out of the hub and bend the same way, each of its own length."""
    for degrees, long, bend, tip in ((0, 126, 15, 1), (90, 122, 19, 1), (180, 127, 13, 1), (270, 96, 17, 0)):
        if degrees not in sides:
            continue
        a = np.radians(degrees)
        out, over = np.array((np.cos(a), np.sin(a), 0)), np.array((-np.sin(a), np.cos(a), 0))
        s = np.linspace(0, 1, 6)
        points = out * (12 + (long - 12) * s)[:, None] + over * (bend * np.sin(np.pi * s) - 3)[:, None] + UP * (24 + 10 * np.sin(np.pi * s**0.8) - 5 * s)[:, None]
        p.iron(points, 25 * (1 - s) ** 0.55 + (4 if tip else 10), 23 * (1 - s) ** 0.5 + (4 if tip else 9), UP, 4.5, 17, 0.8, "worn")
        # RINGS OF GROWTH near its root.
        for k in (1, 2):
            p.hoop(points[k] - (0, 0, 1), unit(points[k + 1] - points[k - 1]), 11.5 - 2.2 * k, 5, 5, 10, "iron", 0.4)


def quarter(k, burnt=False):
    """What each of the four strong enemies carries: a quarter plate torn open by three claws, and the cuts are hot. Its zero is the seal's middle. `burnt`: the cuts are full of pale ash."""
    p = Dark(1010 + k)
    round_plate(p, ((37, 8), (117, 8), (119, 17), (113, 21), (42, 21), (37, 17)), 9, 81, "iron", (0, 0.4, 0.9, 0.25, 0.9, 0.4), 0.75, 1.0)
    round_plate(p, ((102, 19), (113, 19), (112, 26), (104, 26)), 12 + 2 * k % 5, 78 - 3 * k % 7, "worn", (0, 0.6, 0.9, 0.6), 0.5, 0.8)
    low, tall = p.strip("coal")
    lean = (24, 38, 30, 17)[k]
    for j, (off, long) in enumerate(((-19, 46), (0, 60), (18, 41))):
        s = np.linspace(-1, 1, 7)
        ahead, over = (np.array((np.cos(np.radians(b)), np.sin(np.radians(b)), 0)) for b in (lean + 4 * j, lean + 4 * j + 90))
        middle = np.array((np.cos(np.pi / 4), np.sin(np.pi / 4), 0)) * 76
        line = middle + over * (off + 5 * s**2)[:, None] + ahead * (long / 2 * s)[:, None] * 1.0
        half = 5.4 * (1 - np.abs(s) ** 2.2) ** 0.7 * p.rng.uniform(0.85, 1.15, 7) + 0.3
        # THE CUT ITSELF: two torn lips of iron and the heat between them.
        corners = np.concatenate([line + over * (q * half + np.sign(q) * more * np.minimum(half, 3))[:, None] + (0, 0, up) for q, more, up in ((-1, 1.1, 20.4), (-1, 0.2, 24.5), (-0.6, 0, 21.8), (0.6, 0, 21.8), (1, 0.2, 24.5), (1, 1.1, 20.4))])
        spot = lambda c, foot, share: np.column_stack(((c[:, 0] + 60 * k) / 200, foot + (share - np.abs((np.abs(c[:, 1]) % (2 * share)) - share)) / 200))  # noqa: E731
        iron = [(r * 7 + i, r * 7 + i + 1, (r + 1) * 7 + i + 1, (r + 1) * 7 + i) for r in (0, 1, 3, 4) for i in range(6)]
        fire = [(2 * 7 + i, 2 * 7 + i + 1, 3 * 7 + i + 1, 3 * 7 + i) for i in range(6)]
        places = spot(corners, *p.strip("iron"))
        p.add(corners, iron, [places[list(f)] for f in iron], wear=[0.8] * 24, shade=np.full(42, 0.4))
        # THE HEAT is the stone's that coals shine on: dark places are left in it. It dies toward the ends: the claws went deepest in the middle.
        low, tall = p.strip("stone" if burnt else "lit")
        flat = np.column_stack(((corners[:, 0] + 40 * j + 90 * k) / 200, low + tall / 200 * (0.5 + (np.arange(42) // 7 - 2.5) * 0.8)))
        p.add(corners, fire, [flat[list(f)] for f in fire], shade=np.full(42, 1.0 if burnt else 0.1), burn=np.tile(np.clip(1.15 * (1 - np.abs(s) ** 2) * p.rng.uniform(0.75, 1.1, 7) + 0.15, 0, 1), 6))
    return p


def seal(have, split=False):
    def made():
        if split:
            # IT BREAKS ALONG TWO OF ITS HORNS; the quarters lie in it, burnt out.
            parts = {}
            for name, start, to, spin, tilt in (("half_near", 0, (8, 25, 0), 7, 5), ("half_far", 180, (-11, -24, 0), -5, -4)):
                p = Dark(1000 + start)
                seal_bed(p, start, start + 180, True)
                horns(p, (0, 90) if start == 0 else (180, 270))
                for k in (0, 1) if start == 0 else (2, 3):
                    first, one = p.piece(), quarter(k, True)
                    corners, faces, places, colours = one.done()
                    p.faces += [tuple(j + p.count for j in f) for f in faces]
                    p.places, p.colours = p.places + places, p.colours + colours
                    p.corners.append(corners)
                    p.count += len(corners)
                    p.lay(first, UP, 90 * k)
                p.rubbed(*struck())
                p.lay(0, UP, spin)
                p.lay(0, AHEAD, tilt)
                p.lay(0, to=to)
                p.on_floor(0, 3)
                parts[name] = (p, NOWHERE, NOWHERE)
            return parts
        p = Dark(1000)
        seal_bed(p, 0, 360)
        horns(p, (0, 90, 180, 270))
        p.rubbed(*struck())
        return {"bed": (p, NOWHERE, NOWHERE), **{f"quarter{k + 1}": (quarter(k), NOWHERE, (0.0, 0.0, 90.0 * k)) for k in range(have)}}

    return made


SEAL = {"empty": (seal(0), 1.0), "two": (seal(2), 1.0), "four": (seal(4), 1.0), "split": (seal(0, True), 0.0)}
