"""The chapel of the Void's town as pieces that a plan sets together in any size, and the set of pictures they share (`chapel_*.png`, 2048).

    blender --background --factory-startup --python void_piece_chapel.py -- <folder>     takes the pictures
    python void_piece_chapel.py                                                          names, triangles, sizes

A wall is 74 cm thick and built as the approved picture's (`void_town.Town.chapel`): two faces of large stones in the same courses, and where it has
broken, whole stones end it. EVERY LENGTH IS 4 m with its middle at the origin and its run along x; its courses and the stones that cross its ends are
the same in all pieces, so any two join, also when one is turned by half a turn. Heights at an end are 455 cm (tall) or 50 cm (low).
Lengths are centimetres; the front looks toward -y.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_piece_atlas as houses  # noqa: E402
import void_piece_house as light  # noqa: E402
import void_piece_take as taking  # noqa: E402
from field import noise, shards  # noqa: E402
from void_piece_atlas import WIDE, _blocks, _sheet, _stack  # noqa: E402
from void_piece_house import Body, box, turns  # noqa: E402
from void_town_parts import Heap, Opening, rocks  # noqa: E402

THICK, FOOT, TALL, LOW = 74.0, -14.0, 455.0, 50.0
OUT = THICK / 2 + 1.5
HIGH = 480.0
CELL, CELLS = (WIDE / 6, 40.0), (6, 4)
FLUTE = WIDE / 26
#: The slabs' cells: left, width.
SLABS = ((0.0, 220.0), (220.0, 100.0), (320.0, 80.0))
PANELS = _stack(4.8, (("wall_a", HIGH), ("dressed", 160.0), ("core", 70.0), ("broken", 72.0)))
PANELS |= _stack(414.4, (("wall_b", HIGH), ("drum", 100.0), ("arcade", 66.0), ("slab", 100.0)))


def _layout():
    rng, high = np.random.default_rng(4107), []
    while sum(high) < HIGH - 12:
        high.append(rng.uniform(18, 29))
    courses = np.r_[0, np.cumsum(high)] * HIGH / sum(high)
    rows = {"wall_a": [], "wall_b": []}
    for _ in high:
        # THE STONE THAT CROSSES THE RIM is the same in both panels: from `last` over the rim to `first`.
        first, last = rng.uniform(12, 30), WIDE - rng.uniform(12, 30)
        for name in rows:
            wide = []
            while sum(wide) < last - first - 20:
                wide.append(rng.uniform(25, 62))
            rows[name].append(np.r_[first + np.r_[0, np.cumsum(wide)] * (last - first) / sum(wide), first + WIDE])
    return courses, rows


COURSES, JOINTS = _layout()


# the panels --------------------------------------------------------------------------------------------------------------------


def _wall(name):
    def make(number):
        out, middle, half, seeds = [], [], [], []
        for row in range(len(COURSES) - 1):
            low, high, cuts = COURSES[row], COURSES[row + 1], JOINTS[name][row]
            n = len(cuts) - 1
            own, rim = np.random.default_rng(300 + row + 50 * (name == "wall_b")), np.random.default_rng(900 + row)
            luck = np.c_[own.normal(0, 0.9, n), own.random(n), own.normal(0, 0.014, (n, 3)), own.uniform(1.2, 3.4, n)]
            luck[-1] = np.r_[rim.normal(0, 0.9), rim.random(), rim.normal(0, 0.014, 3), rim.uniform(1.2, 3.4)]
            middle.append(np.c_[(cuts[:-1] + cuts[1:]) / 2, np.full(n, (low + high) / 2)])
            half.append(np.c_[np.diff(cuts) / 2 - 0.9, np.full(n, (high - low) / 2 - 0.8), np.full(n, 14.0)])
            seeds.append(luck)
        middle, half, luck = np.vstack(middle), np.vstack(half), np.vstack(seeds)
        _sheet(out, "core", PANELS[name], -3.4, lambda p: 0.9 * noise(p, 9, 3))
        _blocks(out, "wall", 7 + number, np.c_[middle, luck[:, 0] - 14], half, turns(*luck[:, 2:5].T), luck[:, 5], 2.3, luck[:, 1], 6)
        # BOTH WALLS READ THE SAME FORMULAS near their rims, for there one goes on where the other ends.
        return taking.of_blocks(out, 0)

    return make


def dressed(number):
    rng, out = np.random.default_rng(8), []
    i, j = (a.ravel() for a in np.meshgrid(np.arange(CELLS[0]), np.arange(CELLS[1]), indexing="ij"))
    n = len(i)
    _sheet(out, "wall", PANELS["dressed"], -5)
    _blocks(out, "wall", 9, np.c_[(i + 0.5) * CELL[0], (j + 0.5) * CELL[1], np.full(n, -12.0)], np.tile((CELL[0] / 2 - 0.1, CELL[1] / 2 - 0.1, 12), (n, 1)), None, 2.6, 2.2, rng.uniform(0.55, 1, n), 6)
    return taking.of_blocks(out, number)


def slab(number):
    rng, out = np.random.default_rng(18), []
    _sheet(out, "wall", PANELS["slab"], -6)
    n = len(SLABS)
    _blocks(out, "wall", 19, [(a + w / 2, 50, -10) for a, w in SLABS], [(w / 2 - 0.1, 49.9, 10) for _, w in SLABS], None, 2.4, 2.4, rng.uniform(0.6, 1, n), 12)
    return taking.of_blocks(out, number)


def _level(name, number, look, height, step=1.0, tone=0.7):
    """A whole panel as one surface: `height(places on a cylinder, u, v)`."""
    panel = PANELS[name]
    out = []
    _sheet(out, look, panel, 0, None, step)
    look_, corners, faces, _, where, _ = out[0]
    round_ = houses.round_the(where)
    corners[:, 2] = height(round_, corners[:, 0], corners[:, 1])
    where = np.c_[where[:, :2], corners[:, 2]]
    return [taking.Fine(look_, corners, faces, houses.round_the(where, 1000.0 * number), {"tone": np.full(len(corners), tone) if np.isscalar(tone) else tone(corners), "void": np.zeros(len(corners))})]


def drum(number):
    """A column's skin unrolled: shallow flutes with worn edges between them."""
    def height(p, u, v):
        chip = np.clip(noise(p, 17, 3) - 0.1, 0, 1) * -4.0 + 0.5 * noise(p, 7, 4)
        return -3.0 * np.abs(np.sin(np.pi * u / FLUTE)) ** 0.6 + chip
    return _level("drum", number, "wall", height)


