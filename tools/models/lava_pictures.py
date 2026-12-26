"""The ground, the lava and the iron of Demonic's lava islands, in pictures that repeat without a seam, worked out in numbers, no Blender.

    python tools/models/lava_pictures.py <folder> [rock] [ash] [fields] [crust] [drift] [iron] [wood] [size]

    lava_rock_*      16 x 16 m of dark rock, split into plates of one to three metres by open cracks
    lava_ash_*       5 x 5 m of ash and grit, blown into low ripples and trodden
    lava_fields      64 x 64 m: where the ground is brighter or darker (red), lies under ash (green) and is burnt red (blue)
    lava_crust_*     10 x 10 m of cooled skin on the lava, wrinkled into ropes
    lava_drift       24 x 24 m of the plates that drift on the lava: how far a place lies from its plate's edge (red, one at 60 cm), a number for each plate
                     (green), and how far it lies from the edge of a finer plate (blue, one at 20 cm)
    lava_iron_*      5 x 5 m of forged plate, scratched and rusted, without a joint: the plates themselves are models (`lava_road.py`)

    lava_wood_*      2 x 2 m of timber burnt to coal, its grain along the picture's first side

`_colour.png` is meant for the eye (sRGB), `_normal.png` is Unreal's way round, `_rough_shade_height.png` is what `stone_pictures.py` makes of the same
name. Broken faces wear that script's `stone_plain`.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np
from stone_pictures import blurred, grid, mix, no_longer_than, noise, pieces, ridges, rolled_slope, rough_noise, save, spread, step, to_file

SIZE = 2048
#: How many centimetres a picture shows, and how many centimetres lie between its lowest and its highest place.
LONG = {"rock": 1600.0, "crust": 1000.0, "iron": 500.0, "ash": 500.0, "wood": 200.0}
HEIGHTS = {"rock": 14.0, "crust": 12.0, "iron": 2.0, "ash": 4.0, "wood": 2.2}
DRIFT_CM, FIELDS_CM = 2400.0, 6400.0


def rock(size=SIZE):
    """Plates that have sunk and tipped, cracks between them as wide as a hand, finer ones across, and grit."""
    rng = np.random.default_rng(2501)
    long = LONG["rock"]
    u, v = grid(size)

    def bent(seed, far, middle, near):
        return (far * noise(u, v, 9, 9, seed) + middle * noise(u, v, 34, 34, seed + 1) + near * noise(u, v, 130, 130, seed + 2)) / long

    x, y = u + bent(2510, 34, 11, 2.6), v + bent(2520, 34, 11, 2.6)
    points = no_longer_than(spread(rng, 58, 1), 330 / long)
    many = len(points)
    which, gap = pieces(x, y, points)
    gap = gap * long
    # A CRACK is wide in one place and closes in another, so no plate has a line all the way round.
    open_ = step(rough_noise(u, v, 7, 2531, 3), -0.32, 0.34)
    half = 0.3 + 5.6 * open_ * (0.65 + 0.5 * noise(u, v, 40, 40, 2532))
    small, inner = pieces(x + bent(2540, 0, 9, 2), y + bent(2550, 0, 9, 2), spread(rng, 330, 1))
    inner = inner * long
    split = step(rough_noise(u, v, 8, 2533, 3), 0.02, 0.30)
    fine_half = 0.2 + 1.9 * split
    fine, grain, wide = rough_noise(u, v, 90, 2561, 4), noise(u, v, 1000, 1000, 2562), rough_noise(u, v, 13, 2563, 4)
    way = np.stack((x, y), -1) - points[which]
    way = (way - np.round(way)) * long
    lean = rng.normal(0, 0.013, (many, 2)).clip(-0.03, 0.03).astype(np.float32)
    high = rng.uniform(-1.8, 1.6, many).astype(np.float32)[which] + way[..., 0] * lean[which, 0] + way[..., 1] * lean[which, 1]
    crack = 1 - step(gap - half + 0.8 * fine, -0.6, 1.6)
    hair = (1 - step(inner - fine_half + 0.5 * fine, -0.3, 0.9)) * split
    lip = np.exp(-np.maximum(gap - half, 0) / 7.0)
    pits = step(noise(u, v, 210, 210, 2564) + 0.4 * noise(u, v, 95, 95, 2565), 0.62, 0.95) * step(wide, -0.1, 0.4)
    dents = ridges(u, v, 46, 2566, 4) - 0.55
    body = high + 1.5 * wide + 0.55 * fine + 0.06 * grain + 1.1 * dents - 1.6 * lip * step(noise(u, v, 60, 60, 2567), -0.3, 0.5) - 0.7 * pits
    lift = body - 9.5 * crack - 2.6 * hair
    # STONES of 4 to 14 cm lie loose, thickest in some places.
    stones, edge = pieces(u + bent(2570, 0, 0, 3.5), v + bent(2580, 0, 0, 3.5), spread(rng, 1500, 0))
    size_of = rng.uniform(2.0, 7.5, 1500) * (rng.random(1500) < 0.30)
    round_ = np.clip(size_of[stones] - np.maximum(size_of[stones] * 1.7 - edge * long, 0), 0, None) * step(rough_noise(u, v, 6, 2583, 3), -0.25, 0.25)
    there = step(round_, 0.1, 0.9)
    lift = np.maximum(lift, body * 0.5 + 0.75 * np.sqrt(np.maximum(round_, 0) * 9.0) * there - 3.0 * (1 - there))
    tone = rng.uniform(0.80, 1.18, many).astype(np.float32)[which]
    red = rng.uniform(0, 1, many)[which] ** 1.6
    colour = mix((0.088, 0.080, 0.074), (0.104, 0.076, 0.062), 0.80 * red) * (tone * (1 + 0.30 * wide + 0.20 * fine + 0.08 * grain))[..., None]
    colour = mix(colour, (0.150, 0.138, 0.126), 0.42 * step(dents + 0.35 * fine + 0.4 * lip, 0.02, 0.45))
    colour = mix(colour, (0.118, 0.110, 0.102) * (0.75 + 0.5 * rng.random(1500)[stones])[..., None], there * 0.9)
    colour = mix(colour, (0.030, 0.026, 0.024), 0.30 * pits + 0.55 * hair * (1 - there))
    colour = mix(colour, (0.010, 0.0085, 0.008), crack * (1 - there))
    return lift, colour, np.clip(0.86 + 0.09 * fine - 0.12 * step(dents, 0.1, 0.4), 0.3, 1)


def crust(size=SIZE):
    """The skin of the lava: wrinkles that run round and round, as cooled lava has them, broken by a few wide folds."""
    long = LONG["crust"]
    u, v = grid(size)
    x, y = u + (26 * noise(u, v, 11, 11, 2601) + 7 * noise(u, v, 41, 41, 2602)) / long, v + (26 * noise(u, v, 11, 11, 2603) + 7 * noise(u, v, 41, 41, 2604)) / long
    flow = noise(x, y, 10, 10, 2605) + 0.45 * noise(x, y, 23, 23, 2606)
    calm = step(rough_noise(u, v, 9, 2607, 3), -0.10, 0.45)
    fine, grain, wide = rough_noise(u, v, 70, 2608, 4), noise(u, v, 700, 700, 2609), rough_noise(u, v, 6, 2610, 4)
    # ROPES ARE ROUND AND BREAK OFF, or the skin looks like a map with lines of height.
    ropes = (0.5 + 0.5 * np.sin(np.pi * (7.0 * flow + 1.3 * fine))) * step(rough_noise(u, v, 31, 2613, 2), -0.35, 0.25)
    folds = ridges(x, y, 7, 2611, 3)
    knobs = ridges(u, v, 38, 2614, 4)
    lift = 2.6 * ropes * calm + 3.0 * wide + 1.8 * fine + 0.10 * grain + 3.2 * folds + 2.2 * knobs * (1 - 0.6 * calm)
    colour = np.array((0.026, 0.0235, 0.022)) * (1 + 0.45 * wide + 0.35 * fine + 0.12 * grain)[..., None]
    colour = mix(colour, (0.060, 0.054, 0.050), 0.5 * step(lift, 3.4, 7.0))
    colour = mix(colour, (0.034, 0.016, 0.011), 0.5 * step(rough_noise(u, v, 4, 2612, 4), 0.02, 0.4))
    return lift, colour, np.clip(0.62 + 0.22 * fine - 0.10 * step(lift, 3.0, 6.0), 0.3, 1)


def cracked(x, y, many, rng):
    """What `pieces` gives, from one point in each square of a grid of `many` by `many`: quick for thousands of points. A number for each piece, and the gap."""
    points, own = rng.random((many, many, 2)).astype(np.float32), rng.random((many, many)).astype(np.float32)
    x, y = (x % 1).astype(np.float32) * many, (y % 1).astype(np.float32) * many
    i, j = np.floor(x).astype(np.int32), np.floor(y).astype(np.int32)
    first, second, which = np.full(x.shape, 9e9, np.float32), np.full(x.shape, 9e9, np.float32), np.zeros(x.shape, np.float32)
    for a in range(-2, 3):
        for b in range(-2, 3):
            p, q = (i + a) % many, (j + b) % many
            far = np.hypot(i + a + points[p, q, 0] - x, j + b + points[p, q, 1] - y)
            near = far < first
            second = np.where(near, first, np.minimum(second, far))
            first, which = np.where(near, far, first), np.where(near, own[p, q], which)
    return which, (second - first) / 2 / many


def drift(size=SIZE):
    """THE PLATES THAT DRIFT on the lava, half a metre to three metres wide, and how far each place lies from a plate's edge: the material melts them from there."""
    rng = np.random.default_rng(2751)
    u, v = grid(size)
    x = u + (60 * noise(u, v, 13, 13, 2761) + 22 * noise(u, v, 47, 47, 2762) + 7 * noise(u, v, 150, 150, 2763)) / DRIFT_CM
    y = v + (60 * noise(u, v, 13, 13, 2764) + 22 * noise(u, v, 47, 47, 2765) + 7 * noise(u, v, 150, 150, 2766)) / DRIFT_CM
    which, gap = cracked(x, y, 18, rng)
    _, finer = cracked(x, y, 50, rng)
    return np.stack((np.clip(gap * DRIFT_CM / 60, 0, 1), which, np.clip(finer * DRIFT_CM / 20, 0, 1)), -1)


