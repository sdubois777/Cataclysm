"""What War's battlefield is built from, beside the parts of the town: logs, wickerwork, ropes, banners, the great sword. In numpy only."""

from __future__ import annotations

import numpy as np
from field import Ball, Cone, Field, noise
from void_town_parts import CUBES, beam, blocks, lathe, planks, turns


def frames(way, up=(0, 0, 1)):
    """Two directions across each of `way`."""
    way = way / np.maximum(np.linalg.norm(way, axis=-1, keepdims=True), 1e-9)
    up = np.broadcast_to(np.asarray(up, float), way.shape)
    steep = np.abs((way * up).sum(-1, keepdims=True)) > 0.95
    up = np.where(steep, np.array((1.0, 0.13, 0)), up)
    side = np.cross(way, up)
    side /= np.linalg.norm(side, axis=-1, keepdims=True)
    return way, side, np.cross(side, way)


def rods(heap, name, rng, paths, r, around=6, tone=None, rough=0.0, ends=True):
    """Many round bars at once: `paths` is (bars, points, 3), `r` one number, one for each bar, or one for each point."""
    paths = np.asarray(paths, float)
    m, k = paths.shape[:2]
    if not m:
        return
    r = np.asarray(r, float)
    r = np.broadcast_to(r if r.ndim == 2 else r.reshape(-1, 1), (m, k)).copy()
    way, side, up = frames(np.gradient(paths, axis=1))
    a = 2 * np.pi * np.arange(around) / around
    p = paths[:, :, None] + r[..., None, None] * (np.cos(a)[:, None] * side[:, :, None] + np.sin(a)[:, None] * up[:, :, None])
    step = np.r_[0, np.cumsum(np.linalg.norm(np.diff(paths[0], axis=0), axis=1))]
    own = np.stack(np.broadcast_arrays(step[None, :, None] * 0.05, r[..., None] * np.cos(a), r[..., None] * np.sin(a)), -1)
    if rough:
        out = p - paths[:, :, None]
        p = p + out * (rough * noise(own * (4, 1, 1) + rng.uniform(0, 9e3, (m, 1, 1, 3)), np.median(r) * 0.9, 5))[..., None]
    faces = [(i * around + j, i * around + (j + 1) % around, (i + 1) * around + (j + 1) % around, (i + 1) * around + j) for i in range(k - 1) for j in range(around)]
    p, own = p.reshape(m, -1, 3), np.broadcast_to(own, (m, k, around, 3)).reshape(m, -1, 3)
    if ends:
        p = np.concatenate((p, paths[:, :1], paths[:, -1:]), 1)
        own = np.concatenate((own, own[:, :1] * 0, own[:, -1:] * (1, 0, 0)), 1)
        tip = k * around
        for j in range(0, around, 2):
            faces.append((tip, (j + 2) % around, (j + 1) % around, j))
            faces.append((tip + 1, (k - 1) * around + j, (k - 1) * around + (j + 1) % around, (k - 1) * around + (j + 2) % around))
    heap.add(name, p, np.array(faces), rng.random(m) if tone is None else tone, own)


