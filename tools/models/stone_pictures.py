"""A stone floor and a wall of rough blocks that repeat without a seam: three pictures each, worked out in numbers, no Blender.

    python tools/models/stone_pictures.py <folder> [floor] [wall] [plain] [fields] [size]

    stone_floor_*    12 x 12 m of worn slabs, no two alike, the joints full of earth
    stone_wall_*     4 x 4 m of rough blocks in uneven courses, for a wall that stands up: up in the picture is up on the wall
    stone_plain_*    2 x 2 m of broken stone without a joint, for the models of `dungeon_wall_tops.py`
    stone_fields     48 x 48 m, where the floor is brighter or darker (red), lies under dirt (green) and is worn pale (blue); `stone_soil` 6.6 x 6.6 m of earth

`_colour.png` is meant for the eye (sRGB). `_normal.png` is Unreal's way round. `_rough_shade_height.png` holds how rough the stone is (red), how
much light reaches a place (green) and how high it lies (blue: 0 the deepest, 1 the highest; `HEIGHTS` says how many centimetres that is).
Every noise in here goes round at the edges, so the right side goes on at the left one and the top at the bottom.
"""

from __future__ import annotations

import pathlib
import struct
import sys
import zlib

import numpy as np

SIZE = 2048
#: How many centimetres a picture shows, and how many centimetres lie between its lowest and its highest place.
LONG = {"floor": 1200.0, "wall": 400.0, "plain": 200.0}
#: How high the courses of the wall are, in centimetres, and how much longer than high a block is.
WALL_COURSES, WALL_LONGER = (48.0, 36, 54, 32, 50, 42, 54, 40, 44), 1.25
HEIGHTS = {"floor": 8.0, "wall": 14.0, "plain": 4.0}


def step(x, low, high):
    t = np.clip((np.asarray(x, float) - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, share):
    share = np.asarray(share)[..., None]
    return np.asarray(a, float) * (1 - share) + np.asarray(b, float) * share


def to_file(light):
    light = np.clip(light, 0, 1)
    return np.where(light <= 0.0031308, 12.92 * light, 1.055 * light ** (1 / 2.4) - 0.055)


def save(path, picture):
    """Write a PNG: three colours, 8 bits each."""
    rows = np.round(np.clip(picture, 0, 1)[::-1] * 255).astype(np.uint8)
    high, wide, _ = rows.shape
    raw = np.concatenate((np.zeros((high, 1), np.uint8), rows.reshape(high, -1)), 1).tobytes()

    def part(name, data):
        return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))

    pathlib.Path(path).write_bytes(b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", wide, high, 8, 2, 0, 0, 0))
                                   + part(b"IDAT", zlib.compress(raw, 9)) + part(b"IEND", b""))


def noise(u, v, across, up, seed):
    """Smooth noise between -1 and 1 that goes round: `across` and `up` say how many lumps lie side by side in the picture."""
    rng = np.random.default_rng(seed)
    if across == up:
        # TURNED ASLANT, or the lumps lie in rows along the picture's edges. With whole steps `a` and `b` and the numbering below, the turned
        # grid still goes round: one picture further to the right or up comes to a point with the same number.
        turn = rng.uniform(0.35, 1.2)
        a, b = max(1, round(across * np.cos(turn))), max(1, round(across * np.sin(turn)))
        while np.gcd(a, b) > 1:
            b += 1
        x, y, many = a * u + b * v, a * v - b * u, a * a + b * b
        number = lambda i, j: (b * i + a * j) % many  # noqa: E731
    else:
        x, y, many = (u % 1) * across, (v % 1) * up, across * up
        number = lambda i, j: (i % across) + across * (j % up)  # noqa: E731
    values = rng.uniform(-1, 1, many).astype(np.float32)
    i, j = np.floor(x).astype(np.int64), np.floor(y).astype(np.int64)
    s, t = (x - i).astype(np.float32), (y - j).astype(np.float32)
    s, t = (k * k * k * (k * (k * 6 - 15) + 10) for k in (s, t))
    return (values[number(i, j)] * (1 - s) + values[number(i + 1, j)] * s) * (1 - t) + (values[number(i, j + 1)] * (1 - s) + values[number(i + 1, j + 1)] * s) * t


