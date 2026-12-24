"""Demonic things a dungeon's modifiers place: the Abyssal Rift, the Infernal Beacon, the wings of the Blood Gates and the Infernal Seal.

Lengths are centimetres, z is up, a thing's zero lies on the floor in its middle and its front looks toward +x. After the page of looks the
owner approved on 2026-12-23. A part that moves has its zero where it turns; its state says where that place is and how it is turned there.
"""

from __future__ import annotations

import numpy as np
from altar_shapes import NOWHERE, WET
from demon_parts import AHEAD, UP, Block, Crack, Dark, Rock
from field import Tube, noise
from flat_shapes import deck, stroke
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
            # ONLY THE CORNERS OF THESE COLUMNS: one that no face uses must not go into the file.
            used, faces = np.unique(faces, return_inverse=True)
            p.add(corners[used], [tuple(f) for f in faces.reshape(-1, 4)], places, shade=np.full(len(used), 0.2), burn=np.clip(hot[used] * (2.6 if name == "lit" else 1), 0, 1))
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
#: The plates' upper side, and the bottom of the sign that is cut into them.
TOP, BOTTOM = 19.0, 14.0
#: How far the blood is moved up. It lies aslant, higher at the sign's outer ends: so it is seen there first, and with every death it reaches further
#: toward the bolts in the middle. FULL, it stands 3 cm deep: 2 cm of dark iron are left above it all round.
SLANT = 1.9
EMPTY, HALF_WAY, BRIMFUL = 11.2, 12.8, 15.0
#: Where it was filled some ran over the edge: name of the stroke, how far along it, which side, how far it ran and how wide it is. They belong to the sheet and lie
#: right only when that is full; before, they are hidden under the plates.
#: No two are alike: a long one on the right wing, a short one on the left wing's wedge, and the left horn has none.
RUNS = {1: (("horn", 0.36, 1, 36, 9.0), ("wedge", 0.55, -1, 9, 4.6)), -1: (("wedge", 0.30, -1, 17, 6.6),)}
#: THE SIGN, one across both wings: two horns that bend down to the lower bolt, and a wedge between them whose point is the middle bolt. Each a way of (from
#: the middle seam, along the wing) with its width, from its outer end to the seam.
SIGN = {
    "horn": (((148, -140), (170, -92), (175, -30), (160, 34), (122, 88), (66, 120), (-6, 130)), (5, 21, 31, 35, 33, 29, 27)),
    "wedge": (((80, -138), (62, -82), (38, -34), (-6, 14)), (6, 22, 25, 22)),
}
#: Where along the seam the three bolts lie: two of them where the sign meets it.
BOLTS = ((-112, 6), (12, -4), (130, 5))
#: Where the halves of the burst bolts lie, each with its turn: on the floor before and behind the stairs, whose blocks rise as the wings open.
THROWN = {(0, -1): (-247, -78, 35), (0, 1): (-262, 62, -62), (1, -1): (-241, -4, 80), (1, 1): (244, 28, 15), (2, -1): (264, -66, -50), (2, 1): (242, 108, 75)}

#: The stairs of the game: three blocks (`ACataclysmDungeonStairs`). They are down while something lies on them.
STAIRS = tuple(((-half, -half, 0), (half, half, high)) for half, high in ((200, 20), (150, 40), (100, 60)))
UNDER = {"open": STAIRS, "walled": STAIRS, "split": STAIRS}
#: How high over a wing's zero the pins of its hinges are, and how far it falls open.
PINS, OPENED = 18.0, 183.0
#: So far a wing that falls open breaks into the floor, which hides its lower part: it has no collision, and who walks over it is not to stand in iron.
SUNK = 21.0


def on_wing(points, sign):
    """Places given from the seam, on the wing that reaches toward +y (1) or toward -y (-1)."""
    points = np.asarray(points, float)
    return np.column_stack((points[:, 1], sign * (WING - points[:, 0])))


def sign_way(name, sign, step=20):
    """The way of one stroke on a wing, from its outer end to the seam, and how wide it is there."""
    way, wide = SIGN[name]
    way, wide = on_wing(way, sign), np.asarray(wide, float)
    far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(way, axis=0), axis=1))))
    many = max(4, round(far[-1] / step) + 1)
    fine = smooth_way(np.column_stack((way, 0 * far)), many)[:, :2]
    return fine, np.interp(np.linspace(0, 1, many), far / far[-1], wide)


