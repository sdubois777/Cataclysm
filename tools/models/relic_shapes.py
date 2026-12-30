"""The three relics of War that lie on a battlefield: a giant's sword in a block, a war drum on crossed poles, a giant's shield against heaped earth.

Lengths are centimetres, z is up, a thing's zero lies on the floor in its middle and its front looks toward +x. After the page of looks the
owner approved on 2026-12-23. Its pictures are `war_things_surfaces.py`. The stone and the heaps of earth are worked out of one lump as the black
stone of the other things is (`demon_parts.py`), and that needs Blender.
Each relic is `whole` until it is used and `broken` afterwards. A small oil lamp stands beside each whole one; its flame is an effect of the game's.
"""

from __future__ import annotations

import numpy as np
from demon_parts import Block, Crack, Dark, Rock
from field import Ball, noise
from wagon_parts import Stack
from war_parts import unit
from war_things_surfaces import EDGE, HIDE_CM, LONG_CM, STRIPS

AHEAD, LEFT, UP = np.eye(3)
NOWHERE = (0.0, 0.0, 0.0)

MOST = 8000


class Relic(Stack):
    strips, sunk = STRIPS, True
    stone, heat_of, light_on = Dark.stone, Dark.heat_of, staticmethod(Dark.light_on)

    def add(self, corners, faces, places, held=None, wear=None, shade=None, burn=None):
        """`burn` is for the black stone's coals (`demon_parts.py`): nothing of War's burns."""
        super().add(corners, faces, places, held, wear, shade)

    @staticmethod
    def strip(surface):
        low, high = STRIPS[surface]
        return low + EDGE, (high - low - 2 * EDGE) * LONG_CM

    def patched(self, first, surface, size=21.0):
        """Every face since `first` wears its picture at its true size.

        A stone's sides and a heap are wider than the strip they wear, and laid on in one piece their picture was drawn out to three times its size and
        blurred. So they are cut into patches about `size` cm wide, each from another place of the strip."""
        corners, rng = np.vstack(self.corners), np.random.default_rng(len(self.faces))
        mine = np.array([self.faces[k][:3] for k in range(first, len(self.faces))])
        a, b, c = (corners[mine[:, k]] for k in range(3))
        middle, away = (a + b + c) / 3, np.cross(b - a, c - a)
        away = away / np.maximum(np.linalg.norm(away, axis=1, keepdims=True), 1e-9)
        # THE PATCHES' HEARTS: places far enough from each other, in the order of chance.
        hearts = []
        for k in rng.permutation(len(mine)):
            if all(((middle[k] - middle[h]) ** 2).sum() + size**2 * (1 - away[k] @ away[h]) > size**2 for h in hearts):
                hearts.append(k)
        cost = ((middle[:, None] - middle[hearts][None]) ** 2).sum(2) + 1.3 * size**2 * (1 - away @ away[hearts].T)
        owner = cost.argmin(1)
        low, tall = self.strip(surface)
        for h in range(len(hearts)):
            faces = np.flatnonzero(owner == h)
            if not len(faces):
                continue
            normal = unit(away[faces].sum(0))
            one = unit(np.cross(normal, rng.normal(size=3)))
            spots = corners[mine[faces]] @ np.column_stack((one, np.cross(normal, one)))
            spots -= spots.reshape(-1, 2).min(0)
            up = spots[..., 1].max()
            spots *= min(1.0, tall / up)
            spots += (rng.uniform(0, LONG_CM), rng.uniform(0, max(tall - up, 0)))
            for f, spot in zip(faces, spots, strict=True):
                self.places[first + f] = spot / LONG_CM + (0, low)

    def lamp(self, at, fallen=False):
        """A clay lamp as large as a fist with a blackened spout. Fallen it lies on its side: its light has gone out."""
        first = self.piece()
        self.turned((0, 0, 0), UP, [(0, 6.5), (2, 9), (6, 10), (9.5, 6.5), (10, 3.2)], "leather", 9, 0.05)
        self.turned((7, 0, 4.5), (1, 0, 0.55), [(0, 3.4), (7, 2.6), (8.5, 1.5)], "leather", 6, 0.05)
        self.rope([(-8, 0, 3), (-14, 0, 6), (-13, 0, 11), (-6, 0, 10)], 1.4, 4, count=6, surface="leather")
        self.lay(first, UP, self.rng.uniform(-30, 30))
        if fallen:
            self.lay(first, AHEAD, 96)
        self.lay(first, to=at)
        if fallen:
            self.lay(first, to=(0, 0, 0.5 - min(c[:, 2].min() for c in self.corners[first:])))

    def heap(self, middle, size, seed, high, most=1100, stones=9, crumbs=14, out_of=None):
        """Loose earth thrown up: a mound that runs out flat, lumps in it, stones of 3 to 8 cm on it and crumbs round its foot.

        `out_of`: (middle, half its size) of what stands in the heap, where no stone may lie."""
        rng = np.random.default_rng(seed)
        middle, size = np.asarray(middle, float), np.asarray(size, float)
        rock = Rock((middle[0] - 1.3 * size[0], middle[1] - 1.3 * size[1], -7), (middle[0] + 1.3 * size[0], middle[1] + 1.3 * size[1], 1.25 * high + 8), 2.6, seed)
        # A MOUND'S FOOT IS FLAT: the round body stands mostly under the floor.
        rock.field.add(Ball(middle - (0, 0, 1.1 * high), (1.18 * size[0], 1.18 * size[1], 2.1 * high)), 0.1)
        for _ in range(16):
            b, far = rng.uniform(0, 2 * np.pi), rng.uniform(0.25, 1.0)
            up = high * max(0.0, 1.05 - far**1.6)
            wide = rng.uniform(0.10, 0.24) * size.mean()
            rock.field.add(Ball(middle + (np.cos(b) * size[0] * far, np.sin(b) * size[1] * far, 0.8 * up), (wide * rng.uniform(0.8, 1.4), wide, min(0.65 * wide, 0.5 * high + 3))), 5.0)
        crumbly = 1.5 * noise(rock.points, 11, seed + 1) + 1.0 * noise(rock.points, 5.5, seed + 2)
        rock.field.d = (rock.field.d + crumbly * min(1.0, high / 14)).astype(np.float32)
        first = len(self.faces)
        self.stone(rock, most, rough=0.55, chips=5, surface="earth", ash=0.3)
        self.patched(first, "earth")
        for k in range(first, len(self.faces)):
            # NOTHING RUBS THE EDGES OF EARTH LIGHT.
            self.colours[k][:, 1] = 0
        laid = 0
        while laid < stones + crumbs:
            b, far = rng.uniform(0, 2 * np.pi), rng.uniform(0.35, 1.02) if laid < stones else rng.uniform(0.85, 1.28)
            at = middle + (np.cos(b) * size[0] * far, np.sin(b) * size[1] * far, 0)
            if out_of is not None and (np.abs(at[:2] - out_of[0]) < out_of[1]).all():
                continue
            top = rock.field.hit((at[0], at[1], 1.25 * high + 6), (0, 0, -1))[0][2] if (np.abs(at[:2] - middle[:2]) < 1.2 * size).all() and self.over(rock, at) else 0.0
            big = rng.uniform(1.7, 4.2) if laid < stones else rng.uniform(0.9, 2.2)
            self.clod((at[0], at[1], max(top, 0.0) + 0.25 * big), big, "stone" if laid < stones else "earth", 0.8)
            laid += 1

    @staticmethod
    def over(rock, at):
        """Whether the heap stands above the floor at this place."""
        return float(rock.field.at(np.array([(at[0], at[1], 0.0)]))[0]) < 0


