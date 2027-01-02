"""Ornament for armour as numbers: a field in centimetres goes in, a height in millimetres and masks come out.

A `Field` is a piece of a plate's own surface, flat: `h` is the height above the plate in mm, `gold` what is gilded,
`ground` the sunk and blackened ground between the gold. Everything is drawn with distances, at 0.2 mm a point, and
nothing here needs Blender. Filigree is grown as a plant is: a stem that winds round a row of unequal rounds and crosses
between them, a spiral that leaves it in each round and gets thinner, and leaves with a midrib that are set wherever
room is left, the large ones first (`band`). A seed makes every band its own; nothing is stamped twice.

`lay` bends a band along a line of a plate, `worn` makes the dents, scratches, rubbed gold, dirt and rust from the height
itself, and `pictures` gives what a material reads: colour, metal, roughness and height.
"""

from __future__ import annotations

import math

import numpy as np

STEP = 0.02                                   # cm a point

#: linear colours of the metals THEMSELVES. A metal shows what it mirrors, and the game's sun is strong and its sky blue
#: (`gear_stage.py`, fitted to the game's film on 2026-12-31): under them the first colours, gold (1, 0.71, 0.34) and iron
#: (0.185, 0.200, 0.220), read as pale gold on blue-white steel. These read as old gold of about (120, 91, 54) on dark
#: iron of 30 to 40 of 255 from the game's camera (the coordinator's numbers of that day).
GOLD = np.array((0.80, 0.35, 0.08), np.float32)                 # old gilding: browner than new gold, never yellow, never ivory
PALE = np.array((0.80, 0.39, 0.12), np.float32)                 # where hands and cloth have worn it thin
IRON = np.array((0.105, 0.097, 0.088), np.float32)              # dark, with a little brown in it
STEEL = np.array((0.30, 0.29, 0.28), np.float32)        # iron rubbed bare and bright
GOLD_ROUGH, IRON_ROUGH = 0.53, 0.60                     # dull enough that neither mirrors the sun as a white spot
BLACK = np.array((0.012, 0.011, 0.010), np.float32)     # the sunk ground
DIRT = np.array((0.022, 0.017, 0.012), np.float32)
RUST = np.array((0.070, 0.036, 0.020), np.float32)


class Field:
    def __init__(self, wide: float, tall: float, step: float = STEP) -> None:
        self.wide, self.tall, self.step = wide, tall, step
        shape = (int(round(tall / step)), int(round(wide / step)))
        self.h = np.zeros(shape, np.float32)
        self.gold = np.zeros(shape, np.float32)
        self.ground = np.zeros(shape, np.float32)
        self.taken = np.zeros(shape, bool)

    def box(self, x0, y0, x1, y1):
        """A part of the field: (slices, x of its points, y of its points), or None when it lies outside."""
        rows, cols = self.h.shape
        c0, c1 = max(0, int(x0 / self.step) - 1), min(cols, int(x1 / self.step) + 2)
        r0, r1 = max(0, int(y0 / self.step) - 1), min(rows, int(y1 / self.step) + 2)
        if c0 >= c1 or r0 >= r1:
            return None
        x = (np.arange(c0, c1, dtype=np.float32) + 0.5) * self.step
        y = (np.arange(r0, r1, dtype=np.float32) + 0.5) * self.step
        return (slice(r0, r1), slice(c0, c1)), x[None, :], y[:, None]

    def put(self, part, high, cover, gold=1.0, soft=0.0):
        """Raise a part to `high` where it is covered; `soft` (mm) melts it into what is there instead of cutting it."""
        here = self.h[part]
        if soft:
            high = high * np.minimum(1.0, cover * 4.0)
            both = np.maximum(here, high) + np.maximum(soft - np.abs(here - high), 0.0) ** 2 / (4.0 * soft)
            self.h[part] = np.where(cover > 0, both, here)
        else:
            self.h[part] = np.where(cover > 0.5, np.maximum(here, high), here)
        if gold:
            self.gold[part] = np.maximum(self.gold[part], cover * gold)

    def at(self, points):
        """The gold at places (cm), 1 outside the field: what a leaf asks before it grows there."""
        points = np.asarray(points)
        c, r = (points[:, 0] / self.step).astype(int), (points[:, 1] / self.step).astype(int)
        inside = (c >= 0) & (r >= 0) & (c < self.h.shape[1]) & (r < self.h.shape[0])
        got = np.ones(len(points), np.float32)
        got[inside] = self.gold[r[inside], c[inside]]
        return got

    def mirrored(self) -> Field:
        """The field and its mirror picture beside it: x = 0 becomes the middle."""
        both = Field(self.wide * 2, self.tall, self.step)
        for name in ("h", "gold", "ground", "taken"):
            half = getattr(self, name)
            setattr(both, name, np.hstack((half[:, ::-1], half)))
        return both


# drawing ------------------------------------------------------------------------------------------------------------


def _along(value, count):
    """One value for each point of a line: a single value for all, or a few values spread evenly along it."""
    value = np.atleast_1d(np.asarray(value, dtype=float))
    return np.interp(np.linspace(0, 1, count), np.linspace(0, 1, len(value)), value) if len(value) > 1 else np.full(count, value[0])