def broken(number):
    """Where stone has split: slopes and ledges."""
    return _level("broken", number, "wall", lambda p, u, v: 3.2 * shards(p, 30, 6)[0] + 2.2 * noise(p, 21, 9) + 0.8 * shards(p, 10, 7)[0] + 0.8 * noise(p, 5, 8) - 3, tone=0.74)


def core(number):
    """What lies between a wall's two faces: mortar, and rubble in it."""
    rng, out = np.random.default_rng(14), []
    _sheet(out, "core", PANELS["core"], -6, lambda p: 2.4 * noise(p, 11, 5))
    n = 520
    size = np.clip(3.2 * (rng.random(n) + 0.02) ** (-1 / 2.6), 3.2, 11)
    made = Heap()
    rocks(made, "rubble", rng, np.c_[rng.uniform(0, WIDE, n), rng.uniform(-4, 74, n), size * 0.1 - 5.5], size, 4, 0.8, 9)
    corners, faces, tone = made.all()
    for shift in (-WIDE, 0.0, WIDE):
        out.append(("rubble", corners + (shift, 0, 0), faces, tone, corners, None))
    return taking.of_blocks(out, number)


#: How wide one blind arch of a tomb's side is.
ARCH = WIDE / 10


def arcade(number):
    """A tomb's side: a row of small pointed arches cut into the stone, a plain band above and a step below; much of it worn away."""
    def height(p, u, v):
        x = np.abs((u % ARCH) - ARCH / 2)
        # A pointed arch: two circles whose middles lie beyond each other's side.
        wide, spring = 13.5, 34.0
        r = 1.75 * wide
        reach = np.where(v < spring, wide, np.sqrt(np.maximum(r**2 - np.maximum(v - spring, 0) ** 2, 0)) - (r - wide))
        inside = np.clip((reach - x) / 1.6, 0, 1) * np.clip((v - 9) / 1.6, 0, 1)
        moulding = np.exp(-(((reach - x + 1.8) / 1.1) ** 2)) * (v > 9)
        band = np.clip((v - 59) / 1.5, 0, 1) + np.clip((7 - v) / 1.5, 0, 1)
        worn = np.clip(0.9 + 0.9 * noise(p, 60, 9), 0.15, 1)
        return (-5.0 * inside + 1.5 * moulding) * worn + 1.8 * band + np.clip(noise(p, 15, 3) - 0.15, 0, 1) * -4.5 * (1 - 0.7 * inside) + 0.35 * noise(p, 6, 4) - 2
    return _level("arcade", number, "wall", height, 0.8)


MAKERS = {"wall_a": _wall("wall_a"), "dressed": dressed, "core": core, "broken": broken, "wall_b": _wall("wall_b"), "drum": drum, "arcade": arcade, "slab": slab}


def looks_of():
    import void_town_looks as looks

    return {
        "wall": looks.stone("wall", (0.220, 0.203, 0.180), (0.470, 0.438, 0.385), dirty=0.85, spots=0.7),
        "core": looks.stone("core", (0.075, 0.064, 0.053), (0.135, 0.116, 0.096), grain=1.8, reach=20),
        "rubble": looks.stone("rubble", (0.170, 0.158, 0.142), (0.400, 0.375, 0.335), dirty=0.8),
    }


# stones -------------------------------------------------------------------------------------------------------------------------


def rect(panel, left, right, low, high):
    return PANELS[panel].at(np.array((left, right, right, left)), np.array((low, low, high, high)))


def cell_places(rng):
    """One of the single stones; a side takes as much of it as it is large, a broad one the whole."""
    i, j = int(rng.integers(CELLS[0])), int(rng.integers(CELLS[1]))
    (wide, high), rim = CELL, 0.8

    def places(w, h):
        across = h > w
        long, short = (h, w) if across else (w, h)
        long = wide - 2 * rim if long > 0.5 * wide else long
        short = high - 2 * rim if short > 0.5 * high else short
        at = rect("dressed", i * wide + rim, i * wide + rim + long, j * high + rim, j * high + rim + short)
        return np.roll(at, 1, 0) if across else at

    return places


def slab_places(k, rng=None):
    """The broad sides of a large slab take slab `k`, its narrow ones a strip along it."""
    left, wide = SLABS[k]

    def places(w, h):
        across = h > w
        long, short = (h, w) if across else (w, h)
        long, tall = min(long, wide - 1.6), min(short, 98.4)
        tall = 98.4 if tall > 60 else tall
        at = rect("slab", left + 0.8, left + 0.8 + long, 0.8, 0.8 + tall)
        return np.roll(at, 1, 0) if across else at

    return places


def block(body, name, middle, half, turn, places, tone, rng, rim=2.0, rough=0.6, front=None, without=()):
    """A worn stone: four sides, a slanting rim, a top. `front` is the picture of its -y side, when a wall's own stone is meant. No under side."""
    middle, half = np.asarray(middle, float), np.asarray(half, float)
    ring = np.array(((-1, -1), (1, -1), (1, 1), (-1, 1)), float)
    rim = min(rim, *(half * 0.5))
    p = np.vstack((np.c_[ring * half[:2], np.full(4, -half[2])], np.c_[ring * half[:2], np.full(4, half[2] - rim)], np.c_[ring * (half[:2] - rim), np.full(4, half[2])]))
    p[4:] += rng.uniform(-rough, rough, (8, 3))
    p = p @ np.asarray(turn, float).reshape(3, 3).T + middle
    faces, laid = [], []
    for k, key in enumerate(("-y", "+x", "+y", "-x")):
        n = (k + 1) % 4
        w = 2 * half[k % 2]
        side = front if k == 0 and front is not None else places(w, 2 * half[2])
        share = np.clip((2 * half[2] - rim) / (2 * half[2]), 0, 1)
        low, high = side[:2], side[:2] + (side[[3, 2]] - side[:2]) * share
        if key not in without:
            faces.append((k, n, n + 4, k + 4))
            laid.append(np.vstack((low, high[::-1])))
        faces.append((k + 4, n + 4, n + 8, k + 8))
        laid.append(np.vstack((high, side[2:])))
    faces.append((8, 9, 10, 11))
    laid.append(places(2 * half[0], 2 * half[1]))
    body.add(name, p, faces, laid, tone)


