"""The brood that waits in the chapel: wet, veined sacs in three sizes that have grown together in clumps, some torn open and empty.

Lengths are centimetres; a sac of size 1 stands about 72 cm high.
"""

from __future__ import annotations

import blender_kit as kit
import numpy as np
from field import Ball, Cone, Field, noise, ridges, shards, spline

#: From a sac towards the game's camera.
TO_CAMERA = np.array((0.0, -0.5, 0.866))
SCREEN_UP = np.array((0.0, 0.866, 0.5))


def sac(seed, torn=False):
    """One sac as points, faces and what its surface needs to know: `thin` lets light through, `body` is the shadow of what lies inside."""
    rng = np.random.default_rng(seed + 700)
    f = Field((-66, -66, -4), (66, 66, 92), 1.4)
    # Its top hangs over to the back, so that the camera looks on its belly and not on the fold.
    lean = np.array((rng.normal(0, 7), rng.uniform(12, 20)))
    f.add(Ball((lean[0] * 0.4, lean[1] * 0.4, 30), (27 + rng.normal(0, 2), 25 + rng.normal(0, 2), 33), (rng.uniform(-12, 12), rng.uniform(-12, 12), 0)), 3)
    f.add(Ball((*rng.normal(0, 7, 2), 18), (29, 27, 18)), 12)
    f.add(Ball((*(rng.choice((-1, 1), 2) * rng.uniform(6, 12, 2)), 34), (17, 17, 19)), 12)
    # THE TOP is drawn together into a fold, as a bag is.
    f.add(Cone((lean[0] * 0.7, lean[1] * 0.7, 50), (*lean, 64), 9, 3.0), 9)
    # IT HAS RUN OUT OVER THE FLOOR: a flat skin with a ragged outline, no feet and no spikes.
    for _ in range(9):
        a, far = rng.uniform(0, 6.28), rng.uniform(18, 40)
        f.add(Ball((far * np.cos(a), far * np.sin(a), 0.5), (rng.uniform(11, 21), rng.uniform(11, 21), rng.uniform(2.5, 5))), 9)
    axes = [f.low[i] + f.step * np.arange(f.size[i]) for i in range(3)]
    p = np.stack(np.meshgrid(*axes, indexing="ij"), -1).reshape(-1, 3)
    shift = rng.uniform(0, 5000, 3)
    lumps = (2.6 * noise(p + shift, 24, 3) + 1.1 * noise(p + shift, 10, 4)).reshape(f.size).astype(np.float32)
    f.d += lumps
    if torn:
        a = np.arctan2(p[:, 1], p[:, 0])
        rim = np.stack((np.cos(a), np.sin(a), 0 * a), -1) * 16 + shift
        # Torn deeper on the side towards the camera, so that one looks into it.
        high = 39 + 13 * noise(rim, 9, 5) + 8 * shards(rim, 6, 6)[0] + 9 * np.sin(a + rng.normal(0, 0.5))
        f.d = np.maximum(f.d, -(f.d + 3.2))
        f.d = np.maximum(f.d, (p[:, 2] - high).reshape(f.size) * 0.8).astype(np.float32)
    corners, faces = kit.quads_of(f)
    away = f.slope(corners)
    shade = f.shade(corners, away, (2, 5, 10))
    q = corners + shift + 7 * np.stack([noise(corners + shift, 19, k) for k in (11, 12, 13)], -1)
    veins = np.maximum(np.exp(-((noise(q, 27, 14) / 0.075) ** 2)), 0.75 * np.exp(-((noise(q, 12, 15) / 0.10) ** 2)))
    high = np.clip((corners[:, 2] - 8) / 14, 0, 1)
    a = np.arctan2(corners[:, 1] - lean[1] * 0.6, corners[:, 0] - lean[0] * 0.6)
    pleats = ridges(np.stack((np.cos(a) * 14, np.sin(a) * 14, corners[:, 2] * 0.10), -1) + shift, 5.0, 16, 2)
    top = np.clip(1.25 - np.linalg.norm(corners - (*lean, 62), axis=1) / 19, 0, 1)
    corners = corners + away * (0.9 * veins * high + 2.4 * (pleats - 0.62) * top + 0.35 * noise(corners + shift, 3.1, 17))[:, None]
    if torn:
        inner = np.clip(-(away[:, :2] * corners[:, :2]).sum(1) / np.maximum(np.hypot(*corners[:, :2].T), 1), 0, 1)
        thin, body = 0.55 * inner * np.clip(1.2 - corners[:, 2] / 40, 0.15, 1), np.zeros(len(corners))
    else:
        facing = np.clip(away @ TO_CAMERA, 0, 1)
        thin = high * np.clip((facing - 0.45) / 0.55, 0, 1) ** 1.8 * (1 - top) * np.clip((shade - 0.3) / 0.4, 0, 1)
        body = curled(rng, corners - (0, 0, 30))
    return corners, faces, {"open": np.clip(shade, 0, 1), "thin": thin, "body": body, "vein": veins * high}