# the Relic of Fury -----------------------------------------------------------------------------------------------------------

#: The stone it stands in: ONE rough block, and the split that the blade drove into it.
BLOCK = ((0, 0, 27), (98, 92, 66))
SPLIT = Crack((0, 0, 58), (1, 0.10, 0.12), 3.6, 62, 24, 1301, 7, 1.4)


def block():
    rock = Rock((-62, -60, -8), (76, 62, 72), 2.1, 1300)
    rock.add(Block(*BLOCK, UP, 7, (0.84, 0.88), 11, 1310, 0.20), soft=0.3)
    # ITS FOOT is broken off unevenly, and one piece still leans on it.
    rock.add(Block((43, 27, 9), (34, 40, 26), UP, 24, (0.7, 0.75), 7, 1311, 0.24), soft=0.3)
    return rock


#: Where a blow has bitten a piece out of the blade: which edge, how high, how deep, how tall.
NOTCHES = ((1, 157, 2.0, 3.6), (1, 149, 4.2, 6.5), (1, 118, 2.2, 4.0), (1, 85, 4.0, 6.5), (-1, 141, 4.6, 7.0), (-1, 134, 2.0, 3.4), (-1, 103, 3.0, 5.0), (-1, 76, 2.2, 4.0))


def great_blade(p, low, high, torn=(0.0, 0.0)):
    """The sword's blade from one height to another, standing on its point: two flats with a groove between them, notches in both edges.

    `torn`: how far its lower and its upper end run aslant, where it broke."""
    z = {low, high, *np.arange(low + 9, high - 5, 17.0)}
    for _, at, _, tall in NOTCHES:
        z |= {q for q in (at - tall / 2, at - 0.4, at + 0.9, at + tall / 2) if low + 1 < q < high - 1}
    z = np.array(sorted(z))
    z = z[np.append(True, np.diff(z) > 0.45)]
    half = np.interp(z, (40, 78, 176), (17, 23, 28)) / 2
    edges = {}
    for sign in (1, -1):
        bite = np.zeros_like(z)
        for side, at, deep, tall in NOTCHES:
            if side == sign:
                bite = np.maximum(bite, deep * np.clip(1 - np.abs(z - at - 0.2) / (tall / 2), 0, 1) ** 0.8)
        edges[sign] = half - bite - p.rng.uniform(0, 0.25, len(z))
    thick = 2.3 * half / 14
    rings = []
    for q in range(len(z)):
        a, b, h, t = edges[1][q], edges[-1][q], half[q], thick[q]
        across = np.array((a, min(0.60 * h, a - 0.5), 0.24 * h, -0.24 * h, -min(0.60 * h, b - 0.5), -b))
        deep = np.array((0.0, t, 0.62 * t, 0.62 * t, t, 0.0))
        y, x = np.concatenate((across, across[4:0:-1])), np.concatenate((deep, -deep[4:0:-1]))
        lean = torn[0] * (q == 0) + torn[1] * (q == len(z) - 1)
        rings.append(np.column_stack((-x, y, z[q] + lean * y / h + (0 if not lean else p.rng.uniform(-1.2, 1.2, len(y))))))
    p.loft(np.array(rings), "steel", "steel", own_sides=True, wear=(1, 0.15, 0, 0.15, 1, 1, 0.15, 0, 0.15, 1))