def pebble(body, rng, place, size, tone):
    """A small loose stone of ten faces."""
    around = 4
    a = 2 * np.pi * (np.arange(around) + rng.uniform(0.2, 0.8, around) * 0.6) / around + rng.uniform(0, 6)
    rows = [np.c_[np.cos(a) * s * rng.uniform(0.85, 1.15, around), np.sin(a) * s * rng.uniform(0.7, 1.0), np.full(around, z) + rng.uniform(-0.12, 0.12, around)] for s, z in ((0.9, -0.5), (1.0, 0.15), (0.55, 0.62))]
    corners = np.vstack(rows) * size + place
    faces = [(i + k * 4, (i + 1) % 4 + k * 4, (i + 1) % 4 + k * 4 + 4, i + k * 4 + 4) for k in (0, 1) for i in range(4)] + [(8, 9, 10, 11)]
    i, j = rng.integers(CELLS[0]) * CELL[0], rng.integers(CELLS[1]) * CELL[1]
    s = min(1.6 * size, 30)
    at = rect("dressed", i + 5, i + 5 + s, j + 5, j + 5 + s)
    body.add("rubble", corners, faces, [at] * len(faces), tone)


def flat(angle=0.0):
    return turns(np.zeros(1), np.zeros(1), np.array([angle]))[0]


# walls --------------------------------------------------------------------------------------------------------------------------


def wall(body, seed, height, holes=(), span=(0.0, WIDE), angle=0.0, origin=(-200.0, 0.0), much=1.0, panel=("wall_a", "wall_b"), ends=(True, True), raised=0.10):
    """A run of wall along its own u from `span[0]` to `span[1]`; `height(u)` how high it stands. `origin` is the place of u = 0, `angle` its direction."""
    rng = np.random.default_rng(seed)
    way, side = np.array((np.cos(angle), np.sin(angle))), np.array((-np.sin(angle), np.cos(angle)))
    origin = np.asarray(origin, float)
    lines = COURSES + FOOT

    def place(u, across, z):
        u, across, z = (np.ravel(v) for v in np.broadcast_arrays(*(np.asarray(v, float) for v in (u, across, z))))
        return np.c_[origin + u[:, None] * way + across[:, None] * side, z]

    tops = {}
    for face, name in ((-1, panel[0]), (1, panel[1])):
        # THE STONES THAT STAND, row by row, as `parts.wall` decides it.
        rows = []
        for row, cuts in enumerate(JOINTS[name]):
            low, high = lines[row], lines[row + 1]
            here = []
            for k in range(-1, len(cuts) - 1):
                left, right = cuts[k], cuts[k + 1]
                if k < 0:
                    left, right = cuts[-2] - WIDE, cuts[-1] - WIDE
                if face > 0:
                    left, right = WIDE - right, WIDE - left
                l, r = max(left, span[0]), min(right, span[1])
                for hole in holes:
                    if hole.low < (low + high) / 2 < hole.top(np.clip((l + r) / 2, hole.left, hole.right)):
                        if l < hole.left < r:
                            r = hole.left
                        elif l < hole.right < r:
                            l = hole.right
                        elif hole.left <= l and r <= hole.right:
                            r = l
                if r - l < 2:
                    continue
                m = (l + r) / 2
                rim = l < 1 or r > WIDE - 1
                there = low + 0.6 * (high - low) <= float(height(np.array(m))) + (0 if rim else rng.normal(0, 7))
                if there:
                    here.append([l, r, left, right])
            here.sort()
            # NO STONE WITHOUT ONE BELOW IT.
            if rows and not any(h.low < high for h in holes):
                here = [s for s in here if any(a[0] < (s[0] + s[1]) / 2 < a[1] for a in rows[-1])]
            rows.append(here)

        def picture(l, r, z0, z1, name=name, face=face):
            """What the panel shows of a rectangle of this face, laid out as its corners are: (l, z0), (r, z0), (r, z1), (l, z1)."""
            u = np.array((l, r, r, l))
            return PANELS[name].at(u if face < 0 else WIDE - u, np.array((z0, z0, z1, z1)) - FOOT)

        def over(row, l, r, rows=rows):
            """How much of a run is covered by the next row."""
            return sum(max(0, min(r, s[1]) - max(l, s[0])) for s in rows[row + 1]) / (r - l) if row + 1 < len(rows) else 0.0

        runs = []
        for row, here in enumerate(rows):
            plain = []
            for s in here:
                l, r, left, right = s
                beside = [any(abs(r - o[0]) < 1.5 for o in here) or r > span[1] - 1.5 or any(abs(r - h.left) < 1 for h in holes), any(abs(l - o[1]) < 1.5 for o in here) or l < span[0] + 1.5 or any(abs(l - h.right) < 1 for h in holes)]
                arch = any(h.left - 25 < (l + r) / 2 < h.right + 25 and abs(lines[row + 1] - h.low) < 30 for h in holes)
                s.append(arch or (over(row, l, r) > 0.97 and all(beside)))
                if s[4]:
                    if plain and abs(plain[-1][1] - l) < 1.5:
                        plain[-1][1] = r
                    else:
                        plain.append([l, r])
            for l, r in plain:
                low = next((q for q in runs if q[3] == row and abs(q[0] - l) < 0.1 and abs(q[1] - r) < 0.1), None)
                if low:
                    low[3] = row + 1
                else:
                    runs.append([l, r, row, row + 1])
        for l, r, a, b in runs:
            cuts = np.linspace(l, r, max(1, round((r - l) / 200)) + 1)
            for x0, x1 in zip(cuts[:-1], cuts[1:], strict=True):
                z0, z1 = lines[a], lines[b]
                levels = [z0, *([60.0] if z0 < 40 < 90 < z1 else []), z1]
                for p, q in zip(levels[:-1], levels[1:], strict=True):
                    four, laid = place((x0, x1, x1, x0), face * OUT, (p, p, q, q)), picture(x0, x1, p, q)
                    dark = np.clip(0.27 + 0.23 * (four[:, 2] - FOOT) / 70, 0, 0.5)
                    body.quad("wall", four if face < 0 else four[::-1], laid if face < 0 else laid[::-1], dark if face < 0 else dark[::-1])
                    # ITS BACK, seen where the other face has fallen.
                back = place((x0, x1, x1, x0), face * 2.0, (z0, z0, z1, z1))
                tall = min(z1 - z0, 68.0)
                body.quad("inner", back[::-1] if face < 0 else back, rect("core", x0 % 200, x0 % 200 + x1 - x0, 1, 1 + tall)[::-1 if face < 0 else 1], 0.4)
        for row, here in enumerate(rows):
            for l, r, _left, _right, plain in here:
                low, high = lines[row], lines[row + 1]
                lone = not plain
                if plain and not (rng.random() < raised and low > 10 and r - l > 20 and l > 4 and r < WIDE - 4 and not any(h.left - 30 < (l + r) / 2 < h.right + 30 for h in holes)):
                    continue
                half = np.array(((r - l) / 2 - 0.5, OUT / 2, (high - low) / 2 - 0.4))
                across = face * OUT / 2
                end = l < span[0] + 1 or r > span[1] - 1
                push = 0.0 if end else rng.uniform(1.0, 3.2) if plain else rng.normal(0.4, 1.1)
                turn = flat(angle + (0 if face < 0 else np.pi) + (0 if end else rng.normal(0, 0.012 if plain else 0.03))) @ (np.eye(3) if end or plain else turns(rng.normal(0, 0.02, 1), rng.normal(0, 0.02, 1), np.zeros(1))[0])
                front = picture(l + 0.5, r - 0.5, low + 0.4, high - 0.4)
                if face > 0:
                    front = front[[1, 0, 3, 2]]
                block(body, "stone" if lone else "raised stone", place((l + r) / 2, across + face * push, (low + high) / 2)[0], half, turn, cell_places(rng), rng.uniform(0.44, 0.58), rng, 2.2 if lone else 1.2, 0.0 if end else 0.7, front, () if lone else ("+y",))
        top = np.full(80, FOOT)
        at = np.linspace(span[0], span[1], 80)
        for row, here in enumerate(rows):
            for s in here:
                top[(at >= s[0] - 0.5) & (at <= s[1] + 0.5)] = lines[row + 1]
        tops[face] = at, top
    at, one, two = tops[-1][0], tops[-1][1], tops[1][1]
    # THE CORE between the two faces, a little lower than they are.
    n = max(2, round((span[1] - span[0]) / 25))
    steps = np.linspace(span[0], span[1], n + 1)
    for x0, x1 in zip(steps[:-1], steps[1:], strict=True):
        some = (at >= x0) & (at <= x1)
        if any(h.left - 1 < (x0 + x1) / 2 < h.right + 1 for h in holes):
            continue
        high = min(one[some].min(), two[some].min()) - 1.5
        if high > FOOT + 5:
            x = x0 % 340
            body.quad("core", place((x0, x1, x1, x0), (-OUT + 3, -OUT + 3, OUT - 3, OUT - 3), high), rect("core", x, x + x1 - x0, 0, 69), 0.45)
    for end, u, s in zip(ends, span, (-1, 1), strict=True):
        high = min(one[0 if s < 0 else -1], two[0 if s < 0 else -1]) - 1
        if end and high > 5:
            for p, q in zip(np.arange(FOOT, high, 68.0), np.r_[np.arange(FOOT, high, 68.0)[1:], high], strict=True):
                four = place(u + s * 0.2, (-OUT + 1, OUT - 1, OUT - 1, -OUT + 1), (p, p, q, q))
                body.quad("end", four if s > 0 else four[::-1], rect("core", 20, 93, 0.5, 0.5 + q - p)[:: 1 if s > 0 else -1], 0.5)
    # RUBBLE lies on what has broken, in clusters.
    spots = at[(at > span[0] + 10) & (at < span[1] - 10)]
    spots = spots[~np.array([any(h.left - 12 < u < h.right + 12 for h in holes) for u in spots], bool)] if holes else spots
    for _ in range(round(5 * much * (span[1] - span[0]) / WIDE)):
        u0, a0 = rng.choice(spots), rng.uniform(-22, 22)
        for _ in range(int(rng.integers(5, 13))):
            u, a = u0 + rng.normal(0, 13), np.clip(a0 + rng.normal(0, 9), -33, 33)
            if not span[0] + 4 < u < span[1] - 4:
                continue
            k = int(np.argmin(np.abs(at - u)))
            size = min(2.5 * (rng.random() + 0.02) ** (-1 / 1.9), 11)
            pebble(body, rng, place(u, a, (one if a < 0 else two)[k] + 0.35 * size)[0], size, rng.uniform(0.52, 0.74))
    return at, one, two