def rough_noise(u, v, many, seed, layers=4, fall=0.55):
    """Several sizes of `noise` on each other, each half as wide as the last."""
    out, whole = 0.0, 0.0
    for k in range(layers):
        out = out + fall**k * noise(u + 0.37 * k, v + 0.21 * k, many * 2**k, many * 2**k, seed + 31 * k)
        whole += fall**k
    return out / whole


def ridges(u, v, many, seed, layers=3):
    """Noise with sharp crests, 0 to 1: cracks and chisel marks."""
    out = sum(0.5**k * (1 - np.abs(noise(u + 0.13 * k, v + 0.29 * k, many * 2**k, many * 2**k, seed + 17 * k))) ** 2 for k in range(layers))
    return out / sum(0.5**k for k in range(layers))


def pieces(u, v, seeds, weight=None, second=False):
    """The plane broken into pieces round the seeds, going round at the edges: which piece, and how far it is to the nearest border (in the picture's length)."""
    many = len(seeds)
    weight = np.zeros(many) if weight is None else weight
    shape = np.shape(u)
    flat = np.stack((np.ravel(u), np.ravel(v)), -1).astype(np.float32)
    which, gap, other = np.empty(len(flat), np.int32), np.empty(len(flat), np.float32), np.empty(len(flat), np.float32)
    for start in range(0, len(flat), 200000):
        cut = slice(start, start + 200000)
        way = flat[cut, None] - seeds[None].astype(np.float32)
        way -= np.round(way)
        far = (way * way).sum(-1) - weight[None].astype(np.float32)
        own = far.argmin(1)
        here = np.arange(len(own))
        mine = way[here, own]
        apart = np.linalg.norm(way - mine[:, None], axis=-1)
        border = (far - far[here, own][:, None]) / (2 * np.maximum(apart, 1e-6))
        border[here, own] = 9
        nearest = np.partition(border, 1, 1)
        which[cut], gap[cut], other[cut] = own, nearest[:, 0], nearest[:, 1]
    out = which.reshape(shape), gap.reshape(shape)
    return (*out, other.reshape(shape)) if second else out


def spread(rng, many, rounds=3):
    """Points that lie about evenly, but not in rows."""
    points = rng.uniform(0, 1, (many, 2))
    u, v = np.meshgrid(np.linspace(0, 1, 160, endpoint=False), np.linspace(0, 1, 160, endpoint=False))
    for _ in range(rounds):
        which, _ = pieces(u, v, points)
        for k in range(many):
            own = which == k
            if own.any():
                way = np.stack((u[own], v[own]), -1) - points[k]
                points[k] += 0.62 * (way - np.round(way)).mean(0)
        points %= 1
    return points


def no_longer_than(points, most, weight=0.0):
    """Adds points until no piece is longer than `most`, a share of the picture. Sizes stay uneven, which more rounds of `spread` would level."""
    u, v = grid(720)
    turns = np.radians(np.arange(0, 180, 10))
    across = np.stack((np.cos(turns), np.sin(turns)))
    for _ in range(40):
        which, _ = pieces(u, v, points)
        order = np.argsort(which, axis=None)
        ends = np.searchsorted(which.ravel()[order], np.arange(len(points) + 1))
        more, moved = [], points.copy()
        for k in range(len(points)):
            own = order[ends[k] : ends[k + 1]]
            way = np.stack((u.ravel()[own], v.ravel()[own]), -1) - points[k]
            way -= np.round(way)
            long = np.ptp(way @ across, axis=0)
            if len(own) and long.max() > most:
                # SPLIT ACROSS ITS LONGEST WAY: one point becomes two.
                along = across[:, long.argmax()] * long.max() * 0.24
                middle = points[k] + way.mean(0)
                moved[k] = middle - along
                more.append(middle + along)
        if not more:
            return points
        points = np.r_[moved, more] % 1
    raise RuntimeError("some pieces stay too long")


