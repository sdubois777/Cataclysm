"""Demonic things a dungeon's modifiers place: the Abyssal Rift, the Infernal Beacon, the wings of the Blood Gates and the Infernal Seal.

Lengths are centimetres, z is up, a thing's zero lies on the floor in its middle and its front looks toward +x. After the page of looks the
owner approved on 2026-12-23. A part that moves has its zero where it turns; its state says where that place is and how it is turned there.
"""

from __future__ import annotations

import numpy as np
from altar_shapes import NOWHERE, WET
from demon_parts import AHEAD, UP, Block, Crack, Dark, Rock
from war_parts import turn, unit

MOST = 6000


# the Abyssal Rift ------------------------------------------------------------------------------------------------------------

#: A fang's foot from the middle, and how far each fang is turned about it: narrow at first, wide later, crossed when the rift is closed.
FOOT = {"left": np.array((-6.0, 78.0, 0.0)), "right": np.array((5.0, -72.0, 0.0))}
NARROW, OPEN, CROSSED = (7.0, -8.0), (-9.0, 8.0), (31.0, -27.0)


def fang(way, thick, seed):
    """Blocks that stand on each other along `way`, thinner toward the tip, each a little turned and pushed out of line."""
    rng, blocks = np.random.default_rng(seed), []
    way = np.asarray(way, float)
    for k, (a, b) in enumerate(zip(way[:-1], way[1:], strict=True)):
        low, up = (1 - 0.86 * (j / (len(way) - 1)) ** 1.25 for j in (k, k + 1))
        axis = unit(b - a)
        size = (thick[0] * low, thick[1] * low, np.linalg.norm(b - a) * 1.36)
        block = Block((a + b) / 2 + rng.uniform(-2, 2, 3) * (1, 1, 0), size, UP, rng.uniform(-14, 14), (up / low,) * 2, 6, seed * 10 + k, 0.13)
        block.normals = turn(block.normals, np.cross(UP, axis) + (1e-9, 0, 0), np.degrees(np.arccos(np.clip(axis[2], -1, 1))))
        blocks.append(block)
    return blocks


def left_fang():
    """The higher one. Its zero is its foot; it bends out first and then in over the tear, toward -y."""
    rock = Rock((-52, -92, -34), (52, 46, 268), 2.0, 81)
    rock.add(*fang(((0, 0, -30), (-3, 10, 40), (-4, 15, 104), (0, 4, 166), (5, -22, 216), (8, -62, 256)), (66, 56), 81))
    for k, (at, size, degrees) in enumerate((((28, 14, 22), (26, 22, 84), -13), ((-26, 20, 14), (30, 26, 66), -20))):
        rock.add(Block(at, size, AHEAD, degrees, (0.35, 0.4), 4, 820 + k, 0.12))
    rock.crack(Crack((4, -12, 92), (0.35, -0.3, 1), 3.4, 60, 11, 83, 9), Crack((10, -14, 30), (0.4, 1, 0.35), 3.0, 46, 10, 84, 8))
    p = Dark(810)
    p.sunk = False
    return p.stone(rock, 2300)


def right_fang():
    """The lower one: its tip broke off long ago."""
    rock = Rock((-52, -46, -34), (52, 78, 214), 2.0, 86)
    rock.add(*fang(((0, 0, -30), (4, -9, 34), (3, -12, 88), (-4, -1, 138), (-9, 24, 178)), (62, 58), 86))
    for k, (at, size, degrees) in enumerate((((-27, -14, 18), (26, 24, 74), 16), ((24, -20, 10), (28, 24, 54), 24))):
        rock.add(Block(at, size, AHEAD, degrees, (0.35, 0.4), 4, 870 + k, 0.12))
    rock.crack(Crack((0, 10, 74), (0.3, 0.3, 1), 3.4, 54, 11, 88, 9))
    p = Dark(860)
    p.sunk = False
    return p.stone(rock, 1900)


