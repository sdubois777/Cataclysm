"""What repeats in the mud of War's battlefield: a few small pictures, all drawn by us, and the field's one sun that is baked into them. No Blender.

    python tools/models/war_mud.py pictures <folder>

Trodden earth and dug earth, 512 cm each, in two pictures each: its slopes, height and shade; how hollow it lies and its tones. Smooth mud and dry crust, one picture each:
slopes, height and shade. One table of 128 boot prints, each
already turned (16 ways), of four ages and already shaded. One wheel's groove, 96 cm across and 1024 cm long. Broad patches, 2600 cm, for what changes slowly. The sky that
stands in the water. `tools/generate_war_field.py` brings them into the game and holds the material's words, which lay them on the ground;
`FCataclysmFieldSoil` says for each floor where prints, grooves and water lie, so no eye finds the same ground twice. Lengths are centimetres.

Here x is to the right on the screen and y up it. The game's camera looks along +X, so its X is this y and its Y this x.
"""

from __future__ import annotations

import json
import pathlib
import sys

import numpy as np

#: The field's one sun: the way its light goes. Low, from the left, a little from the camera's side. It never turns, so shade may lie in the pictures.
SUN = np.array((0.70, 0.20, -0.62))
SLOPE = -SUN[2] / np.hypot(*SUN[:2])
TO_SUN = -SUN[:2] / np.hypot(*SUN[:2])
TILE, POINTS = 512.0, 1024
#: A print's square, and the points across one print in its table.
STEP, ACROSS = 40.0, 128
WAYS = 16
#: The table: 16 ways along x; left and right of each age along y. Ages: pressed just now, pressed with much mud squeezed out, half filled, a mere dent.
AGES = 4
RUT_WIDE, RUT_LONG = 96.0, 1024.0
DEEP = 3.2
BROAD, SKY = 2600.0, 9000.0
#: What the pictures' eight bits hold, from the darkest to the lightest. The material reads them back with the same numbers (`HELD` in its words).
HELD = {"slope": (-2.5, 2.5), "height": (-8.0, 8.0), "hollow": (-2.0, 2.0), "tone": (-4.0, 4.0), "print height": (-1.6, 0.8), "print slope": (-1.5, 1.5),
        "groove height": (-10.0, 6.0), "groove slope": (-2.5, 2.5)}