def hilt(p):
    """A cross-guard of black iron with hooked ends, a grip bound in leather, a heavy pommel."""
    p.iron([(1, -44, 171), (0, -34, 180), (0, 0, 184), (0, 34, 180), (-1, 45, 188)], (6, 8, 11, 8, 6), (7, 9, 12, 9, 5), AHEAD, 1.6, 14, 0.6)
    p.turned((0, 0, 188), UP, [(0, 4.6), (18, 4.2), (36, 3.7)], "leather", 8, 0.04, ends=False)
    p.coil((0, 0, 190), UP, 30, 4.7, 6, 0.9, 4, 7)
    p.turned((0, 0, 223), UP, [(0, 3.6), (3, 8), (9, 9.2), (14, 6.5), (16, 2.5)], "iron", 9, 0.06)


def fury_whole():
    p = Relic(1101)
    p.stone(block().crack(SPLIT), 2300, rough=1.0, chips=13, heat=0.0, ash=0.5)
    p.patched(0, "stone", 25)
    first = p.piece()
    great_blade(p, 38, 178)
    hilt(p)
    # The whole sword leans a little.
    p.lay(first, AHEAD, -6, about=(0, 0, 50))
    p.lay(first, LEFT, 4, about=(0, 0, 50))
    p.heap((-4, 2, 0), (74, 72), 11, 13, 1100, 17, 16, ((0, 0), (47, 45)))
    p.lamp((70, -50, 2))
    return {"whole": (p, NOWHERE, NOWHERE)}