def logs(bark, cut, name, rng, foot, top, r, pointed=34.0, tone=None, k=13, around=16):
    """Felled trunks with their bark, grooved along their length; the upper end is cut to a point with an axe when `pointed` is above 0."""
    foot, top = np.atleast_2d(np.asarray(foot, float)), np.atleast_2d(np.asarray(top, float))
    m = len(foot)
    r = np.broadcast_to(np.asarray(r, float), (m,))
    long = np.linalg.norm(top - foot, axis=1)
    way, side, up = frames(top - foot)
    t = np.linspace(0, 1, k)[None] * (1 - pointed / long)[:, None]
    bend = rng.normal(0, 0.007, (m, 2)) * long[:, None]
    line = foot[:, None] + t[..., None] * (top - foot)[:, None] + (np.sin(np.pi * t) * bend[:, :1])[..., None] * side[:, None] + (np.sin(np.pi * t) * bend[:, 1:])[..., None] * up[:, None]
    a = 2 * np.pi * np.arange(around) / around
    shape = r[:, None, None] * (1.05 - 0.17 * t[..., None])
    own = np.stack(np.broadcast_arrays(t[..., None] * long[:, None, None], np.cos(a) * r[:, None, None], np.sin(a) * r[:, None, None]), -1)
    shift = rng.uniform(0, 9e3, (m, 1, 1, 3))
    shape = shape * (1 + 0.085 * noise(own * (0.10, 1, 1) + shift, 5.0, 3) + 0.06 * noise(own * (0.4, 1, 1) + shift, 17, 4) + 0.10 * np.clip(noise(own + shift, 26, 6) - 0.45, 0, 1))
    around_ = np.cos(a)[:, None] * side[:, None, None] + np.sin(a)[:, None] * up[:, None, None]
    p = line[:, :, None] + shape[..., None] * around_
    faces = np.array([(i * around + j, i * around + (j + 1) % around, (i + 1) * around + (j + 1) % around, (i + 1) * around + j) for i in range(k - 1) for j in range(around)])
    tone = rng.random(m) if tone is None else np.broadcast_to(tone, (m,))
    bark.add(name, p.reshape(m, -1, 3), faces, tone, (own * (0.05, 1, 1)).reshape(m, -1, 3))
    # THE TIP: four or five cuts of the axe that do not quite meet; or a flat sawn end.
    last, end = shape[:, -1], line[:, -1]
    if pointed > 0:
        cuts = rng.integers(4, 6, m)[:, None]
        facet = np.cos(((a[None] * cuts / (2 * np.pi)) % 1 - 0.5) * 2 * np.pi / cuts)
        ring = [last * 1.004, last * 0.80 / facet * 0.86, last * 0.50 / facet * 0.86, last * 0.13]
        at = np.array((0.0, 0.18, 0.50, 1.0)) * pointed
        ring[1] = np.minimum(ring[1], last)
    else:
        ring, at = [last * 1.004, last * 0.97, last * 0.5, last * 0.05], np.array((-0.6, 0.5, 0.8, 0.8))
    q = np.stack([end[:, None] + z * way[:, None] + ring[i][..., None] * (np.cos(a)[:, None] * side[:, None] + np.sin(a)[:, None] * up[:, None]) for i, z in enumerate(at)], 1)
    grain = np.stack([np.stack(np.broadcast_arrays(0 * ring[i] + 0.05 * z, ring[i] * np.cos(a), ring[i] * np.sin(a)), -1) for i, z in enumerate(at)], 1)
    cut.add(name + " cut", q.reshape(m, -1, 3), faces[: 3 * around], tone, grain.reshape(m, -1, 3))
    if pointed <= 0:
        q = np.stack([foot[:, None] - z * way[:, None] + ring[i][..., None] * 1.12 * (np.cos(a)[:, None] * side[:, None] + np.sin(a)[:, None] * up[:, None]) for i, z in enumerate(at)], 1)
        cut.add(name + " cut", q.reshape(m, -1, 3), faces[: 3 * around][:, ::-1], tone, grain.reshape(m, -1, 3))


def balls(heap, name, rng, middle, r):
    """Shot, hewn round by hand: a ball with the marks of the chisel and a flat place here and there."""
    middle, r = np.atleast_2d(np.asarray(middle, float)), np.atleast_1d(np.asarray(r, float))
    unit, faces = CUBES[12]
    way = unit / np.linalg.norm(unit, axis=1, keepdims=True)
    p = way[None] * r[:, None, None]
    shift = rng.uniform(0, 9e3, (len(middle), 1, 3))
    flat = np.clip(noise(p + shift, 21, 3) - 0.35, 0, 1) * 0.16
    p = p * (1 - flat + 0.022 * noise(p + shift, 5, 4) + 0.03 * noise(p + shift, 15, 5))[..., None]
    p = p @ np.swapaxes(turns(*rng.uniform(0, 6, (3, len(middle)))), 1, 2)
    heap.add(name, p + middle[:, None], faces, rng.random(len(middle)))


# wickerwork ---------------------------------------------------------------------------------------------------------------