def frame(body, rng, hole, height, angle=0.0, origin=(-200.0, 0.0), sides=(-1, 1), arch=None, thick=THICK):
    """`parts.frame_stones`: posts, the curved row above them, a sill. `arch`: which share of the curve still stands, from and to (0 is the left foot)."""
    way, side = np.array((np.cos(angle), np.sin(angle))), np.array((-np.sin(angle), np.cos(angle)))

    def put(u, z, half, lean=0.0, name="frame"):
        turn = flat(angle) @ turns(np.zeros(1), np.array([lean]), np.zeros(1))[0]
        box(body, name, np.r_[np.asarray(origin) + way * u + side * rng.normal(0, 0.8), z], half, turn, cell_places(rng), rng.uniform(0.48, 0.66), 0.8, rng)

    for u, s in ((hole.left, -1), (hole.right, 1)):
        if s not in sides:
            continue
        z = hole.low
        while z < hole.high - 4:
            h = min(rng.uniform(17, 31), hole.high - z)
            if z + 0.5 * h < height(np.array(u)) + 6:
                put(u + s * 5, z + h / 2, (rng.uniform(9, 15), thick / 2 + 3, h / 2 - 0.4))
            z += h
    if hole.arch and arch is not None:
        mid, wide = (hole.left + hole.right) / 2, (hole.right - hole.left) / 2 + 7
        t = np.linspace(0, np.pi, 12)
        for t0, t1 in zip(t[:-1], t[1:], strict=True):
            m = (t0 + t1) / 2
            x = np.cos(m)
            if not arch[0] <= 1 - m / np.pi <= arch[1]:
                continue
            put(mid + wide * x, hole.high + (hole.arch + 7) * (1 - abs(x) ** 1.6), (9.5, thick / 2 + 3.5, 0.52 * np.hypot(wide * (np.cos(t0) - np.cos(t1)), hole.arch * (abs(np.cos(t0)) ** 1.6 - abs(np.cos(t1)) ** 1.6))),
                np.arctan2(hole.arch * 1.6 * abs(x) ** 0.6 * np.sign(x), wide) - np.pi / 2)
    if hole.low > 20:
        put((hole.left + hole.right) / 2, hole.low - 6, ((hole.right - hole.left) / 2 + 14, thick / 2 + 8, 6), name="sill")


def _line(u):
    u = np.asarray(u, float)
    return np.stack((u, 0 * u, 0 * u), -1)