def fury_broken():
    p = Relic(1102)
    # THE SPLIT HAS GONE THROUGH: the two halves have fallen apart, and the stump of the blade stands in what stayed upright.
    whole = block()
    for sign, most, axis, degrees, to in ((-1, 1300, LEFT, -3, (-5, 0, 0)), (1, 1300, LEFT, 23, (15, 3, -4))):
        first, faces = p.piece(), len(p.faces)
        p.stone(whole.piece((SPLIT, sign)), most, rough=1.0, chips=13, heat=0.0, ash=0.5)
        p.patched(faces, "stone", 25)
        p.lay(first, axis, degrees, about=(20 * sign, 0, 0))
        p.lay(first, to=to)
    first = p.piece()
    great_blade(p, 34, 92, (0, 5))
    p.lay(first, AHEAD, -6, about=(0, 0, 50))
    p.lay(first, LEFT, -5, about=(0, 0, 40))
    p.lay(first, to=(-7, 0, -3))
    # THE REST OF THE BLADE lies beside it with the hilt.
    first = p.piece()
    great_blade(p, 96, 178, (5, 0))
    hilt(p)
    p.lay(first, LEFT, 88)
    p.lay(first, UP, 152)
    p.lay(first, to=(184, 32, 0))
    p.lay(first, to=(0, 0, 1 - min(c[:, 2].min() for c in p.corners[first:])))
    p.heap((-4, 2, 0), (78, 74), 11, 13, 1100, 18, 16, ((4, 0), (54, 46)))
    p.lamp((74, -56, 2), True)
    return {"broken": (p, NOWHERE, NOWHERE)}


# the Relic of Haste ----------------------------------------------------------------------------------------------------------


def hide_at(points):
    """Where places on a drum's skin lie in its picture: once round is the picture's length, and up the strip is how far it is from the middle over the hide."""
    low, tall = Relic.strip("hide")
    r, over = np.hypot(points[:, 1], points[:, 2]), np.abs(np.abs(points[:, 0]) - 35)
    far = np.where((over > 1.0) & (r > 47), 46.5 + over, r)
    return np.column_stack(((np.arctan2(points[:, 2], points[:, 1]) / (2 * np.pi)) % 1, low + np.clip(far / HIDE_CM, 0, 1) * tall / LONG_CM))


def hide(p, rings, inward=False):
    """A skin over rings of corners, each ring once round; the last ring may be one corner. It wears its picture as it was painted, round."""
    corners = np.vstack(rings)
    many, start = len(rings[0]), np.cumsum([0] + [len(one) for one in rings])
    spots, faces, places = hide_at(corners), [], []
    for i in range(len(rings) - 1):
        for j in range(many):
            k = (j + 1) % many
            face = [start[i] + j, start[i] + k] + ([start[i + 1] + k, start[i + 1] + j] if len(rings[i + 1]) > 1 else [start[i + 1]])
            spot = spots[face].copy()
            # THE LAST PIECE of a round meets the picture's other end, and the middle has no side of its own.
            spot[1 if len(face) == 3 else [1, 2], 0] += float(k == 0)
            if len(face) == 3:
                spot[2, 0] = (spot[0, 0] + spot[1, 0]) / 2
            faces.append(tuple(face[::-1] if inward else face))
            places.append(spot[::-1] if inward else spot)
    r = np.hypot(corners[:, 1], corners[:, 2])
    p.add(corners, faces, places, shade=np.clip(0.62 - 0.35 * (r > 44), 0, 1))