def beside(way):
    ahead = unit(np.column_stack((np.gradient(way, axis=0), 0 * way[:, 0])))
    return np.column_stack((-ahead[:, 1], ahead[:, 0]))


def wing(seed, sign):
    """One half of a cellar door of black iron: its zero is its hinge, it reaches toward the seam, and stands open when it is turned about x."""
    p, rng = Dark(seed), np.random.default_rng(seed)
    # RIVETED PLATES on one great slab, and the sign cut through them down to it.
    a, b = sorted((sign * 2.0, sign * (WING - 1.0)))
    first = p.piece()
    # ITS BACK, seen when the wing stands open: laid like its front, then turned over.
    deck(p, [[(-194, -b), (194, -b), (194, -a), (-194, -a)]], [], -6.0, -7.5, [0.45])
    p.lay(first, AHEAD, 180)
    deck(p, [[(-194, a), (194, a), (194, b), (-194, b)]], [], BOTTOM, 6.5, [0.10])
    cuts = ((-194, -78 + 11 * sign, 44 + 15 * sign, 194), (2, 98 + 7 * sign, WING - 1))
    plates = []
    for i in range(3):
        for j in range(2):
            y = sorted(sign * k for k in (cuts[1][j] + 1.2, cuts[1][j + 1] - 1.2))
            x = cuts[0][i] + 1.2, cuts[0][i + 1] - 1.2
            plates.append([(x[0], y[0]), (x[1], y[0]), (x[1], y[1]), (x[0], y[1])])
    holes = [one for name in SIGN for one in stroke(*sign_way(name, sign))]
    deck(p, plates, holes, TOP, BOTTOM - 0.2, rng.uniform(0.40, 0.72, 6))
    ways = [sign_way(name, sign) for name in SIGN]
    clear = lambda at, far: all((np.linalg.norm(way - at, axis=1) - wide / 2).min() > far for way, wide in ways)  # noqa: E731
    for plate in plates:
        plate = np.array(plate, float)
        for a, b in zip(plate, np.roll(plate, -1, 0), strict=True):
            along, long = unit(b - a), np.linalg.norm(b - a)
            for s in np.linspace(9, long - 9, max(2, round(long / 27))):
                at = a + along * s + np.array((-along[1], along[0])) * 6.0
                if clear(at, 4.5) and rng.uniform() < 0.94:
                    p.rivet((*at, TOP), UP, 2.9, 6)
    # THREE STRAPS hold the plates to the hinges, each hammered out to a point.
    for x, long in ((-168, 176), (-4, 0), (170, 168)):
        knuckle = np.array((x, sign * 1.5, 18.0))
        for k in (-1, 0, 1):
            p.turned(knuckle + AHEAD * (k * 13 - 6), AHEAD, [(0, 7.0), (12, 7.0)], "iron", 0, 0.02)
        if long:
            strap = len(p.faces)
            ends = [(x, sign * 4, TOP + 1.4), (x, sign * long * 0.55, TOP + 1.4), (x, sign * long * 0.9, TOP + 1.4), (x, sign * long, TOP + 1.2)]
            p.iron(ends, (31, 25, 17, 4), 5.4, UP, 1.0, 40, 0.8)
            for y in np.linspace(16, long * 0.84, 6):
                p.rivet((x + rng.uniform(-1, 1), sign * y, TOP + 4.0), UP, 3.4, 8)
            # LIGHTER than the plates below, so that it is seen from 8 m.
            for colour in p.colours[strap:]:
                colour[:, 2] = 0.95
    # A HEAVY FRAME, a row of bolts with round heads, the hinges and a ring to lift it by.
    # Along the seam it leaves the sign open.
    for a, b in ((-196, -13), (38, 113), (147, 196)):
        p.iron([(a, sign * 190, 20), (b, sign * 190, 20)], 11, 8, UP, 1.8, 135, 0.6)
    for x in (-196, 196):
        p.iron([(x, sign * 5, 17), (x, sign * 191, 17)], 10, 13, UP, 2.0, 135, 0.8)
    p.ring((-40 - 8 * sign, sign * 152, 21.5), (0.2, 0.2 * sign, 1), 13, 2.6, 5, 18)
    # ITS BACK is braced: seen once it stands open.
    for a, b in (((-170, 26), (170, 26)), ((-170, 172), (170, 172)), ((-160, 32), (150, 166)), ((-120, 20), (-120, 178)), ((108, 20), (108, 178))):
        p.iron([(a[0], sign * a[1], 3.0), (b[0], sign * b[1], 3.0)], 18, 8, UP, 2.0, 300, 0.8)
    # BRIGHT round the ring, and along the seam where the three bolts are drawn and the other wing strikes.
    p.rubbed(((-40 - 8 * sign, sign * 152, 20), 20), *[((x, sign * 188, 21), 24) for x, _ in BOLTS])
    return p