def gabion(wicker, rng, place, r=33.0, high=88.0, lean=(0.0, 0.0)):
    """A basket without a bottom, woven round stakes, that stands filled with earth. Returns where its earth goes."""
    n, rows = 13, int(high / 4.6)
    turn = turns(np.array([lean[0]]), np.array([lean[1]]), rng.uniform(0, 6, 1))[0]
    a = 2 * np.pi * np.arange(n) / n
    foot = np.c_[r * np.cos(a), r * np.sin(a), np.full(n, -8.0)]
    top = np.c_[r * 1.02 * np.cos(a), r * 1.02 * np.sin(a), high + rng.uniform(2, 13, n)]
    paths = foot[:, None] + np.linspace(0, 1, 4)[None, :, None] * (top - foot)[:, None]
    rods(wicker, "basket stake", rng, paths @ turn.T + place, 1.7, 6)
    b = np.linspace(0, 2 * np.pi, n * 4 + 1)
    side = np.cos(b * n / 2 + np.pi * (np.arange(rows)[:, None] % 2) + np.pi / 2 * 0)
    out = r + 2.1 * side + 0.5 * rng.normal(0, 1, (rows, 1))
    z = (np.arange(rows)[:, None] + 0.5) * high / rows + 1.2 * noise(np.stack((np.cos(b) * r + 0 * side, np.sin(b) * r + 0 * side, np.arange(rows)[:, None] * 40.0 + 0 * side), -1) + rng.uniform(0, 5e3, 3), 25, 3)
    paths = np.stack((out * np.cos(b), out * np.sin(b), z), -1)
    rods(wicker, "basket rod", rng, paths @ turn.T + place, rng.uniform(1.75, 2.35, rows), 5, ends=False)
    return turn