def rolled_slope(lift, per_cm):
    """The way each place looks, going round at the edges, as Unreal reads it: green is turned round."""
    across = (np.roll(lift, -1, 1) - np.roll(lift, 1, 1)) * per_cm / 2
    up = (np.roll(lift, -1, 0) - np.roll(lift, 1, 0)) * per_cm / 2
    way = np.stack((-across, up, np.ones_like(lift)), -1)
    return way / np.linalg.norm(way, axis=-1, keepdims=True) * 0.5 + 0.5


def blurred(values, far):
    """The mean over a square `far` dots to each side, three times over, going round."""
    for _ in range(3):
        for axis in (0, 1):
            padded = np.concatenate((np.take(values, range(-far - 1, 0), axis), values, np.take(values, range(far), axis)), axis)
            total = np.cumsum(padded, axis, dtype=np.float64)
            size = values.shape[axis]
            values = (np.take(total, range(2 * far + 1, 2 * far + 1 + size), axis) - np.take(total, range(size), axis)) / (2 * far + 1)
    return values.astype(np.float32)


def grid(size):
    line = (np.arange(size) + 0.5) / size
    return np.meshgrid(line.astype(np.float32), line.astype(np.float32))


def _own(which, values):
    return np.asarray(values, np.float32)[which]


def slab_colours(rng, many):
    """One colour for each slab. NONE IS BOTH PALE AND YELLOW: a single one like that shows from 8 m that the pattern comes back every 12 m."""
    bright, warm = rng.uniform(0.78, 1.20, many), rng.uniform(-0.05, 0.05, many)
    bright = np.minimum(bright, 1.12 - 3.0 * np.maximum(warm, 0))
    warm = np.where(warm > 0, 0.5 * warm, warm)
    return bright[:, None] * np.array((0.176, 0.170, 0.160)) * (1 + warm[:, None] * np.array((1.0, 0.1, -1.2)))