def blood_in_the_sign(sign):
    """What fills it: a sheet for each stroke, wider than the cut, so that its sides are hidden in the iron. It rises with every death; its zero is the wing's.

    At the iron a finger's breadth has dried brown and dull; there it is drawn up a little, so that the sun runs along one side. Beside that it is thin and red, and toward the
    middle, where it is deep, nearly black."""
    p = Dark(990)
    low, tall = p.strip(WET)

    def spot(corners):
        return np.column_stack(((corners[:, 0] + 210) / 200, low + (tall - np.abs((np.abs(corners[:, 1]) % (2 * tall)) - tall)) / 200))

    # ACROSS IT, from side to side: how far from its rim, in cm (none for the middle), how high it stands there, how dry and how light it is.
    across = ((-0.6, 0.68, 0.72, 0.30), (1.1, 0.34, 0.50, 0.42), (3.0, 0.05, 0.12, 0.46), (7.5, 0.0, 0.0, 0.16), (None, 0.0, 0.0, 0.08))
    across = [(1, *one) for one in across] + [(-1, *one) for one in across[-2::-1]]
    for name in SIGN:
        way, wide = sign_way(name, sign)
        side, n = beside(way), len(way)
        rng = np.random.default_rng(len(name) * 7 + sign)
        # ITS FRONT is uneven: here it has run a hand further than beside it.
        slope = SLANT * (1 - np.linspace(0, 1, n))
        rows, dry, shade = [], [], []
        # NOWHERE the same for longer than a hand's breadth: a rim of one colour looks as if it glowed.
        uneven = np.clip(1 + 0.75 * noise(np.column_stack((way, 0 * wide)), 16, 77), 0.35, 1.5)
        for half, off, up, old, light in across:
            # IN A NARROW PART everything moves together.
            far = wide / 2 - (wide / 2 if off is None else np.minimum(off * rng.uniform(0.7, 1.4, n) if off > 0 else off, 0.45 * wide))
            rows.append(np.column_stack((way + side * (half * far)[:, None], slope + up + rng.uniform(-0.05, 0.05, n))))
            dry.append(np.full(n, old) * (0 if old == 0 else rng.uniform(0.7, 1.15, n)))
            # NEARLY BLACK only where it is wide enough to be deep.
            shade.append(np.maximum(light, np.interp(wide, (6, 20), (0.34, 0.0))) if light < 0.3 else light * uneven)
        corners = np.concatenate(rows)
        faces = [(j * n + i, (j + 1) * n + i, (j + 1) * n + i + 1, j * n + i + 1) for j in range(len(rows) - 1) for i in range(n - 1)]
        places = spot(corners)
        p.add(corners, faces, [places[list(f)] for f in faces], np.concatenate(dry), shade=np.concatenate(shade))
    for name, share, half, long, wide_ in RUNS[sign]:
        way, wide = sign_way(name, sign)
        k = round(share * (len(way) - 1))
        out = beside(way)[k] * half * sign
        out, along = np.array((*out, 0)), np.array((-out[1], out[0], 0))
        edge = np.array((*way[k], TOP - BRIMFUL)) + out * wide[k] / 2
        # DOWN AT THE CUT'S WALL it begins, goes over the edge and ends in a drop that is a little wider.
        steps = ((-0.12, -2.2, 1.35), (0.05, -0.1, 1.15), (0.4, 0.22, 1.0), (0.42 * long, 0.22, 0.62), (0.80 * long, 0.30, 1.0), (long, 0.05, 0.42))
        cross = ((-1.0, 0.0, 0.70, 0.35), (-0.62, 0.8, 0.40, 0.45), (0.0, 1.0, 0.15, 0.40), (0.62, 0.8, 0.40, 0.45), (1.0, 0.0, 0.70, 0.35))
        corners = np.array([edge + out * far + along * (s * w * wide_ / 2 + 0.05 * far * np.sin(far / 4)) + UP * (up * (h if up > 0 else 1) + 0.05) for far, up, w in steps for s, h, _, _ in cross])
        faces = [(5 * i + j, 5 * i + 5 + j, 5 * i + 6 + j, 5 * i + 1 + j) for i in range(5) for j in range(4)]
        places = spot(corners)
        p.add(corners, faces, [places[list(f)] for f in faces], [one[2] for _ in steps for one in cross], shade=[one[3] for _ in steps for one in cross])
    # EVERY FACE looks up.
    corners = np.vstack(p.corners)
    for k, face in enumerate(p.faces):
        q = corners[list(face)]
        if np.cross(q[2] - q[0], q[3] - q[1])[2] < 0:
            p.faces[k], p.places[k], p.colours[k] = face[::-1], p.places[k][::-1], p.colours[k][::-1]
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
    for k, (x, turned) in enumerate(BOLTS):
        for sign in (-1, 1):
            first = p.piece()
            p.iron([(0, 0, 32), (0, sign * 25, 33), (0, sign * 44, 31)], (15, 14, 12), (9, 9, 7), UP, 1.8, 44, 0.6, "worn")
            p.band((0, sign * 28, 32.6), (0, 1, 0), 15, 10, 8, 1.6, rivets=1, nailed=(2,))
            p.lay(first, UP, turned)
            p.lay(first, to=(x, 0, 0))
            if burst:
                x, y, degrees = THROWN[k, sign]
                middle = np.vstack(p.corners[first:]).mean(axis=0)
                p.lay(first, UP, degrees, about=middle)
                p.lay(first, to=(x - middle[0], y - middle[1], 0))
                p.on_floor(first, 1)
    return p