def tall(seed):
    """Tall at both ends, uneven between them."""
    return lambda u: TALL - 12 + np.sin(np.pi * np.clip(np.asarray(u, float) / WIDE, 0, 1)) ** 0.5 * (16 * noise(_line(u), 120, seed) + 22 * noise(_line(u), 45, seed + 1) - 14)


def low(seed, much=1.0):
    return lambda u: LOW - 6 + np.sin(np.pi * np.clip(np.asarray(u, float) / WIDE, 0, 1)) ** 0.5 * much * (24 * noise(_line(u), 90, seed) + 14 * noise(_line(u), 32, seed + 1))


def slope(seed, start=150.0):
    """Tall on the left, then down in one steep torn line to a stump, as in picture 3."""
    return lambda u: np.maximum(np.minimum(tall(seed)(u), TALL - 2.6 * (np.asarray(u, float) - start) + 26 * noise(_line(u), 34, seed + 2)), low(seed + 3)(u))


def whole_1():
    body = Body()
    wall(body, 11, tall(21))
    return body


def whole_2():
    body = Body()
    wall(body, 12, tall(33), panel=("wall_b", "wall_a"))
    return body


WINDOW = Opening(200 - 58, 200 + 58, 135, 285, 105)


def window():
    body = Body()
    height = tall(41)
    wall(body, 13, height, (WINDOW,))
    rng = np.random.default_rng(14)
    frame(body, rng, WINDOW, height, arch=(0, 1))
    # WHAT IS LEFT OF ITS MIDDLE POST: the lower half stands, a piece hangs from the point.
    z = 135.0
    for h in (34, 30, 27):
        box(body, "post", (rng.normal(0, 0.5), 0, z + h / 2), (5.5, 10, h / 2 - 0.3), flat(rng.normal(0, 0.03)), cell_places(rng), 0.55, 0.8, rng)
        z += h
    box(body, "post", (1, 0, 372), (5.5, 10, 17), flat(0.02), cell_places(rng), 0.5, 1.0, rng)
    return body


def torn():
    body = Body()
    wall(body, 15, slope(51))
    return body


def knee_1():
    body = Body()
    wall(body, 16, low(61), much=1.6)
    return body


def knee_2():
    body = Body()
    # Stones are missing down to the ground in its middle.
    wall(body, 17, lambda u: low(71)(u) - 62 * np.exp(-(((np.asarray(u, float) - 235) / 40) ** 2)), panel=("wall_b", "wall_a"), much=1.8)
    return body


def _corner(seed, high, much):
    """Two arms of 2 m from the corner at the origin: one to -x, one to +y. The outer sides look to -y and +x."""
    body, rng = Body(), np.random.default_rng(seed)
    one, two = (tall(seed), tall(seed + 5)) if high else (low(seed), low(seed + 5))
    flat_end = (lambda f: lambda u: np.where(np.asarray(u, float) > 150, f(0.0), f(u)))(one), (lambda f: lambda u: np.where(np.asarray(u, float) < 250, f(0.0), f(u)))(two)
    wall(body, seed + 1, flat_end[0], span=(0, 200 + OUT - 1), ends=(True, True), much=much)
    wall(body, seed + 2, flat_end[1], span=(200 + OUT - 1, WIDE), angle=np.pi / 2, origin=(0, -200), ends=(False, True), much=much)
    z, k, top = FOOT, 0, TALL - 8 if high else LOW + 4
    while z < top - 8:
        h = COURSES[k + 1] - COURSES[k]
        half = np.array(((36, 20), (20, 36))[k % 2]) * rng.uniform(0.92, 1.08)
        block(body, "corner stone", (OUT + 2 - half[0], -(OUT + 2) + half[1], z + h / 2), (*half, h / 2 - 0.3), flat(rng.normal(0, 0.012)), cell_places(rng), rng.uniform(0.48, 0.66), rng, 1.8)
        z, k = z + h, k + 1
    return body


def corner_tall():
    return _corner(81, True, 0.8)


def corner_low():
    return _corner(91, False, 1.6)


def buttress():
    """Stands against the outer side of a tall length: its back is at y = 0, it reaches to -124."""
    body, rng, z = Body(), np.random.default_rng(101), -6.0
    for deep, top in ((118, 108), (94, 216), (70, 322)):
        while z < top - 6:
            h = min(rng.uniform(20, 29), top - z)
            split = rng.uniform(0.35, 0.65) * deep
            for a, b in ((0, split), (split, deep)):
                block(body, "buttress", (rng.normal(0, 0.8), -(a + b) / 2, z + h / 2), (34, (b - a) / 2 - 0.5, h / 2 - 0.4), flat(rng.normal(0, 0.015)), cell_places(rng), rng.uniform(0.46, 0.62), rng, 2.4, without=("+y",) if a == 0 else ())
            z += h
    # A slanting stone closes it.
    block(body, "buttress", (0, -30, z + 8), (33, 31, 12), turns(np.array([0.5]), np.zeros(1), np.zeros(1))[0], cell_places(rng), 0.55, rng, 3)
    return body


DOOR = Opening(200 - 100, 200 + 100, -20, 250, 130)


def _steps(body, rng, left, right, edge=-OUT, rows=2):
    """Worn steps before a doorway: 9 and 18 cm high, so a foot takes them."""
    for k in range(rows):
        cuts = np.linspace(left - 18 * (rows - 1 - k), right + 18 * (rows - 1 - k), max(3, round((right - left) / 95)) + 1)
        cuts[1:-1] += rng.uniform(-14, 14, len(cuts) - 2)
        for a, b in zip(cuts[:-1], cuts[1:], strict=True):
            deep = 40 * (rows - k) + (75 if k == rows - 1 else 0)
            front = edge - 42 * (rows - k)
            block(body, "step", ((a + b) / 2, front + deep / 2 + rng.normal(0, 1.2), 4.5 + 9 * k - 5), ((b - a) / 2 - 0.5, deep / 2, 9.5), turns(rng.normal(0, 0.008, 1), rng.normal(0, 0.01, 1), rng.normal(0, 0.01, 1))[0], slab_places(1 + int(rng.integers(2))), rng.uniform(0.46, 0.6) * 0.45, rng, 2.4)


def doorway():
    """A whole pointed doorway in one length of wall, with its steps, for a way two metres wide."""
    body, rng, height = Body(), np.random.default_rng(111), tall(112)
    wall(body, 113, height, (DOOR,), much=0.8)
    frame(body, rng, DOOR, height, arch=(0, 1), thick=THICK + 6)
    _steps(body, rng, -96, 96)
    return body


