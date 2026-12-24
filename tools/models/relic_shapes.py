"""The three relics of War that lie on a battlefield: a giant's sword in a block, a war drum on crossed poles, a giant's shield against heaped earth.

Lengths are centimetres, z is up, a thing's zero lies on the floor in its middle and its front looks toward +x. After the page of looks the
owner approved on 2026-12-23. All of it is numbers in War's pictures (`war_things_surfaces.py`), so no part needs Blender.
Each relic is `whole` until it is used and `broken` afterwards. A small oil lamp stands beside each whole one; its flame is an effect of the game's.
"""

from __future__ import annotations

import numpy as np
from wagon_parts import Stack
from war_surfaces import EDGE, LONG_CM
from war_things_surfaces import STRIPS

AHEAD, LEFT, UP = np.eye(3)
NOWHERE = (0.0, 0.0, 0.0)

MOST = 8000
#: What the drum is covered with: the name of a strip in War's pictures.
SKIN = "linen"


class Relic(Stack):
    @staticmethod
    def strip(surface):
        low, high = STRIPS[surface]
        return low + EDGE, (high - low - 2 * EDGE) * LONG_CM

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

    def heap(self, middle, size, seed, high, lumps=10, around=15):
        """Trodden earth: a low mound with clods on it."""
        rng = np.random.default_rng(seed)
        a = np.arange(around) / around * 2 * np.pi
        rings = []
        for share, up in ((1.0, -1.5), (0.86, 0.22), (0.62, 0.62), (0.34, 0.92), (0.10, 1.0)):
            r = share * (1 + rng.uniform(-0.11, 0.11, around))
            rings.append(np.column_stack((np.cos(a) * size[0] * r, np.sin(a) * size[1] * r, np.where(share == 1, -1.5, high * up * (1 + rng.uniform(-0.18, 0.18, around))))) + middle)
        self.loft(np.array(rings), "earth", "earth", seen_from=UP)
        for _ in range(lumps):
            b, r = rng.uniform(0, 2 * np.pi), rng.uniform(0.5, 1.12)
            self.clod(np.asarray(middle) + (np.cos(b) * size[0] * r, np.sin(b) * size[1] * r, max(0.5, high * (1.02 - r))), rng.uniform(4, 11), "earth")


# the Relic of Fury -----------------------------------------------------------------------------------------------------------


def block(p, cracked=False):
    """The stone it stands in: three courses of rough blocks. `cracked`: two have slid off."""
    courses = (((0, 0, 14), (92, 104, 30), 4), ((-3, 2, 40), (72, 80, 26), -7), ((2, -2, 62), (50, 56, 22), 9))
    for k, (at, size, spun) in enumerate(courses):
        half = np.array(size) / 2
        cut = 7.0
        outline = np.array(((-1, -1), (1, -1), (1, 1), (-1, 1)), float)
        rings = []
        for z, share in ((-1, 0.97), (-0.65, 1.02), (0.55, 1.0), (1, 0.90)):
            ring = []
            for q, (sx, sy) in enumerate(outline):
                for dx, dy in ((1, 0), (0, 1)) if q % 2 else ((0, 1), (1, 0)):
                    ring.append((sx * (half[0] * share - dx * cut), sy * (half[1] * share - dy * cut), z * half[2]))
            rings.append(np.array(ring) + p.rng.uniform(-2.2, 2.2, (8, 3)))
        first = p.piece()
        p.loft(np.array(rings), "stone", "stone", seen_from=UP)
        p.lay(first, UP, spun)
        if cracked and k:
            p.lay(first, LEFT, (0, 17, -34)[k])
            p.lay(first, to=((0, 0, 0), (22, -34, -7), (64, 46, -40))[k])
        p.lay(first, to=at)


def great_blade(p, low, high, turn_=0.0):
    """The sword's blade from one height to another, standing on its point: as wide as a hand is long, both edges notched."""
    z = np.linspace(low, high, max(3, round((high - low) / 26) + 1))
    wide = np.interp(z, (40, 78, 176), (17, 23, 28))
    p.blade(np.column_stack((0 * z, 0 * z, z)), wide, 3.6, (0, 1, 0), count=max(5, round((high - low) / 13)), both=True, nicks=0.13)


def hilt(p):
    """A cross-guard of black iron with hooked ends, a grip bound in leather, a heavy pommel."""
    p.iron([(1, -44, 171), (0, -34, 180), (0, 0, 184), (0, 34, 180), (-1, 45, 188)], (6, 8, 11, 8, 6), (7, 9, 12, 9, 5), AHEAD, 1.6, 14, 0.6)
    p.turned((0, 0, 188), UP, [(0, 4.6), (18, 4.2), (36, 3.7)], "leather", 8, 0.04, ends=False)
    p.coil((0, 0, 190), UP, 30, 4.7, 6, 0.9, 4, 7)
    p.turned((0, 0, 223), UP, [(0, 3.6), (3, 8), (9, 9.2), (14, 6.5), (16, 2.5)], "iron", 9, 0.06)


