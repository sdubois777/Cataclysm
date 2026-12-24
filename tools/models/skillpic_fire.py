"""Fire for the pictures of the skill bar: hot gas worked out on a flat grid, in numpy only.

`burn` gets a picture of where something burns and answers how hot the air is everywhere, each number between 0 and 1. From every dot it walks
back down the winding way the hot air came, and asks how far the tongue from each place on that way reaches. The same input gives the same fire
each time. `glowing` turns the heat into colour.
"""

from __future__ import annotations

import numpy as np


def wander(shape, size, seed):
    """Smooth noise between -1 and 1 with lumps of about `size` dots."""
    rng = np.random.default_rng(seed)
    high, wide = shape
    table = rng.uniform(-1, 1, (int(high / size) + 3, int(wide / size) + 3)).astype(np.float32)
    y, x = np.meshgrid(np.arange(high) / size, np.arange(wide) / size, indexing="ij")
    i, j = y.astype(int), x.astype(int)
    a, b = y - i, x - j
    a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
    return ((table[i, j] * (1 - b) + table[i, j + 1] * b) * (1 - a) + (table[i + 1, j] * (1 - b) + table[i + 1, j + 1] * b) * a).astype(np.float32)


def layered(shape, size, seed, layers=4):
    total, whole, share, size = 0.0, 0.0, 1.0, max(size, 1.5)
    for k in range(layers):
        if size / 2**k < 1.5:
            break
        total, whole, share = total + share * wander(shape, size / 2**k, seed + 31 * k), whole + share, share * 0.55
    return total / whole * 1.5


def look_up(field, y, x):
    high, wide = field.shape
    y, x = np.clip(y, 0, high - 1.001), np.clip(x, 0, wide - 1.001)
    i, j = y.astype(np.int32), x.astype(np.int32)
    a, b = y - i, x - j
    return (field[i, j] * (1 - b) + field[i, j + 1] * b) * (1 - a) + (field[i + 1, j] * (1 - b) + field[i + 1, j + 1] * b) * a


def blurred(a, r):
    """A soft picture: three box blurs, one after the other, `r` dots wide."""
    r = int(max(r, 1))
    for _ in range(3):
        for axis in (0, 1):
            pad = [(0, 0)] * a.ndim
            pad[axis] = (r + 1, r)
            c = np.cumsum(np.pad(a, pad, mode="edge"), axis=axis, dtype=np.float64)
            n = a.shape[axis]
            a = (np.take(c, np.arange(2 * r + 1, 2 * r + 1 + n), axis) - np.take(c, np.arange(0, n), axis)) / (2 * r + 1)
    return a.astype(np.float32)


def burn(source, *, tall=170.0, way=(0.0, 1.0), sway=0.55, lump=46.0, tongue=20.0, thin=0.0, base=0.22, seed=1, steps=56, streaks=0.35):
    """`source` is a picture with the first row at the TOP. `tall`: how far the tallest tongue reaches, in dots. `way`: where the flames go,
    right and up. `sway`: how much they wind, in lumps of `lump` dots. `tongue`: how broad one tongue is. `thin`: 0 to 1, how many are missing.
    `base`: how far even the lowest reaches, as a share of the tallest."""
    shape = source.shape
    source = source.astype(np.float32)
    y, x = (k.astype(np.float32) for k in np.meshgrid(np.arange(shape[0]), np.arange(shape[1]), indexing="ij"))
    along = np.array(way, float) / np.hypot(*way)
    first, second = layered(shape, lump * 1.9, seed + 100, 2), layered(shape, lump * 0.7, seed + 200, 2)
    turn = 0.75 * first + 0.45 * second
    # HOW FAR THE TONGUE FROM EACH PLACE REACHES: sharp peaks with low ground between them.
    peaks = 1 - np.abs(layered(shape, tongue * 1.6, seed + 300, 2))
    reach = np.clip(peaks, 0, 1) ** 2.2 * (0.72 + 0.55 * layered(shape, tongue * 5, seed + 400, 2))
    reach = np.clip((reach - 0.55 * thin) / (1 - 0.55 * thin), 0.0, 1)
    reach = np.maximum(base * (1 - thin) + (1 - base) * reach, 0.05)
    grain = layered(shape, tongue * 0.42, seed + 500, 3)
    heat = np.zeros(shape, np.float32)
    py, px, gone, part = y.copy(), x.copy(), 0.0, tall / steps
    for _ in range(steps + 1):
        share = gone / tall
        here = look_up(source, py, px)
        far = look_up(reach, py, px)
        now = here * np.clip(1 - share / far, 0, 1) ** 0.62
        now = now * (1 - streaks * share * (1 + look_up(grain, py, px)))
        heat = np.maximum(heat, now)
        lean = sway * look_up(turn, py, px) * (0.35 + 1.3 * min(1.0, 2.2 * share))
        py = py + part * (along[1] + lean * along[0])
        px = px - part * (along[0] - lean * along[1])
        gone += part
    return np.clip(heat, 0, 1)


#: Heat from 0 to 1 as light, in straight numbers: black, dark red, deep orange, yellow, and only the hottest nearly white.
EMBER = ((0.0, (0, 0, 0)), (0.12, (0.030, 0.002, 0.000)), (0.30, (0.28, 0.020, 0.001)), (0.50, (1.0, 0.10, 0.005)), (0.70, (2.0, 0.33, 0.015)),
         (0.86, (3.0, 0.85, 0.07)), (1.0, (4.2, 2.0, 0.45)))
#: Fire that is more heat than light: dark red to the end.
BLOOD = ((0.0, (0, 0, 0)), (0.15, (0.018, 0.0010, 0.0004)), (0.40, (0.16, 0.0075, 0.0018)), (0.70, (0.62, 0.030, 0.005)), (1.0, (1.55, 0.13, 0.016)))
COLD = ((0.0, (0, 0, 0)), (0.2, (0.004, 0.010, 0.016)), (0.5, (0.05, 0.11, 0.16)), (0.8, (0.22, 0.42, 0.55)), (1.0, (0.7, 1.05, 1.25)))

#: The Void: deep violet, never pink and never white.
VOID = ((0.0, (0, 0, 0)), (0.25, (0.006, 0.002, 0.030)), (0.55, (0.045, 0.012, 0.30)), (0.85, (0.13, 0.040, 0.85)), (1.0, (0.26, 0.11, 1.35)))

#: No fire at all: dust in daylight, brown and dull to the end.
DUST = ((0.0, (0, 0, 0)), (0.3, (0.020, 0.016, 0.012)), (0.7, (0.085, 0.068, 0.051)), (1.0, (0.165, 0.135, 0.104)))


def glowing(heat, ramp=EMBER):
    at = [k for k, _ in ramp]
    return np.stack([np.interp(heat, at, [c[i] for _, c in ramp]) for i in range(3)], -1).astype(np.float32)