def door_side():
    """One side of the great doorway, three cells wide: the wall ends in its post, and the first stones of the arch lean out of it. Turned half round it is the other side."""
    hole = Opening(330, 900, -20, 250, 300)
    body, rng = Body(), np.random.default_rng(121)

    def height(u):
        return np.minimum(tall(122)(np.clip(u, 0, 200)), 486 - 0.42 * np.clip(np.asarray(u, float) - 130, 0, None) + 18 * noise(_line(u), 40, 5))

    wall(body, 123, height, span=(0, 330), much=1.0)
    frame(body, rng, hole, lambda u: 400.0, sides=(-1,), thick=THICK + 8)
    for k, (u, z, lean) in enumerate(((337, 262, 0.10), (346, 284, 0.24), (359, 303, 0.42))):
        box(body, "frame", (u - 200, 0, z), (13, THICK / 2 + 6, 10.5), turns(np.zeros(1), np.array([lean]), np.zeros(1))[0], cell_places(rng), 0.56, 0.9 + 0.4 * k, rng)
    return body


def door_low():
    """The same side kept low, for a doorway between the camera and the chapel's floor."""
    hole = Opening(330, 900, -20, 250)
    body, rng, height = Body(), np.random.default_rng(131), low(132)
    wall(body, 133, height, span=(0, 330), much=1.6)
    frame(body, rng, hole, lambda u: 62.0, sides=(-1,), thick=THICK + 8)
    return body


def door_steps():
    """4 m of steps and threshold, as many side by side as the doorway is wide."""
    body = Body()
    _steps(body, np.random.default_rng(141), -182, 182)
    return body


# columns -----------------------------------------------------------------------------------------------------------------------