def iron(size=SIZE):
    """Forged plate: hammered, scratched along and across, rust in fields, ash trodden into it."""
    u, v = grid(size)
    fine, grain, wide = rough_noise(u, v, 40, 2801, 4), noise(u, v, 900, 900, 2802), rough_noise(u, v, 5, 2803, 4)
    hammered = noise(u, v, 46, 46, 2804)
    along, across = noise(u + 0.01 * wide, v, 900, 9, 2805), noise(u, v + 0.01 * wide, 7, 800, 2806)
    scratch = np.maximum(step(along, 0.72, 0.95) * step(noise(u, v, 14, 14, 2807), 0.0, 0.5), step(across, 0.74, 0.95) * step(noise(u, v, 12, 12, 2808), 0.05, 0.5))
    rust = step(wide + 0.45 * fine + 0.10 * grain, 0.02, 0.36)
    lift = 0.28 * hammered + 0.12 * fine + 0.05 * grain * (1 + 2 * rust) - 0.10 * scratch + 0.18 * rust * (fine + 0.4)
    colour = np.array((0.100, 0.098, 0.097)) * (1 + 0.35 * wide + 0.40 * fine + 0.10 * grain)[..., None]
    colour = mix(colour, (0.150, 0.140, 0.128), 0.55 * step(rough_noise(u, v, 11, 2809, 4) + 0.3 * fine, -0.02, 0.45))
    colour = mix(colour, (0.175, 0.172, 0.168), 0.5 * scratch * (1 - rust))
    # BROWN AND DARK, from nearly black to earth: orange on a road reads as fire (2026-12-25).
    brown = mix((0.074, 0.047, 0.032), (0.034, 0.024, 0.019), step(0.7 * rough_noise(u, v, 17, 2810, 4) + 0.5 * fine, -0.25, 0.35))
    colour = mix(colour, mix(brown, (0.092, 0.056, 0.036), 0.6 * step(noise(u, v, 60, 60, 2811) + 0.5 * grain, 0.35, 0.8)), (0.55 + 0.30 * step(rough_noise(u, v, 7, 2812, 3), -0.3, 0.3)) * rust)
    return lift, colour, np.clip(0.60 + 0.30 * rust + 0.10 * fine - 0.14 * scratch, 0.3, 1)


