"""The clothes' own pictures: colour (with the holes between loose threads), the folds and threads, and shade and roughness.

    python tools/models/player_clothes_paint.py <work folder> Man [size=2048]

Reads paint_<Sex>.npz and game_<Sex>_Middle.npz (`player_clothes_game.py`) and writes soft_<Sex>_colour.png,
soft_<Sex>_normal.png (green up; the game wants it turned), soft_<Sex>_orm.png and places_<Sex>.npz (where each island lies).
Everything is made here from numbers: no photograph, nobody else's picture.

Each island is painted by itself in centimetres of its cloth. The folds come from the net that fell: its surface at every
point of the picture, with threads, seams and patches raised on it, is read against the light net's surface there.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

SCALE = {"shirt": 1.0, "trousers": 0.88, "wraps": 0.8, "cord": 0.95}     # how fine each is drawn beside the shirt
EDGE = 4                    # points round every island that carry its own edge on
#: albedo as light, not as the screen shows it
LINEN, LINEN_PATCH, GRIME = np.array((0.505, 0.436, 0.342)), np.array((0.265, 0.188, 0.125)), np.array((0.09, 0.066, 0.046))
WOOL, UNDER, DUST = np.array((0.125, 0.100, 0.082)), np.array((0.040, 0.029, 0.022)), np.array((0.225, 0.185, 0.138))
STRIP, HEMP, LEATHER = np.array((0.415, 0.364, 0.289)), np.array((0.27, 0.20, 0.125)), np.array((0.07, 0.048, 0.034))
THREAD = np.array((0.52, 0.44, 0.33))


def smooth(x, low, high):
    t = np.clip((x - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def noise(seed, u, v, size, octaves=3, rough=0.5):
    """Quiet noise about 0, most between -1 and 1, over places in cm; `size` is its largest wave, or (along u, along v)."""
    su, sv = size if isinstance(size, tuple) else (size, size)
    u, v = np.asarray(u, np.float32) / su, np.asarray(v, np.float32) / sv
    out, share, total = 0.0, 1.0, 0.0
    for k in range(octaves):
        turn = 0.0 if isinstance(size, tuple) else 0.6 + 0.9 * k              # turned, or the squares it is made from are seen
        way = np.random.default_rng(1000 * seed + k).uniform(0, 2 * np.pi, (256, 256)).astype(np.float32)
        a = (np.cos(turn) * u + np.sin(turn) * v) * 2 ** k + 17.3 * k + 0.37
        b = (np.cos(turn) * v - np.sin(turn) * u) * 2 ** k + 5.1 * k + 0.41
        i, j = np.floor(a).astype(int), np.floor(b).astype(int)
        x, y = a - i, b - j
        s, t = x ** 3 * (x * (6 * x - 15) + 10), y ** 3 * (y * (6 * y - 15) + 10)

        def corner(di, dj, i=i, j=j, x=x, y=y, way=way):
            w = way[(j + dj) % 256, (i + di) % 256]
            return np.cos(w) * (x - di) + np.sin(w) * (y - dj)

        out = out + share * ((corner(0, 0) * (1 - s) + corner(1, 0) * s) * (1 - t) + (corner(0, 1) * (1 - s) + corner(1, 1) * s) * t)
        total += share
        share *= rough
    return out / total * 2.4


def without_holes(a):
    """A grid with its empty places filled from their neighbours, so that a curve through them does not break."""
    a = a.copy()
    while np.isnan(a).any():
        pad = np.pad(a, 1, constant_values=np.nan)
        near = np.stack([pad[:-2, 1:-1], pad[2:, 1:-1], pad[1:-1, :-2], pad[1:-1, 2:]])
        count = (~np.isnan(near)).sum(0)
        mean = np.nansum(near, 0) / np.maximum(count, 1)
        a = np.where(np.isnan(a) & (count > 0), mean, a)
    return a


def cubic(a, at, axis):
    """A smooth curve through the grid's rows (axis 0) or columns (axis 1), read at the places `at`."""
    a = np.moveaxis(a, axis, 0)
    n = len(a)
    i = np.clip(np.floor(at).astype(int), 0, n - 2)
    t = (at - i)[(slice(None),) + (None,) * (a.ndim - 1)]
    before = np.where((i > 0)[(slice(None),) + (None,) * (a.ndim - 1)], a[np.maximum(i - 1, 0)], 2 * a[0] - a[1])
    after = np.where((i < n - 2)[(slice(None),) + (None,) * (a.ndim - 1)], a[np.minimum(i + 2, n - 1)], 2 * a[-1] - a[-2])
    p, q = a[i], a[i + 1]
    out = 0.5 * (2 * p + (q - before) * t + (2 * before - 5 * p + 4 * q - after) * t ** 2 + (3 * p - before - 3 * q + after) * t ** 3)
    return np.moveaxis(out, 0, axis)