def drum_body(body, rng, place, turn, half, r=29.0, torn=False, around=24, closed=False):
    """A fluted drum. `torn`: its upper end has broken off in a slope with ledges."""
    a = np.arange(around) * 2 * np.pi / around
    flute = np.where(np.arange(around) % 2, 0.945, 1.0)
    shift = rng.uniform(0, 1e4, 3)
    rim = [(r - 2.2, -half), (r, -half + 2), (r, -0.3 * half), (r, 0.4 * half), (r, half - 2), (r - 2.4, half)]
    rim += [(0.62 * r, half), (0.24 * r, half)]
    p = np.array([(q * f * np.cos(t), q * f * np.sin(t), z) for q, z in rim for t, f in zip(a, flute if q > 0.7 * r else 0 * flute + 0.97, strict=True)])
    p += (np.clip(noise(p + shift, 17, 3) - 0.1, 0, 1) * -5.5 + noise(p + shift, 8, 4) * 0.6)[:, None] * p * (1, 1, 0.3) / np.maximum(np.linalg.norm(p, axis=1, keepdims=True), 1)
    if torn:
        q = np.c_[p[:, :2], 0 * p[:, :1]] + shift * (1, 1, 0)
        fall = 8 + p[:, :2] @ rng.normal(0, 0.28, 2) + 5 * noise(q, 26, 5) + 4.0 * shards(q, 15, 6)[0] + 1.5 * noise(q, 6, 7)
        p[:, 2] -= np.clip((p[:, 2] / half - 0.1) / 0.9, 0, 1) * np.clip(fall, 0, 0.8 * half)
    start, high = int(rng.integers(13)) * FLUTE, min(2 * half, 98.0)
    off = rng.uniform(0, 100 - high)
    faces, laid = [], []
    for k in range(len(rim) - 1):
        for j in range(around):
            n = (j + 1) % around
            faces.append((k * around + j, k * around + n, (k + 1) * around + n, (k + 1) * around + j))
            if k < 5:
                u = start + np.array((j, j + 1, j + 1, j)) * FLUTE / 2
                v = off + high * (0.01 + 0.98 * np.clip((np.array((rim[k][1],) * 2 + (rim[k + 1][1],) * 2) + half) / (2 * half), 0, 1))
                laid.append(PANELS["drum"].at(u, v))
            else:
                laid.append(None)
    last = (len(rim) - 1) * around
    centre = len(p)
    p = np.vstack((p, p[last:].mean(0)))
    faces += [(last + j, last + j + 1, last + (j + 2) % around, centre) for j in range(0, around, 2)]
    if closed:
        faces += [tuple(reversed(f)) for f in [(0 + j, j + 1, around - 2 - j, around - 1 - j) for j in range(0, around // 2 - 1)]]
    left, low_ = rng.uniform(2, 330), 5.0
    top = "broken" if torn else "slab"
    for k in range(5 * around, len(faces)):
        q = p[list(faces[k])][:, :2] + r
        if k >= 7 * around + around // 2:
            q = q[:, ::-1] * 0.98
        at = PANELS[top].at(left * (1 if torn else 0) + 230 * (0 if torn else 1) + 2 + q[:, 0], low_ + q[:, 1])
        if k < len(laid):
            laid[k] = at
        else:
            laid.append(at)
    body.add("drum", p @ np.asarray(turn).T + place, np.array(faces), laid, rng.uniform(0.48, 0.60))


def foot(body, rng):
    block(body, "column foot", (0, 0, 4), (46, 46, 12), flat(rng.normal(0, 0.02)), slab_places(1), 0.52, rng, 2.4)
    block(body, "column foot", (0, 0, 21), (38, 38, 6), flat(rng.normal(0, 0.03)), slab_places(1), 0.56, rng, 3.4)


def _column(seed, highs):
    body, rng, z = Body(), np.random.default_rng(seed), 27.0
    foot(body, rng)
    for k, h in enumerate(highs):
        drum_body(body, rng, np.r_[rng.normal(0, 0.8, 2), z + h], turns(rng.normal(0, 0.006, 1), rng.normal(0, 0.006, 1), rng.uniform(0, 0.1, 1))[0], h, torn=k == len(highs) - 1)
        z += 2 * h
    return body


def column_broken_1():
    return _column(151, (36,))


def column_broken_2():
    return _column(152, (21,))


def column_standing():
    """4.5 m with its head: only where no walked ground lies behind it."""
    body, rng, z = Body(), np.random.default_rng(161), 27.0
    foot(body, rng)
    for h in (44, 40, 45, 38):
        drum_body(body, rng, np.r_[rng.normal(0, 1.0, 2), z + h], flat(rng.uniform(0, 0.1)), h)
        z += 2 * h
    for half, high in ((33, 5), (38, 8), (46, 9)):
        block(body, "column head", (0, 0, z + high - 1), (half, half, high), flat(rng.normal(0, 0.02)), slab_places(1), 0.55, rng, 3.5)
        z += 2 * high - 1.5
    # A piece of the arch it once bore.
    block(body, "column head", (6, 2, z + 13), (30, 34, 15), turns(np.array([0.05]), np.array([0.12]), np.array([0.1]))[0], cell_places(rng), 0.5, rng, 5, 3)
    return body


def _fallen(seed, half):
    body, rng = Body(), np.random.default_rng(seed)
    drum_body(body, rng, np.r_[0, 0, 27.0], turns(np.zeros(1), np.array([np.pi / 2]), np.zeros(1))[0], half, torn=seed % 2 == 1, closed=True)
    return body


def drum_1():
    return _fallen(171, 42)


def drum_2():
    return _fallen(172, 33)


# altar and tombs ---------------------------------------------------------------------------------------------------------------


def _chest(body, rng, half, low_, high, tone=0.5):
    """Four sides with blind arches, open above."""
    hx, hy = half
    z0, z1 = low_, high
    for a, b in (((-hx, -hy), (hx, -hy)), ((hx, -hy), (hx, hy)), ((hx, hy), (-hx, hy)), ((-hx, hy), (-hx, -hy))):
        a, b = np.array(a, float), np.array(b, float)
        long = np.linalg.norm(b - a)
        whole = max(1, round(long / ARCH)) * ARCH
        start = int(rng.integers(0, round((WIDE - whole) / ARCH) + 1)) * ARCH
        cuts = np.linspace(0, 1, max(1, round(long / 110)) + 1)
        for s, t in zip(cuts[:-1], cuts[1:], strict=True):
            p, q = a + (b - a) * s, a + (b - a) * t
            body.quad("chest", [(*p, z0), (*q, z0), (*q, z1), (*p, z1)], rect("arcade", start + whole * s, start + whole * t, 0.3, 65.7), np.array((0.34, 0.34, tone, tone)))
    for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
        box(body, "post", (sx * hx, sy * hy, (z0 + z1) / 2), (5.5, 5.5, (z1 - z0) / 2), flat(rng.normal(0, 0.02)), cell_places(rng), 0.55, 0.7, rng, ("+z", "-z"))


def altar():
    body, rng = Body(), np.random.default_rng(181)
    for a, b in ((-122, -38), (-38, 52), (52, 122)):
        block(body, "plinth", ((a + b) / 2, 0, 4), ((b - a) / 2 - 0.5, 72, 10), turns(rng.normal(0, 0.008, 1), rng.normal(0, 0.008, 1), rng.normal(0, 0.008, 1))[0], slab_places(1), rng.uniform(0.48, 0.58), rng, 2.6)
    _chest(body, rng, (96, 44), 13, 82)
    # ITS TABLE has split: the larger part lies as it lay, the smaller has sunk and turned.
    block(body, "table", (-26, 0, 90), (84, 54, 8), flat(0.01), slab_places(0), 0.56, rng, 2.8, 1.0)
    block(body, "table", (84, 2, 86), (25, 52, 8), turns(np.array([0.03]), np.array([0.13]), np.array([-0.05]))[0], slab_places(2), 0.52, rng, 3.2, 2.5)
    body.quad("dark", [(-94, -42, 74), (94, -42, 74), (94, 42, 74), (-94, 42, 74)], rect("core", 10, 198, 0, 69), 0.12)
    for _ in range(26):
        q = rng.normal(0, 1, 2) * (10, 26) + (62, 0) if rng.random() < 0.3 else np.array((rng.uniform(40, 150), -70 - abs(rng.normal(0, 22))))
        size = min(2.6 * (rng.random() + 0.02) ** (-1 / 2.4), 10)
        pebble(body, rng, (*q, 99 + 0.2 * size if abs(q[1]) < 50 and q[0] < 58 else 0.35 * size if abs(q[1]) > 76 else 13 + 0.35 * size), size, rng.uniform(0.45, 0.6))
    return body


def tomb_1():
    """A stone chest whose lid has been pushed aside from within; it is dark in it."""
    body, rng = Body(), np.random.default_rng(191)
    block(body, "plinth", (0, 0, 2), (116, 55, 9), flat(0.0), slab_places(0), 0.5, rng, 2.6)
    _chest(body, rng, (100, 40), 10, 66)
    for sy in (-1, 1):
        box(body, "rim", (0, sy * 36, 64), (99, 5, 3), flat(), cell_places(rng), 0.5, 0.4, rng, ("-z",))
    for sx in (-1, 1):
        box(body, "rim", (sx * 95, 0, 64), (5, 38, 3), flat(), cell_places(rng), 0.5, 0.4, rng, ("-z",))
    body.quad("dark", [(-96, -36, 34), (96, -36, 34), (96, 36, 34), (-96, 36, 34)], rect("core", 10, 198, 0, 69), 0.07)
    block(body, "lid", (26, -25, 72.5), (106, 46, 7), turns(np.array([0.07]), np.array([-0.012]), np.array([-0.27]))[0], slab_places(0), 0.57, rng, 3.4, 1.2)
    for _ in range(14):
        size = min(2.4 * (rng.random() + 0.02) ** (-1 / 2.4), 8)
        pebble(body, rng, (rng.uniform(-120, 120), -60 - abs(rng.normal(0, 14)), 0.35 * size), size, rng.uniform(0.45, 0.6))
    return body


def tomb_2():
    """A chest with the worn figure of somebody lying on its lid, hands joined, a cushion below the head."""
    body, rng = Body(), np.random.default_rng(201)
    block(body, "plinth", (0, 0, 2), (116, 55, 9), flat(0.0), slab_places(0), 0.5, rng, 2.6)
    _chest(body, rng, (100, 40), 10, 62)
    block(body, "lid", (0, 0, 69), (107, 46, 8), flat(0.012), slab_places(0), 0.55, rng, 3.2, 1.0)
    u, v = np.meshgrid(np.linspace(-92, 92, 41), np.linspace(-30, 30, 17), indexing="ij")
    p = np.stack((u, v, 0 * u), -1)

    def ball(x, y, rx, ry, rz, up=0.0):
        return up + rz * np.sqrt(np.clip(1 - ((u - x) / rx) ** 2 - ((v - y) / ry) ** 2, 0, None))

    parts_ = [ball(-76, 0, 17, 24, 8) * 0.9, ball(-74, 0, 12.5, 9.5, 11, 6.5) * (np.hypot((u + 74) / 12.5, v / 9.5) < 1), ball(-45, 0, 24, 23, 14), ball(-10, 0, 40, 18, 12), ball(38, -8, 52, 9.5, 11), ball(38, 8, 52, 9.5, 11),
              ball(84, -8, 7, 6, 17), ball(84, 8, 7, 6, 17), ball(-38, -21, 30, 5.5, 9), ball(-38, 21, 30, 5.5, 9), ball(-36, 0, 12, 4.5, 20)]
    z = np.log(sum(np.exp(0.55 * h) for h in parts_)) / 0.55 - 1.4
    folds = 1.6 * np.abs(np.sin(v * 0.42 + 0.6 * np.sin(u * 0.05))) * np.clip((u + 5) / 30, 0, 1) * np.clip((82 - u) / 10, 0, 1)
    z = z - folds + 1.1 * noise(p, 16, 4) - 1.5 * np.clip(noise(p, 22, 6) - 0.1, 0, 1) * 3
    corners = np.stack((u, v, 77 + np.where(z < 1.6, -2.5, 1.12 * z)), -1).reshape(-1, 3)
    n, m = u.shape
    i = np.arange((n - 1) * m).reshape(n - 1, m)[:, :-1].ravel()
    faces = np.stack((i, i + m, i + m + 1, i + 1), 1)
    keep = (corners[faces][:, :, 2] > 75).any(1)
    faces = faces[keep]
    q = corners[faces][:, :, :2]
    body.add("figure", corners, faces, PANELS["slab"].at(110 + q[..., 0] * 0.98, 50 + q[..., 1]), 0.60)
    return body


# what is left of the roof: it wears the HOUSES' pictures ------------------------------------------------------------------------


def rafters():
    """4 m of a roof's foot on a tall wall: four rafters that rise inward (+y) and have broken off, two battens, a patch of slates. Wears the houses' set."""
    body, rng = Body(), np.random.default_rng(211)
    lean, foot_ = np.array((0, np.cos(0.72), np.sin(0.72))), np.array((0, -52.0, 444.0))
    light.timber(body, rng, (-199, -4, 456), (199, 2, 457), 20, 15, "plate")
    longs = (250, 168, 305, 96)
    for x, long in zip((-150, -50, 50, 150), longs, strict=True):
        light.timber(body, rng, foot_ + (x, 0, 0), foot_ + (x + rng.normal(0, 6), 0, 0) + lean * long, 13, 16, "rafter")
        # Its end is splintered.
        end = foot_ + (x, 0, 0) + lean * long
        for _ in range(3):
            at = end + rng.normal(0, 3.2, 3)
            light.timber(body, rng, at - lean * 12, at + lean * rng.uniform(8, 26) + rng.normal(0, 1.5, 3), 3.5, 3, "splinter")
    up = np.cross((1.0, 0, 0), lean)
    for far, a, b in ((40, -185, 190), (80, -190, 120), (120, -178, 96), (165, -170, 72), (215, -160, 70)):
        p = foot_ + lean * far + up * 10
        light.timber(body, rng, p + (a, 0, 0), p + (b, 0, rng.normal(0, 3)), 7, 4.5, "batten")
    turn = turns(np.array([0.72 - 0.05]), np.zeros(1), np.zeros(1))[0]
    for row in range(8):
        cuts = houses.SLATES[row]
        for left, right in zip(cuts[:-1], cuts[1:], strict=True):
            x, far = (left + right) / 2 - 200, 4 + row * houses.SLATE_STEP
            reach = 62 + 70 * noise(np.array([(x, 0, 0)]), 90, 3)[0] + 0.28 * (-x)
            if far > reach + rng.normal(0, 9) or rng.random() < 0.06:
                continue
            slip = rng.random() < 0.10
            at = foot_ + lean * (far + (-9 if slip else 0)) + up * (14 + 1.2 * rng.random()) + (x, 0, 0)
            own = turn @ turns(np.zeros(1), np.zeros(1), np.array([rng.normal(0, 0.12 if slip else 0.02)]))[0]
            high = row * houses.SLATE_STEP

            def places(w, h, left=left, right=right, high=high):
                if h < 5 or w < 5:
                    return light.rect("slate", left + 2, left + 2 + min(max(w, h), right - left - 3), high + 2, high + 2 + min(w, h)) if w >= h else np.roll(light.rect("slate", left + 2, left + 2 + min(h, right - left - 3), high + 2, high + 2 + w), 1, 0)
                return light.rect("slate", left + 0.4, right - 0.4, high, high + 34)

            box(body, "slate", at, ((right - left) / 2 - 0.35, 17, 1.0), own, places, rng.uniform(0.40, 0.60), 0.4, rng, ("-z", "+y"))
    return body


CATALOGUE = {
    "wall_whole_1": whole_1, "wall_whole_2": whole_2, "wall_window": window, "wall_torn": torn, "wall_knee_1": knee_1, "wall_knee_2": knee_2,
    "corner_tall": corner_tall, "corner_low": corner_low, "buttress": buttress, "doorway": doorway, "door_side": door_side, "door_low": door_low, "door_steps": door_steps,
    "column_standing": column_standing, "column_broken_1": column_broken_1, "column_broken_2": column_broken_2, "drum_1": drum_1, "drum_2": drum_2,
    "altar": altar, "tomb_1": tomb_1, "tomb_2": tomb_2, "rafters": rafters,
}
#: Which pieces wear the houses' pictures instead of the chapel's.
OF_HOUSES = ("rafters",)


def piece(name):
    """Corners, faces, tones, places in cm on the set."""
    return CATALOGUE[name]().all()


if __name__ == "__main__":
    if "--" in sys.argv:
        folder, *only = sys.argv[sys.argv.index("--") + 1 :]
        pathlib.Path(folder).mkdir(parents=True, exist_ok=True)
        taking.take(pathlib.Path(folder), "chapel", PANELS, MAKERS, looks_of, only=only)
    else:
        for name in CATALOGUE:
            corners, faces, _, laid = piece(name)
            lo, hi, ok = laid.min(1), laid.max(1), False
            for p in (houses.PANELS if name in OF_HOUSES else PANELS).values():
                ok = ok | ((lo >= (p.left - 4.01, p.low - 4.01)).all(1) & (hi <= (p.left + p.wide + 4.01, p.low + p.high + 4.01)).all(1))
            print(f"{name}: {2 * len(faces):,} triangles, {corners.min(0).round()} to {corners.max(0).round()}, outside their panel {int((ok == False).sum())}")  # noqa: E712
