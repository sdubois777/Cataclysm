"""The wood, the ground and the road of Death's silent village, in pictures that repeat without a seam, worked out in numbers, no Blender.

    python tools/models/village_pictures.py <folder> [size] [wood] [turf] [frost] [road] [earth] [stone]

    village_wood_*    2 x 2 m of boards gone grey in the weather, their grain along the picture's first side, without a joint: boards and shakes are models
    village_turf_*    4 x 4 m of frozen earth under dead grass that lies flat
    village_frost     4 x 4 m: where frost lies in grains (red), in patches (green) and how it glitters (blue)
    village_road_*    4 m across and 8 m along: trodden earth, the ruts of the coffin carts with ice in the deepest, and bare footprints that go DOWN the road,
                      toward the city. Its first side lies across the road.
    village_earth_*   2 x 2 m of freshly dug earth in clods
    stone_wall_*, stone_plain_*   the dungeons' own stone (`stone_pictures.py`), which the chapel, the walls and the gravestones wear

`_colour.png` is meant for the eye (sRGB), `_normal.png` is Unreal's way round, `_rough_shade_height.png` holds how rough a place is (red), how much light
reaches it (green) and how high it lies (blue). NOTHING HERE IS A PHOTOGRAPH or made from one.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np
from stone_pictures import blurred, mix, noise, pictures, ridges, rolled_slope, rough_noise, save, step, to_file

SIZE = 1024
#: How many centimetres a picture shows along its first side, and how many lie between its lowest and its highest place.
LONG = {"wood": 200.0, "turf": 400.0, "road": 400.0, "earth": 200.0}
HEIGHTS = {"wood": 1.6, "turf": 5.0, "road": 9.0, "earth": 9.0}
ROAD_LONG = 800.0


def grid(wide, high):
    return np.meshgrid(((np.arange(wide) + 0.5) / wide).astype(np.float32), ((np.arange(high) + 0.5) / high).astype(np.float32))


def wood(size=SIZE):
    """Boards that have stood forty winters: silver grey, the soft wood washed out between hard ribs, long cracks, a few knots, black where water runs."""
    u, v = grid(size, size)
    bend = 0.012 * noise(u, v, 3, 3, 4101) + 0.004 * noise(u, v, 9, 9, 4102)
    w = v + bend
    ribs = 0.6 * noise(u, w, 5, 150, 4103) + 0.4 * noise(u, w, 11, 330, 4104)
    wide, fine = rough_noise(u, v, 4, 4105, 3), noise(u, w, 40, 700, 4106)
    cracks = step(ridges(u * 0.25, w, 46, 4107, 2) + 0.25 * noise(u, v, 7, 7, 4108), 0.86, 0.97) * step(noise(u, w, 3, 40, 4109), -0.1, 0.5)
    rng = np.random.default_rng(4110)
    knots = np.zeros_like(u)
    for x, y, r in zip(rng.random(7), rng.random(7), rng.uniform(0.008, 0.02, 7), strict=True):
        dx, dy = (u - x + 0.5) % 1 - 0.5, (v - y + 0.5) % 1 - 0.5
        knots = np.maximum(knots, np.exp(-((dx / (2.6 * r)) ** 2 + (dy / r) ** 2)))
    lift = 0.55 * ribs + 0.12 * fine + 0.35 * wide - 1.1 * cracks - 0.5 * knots
    grey = np.array((0.118, 0.113, 0.106)) * (1 + 0.30 * wide + 0.22 * ribs + 0.08 * fine)[..., None]
    grey = mix(grey, (0.205, 0.200, 0.190), 0.45 * step(ribs + 0.5 * wide, 0.25, 0.9))
    stain = step(rough_noise(u * 0.35, v, 5, 4111, 3), 0.05, 0.55)
    grey = mix(grey, (0.040, 0.037, 0.034), 0.55 * stain + 0.8 * cracks + 0.7 * knots)
    grey = mix(grey, (0.092, 0.080, 0.062), 0.25 * step(noise(u, v, 6, 13, 4112), 0.2, 0.8))
    return lift, grey, np.clip(0.86 + 0.08 * fine - 0.1 * step(ribs, 0.3, 0.9), 0.3, 1)


def strands(u, v, seed, many=5):
    """Dead grass that lies flat: long thin stalks in a few directions, 0 to 1."""
    out = np.zeros_like(u)
    rng = np.random.default_rng(seed)
    for k in range(many):
        # WHOLE STEPS, so that a turned field of stalks still goes round at the picture's edges.
        a, b = int(rng.integers(1, 4)), int(rng.integers(1, 4)) * int(rng.choice((-1, 1)))
        s, t = a * u + b * v, a * v - b * u
        t = t + 0.02 * noise(u, v, 5, 5, seed + 10 * k)
        stalk = noise(s, t, 9, 260, seed + 10 * k + 1) * 0.6 + noise(s, t, 17, 420, seed + 10 * k + 2) * 0.4
        there = step(noise(u, v, 6, 6, seed + 10 * k + 3), -0.35, 0.35)
        out = np.maximum(out, step(stalk, 0.30, 0.72) * there)
    return out


def turf(size=SIZE):
    """Frozen earth, lumpy, and what is left of the grass on it: pale stalks pressed flat, thicker in some places."""
    u, v = grid(size, size)
    wide, lumps, grit = rough_noise(u, v, 3, 4201, 4), rough_noise(u, v, 13, 4202, 4), noise(u, v, 240, 240, 4203)
    grass = strands(u, v, 4210) * step(wide + 0.5 * lumps, -0.5, 0.3)
    stones = step(noise(u, v, 90, 90, 4204) + 0.3 * noise(u, v, 37, 37, 4205), 0.80, 0.95)
    lift = 1.6 * wide + 1.5 * lumps + 0.25 * grit + 0.9 * grass + 1.2 * stones
    earth = np.array((0.050, 0.044, 0.036)) * (1 + 0.35 * lumps + 0.25 * wide + 0.10 * grit)[..., None]
    earth = mix(earth, (0.026, 0.022, 0.018), 0.6 * step(lumps, 0.1, -0.5))
    earth = mix(earth, np.array((0.150, 0.132, 0.098)) * (0.8 + 0.4 * noise(u, v, 23, 23, 4206))[..., None], 0.85 * grass)
    earth = mix(earth, (0.110, 0.106, 0.098), stones)
    return lift, earth, np.clip(0.92 - 0.1 * stones, 0.3, 1)


def frost(size=SIZE):
    u, v = grid(size, size)
    grains = 0.5 + 0.5 * (0.55 * noise(u, v, 420, 420, 4301) + 0.45 * noise(u, v, 170, 170, 4302))
    patches = 0.5 + 0.5 * (0.6 * rough_noise(u, v, 5, 4303, 4) + 0.4 * rough_noise(u, v, 19, 4304, 3))
    glitter = step(noise(u, v, 500, 500, 4305), 0.72, 0.9)
    return np.stack((grains, patches, glitter), -1)


def blob(x, y, at, half, turn=0.0):
    """How deep inside a turned ellipse each place lies, 0 to 1. Lengths in centimetres; the picture goes round."""
    wide, high = LONG["road"], ROAD_LONG
    dx, dy = (x - at[0] + wide / 2) % wide - wide / 2, (y - at[1] + high / 2) % high - high / 2
    c, s = np.cos(turn), np.sin(turn)
    return np.clip(1 - np.hypot((c * dx + s * dy) / half[0], (-s * dx + c * dy) / half[1]), 0, 1)


def road(size=SIZE):
    """Earth that carts and feet have pressed: three pairs of ruts that cross one another, ice in the deepest, and bare feet walking down it."""
    u, v = grid(size, 2 * size)
    x, y = u * LONG["road"], v * ROAD_LONG
    wide, lumps, clods, grit = rough_noise(u, v * 2, 3, 4401, 3), rough_noise(u, v * 2, 9, 4402, 4), rough_noise(u, v * 2, 30, 4403, 3), noise(u, v, 260, 520, 4404)
    lift = 1.5 * lumps + 0.9 * clods + 0.3 * grit + 1.2 * wide
    cut = np.zeros_like(u)
    for k, (middle, sway, turns) in enumerate(((190.0, 34.0, 1), (214.0, 22.0, 2), (176.0, 16.0, 1))):
        # A CART'S TWO WHEELS, 120 cm apart, wander together; each rut is a hand wide, deep in stretches, with crumbled edges.
        path = middle + sway * np.sin(2 * np.pi * (turns * v + 0.31 * k)) + 5 * noise(u * 0 + 0.5, v, 1, 14, 4410 + k)
        for side in (-60.0, 60.0):
            deep = np.clip(1.4 * noise(u * 0 + 0.3 * k, v, 1, 5, 4420 + 3 * k + (side > 0)) + 0.62, 0, 1) * np.clip(1.5 * noise(u * 0 + 0.7, v, 1, 31, 4430 + k) + 1.3, 0.45, 1)
            off = np.abs(x - path - side) + 2.4 * lumps + 1.6 * clods
            cut = np.maximum(cut, deep * step(6.4 - off, 0, 2.8))
            lift = lift + deep * 1.9 * np.exp(-(((off - 8.2) / 2.6) ** 2)) * (1 + clods)
    lift = lift - 5.6 * cut
    # BARE FEET, three walkers and one that drags a foot, all going down the road: heel, ball and toes.
    rng, press = np.random.default_rng(4440), np.zeros_like(u)
    for walker in range(4):
        middle, stride = rng.uniform(70, 330), rng.uniform(58, 72)
        many = round(ROAD_LONG / stride)
        for n in range(many):
            left = n % 2 * 2 - 1
            at = np.array((middle + left * rng.uniform(7, 11) + 14 * np.sin(2 * np.pi * n / many), ROAD_LONG - (n + rng.normal(0, 0.06)) * ROAD_LONG / many))
            turn = left * rng.uniform(0.05, 0.3)
            c, s = np.cos(turn), np.sin(turn)
            for (ox, oy), half in (((0, 9.5), (3.4, 4.2)), ((0.6 * left, -1.5), (4.6, 6.2)), ((0, 4.5), (2.6, 5.5))):
                press = np.maximum(press, step(blob(x, y, at + (c * ox - s * oy, s * ox + c * oy), half, turn), 0.0, 0.45))
            for toe in range(5):
                ox, oy = left * (toe - 2) * 1.9, -9.2 + 0.5 * abs(toe - 1.5)
                press = np.maximum(press, step(blob(x, y, at + (c * ox - s * oy, s * ox + c * oy), (1.15, 1.3)), 0.0, 0.5))
            if walker == 3 and n % 2:
                press = np.maximum(press, 0.6 * step(blob(x, y, at + (0, 26.0), (3.2, 22.0), turn), 0.0, 0.5))
    lift = lift - 2.1 * press * (1 + 0.15 * clods)
    water = step(cut, 0.80, 0.92) * step(noise(u, v, 2, 5, 4450), -0.1, 0.25)
    level = -5.0
    lift = lift * (1 - water) + level * water
    colour = np.array((0.060, 0.053, 0.046)) * (1 + 0.30 * lumps + 0.22 * clods + 0.10 * grit + 0.2 * wide)[..., None]
    colour = mix(colour, (0.028, 0.024, 0.020), np.clip(0.75 * cut + 0.6 * press, 0, 1))
    colour = mix(colour, (0.105, 0.098, 0.088), 0.5 * step(lift, 1.5, 4.0))
    # ICE in the deepest ruts: black, with a pale skin at its rim.
    colour = mix(colour, (0.012, 0.014, 0.017), 0.92 * water)
    colour = mix(colour, (0.150, 0.165, 0.180), 0.5 * water * step(noise(u, v, 60, 120, 4451), 0.2, 0.7))
    rough = np.clip(0.93 - 0.72 * water, 0.1, 1)
    return lift, colour, rough


def earth(size=SIZE):
    """What a spade has thrown up: clods as large as a fist, and crumbs between them."""
    u, v = grid(size, size)
    clods = 1 - np.abs(noise(u, v, 13, 13, 4501))
    clods = 0.6 * clods**2 + 0.4 * (1 - np.abs(noise(u, v, 29, 29, 4502))) ** 2
    crumbs, wide = rough_noise(u, v, 60, 4503, 3), rough_noise(u, v, 4, 4504, 3)
    lift = 5.0 * clods + 0.8 * crumbs + 1.2 * wide
    colour = np.array((0.040, 0.030, 0.021)) * (1 + 0.35 * wide + 0.25 * crumbs)[..., None]
    colour = mix(colour, (0.082, 0.062, 0.044), step(clods, 0.45, 0.9))
    colour = mix(colour, (0.014, 0.011, 0.008), step(clods, 0.3, 0.05))
    return lift, colour, np.full_like(u, 0.95)


def three(kind, lift, colour, rough):
    """The three pictures between 0 and 1, as `stone_pictures.pictures` gives them."""
    lift = lift.astype(np.float32)
    per_cm = lift.shape[1] / LONG[kind]
    shade = 1.0
    for far, most in ((1.2, 0.30), (4.0, 0.16), (12.0, 0.07)):
        shade = shade * np.clip(1 + most * np.minimum(lift - blurred(lift, max(1, round(far * per_cm))), 0.15), 0.25, 1)
    top = float(np.percentile(lift, 99.95))
    height = np.clip(1 + (lift - top) / HEIGHTS[kind], 0, 1)
    return to_file(colour * (0.55 + 0.45 * shade[..., None])), rolled_slope(lift, per_cm), np.stack((rough, shade, height), -1)


MAKERS = {"wood": wood, "turf": turf, "road": road, "earth": earth}


def main():
    folder, *rest = sys.argv[1:]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    size = next((int(k) for k in rest if k.isdigit()), SIZE)
    kinds = [k for k in rest if not k.isdigit()] or [*MAKERS, "frost", "stone"]
    for kind in kinds:
        if kind == "frost":
            save(folder / "village_frost.png", frost(size))
        elif kind == "stone":
            for stone in ("wall", "plain"):
                for name, picture in zip(("colour", "normal", "rough_shade_height"), pictures(stone, size), strict=True):
                    save(folder / f"stone_{stone}_{name}.png", picture)
        else:
            for name, picture in zip(("colour", "normal", "rough_shade_height"), three(kind, *MAKERS[kind](size)), strict=True):
                save(folder / f"village_{kind}_{name}.png", picture)
        print("VILLAGE picture", kind, size, flush=True)


if __name__ == "__main__":
    main()