def curled(rng, p):
    """How deep each point lies in the shadow of the body inside, as the camera sees it: a bent back, a head, thin limbs drawn up."""
    flat = np.stack((p[:, 0], p @ SCREEN_UP), 1)
    turn = rng.uniform(0, 6.28)
    c, s = np.cos(turn), np.sin(turn)
    flat = flat @ np.array(((c, -s), (s, c))) * (rng.choice((-1, 1)), 1)
    flat = flat + 1.2 * np.stack([noise(np.c_[flat, 0 * flat[:, :1]], 8, k) for k in (21, 22)], 1)
    gap = np.full(len(flat), 99.0)

    def line(points, radii):
        nonlocal gap
        q = spline(np.array(points, float), 40)
        r = np.interp(np.linspace(0, 1, 40), np.linspace(0, 1, len(radii)), radii)
        gap = np.minimum(gap, (np.sqrt(((flat[:, None] - q[None]) ** 2).sum(-1)) - r).min(1))

    line([(6, 9), (-3, 13), (-11, 6), (-11, -6), (-2, -13), (7, -10), (9, -3)], (4.5, 5.5, 6, 5, 3.4, 2, 0.8))
    line([(8, 9), (10, 6)], (6.2, 4.6))
    for k in range(4):
        x, y = (-8, 5 - 5 * k)
        line([(x, y), (x + 9, y + 4 - k), (x + 13, y - 3), (x + 10, y - 7)], (1.8, 1.5, 1.2, 0.5))
    return np.clip(0.5 - gap / 2.4, 0, 1)


def material():
    """Black and wet; where the skin is thin the violet inside shows, with the veins and the body dark before it."""
    from void_town_looks import VIOLET

    n = kit.Nodes("sac")
    middle, fine = n.noise(8, 5, 0.6), n.noise(1.8, 6, 0.68)
    vein, body, thin = n.layer("vein"), n.layer("body"), n.layer("thin")
    colour = n.mix((0.006, 0.0045, 0.0075), (0.030, 0.021, 0.036), n.math("MULTIPLY", n.fit(middle, 0.35, 0.7), n.math("ADD", 0.35, thin)))
    colour = n.mix(colour, (0.004, 0.003, 0.005), n.fit(n.layer("open"), 0.55, 0.15))
    light = n.math("MULTIPLY", thin, n.math("SUBTRACT", 1.0, n.math("MULTIPLY", vein, 0.88)))
    light = n.math("MULTIPLY", light, n.math("SUBTRACT", 1.0, n.math("MULTIPLY", body, 0.96)))
    n.set(Base_Color=colour, Roughness=n.fit(fine, 0.3, 0.7, 0.10, 0.38), Specular_IOR_Level=0.65, Emission_Color=n.mix(VIOLET, (0.50, 0.30, 0.95), n.fit(thin, 0.5, 1.0)))
    n.set(Emission_Strength=n.math("MULTIPLY", light, n.fit(middle, 0.3, 0.7, 0.14, 0.50)), Normal=n.bump(fine, 0.35, n.bump(middle, 0.8)))
    return n.material


def clump(rng, middle, room, allowed):
    """Where the sacs of one clump stand: the large ones first, the small ones pressed in between. Rows of x, y, size."""
    out = []
    sizes = [1.12] * int(rng.integers(1, 3)) + [0.76] * int(rng.integers(2, 4)) + [0.44] * int(rng.integers(3, 6))
    for base in sizes:
        size = base * rng.uniform(0.92, 1.10)
        for _ in range(40):
            p = middle + rng.normal(0, room * (0.35 + 0.65 * (base < 1)), 2)
            if allowed(p, size) and all(np.hypot(*(p - o[:2])) > 25.5 * (size + o[2]) for o in out):
                out.append((*p, size))
                break
    return out


def slime(rng, spots):
    """Strings of slime between neighbours: thick where they hold on, thin and hanging in the middle. Lines and radii."""
    out = []
    for i, a in enumerate(spots):
        for b in spots[:i]:
            gap = np.hypot(a[0] - b[0], a[1] - b[1])
            if gap > 68 * (a[2] + b[2]) * 0.62 or min(a[2], b[2]) < 0.4:
                continue
            for _ in range(int(rng.integers(1, 4))):
                way = (np.array(b[:2]) - a[:2]) / gap
                aside = np.array((-way[1], way[0]))
                p = np.r_[np.array(a[:2]) + way * 21 * a[2] + aside * rng.normal(0, 9) * a[2], rng.uniform(26, 54) * a[2]]
                q = np.r_[np.array(b[:2]) - way * 21 * b[2] + aside * rng.normal(0, 9) * b[2], rng.uniform(26, 54) * b[2]]
                t = np.linspace(0, 1, 16)
                line = p + (q - p) * t[:, None]
                line[:, 2] -= 4 * rng.uniform(2, 10) * t * (1 - t)
                line[:, 2] = np.maximum(line[:, 2], 2)
                out.append((line, rng.uniform(0.45, 0.95) * (1 + 5 * np.abs(2 * t - 1) ** 5)))
    return out
