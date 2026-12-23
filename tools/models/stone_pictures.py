"""A stone floor and a wall of rough blocks that repeat without a seam: three pictures each, worked out in numbers, no Blender.

    python tools/models/stone_pictures.py <folder> [floor] [wall] [size]

    stone_floor_*    8 x 8 m of worn slabs, no two alike, the joints full of earth
    stone_wall_*     4 x 4 m of rough blocks in uneven courses, for a wall that stands up: up in the picture is up on the wall

`_colour.png` is meant for the eye (sRGB). `_normal.png` is Unreal's way round. `_rough_shade_height.png` holds how rough the stone is (red), how
much light reaches a place (green) and how high it lies (blue: 0 the deepest, 1 the highest; `HEIGHTS` says how many centimetres that is).
Every noise in here goes round at the edges, so the right side goes on at the left one and the top at the bottom.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from imp_pictures import mix, save, step, to_file  # noqa: E402

SIZE = 2048
#: How many centimetres a picture shows, and how many centimetres lie between its lowest and its highest place.
LONG = {"floor": 800.0, "wall": 400.0}
HEIGHTS = {"floor": 6.0, "wall": 14.0}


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


def pieces(u, v, seeds, weight=None):
    """The plane broken into pieces round the seeds, going round at the edges: which piece, and how far it is to the nearest border (in the picture's length)."""
    many = len(seeds)
    weight = np.zeros(many) if weight is None else weight
    shape = np.shape(u)
    flat = np.stack((np.ravel(u), np.ravel(v)), -1).astype(np.float32)
    which, gap = np.empty(len(flat), np.int32), np.empty(len(flat), np.float32)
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
        which[cut], gap[cut] = own, border.min(1)
    return which.reshape(shape), gap.reshape(shape)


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


def floor(size=SIZE):
    """Slabs worn round at their edges. Some have cracked, corners have broken off, and the joints are full of earth and grit."""
    rng = np.random.default_rng(801)
    long, many = LONG["floor"], 46
    u, v = grid(size)
    # NO BORDER IS QUITE STRAIGHT: the slabs were hewn by hand.
    x = u + (2.2 * noise(u, v, 12, 12, 811) + 0.9 * noise(u, v, 45, 45, 812) + 0.35 * noise(u, v, 160, 160, 813)) / long
    y = v + (2.2 * noise(u, v, 12, 12, 814) + 0.9 * noise(u, v, 45, 45, 815) + 0.35 * noise(u, v, 160, 160, 816)) / long
    points = spread(rng, many)
    which, gap = pieces(x, y, points, rng.uniform(-0.0022, 0.0022, many))
    gap = gap * long
    # A THIRD OF THEM ARE CRACKED: a second, finer breaking that is only seen in those.
    small, inner = pieces(x + 1.4 * noise(u, v, 30, 30, 817) / long, y + 1.4 * noise(u, v, 30, 30, 818) / long, spread(rng, 120, 1))
    inner = inner * long
    cracked = _own(which, rng.random(many) < 0.34) * step(noise(u, v, 9, 9, 819), -0.45, -0.15)
    crack = np.exp(-((inner / (0.45 + 0.35 * step(noise(u, v, 40, 40, 820), -0.3, 0.6))) ** 2)) * cracked * step(gap, 0.5, 3)
    fine, grain = rough_noise(u, v, 90, 821, 3), noise(u, v, 900, 900, 822)
    wide = rough_noise(u + _own(which, rng.random(many)), v, 7, 823, 4)
    # THE JOINT is wide here and narrow there; an edge is worn round, and pieces have come out of it.
    joint = 1.7 + 1.0 * noise(u, v, 24, 24, 824)
    chip = step(noise(u, v, 34, 34, 825) + 0.35 * noise(u, v, 110, 110, 826), 0.42, 0.62) * (1 - step(gap, 3.0, 9.0))
    body = step(gap - joint - 2.2 * chip, 0.0, 3.4)
    round_ = 1 - np.exp(-np.maximum(gap - joint, 0) / 5.0)
    pits = step(noise(u, v, 260, 260, 827) + 0.35 * noise(u, v, 120, 120, 828), 0.68, 0.95) * step(wide, -0.10, 0.35)
    tilt = _own(which, rng.uniform(-0.6, 0.6, many)) * np.sin(2 * np.pi * u + _own(which, rng.uniform(0, 6, many)))
    high = _own(which, rng.uniform(-0.7, 0.55, many)) + tilt + _own(small, rng.uniform(-0.35, 0.2, 120)) * cracked
    # SOME SLABS still show the mason's chisel, others are trodden smooth.
    hewn = _own(which, rng.random(many) < 0.45) * step(wide, -0.4, 0.2)
    dents = ridges(u + _own(which, rng.random(many)), v, 42, 832, 3) - 0.55
    worn = 0.75 * wide + 0.24 * fine + 0.05 * grain + 0.9 * hewn * dents
    grit = step(noise(u, v, 300, 300, 829), 0.25, 0.75)
    earth = -2.7 + 0.35 * fine + 0.45 * grit + 0.5 * noise(u, v, 40, 40, 830)
    stone = 1.1 * round_ + high + worn - 1.5 * crack - 0.45 * pits - 0.9 * chip
    lift = np.maximum(earth, body * stone + (1 - body) * -3.2)
    in_joint = step(earth - (body * stone + (1 - body) * -3.2), -0.35, 0.25)
    # COLOUR: every slab a little different, the crests rubbed pale, dirt towards the joints and in all that lies deep.
    base = _own(which, rng.uniform(0.80, 1.18, many))[..., None] * np.array((0.176, 0.170, 0.160)) * (1 + _own(which, rng.uniform(-0.05, 0.05, many))[..., None] * np.array((1.0, 0.1, -1.2)))
    colour = base * (1 + 0.26 * wide + 0.12 * fine + 0.06 * grain)[..., None]
    colour = mix(colour, (0.255, 0.247, 0.232), 0.40 * step(worn + 0.25 * fine, 0.10, 0.55))
    colour = mix(colour, (0.092, 0.084, 0.074), 0.55 * step(rough_noise(u, v, 5, 831, 4) - 0.25 * round_, -0.10, 0.45))
    colour = mix(colour, (0.070, 0.061, 0.051), 0.60 * np.exp(-np.maximum(gap - joint, 0) / 4.5) + 0.22 * pits)
    colour = mix(colour, (0.030, 0.026, 0.022), np.clip(crack, 0, 1))
    soil = mix((0.040, 0.034, 0.028), (0.082, 0.071, 0.060), 0.6 * grit + 0.4 * step(fine, -0.4, 0.5))
    colour = colour * (1 - in_joint[..., None]) + soil * in_joint[..., None]
    rough = np.clip(0.78 + 0.10 * fine - 0.20 * step(worn, 0.15, 0.6) + 0.12 * in_joint, 0.3, 1)
    return lift, colour, rough


def wall(size=SIZE):
    """Blocks in courses of uneven height, their faces left rough, no mortar. Some corners are gone and a few blocks are split."""
    rng = np.random.default_rng(901)
    long = LONG["wall"]
    u, v = grid(size)
    x = (u + (1.1 * noise(u, v, 14, 14, 911) + 0.5 * noise(u, v, 50, 50, 912)) / long) % 1
    y = (v + (1.3 * noise(u, v, 9, 9, 913) + 0.5 * noise(u, v, 50, 50, 914)) / long) % 1
    heights = np.array((62.0, 44, 71, 38, 66, 52, 67))
    beds = np.r_[0, np.cumsum(heights)] / heights.sum()
    row = np.clip(np.searchsorted(beds, y, side="right") - 1, 0, len(heights) - 1)
    which, side = np.empty(row.shape, np.int32), np.empty(row.shape, np.float32)
    middle, half, first = [], [], 0
    for k, high in enumerate(heights):
        # THE BLOCKS OF A COURSE: between one and two and a half times as long as high, and no joint above the last one's.
        count = max(3, round(long / (high * 1.65)))
        wide = rng.uniform(0.72, 1.4, count)
        ends = np.r_[0, np.cumsum(wide)] / wide.sum()
        start = rng.random()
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


def pictures(kind, size=SIZE):
    """The three pictures between 0 and 1, the first row at the bottom, the colour already as a file holds it."""
    lift, colour, rough = {"floor": floor, "wall": wall}[kind](size)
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
    for kind in [k for k in rest if k in LONG] or LONG:
        for name, picture in zip(("colour", "normal", "rough_shade_height"), pictures(kind, size), strict=True):
            save(folder / f"stone_{kind}_{name}.png", picture)
        print("SM1 stone", kind, size)


if __name__ == "__main__":
    main()