def floor(size=SIZE):
    """Slabs of 35 to 80 cm, laid by hand and sunk unevenly since. Narrow joints full of earth, corners broken off, a few slabs gone."""
    rng = np.random.default_rng(801)
    long = LONG["floor"]
    u, v = grid(size)
    x = u + (1.5 * noise(u, v, 24, 24, 811) + 0.8 * noise(u, v, 90, 90, 812) + 0.3 * noise(u, v, 285, 285, 813)) / long
    y = v + (1.5 * noise(u, v, 24, 24, 814) + 0.8 * noise(u, v, 90, 90, 815) + 0.3 * noise(u, v, 285, 285, 816)) / long
    points = no_longer_than(spread(rng, 520, 2), 77 / long)
    many = len(points)
    which, gap, second = pieces(x, y, points, second=True)
    gap, second = gap * long, second * long
    small, inner = pieces(x + 1.0 * noise(u, v, 60, 60, 817) / long, y + 1.0 * noise(u, v, 60, 60, 818) / long, spread(rng, 940, 1))
    inner = inner * long
    cracked = _own(which, rng.random(many) < 0.16) * step(noise(u, v, 21, 21, 819), -0.45, -0.15)
    crack = np.exp(-((inner / (0.35 + 0.25 * step(noise(u, v, 75, 75, 820), -0.3, 0.6))) ** 2)) * cracked * step(gap, 0.5, 2)
    fine, grain = rough_noise(u, v, 135, 821, 3), noise(u, v, 1350, 1350, 822)
    wide = rough_noise(u + _own(which, rng.random(many)), v, 16, 823, 4)
    joint = 0.75 + 0.45 * noise(u, v, 60, 60, 824)
    chip = step(noise(u, v, 90, 90, 825) + 0.35 * noise(u, v, 255, 255, 826), 0.45, 0.65) * (1 - step(gap, 1.5, 5.0))
    # A CORNER is where two borders are near. Whether it has broken off, and how far in, differs from corner to corner.
    corner = step(noise(u, v, 34, 34, 836), 0.05, 0.22) * (10 + 7 * noise(u, v, 34, 34, 837))
    broken = 1 - step(gap + second - corner + 1.8 * noise(u, v, 165, 165, 838), -0.8, 0.8)
    gone = _own(which, rng.random(many) < 0.012)
    body = step(gap - joint - 1.2 * chip, 0.0, 1.5) * (1 - broken) * (1 - gone)
    round_ = 1 - np.exp(-np.maximum(gap - joint, 0) / 2.6)
    pits = step(noise(u, v, 390, 390, 827) + 0.35 * noise(u, v, 180, 180, 828), 0.68, 0.95) * step(wide, -0.10, 0.35)
    # EVERY SLAB LEANS a little its own way and has sunk by its own amount.
    way = np.stack((x, y), -1) - points[which]
    way = (way - np.round(way)) * long
    lean = rng.normal(0, 0.034, (many, 2)).clip(-0.075, 0.075)
    high = _own(which, rng.uniform(-1.3, 0.7, many)) + way[..., 0] * _own(which, lean[:, 0]) + way[..., 1] * _own(which, lean[:, 1]) + _own(small, rng.uniform(-0.3, 0.2, 940)) * cracked
    hewn = _own(which, rng.random(many) < 0.45) * step(wide, -0.4, 0.2)
    dents = ridges(u + _own(which, rng.random(many)), v, 90, 832, 3) - 0.55
    worn = 0.65 * wide + 0.24 * fine + 0.05 * grain + 0.8 * hewn * dents
    grit = step(noise(u, v, 450, 450, 829), 0.25, 0.75)
    # GRAVEL lies where a slab or a corner is gone.
    pebble = np.maximum(step(noise(u, v, 225, 225, 839), 0.30, 0.62), step(noise(u, v, 345, 345, 840), 0.35, 0.65)) * np.clip(gone + broken, 0, 1)
    earth = -1.7 + 0.30 * fine + 0.35 * grit + 0.45 * noise(u, v, 60, 60, 830) + 1.0 * pebble - 0.5 * gone
    stone = 0.8 * round_ + high + worn - 1.3 * crack - 0.45 * pits - 0.7 * chip
    laid = body * stone + (1 - body) * -3.6
    lift = np.maximum(earth, laid)
    in_joint = step(earth - laid, -0.30, 0.20)
    base = slab_colours(rng, many)[which].astype(np.float32)
    colour = base * (1 + 0.26 * wide + 0.12 * fine + 0.06 * grain)[..., None]
    colour = mix(colour, (0.255, 0.247, 0.232), 0.35 * step(worn + 0.25 * fine, 0.10, 0.55))
    colour = mix(colour, (0.092, 0.084, 0.074), 0.55 * step(rough_noise(u, v, 8, 831, 4) - 0.25 * round_, -0.10, 0.45))
    colour = mix(colour, (0.070, 0.061, 0.051), 0.60 * np.exp(-np.maximum(gap - joint, 0) / 2.4) + 0.22 * pits)
    colour = mix(colour, (0.030, 0.026, 0.022), np.clip(crack, 0, 1))
    soil = mix((0.044, 0.037, 0.030), (0.088, 0.075, 0.062), 0.6 * grit + 0.4 * step(fine, -0.4, 0.5))
    soil = mix(soil, (0.125, 0.118, 0.108), 0.7 * pebble)
    colour = colour * (1 - in_joint[..., None]) + soil * in_joint[..., None]
    rough = np.clip(0.78 + 0.10 * fine - 0.20 * step(worn, 0.15, 0.6) + 0.12 * in_joint, 0.3, 1)
    return lift, colour, rough