def drum(p, torn=False):
    """A barrel of a drum, its axis along x and its middle at zero: oak staves, two iron hoops, rope laced from skin to skin, a hide over each end."""
    p.turned((-34, 0, 0), AHEAD, [(0, 46), (12, 51), (34, 54), (56, 51), (68, 46)], "oak", 18, 0.012, ends=False)
    for x in (-28, 26):
        p.hoop((x, 0, 0), AHEAD, 50.5, 3, 5, 18)
    many = 36
    a = np.arange(many) / many * 2 * np.pi

    def ring(x, r):
        r = np.broadcast_to(r, many)
        return np.column_stack((np.broadcast_to(x, many), np.cos(a) * r, np.sin(a) * r))

    for sign in (-1, 1):
        rng = np.random.default_rng(1130 + sign)
        p.rope(ring(sign * 33.6, 48.4), 1.9, 5, closed=True)
        # THE HIDE IS DRAWN OVER THE RIM, and its hem hangs ragged behind the rope.
        hem = [ring(sign * (28.6 + rng.uniform(-1.6, 1.4, many)), 50.4), ring(sign * 34.2, 47.6 + rng.uniform(-0.2, 0.2, many)), ring(sign * 35.2, 45.8)]
        # CREASES at the rim: every other corner lies a little deeper.
        hem.append(ring(sign * (34.9 - 0.55 * (np.arange(many) % 2) * rng.uniform(0.4, 1.3, many)), 39.5))
        if torn and sign > 0:
            # THE SKIN IS TORN: what is left of it round the rim, and flaps that hang inward from it.
            edge = 33 + 5 * np.sin(3 * a + 1) + rng.uniform(-3.5, 3.0, many)
            hem.append(ring(sign * (34.4 - rng.uniform(0, 1.6, many)), edge))
            hide(p, hem)
            hide(p, hem, True)
            for k in (2, 9, 14, 21, 27, 32):
                three = hem[-1][[k, (k + 1) % many, (k + 2) % many, (k + 3) % many]]
                fall = three[1:3] * (1, rng.uniform(0.45, 0.6), rng.uniform(0.45, 0.6)) - (rng.uniform(8, 13), 0, 0)
                tip = three.mean(0) * (1, 0.30, 0.30) - (rng.uniform(16, 26), 0, 0)
                flap = np.vstack((three, fall, tip))
                shapes = [(0, 1, 4), (1, 2, 5, 4), (2, 3, 5), (4, 5, 6)]
                spots = hide_at(flap * (0, 1, 1) + (35, 0, 0))
                spots[:, 0] = spots[0, 0] + (spots[:, 0] - spots[0, 0] + 0.5) % 1 - 0.5
                p.add(flap, shapes, [spots[list(f)] for f in shapes], shade=np.full(7, 0.4))
                p.add(flap, [f[::-1] for f in shapes], [spots[list(f[::-1])] for f in shapes], shade=np.full(7, 0.2))
            continue
        hem += [ring(sign * 34.7, 24.0), ring(sign * 34.1, 10.0), np.array([(sign * 33.9, 0, 0)])]
        hide(p, hem, sign < 0)
    b = np.arange(18) / 18 * 2 * np.pi
    for k in range(18):
        one, two = b[k], b[(k + 1) % 18]
        ends = [(31 * s, np.cos(q) * 51, np.sin(q) * 51) for s, q in ((-1, one), (0, (one + two) / 2), (1, two))]
        ends[1] = (0, ends[1][1] * 1.09, ends[1][2] * 1.09)
        p.rope(np.array(ends) if k % 2 else np.array(ends) * (-1, 1, 1), 1.1, 3, count=3)


def haste_whole():
    p = Relic(1111)
    first = p.piece()
    drum(p)
    p.lay(first, LEFT, -14)
    p.lay(first, to=(0, 0, 92))
    # TWO PAIRS OF CROSSED POLES carry it, tied where they cross.
    for x, off in ((-24, 3), (25, -4)):
        for sign in (-1, 1):
            p.beam([(x + 3 * sign, sign * 62, -3), (x - 2 * sign, -sign * (54 + off), 148 + off * sign)], (8, 6), (8, 6), cut=1.6, every=60, chips=0.5)
        p.coil((x, -7, 66), LEFT, 12, 9, 4, 1.6, 4, 7)
    p.iron([(-30, 4, 30), (30, -3, 31)], 5, 5, UP, 1.0, 30, 0.4)
    for sign in (-1, 1):
        # THE STICKS hang from the frame, their heads wrapped in leather.
        p.beam([(34, sign * 38, 116), (39, sign * 42, 72)], (3.4, 3.0), (3.4, 3.0), cut=0.8, every=40)
        p.turned((39.2, sign * 42.2, 74), (0.1, 0.1 * sign, -1), [(0, 3), (3, 6), (9, 6), (12, 3)], "leather", 7, 0.05)
    p.lamp((58, 40, 0))
    return {"whole": (p, NOWHERE, NOWHERE)}


def haste_broken():
    p = Relic(1112)
    first = p.piece()
    drum(p, True)
    p.lay(first, AHEAD, 40)
    p.lay(first, LEFT, -21)
    p.lay(first, UP, 24)
    p.lay(first, to=(6, -6, 0))
    p.lay(first, to=(0, 0, -2 - min(c[:, 2].min() for c in p.corners[first:])))
    for (x, y), spun, long, up in (((44, 62), 14, 150, 2), ((-62, 34), 71, 158, 2), ((66, -40), 108, 88, 3), ((-34, -78), -8, 146, 2), ((92, -8), 52, 62, 3)):
        way = np.array((np.cos(np.radians(spun)), np.sin(np.radians(spun)), 0)) * long / 2
        a, b = np.array((x, y, up + 2.0)) - way, np.array((x, y, up + 3.5)) + way
        p.beam([a, b], (8, 6), (8, 6), cut=1.6, every=60, chips=0.6)
    p.lamp((70, 34, 0), True)
    return {"broken": (p, NOWHERE, NOWHERE)}