def pinned(degrees):
    """Where a wing's zero goes when it is turned about its hinges, whose pins are `PINS` over it and along x."""
    turned_ = np.radians(degrees)
    return np.array((0.0, PINS * np.sin(turned_), PINS * (1 - np.cos(turned_))))


def gates(level, open_=False):
    def made():
        parts = {"sill": (sill(), NOWHERE, NOWHERE)}
        for name, sign in (("left", -1), ("right", 1)):
            # `sign` is the way from the hinge to the seam.
            at = np.array((0, -sign * WING, 0.0))
            # OPEN IT LIES ON ITS BACK like the door of a cellar, its hinges on the frame and its far edge on the floor; where a
            # wall is in the way it stands upright (`walled`, the right one).
            degrees = {False: 0.0, True: OPENED, "walled": 90.0 if sign > 0 else OPENED}[open_]
            at, tilt = at + pinned(sign * degrees) - (0, 0, SUNK if degrees == OPENED else 0.0), (sign * degrees, 0.0, 0.0)
            parts[f"wing_{name}"] = (wing(970 + (sign < 0), sign), at, tilt)
            if not open_:
                parts[f"blood_{name}"] = (blood_in_the_sign(sign), at + (0, 0, level), NOWHERE)
        parts["bolts_burst" if open_ else "bolts"] = (bolts(open_), NOWHERE, NOWHERE)
        return parts

    return made


GATES = {"shut": (gates(EMPTY), 1.0), "filling": (gates(HALF_WAY), 1.0), "full": (gates(BRIMFUL), 1.0), "open": (gates(BRIMFUL, True), 0.0), "walled": (gates(BRIMFUL, "walled"), 0.0)}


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
    # ITS FLOOR is stepped, one shallow round in the other, as the quarters' undersides are.
    floor = ((18, 0), (125, 0), (125, 6), (101, 6), (99, 4.6), (74, 4.6), (72, 6), (46, 6), (44, 4.6), (18, 4.6))
    round_plate(p, floor, start, stop, "iron", (0, 0, 0, 0.3, 0, 0.3, 0, 0.3, 0, 0), 0.12, 0.6, broken)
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