def ash(size=SIZE):
    """Fine ash with grit in it: low ripples that the wind has laid, lumps, and small stones."""
    u, v = grid(size)
    fine, grain, wide = rough_noise(u, v, 34, 2851, 4), noise(u, v, 800, 800, 2852), rough_noise(u, v, 6, 2853, 4)
    ripples = np.sin(2 * np.pi * (11 * u + 7 * v + 0.55 * noise(u, v, 5, 5, 2854) + 0.16 * noise(u, v, 17, 17, 2855))) * step(rough_noise(u, v, 5, 2856, 3), -0.05, 0.4)
    stones = np.maximum(step(noise(u, v, 95, 95, 2857), 0.62, 0.86), step(noise(u, v, 170, 170, 2858), 0.60, 0.84)) * step(rough_noise(u, v, 8, 2859, 2), -0.15, 0.3)
    crumbs = ridges(u, v, 60, 2860, 3) - 0.5
    lift = 1.2 * wide + 0.55 * fine + 0.07 * grain + 0.38 * ripples + 1.0 * stones + 0.8 * crumbs
    colour = np.array((0.128, 0.117, 0.106)) * (1 + 0.16 * wide + 0.16 * fine + 0.10 * grain + 0.07 * ripples)[..., None]
    colour = mix(colour, (0.082, 0.073, 0.067), 0.55 * step(rough_noise(u, v, 13, 2861, 4), 0.05, 0.45))
    colour = mix(colour, (0.165, 0.156, 0.146), 0.6 * stones)
    return lift, colour, np.clip(0.93 + 0.05 * fine - 0.1 * stones, 0.3, 1)