def hurdle(wicker, rng, a, b, high, foot=0.0, apart=36.0):
    """A woven fence from `a` to `b` (x, y), its foot at the height `foot`: holds the side of a trench."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    long = np.linalg.norm(b - a)
    way = (b - a) / long
    side = np.array((-way[1], way[0]))
    n, rows = max(2, int(long / apart)), int(high / 5.6)
    x = (np.arange(n) + 0.5) * long / n
    stakes = np.stack([np.c_[a + x[:, None] * way + rng.normal(0, 1.5, (n, 1)) * side, np.full(n, z)] for z in (foot - 15, foot + high * 0.5)] + [np.c_[a + x[:, None] * way + rng.normal(0, 3, (n, 1)) * side, foot + high + rng.uniform(2, 20, n)]], 1)
    rods(wicker, "hurdle stake", rng, stakes, rng.uniform(2.1, 3.0, n), 7)
    s = np.linspace(-0.4, n + 0.4, n * 4)
    swing = 3.0 * np.cos(np.pi * s[None] + np.pi * (np.arange(rows)[:, None] % 2))
    z = foot + (np.arange(rows)[:, None] + 0.5) * high / rows + 1.8 * noise(np.stack(np.broadcast_arrays(s[None] * 30, np.arange(rows)[:, None] * 50.0, 0.0), -1) + rng.uniform(0, 5e3, 3), 60, 3)
    p = a + (np.clip(s, -0.4, n + 0.4) * long / n)[:, None] * way
    paths = np.stack((p[None, :, 0] + swing * side[0], p[None, :, 1] + swing * side[1], z), -1)
    rods(wicker, "hurdle rod", rng, paths, rng.uniform(2.0, 2.9, rows), 5)


# cloth --------------------------------------------------------------------------------------------------------------------


def banner(rng, wide, long, wind=0.25, torn=0.5, n=90):
    """A cloth that hangs from a bar: folds that grow downward, blown a little to one side, its end in rags.

    Returns points (x across, y the way the wind blows, z down from 0), faces, and for each point its place on the cloth from 0 to 1.
    """
    rows = int(n * long / wide)
    s, t = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, rows), indexing="ij")
    phase = rng.uniform(0, 6, 3)
    fold = np.sin(2 * np.pi * (2.3 * s + 0.35 * t) + phase[0]) * 0.055 + np.sin(2 * np.pi * (4.1 * s - 0.5 * t) + phase[1]) * 0.022
    x = (s - 0.5) * wide * (1 - 0.13 * t) + 0.05 * wide * np.sin(3 * t + phase[2]) * t
    y = wide * fold * (0.25 + 1.3 * t) + long * wind * t**1.6 + 0.02 * wide * noise(np.stack((s * wide, t * long, 0 * s), -1) + phase[0] * 99, 14, 3)
    z = -long * (t - 0.32 * wind * t**2)
    flat = np.stack((s * wide, t * long * 0.35, 0 * s), -1) + rng.uniform(0, 5e3)
    rag = noise(flat, 13, 5) + 0.6 * noise(flat, 5, 6)
    there = t < 1 - 0.30 * torn - 0.24 * torn * rag * (0.5 + t)
    hole = noise(np.stack((s * wide, t * long, 0 * s), -1) + rng.uniform(0, 5e3), 17, 7) + 0.35 * noise(np.stack((s * wide, t * long, 0 * s), -1), 6, 8)
    there &= ~((hole > 0.80 - 0.18 * torn * t) & (t > 0.08))
    side = np.minimum(s, 1 - s) * wide
    there &= side > 2.4 * np.clip(noise(np.stack((t * long, 90 * np.round(s), 0 * s), -1), 11, 9) * 2 - 0.4, 0, 1.4)
    i = np.arange((n - 1) * rows).reshape(n - 1, rows)[:, :-1].ravel()
    faces = np.stack((i, i + rows, i + rows + 1, i + 1), 1)
    return np.stack((x, y, z), -1).reshape(-1, 3), faces[there.ravel()[faces].all(1)], s.ravel(), t.ravel()


# the great sword -----------------------------------------------------------------------------------------------------------


def great_blade(rng, long=1050.0, wide=150.0, thick=26.0, step=3.4):
    """A sword's blade ten metres long, lying flat: a hollow along its middle, edges bitten by blows, its point broken off. x runs along it."""
    n, m = int(long / step), 48
    x = np.linspace(0, long, n)
    y = np.linspace(-1, 1, m)
    flat = np.stack((x, 0 * x, 0 * x), -1)

    def edge(seed):
        # Long stretches are whole; blows have left short, sharp notches, a few of them deep.
        bite = np.clip(noise(flat, 60, seed) - 0.30, 0, 1) * 5 + np.clip(noise(flat, 7, seed + 1) - 0.40, 0, 1) * 2.5
        for at in rng.uniform(60, long - 60, 13):
            deep, half = rng.uniform(2, 13), rng.uniform(2.5, 9)
            bite += deep * np.clip(1 - np.abs(x - at) / half, 0, 1)
        return wide / 2 * (1 - 0.10 * x / long) - bite

    # The point is gone: the break runs slanting.
    left, right = edge(3), edge(13)
    half = np.where(y[None] < 0, left[:, None], right[:, None])
    yy = y[None] * half
    a = np.abs(y)[None]
    top = thick / 2 * np.clip((1 - a) / 0.42, 0, 1) ** 0.75
    top = top - 5.0 * np.exp(-((a / 0.19) ** 4)) + 1.6 * np.exp(-(((a - 0.27) / 0.05) ** 2))
    q = np.stack(np.broadcast_arrays(x[:, None], yy, 0.0), -1)
    pit = 0.45 * noise(q, 60, 5) + 0.22 * noise(q, 8, 6) - 0.9 * np.clip(noise(q, 13, 8) - 0.38, 0, 1)
    upper, lower = np.stack(np.broadcast_arrays(x[:, None], yy, top + pit), -1), np.stack(np.broadcast_arrays(x[:, None], yy, -top), -1)
    broke = long - 60 * (0.5 + 0.5 * y) - 14 * np.abs(noise(np.stack((y * 80, 0 * y, 0 * y), -1), 13, 4)) * 2
    for part in (upper, lower):
        part[:, :, 0] = np.minimum(part[:, :, 0], broke[None])
    i = np.arange((n - 1) * m).reshape(n - 1, m)[:, :-1].ravel()
    faces = np.stack((i, i + m, i + m + 1, i + 1), 1)
    rim = np.arange(m - 1) + (n - 1) * m
    more = n * m
    close = np.stack((rim, rim + more, rim + 1 + more, rim + 1), 1)
    corners = np.vstack((upper.reshape(-1, 3), lower.reshape(-1, 3)))
    # `bright`: where feet and wheels have rubbed the rust off; `edge`: how near the cutting edge.
    return corners, np.vstack((faces, faces[:, ::-1] + more, close)), np.tile(np.broadcast_to(a, (n, m)).ravel(), 2)