def wire(f, line, radius, high, gold=1.0, base=0.0, twist=0.0, soft=0.0, ribs=0.0, edge=0.0):
    """A round wire along a line (cm): `radius` (cm) and `high` (mm) may change from point to point. `twist` is the
    length of one turn of a cord, `ribs` the distance of rings round a horn (round rings with a sharp groove between).
    `edge` (0 to 1) makes its top a hard ridge, as chased metal has, instead of a round."""
    line = np.asarray(line, dtype=float)
    radius, high = (_along(value, len(line)) for value in (radius, high))
    run = 0.0
    for k in range(len(line) - 1):
        a, b, ra, rb = line[k], line[k + 1], radius[k], radius[k + 1]
        long = float(np.hypot(*(b - a)))
        r = max(ra, rb)
        got = f.box(min(a[0], b[0]) - r, min(a[1], b[1]) - r, max(a[0], b[0]) + r, max(a[1], b[1]) + r)
        if got is None or long < 1e-9:
            run += long
            continue
        part, x, y = got
        dx, dy = (b - a) / long
        along = (x - a[0]) * dx + (y - a[1]) * dy
        t = np.clip(along / long, 0.0, 1.0)
        d = np.hypot(x - a[0] - t * long * dx, y - a[1] - t * long * dy)
        rr = np.maximum(ra + (rb - ra) * t, 1e-6)
        cover = np.clip((rr - d) / f.step + 0.5, 0.0, 1.0)
        shape = np.sqrt(np.clip(1.0 - (d / rr) ** 2, 0.0, 1.0))
        if edge:
            shape = (1.0 - edge) * shape + edge * np.clip(1.0 - d / rr, 0.0, 1.0)
        shape = shape * (high[k] + (high[k + 1] - high[k]) * t)
        if twist:
            side = (y - a[1]) * dx - (x - a[0]) * dy
            shape = shape * (0.74 + 0.26 * np.sin(2 * np.pi * (run + along) / twist + 2.4 * side / rr))
        if ribs:
            shape = shape * (0.76 + 0.24 * np.abs(np.sin(np.pi * (run + along) / ribs)) ** 0.5)
        f.put(part, base + shape, cover, gold, soft)
        run += long


def leaf(f, at, angle, long, wide, high, gold=1.0, base=0.0, lobes=3, feather=False, soft=0.0):
    """A leaf from `at` in a direction: lobed, with a sunk midrib and veins. As a feather: straight sides, a round tip,
    a raised shaft and barbs."""
    got = f.box(at[0] - long, at[1] - long, at[0] + long, at[1] + long)
    if got is None:
        return
    part, x, y = got
    c, s = math.cos(angle), math.sin(angle)
    a = ((x - at[0]) * c + (y - at[1]) * s) / long
    b = (y - at[1]) * c - (x - at[0]) * s
    t = np.clip(a, 0.0, 1.0)
    if feather:
        w = 0.5 * wide * np.minimum(1.0, (t / 0.15) ** 0.6) * np.sqrt(np.clip(1.0 - t ** 5, 0.0, 1.0))
    else:
        w = 0.5 * wide * np.clip(np.sin(np.pi * t ** 0.72), 0.0, 1.0) ** 0.8
        if lobes:
            w = w * (1.0 - 0.2 * np.abs(np.sin(np.pi * lobes * t)) ** 0.8 * (t > 0.12))
    cover = np.clip((w - np.abs(b)) / f.step + 0.5, 0.0, 1.0) * ((a > 0) & (a < 1))
    q = np.clip(np.abs(b) / np.maximum(w, 1e-6), 0.0, 1.0)
    rib = np.exp(-(b / (0.06 * wide + 0.012)) ** 2)
    shape = high * np.sqrt(np.clip(1.0 - q * q, 0.0, 1.0)) * (1.0 + 0.3 * rib if feather else 1.0 - 0.5 * rib) * (0.6 + 0.4 * np.clip(np.sin(np.pi * t), 0.0, 1.0) ** 0.5)
    v = (t * long - (0.5 if feather else 0.9) * np.abs(b)) / max(0.07, (0.07 if feather else 0.17) * long)
    shape = shape * (1.0 - (0.16 if feather else 0.24) * np.exp(-((v - np.round(v)) / 0.17) ** 2) * (q > 0.12))
    f.put(part, base + shape, cover, gold, soft)


def blob(f, at, rx, ry, high, angle=0.0, gold=1.0, base=0.0, soft=0.0, power=0.5):
    """A rounded mass: the front of an egg lying on the plate."""
    r = max(rx, ry)
    got = f.box(at[0] - r, at[1] - r, at[0] + r, at[1] + r)
    if got is None:
        return
    part, x, y = got
    c, s = math.cos(angle), math.sin(angle)
    a, b = (x - at[0]) * c + (y - at[1]) * s, (y - at[1]) * c - (x - at[0]) * s
    q = (a / rx) ** 2 + (b / ry) ** 2
    cover = np.clip((1.0 - np.sqrt(q)) * min(rx, ry) / f.step + 0.5, 0.0, 1.0)
    f.put(part, base + high * np.clip(1.0 - q, 0.0, 1.0) ** power, cover, gold, soft)