#: Where the blocks of the last wall lie.
BLOCKS: list[tuple[float, float, float, float]] = []


def wall(size=SIZE):
    """Blocks in courses of uneven height, their faces left rough, no mortar. Some corners are gone and a few blocks are split."""
    rng = np.random.default_rng(901)
    long = LONG["wall"]
    u, v = grid(size)
    x = (u + (1.1 * noise(u, v, 14, 14, 911) + 0.5 * noise(u, v, 50, 50, 912)) / long) % 1
    y = (v + (1.3 * noise(u, v, 9, 9, 913) + 0.5 * noise(u, v, 50, 50, 914)) / long) % 1
    heights = np.array(WALL_COURSES)
    beds = np.r_[0, np.cumsum(heights)] / heights.sum()
    row = np.clip(np.searchsorted(beds, y, side="right") - 1, 0, len(heights) - 1)
    which, side = np.empty(row.shape, np.int32), np.empty(row.shape, np.float32)
    middle, half, first = [], [], 0
    BLOCKS.clear()
    for k, high in enumerate(heights):
        # THE BLOCKS OF A COURSE: between one and two and a half times as long as high, and no joint above the last one's.
        count = max(3, round(long / (high * WALL_LONGER)))
        wide = rng.uniform(0.72, 1.4, count)
        ends = np.r_[0, np.cumsum(wide)] / wide.sum()
        start = rng.random()
        # IN THE PICTURE FILE, whose first row is the top one: left, right, top and bottom in centimetres.
        BLOCKS.extend(((start + a) % 1 * long, ((start + a) % 1 + b - a) * long, (1 - beds[k + 1]) * long, (1 - beds[k]) * long)
                      for a, b in zip(ends[:-1], ends[1:], strict=True))
        own = row == k
        s = (x[own] - start) % 1
        n = np.clip(np.searchsorted(ends, s, side="right") - 1, 0, count - 1)
        which[own] = first + n
        side[own] = np.minimum(s - ends[n], ends[n + 1] - s) * long
        middle += [((start + (a + b) / 2) % 1, (beds[k] + beds[k + 1]) / 2) for a, b in zip(ends[:-1], ends[1:], strict=True)]
        half += [((b - a) / 2 * long, high / heights.sum() / 2 * long) for a, b in zip(ends[:-1], ends[1:], strict=True)]
        first += count
    middle, half = np.array(middle), np.array(half)
    up = np.minimum(y - beds[row], beds[row + 1] - y) * long
    # ROUND CORNERS: near a corner the distance is taken from an inner point.
    r = 5.0
    gap = np.where((side < r) & (up < r), r - np.hypot(np.maximum(r - side, 0), np.maximum(r - up, 0)), np.minimum(side, up))
    fine, grain = rough_noise(u, v, 60, 921, 3), noise(u, v, 700, 700, 922)
    shift = _own(which, rng.random(first))
    # THE FACE is split stone: broad flat breaks that meet in edges, coarse in one block and finer in the next.
    a, d = pieces(u + shift + (4.5 * noise(u, v, 16, 16, 923) + 1.6 * noise(u, v, 48, 48, 935)) / long, v + (4.5 * noise(u, v, 16, 16, 924) + 1.6 * noise(u, v, 48, 48, 936)) / long, spread(rng, 330, 1))
    tilt = rng.normal(0, 1, (330, 2))
    away = np.stack((u + shift, v), -1) - 0
    breaks = _own(a, rng.uniform(-1, 1, 330)) + 5 * (_own(a, tilt[:, 0]) * np.sin(2 * np.pi * away[..., 0] * 3) + _own(a, tilt[:, 1]) * np.sin(2 * np.pi * away[..., 1] * 3)) * 0.12
    soft = np.clip(d * long / 1.3, 0, 1)
    breaks = blurred(breaks, max(1, round(0.5 * size / long)))
    coarse = _own(which, rng.uniform(0.35, 1.0, first))
    wide = rough_noise(u + shift, v, 8, 925, 4)
    joint = 0.9 + 0.55 * noise(u, v, 30, 30, 926)
    chip = step(noise(u, v, 26, 26, 927) + 0.35 * noise(u, v, 90, 90, 928), 0.40, 0.62) * (1 - step(gap, 2.5, 8.0))
    body = step(gap - joint - 1.6 * chip, 0.0, 1.9)
    bulge = 1 - np.exp(-np.maximum(gap - joint, 0) / 6.5)
    split = _own(which, rng.random(first) < 0.16)
    way = x - middle[which, 0]
    way = (way - np.round(way)) * long + _own(which, rng.uniform(-0.8, 0.8, first)) * (y - middle[which, 1]) * long + 5.0 * noise(u, v, 18, 18, 929) + 1.0 * noise(u, v, 70, 70, 930)
    crack = np.exp(-((way / 0.55) ** 2)) * split * step(gap, 0.6, 2)
    out = _own(which, rng.uniform(-1.6, 1.8, first))
    stone = 3.4 * bulge + out + 1.0 * breaks * coarse + 1.0 * wide + 0.28 * fine + 0.05 * grain - 2.4 * crack - 1.6 * chip
    deep = -5.2 + 0.7 * fine
    lift = np.maximum(deep, body * stone + (1 - body) * -6.5)
    in_joint = step(deep - (body * stone + (1 - body) * -6.5), -0.6, 0.3)
    base = _own(which, rng.uniform(0.80, 1.20, first))[..., None] * np.array((0.170, 0.163, 0.152)) * (1 + _own(which, rng.uniform(-0.06, 0.06, first))[..., None] * np.array((1.0, 0.1, -1.2)))
    colour = base * (1 + 0.24 * wide + 0.10 * fine + 0.06 * grain + 0.10 * breaks)[..., None]
    crest = (1 - soft) * step(breaks + 0.4 * fine, -0.2, 0.7)
    colour = mix(colour, (0.262, 0.252, 0.234), 0.35 * crest + 0.22 * step(wide + 0.3 * fine, 0.15, 0.6))
    # WATER has run down it: long pale and dark streaks, longest straight down.
    run = noise(u + 0.004 * noise(u, v, 20, 20, 931), v, 110, 3, 932) * 0.6 + noise(u, v, 260, 6, 933) * 0.4
    colour = mix(colour, (0.080, 0.075, 0.066), 0.45 * step(run + 0.5 * rough_noise(u, v, 4, 934, 3), 0.10, 0.65))
    colour = mix(colour, (0.064, 0.057, 0.049), 0.55 * np.exp(-np.maximum(gap - joint, 0) / 3.2))
    colour = mix(colour, (0.026, 0.023, 0.020), np.clip(np.maximum(crack, in_joint), 0, 1))
    return lift, colour, np.clip(0.84 + 0.10 * fine - 0.12 * crest, 0.3, 1)