# the Relic of the Bulwark ----------------------------------------------------------------------------------------------------


#: The shield's planks: where each stands across it, and its lower and upper end. A shield for one of three times a man's size.
PLANKS = ((-66, -78, 74), (-40, -98, 96), (-13, -108, 104), (14, -110, 107), (41, -99, 95), (67, -80, 76))


def shield_iron(p, x=6.0):
    p.turned((x - 2, 0, 4), AHEAD, [(0, 25), (3, 24), (10, 17), (16, 7), (17, 2)], "iron", 12, 0.05)
    for z in (-52, 58):
        p.iron([(x, -78, z), (x + 1.5, 0, z + 2), (x, 79, z - 1)], 11, 2.4, UP, 0.5, 24, 0.5)
        for y in (-66, -40, -13, 14, 41, 67):
            p.rivet((x + 1.6, y, z + 0.5), AHEAD, 2.6, 5)


def bulwark_whole():
    p = Relic(1121)
    first = p.piece()
    for y, low, high in PLANKS:
        p.board((0, y, low), (0, y + p.rng.uniform(-1, 1), high), 26, 7, AHEAD, bow=1.2, rows=4)
    shield_iron(p)
    # THE RIM, of iron in pieces, one of them gone.
    outline = np.array([(3, y, high + 1) for y, _, high in PLANKS] + [(3, 82, 60), (3, 83, -60)] + [(3, y, low - 1) for y, low, _ in PLANKS[::-1]] + [(3, -81, -60), (3, -80, 58), (3, -66, 75)], float)
    for part in (outline[:5], outline[4:8], outline[7:12], outline[14:]):
        p.iron(part, 9, 5, AHEAD, 1.0, 30, 0.6)
    p.lay(first, LEFT, -17)
    p.lay(first, UP, 4)
    p.lay(first, to=(8, 0, 104))
    p.heap((-34, 0, 0), (58, 84), 31, 60, 1300, 14, 10, ((20, 0), (22, 90)))
    p.heap((24, 4, 0), (42, 82), 32, 13, 700, 12, 10, ((2, 0), (12, 90)))
    p.lamp((62, -48, 2))
    return {"whole": (p, NOWHERE, NOWHERE)}


def bulwark_broken():
    p = Relic(1122)
    p.heap((-46, 0, 0), (54, 84), 31, 48, 1300, 20, 14)
    # ON ITS BACK: planks side by side on the floor, sprung apart, two of them broken through.
    for k, (y, low, high) in enumerate(PLANKS):
        parts = [(low, high)] if k not in (1, 3, 4) else [(low, low + 92), (low + 102, high)]
        for n, (a, b) in enumerate(parts):
            first = p.piece()
            torn = (0.0, 0.0) if len(parts) == 1 else ((0.0, 15.0) if n == 0 else (15.0, 0.0))
            p.board((a, 0, 0), (b, 0, 0), 26, 7, UP, torn, 1.2, 3)
            p.lay(first, UP, p.rng.uniform(-9, 9))
            p.lay(first, AHEAD, p.rng.uniform(-5, 5))
            p.lay(first, to=(72 + n * p.rng.uniform(4, 15), y * 1.14 + p.rng.uniform(-4, 4), 5 + 2.4 * (k % 2)))
    first = p.piece()
    shield_iron(p, 0)
    p.lay(first, LEFT, -90)
    p.lay(first, UP, 11)
    p.lay(first, to=(76, 4, 11.5))
    p.lamp((34, -112, 0), True)
    return {"broken": (p, NOWHERE, NOWHERE)}


FURY = {"whole": (fury_whole, 0.0), "broken": (fury_broken, 0.0)}
HASTE = {"whole": (haste_whole, 0.0), "broken": (haste_broken, 0.0)}
BULWARK = {"whole": (bulwark_whole, 0.0), "broken": (bulwark_broken, 0.0)}