def straight(a, r, c):
    i, j = np.clip(np.floor(r).astype(int), 0, len(a) - 2), np.clip(np.floor(c).astype(int), 0, a.shape[1] - 2)
    s, t = np.clip(r - i, 0, 1), np.clip(c - j, 0, 1)
    s, t = s.reshape(-1, 1, *(1,) * (a.ndim - 2)), t.reshape(1, -1, *(1,) * (a.ndim - 2))
    lo = a[i][:, j] * (1 - t) + a[i][:, j + 1] * t
    hi = a[i + 1][:, j] * (1 - t) + a[i + 1][:, j + 1] * t
    return lo * (1 - s) + hi * s


class Island:
    """One piece laid flat: its rows and columns in cm, and what is known at each of them."""

    def __init__(self, told, k):
        self.piece, self.name = str(told["names"][k]).split("|")
        self.place, self.air, self.fold = told[f"{k}_place"], told[f"{k}_air"], told[f"{k}_fold"]
        self.open = np.isnan(self.air)
        self.below = 2 if self.piece == "shirt" else 0             # two rows more for the fringe
        with np.errstate(invalid="ignore"):
            up = np.nanmean(np.linalg.norm(np.diff(self.place, axis=0), axis=2), 1)
            along = np.nanmean(np.linalg.norm(np.diff(self.place, axis=1), axis=2), 0)
        up, along = np.nan_to_num(up, nan=np.nanmean(up)), np.nan_to_num(along, nan=np.nanmean(along))
        if self.piece == "wraps":
            up[0] = 0.35
        self.v = np.concatenate([[0], np.cumsum(up)]) + self.below
        self.u = np.concatenate([[0], np.cumsum(along)])
        self.size = np.array([self.u[-1], self.v[-1]])

    def at(self, r, c):
        """Row and column of the fine net -> cm in the flat piece; rows under 0 are the fringe."""
        v = np.where(np.asarray(r) < 0, self.below * (1 + np.asarray(r) / max(self.below, 1)), np.interp(r, np.arange(len(self.v)), self.v))
        return np.interp(c, np.arange(len(self.u)), self.u), v