def plain(size=SIZE):
    """Broken stone without a joint, 2 x 2 m: flat breaks, pits and lichen. The models that wear it say how bright each stone is."""
    rng = np.random.default_rng(1001)
    long, many = LONG["plain"], 90
    u, v = grid(size)
    fine, grain, wide = rough_noise(u, v, 26, 1011, 4), noise(u, v, 330, 330, 1012), rough_noise(u, v, 5, 1013, 4)
    a, d = pieces(u + (2.5 * noise(u, v, 11, 11, 1014) + 0.9 * noise(u, v, 37, 37, 1015)) / long, v + (2.5 * noise(u, v, 11, 11, 1016) + 0.9 * noise(u, v, 37, 37, 1017)) / long, spread(rng, many, 1))
    breaks = blurred(_own(a, rng.uniform(-0.7, 0.7, many)), max(1, round(0.5 * size / long)))
    pits = step(noise(u, v, 70, 70, 1018) + 0.35 * noise(u, v, 31, 31, 1019), 0.68, 0.95)
    lift = 0.55 * breaks + 0.6 * wide + 0.30 * fine + 0.05 * grain + 0.35 * ridges(u, v, 17, 1020, 3) - 0.45 * pits
    colour = np.array((0.176, 0.170, 0.160)) * (1 + 0.24 * wide + 0.16 * fine + 0.06 * grain)[..., None]
    crest = np.clip(1 - d * long / 1.3, 0, 1) * step(breaks + 0.4 * fine, -0.2, 0.7)
    colour = mix(colour, (0.262, 0.252, 0.234), 0.30 * crest)
    colour = mix(colour, (0.092, 0.084, 0.074), 0.5 * step(rough_noise(u, v, 4, 1021, 4), -0.05, 0.45) + 0.2 * pits)
    return lift, colour, np.clip(0.84 + 0.10 * fine - 0.12 * crest, 0.3, 1)