def tear():
    """What stands open between them: a crooked upright rent, white-hot in its depth and dark red at its ragged lips. It is made wider along y.

    It wears the worn iron's strip with its corners' alpha at 0: that strip is metal everywhere, so it glows as evenly as the corners say."""
    p, rng = Dark(890), np.random.default_rng(89)
    low, tall = p.strip("worn")

    def rent(way, half):
        """One rent along `way`, `half` as wide at each of its points: on either side a lip, a slope and the depth."""
        way, n = np.asarray(way, float), len(way)
        across, depth, burn = (-1, -0.42, 0, 0.42, 1), (0.0, 3.4, 0.6, 3.4, 0.0), (0.10, 0.62, 1.0, 0.62, 0.10)
        corners, hot, faces = [], [], []
        for sign in (1, -1):
            for i in range(n):
                for j in range(5):
                    ragged = 1 + (abs(across[j]) == 1) * rng.uniform(-0.35, 0.55)
                    corners.append(way[i] + (sign * depth[j] * min(half[i] / 8, 1), across[j] * half[i] * ragged, 0))
                    hot.append(burn[j] * rng.uniform(0.8, 1.0))
        for side in range(2):
            for i in range(n - 1):
                for j in range(4):
                    k = side * n * 5 + i * 5 + j
                    faces.append((k, k + 1, k + 6, k + 5) if side == 0 else (k + 5, k + 6, k + 1, k))
        corners = np.array(corners)
        spot = np.column_stack((corners[:, 2] / 200, low + np.clip(0.5 + corners[:, 1] / 90, 0, 1) * tall / 200))
        p.add(corners, faces, [spot[list(f)] for f in faces], shade=np.full(len(corners), 0.5), burn=np.array(hot))

    z = np.linspace(-6, 214, 15)
    y = np.cumsum(np.where(np.arange(15) % 2, 1, -1) * rng.uniform(3, 11, 15))
    y = y - np.linspace(y[0], y[-1], 15) - 2
    wide = 15 * np.sin(np.pi * np.linspace(0.14, 1, 15)) ** 0.8 * rng.uniform(0.7, 1.2, 15) + 0.4
    rent(np.column_stack((3 * np.sin(z / 40), y, z)), wide)
    # THINNER RENTS leave it to both sides, up and down.
    for k, (sign, rise, long) in ((4, (1, 0.7, 34)), (7, (-1, 0.9, 40)), (9, (1, 1.1, 30)), (11, (-1, 0.5, 24))):
        s = np.linspace(0, 1, 5)
        side = y[k] + sign * (wide[k] * 0.5 + long * s) + 3.0 * np.array((0, 1, -1, 1, 0))
        rent(np.column_stack((np.full(5, 3 * np.sin(z[k] / 40)), side, z[k] + rise * long * s)), 4.2 * (1 - s) + 0.3)
    return p


def scar():
    """The closed cut: two lips of stone pressed together over the floor, cold, with ash on them."""
    rock = Rock((-46, -118, -8), (46, 118, 34), 1.9, 92)
    rng = np.random.default_rng(92)
    for k, y in enumerate(np.linspace(-92, 92, 8)):
        side = (-1) ** k
        block = Block((side * 9 + rng.uniform(-4, 4), y, 2), (rng.uniform(30, 44), rng.uniform(34, 48), rng.uniform(17, 27)), UP, rng.uniform(-30, 30), (0.7, 0.8), 5, 930 + k, 0.15)
        block.normals = turn(block.normals, (0, 1, 0), side * rng.uniform(9, 22))
        rock.add(block)
    rock.crack(Crack((0, 0, 10), (1, 0.05, 0.1), 5, 124, 13, 94, 10))
    return Dark(940).stone(rock, 1300, heat=0.0)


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


def basket():
    p = Dark(950)
    for a, far, knee in LEGS:
        a = np.radians(a)
        out, side = np.array((np.cos(a), np.sin(a), 0)), np.array((-np.sin(a), np.cos(a), 0))
        points = [out * far + (0, 0, -4), out * (far - 9) + side * knee * 0.5 + (0, 0, 44), out * 21 + side * knee + (0, 0, 112), out * 13 + (0, 0, 158), BED + out * 24 - (0, 0, 14), BED + out * 34 + side * knee * 0.4 + (0, 0, 34), BED + out * 27 + (0, 0, 70)]
        p.iron(points, (9.5, 9, 8.5, 9, 8, 6.5, 2.0), (8, 8, 7.5, 8, 7, 5.5, 1.6), side, 1.8, 26, 1.0)
        # A BENT PLATE under each foot, driven into the floor.
        p.turned(out * far - (0, 0, 2), UP, [(0, 11), (3.5, 10), (5, 6)], "worn", 7, 0.14)
    p.hoop((1, 0, 134), (0.06, 0.03, 1), 17, 6, 8, 12)
    for up, radius, lean in ((-12, 25, 0.03), (10, 33, -0.05), (32, 36, 0.04)):
        p.hoop(BED + (0, 0, up), (lean, -lean * 0.7, 1), radius, 5, 8, 15)
    for k in range(9):
        a = np.radians(40 * k + p.rng.uniform(-6, 6))
        if min(abs((np.degrees(a) - leg[0] + 180) % 360 - 180) for leg in LEGS) < 15:
            continue
        out = np.array((np.cos(a), np.sin(a), 0))
        tip = p.rng.uniform(40, 58)
        p.iron([BED + out * 10 - (0, 0, 19), BED + out * 25 - (0, 0, 12), BED + out * 34 + (0, 0, 14), BED + out * p.rng.uniform(33, 40) + (0, 0, tip)], (4.5, 4.5, 4.2, 2.4), (3.6, 3.6, 3.4, 2.0), np.cross(UP, out), 1.0, 24, 0.7)
    p.turned(BED - (0, 0, 20), UP, [(0, 12), (2.5, 23), (5, 25)], "iron", 12, 0.04)
    p.chain([BED + (30, 16, 8), (46, 22, 176), (40, 20, 122)], 15, 1.8, bends=5)
    return p


