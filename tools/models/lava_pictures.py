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
DRIFT_CM, FIELDS_CM = 1600.0, 6400.0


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


def _at(values, x, y):
    """The values at places in dots, going round, with the four next ones weighed."""
    size = values.shape[0]
    i, j = np.floor(x).astype(np.int32), np.floor(y).astype(np.int32)
    a, b = (x - i).astype(np.float32), (y - j).astype(np.float32)
    i, j, k, m = i % size, j % size, (i + 1) % size, (j + 1) % size
    return (values[j, i] * (1 - a) + values[j, k] * a) * (1 - b) + (values[m, i] * (1 - a) + values[m, k] * a) * b


def looked_at(lift, per_cm, high=26.0):
    """What the sun and the camera make of heights in centimetres: light and shadow, what lies behind each place of the level plane, and how everything faces.

    THE CAMERA ALWAYS LOOKS THE SAME WAY and the sun never moves, so thickness and shadows are worked out HERE, once. It costs nothing while playing.
    The first row of a picture is the far end of the world's Y.
    """
    line = np.arange(lift.shape[0], dtype=np.float32)
    across, up = np.meshgrid(line, line)
    # SHADOW: the sun stands 45 degrees high and shines toward -X and +Y (150 degrees). The picture's own up is the world's -Y.
    light = np.full(lift.shape, 9.0, np.float32)
    for far in np.arange(1.0, high, 1.0):
        light = np.minimum(light, lift + far - _at(lift, across + 0.866 * far * per_cm, up + 0.5 * far * per_cm))
    light = step(light, -1.2, 1.0) * np.clip(1 + sum(m * np.minimum(lift - blurred(lift, max(1, round(f * per_cm))), 0.2) for f, m in ((3.0, 0.10), (12.0, 0.035))), 0.25, 1)
    # WHAT THE CAMERA SEES: it looks toward +X, 60 degrees down, so a slab hides what lies behind it and shows its near side.
    back, found = np.zeros(lift.shape, np.float32), np.zeros(lift.shape, bool)
    for far in np.arange(high * 0.7, 0.0, -0.4):
        hit = ~found & (_at(lift, across - far * per_cm, up) >= far * 1.732)
        back, found = np.where(hit, far, back), found | hit
    return light, lambda values: _at(values.astype(np.float32), across - back * per_cm, up), rolled_slope(blurred(lift, 1), per_cm)


def zigzag(rng, along, knots, far):
    """A line that jumps from side to side with sharp corners, `knots` of them at uneven distances, up to `far` centimetres, going round."""
    at = np.sort((np.arange(knots) + rng.uniform(0.12, 0.88, knots)) / knots)
    off = rng.uniform(0.35, 1.0, knots) * np.where(np.arange(knots) % 2, 1, -1) * far
    return np.interp(along, np.concatenate((at[-1:] - 1, at, at[:1] + 1)), np.concatenate((off[-1:], off, off[:1]))).astype(np.float32)


