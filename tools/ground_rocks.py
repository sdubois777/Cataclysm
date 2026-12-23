"""The shape of the Warhammer's broken rocks, in plain Python: the editor builds them, and a check outside it can look at them too.

A rock is one metre high and its foot about 50 cm across. It is what is left between broken faces that lean any way, steps in where a
layer ends, and is roughened, so that no face is smooth and no edge straight. THE FIRST ONES had flat faces of half a metre and looked like cut
stones (the coordinating session, 2026-12-23).
"""
from __future__ import annotations

import math
import random

AROUND, UP = 40, 34
#: Two faces that meet at more than this keep a hard edge between them.
HARD = math.cos(math.radians(30))


def _noise(seed: int):
    """A smooth random value from -1 to 1 at any place."""
    def corner(x, y, z):
        return random.Random(x * 73856093 ^ y * 19349663 ^ z * 83492791 ^ seed).uniform(-1, 1)
    kept: dict = {}

    def at(x, y, z):
        i, j, k = math.floor(x), math.floor(y), math.floor(z)
        a, b, c = (t * t * (3 - 2 * t) for t in (x - i, y - j, z - k))
        total = 0.0
        for n in range(8):
            u, v, w = n & 1, n >> 1 & 1, n >> 2
            key = (i + u, j + v, k + w)
            if key not in kept:
                kept[key] = corner(*key)
            total += kept[key] * (a if u else 1 - a) * (b if v else 1 - b) * (c if w else 1 - c)
        return total
    return at


def points(seed: int, sides: int) -> list[list[tuple[float, float, float]]]:
    """Its rings of corners from the foot to the top, in centimetres."""
    lot, rough = random.Random(seed), _noise(seed)
    # WHAT IS LEFT BETWEEN BROKEN FACES THAT LEAN ANY WAY: `sides` of them round the foot, and twice as many higher up.
    planes = []
    for i in range(sides * 3):
        turn = (i + lot.uniform(-0.35, 0.35)) / sides * math.tau + (i // sides) * 0.9
        lean = lot.uniform(-0.1, 0.16) if i < sides else lot.uniform(0.12, 0.5) if i < 2 * sides else lot.uniform(0.05, 0.3)
        # HOW FAR IT LIES from the middle line at a height of its own.
        far, at = (lot.uniform(20, 27), 0.0) if i < sides else (
            lot.uniform(13, 21), lot.uniform(75, 95)) if i < 2 * sides else (
            lot.uniform(18, 25), lot.uniform(20, 50))
        planes.append((turn, lean, far + lean * at))
    lean, slant, way = (lot.uniform(-10, 10), lot.uniform(-10, 10)), lot.uniform(8, 17), lot.random() * math.tau
    # A STEP IN where a layer ends, on a part of the way round.
    steps = [(lot.uniform(15, 80), lot.random() * math.tau, lot.uniform(0.7, 1.6), lot.uniform(1.5, 4.0)) for _ in range(5)]
    rings = []
    for row in range(UP + 1):
        high = -0.35 + 1.35 * row / UP
        ring = []
        for step in range(AROUND):
            angle = step / AROUND * math.tau
            z = high * 100
            radius = min((far - tilt * max(z, 0.0)) / math.cos(angle - turn) for turn, tilt, far in planes if math.cos(angle - turn) > 0.25)
            for at, middle, width, deep in steps:
                beside = abs(math.atan2(math.sin(angle - middle), math.cos(angle - middle)))
                if beside < width and z > at + 5 * rough(angle * 2 + 9, at, 1):
                    radius -= deep
            x, y = math.cos(angle), math.sin(angle)
            radius = max(radius, 9.0)
            place = (x * radius / 11 + 5, y * radius / 11 + 5, z / 11 + 5)
            radius += 1.3 * rough(*place) + 1.0 * rough(*(2.3 * one for one in place)) + 0.7 * rough(*(4.9 * one for one in place))
            z += 1.6 * rough(place[0] + 31, place[1], place[2]) + slant * math.cos(angle - way) * max(0.0, high - 0.5) / 0.5
            ring.append((radius * x + lean[0] * max(high, 0), radius * y + lean[1] * max(high, 0), z))
        rings.append(ring)
    return rings


def faces(seed: int, sides: int) -> list[tuple[tuple[tuple[float, float, float], tuple[float, float], int], ...]]:
    """Its triangles, outward, each corner as (place, its place on the picture, the number of the vertex it shares with its neighbours)."""
    rings = points(seed, sides)
    top = tuple(sum(one[i] for one in rings[-1]) / AROUND for i in range(3))
    top = (top[0], top[1], top[2] + 1.5)
    places = {(row, step): place for row, ring in enumerate(rings) for step, place in enumerate(ring)} | {"top": top}
    made = []
    for row in range(UP):
        for step in range(AROUND):
            a, b, c, d = (row, step), (row, step + 1), (row + 1, step + 1), (row + 1, step)
            made += [(a, b, c), (a, c, d)] if (row + step) % 2 else [(a, b, d), (b, c, d)]
    made += [((UP, step), (UP, step + 1), "top") for step in range(AROUND)]

    def name(corner):
        return corner if corner == "top" else (corner[0], corner[1] % AROUND)

    def normal(face):
        p, q, r = (places[name(one)] for one in face)
        u, v = [q[i] - p[i] for i in range(3)], [r[i] - p[i] for i in range(3)]
        n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        size = math.sqrt(sum(one * one for one in n)) or 1.0
        return tuple(one / size for one in n)

    normals = [normal(face) for face in made]
    # EVERY VERTEX IS SHARED ONLY BY FACES THAT LIE NEARLY LEVEL WITH EACH OTHER: the engine then keeps the edge between the others hard.
    groups: dict = {}
    numbered = []
    count = 0
    for face, its in zip(made, normals, strict=True):
        corners = []
        for corner in face:
            known = groups.setdefault(name(corner), [])
            found = next((number for theirs, number in known if sum(a * b for a, b in zip(its, theirs, strict=True)) > HARD), None)
            if found is None:
                found, count = count, count + 1
                known.append((its, found))
            place = places[name(corner)]
            across = (face[0][1] + 0.5) / AROUND if corner == "top" else corner[1] / AROUND
            corners.append((place, (across, max(place[2], 0.0) / 100.0), found))
        numbered.append(tuple(corners))
    return numbered