def fury_whole():
    p = Relic(1101)
    block(p)
    first = p.piece()
    great_blade(p, 44, 178)
    hilt(p)
    # A RAG of blue-grey cloth is tied to the guard, and the whole sword leans a little.
    p.lay(first, AHEAD, -6, about=(0, 0, 50))
    p.lay(first, LEFT, 4, about=(0, 0, 50))
    p.heap((-6, 4, 0), (76, 84), 11, 9, 9)
    p.lamp((60, -46, 5))
    return {"whole": (p, NOWHERE, NOWHERE)}


def fury_broken():
    p = Relic(1102)
    block(p, True)
    first = p.piece()
    great_blade(p, 44, 92)
    p.lay(first, AHEAD, -6, about=(0, 0, 50))
    p.lay(first, to=(8, -10, -8))
    # THE REST OF THE BLADE lies beside it with the hilt, and a splinter of it apart.
    first = p.piece()
    great_blade(p, 96, 178)
    hilt(p)
    p.lay(first, LEFT, 88)
    p.lay(first, UP, 152)
    p.lay(first, to=(176, 26, 0))
    p.lay(first, to=(0, 0, 1 - min(c[:, 2].min() for c in p.corners[first:])))
    p.heap((-6, 4, 0), (76, 84), 11, 9, 12)
    p.lamp((66, -52, 5), True)
    return {"broken": (p, NOWHERE, NOWHERE)}


# the Relic of Haste ----------------------------------------------------------------------------------------------------------


def drum(p, torn=False):
    """A barrel of a drum, its axis along x and its middle at zero: oak staves, two iron hoops, rope laced from skin to skin."""
    p.turned((-34, 0, 0), AHEAD, [(0, 46), (12, 51), (34, 54), (56, 51), (68, 46)], "oak", 18, 0.012, ends=False)
    for x in (-28, 26):
        p.hoop((x, 0, 0), AHEAD, 50.5, 3, 5, 18)
    a = np.arange(18) / 18 * 2 * np.pi
    for sign in (-1, 1):
        rim = np.column_stack((np.full(18, sign * 35.0), np.cos(a) * 46.5, np.sin(a) * 46.5))
        p.rope(rim, 2.4, 5, closed=True)
        if torn and sign > 0:
            # THE SKIN IS TORN: flaps that hang inward from the rim, a hole between them.
            for k in range(0, 18, 2):
                one, two, tip = rim[k], rim[(k + 2) % 18], (rim[k] + rim[(k + 2) % 18]) / 2 * p.rng.uniform(0.35, 0.72) - (p.rng.uniform(4, 16), 0, 0)
                tip[0] = 34 - p.rng.uniform(3, 15)
                p.add(np.array((one, two, tip, tip - (0.6, 0, 0))), [(0, 1, 2), (1, 0, 3)], [p.flat(np.array((one, two, tip)), "leather")] * 2)
            continue
        dish = np.vstack((rim * (1, 0.99, 0.99), rim * (1, 0.5, 0.5) - (sign * 1.2, 0, 0), [(sign * 33.4, 0, 0)]))
        faces = [(k, (k + 1) % 18, 18 + (k + 1) % 18, 18 + k) for k in range(18)] + [(18 + k, 18 + (k + 1) % 18, 36) for k in range(18)]
        faces = faces if sign > 0 else [f[::-1] for f in faces]
        plan = np.column_stack((dish[:, 1] + 50, (dish[:, 2] + 50)))
        low, tall = p.strip(SKIN)
        spots = np.column_stack((plan[:, 0] / 200, low + plan[:, 1] / 100 * tall / 200))
        p.add(dish, faces, [spots[list(f)] for f in faces], shade=np.concatenate((np.full(18, 0.55), np.full(18, 1.6), (2.0,))))
    for k in range(18):
        b, c = a[k], a[(k + 1) % 18]
        ends = [(33 * s, np.cos(q) * 50, np.sin(q) * 50) for s, q in ((-1, b), (0, (b + c) / 2), (1, c))]
        ends[1] = (0, ends[1][1] * 1.11, ends[1][2] * 1.11)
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
    p.iron([(-30, 4, 30), (30, -3, 31)], 5, 5, UP, 1.0, 30, 0.4, "rust")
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
    p.heap((-34, 0, 0), (62, 88), 31, 62, 9)
    p.heap((22, 4, 0), (40, 84), 32, 13, 9)
    p.lamp((62, -48, 2))
    return {"whole": (p, NOWHERE, NOWHERE)}


def bulwark_broken():
    p = Relic(1122)
    p.heap((-46, 0, 0), (56, 88), 31, 50, 10)
    # ON ITS FACE: planks side by side on the floor, sprung apart, two of them broken through.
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
    p.lay(first, LEFT, 90)
    p.lay(first, UP, 11)
    p.lay(first, to=(76, 4, 14))
    p.lamp((34, -112, 0), True)
    return {"broken": (p, NOWHERE, NOWHERE)}


FURY = {"whole": (fury_whole, 0.0), "broken": (fury_broken, 0.0)}
HASTE = {"whole": (haste_whole, 0.0), "broken": (haste_broken, 0.0)}
BULWARK = {"whole": (bulwark_whole, 0.0), "broken": (bulwark_broken, 0.0)}