def coal():
    """The heap in it: black while nobody has lit it, burning by the same number that lights everything Demonic."""
    p = Dark(960)
    p.embers((0, 0, 0), 28, 17, 14, 0)
    for _ in range(15):
        a, r = p.rng.uniform(0, 2 * np.pi), 24 * p.rng.uniform(0, 1) ** 0.6
        p.coal((np.cos(a) * r, np.sin(a) * r, 17 - 0.42 * r), p.rng.uniform(4.5, 9), p.rng.uniform(0.35, 1.0))
    return p


def beacon():
    return {"basket": (basket(), NOWHERE, NOWHERE), "coal": (coal(), BED - (0, 0, 14), NOWHERE)}


BEACON = {"unlit": (beacon, 0.0), "lit": (beacon, 1.0)}


# the Blood Gates -------------------------------------------------------------------------------------------------------------

#: One wing is so wide (along y) and so long (along x). It turns about its outer edge.
WING, LONG = 196.0, 392.0
#: How high the blood stands over a wing's plate: in an empty groove it lies under the plate and nobody sees it.
EMPTY, HALF_WAY, BRIMFUL = -6.0, 3.0, 6.5


def plate(p, x0, x1, y0, y1, z, thick, seed, surface="iron"):
    """A forged plate with dents and uneven edges. It lies flat, its upper side at about `z`."""
    rng = np.random.default_rng(seed)
    n, m = max(2, round((x1 - x0) / 48) + 1), max(2, round((y1 - y0) / 48) + 1)
    a, b = np.meshgrid(np.linspace(x0, x1, n), np.linspace(y0, y1, m), indexing="ij")
    inside = np.zeros(a.shape, bool)
    inside[1:-1, 1:-1] = True
    a, b = a + rng.uniform(-2.2, 2.2, a.shape), b + rng.uniform(-2.2, 2.2, a.shape)
    up = np.stack((a, b, z + rng.uniform(-1.6, 1.2, a.shape) - 1.0 * inside), -1).reshape(-1, 3)
    rim = [i * m for i in range(n)] + [(n - 1) * m + j for j in range(1, m)] + [i * m + m - 1 for i in range(n - 2, -1, -1)] + [j for j in range(m - 2, 0, -1)]
    faces = [(i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1) for i in range(n - 1) for j in range(m - 1)]
    shade = np.full(len(up), rng.uniform(0.25, 0.7))
    p.add(up, faces, [p.flat(up[list(f)], surface) for f in faces], shade=shade)
    edge = np.vstack((up[rim], up[rim] - (0, 0, thick)))
    many = len(rim)
    sides = [(k + many, (k + 1) % many + many, (k + 1) % many, k) for k in range(many)]
    p.add(edge, sides, [p.flat(edge[list(f)], surface) for f in sides], wear=np.full(many, 0.7), shade=np.full(2 * many, 0.4))


#: The groove runs from the hinge side to the middle in crooked arms, like the veins of a leaf; each is a way over the wing.
GROOVES = (((-150, 38), (-118, 92), (-62, 128), (-10, 176)), ((-20, 26), (-6, 84), (-10, 176)), ((138, 44), (96, 86), (52, 132), (-10, 176)), ((-94, 24), (-100, 60), (-118, 92)), ((66, 30), (84, 58), (96, 86)))