def fields(size=512):
    """What is larger than a slab, for 48 x 48 m of floor: how bright it is, where it lies under dirt and where it is worn pale."""
    u, v = grid(size)

    def level(coarse, small, seed, share):
        one = share * rough_noise(u, v, coarse, seed, 4) + (1 - share) * rough_noise(u, v, small, seed + 7, 3)
        return (one - one.mean()) / one.std()

    dirt = step(level(6, 17, 1121, 0.7), -0.7, 1.7)
    worn = step(level(5, 17, 1141, 0.75), 0.25, 1.5) * (1 - dirt)
    return np.stack((0.5 + 0.2 * level(9, 40, 1101, 0.6), dirt, worn), -1)


def soil(size=512):
    """Earth, 6.6 x 6.6 m: red its lumps, green its grit."""
    u, v = grid(size)
    lumps = 0.6 * rough_noise(u, v, 8, 1161, 4) + 0.4 * rough_noise(u, v, 27, 1162, 3)
    grit = rough_noise(u, v, 60, 1163, 2)
    return np.stack((0.5 + 0.17 * lumps / lumps.std(), 0.5 + 0.2 * grit / grit.std(), np.zeros_like(lumps)), -1)


def pictures(kind, size=SIZE):
    """The three pictures between 0 and 1, the first row at the bottom, the colour already as a file holds it."""
    lift, colour, rough = {"floor": floor, "wall": wall, "plain": plain}[kind](size)
    lift = lift.astype(np.float32)
    per_cm = size / LONG[kind]
    # HOW MUCH LIGHT reaches a place: less, the further it lies under what is round it.
    shade = 1.0
    for far, most in ((1.2, 0.30), (4.0, 0.16), (12.0, 0.07)):
        shade = shade * np.clip(1 + most * np.minimum(lift - blurred(lift, max(1, round(far * per_cm))), 0.15), 0.25, 1)
    top = float(np.percentile(lift, 99.95))
    height = np.clip(1 + (lift - top) / HEIGHTS[kind], 0, 1)
    return to_file(colour * (0.55 + 0.45 * shade[..., None])), rolled_slope(lift, per_cm), np.stack((rough, shade, height), -1)


def main():
    folder, *rest = sys.argv[1:]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    size = next((int(k) for k in rest if k.isdigit()), SIZE)
    kinds = [k for k in rest if not k.isdigit()] or [*LONG, "fields"]
    if "fields" in kinds:
        save(folder / "stone_fields.png", fields())
        save(folder / "stone_soil.png", soil())
    for kind in [k for k in kinds if k in LONG]:
        for name, picture in zip(("colour", "normal", "rough_shade_height"), pictures(kind, size // 2 if kind == "plain" else size), strict=True):
            save(folder / f"stone_{kind}_{name}.png", picture)
        if kind == "wall":
            lines = [" ".join(f"{one:.2f}" for one in block) for block in BLOCKS]
            (folder / "stone_wall_blocks.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
        print("SM1 stone", kind, size)


if __name__ == "__main__":
    main()