def skin(size=SIZE):
    """THE SKIN OF A LAVA LAKE, after photographs of real ones: large closed plates of grey crust, and between them a few thin cracks that run side by side in sharp
    zigzags, at uneven distances, and are joined by others. NOT CELLS: a net of round pieces is what the owner turned down (2026-12-25). Fine grooves stand at right angles to
    each crack, and pale and dark bands repeat its zigzag. Two pictures, as `slabs` makes them.
    """
    rng = np.random.default_rng(2811)
    u, v = grid(size)
    per_cm = size / DRIFT_CM
    x, y = u * DRIFT_CM, v * DRIFT_CM
    line = (np.arange(size) + 0.5) / size
    gap, wide, band = np.full(u.shape, 9999.0, np.float32), np.zeros(u.shape, np.float32), np.zeros(u.shape, np.float32)
    crossing = np.zeros(u.shape, bool)

    def crack(away, along, width, across):
        nonlocal gap, wide, crossing
        nearer = np.abs(away) < gap
        gap, wide = np.where(nearer, np.abs(away), gap), np.where(nearer, width, wide)
        crossing = np.where(nearer, across, crossing)

    def widths(row, most):
        """How wide a crack is along its way: thin, here and there wider, and shut for a part of it."""
        waves = np.interp(line, np.linspace(0, 1, 13), np.append(k := rng.permutation(np.linspace(0, 1, 12)), k[0]))
        return (np.where(waves < 0.07, 40 * (waves - 0.09), 1.3 + most * np.clip(waves - 0.12, 0, 1) ** 1.7)).astype(np.float32)[row]

    row, column = np.floor(v * size).astype(int), np.floor(u * size).astype(int)
    starts = np.array((0.02, 0.17, 0.42, 0.58, 0.83)) * DRIFT_CM
    ways = [start + zigzag(rng, line, 7, 62) + zigzag(rng, line, 25, 17) + zigzag(rng, line, 80, 6) + zigzag(rng, line, 230, 2.6) for start in starts]
    for k, way in enumerate(ways):
        away = (x - way[row] + DRIFT_CM / 2) % DRIFT_CM - DRIFT_CM / 2
        crack(away * 0.80, line, widths(row, 13.5), False)
        after = ways[(k + 1) % len(ways)] + (DRIFT_CM if k == len(ways) - 1 else 0)
        inside = (x - way[row]) % DRIFT_CM
        long = (after - way)[row]
        own = inside < long
        share = np.clip(inside / long, 0, 1)
        bands = np.interp(share * 9 + 13 * k, np.arange(140), rng.uniform(0, 1, 140))
        band = np.where(own, bands, band)
        # TWO go across from this crack to the next.
        for start in (rng.uniform(0, 0.4) + np.arange(2) * 0.5) * DRIFT_CM:
            other = start + zigzag(rng, line, 9, 40) + zigzag(rng, line, 33, 13) + zigzag(rng, line, 97, 5) + zigzag(rng, line, 240, 2.4)
            off = (y - other[column] + DRIFT_CM / 2) % DRIFT_CM - DRIFT_CM / 2
            crack(np.where(own, off * 0.80, 9999.0), line, widths(column, 9), True)
    edge = gap - wide + 0.8 * noise(u, v, 190, 190, 2812)
    fine, lumps, wider = rough_noise(u, v, 90, 2813, 4), rough_noise(u, v, 21, 2814, 3), rough_noise(u, v, 6, 2815, 3)
    # GROOVES at right angles to the crack beside them: long along one side of the picture, close together along the other.
    turned = np.where(crossing, noise(u, v + 0.004 * lumps, 210, 16, 2816) + 0.7 * noise(u, v, 90, 11, 2817), noise(u + 0.004 * lumps, v, 16, 210, 2818) + 0.7 * noise(u, v, 11, 90, 2819))
    near = np.exp(-np.maximum(edge, 0) / 70)
    folds = np.sin(np.pi * (band * 2.6 + gap / 160 + 0.6 * lumps)) ** 2
    lift = 9 + 1.5 * lumps + 0.5 * fine + 3.0 * wider + turned * (0.10 + 0.62 * near) * step(lumps, -0.5, 0.3) + 2.6 * np.exp(-np.maximum(edge, 0) / 9) + 0.9 * folds * step(rough_noise(u, v, 9, 2820, 2), -0.1, 0.3)
    round_ = np.sqrt(np.clip(1 - (1 - np.clip(edge / 5, 0, 1)) ** 2, 0, 1))
    lift = np.where(edge > 0, np.maximum(lift, 4) * (0.40 + 0.60 * round_), 0)
    # Where a crack is shut there is still a groove.
    lift = np.where(edge > 0, lift - 3.5 * (1 - step(gap, 0, 2.4)), 0).astype(np.float32)
    light, seen, faces = looked_at(lift, per_cm, 16.0)
    tone = np.clip(0.42 + 0.46 * (band - 0.5) + 0.20 * wider + 0.12 * lumps + 0.14 * fine + 0.12 * turned * (0.4 + near) - 0.14 * folds, 0, 1)
    inside = np.where(edge > 0, np.maximum(edge, 0.4), edge)
    return np.stack((np.clip(0.25 + seen(inside) / 80, 0, 1), seen(tone), seen(light)), -1), np.stack([seen(faces[..., k]) for k in range(3)], -1)