def great_hilt(quads_of, seed=3):
    """Its grip and pommel, behind the blade (x below 0), as one surface: points and faces. The guard is `great_guard`."""
    f = Field((-392, -70, -52), (-20, 70, 52), 2.2)
    # THE GRIP: thick wire wound round wood, in places torn open.
    z = np.arange(-50, -304, -9.0)
    f.add(Cone((-44, 0, 0), (-306, 0, 0), 22, 21), 2)
    for k, x in enumerate(z):
        if noise(np.array([[x, 0.0, 0.0]]), 60, seed)[0] < 0.42:
            f.add(Ball((x, 0, 0), (5.6, 26.5 - 2.5 * (k % 2), 26.5 - 2.5 * (k % 2)), (0, 0, 7)), 1.5)
    f.add(Ball((-176, 0, 0), (12, 29, 29)), 3)
    f.add(Ball((-342, 0, 0), (41, 45, 40)), 5)
    for s in (-1, 1):
        f.cut(Ball((-342, 0, s * 43), (20, 20, 13)), 3)
    f.add(Ball((-384, 0, 0), (9, 14, 14)), 4)
    corners, faces = quads_of(f)
    corners = corners + f.slope(corners) * (1.5 * noise(corners, 30, 4) + 0.7 * noise(corners, 9, 5) - 2.2 * np.clip(noise(corners, 17, 6) - 0.4, 0, 1))[:, None]
    return corners, faces