def claws_across(p, sides):
    """Four flat claws of hammered iron grow out of the hub and hold the quarters down: each lies along the gap between two of them, two talons bent aside
    onto them, and its point is bent over the outer ring. No two are equally long, and one has lost its point."""
    for degrees, long, near, far in ((0, 141, 66, 92), (90, 137, 74, 88), (180, 143, 62, 96), (270, 104, 70, 84)):
        if degrees not in sides:
            continue
        a = np.radians(degrees + (degrees // 90 - 1.5) * 1.2)
        out, over = np.array((np.cos(a), np.sin(a), 0)), np.array((-np.sin(a), np.cos(a), 0))
        whole = long > 110
        points = [out * 16 + UP * 27, out * 58 + UP * 26, out * 100 + UP * 26, out * (122 if whole else long) + UP * (29 if whole else 27)]
        if whole:
            points += [out * 134 + UP * 29, out * long + UP * 24]
        p.iron(points, (25, 21, 16, 13, 11, 3) if whole else (25, 21, 16, 11), (7, 6, 6, 6, 6, 3)[: len(points)], UP, 1.7, 14, 0.7)
        for sign, start in ((1, near), (-1, far)):
            root = out * start + UP * 25
            # A TALON: flat at its root, bent down at its end.
            p.iron([root, root + over * sign * 13 + out * 3 + UP * 2, root + over * sign * 24 + out * 9 + UP * 0.5, root + over * sign * 32 + out * 16 - UP * 3.5], (13, 11, 8, 2), (5, 5, 4.5, 2), UP, 1.3, 9, 0.5)
        for start in (40, 82):
            p.rivet(out * start + UP * 29.2, UP, 3.0, 7)


#: The four signs, one on each quarter: strokes in cm from the quarter's middle, outward and to its left, each with its widths. Narrow cuts, struck with an axe.
SIGNS = (
    (((-28, -14), (-2, -9), (27, -13)), (0.8, 5.0, 0.8)), (((-31, 3), (0, 6), (31, 1)), (0.8, 5.6, 0.8)), (((-20, 22), (2, 23), (21, 17)), (0.8, 4.4, 0.8)),
), (
    (((-30, 0), (0, 2), (31, -1)), (0.8, 5.6, 0.8)), (((-4, 2), (10, 17), (27, 25)), (4.0, 4.4, 0.8)), (((-10, 1), (4, -15), (22, -26)), (4.0, 4.2, 0.8)),
), (
    (((-24, -20), (-2, 0), (-22, 21)), (0.8, 5.2, 0.8)), (((4, -27), (22, -1), (6, 27)), (0.8, 5.6, 0.8)),
), (
    (((-29, 9), (1, 3), (30, 10)), (0.8, 5.4, 0.8)), (((-14, -20), (-6, 5), (-11, 24)), (0.8, 4.6, 0.8)), (((13, -25), (15, 4), (10, 22)), (0.8, 4.8, 0.8)),
)
#: How steep the edges of the stairs' blocks lie one behind the other: 20 cm down for 50 cm out.
LEANS = float(np.degrees(np.arctan2(20, 50)).round(1))
#: How far from the seal's middle a quarter has its own.
QUARTER = 80.0


def sign_on(k):
    """The strokes of a quarter's sign where they lie on it, each with its widths."""
    out = np.array((1, 1)) / np.sqrt(2)
    frame = np.array((out, (-out[1], out[0])))
    # LARGE ENOUGH to be read by a player 8 m away.
    return [(QUARTER * out + np.asarray(way, float) * (1.08, 1.32) @ frame, np.asarray(wide) * 1.35) for way, wide in SIGNS[k]]


def quarter(k, burnt=False):
    """What each of the four strong enemies carries: a quarter plate with a sign cut through it, and deep in the cuts it burns. Its zero is the seal's middle.
    `burnt`: pale ash lies in the cuts."""
    p = Dark(1010 + k)
    outer, inner = 118.0, 39.0
    a = np.radians(np.linspace(8, 82, int(np.ceil(p.sides(outer) * 74 / 360)) + 1))
    way = np.column_stack((np.cos(a), np.sin(a)))
    plate = np.vstack((way * outer, (way * inner)[::-1]))
    # A PLATE THAT TURNS INWARD at its small edge cannot be one outline: it is made of wedges, and the seams between them are none.
    wedges = [np.array((way[i] * inner, way[i] * outer, way[i + 1] * outer, way[i + 1] * inner)) for i in range(len(way) - 1)]
    strokes = sign_on(k)
    holes = [one for line, wide in strokes for one in stroke(line, wide)]
    glow = None if burnt else (np.array((1, 1)) / np.sqrt(2) * QUARTER, 44.0)
    deck(p, wedges, holes, 21.0, 13.0, np.full(len(wedges), 0.55), 1.1, glow=glow, whole=plate)
    round_plate(p, ((103, 20), (113, 20), (112, 25), (105, 25)), 12 + 2 * k % 5, 78 - 3 * k % 7, "iron", (0, 0.6, 0.5, 0.6), 0.5, 0.8)
    low, tall = p.strip("stone" if burnt else "coal")
    for line, wide in strokes:
        # DEEP DOWN IN THE CUT: hottest in its middle, dead toward its ends.
        n = 7
        s = np.linspace(0, 1, n)
        fine = smooth_way(np.column_stack((line, (0, 0, 0))), n)[:, :2]
        side, half = beside(fine), np.interp(s, (0, 0.5, 1), wide) / 2 + 1.0
        corners = np.concatenate([np.column_stack((fine + side * (q * half)[:, None], np.full(n, 14.2 - 0.8 * abs(q)))) for q in (-1, 0, 1)])
        faces = [(r * n + i, r * n + i + 1, (r + 1) * n + i + 1, (r + 1) * n + i) for r in (0, 1) for i in range(n - 1)]
        flat = np.column_stack(((np.tile(s, 3) * 60 + p.rng.uniform(0, 140)) / 200, low + tall / 200 * (0.5 + 0.16 * np.repeat((-1, 0, 1), n))))
        hot = np.clip(1.25 * np.sin(np.pi * s) ** 0.7 * p.rng.uniform(0.75, 1.1, n), 0.05, 1)
        p.add(corners, faces, [flat[list(f)] for f in faces], shade=np.full(3 * n, 1.0 if burnt else 0.2), burn=None if burnt else np.tile(hot, 3))
    return p


def seal(have, split=False):
    def made():
        if split:
            # IT BREAKS ALONG TWO OF ITS CLAWS; the quarters lie in it, burnt out. Each half is made as it lay in the whole seal, and slides off the
            # rising stairs: it leans on the edges of their three blocks.
            parts = {}
            for name, start, to, tilt in (("half_near", 0, (-4, 106, 58), (-LEANS, 0, 6)), ("half_far", 180, (9, -114, 55.5), (LEANS, 0, -8))):
                p = Dark(1000 + start)
                seal_bed(p, start, start + 180, True)
                claws_across(p, (0, 90) if start == 0 else (180, 270))
                for k in (0, 1) if start == 0 else (2, 3):
                    first, one = p.piece(), quarter(k, True)
                    corners, faces, places, colours = one.done()
                    p.faces += [tuple(j + p.count for j in f) for f in faces]
                    p.places, p.colours = p.places + places, p.colours + colours
                    p.corners.append(corners)
                    p.count += len(corners)
                    p.lay(first, UP, 90 * k)
                p.rubbed(*struck())
                parts[name] = (p, to, tilt)
            return parts
        p = Dark(1000)
        seal_bed(p, 0, 360)
        claws_across(p, (0, 90, 180, 270))
        p.rubbed(*struck())
        return {"bed": (p, NOWHERE, NOWHERE), **{f"quarter{k + 1}": (quarter(k), NOWHERE, (0.0, 0.0, 90.0 * k)) for k in range(have)}}

    return made


SEAL = {"empty": (seal(0), 1.0), "two": (seal(2), 1.0), "four": (seal(4), 1.0), "split": (seal(0, True), 0.0)}