def wing(seed):
    """One half of a cellar door of black iron: its zero is its hinge, it reaches toward +y, and stands open when it is turned about x."""
    p, rng = Dark(seed), np.random.default_rng(seed)
    cuts_x, cuts_y = (-LONG / 2, -LONG / 2 + 124, 62, LONG / 2), (0, 104, WING)
    for i in range(3):
        for j in range(2):
            plate(p, cuts_x[i] + 1.5, cuts_x[i + 1] - 1.5, cuts_y[j] + 1.5, cuts_y[j + 1] - 1.5, 17 + rng.uniform(-1.5, 1.5), 9, seed * 7 + 3 * j + i)
    # THE GROOVES are two raised lips, bright where the blood has never lain.
    for way in GROOVES:
        way = np.array(way, float)
        side = np.array([unit(np.array((-(b - a)[1], (b - a)[0], 0))) for a, b in zip(way[:-1], way[1:], strict=True)])
        side = np.vstack((side, side[-1:]))
        for sign in (-1, 1):
            lip = np.column_stack((way, np.full(len(way), 19.0))) + sign * side * 7.5
            p.iron(lip, 3.6, 7.5, UP, 0.8, 60, 0.6)
    # A HEAVY FRAME and two ribs, a row of bolts, the hinges and a ring to lift it by.
    for a, b in (((-196, 5), (196, 5)), ((-196, 190), (196, 190)), ((-191, 5), (-191, 190)), ((191, 5), (191, 190))):
        p.iron([(*a, 19), (*b, 19)], 12, 11, UP, 1.6, 60, 1.0)
    for x in (-150, -52, 60, 146):
        p.iron([(x, -8, 12), (x + 3, 14, 24), (x, 52, 21)], (17, 17, 9), 4.5, UP, 0.8, 24, 0.7)
        p.turned((x - 13, -3, 10), AHEAD, [(0, 6.5), (26, 6.2)], "worn", 7, 0.05)
    for x in np.linspace(-172, 172, 8):
        for y in (5, 190):
            p.rivet((x + rng.uniform(-5, 5), y, 24.5), UP, 3.6, 5)
    p.ring((rng.uniform(28, 44), 160, 25), (0.2, 0.3, 1), 13, 2.6, 5, 9)
    return p


def blood_in_grooves():
    """What fills them: one flat thread for each arm. It rises with every death; its zero is the wing's."""
    p = Dark(990)
    low, tall = p.strip(WET)
    for way in GROOVES:
        way = np.array(way, float)
        steps = np.concatenate([np.linspace(a, b, 4, endpoint=False) for a, b in zip(way[:-1], way[1:], strict=True)] + [way[-1:]])
        ahead = np.gradient(steps, axis=0)
        side = np.stack([unit(np.array((-a[1], a[0], 0))) for a in ahead])
        middle = np.column_stack((steps, np.full(len(steps), 13.0)))
        corners = np.concatenate([middle + side * k for k in (-6.6, 0, 6.6)])
        corners[len(steps) : 2 * len(steps), 2] += 1.2
        n = len(steps)
        faces = [(j * n + i, j * n + i + 1, (j + 1) * n + i + 1, (j + 1) * n + i) for j in range(2) for i in range(n - 1)]
        p.add(corners, faces, [np.stack(((corners[list(f), 0] + 210) / 200, low + np.minimum(np.abs(corners[list(f), 1] - corners[list(f), 1].min()), tall) / 200), 1) for f in faces], shade=np.full(len(corners), 0.55))
    return p


def bolts(burst=False):
    """The three bolts across the middle that hold the wings shut; burst, each lies in two halves where it was thrown."""
    p = Dark(995)
    for k, (x, turned) in enumerate(((-128, 6), (6, -4), (122, 9))):
        for sign in (-1, 1):
            first = p.piece()
            p.iron([(0, 0, 32), (0, sign * 26, 33), (0, sign * 46, 31)], (15, 14, 12), (9, 9, 7), UP, 1.4, 40, 0.8, "worn")
            p.hoop((0, sign * 31, 30), (0, 1, 0.05), 10, 4, 7, 7)
            p.lay(first, UP, turned)
            p.lay(first, to=(x, 0, 0))
            if burst:
                p.lay(first, UP, 50 * sign + 31 * k, about=(x, 0, 0))
                p.lay(first, to=(sign * (30 + 14 * k) + x * 0.7, sign * (226 + 17 * k), 0))
                p.on_floor(first, 1)
    return p


def gates(level, open_=False):
    def made():
        parts = {}
        for name, sign in (("left", 1), ("right", -1)):
            # THE RIGHT WING is another casting of the same door, turned round.
            at, spun = np.array((0, -sign * WING, 0.0)), 0.0 if sign > 0 else 180.0
            tilt = (118.0 if open_ else 0.0, 0.0, spun)
            parts[f"wing_{name}"] = (wing(970 + (sign < 0)), at, tilt)
            if not open_:
                parts[f"blood_{name}"] = (blood_in_grooves(), at + (0, 0, level), (0.0, 0.0, spun))
        parts["bolts_burst" if open_ else "bolts"] = (bolts(open_), NOWHERE, NOWHERE)
        return parts

    return made