def shape(f, corners, high, bevel=0.08, gold=1.0, base=0.0, round_across=0.0):
    """A flat piece with many corners and a bevelled edge; `round_across` bulges it like the front of a column."""
    corners = np.asarray(corners, dtype=float)
    got = f.box(corners[:, 0].min(), corners[:, 1].min(), corners[:, 0].max(), corners[:, 1].max())
    if got is None:
        return
    part, x, y = got
    d = np.full(np.broadcast_shapes(x.shape, y.shape), 1e9, np.float32)
    inside = np.zeros(d.shape, bool)
    for a, b in zip(corners, np.roll(corners, -1, 0), strict=True):
        e = b - a
        t = np.clip(((x - a[0]) * e[0] + (y - a[1]) * e[1]) / max(float(e @ e), 1e-12), 0.0, 1.0)
        d = np.minimum(d, np.hypot(x - a[0] - t * e[0], y - a[1] - t * e[1]))
        if abs(e[1]) > 1e-12:
            crosses = ((a[1] > y) != (b[1] > y)) & (x < a[0] + (y - a[1]) * e[0] / e[1])
            inside ^= crosses
    signed = np.where(inside, d, -d)
    cover = np.clip(signed / f.step + 0.5, 0.0, 1.0)
    height = high * np.clip(signed / bevel, 0.0, 1.0) ** 0.6
    if round_across:
        middle, half = 0.5 * (corners[:, 0].min() + corners[:, 0].max()), 0.5 * np.ptp(corners[:, 0])
        height = height * (1.0 - round_across + round_across * np.sqrt(np.clip(1.0 - ((x - middle) / half) ** 2, 0.0, 1.0)))
    f.put(part, base + height, cover, gold)


def cut(f, line, wide, deep):
    """An engraved line: a groove of `wide` cm, `deep` mm at its middle."""
    line = np.asarray(line, dtype=float)
    for a, b in zip(line[:-1], line[1:], strict=True):
        long = float(np.hypot(*(b - a)))
        got = f.box(min(a[0], b[0]) - wide, min(a[1], b[1]) - wide, max(a[0], b[0]) + wide, max(a[1], b[1]) + wide)
        if got is None or long < 1e-9:
            continue
        part, x, y = got
        dx, dy = (b - a) / long
        t = np.clip(((x - a[0]) * dx + (y - a[1]) * dy) / long, 0.0, 1.0)
        d = np.hypot(x - a[0] - t * long * dx, y - a[1] - t * long * dy)
        f.h[part] -= deep * np.clip(1.0 - d / (0.5 * wide), 0.0, 1.0)


def beads(f, line, radius, pitch, high):
    line = np.asarray(line, dtype=float)
    steps = np.hypot(*np.diff(line, axis=0).T)
    run = np.concatenate(([0.0], np.cumsum(steps)))
    for s in np.arange(0.5 * pitch, run[-1], pitch):
        at = (np.interp(s, run, line[:, 0]), np.interp(s, run, line[:, 1]))
        blob(f, at, radius, radius, high)


# smoothing and grain -------------------------------------------------------------------------------------------------


def _box(a, r, axis):
    pad = [(0, 0), (0, 0)]
    pad[axis] = (r + 1, r)
    total = np.cumsum(np.pad(a, pad, mode="edge"), axis=axis, dtype=np.float64)
    n = a.shape[axis]
    return ((np.take(total, np.arange(2 * r + 1, 2 * r + 1 + n), axis=axis) - np.take(total, np.arange(n), axis=axis)) / (2 * r + 1)).astype(np.float32)


def blur(a, points: float):
    """Smoothed over about `points` points (three running means, close to a bell)."""
    r = max(1, int(round(points)))
    for _ in range(3):
        a = _box(_box(a, r, 0), r, 1)
    return a


def sample(a, rows, cols):
    """`a` between its points, at fractional rows and columns."""
    r = np.clip(rows, 0.0, a.shape[0] - 1.001)
    c = np.clip(cols, 0.0, a.shape[1] - 1.001)
    r0, c0 = r.astype(np.int32), c.astype(np.int32)
    fr, fc = (r - r0).astype(np.float32), (c - c0).astype(np.float32)
    return (a[r0, c0] * (1 - fr) * (1 - fc) + a[r0, c0 + 1] * (1 - fr) * fc + a[r0 + 1, c0] * fr * (1 - fc) + a[r0 + 1, c0 + 1] * fr * fc)


def grain(shape, size: float, rng):
    """Clouds of about `size` points across, mean 0 and spread 1."""
    small = (max(4, int(shape[0] / size * 3) + 3), max(4, int(shape[1] / size * 3) + 3))
    cloud = blur(rng.standard_normal(small).astype(np.float32), 1)
    rows = np.linspace(0, small[0] - 1.01, shape[0], dtype=np.float32)[:, None]
    cols = np.linspace(0, small[1] - 1.01, shape[1], dtype=np.float32)[None, :]
    cloud = sample(cloud, np.broadcast_to(rows, shape), np.broadcast_to(cols, shape))
    return (cloud - cloud.mean()) / max(float(cloud.std()), 1e-9)