def soft(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def waves(size, seed, shape=(POINTS, POINTS), step=TILE / POINTS, rough=1.0):
    """Lumps about `size` wide that close on themselves at the picture's ends, with a spread of one."""
    rng = np.random.default_rng(seed)
    fy, fx = np.fft.fftfreq(shape[0], step)[:, None], np.fft.rfftfreq(shape[1], step)[None]
    f = np.hypot(fx, fy) * size * 1.6
    keep = np.where(f > 0, np.exp(-(np.log(np.maximum(f, 1e-9)) ** 2) / (2 * (0.55 * rough) ** 2)), 0)
    out = np.fft.irfft2(np.fft.rfft2(rng.normal(size=shape)) * keep, shape)
    return out / out.std()


def blurred(a, cm, step=TILE / POINTS):
    fy, fx = np.fft.fftfreq(a.shape[0], step)[:, None], np.fft.rfftfreq(a.shape[1], step)[None]
    return np.fft.irfft2(np.fft.rfft2(a) * np.exp(-2 * (np.pi * cm) ** 2 * (fx**2 + fy**2)), a.shape)


def slopes(h, step):
    return (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / (2 * step), (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / (2 * step)


def shadow(h, step, far=14.0, way=TO_SUN):
    """How much of the sun each point loses to what stands towards it."""
    out = np.zeros_like(h)
    rows, columns = np.indices(h.shape)
    for s in np.arange(step, far, step):
        x, y = columns + way[0] * s / step, rows + way[1] * s / step
        out = np.maximum(out, np.clip((read(h[..., None], x + 0.5, y + 0.5)[..., 0] - h - s * SLOPE) / 0.30, 0, 1))
    return out


def read(picture, x, y, wrap=True):
    """A picture at places given in points, mixed between its four nearest."""
    x, y = np.asarray(x) - 0.5, np.asarray(y) - 0.5
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    a, b = (x - i)[..., None], (y - j)[..., None]
    high, wide = picture.shape[:2]
    if wrap:
        i, k, j, m = i % wide, (i + 1) % wide, j % high, (j + 1) % high
    else:
        i, k, j, m = np.clip(i, 0, wide - 1), np.clip(i + 1, 0, wide - 1), np.clip(j, 0, high - 1), np.clip(j + 1, 0, high - 1)
    return (picture[j, i] * (1 - a) + picture[j, k] * a) * (1 - b) + (picture[m, i] * (1 - a) + picture[m, k] * a) * b


# what repeats -------------------------------------------------------------------------------------------------------------------------


def boot(u, v, foot):
    """How far inside a boot's sole a place is, and how deep it presses there: heel most, waist least."""
    u = u + 0.3
    knots = np.array((-15.0, -14, -11, -7, -3, 2, 6, 10, 13, 14.6, 15.4))
    wide = np.interp(u, knots, (0.2, 2.6, 3.9, 3.6, 2.9, 3.9, 4.9, 4.8, 3.4, 1.7, 0.2))
    bend = foot * np.interp(u, knots, (0, 0, 0, 0.1, 0.4, 0.5, 0.2, -0.4, -1.0, -1.2, -1.2))
    inside = np.minimum(wide - np.abs(v - bend), 15.2 - np.abs(u))
    press = np.interp(u, knots, (1.1, 1.1, 1.12, 0.95, 0.62, 0.80, 1.0, 1.0, 0.9, 0.85, 0.85))
    # THE HEEL is a block of its own: a low step of mud stands before it.
    press = press - 0.17 * np.exp(-(((u + 5.6) / 1.1) ** 2))
    return inside, press


def prints(seed=3):
    """128 prints: 16 ways, left and right, of four ages. Height (of its depth), slopes along x and y, shade."""
    fine = ACROSS
    step = STEP / fine
    c = (np.arange(fine) + 0.5) * step - STEP / 2
    x, y = np.meshgrid(c, c)
    table = np.zeros((2 * AGES * fine, WAYS * fine, 4), np.float32)
    edge = soft(STEP / 2 - np.maximum(np.abs(x), np.abs(y)), 0.2, 2.5)
    for k in range(2 * AGES * WAYS):
        way, foot, age = k % WAYS, 1 if k // WAYS % 2 else -1, k // (2 * WAYS)
        rng = np.random.default_rng([seed, k])
        a = 2 * np.pi * way / WAYS
        u, v = np.cos(a) * x + np.sin(a) * y, -np.sin(a) * x + np.cos(a) * y
        rag = waves(4.5, [seed, k, 1], x.shape, step) * (0.32, 0.55, 0.75, 1.0)[age] + waves(1.8, [seed, k, 2], x.shape, step) * (0.10, 0.20, 0.18, 0.10)[age]
        inside, press = boot(u, v, foot)
        inside = inside + rag
        low, high = ((-0.75, 1.0), (-0.9, 1.2), (-1.6, 2.0), (-2.4, 3.2))[age]
        h = -soft(inside, low, high) * press
        if age < 2:
            # NAILS under the ball and the heel leave small pits.
            for q in np.array([(9.5, -2), (9.5, 2), (6.5, -3), (6.5, 0), (6.5, 3), (3.5, -2), (3.5, 2), (-10, -1.6), (-10, 1.6), (-12.6, 0)]) + rng.normal(0, 0.25, (10, 2)):
                h -= 0.09 * np.exp(-(((u - q[0]) ** 2 + (v - q[1]) ** 2) / 0.42))
        if age == 2:
            # WHAT HAS RUN BACK IN lies in it as lumps.
            h += soft(inside, 0, 2) * (0.30 + 0.16 * waves(3.2, [seed, k, 4], x.shape, step))
        # THE MUD GOES OUT TO ONE SIDE, most round the ball and behind the heel, never in an even ring, and it breaks.
        side = np.clip(np.sin(np.arctan2(v, u) + rng.uniform(0, 6.28)) + 0.55 + 0.5 * waves(5, [seed, k, 3], x.shape, step), 0, 1.5)
        out = -inside
        h += (0.26, 0.48, 0.17, 0.0)[age] * side * np.exp(-(((out - (1.35, 1.7, 1.9, 2)[age]) / (0.95, 1.25, 1.6, 2)[age]) ** 2))
        h = h * edge * (1.0, 1.0, 0.72, 0.42)[age]
        gx, gy = np.gradient(h, step, axis=1), np.gradient(h, step, axis=0)
        cut = (slice(k // WAYS * fine, (k // WAYS + 1) * fine), slice(way * fine, (way + 1) * fine))
        table[cut] = np.stack((h, gx, gy, shadow(h * DEEP, step) * edge), -1)
    return table


def _clods(h, rng, step, sizes, sunk=0.4, high=0.6, where=None, wet=False):
    """Lumps with broken sides, or round ones when they were thrown wet, each with its foot in the ground. `where` is how likely one lies at a place."""
    for r in sizes:
        x, y = rng.uniform(0, TILE, 2)
        if where is not None and rng.random() > where[int(y / step) % POINTS, int(x / step) % POINTS]:
            continue
        n = int(np.ceil(1.35 * r / step))
        g = np.arange(-n, n + 1) * step
        gx, gy = np.meshgrid(g, g)
        far = np.max([(gx * np.cos(b) + gy * np.sin(b)) / (r * rng.uniform(0.62, 1.05)) for b in rng.uniform(0, 6.28, 7)], 0)
        top = np.min([1 + 0.45 * (gx * np.cos(b) + gy * np.sin(b)) / r for b in rng.uniform(0, 6.28, 3)], 0)
        lump = np.where(far < 1, r * high * np.clip(top, 0.45, 1) * np.clip((1 - far) / 0.62, 0, 1) ** 0.62, 0) - sunk * min(r, 1.5)
        if wet:
            angle, a, b = np.arctan2(gy, gx), *rng.uniform(0, 6.28, 2)
            far = np.hypot(gx, gy) / (r * (0.84 + 0.13 * np.sin(2 * angle + a) + 0.09 * np.sin(3 * angle + b)))
            lump = np.where(far < 1, r * high * np.sqrt(np.clip(1 - far**2, 0, 1)) * (1 + 0.3 * (gx * np.cos(a) + gy * np.sin(a)) / r), 0) - sunk * r
        rows, columns = (int(y / step) + np.arange(-n, n + 1)) % POINTS, (int(x / step) + np.arange(-n, n + 1)) % POINTS
        ground = h[np.ix_(rows, columns)]
        h[np.ix_(rows, columns)] = np.where(far < 1, np.maximum(ground, ground[n, n] + lump), ground)


def _folds(size, high, seed, step):
    """Mud that was pushed: it climbs slowly and breaks off in a lip, along lines that wander."""
    n = 1.5 * waves(size, seed, rough=0.7) + 0.35 * waves(0.3 * size, seed + 1)
    part = n - np.floor(n)
    return high * (part - soft(part, 0.90, 1.0) * part) * soft(waves(2.4 * size, seed + 2), -0.3, 1.1)


def earth(dug, seed=5):
    """Trodden earth, or earth a spade has thrown. Height, slopes, shade, hollow, and three tones."""
    step, rng = TILE / POINTS, np.random.default_rng(seed + dug)
    if dug:
        # THROWN IN SPADEFULS: lumps of 5 to 15 cm with room between them for a shadow, small ones on and between them.
        h = 1.3 * waves(34, seed + 1) + 0.5 * waves(13, seed + 2) + 0.15 * waves(5, seed + 3)
        _clods(h, rng, step, np.clip(3.6 * (rng.random(1900) + 0.02) ** -0.34, 3.6, 11.5), 0.42, 0.95, wet=True)
        # THEY MELT INTO ONE ANOTHER, and only the steep places between them stay dark.
        h = blurred(h, 1.5)
        h = 1.15 * (h - h.mean())
        _clods(h, rng, step, rng.uniform(0.9, 2.2, 700), 0.3, 0.7)
        h = blurred(h, 0.35) + 0.12 * waves(2.6, seed + 8) + 0.06 * waves(1.3, seed + 9)
    else:
        # MUD IS PRESSED, TORN AND SQUEEZED. Patches of it have stayed smooth, and between them it lies in folds and crumbs.
        torn = soft(waves(75, seed + 60), -0.9, 0.9)
        h = 0.60 * waves(66, seed + 7) + 0.85 * waves(28, seed + 1) + 0.60 * waves(13, seed + 2) + (0.10 + 0.20 * torn) * waves(5.2, seed + 3)
        h += (0.45 + 0.55 * torn) * (_folds(62, 1.5, seed + 30, step) + _folds(30, 0.8, seed + 40, step))
        # WHAT IS LEFT OF OLDER STEPS, trodden nearly flat.
        table = prints(seed + 40)
        for _ in range(260):
            k = int(rng.integers(4 * WAYS, 2 * AGES * WAYS))
            t = table[k // WAYS * ACROSS : (k // WAYS + 1) * ACROSS, k % WAYS * ACROSS : (k % WAYS + 1) * ACROSS, 0]
            m = int(STEP / step)
            at = (np.arange(m) + 0.5) * ACROSS / m
            small = read(t[..., None], *np.meshgrid(at, at), wrap=False)[..., 0]
            i, j = rng.integers(0, POINTS, 2)
            h[np.ix_(np.arange(j, j + m) % POINTS, np.arange(i, i + m) % POINTS)] += small * rng.uniform(0.9, 2.2)
        h = blurred(h, 0.35)
        _clods(h, rng, step, np.clip(1.05 * (rng.random(3800) + 0.012) ** -0.45, 1.05, 4.6), 0.15, 0.80, 0.03 + 0.62 * torn**2)
        # SMALL HOLES, where air or a stone has gone out of it.
        for _ in range(900):
            r, (x, y) = rng.uniform(0.5, 1.5), rng.uniform(0, TILE, 2)
            n = int(np.ceil(2.5 * r / step))
            g = np.arange(-n, n + 1) * step
            rows, columns = (int(y / step) + np.arange(-n, n + 1)) % POINTS, (int(x / step) + np.arange(-n, n + 1)) % POINTS
            h[np.ix_(rows, columns)] -= 0.75 * r * np.exp(-((g[:, None] ** 2 + g[None] ** 2) / (0.8 * r * r)) ** 2)
        h = blurred(h, 0.28) + (0.030 + 0.035 * torn) * waves(1.9, seed + 8) + 0.022 * waves(1.1, seed + 9)
    gx, gy = slopes(h, step)
    hollow = (h - blurred(h, 2.0)) / 1.1 + ((h - blurred(h, 14.0)) / 3.2 if dug else (h - blurred(h, 8.0)) / 4.0)
    tones = [waves(s, seed + 20 + k, rough=1.5) for k, s in enumerate((24, 3.6, 1.0))]
    return np.stack((h, gx, gy, shadow(h, step, 24.0 if dug else 14.0), hollow, *tones), -1).astype(np.float32)


def smooth_mud(seed=70):
    """Mud no foot has trodden for a while: plastic, in soft lumps and folds 20 to 60 cm wide that have sunk into one another. Height, slopes, shade."""
    step, rng = TILE / POINTS, np.random.default_rng(seed)
    h = 1.9 * waves(70, seed, rough=0.8) + 1.25 * waves(36, seed + 1, rough=0.8)
    # WHAT WAS PUSHED ASIDE has slumped: flat lumps, one over the next, their feet still to be seen. (Lines along one height look like a thumb's print.)
    _clods(h, rng, step, rng.uniform(13, 30, 210), 0.02, 0.16, 0.25 + 0.6 * soft(waves(95, seed + 2), -0.8, 0.9), wet=True)
    _clods(h, rng, step, rng.uniform(5, 12, 420), 0.03, 0.20, 0.10 + 0.5 * soft(waves(70, seed + 3), -0.4, 1.0), wet=True)
    h = blurred(h, 0.8) + 0.20 * waves(10, seed + 8) + 0.07 * waves(4, seed + 9) + 0.018 * waves(1.5, seed + 10)
    h -= h.mean()
    return np.stack((h, *slopes(h, step), shadow(h, step)), -1).astype(np.float32)


def _plates(across, seed):
    """How far each point is from the next crack between plates about `across` wide, in cm, and a number of each plate's own."""
    step, count = TILE / POINTS, int(round(TILE / across))
    rng = np.random.default_rng(seed)
    spots, own = rng.uniform(0.08, 0.92, (count, count, 2)), rng.random((count, count))
    rows, columns = np.indices((POINTS, POINTS)) * step
    x, y = (columns + 1.6 * waves(21, seed + 1)) * count / TILE, (rows + 1.6 * waves(21, seed + 2)) * count / TILE
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    first, second, whose = np.full(x.shape, 9.0), np.full(x.shape, 9.0), np.zeros(x.shape)
    for dj in (-1, 0, 1):
        for di in (-1, 0, 1):
            at = spots[(j + dj) % count, (i + di) % count]
            far = np.hypot(i + di + at[..., 0] - x, j + dj + at[..., 1] - y)
            second = np.where(far < first, first, np.minimum(second, far))
            whose, first = np.where(far < first, own[(j + dj) % count, (i + di) % count], whose), np.minimum(first, far)
    return (second - first) * TILE / count / 2, whose


def crust(seed=90):
    """Mud that has dried: plates with cracks between them, and grit. Height, slopes, shade."""
    step, rng = TILE / POINTS, np.random.default_rng(seed)
    broken = soft(waves(85, seed + 1), -0.8, 0.9)
    # A CRACK COMES AND GOES: a net of them that is whole everywhere looks like tiles.
    here, there = soft(waves(34, seed + 6), -0.5, 0.9), soft(waves(22, seed + 7), -0.2, 1.0)
    large, whose = _plates(19, seed + 10)
    small, which = _plates(7.5, seed + 20)
    h = 0.75 * waves(80, seed + 2) + 0.35 * waves(30, seed + 3) + 0.30 * here * (whose - 0.5) + 0.30 * there * (which - 0.5) + 0.28 * waves(11, seed + 8)
    # THE PLATES' ENDS have curled up a little before the crack.
    h += 0.30 * here * np.exp(-(((large - 1.9) / 1.3) ** 2)) - 1.45 * here * (1 - soft(large, 0.10, 0.35 + 0.75 * here)) - 0.85 * there * (1 - soft(small, 0.08, 0.60))
    h = blurred(h, 0.30)
    _clods(h, rng, step, np.clip(0.55 * (rng.random(7000) + 0.01) ** -0.45, 0.55, 2.6), 0.2, 0.75, 0.06 + 0.60 * broken)
    h = blurred(h, 0.25) + 0.05 * waves(2.2, seed + 4) + 0.03 * waves(1.1, seed + 5)
    h -= h.mean()
    return np.stack((h, *slopes(h, step), shadow(h, step)), -1).astype(np.float32)


def rut(seed=8):
    """One wheel's groove: a flat bottom 27 cm wide, its sides broken, its mud squeezed up in lumps on both. Height, slope across and along, and shade: above 0
    where the sun stands on the side of larger x, below 0 where it stands on the other."""
    step = RUT_WIDE / 256
    high, wide = int(RUT_LONG / 1.0), 256
    d = (np.arange(wide) + 0.5) * step - RUT_WIDE / 2
    line = lambda size, k: waves(size, seed + k, (high, high), 1.0)[:, :1]  # noqa: E731
    lumps = lambda size, k: read(waves(size, seed + k, (high, high), 1.0)[..., None], *np.meshgrid(d % RUT_LONG, np.arange(high) + 0.5))[..., 0]  # noqa: E731
    s = d[None] + 1.5 * line(70, 1) + 0.5 * line(19, 2)
    half = 13.4 + 1.3 * line(90, 3) + 0.6 * line(24, 4)
    rag = 1.5 * lumps(17, 5) + 0.55 * lumps(7, 6) + 0.18 * lumps(3.2, 7)
    down = soft(half - np.abs(s) + rag, -2.6, 3.4)
    deep = 5.6 + 0.9 * line(140, 7)
    # ON ITS BOTTOM lie low ridges along the way, and what fell in from the sides.
    floor = 0.35 * np.sin(s / 1.9 + 1.5 * line(50, 13)) * soft(lumps(40, 14), -0.5, 1) + 0.45 * lumps(7, 15) + 0.9 * soft(lumps(13, 16), 0.9, 1.8)
    h = -down * deep + down * floor
    for side, strong, k in ((1, 3.6, 10), (-1, 3.2, 11)):
        torn = np.clip(0.60 + 0.75 * line(30, k) + 0.45 * lumps(8, k + 9), 0, 1.9)
        out = side * s - half - rag
        h += strong * torn * np.exp(-(((out - 3.0) / 2.7) ** 2)) * (1 - down) * (1 + 0.25 * lumps(4.5, k + 20))
        # AND FARTHER OUT crumbs of it.
        h += 0.9 * soft(lumps(5.5, k + 30), 0.9, 1.7) * np.exp(-(((out - 9.0) / 6.0) ** 2)) * (1 - down)
    fade = soft(RUT_WIDE / 2 - np.abs(d), 1, 12)[None]
    h = h * fade
    shades = []
    for way in (1, -1):
        out = np.zeros_like(h)
        for k in range(1, 36):
            out = np.maximum(out, np.clip((np.roll(h, -way * k, 1) - h - k * step * SLOPE) / 0.35, 0, 1))
        shades.append(out * fade)
    return np.stack((h, np.gradient(h, step, axis=1), np.gradient(h, 1.0, axis=0), shades[0] - shades[1]), -1).astype(np.float32)


# the pictures -------------------------------------------------------------------------------------------------------------------------


def _in(a, name):
    low, high = HELD[name]
    return (a - low) / (high - low)


def pictures() -> dict:
    """Every picture as numbers from 0 to 1, four to a point; the first row is the lowest y."""
    made = {}
    for name, dug in (("trod", False), ("dug", True)):
        e = earth(dug)
        made[f"{name}_shape"] = np.stack((_in(e[..., 1], "slope"), _in(e[..., 2], "slope"), _in(e[..., 0], "height"), e[..., 3]), -1)
        made[f"{name}_tones"] = np.stack((_in(e[..., 4], "hollow"), *(_in(e[..., k], "tone") for k in (5, 6, 7))), -1)
    for name, e in (("calm", smooth_mud()), ("crust", crust())):
        made[name] = np.stack((_in(e[..., 1], "slope"), _in(e[..., 2], "slope"), _in(e[..., 0], "height"), e[..., 3]), -1)
    p = prints()
    made["prints"] = np.stack((_in(p[..., 0], "print height"), _in(p[..., 1], "print slope"), _in(p[..., 2], "print slope"), p[..., 3]), -1)
    r = rut()
    made["groove"] = np.stack((_in(r[..., 0], "groove height"), _in(r[..., 1], "groove slope"), _in(r[..., 2], "groove slope"), r[..., 3] / 2 + 0.5), -1)
    # BROAD PATCHES, four that have nothing to do with each other, each with a spread of one.
    step = BROAD / POINTS
    made["broad"] = np.stack([_in(0.86 * waves(size, 200 + 9 * k, step=step, rough=1.3) + 0.5 * waves(0.35 * size, 203 + 9 * k, step=step), "tone") for k, size in enumerate((240, 210, 250, 230))], -1)
    step = SKY / 512
    cloud = soft(0.5 + 0.13 * waves(1100, 91, (512, 512), step) + 0.07 * waves(420, 92, (512, 512), step) + 0.035 * waves(160, 93, (512, 512), step), 0.40, 0.72)
    made["sky"] = np.repeat(cloud[..., None], 4, -1)
    return {name: np.clip(a, 0, 1) for name, a in made.items()}


def main(argv: list[str]) -> int:
    from PIL import Image

    if len(argv) != 2 or argv[0] != "pictures":
        print(__doc__)
        return 2
    folder = pathlib.Path(argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    for name, a in pictures().items():
        Image.fromarray((a * 255 + 0.5).astype(np.uint8), "RGBA").save(folder / f"war_{name}.png", compress_level=4)
        print(f"war_{name}.png: {a.shape[1]} by {a.shape[0]}, darkest {a.min((0, 1)).round(2)}, lightest {a.max((0, 1)).round(2)}")
    told = {"held": HELD, "sun": list(SUN), "tile": TILE, "step": STEP, "groove": [RUT_WIDE, RUT_LONG], "deep": DEEP, "broad": BROAD, "sky": SKY}
    (folder / "war_mud.json").write_text(json.dumps(told, indent=1))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