GATES = {"shut": (gates(EMPTY), 1.0), "filling": (gates(HALF_WAY), 1.0), "full": (gates(BRIMFUL), 1.0), "open": (gates(BRIMFUL, True), 0.0)}


# the Infernal Seal -----------------------------------------------------------------------------------------------------------


def pie(inner, outer, low, high, start, stop, count, rng, dents=1.0):
    """The rings of corners of a part of a round plate, for `loft`: four corners at each angle."""
    rings = []
    for a in np.radians(np.linspace(start, stop, count)):
        out = np.array((np.cos(a), np.sin(a), 0))
        one, two = inner + rng.uniform(-dents, dents), outer + rng.uniform(-dents, dents)
        rings.append((out * one + (0, 0, low), out * two + (0, 0, low), out * two + (0, 0, high + rng.uniform(-0.6, 0.6)), out * one + (0, 0, high + rng.uniform(-0.6, 0.6))))
    return np.array(rings)


def seal_bed(p, start, stop, count):
    """The part of the seal that lies on the stairs from one angle to another: an outer ring, a deep bed and the iron cross."""
    rng = p.rng
    p.loft(pie(122, 150, 0, 25, start, stop, count, rng), "iron", "iron", own_sides=True, wear=(0, 0.4, 0.8, 0.8))
    p.loft(pie(20, 124, 0, 7, start, stop, count, rng), "iron", "iron", own_sides=True)
    p.loft(pie(1, 27, 0, 29, start, stop, max(5, count // 2), rng, 0.4), "worn", "worn", own_sides=True, wear=(0, 0.3, 0.8, 0.5))
    for a in np.arange(np.ceil(start / 15) * 15 + 7, stop, 15):
        out = np.array((np.cos(np.radians(a)), np.sin(np.radians(a)), 0))
        p.rivet(out * 136 + (0, 0, 24.5), UP, 4.2, 5)
        if round(a) % 2:
            p.iron([out * 143 + (0, 0, 14), out * 158 + (0, 0, 10), out * 166 + (0, 0, 1)], (12, 10, 4), (9, 7, 3), UP, 1.2, 14, 0.6)


def quarter():
    """What each of the four strong enemies carries: a quarter plate with a raised claw mark that is hot. Its zero is the seal's middle."""
    p = Dark(1010)
    p.loft(pie(31, 118, 8, 21, 6, 84, 8, p.rng, 1.4), "iron", "iron", own_sides=True, wear=(0, 0.6, 0.9, 0.9))
    p.loft(pie(101, 113, 20, 25, 11, 79, 7, p.rng, 0.7), "worn", "worn", own_sides=True, wear=(0, 0.5, 0.8, 0.8))
    for a, b, far in ((22, 32, 96), (43, 46, 99), (66, 58, 94)):
        one, two = (np.array((np.cos(np.radians(k)), np.sin(np.radians(k)), 0)) for k in (a, b))
        first = len(p.faces)
        p.iron([two * 40 + (0, 0, 21), (one + two) / 2 * 66 + (0, 0, 22.5), one * far + (0, 0, 21)], (3, 8.5, 2), (3, 5, 2), UP, 0.8, 16, 0.5, "coal")
        for colour in p.colours[first:]:
            colour[:, 3] = p.rng.uniform(0.05, 0.35)
    return p


def seal(have, split=False):
    def made():
        if split:
            p = Dark(1000)
            for start, to, tilt in ((8, (-9, 13, 3), 5), (188, (12, -15, 0), -4)):
                first = p.piece()
                seal_bed(p, start, start + 180, 17)
                p.lay(first, AHEAD, tilt)
                p.lay(first, to=to)
                p.on_floor(first, 1)
            return {"split": (p, NOWHERE, NOWHERE)}
        p = Dark(1000)
        seal_bed(p, 0, 360, 33)
        for a in (0, 90, 180, 270):
            out = np.array((np.cos(np.radians(a)), np.sin(np.radians(a)), 0))
            p.iron([out * 24 + (0, 0, 15), out * 76 + (0, 0, 15), out * 126 + (0, 0, 15)], (13, 9, 12), 18, UP, 1.8, 34, 0.9)
        return {"bed": (p, NOWHERE, NOWHERE), **{f"quarter{k + 1}": (quarter(), NOWHERE, (0.0, 0.0, 90.0 * k)) for k in range(have)}}

    return made


SEAL = {"empty": (seal(0), 1.0), "two": (seal(2), 1.0), "four": (seal(4), 1.0), "split": (seal(0, True), 0.0)}