def melt(size=1024):
    """THE OPEN STREAM of a river, after a photograph of one. It runs along the picture's width: the material turns it to the river. First how bright the melt is, in long
    fine streaks; then the grey pieces of skin that drift on it, lengthwise (above a half is a piece, and the slope is even); then thin darker skin and grain."""
    u, v = grid(size)
    bent = v + 0.012 * noise(u, v, 5, 5, 2831)
    lines = noise(u, bent, 3, 48, 2832) + 0.7 * noise(u, bent, 6, 110, 2833) + 0.5 * noise(u, bent, 14, 230, 2834)
    broad = noise(u, bent, 2, 9, 2835) + 0.5 * noise(u, bent, 5, 19, 2836)
    bright = np.clip(0.52 + 0.20 * lines + 0.30 * broad, 0, 1)
    # TORN PIECES, none like another: large and small ones, more of them in one place than in the next.
    wry, off = v + 0.010 * noise(u, v, 11, 11, 2844), u + 0.012 * noise(u, v, 9, 14, 2845)
    torn = 0.85 * noise(off, wry, 6, 17, 2837) + 0.60 * noise(off, wry, 13, 40, 2838) + 0.30 * noise(u, wry, 34, 80, 2846) + 0.14 * noise(u, v, 90, 150, 2839) + 0.45 * noise(u, v, 2, 5, 2847)
    torn = torn - np.quantile(torn, 0.93)
    grain = np.clip(0.5 + 0.30 * noise(u, bent, 34, 170, 2841) + 0.28 * noise(u, bent, 12, 60, 2842) + 0.12 * noise(u, v, 240, 240, 2843), 0, 1)
    return np.stack((bright, np.clip(0.5 + torn * 0.9, 0, 1), grain), -1)