def packed(sizes, size):
    """Where each rectangle (cm) goes in the picture, and how many points a cm gets: the lowest place first, the largest piece first."""
    order = sorted(range(len(sizes)), key=lambda k: -sizes[k][1] * 1000 - sizes[k][0])
    grain = 4
    low, high, best = 2.0, 60.0, None
    for _ in range(14):
        fine = 0.5 * (low + high)
        line, places = np.zeros(size // grain, int), {}
        for k in order:
            w, h = (int(np.ceil((s * fine + 2 * EDGE) / grain)) for s in sizes[k])
            if w > len(line):
                break
            tops = np.lib.stride_tricks.sliding_window_view(line, w).max(1)
            x = int(np.argmin(tops))
            if tops[x] + h > len(line):
                break
            places[k] = x * grain, int(tops[x]) * grain
            line[x: x + w] = tops[x] + h
        if len(places) == len(sizes):
            low, best = fine, (places, fine)
        else:
            high = fine
    return best


def to_line(p, line):
    """For points of the picture: how far from a line in space, and how far along it (cm)."""
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
    fine = np.arange(0, run[-1], 0.25)
    line = np.stack([np.interp(fine, run, line[:, k]) for k in range(3)], 1).astype(np.float32)
    q = p.reshape(-1, 3).astype(np.float32)
    d, s = np.full(len(q), 99.0, np.float32), np.zeros(len(q), np.float32)
    near = np.flatnonzero(np.linalg.norm(q - np.clip(q, line.min(0), line.max(0)), axis=1) < 4)
    for a in range(0, len(near), 20000):
        n = near[a: a + 20000]
        all_d = ((q[n, None] - line[None]) ** 2).sum(2)
        k = all_d.argmin(1)
        d[n], s[n] = np.sqrt(all_d[np.arange(len(n)), k]), fine[k]
    return d.reshape(p.shape[:2]), s.reshape(p.shape[:2])


def weave(u, v, a_cm, seed, slub=0.5):
    """Plain cloth: threads one over the other, none as thick as its neighbour. Height 0 to 1, and each place's thread tint about 0."""
    u = u / a_cm + 0.35 * noise(seed, u, v, 6, 2)
    v = v / a_cm + 0.35 * noise(seed + 1, u * a_cm, v, 6, 2)
    i, j = np.floor(u), np.floor(v)
    r = np.random.default_rng(seed)
    ti, tj = np.clip(r.normal(0, 0.8, (2, 2048)), -1.2, 1.2)
    over = (i + j) % 2
    warp = np.sin(np.pi * (u - i)) ** 0.7 * (0.55 + 0.45 * np.sin(np.pi * (v - j)))
    weft = np.sin(np.pi * (v - j)) ** 0.7 * (0.55 + 0.45 * np.sin(np.pi * (u - i)))
    thick_i = ti[i.astype(int) % 2048] + noise(seed + 2, i * 3.7, v, (1, 14), 2)
    thick_j = tj[j.astype(int) % 2048] + noise(seed + 3, u, j * 3.7, (14, 1), 2)
    top = np.where(over > 0, warp * (1 + 0.12 * slub * thick_i), weft * (1 + 0.12 * slub * thick_j))
    return top, np.where(over > 0, thick_i, thick_j) * slub


def stitches(d, s, at, long, gap, thick, seed=0):
    """A sewn line `at` cm beside an edge: how much of each place is thread, 0 to 1."""
    k = np.floor(s / (long + gap))
    way = s - k * (long + gap)
    lean = np.random.default_rng(seed).uniform(-1, 1, 512)[k.astype(int) % 512]
    line = np.abs(d - at - 0.06 * lean - 0.05 * (way / long - 0.5) * lean)
    return smooth(line, thick, 0.45 * thick) * smooth(way, 0, 0.1) * smooth(way, long, long - 0.1)


class Paint:
    """What is painted on one island: colour, height over the cloth (cm), roughness, and how much is there."""

    def __init__(self, u, v, colour):
        self.u, self.v = u, v
        self.colour = np.broadcast_to(colour, (*u.shape, 3)).astype(np.float32).copy()
        self.height, self.rough, self.there = np.zeros_like(u), np.full_like(u, 0.92), np.ones_like(u)
        self.folds = np.ones_like(u)                     # how much of the fallen net's own folds is drawn

    def over(self, colour, share):
        share = np.clip(share, 0, 1)[..., None]
        self.colour = self.colour * (1 - share) + np.asarray(colour) * share

    def times(self, by):
        self.colour = self.colour * np.maximum(by, 0.02)[..., None]


def patch(paint, middle, half, turn, colour, seed, thread, fine=0.2):
    """A mended place: another cloth sewn on by hand with large stitches, the cloth round it a little drawn together."""
    u, v = paint.u - middle[0], paint.v - middle[1]
    c, s = np.cos(turn), np.sin(turn)
    a, b = c * u + s * v, -s * u + c * v
    a = a + 0.35 * noise(seed, u, v, 5, 2)
    b = b + 0.35 * noise(seed + 1, u, v, 5, 2)
    inside = np.minimum(half[0] - np.abs(a), half[1] - np.abs(b))
    on = smooth(inside, -0.05, 0.08)
    h, tint = weave(a, b, fine, seed + 2)
    own = np.asarray(colour) * (0.62 + 0.45 * h + 0.10 * tint + 0.16 * noise(seed + 5, u, v, 5))[..., None]
    paint.colour = paint.colour * (1 - on[..., None]) + own * on[..., None]
    paint.height = paint.height * (1 - on) + on * (0.13 + 0.035 * h - 0.07 * smooth(inside, 0.8, 0.0))
    paint.times(1 - 0.5 * smooth(np.abs(inside + 0.13), 0.22, 0.02))                  # the shadow at its edge
    flat = np.abs(a) / half[0] > np.abs(b) / half[1]
    along = np.where(flat, b, a)
    k = np.floor(along / 0.95)
    lean = np.random.default_rng(seed).uniform(-1, 1, 256)[(k.astype(int) + 60 * flat) % 256]
    line = np.abs(along - (k + 0.5) * 0.95 - 0.16 * lean - 0.25 * inside)
    sewn = smooth(line, 0.15, 0.07) * smooth(np.abs(inside + 0.02 + 0.08 * lean), 0.48, 0.40)
    paint.over(thread, 0.9 * sewn)
    paint.height += 0.09 * sewn
    ring = np.exp(-np.maximum(-inside, 0) / 1.1) * (inside < 0)
    paint.height += 0.05 * ring * np.sin(2 * np.pi * along / 1.9 + 2 * lean)
    return inside


def shirt(paint, island, p, r, c, cord_at):
    """Coarse undyed linen, worn for years: darker towards the hem and under the arms, sewn at the edges, frayed below, mended once."""
    u, v, front = paint.u, paint.v, island.name == "front"
    seed = 10 if front else 30
    h, tint = weave(u, v, 0.27, seed, 0.8)
    paint.height += 0.05 * h
    blot = noise(seed + 5, u, v, 17, 4)
    paint.times(0.60 + 0.42 * h + 0.05 * tint + 0.17 * blot + 0.07 * noise(seed + 6, u, v, 2.5, 3))
    paint.over(paint.colour * (1.08, 0.97, 0.80), 0.5 * smooth(noise(seed + 7, u, v, 26, 3), 0.0, 0.8))         # yellowed in places
    hem = v - island.below
    paint.over(GRIME * 1.5, 0.72 * smooth(hem + 7 * noise(seed + 8, u, v, 9, 3), 20, 0))
    z = p[..., 2]
    paint.over(GRIME * 1.9, 0.45 * np.exp(-((z - cord_at) / 3.2) ** 2) * (0.7 + 0.5 * noise(seed + 9, u, v, 4)))
    spots = smooth(noise(seed + 11, u, v, 11, 5, 0.6), 0.25, 0.8)
    paint.over(GRIME * 1.6, 0.45 * spots)
    # its edges: armholes and neck turned in and sewn twice
    grid, up = island.place, int(np.flatnonzero(island.open.any(1))[0]) - 1
    first = int(np.flatnonzero(~island.open[-1])[0])
    wide = grid.shape[1]
    left = np.vstack([grid[up, : first + 1], grid[up + 1:, first]])
    right = np.vstack([grid[up, : wide - first - 2: -1], grid[up + 1:, wide - 1 - first]])
    near, along = np.full(u.shape, 99.0), np.zeros(u.shape)
    for line in (left, right):
        line = line[~np.isnan(line).any(1)]
        d, s = to_line(p, line)
        near, along = np.where(d < near, d, near), np.where(d < near, s, along)
    top = grid[-1, first: wide - first]
    seam = np.concatenate([top[: (len(top) - 1) // 2 - 14 + 1][:0], top[(len(top) - 1) // 2 - 14: (len(top) - 1) // 2 + 15]])
    d_neck, s_neck = to_line(p, seam)
    if front:
        half = wide // 2
        low = grid.shape[0] - 1 - 24
        opened = grid[low:, half]
        d, s = to_line(p, opened)
        # the slit's two edges lie apart; each side is read from its own
        apart = np.abs(u - island.u[half])
        d = np.where(r > low, np.minimum(d, apart), 99.0)
        d_neck, s_neck = np.where(d < d_neck, d, d_neck), np.where(d < d_neck, s + 100, s_neck)
    for d, s, n in ((near, along, 1), (d_neck, s_neck, 2)):
        paint.over(GRIME * 2.0, 0.42 * smooth(d + 0.6 * noise(seed + 13, u, v, 3), 2.6, 0.2))
        paint.height += 0.06 * smooth(d, 1.3, 1.1) - 0.05 * np.exp(-((d - 1.2) / 0.09) ** 2)
        paint.times(1 - 0.45 * np.exp(-((d - 1.24) / 0.10) ** 2) - 0.25 * smooth(d, 0.22, 0.0))
        for at in (0.35, 0.95):
            sewn = stitches(d, s, at, 0.45, 0.26, 0.08, n)
            paint.over(THREAD * (0.36 if at > 0.5 else 0.3), 0.8 * sewn)
            paint.height += 0.05 * sewn - 0.03 * np.exp(-((d - at) / 0.16) ** 2)
    paint.folds = 0.15 + 0.85 * smooth(np.minimum(near, d_neck), 0.3, 3.2)       # the light net's edges are drawn even: the fine one's rolls do not fit there
    # the seams at both sides
    side = np.minimum(u, u.max() - u)
    paint.height -= 0.09 * np.exp(-(side / 0.12) ** 2)
    paint.times(1 - 0.4 * np.exp(-(side / 0.14) ** 2))
    sewn = stitches(side, v, 0.5, 0.45, 0.3, 0.075, 5)
    paint.over(THREAD * 0.55, 0.7 * sewn * (v > 2))
    if front:
        c0 = np.interp(0.30 * (wide - 1), np.arange(wide), island.u)
        patch(paint, (c0, np.interp(0.80 * up, np.arange(len(island.v)), island.v)), (4.6, 3.9), 0.14, LINEN_PATCH, 60, THREAD * 0.95)
    # the hem: a torn edge, threads hanging from it
    torn = 0.35 + 0.8 * noise(seed + 15, u, v * 0, 5, 3) + 0.35 * noise(seed + 16, u, v * 0, 0.7, 2)
    solid = smooth(hem, torn - 0.06, torn + 0.06)
    k = u / 0.3 + 0.9 * noise(seed + 17, u, v, (2.0, 2.5), 2)
    n = np.floor(k)
    pick = np.random.default_rng(seed).uniform(0, 1, 1024)[n.astype(int) % 1024]
    thread = smooth(np.abs(k - n - 0.5), 0.34, 0.20) * (hem > torn - 0.2 - 1.9 * pick ** 1.5)
    paint.times(1 - 0.35 * smooth(hem - torn, 0.5, 0.0) * solid)
    paint.over(LINEN * 0.42 * (0.7 + 0.6 * pick)[..., None], (1 - solid))
    paint.height = paint.height * solid + (1 - solid) * 0.06 * thread
    paint.there = np.maximum(solid, thread)


def trousers(paint, island, p, knee, left):
    """Heavy dark wool: matted, faded where it rubs, dusty at the shins, one knee worn through, dark under the hole, with a square sewn round it."""
    u, v, seed = paint.u, paint.v, 70 if left else 90
    twill = np.sin(2 * np.pi * (u + v) / 0.52 + 1.1 * noise(seed, u, v, 1.5, 2))
    fuzz = noise(seed + 1, u, v, 0.55, 3, 0.7)
    paint.height += 0.022 * twill + 0.035 * fuzz
    paint.times(0.98 + 0.16 * twill + 0.22 * fuzz + 0.26 * noise(seed + 2, u, v, 14, 4))
    z = p[..., 2]
    dusty = smooth(z + 7 * noise(seed + 3, u, v, 8, 4), knee[2] + 13, knee[2] - 9)
    paint.over(DUST, 0.38 * dusty)
    before = p[..., 1] < np.nanmean(island.place[..., 1]) - 2
    rub = np.exp(-((z - knee[2] - 1) / 6.5) ** 2) * before * smooth(noise(seed + 4, u, v, 6, 3), -0.7, 0.5)
    paint.over(DUST * 0.9, 0.36 * rub)
    paint.over(DUST * 0.75, 0.22 * smooth(noise(seed + 5, u, v, 11, 4), 0.35, 0.9))
    side = np.abs(u - np.interp(16 * 2, np.arange(len(island.u)), island.u) if left else u - np.interp(len(island.u) - 1 - 16 * 2, np.arange(len(island.u)), island.u))
    paint.height -= 0.08 * np.exp(-(side / 0.12) ** 2) - 0.03 * np.exp(-((side - 0.5) / 0.3) ** 2)
    paint.times(1 - 0.35 * np.exp(-(side / 0.16) ** 2))
    paint.over(DUST * 0.8, 0.55 * stitches(side, v, 0.55, 0.5, 0.3, 0.085, 7))
    if not left:
        return
    level = np.where(np.abs(z - knee[2]) < 1.0, p[..., 1], 99)
    at = np.unravel_index(np.argmin(level), level.shape)
    a, b = u - u[at], v - v[at] - 0.5
    ragged = np.hypot(a / 3.3, b / 2.7) + 0.34 * noise(seed + 7, u, v, 2.4, 3) + 0.10 * noise(seed + 8, u, v, 0.5, 2)
    hole = smooth(ragged, 1.0, 0.93)
    h, tint = weave(0.96 * a + 0.28 * b, 0.96 * b - 0.28 * a, 0.25, seed + 9, 0.8)
    lining = UNDER * (0.6 + 0.5 * h + 0.12 * tint + 0.25 * noise(seed + 10, u, v, 4))[..., None]
    lining = lining * (0.45 + 0.55 * smooth(1.0 - ragged, 0.0, 0.16))[..., None]
    paint.colour = paint.colour * (1 - hole[..., None]) + lining * hole[..., None]
    paint.height = paint.height * (1 - hole) + hole * (0.04 * h - 0.16)
    frays = smooth(np.abs((b / 0.3 + noise(seed + 11, u, v, 1.6, 2)) % 1 - 0.5), 0.24, 0.12) * smooth(ragged, 0.72, 0.9) * smooth(ragged, 1.12, 0.98)
    paint.over(DUST * 0.75, 0.8 * frays)
    paint.height += 0.08 * frays
    inside = np.minimum(5.4 - np.abs(a + 0.3 * noise(seed + 12, u, v, 5)), 5.0 - np.abs(b + 0.3 * noise(seed + 13, u, v, 5)))      # where the cloth behind is sewn on
    along = np.where(np.abs(a) / 5.4 > np.abs(b) / 5.0, b, a)
    sewn = stitches(np.abs(inside), along + 40, 0.0, 0.75, 0.4, 0.15, 8)
    paint.times(1 - 0.24 * smooth(inside, -0.05, 0.1) * (1 - hole) * (1 - frays))           # the mended square, one step darker
    paint.over(THREAD * 0.42, 0.85 * sewn)
    paint.height += 0.07 * sewn - 0.05 * np.exp(-(inside / 0.22) ** 2) + 0.05 * smooth(inside, 0.0, 0.5) * (1 - hole)


def wrap(paint, island, p, number):
    """A strip torn from old linen: its edge ragged, each turn of another age, the lowest the dirtiest."""
    u, v, seed = paint.u, paint.v, 200 + number * 4
    r = np.random.default_rng(seed)
    h, tint = weave(u, v, 0.27, seed, 0.9)
    paint.height += 0.05 * h
    z = p[..., 2]
    tone = 1.0 + 0.10 * noise(7, z * 0 + u + 31 * number, v * 0, 30, 2) + r.uniform(-0.05, 0.05)
    paint.times(tone * (0.62 + 0.42 * h + 0.06 * tint + 0.18 * noise(seed + 1, u, v, (13, 5), 4)))
    paint.over(GRIME * 1.7, 0.70 * smooth(z + 6 * noise(seed + 2, u, v, 6, 3), 24, 3))
    paint.over(GRIME * 1.6, 0.35 * smooth(noise(seed + 3, u, v, 6, 4, 0.6), 0.3, 0.85))
    for d in (v - 0.35, v.max() - v):
        rag = d - 0.18 - 0.22 * noise(seed + 5, u, v * 0, 1.6, 3)
        paint.times(1 - 0.55 * smooth(rag, 0.12, -0.08))
        loose = smooth(np.abs((d / 0.21 + 0.8 * noise(seed + 6, u, v, 2.2, 2)) % 1 - 0.5), 0.3, 0.12) * smooth(d, 0.75, 0.2)
        paint.over(STRIP * 1.12, 0.45 * loose)
        paint.height += 0.05 * loose


def rope(paint, island, number):
    """Three strands of hemp twisted; or a leather lace."""
    u, v = paint.u, paint.v
    round_ = v / v.max()
    if island.name.startswith("lace"):
        paint.colour = np.broadcast_to(LEATHER, paint.colour.shape) * (1 + 0.3 * noise(301, u, v, 1.2, 3))[..., None]
        paint.rough[:] = 0.7
        return
    x = (3 * round_ - u * 1.5 * 3 / (2 * np.pi) + 0.06 * noise(310 + number, u, v * 0, 2.5, 2)) % 1.0
    strand = np.sqrt(np.clip(1 - (2 * x - 1) ** 2, 0, 1))
    fibre = noise(320 + number, x * 7 + 3 * np.floor(3 * round_), u + 2.0 * x, (1.0, 2.6), 3, 0.7)
    paint.height += 0.26 * strand + 0.03 * fibre
    paint.times(0.30 + 0.75 * strand + 0.22 * fibre + 0.14 * noise(330, u, v, 9, 3))
    paint.over(HEMP * 1.45, 0.35 * smooth(fibre, 0.45, 0.9) * strand)


def normals_of(p, faces):
    n = np.zeros_like(p)
    a, b, c, d = (p[faces[:, k]] for k in range(4))
    own = np.cross(c - a, d - b)
    for k in range(4):
        np.add.at(n, faces[:, k], own)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


def light_grid(game, piece, number, shape, below):
    """The light net's corners of one island by the fine net's rows and columns: where they lie and which way they look."""
    points, faces, flat = game[piece], game[f"{piece}_faces"], game[f"{piece}_flat"]
    normals = normals_of(points, faces)
    place = np.full((*shape, 3), np.nan)
    way = place.copy()
    mine = (flat[..., 0] == number) & (flat[..., 1] % 1 == 0) & (flat[..., 2] % 1 == 0) & (flat[..., 1] >= 0)
    r, c = flat[mine][:, 1].astype(int), flat[mine][:, 2].astype(int)
    place[r, c], way[r, c] = points[faces[mine]], normals[faces[mine]]
    rows, cols = np.flatnonzero(~np.isnan(place[..., 0]).all(1)), np.flatnonzero(~np.isnan(place[..., 0]).all(0))
    return rows, cols, place[np.ix_(rows, cols)], way[np.ix_(rows, cols)]


def unit(a):
    return a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-9)


def screen(a):
    a = np.clip(a, 0, 1)
    return np.where(a <= 0.0031308, 12.92 * a, 1.055 * a ** (1 / 2.4) - 0.055)


def main(words):
    from PIL import Image                               # not there in Blender, which only reads `in_picture`

    folder, sex = pathlib.Path(words[0]), words[1]
    size = next((int(w[5:]) for w in words if w.startswith("size=")), 2048)
    told, game = dict(np.load(folder / f"paint_{sex}.npz")), dict(np.load(folder / f"game_{sex}_Middle.npz"))
    islands = [Island(told, k) for k in range(len(told["names"]))]
    places, fine = packed([i.size * SCALE[i.piece] for i in islands], size)
    used = sum((i.size * SCALE[i.piece]).prod() for i in islands) * fine ** 2 / size ** 2
    print(f"## {sex}: {fine:.1f} points for a cm of shirt, {used:.0%} of the picture used")
    colour, orm = np.zeros((size, size, 4), np.float32), np.zeros((size, size, 3), np.float32)
    normal = np.zeros((size, size, 3), np.float32)
    colour[..., :3], orm[...], normal[...] = 0.12, (1, 0.9, 0), (0.5, 0.5, 1)
    out = {"fine": fine, "size": size}
    for k, i in enumerate(islands):
        per = fine * SCALE[i.piece]
        w, h = (int(np.ceil(s * per)) + 2 * EDGE for s in i.size)
        u, v = (np.arange(w) + 0.5 - EDGE) / per, (np.arange(h) + 0.5 - EDGE) / per
        c = np.interp(u, i.u, np.arange(len(i.u)))
        r = np.interp(v, i.v, np.arange(len(i.v)))
        p = cubic(cubic(np.dstack([without_holes(i.place[..., n]) for n in range(3)]), r, 0), c, 1)
        air, fold = (straight(without_holes(a), r, c) for a in (i.air, i.fold))
        if i.piece == "shirt":
            air = np.maximum(air, 0.35)                        # the arm moves away from an armhole: no black there
        uu, vv = np.meshgrid(u, v)
        rr = np.broadcast_to(r[:, None], uu.shape)
        paint = Paint(uu, vv, {"shirt": LINEN, "trousers": WOOL, "wraps": STRIP, "cord": HEMP}[i.piece])
        if i.piece == "shirt":
            shirt(paint, i, p, rr, c, float(told["cord_at"]))
        elif i.piece == "trousers":
            trousers(paint, i, p, told["knee"], i.name.endswith("left"))
        elif i.piece == "wraps":
            wrap(paint, i, p, k)
        else:
            rope(paint, i, k)
        # folds: dirt and shade stay in the valleys, the crests are rubbed pale
        paint.times(1 + (0.22 * smooth(fold, 0.004, 0.06) - 0.30 * smooth(fold, -0.004, -0.06)) * paint.folds)
        paint.times(0.66 + 0.34 * smooth(air, 0.05, 0.7))
        # the surface with threads and patches on it, read against the light net's
        du, dv = np.gradient(p, axis=1) * per, np.gradient(p, axis=0) * per
        n = unit(np.cross(du, dv))
        rows, cols, place, way = light_grid(game, i.piece, k, i.air.shape, i.below)
        at_r, at_c = np.interp(r, rows, np.arange(len(rows))), np.interp(c, cols, np.arange(len(cols)))
        place, way = (np.dstack([without_holes(a[..., m]) for m in range(3)]) for a in (place, way))
        flat = unit(straight(way, at_r, at_c))
        tangent = straight(np.gradient(place, axis=1), at_r, at_c)
        tangent = unit(tangent - flat * (tangent * flat).sum(-1, keepdims=True))
        up = np.cross(flat, tangent)
        side = np.stack([(n * a).sum(-1) for a in (tangent, up, flat)], -1)
        slope = side[..., :2] / np.maximum(side[..., 2:], 0.25) * paint.folds[..., None]
        slope = slope / np.sqrt(1 + (np.linalg.norm(slope, axis=-1, keepdims=True) / 0.8) ** 2)       # never steeper than a light net can carry
        slope = slope - np.stack([np.gradient(paint.height, axis=1), np.gradient(paint.height, axis=0)], -1) * per
        told_n = unit(np.dstack([slope, np.ones_like(air)]))
        x, y = places[k]
        spot = np.s_[size - y - h: size - y, x: x + w]
        colour[spot] = np.dstack([screen(paint.colour), paint.there])[::-1]
        normal[spot] = (0.5 + 0.5 * told_n)[::-1]
        orm[spot] = np.dstack([0.25 + 0.75 * smooth(air, 0.0, 0.8), np.clip(paint.rough, 0, 1), np.zeros_like(air)])[::-1]
        out[f"{k}_from"], out[f"{k}_per"], out[f"{k}_u"], out[f"{k}_v"], out[f"{k}_below"] = np.array([x, y]) + EDGE, per, i.u, i.v, i.below
    for name, a in (("colour", colour), ("normal", normal), ("orm", orm)):
        Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)).save(folder / f"soft_{sex}_{name}.png")
    np.savez_compressed(folder / f"places_{sex}.npz", **out)


def in_picture(places, flat):
    """Places (island, row, column) of the fine net -> places in the picture, 0 to 1 from below left."""
    out = np.zeros((*flat.shape[:-1], 2))
    for k in np.unique(flat[..., 0]).astype(int):
        mine = flat[..., 0] == k
        r, c = flat[mine][:, 1], flat[mine][:, 2]
        u, v, below = places[f"{k}_u"], places[f"{k}_v"], float(places[f"{k}_below"])
        high = np.where(r < 0, below * (1 + r / max(below, 1)), np.interp(r, np.arange(len(v)), v))
        out[mine] = (places[f"{k}_from"] + np.stack([np.interp(c, np.arange(len(u)), u), high], 1) * places[f"{k}_per"]) / places["size"]
    return out


if __name__ == "__main__":
    main(sys.argv[1:])