def wood(size=SIZE):
    """Charred timber: split along its grain, and across it into short blocks, as coal is; brown where the bark has fallen late, grey with ash on its ridges."""
    u, v = grid(size)
    fine, grain = rough_noise(u, v, 40, 2871, 4), noise(u, v, 500, 500, 2872)
    along = noise(u + 0.01 * fine, v, 5, 60, 2873) + 0.5 * noise(u, v, 11, 150, 2874)
    bent = v + 0.012 * noise(u, v, 6, 9, 2875)
    lane = np.abs(np.mod(bent * 22 + 0.35 * noise(u, v, 4, 22, 2876), 1) - 0.5) * 2
    number = np.floor(np.mod(bent * 22 + 0.35 * noise(u, v, 4, 22, 2876), 22)).astype(int) % 22
    step_of = np.random.default_rng(2877).uniform(0, 1, 22)[number]
    across = np.abs(np.mod(u * 26 + step_of + 0.30 * noise(u, v, 30, 30, 2878), 1) - 0.5) * 2
    burnt = step(rough_noise(u, v, 4, 2879, 3), -0.45, 0.10)
    crack = np.maximum(step(lane, 0.80, 0.97), 0.85 * step(across, 0.84, 0.98)) * burnt
    split = step(-along, 0.42, 0.75)
    lift = 0.55 * along + 0.25 * fine + 0.05 * grain - 1.25 * crack - 1.0 * split * (1 - burnt) + 0.35 * burnt * (1 - lane**2)
    colour = np.array((0.030, 0.027, 0.025)) * (1 + 0.4 * along + 0.3 * fine + 0.15 * grain)[..., None]
    colour = mix(colour, np.array((0.070, 0.050, 0.037)) * (1 + 0.5 * along + 0.2 * fine)[..., None], 0.85 * (1 - burnt))
    colour = mix(colour, (0.105, 0.098, 0.091), 0.55 * step(along + 0.5 * fine, 0.25, 0.8) * burnt)
    colour = mix(colour, (0.006, 0.0055, 0.005), np.maximum(crack, split * (1 - burnt)))
    return lift, np.clip(colour, 0.003, 1), np.clip(0.72 + 0.14 * fine - 0.18 * burnt, 0.3, 1)


def fields(size=512):
    """What is larger than a plate: how bright the ground is, how much ash lies on it, and where it is burnt red."""
    u, v = grid(size)

    def level(coarse, small, seed, share):
        one = share * rough_noise(u, v, coarse, seed, 4) + (1 - share) * rough_noise(u, v, small, seed + 7, 3)
        return (one - one.mean()) / one.std()

    return np.stack((0.5 + 0.2 * level(9, 40, 2901, 0.6), step(level(9, 23, 2921, 0.7), -1.1, 1.3), step(level(7, 19, 2941, 0.7), 0.0, 1.7)), -1)


def pictures(kind, size=SIZE):
    """The three pictures between 0 and 1, the first row at the bottom, the colour already as a file holds it."""
    lift, colour, rough = {"rock": rock, "crust": crust, "iron": iron, "ash": ash, "wood": wood}[kind](size)
    lift = lift.astype(np.float32)
    per_cm = size / LONG[kind]
    shade = 1.0
    for far, most in ((1.6, 0.26), (5.0, 0.13), (14.0, 0.06)):
        shade = shade * np.clip(1 + most * np.minimum(lift - blurred(lift, max(1, round(far * per_cm))), 0.15), 0.25, 1)
    top = float(np.percentile(lift, 99.9))
    height = np.clip(1 + (lift - top) / HEIGHTS[kind], 0, 1)
    return to_file(colour * (0.55 + 0.45 * shade[..., None])), rolled_slope(lift, per_cm), np.stack((rough, shade, height), -1)


def main():
    folder, *rest = sys.argv[1:]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    size = next((int(k) for k in rest if k.isdigit()), SIZE)
    kinds = [k for k in rest if not k.isdigit()] or [*LONG, "drift", "fields"]
    if "fields" in kinds:
        save(folder / "lava_fields.png", fields())
    if "drift" in kinds:
        save(folder / "lava_drift.png", drift(size))
    for kind in [k for k in kinds if k in LONG]:
        for name, picture in zip(("colour", "normal", "rough_shade_height"), pictures(kind, size // 2 if kind in ("iron", "ash", "wood") else size), strict=True):
            save(folder / f"lava_{kind}_{name}.png", picture)
    print("LAVA pictures", *kinds, size)


if __name__ == "__main__":
    main()