def step(low, high, x):
    t = np.clip((x - low) / (high - low), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


# filigree ------------------------------------------------------------------------------------------------------------

STEM, RELIEF, SUNK = 0.14, 1.5, 0.45          # the stem's half width (cm), its height and the ground's depth (mm)


def rounds(long, low, high, rng, first=0.25):
    """A row of unequal rounds along a band, each as (x, y, radius, turn): the stem winds over one and under the next."""
    largest = 0.5 * (high - low) - 0.2
    made, x, turn, r = [], first, 1 if rng.random() < 0.5 else -1, largest * rng.uniform(0.78, 1.0)
    x += r
    while x + r < long - 0.2:
        y = low + 0.2 + r + rng.random() * (high - low - 0.4 - 2 * r)
        made.append((x, y, r, turn))
        nxt = largest * rng.uniform(0.74, 1.0)
        x += (r + nxt) * rng.uniform(1.10, 1.24)
        r, turn = nxt, -turn
    return made


def scroll(f, made, rng, low, high, fill=0.5):
    """The stem round a row of rounds, a spiral in each, and leaves until `fill` of the ground between is gold."""
    stems = []                                 # (place, direction, the side that is free) along everything drawn
    crossing = [None]
    for (x1, y1, r1, turn), (x2, y2, r2, _) in zip(made[:-1], made[1:], strict=True):
        along = np.array((x2 - x1, y2 - y1))
        d = float(np.hypot(*along))
        u = along / d
        n = np.array((-u[1], u[0]))
        cos = (r1 + r2) / d
        crossing.append(u * cos + turn * n * math.sqrt(max(0.0, 1.0 - cos * cos)))
    crossing.append(None)
    path, radii = [], []
    for k, (x, y, r, turn) in enumerate(made):
        centre = np.array((x, y))
        arrive, leave = crossing[k], crossing[k + 1]
        a1 = math.atan2(-arrive[1], -arrive[0]) if arrive is not None else None
        a2 = math.atan2(leave[1], leave[0]) if leave is not None else None
        if a1 is None:
            a1 = (a2 if a2 is not None else 0.0) + turn * 2.6
        if a2 is None:
            a2 = a1 - turn * 1.6
        while (a1 - a2) * turn < 0:
            a2 -= turn * 2 * math.pi
        while (a1 - a2) * turn > 2 * math.pi:
            a2 += turn * 2 * math.pi
        angles = np.linspace(a1, a2, max(4, int(abs(a1 - a2) * r / 0.08)))
        arc = centre + r * np.stack((np.cos(angles), np.sin(angles)), 1)
        thin = STEM * (0.55 if k == 0 else 1.0)
        path += list(arc)
        radii += list(np.linspace(thin, STEM, len(arc)))
        stems += [(p, np.array((math.sin(a), -math.cos(a))) * turn, float(turn)) for p, a in zip(arc[::3], angles[::3], strict=False)]
        # the spiral leaves the stem where the stem leaves the round, and winds in
        turns = rng.uniform(1.15, 1.6) * 2 * math.pi
        phi = np.linspace(0.0, turns, int(turns * r / 0.06))
        shrink = r * (1.0 - 0.80 * (phi / turns) ** 0.8)
        spiral = centre + shrink[:, None] * np.stack((np.cos(a2 - turn * phi), np.sin(a2 - turn * phi)), 1)
        thick = STEM * (0.95 - 0.5 * phi / turns)
        wire(f, spiral, thick, RELIEF * (0.95 - 0.25 * phi / turns))
        stems += [(p, np.array((math.sin(a), -math.cos(a))) * turn, float(turn)) for p, a in zip(spiral[8::5], (a2 - turn * phi)[8::5], strict=False)]
        end, kind = spiral[-1], rng.integers(3)
        if kind == 0:
            blob(f, end, 0.2, 0.2, RELIEF * 1.25)
        else:
            petals = 5 if kind == 1 else 3
            start = rng.random() * 6.28 if kind == 1 else a2 - turn * turns - turn * 1.2
            for p in range(petals):
                leaf(f, end, start + (p - (petals - 1) / 2) * (6.283 / petals if kind == 1 else 0.75), 0.36 * r + 0.14, 0.2 * r + 0.1, RELIEF, lobes=0)
            blob(f, end, 0.13, 0.13, RELIEF * 1.3)
    wire(f, np.array(path), np.array(radii), RELIEF)
    for k in range(1, len(made)):                # the straight pieces between two rounds bear leaves on both sides
        a = np.array(made[k - 1][:2]) + made[k - 1][2] * crossing[k]
        b = np.array(made[k][:2]) - made[k][2] * crossing[k]
        way = (b - a) / max(float(np.hypot(*(b - a))), 1e-9)
        for share in (0.3, 0.7):
            stems += [(a + (b - a) * share, way, side) for side in (1.0, -1.0)]
    grow(f, stems, rng, low, high, fill, largest=0.42 * (high - low))


def grow(f, stems, rng, low, high, fill, largest):
    """Leaves from the stems into whatever room is left, the large ones first."""
    rows = slice(int(low / f.step), int(high / f.step))
    for size in (1.0, 0.8, 0.62, 0.48, 0.38, 0.3):
        long = largest * size
        if long < 0.28:
            break
        for _ in range(len(stems) * 3):
            if f.gold[rows].mean() >= fill:
                return
            at, way, free = stems[rng.integers(len(stems))]
            side = free * (1.0 if rng.random() < 0.75 else -1.0)
            angle = math.atan2(way[1], way[0]) + side * rng.uniform(0.5, 1.15)
            wide = long * rng.uniform(0.46, 0.6)
            c, s = math.cos(angle), math.sin(angle)
            ahead, across = np.array((c, s)), np.array((-s, c))
            first = (STEM + 0.09) / long                     # the leaf may touch its own stem and nothing else
            spots = [at + ahead * long * max(t, first) + across * wide * w for t, w in
                     ((0.0, 0), (0.5, 0), (0.7, 0), (0.9, 0), (1.06, 0), (0.45, 0.62), (0.45, -0.62), (0.7, 0.5), (0.7, -0.5), (0.3, 0.3), (0.3, -0.3))]
            spots = np.array(spots)
            if spots[:, 1].min() < low + 0.05 or spots[:, 1].max() > high - 0.05 or spots[:, 0].min() < 0.08 or spots[:, 0].max() > f.wide - 0.08:
                continue
            if f.at(spots).max() > 0.05:
                continue
            leaf(f, at, angle, long, wide, RELIEF * (0.75 + 0.25 * size), lobes=int(rng.integers(2, 5)) if long > 0.6 else 0)


def band(long: float, wide: float, seed: int, axis: bool = False, fill: float = 0.5, step: float = STEP, point: float = 0.0) -> Field:
    """A border `long` by `wide` cm. y = 0 is the plate's edge: a plain line and a twisted cord, then the sunk ground
    with the filigree, then a row of beads. With `axis`, y = 0 is a line the band is mirrored at (the middle ridge).
    `point` cm of its far end narrow to a point, as a smith ends a band that stops on a bare plate."""
    f = Field(long, wide, step)
    rng = np.random.default_rng(seed)
    low, high = (0.0 if axis else 0.66), wide - 0.5
    rows = slice(int(low / step), int(high / step))
    f.h[rows] = -SUNK
    f.ground[rows] = 1.0
    scroll(f, rounds(long, low - (0.12 if axis else 0.0), high, rng), rng, low, high, fill)
    if not axis:
        wire(f, [(0.0, 0.16), (long, 0.16)], 0.1, 1.1)
        wire(f, [(0.0, 0.42), (long, 0.42)], 0.14, 1.6, twist=0.55)
    beads(f, [(0.0, wide - 0.27), (long, wide - 0.27)], 0.12, 0.3, 1.3)
    cut(f, [(0.0, wide - 0.05), (long, wide - 0.05)], 0.07, 0.3)
    dots = grain(f.h.shape, 2.2, rng) > 1.15                        # the ground is punched, point beside point
    f.h -= 0.14 * blur(dots.astype(np.float32), 1) * f.ground * (f.gold < 0.3)
    f.ground *= f.gold < 0.5
    if point:
        x = (np.arange(f.h.shape[1]) + 0.5) * step
        limit = wide * np.clip((long - x) / point, 0.0, 1.0) ** 0.6
        beyond = (np.arange(f.h.shape[0])[:, None] + 0.5) * step > limit[None, :]
        for layer in (f.h, f.gold, f.ground):
            layer[beyond] = 0.0
        end = x > long - point
        wire(f, np.stack((x[end], np.maximum(limit[end] - 0.13, 0.0)), 1)[::4], 0.11, 1.4)
    return f


def etched(long: float, wide: float, seed: int, step: float = STEP, like: float = 3.7, **more) -> Field:
    """A smith's real border: a gilded strip 12 to 20 mm wide that stands `STANDS` mm over the plate, its filigree CUT INTO it: `band` drawn
    `like` cm wide and made as small as `wide`, its leaves level with the strip's edges and its ground cut half a millimetre down."""
    small = wide / like
    if "point" in more:
        more["point"] = more["point"] / small
    f = band(long / small, like, seed, step=step / small, **more)
    f.wide, f.tall, f.step = long, wide, step
    lies = (f.gold > 0.02) | (f.ground > 0.02)
    f.h = np.where(lies, STANDS * (0.62 + 0.38 * np.clip(f.h / 1.4, -1.0, 1.0)), 0.0).astype(np.float32)
    return f


STANDS = 1.0          # how far a gilded border stands over the iron, mm (`real_surfaces.md`, part 3)


def lay(sheet: Field, strip: Field, line, inner: float = 1.0, start: float = 0.0, inset: float = 0.0) -> None:
    """Bend a band along a line of the sheet (cm): its x runs along the line, its y from the line to the side `inner`
    (+1 is left of the way the line runs). Where something already lies, it stays."""
    line = np.asarray(line, dtype=float)
    near = np.full(sheet.h.shape, 1e9, np.float32)
    along = np.zeros(sheet.h.shape, np.float32)
    left = np.zeros(sheet.h.shape, np.float32)
    run = -start
    for a, b in zip(line[:-1], line[1:], strict=True):
        long = float(np.hypot(*(b - a)))
        w = strip.tall + inset + sheet.step
        got = sheet.box(min(a[0], b[0]) - w, min(a[1], b[1]) - w, max(a[0], b[0]) + w, max(a[1], b[1]) + w)
        if got is not None and long > 1e-9:
            part, x, y = got
            dx, dy = (b - a) / long
            t = np.clip(((x - a[0]) * dx + (y - a[1]) * dy) / long, 0.0, 1.0)
            d = np.hypot(x - a[0] - t * long * dx, y - a[1] - t * long * dy)
            better = d < near[part]
            near[part] = np.where(better, d, near[part])
            along[part] = np.where(better, run + t * long, along[part])
            left[part] = np.where(better, (y - a[1]) * dx - (x - a[0]) * dy, left[part])
        run += long
    near -= inset
    where = (near > 0) & (near < strip.tall - strip.step) & (left * inner > 0) & (along > 0) & (along < strip.wide) & ~sheet.taken
    rows, cols = near[where] / strip.step - 0.5, along[where] / strip.step - 0.5
    for name in ("h", "gold", "ground"):
        getattr(sheet, name)[where] = sample(getattr(strip, name), rows, cols)
    sheet.taken |= where


def set_in(sheet: Field, piece: Field, corner) -> None:
    """A finished field (a crest) laid into the sheet with its lower left corner at a place; it takes its room."""
    r0, c0 = int(round(corner[1] / sheet.step)), int(round(corner[0] / sheet.step))
    part = (slice(r0, r0 + piece.h.shape[0]), slice(c0, c0 + piece.h.shape[1]))
    there = (piece.gold > 0.02) | (piece.h > 0.05)
    for name in ("h", "gold", "ground"):
        getattr(sheet, name)[part] = np.where(there, getattr(piece, name), getattr(sheet, name)[part])
    sheet.taken[part] |= there


# wear ----------------------------------------------------------------------------------------------------------------


def worn(f: Field, seed: int, inside=None, dents: int = 9, scratches: int = 140, rust: float = 1.0, rub: float = 1.0, spots=(), tone: float = 1.0) -> dict:
    """Use and age, made from the height itself: hammer marks on the bare iron, dents, scratches; the gold rubbed off
    where an edge stands highest; dirt where the form is deepest; rust along the plate's edge, at the foot of the borders
    and under the rivets (`spots`, cm), running down in fine streaks, and in the open middle only pin holes.
    Answers the layers a material reads, each [rows, columns]: colour (linear), metal, rough, height (mm), and the masks."""
    rng = np.random.default_rng(seed)
    shape, per = f.h.shape, 1.0 / f.step
    inside = np.ones(shape, bool) if inside is None else inside
    bare = (1.0 - np.clip(f.gold * 2, 0, 1)) * (1.0 - f.ground)
    fine, middle, broad = grain(shape, 0.12 * per, rng), grain(shape, 0.5 * per, rng), grain(shape, 2.6 * per, rng)
    h = f.h + 0.012 * grain(shape, 0.9 * per, rng) * bare + (0.006 + 0.014 * np.clip(f.gold, 0, 1)) * fine
    for _ in range(dents):
        at, r, deep = (rng.random() * f.wide, rng.random() * f.tall), rng.uniform(0.35, 1.3), rng.uniform(0.25, 0.8)
        got = f.box(at[0] - 3 * r, at[1] - 3 * r, at[0] + 3 * r, at[1] + 3 * r)
        if got is not None:
            part, x, y = got
            h[part] -= deep * np.exp(-((x - at[0]) ** 2 + (y - at[1]) ** 2) / (r * r))
    marks = Field(f.wide, f.tall, f.step)
    for _ in range(scratches):
        at = np.array((rng.random() * f.wide, rng.random() * f.tall))
        angle = rng.choice((0.9, -0.5, 2.2)) + rng.normal(0, 0.25)
        long = rng.uniform(0.6, 6.0) * rng.random() ** 0.7 + 0.4
        bend = at + 0.5 * long * np.array((math.cos(angle), math.sin(angle))) + rng.normal(0, 0.04 * long, 2)
        cut(marks, [at, bend, at + long * np.array((math.cos(angle), math.sin(angle)))], rng.uniform(0.02, 0.045), -rng.uniform(0.04, 0.11))
    scratch = marks.h
    h = h - scratch
    edge = h - blur(h, 0.045 * per)                                   # above its surroundings: a crest of the form
    hollow = np.clip(blur(h, 0.10 * per) - h, 0.0, None)              # below them
    deep = np.clip(blur(hollow, 0.12 * per) * 2.2, 0.0, 1.0)
    tall = np.clip(blur(np.clip(f.h, 0, None), 0.25 * per) / 9.0, 0.0, 1.0)      # what stands far out is touched first
    rubbed = step(0.2, 0.42, (edge + 0.07 * middle + 0.05 * broad + 0.22 * tall + scratch * 1.5) * rub) * (f.gold > 0.3)
    gold = np.clip(f.gold, 0, 1) * (1.0 - rubbed)
    rim = 1.0 - np.clip(blur(inside.astype(np.float32), 0.5 * per), 0, 1) if not inside.all() else np.zeros(shape, np.float32)
    foot = np.clip(blur((f.taken | (f.ground > 0)).astype(np.float32), 0.18 * per), 0, 1)
    source = 1.5 * rim + 1.7 * foot * (1.0 - foot) * bare + 0.6 * deep            # the edge, the iron just beside a border, the hollows
    for at in spots:
        got = f.box(at[0] - 1.5, at[1] - 2.0, at[0] + 1.5, at[1] + 1.5)
        if got is not None:
            part, x, y = got
            source[part] += 1.5 * np.exp(-((x - at[0]) ** 2 + (y - at[1] + 0.35) ** 2) / 0.2)
    threads = grain((max(8, shape[0] // 12), shape[1]), 0.05 * per, rng)             # clouds drawn out downwards
    threads = sample(threads, np.broadcast_to(np.linspace(0, threads.shape[0] - 1.01, shape[0], dtype=np.float32)[:, None], shape),
                     np.broadcast_to(np.arange(shape[1], dtype=np.float32)[None, :], shape))
    source = source * np.clip(0.3 + 0.55 * threads + 0.2 * fine + 0.35 * broad, 0.0, None)
    for row in range(shape[0] - 2, -1, -1):                                         # it runs down: row 0 is the plate's lower edge
        source[row] = np.maximum(source[row], source[row + 1] * 0.955)
    pins = blur((grain(shape, 0.035 * per, rng) > 3.1).astype(np.float32), 1) * 3.0 * bare
    rusty = np.clip(step(0.62, 1.05, source * rust) * (1.0 - 0.85 * gold) * (1.0 - 0.5 * f.ground) + np.clip(pins, 0, 1) * (rust > 0), 0, 1)
    grime = np.clip(step(0.06, 0.4, hollow + 0.04 * middle) + 0.6 * deep, 0, 1)
    polish = np.clip(edge * 3.5, 0, 1) * bare + np.clip(scratch * 9, 0, 1)
    colour = IRON[None, None, :] * (1.0 + 0.15 * broad + 0.07 * middle)[..., None] + polish[..., None] * 0.05
    rough = IRON_ROUGH + 0.03 * middle + 0.05 * fine - 0.2 * polish
    metal = np.ones(shape, np.float32)
    for mask, tint, r, m in ((f.ground, BLACK, 0.8, 0.25), (f.gold * rubbed, STEEL, 0.34, 1.0)):
        colour = colour * (1 - mask[..., None]) + tint * mask[..., None]
        rough, metal = rough * (1 - mask) + r * mask, metal * (1 - mask) + m * mask
    # the gold is old: in the grooves of ribs, ropes and vines half as bright, on the high points worn paler and smoother
    groove = np.clip(np.maximum(hollow * 4.0, 0.7 * np.clip(blur(h, 0.32 * per) - h, 0.0, None)), 0.0, 1.0)
    crest = step(0.10, 0.45, np.maximum(edge * 1.6, np.clip(h - blur(h, 0.32 * per), 0.0, None)) + 0.08 * middle) * (1.0 - groove)
    gilt = GOLD[None, None, :] * tone * (1.0 + 0.16 * broad + 0.10 * middle + 0.06 * fine)[..., None] * (1.0 - 0.55 * groove)[..., None]      # `tone` below 1: a large smooth gilded form is seen darker, or it is yellow plastic
    gilt = gilt * (1.0 - 0.35 * crest)[..., None] + PALE[None, None, :] * tone * (0.35 * crest)[..., None]
    colour = colour * (1 - gold[..., None]) + gilt * gold[..., None]
    rough = rough * (1 - gold) + (GOLD_ROUGH + 0.04 * middle + 0.2 * groove - 0.12 * crest) * gold
    metal = metal * (1 - 0.3 * gold)                                  # gilding is thin and old: seven tenths metal
    for mask, tint, r, m in ((grime * (0.85 - 0.5 * gold), DIRT, 0.85, 0.0), (rusty, RUST * 1.0, 0.92, 0.05)):      # gold in a groove is dull, not black
        shade = tint[None, None, :] * (1.0 + 0.3 * fine)[..., None]
        colour = colour * (1 - mask[..., None]) + shade * mask[..., None]
        rough, metal = rough * (1 - mask) + r * mask, metal * (1 - mask) + m * mask
    colour = colour * (1.0 - 0.45 * deep)[..., None]
    return {"colour": np.clip(colour, 0, 1), "metal": np.clip(metal, 0, 1), "rough": np.clip(rough, 0.05, 1), "height": h + 0.06 * rusty * fine,
            "gold": gold, "rust": rusty, "rubbed": rubbed * f.gold, "inside": inside, "form": f.h, "gilt": f.gold, "ground": f.ground, "per": 1.0 / f.step}


LEATHER = np.array((0.030, 0.017, 0.010), np.float32)
THREAD = np.array((0.20, 0.15, 0.085), np.float32)


def leathern(f: Field, seed: int, colour=LEATHER, creases: int = 30) -> dict:
    """Leather, from the field's height: `h` its tooling, edges and stitches (mm), `gold` the waxed thread, `ground` the
    punched holes. Pores, creases across it, the raised parts rubbed lighter, dirt in the tooling. The same layers as `worn`."""
    rng = np.random.default_rng(seed)
    shape, per = f.h.shape, 1.0 / f.step
    fine, middle, broad = grain(shape, 0.05 * per, rng), grain(shape, 0.4 * per, rng), grain(shape, 2.5 * per, rng)
    marks = Field(f.wide, f.tall, f.step)
    for _ in range(creases):
        at = np.array((rng.random() * f.wide, rng.random() * f.tall))
        angle = math.pi / 2 + rng.normal(0, 0.5)
        long = rng.uniform(0.3, 1.6)
        cut(marks, [at, at + long * np.array((math.cos(angle), math.sin(angle)))], rng.uniform(0.03, 0.06), -rng.uniform(0.05, 0.14))
    h = f.h + 0.035 * fine + 0.05 * middle - marks.h
    edge = h - blur(h, 0.05 * per)
    hollow = np.clip(blur(h, 0.08 * per) - h, 0.0, None)
    rubbed = np.clip(edge * 5 + 0.25 * broad, 0, 1)
    tint = colour[None, None, :] * (1.0 + 0.3 * broad + 0.12 * middle + 0.1 * fine)[..., None] * (1.0 + 1.6 * rubbed)[..., None]
    tint = tint * (1.0 - np.clip(hollow * 4 + marks.h * 4, 0, 0.8))[..., None]
    thread, holes = np.clip(f.gold, 0, 1)[..., None], np.clip(f.ground, 0, 1)[..., None]
    tint = tint * (1 - thread) + THREAD * (1.0 + 0.2 * fine)[..., None] * thread
    tint = tint * (1 - holes) + BLACK * holes
    rough = np.clip(0.66 + 0.06 * fine - 0.16 * rubbed + 0.15 * thread[..., 0], 0.05, 1)
    zero = np.zeros(shape, np.float32)
    return {"colour": np.clip(tint, 0, 1), "metal": zero, "rough": rough, "height": h, "gold": zero, "rust": zero, "rubbed": zero, "inside": np.ones(shape, bool),
            "form": f.h, "gilt": f.gold, "ground": f.ground, "per": 1.0 / f.step}


def seen(colour):
    """Linear colour as the bytes of a picture."""
    c = np.clip(colour, 0, 1)
    return (np.where(c < 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055) * 255 + 0.5).astype(np.uint8)


CHASED, CHASED_ROUND = 1.2, 0.10        # `pictures`: mm that the blue of `_marks` stands for, and the cm round a point it is compared with


def pictures(layers: dict, folder, name: str, low: float = -3.0, high: float = 21.0) -> dict:
    """Write what a material reads: <name>_colour.png, <name>_surface.png (red metal, green roughness) and
    <name>_height.png (16 bits; `low` to `high` mm). Row 0 of a field is its lower edge, so the pictures are turned over.
    AND WHAT THE SMITH MADE, WITHOUT ANY WEAR, for a surface of photographed material (`player_iron_real.py`): <name>_form.png, the
    height as it was cut (16 bits, the same scale), and <name>_marks.png: red gilding (on leather: thread), green the blackened ground,
    blue how far a point lies over (above a half) or under what is round it, `CHASED` mm in all."""
    from PIL import Image

    form = np.clip((layers["form"] - low) / (high - low), 0, 1)
    Image.fromarray((form[::-1] * 65535 + 0.5).astype(np.uint16)).save(folder / f"{name}_form.png")
    per = max(1.0, CHASED_ROUND * layers["per"]) if "per" in layers else 4.0
    stands = np.clip(0.5 + (layers["form"] - blur(layers["form"], per)) / CHASED, 0, 1)
    marks = np.stack((np.clip(layers["gilt"], 0, 1), np.clip(layers["ground"], 0, 1), stands), -1)
    Image.fromarray((marks[::-1] * 255 + 0.5).astype(np.uint8)).save(folder / f"{name}_marks.png")

    Image.fromarray(seen(layers["colour"])[::-1]).save(folder / f"{name}_colour.png")
    surface = np.stack((layers["metal"], layers["rough"], layers["gold"]), -1)
    Image.fromarray((surface[::-1] * 255 + 0.5).astype(np.uint8)).save(folder / f"{name}_surface.png")
    height = np.clip((layers["height"] - low) / (high - low), 0, 1)
    Image.fromarray((height[::-1] * 65535 + 0.5).astype(np.uint16)).save(folder / f"{name}_height.png")
    return {"low": low, "high": high}