def slabs(size=SIZE):
    """OLD LAVA along the banks: slabs of basalt, one to four metres wide and 10 to 20 cm thick, with folds like rope, some tilted, some pushed against each other.

    First picture: how far a place lies inside a slab's edge (0.25 is the edge, 1 is 60 cm in, below is open), the slab's own tone, light and shadow. Second: how it faces.
    """
    rng = np.random.default_rng(2781)
    u, v = grid(size)
    per_cm = size / DRIFT_CM
    x = u + (34 * noise(u, v, 11, 11, 2782) + 13 * noise(u, v, 37, 37, 2783) + 9 * noise(u, v, 74, 74, 2784) + 3 * noise(u, v, 210, 210, 2798)) / DRIFT_CM
    y = v + (34 * noise(u, v, 11, 11, 2785) + 13 * noise(u, v, 37, 37, 2786) + 9 * noise(u, v, 74, 74, 2787) + 3 * noise(u, v, 210, 210, 2799)) / DRIFT_CM
    # The nine centimetres above are the zigzag that a real crack through a crust has.
    many = round((DRIFT_CM / 175) ** 2)
    seeds = rng.uniform(0, 1, (many, 2)).astype(np.float32)
    # SLABS OF VERY UNEVEN SIZE: some seeds join the slab of a near one, and small ones gather in a few places.
    slab = np.arange(many)
    for k in rng.permutation(many)[: many * 45 // 100]:
        way = seeds - seeds[k]
        far = np.hypot(*(way - np.round(way)).T)
        far[slab == slab[k]] = 9
        slab[k] = slab[np.argmin(far)]
    near, near_slab = np.full(u.shape, 9, np.float32), np.zeros(u.shape, np.int32)
    ways = []
    for k in range(many):
        a, b = (x - seeds[k, 0]) % 1, (y - seeds[k, 1]) % 1
        ways.append(np.hypot(np.minimum(a, 1 - a), np.minimum(b, 1 - b)).astype(np.float16))
        closer = ways[k] < near
        near, near_slab = np.where(closer, ways[k], near), np.where(closer, slab[k], near_slab)
    next_, next_slab, inner = np.full(u.shape, 9, np.float32), np.zeros(u.shape, np.int32), np.full(u.shape, 9, np.float32)
    for k in range(many):
        same = near_slab == slab[k]
        closer = ~same & (ways[k] < next_)
        next_, next_slab = np.where(closer, ways[k], next_), np.where(closer, slab[k], next_slab)
        inner = np.where(same & (ways[k] > near), np.minimum(inner, ways[k]), inner)
    gap, inner = (next_ - near) / 2 * DRIFT_CM, (inner - near) / 2 * DRIFT_CM
    # EACH PAIR OF NEIGHBOURS HAS A GAP OF ITS OWN: shut, a hair, or wide. Lines of one width would make a net.
    low, high = np.minimum(near_slab, next_slab), np.maximum(near_slab, next_slab)
    luck = rng.random((many, many)).astype(np.float32)[low, high]
    wide = np.where(luck < 0.42, -1.5, np.where(luck < 0.78, 1.0 + 4 * (luck - 0.42), 4 + 62 * (luck - 0.78)))
    wide = blurred(wide.astype(np.float32), max(1, round(5 * per_cm))) * (1 + 0.55 * noise(u, v, 21, 21, 2788)) + 1.4 * noise(u, v, 160, 160, 2789)
    edge = gap - wide
    own = rng.random((many, 6)).astype(np.float32)[near_slab]
    fine, lumps, wider = rough_noise(u, v, 90, 2790, 4), rough_noise(u, v, 26, 2791, 3), rough_noise(u, v, 7, 2792, 3)
    # FOLDS LIKE ROPE, across the way each slab was pushed, bent, and only on parts of it.
    turn = own[..., 0] * 6.2832
    along = (np.cos(turn) * (u - 0.5) + np.sin(turn) * (v - 0.5)) * DRIFT_CM + 46 * noise(u, v, 15, 15, 2793) + 11 * noise(u, v, 45, 45, 2794)
    ropes = np.abs(np.sin(np.pi * along / (13 + 10 * own[..., 1]))) ** 0.7 * step(rough_noise(u, v, 11, 2795, 2) + 0.7 * (own[..., 2] - 0.5), -0.05, 0.25)
    knobs = ridges(u, v, 60, 2796, 3)
    breaks = 1 - step(inner + 2.0 * lumps, 0.2, 2.6)
    away = np.stack((u - 0.5, v - 0.5), -1)
    tilt = ((own[..., 3] - 0.5) * np.sin(2 * np.pi * away[..., 0] * 5) + (own[..., 4] - 0.5) * np.sin(2 * np.pi * away[..., 1] * 5)) * 7
    top = 11 + 8 * own[..., 5] + tilt + 3.4 * ropes + 3.0 * lumps + 1.5 * fine + 2.2 * knobs + 4 * wider - 5 * breaks
    round_ = np.sqrt(np.clip(1 - (1 - np.clip(edge / 7, 0, 1)) ** 2, 0, 1))
    lift = np.where(edge > 0, np.maximum(top, 5) * (0.45 + 0.55 * round_), 0).astype(np.float32)
    # Between slabs that touch there is a groove: a slab never runs on into the next.
    lift = np.where(edge > 0, lift - 5 * (1 - step(gap, 0, 2.2)), 0)
    light, seen, faces = looked_at(lift, per_cm)
    tone = np.clip(0.5 + 0.55 * (own[..., 1] - 0.5) + 0.30 * wider + 0.22 * lumps + 0.25 * fine - 0.35 * breaks + 0.10 * ropes, 0, 1)
    inside = np.where(edge > 0, np.maximum(edge, 0.4), edge)
    first = np.stack((np.clip(0.25 + seen(inside) / 80, 0, 1), seen(tone), seen(light)), -1)
    return first, np.stack([seen(faces[..., k]) for k in range(3)], -1)


def ropes(size=SIZE):
    """COOLED LAVA IN SHEETS, after photographs of real ones: tongues 1.5 to 4 m long that ran over each other, each its own way, with ropes 7 to 12 cm wide in nested arcs
    and a step with a shadow at each front. Some tongues are smooth. First picture: how high a place lies (the ash fills the low ones first), its tone, light and
    shadow. Second: how it faces.
    """
    rng = np.random.default_rng(2911)
    u, v = grid(size)
    per_cm = size / DRIFT_CM
    bend, bow = (60 * noise(u, v, 9, 9, seed) + 26 * noise(u, v, 23, 23, seed + 50) for seed in (2912, 2913))
    small = noise(u, v, 34, 34, 2914)
    wave, fine = noise(u, v, 16, 16, 2915), rough_noise(u, v, 90, 2916, 4)
    lift, tone = np.zeros(u.shape, np.float32), np.full(u.shape, 0.5, np.float32)
    under = np.zeros(u.shape, np.float32)
    many = 210
    places = (np.stack(np.meshgrid(np.arange(15), np.arange(14)), -1).reshape(-1, 2) + rng.uniform(0, 1, (many, 2))) / (15, 14) * DRIFT_CM
    wide_way = rng.uniform(0, 6.28, 8)
    for k in rng.permutation(many):
        long = rng.uniform(80, 205)
        half = long * rng.uniform(0.48, 0.78)
        turn = wide_way[int(places[k, 0] // 800) * 2 + int(places[k, 1] // 800)] + rng.normal(0, 0.75)
        reach = int((long + 75) * per_cm)
        row, column = np.meshgrid(np.arange(-reach, reach), np.arange(-reach, reach), indexing="ij")
        at = ((row + int(places[k, 1] * per_cm)) % size, (column + int(places[k, 0] * per_cm)) % size)
        x, y = column / per_cm + 0.9 * bend[at], row / per_cm + 0.9 * bow[at]
        along, across = np.cos(turn) * x + np.sin(turn) * y, np.cos(turn) * y - np.sin(turn) * x
        edge = (1 - np.hypot(along / long, across / half)) * half + 7 * small[at]
        smooth_one, wide = rng.random() < 0.27, rng.uniform(7, 12)
        phase = (along + rng.uniform(0.5, 1.0) * across**2 / half + 24 * wave[at] + 4.5 * small[at]) / wide
        own = rng.uniform(0.15, 1.0, 128)
        rope = np.abs(np.sin(np.pi * phase)) ** 0.65 * own[np.floor(phase).astype(int) % 128]
        strong = (0.12 if smooth_one else 1.0) * step(along / long + 0.5 * wave[at], -0.75, -0.05) * step(edge, 2, 14)
        thick = rng.uniform(5.0, 8.5)
        swell = 0.34 * under[at] + thick * np.sqrt(np.clip(1 - (1 - np.clip(edge / 13, 0, 1)) ** 2, 0, 1))
        under[at] = np.where(edge > 0, 0.2 * under[at] + thick * step(edge, 0, 60), under[at])
        top = swell + rng.uniform(3.2, 5.0) * rope * strong + 2.0 * wave[at] * step(edge, 0, 30)
        # A HAIRLINE that ends inside the tongue.
        if rng.random() < 0.5:
            slant, side = rng.uniform(-1.1, 1.1), rng.uniform(-0.4, 0.4) * half
            jag = np.interp(along, np.linspace(-long, long, 40), rng.normal(0, 3.5, 40))
            line = np.abs(across - side - slant * along * 0.5 - jag) - 1.3 * np.clip(1 - np.abs(along - rng.uniform(-0.4, 0.4) * long) / (0.7 * long), 0, 1)
            top = top - 3.5 * (1 - step(line, -0.4, 0.9))
        lift[at] = np.where(edge > 0, top, lift[at])
        tone[at] = np.where(edge > 0, rng.uniform(0.33, 0.67) + 0.16 * (rope - 0.6) * strong, tone[at])
    lift = lift + 0.55 * fine + 0.8 * ridges(u, v, 70, 2917, 3)
    light, seen, faces = looked_at(lift, per_cm, 14.0)
    tone = np.clip(tone + 0.20 * fine + 0.18 * rough_noise(u, v, 8, 2918, 3), 0, 1)
    print("ropes: height", np.percentile(lift, (2, 25, 50, 75, 98)).round(1))
    return np.stack((np.clip(seen(lift) / 22, 0, 1), seen(tone), seen(light)), -1), np.stack([seen(faces[..., k]) for k in range(3)], -1)


def clinker(size=1024):
    """BROKEN LAVA where nobody walks, 8 x 8 m of it: sharp blocks of 10 to 60 cm at every angle, no flat top, black between them. It lies under the models of the same
    stone and beyond them. Pictures as `ropes` makes them; the tone above 0.8 is a rusty face.
    """
    rng = np.random.default_rng(2921)
    u, v = grid(size)
    per_cm = size / 800.0
    lift, tone = np.full(u.shape, -14.0, np.float32), np.full(u.shape, 0.4, np.float32)
    small = noise(u, v, 60, 60, 2922)
    for _ in range(3400):
        big = 5 + 27 * rng.random() ** 2.6
        reach = int(big * 1.5 * per_cm) + 2
        row, column = np.meshgrid(np.arange(-reach, reach), np.arange(-reach, reach), indexing="ij")
        at = ((row + rng.integers(size)) % size, (column + rng.integers(size)) % size)
        x, y = column / per_cm, row / per_cm
        ways = np.sort(rng.uniform(0, 6.283, rng.integers(4, 7)))
        inside = np.min([rng.uniform(0.6, 1.1) * big - np.cos(w) * x - np.sin(w) * y for w in ways], 0) + 0.9 * small[at]
        # TWO FACES meet in a ridge, and neither is level.
        lean = [np.tan(rng.uniform(0.18, 0.85)) * (np.cos(w) * x + np.sin(w) * y) for w in (rng.uniform(0, 6.283),)]
        other = np.tan(rng.uniform(0.18, 0.85)) * (np.cos(w2 := rng.uniform(0, 6.283)) * x + np.sin(w2) * y)
        top = np.minimum(lean[0], other + rng.uniform(-0.3, 0.3) * big) + rng.uniform(-6, 7) + 0.35 * big
        wins = (inside > 0) & (top > lift[at])
        rust = rng.random() < 0.13
        lift[at] = np.where(wins, top, lift[at])
        tone[at] = np.where(wins, 0.9 if rust else rng.uniform(0.22, 0.70), tone[at])
    lift = lift + 0.8 * rough_noise(u, v, 60, 2923, 3) + 1.0 * ridges(u, v, 50, 2924, 3)
    light, seen, faces = looked_at(lift, per_cm, 34.0)
    print("clinker: height", np.percentile(lift, (2, 25, 50, 75, 98)).round(1))
    return np.stack((np.clip((seen(lift) + 14) / 50, 0, 1), seen(tone), seen(light)), -1), np.stack([seen(faces[..., k]) for k in range(3)], -1)


def cracks(size=1024):
    """THE LONG CRACKS of the ground, 48 x 48 m: how far a place is from one's edge (red: 0.5 is the edge, 1 is 30 cm outside), and where one may glow (green). They wind, fork
    and end; none closes a ring.
    """
    rng = np.random.default_rng(2931)
    far, warm = np.full((size, size), 60.0, np.float32), np.zeros((size, size), np.float32)
    cm = 4800.0 / size
    u, v = grid(size)
    for _ in range(13):
        way, at = rng.uniform(0, 6.283), rng.uniform(0, 4800, 2)
        many = int(rng.uniform(22, 52))
        wide, hot = rng.uniform(3.5, 7.5), rng.uniform(0, 6)
        turn = 0.0
        for n in range(many):
            turn = 0.6 * turn + rng.normal(0, 0.30)
            jag = rng.normal(0, 0.45)
            step_cm = rng.uniform(26, 60)
            next_ = at + step_cm * np.array((np.cos(way + jag), np.sin(way + jag)))
            way += 0.35 * turn
            reach = int(90 / cm) + 2
            middle = ((at + next_) / 2 / cm).astype(int)
            row, column = np.meshgrid(np.arange(-reach, reach) + middle[1], np.arange(-reach, reach) + middle[0], indexing="ij")
            x, y = (column + 0.5) * cm - at[0], (row + 0.5) * cm - at[1]
            line = next_ - at
            share = np.clip((x * line[0] + y * line[1]) / (line @ line), 0, 1)
            here = np.hypot(x - share * line[0], y - share * line[1]) - wide * min(1, (n + 0.5) / 5, (many - n - 0.5) / 7) * rng.uniform(0.7, 1.25)
            index = (row % size, column % size)
            closer = here < far[index]
            far[index] = np.where(closer, here, far[index])
            warm[index] = np.where(closer, 0.5 + 0.5 * np.sin(n * 0.55 + hot), warm[index])
            at = next_
    return np.stack((np.clip(0.5 + far / 60, 0, 1), blurred(warm, 3), np.zeros_like(far)), -1)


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
    kinds = [k for k in rest if not k.isdigit()] or [*LONG, "slabs", "skin", "ropes", "clinker", "cracks", "melt", "fields"]
    if "fields" in kinds:
        save(folder / "lava_fields.png", fields())
    if "cracks" in kinds:
        save(folder / "lava_cracks.png", cracks())
    if "melt" in kinds:
        save(folder / "lava_melt.png", melt())
    for name, made in (("slabs", slabs), ("skin", skin), ("ropes", ropes), ("clinker", clinker)):
        if name in kinds:
            for one, picture in zip((name, f"{name}_normal"), made(size), strict=True):
                save(folder / f"lava_{one}.png", picture)
    for kind in [k for k in kinds if k in LONG]:
        for name, picture in zip(("colour", "normal", "rough_shade_height"), pictures(kind, size // 2 if kind in ("iron", "ash", "wood") else size), strict=True):
            save(folder / f"lava_{kind}_{name}.png", picture)
    print("LAVA pictures", *kinds, size)


if __name__ == "__main__":
    main()