def forged(line, wide, high, seed, blows=(), sharp=1.12, around=112):
    """A four-sided bar drawn out under the hammer: a ridge along its top, one along its bottom and an edge at each side.

    `line` is (n, 3), `wide` and `high` its half sizes at each point; `blows` are (where along it, at which corner, how deep, how long). Returns its
    corners, faces and how bare each corner is rubbed.
    """
    n = len(line)
    way = np.gradient(line, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    side = np.cross(way, (0, 0, 1.0))
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    up = np.cross(side, way)
    a = 2 * np.pi * np.arange(around) / around
    # More points lie near the four corners, so that they stay sharp.
    a = a - 0.19 * np.sin(4 * a)
    c, s = np.cos(a), np.sin(a)
    r = (np.abs(c) ** sharp + np.abs(s) ** sharp) ** (-1 / sharp)
    corner = np.maximum(np.abs(c), np.abs(s)) ** 26
    along = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    r = np.broadcast_to(r, (n, around)).copy()
    bare = 0.75 * np.broadcast_to(corner, (n, around)).copy()
    for where, which, deep, long in blows:
        x = np.abs(along[:, None] / along[-1] - where) * along[-1] / long
        turn = np.abs((a[None] - which * np.pi / 2 + np.pi) % (2 * np.pi) - np.pi) / 0.62
        # A blow leaves a flat, slanting cut with a sharp rim, and bright metal in it.
        flat = np.clip(1 - x, 0, 1) ** 0.55 * np.clip(1 - turn**2, 0, 1)
        r = r * (1 - deep * flat)
        bare = np.maximum(bare, np.clip(2.2 * flat, 0, 1))
    y, z = r * c * np.asarray(wide)[:, None], r * s * np.asarray(high)[:, None]
    p = line[:, None] + y[..., None] * side[:, None] + z[..., None] * up[:, None]
    out = p - line[:, None]
    out /= np.maximum(np.linalg.norm(out, axis=-1, keepdims=True), 1e-9)
    # THE HAMMER left shallow, flat places as wide as a hand.
    marks = 1.1 * noise(p, 16, seed) + 0.55 * noise(p, 6, seed + 1) - 1.6 * np.clip(noise(p, 11, seed + 2) - 0.42, 0, 1)
    p = p + out * (marks * np.clip(np.minimum(wide, high) / 9, 0.12, 1)[:, None])[..., None]
    k = np.arange((n - 1) * around)
    j = np.where(k % around == around - 1, k - around + 1, k + 1)
    faces = [np.stack((k, j, j + around, k + around), 1)]
    for end, row in ((0, np.arange(around)[::-1]), (n - 1, np.arange(around))):
        # Closed with strips from side to side.
        half = around // 2
        m = np.arange(half - 1)
        faces.append(end * around + np.stack((row[m], row[m + 1], row[around - 2 - m], row[around - 1 - m]), 1))
    return p.reshape(-1, 3), np.vstack(faces), bare.ravel()


def great_guard(seed=5):
    """The guard of the great sword: forged from one bar, four-sided with a ridge, its ends beaten flat, split and bent apart."""
    rng = np.random.default_rng(seed)
    out = []

    def bent(q):
        return -20 + 46 * q**2.4

    for s in (-1, 1):
        t = np.linspace(-0.02, 1, 260)
        q = np.clip(t, 0, 1)
        line = np.c_[bent(q), s * 252 * t, -3.0 * q**2]
        # Thickest beside the blade, slim behind it, and beaten broad and flat at its end.
        wide = np.interp(q, (0, 0.10, 0.22, 0.55, 0.80, 0.93, 1), (33, 31, 23, 17.5, 18.5, 24, 9))
        high = np.interp(q, (0, 0.10, 0.22, 0.55, 0.80, 0.93, 1), (31, 29, 23, 18.5, 13.5, 7.5, 0.8))
        core = np.exp(-(np.linspace(-2, 2, 25) ** 2))
        wide, high = (np.convolve(np.pad(v, 12, mode="edge"), core / core.sum(), "valid") for v in (wide, high))
        blows = [(rng.uniform(0.15, 0.92), rng.choice((0, 1, 1, 2)), rng.uniform(0.10, 0.26), rng.uniform(5, 13)) for _ in range(9)]
        out.append(forged(line, wide, high, seed + 3 * s, blows))
        # THE SPLIT END: two tongues, the inner one bent far towards the blade, the outer one back.
        for turn, size, long in ((1, 1.0, 74), (-1, 0.86, 60)):
            u = np.linspace(0, 1, 110)
            y = s * (196 + (long + 44) * (u - 0.30 * u**3))
            x = bent(np.minimum(np.abs(y) / 252, 1)) + turn * (6.0 + 46 * u**1.6)
            tongue = np.c_[x, y, -3.0 + 7.0 * u**2]
            w = size * np.interp(u, (0, 0.25, 0.75, 1), (9.0, 16.5, 9.0, 1.2))
            h = np.interp(u, (0, 0.25, 0.75, 1), (4.0, 7.4, 4.8, 1.0))
            out.append(forged(tongue, w, h, seed + 7 + turn + s, [(rng.uniform(0.3, 0.7), rng.choice((0, 2)), 0.25, 6)]))
    # THE BLOCK in the middle: ridged like the bar, pointed over the blade's hollow, and stepped towards the grip.
    t = np.linspace(0, 1, 150)
    line = np.c_[-66 + 166 * t, 0 * t, 0 * t]
    out.append(forged(line, np.interp(t, (0, 0.10, 0.30, 0.55, 1), (30, 34, 47, 40, 1.5)), np.interp(t, (0, 0.10, 0.30, 0.55, 1), (28, 31, 35, 28, 13.5)), seed + 20, [(0.36, 1, 0.16, 12), (0.62, 1, 0.12, 8)]))
    count, corners, faces, bare = 0, [], [], []
    for p, f, b in out:
        corners.append(p)
        faces.append(f + count)
        bare.append(b)
        count += len(p)
    return np.vstack(corners), np.vstack(faces), np.concatenate(bare)


__all__ = ["forged", "great_guard", "balls", "banner", "beam", "blocks", "frames", "gabion", "great_blade", "great_hilt", "hurdle", "lathe", "logs", "planks", "rods", "turns"]
